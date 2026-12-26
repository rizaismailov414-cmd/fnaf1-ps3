#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ppu-types.h>
#include <audio/audio.h>
#include <sys/thread.h>
#include <sys/event_queue.h>
#include <sys/mutex.h>
#define OV_EXCLUDE_STATIC_CALLBACKS
#include <vorbis/vorbisfile.h>
#include "audio.h"
#include "common.h"

#define OUT_RATE 48000
#define MAX_BYTES (6 * 1024 * 1024)
#define MAX_CALL_BYTES (16 * 1024 * 1024)

typedef struct { int16_t *pcm; uint32_t frames, step; int channels; } Sound;  /* step: 16.16 */

static const char *names[SND_COUNT] = {
    "amb_office.wav", "door.wav", "camera.wav", "steps.wav", "knock.wav", "gameover.wav",
    "laugh_secret.wav", "scream_low.wav", "honk.wav", "static.wav", NULL /* голос: .ogg */
};
static Sound sounds[SND_COUNT];
/* по голосу на звук: главный поток пишет запрос, поток микшера читает */
static volatile uint32_t request[SND_COUNT];
static volatile uint32_t stop_request;
static volatile int quit;
static u32 port;
static audioPortConfig port_config;
static sys_event_queue_t queue;
static sys_ipc_key_t key;
static sys_ppu_thread_t thread;
static int ready;
static sys_mutex_t lock;   /* защищает подмену голосовой дорожки */

static uint32_t le32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static int le16(const uint8_t *p) { return p[0] | (p[1] << 8); }

/* WAV: PCM 16 бит, моно или стерео. WAV little-endian, Cell big-endian. */
static int load_wav(Sound *s, const char *name)
{
    char path[256];
    uint8_t hdr[12], ch[8], fmt[16];
    uint32_t size, rate = 0, i, n;
    FILE *f;

    snprintf(path, sizeof(path), "%s%s", DATA_DIR, name);
    f = fopen(path, "rb");
    if (!f)
        return 0;
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4))
        goto fail;

    while (fread(ch, 1, 8, f) == 8) {
        size = le32(ch + 4);
        if (size > MAX_BYTES)
            goto fail;
        if (!memcmp(ch, "fmt ", 4) && size >= 16) {
            if (fread(fmt, 1, 16, f) != 16 || le16(fmt) != 1 || le16(fmt + 14) != 16)
                goto fail;
            s->channels = le16(fmt + 2);
            rate = le32(fmt + 4);
            fseek(f, (long)(size - 16 + (size & 1)), SEEK_CUR);
        } else if (!memcmp(ch, "data", 4)) {
            if (s->channels < 1 || s->channels > 2 || rate < 8000 || rate > 96000)
                goto fail;
            n = size / 2;
            s->pcm = malloc(size ? size : 2);
            if (!s->pcm || fread(s->pcm, 2, n, f) != n)
                goto fail;
            for (i = 0; i < n; i++)
                s->pcm[i] = (int16_t)le16((const uint8_t *)&s->pcm[i]);
            s->frames = n / s->channels;
            s->step = (uint32_t)(((uint64_t)rate << 16) / OUT_RATE);
            fclose(f);
            return s->frames > 0;
        } else {
            fseek(f, (long)(size + (size & 1)), SEEK_CUR);
        }
    }
fail:
    fclose(f);
    free(s->pcm);
    memset(s, 0, sizeof(*s));
    return 0;
}

/* Заглушка, если WAV нет: синтезируем простой узнаваемый звук */
static void synth(Sound *s, int id)
{
    static const int ms[SND_COUNT]   = { 2000, 350, 90, 500, 600, 900, 800, 1200, 250, 800, 0 };
    static const int freq[SND_COUNT] = { 60, 110, 1200, 90, 160, 500, 700, 180, 900, 4000, 1 };
    uint32_t n = (uint32_t)ms[id] * OUT_RATE / 1000, i;
    int period = OUT_RATE / freq[id];

    s->pcm = malloc(n * 2);
    if (!s->pcm)
        return;
    for (i = 0; i < n; i++) {
        int v = ((int)(i % period) < period / 2) ? 3000 : -3000;
        if (id == SND_AMBIENT) v = v / 5 + (int)(rng_next() % 400) - 200;
        if (id == SND_STATIC) v = (int)(rng_next() % 8000) - 4000;
        if (id == SND_LAUGH && (i / 3600) % 2) v = 0;
        if (id == SND_GAMEOVER || id == SND_SCREAM_LOW) v = v * 2 + (int)(rng_next() % 12000) - 6000;
        if (id == SND_STEPS && (i / 6000) % 2) v = 0;
        if (id == SND_KNOCK && (i / 4800) % 2) v = 0;
        s->pcm[i] = (int16_t)v;
    }
    s->frames = n;
    s->channels = 1;
    s->step = 1 << 16;
}

/* Декодирует OGG Vorbis целиком в 16-бит PCM (Cell: big-endian) */
static int load_ogg(Sound *s, const char *name)
{
    char path[256];
    OggVorbis_File vf;
    vorbis_info *info;
    ogg_int64_t total;
    size_t bytes, done = 0;
    int section = 0;
    FILE *f;

    snprintf(path, sizeof(path), "%s%s", DATA_DIR, name);
    f = fopen(path, "rb");
    if (!f)
        return 0;
    if (ov_open(f, &vf, NULL, 0) != 0) {
        fclose(f);
        return 0;
    }
    info = ov_info(&vf, -1);
    total = ov_pcm_total(&vf, -1);
    if (!info || info->channels < 1 || info->channels > 2 || total <= 0 ||
        info->rate < 8000 || info->rate > 96000 ||
        total > MAX_CALL_BYTES / (2 * info->channels))
        goto done;
    bytes = (size_t)total * 2 * info->channels;
    s->pcm = malloc(bytes);
    if (!s->pcm)
        goto done;
    while (done < bytes) {
        long got = ov_read(&vf, (char *)s->pcm + done, (int)(bytes - done), 1, 2, 1, &section);
        if (got <= 0)
            break;
        done += (size_t)got;
    }
    s->channels = info->channels;
    s->frames = (uint32_t)(done / 2 / info->channels);
    s->step = (uint32_t)(((uint64_t)info->rate << 16) / OUT_RATE);
done:
    ov_clear(&vf);          /* закрывает и файл */
    return s->frames > 0;
}

void audio_load_call(int night)
{
    Sound next, old;
    char name[32];
    uint32_t i;

    memset(&next, 0, sizeof(next));
    if (night >= 1 && night <= 5) {
        snprintf(name, sizeof(name), "call_night_%d.ogg", night);
        if (!load_ogg(&next, name)) {
            /* заглушка: "телефонные" гудки, на 5-й ночи низкие */
            int period = night == 5 ? OUT_RATE / 110 : OUT_RATE / 440;
            free(next.pcm);
            next.frames = OUT_RATE * 3;
            next.channels = 1;
            next.step = 1 << 16;
            next.pcm = malloc(next.frames * 2);
            if (!next.pcm)
                next.frames = 0;
            for (i = 0; i < next.frames; i++)
                next.pcm[i] = (i / (OUT_RATE / 2)) % 2 ? 0 : ((int)(i % period) < period / 2 ? 2500 : -2500);
        }
    }
    if (ready) sysMutexLock(lock, 0);
    old = sounds[SND_CALL];
    sounds[SND_CALL] = next;
    if (ready) sysMutexUnlock(lock);
    free(old.pcm);
}

static void mixer(void *arg)
{
    uint64_t pos[SND_COUNT] = { 0 };
    uint32_t seen[SND_COUNT] = { 0 }, seen_stop = 0;
    int active[SND_COUNT] = { 0 };
    float *base = (float *)(u64)port_config.audioDataStart;
    volatile u64 *read_index = (volatile u64 *)(u64)port_config.readIndex;
    sys_event_t event;
    int id, i;

    (void)arg;
    while (!quit) {
        float *out;
        if (sysEventQueueReceive(queue, &event, 100000) != 0)
            continue;
        /* заполняем блок, следующий за тем, что сейчас играет */
        out = base + AUDIO_BLOCK_SAMPLES * 2 * ((*read_index + 1) % AUDIO_BLOCK_8);
        memset(out, 0, AUDIO_BLOCK_SAMPLES * 2 * sizeof(float));
        sysMutexLock(lock, 0);

        if (stop_request != seen_stop) {
            seen_stop = stop_request;
            memset(active, 0, sizeof(active));
        }
        for (id = 0; id < SND_COUNT; id++) {
            const Sound *s = &sounds[id];
            if (request[id] != seen[id]) {
                seen[id] = request[id];
                pos[id] = 0;
                active[id] = 1;
            }
            for (i = 0; active[id] && s->frames && i < AUDIO_BLOCK_SAMPLES; i++) {
                uint32_t p = (uint32_t)(pos[id] >> 16);
                const int16_t *src;
                if (p >= s->frames) {
                    if (id != SND_AMBIENT) { active[id] = 0; break; }
                    pos[id] = 0;
                    p = 0;
                }
                src = s->pcm + p * s->channels;
                out[i * 2] += src[0] / 65536.0f;
                out[i * 2 + 1] += src[s->channels - 1] / 65536.0f;
                pos[id] += s->step;
            }
        }
        sysMutexUnlock(lock);
    }
    sysThreadExit(0);
}

void audio_init(void)
{
    audioPortParam param;
    int i;

    for (i = 0; i < SND_CALL; i++)
        if (!load_wav(&sounds[i], names[i]))
            synth(&sounds[i], i);

    if (audioInit() != 0)
        return;
    memset(&param, 0, sizeof(param));
    param.numChannels = AUDIO_PORT_2CH;
    param.numBlocks = AUDIO_BLOCK_8;
    param.level = 1.0f;
    if (audioPortOpen(&param, &port) != 0)
        goto fail_init;
    if (audioGetPortConfig(port, &port_config) != 0 ||
        audioCreateNotifyEventQueue(&queue, &key) != 0 ||
        audioSetNotifyEventQueue(key) != 0)
        goto fail_port;
    sysEventQueueDrain(queue);
    {
        sys_mutex_attr_t attr;
        sysMutexAttrInitialize(attr);
        if (sysMutexCreate(&lock, &attr) != 0)
            goto fail_port;
    }
    if (audioPortStart(port) != 0)
        goto fail_port;
    if (sysThreadCreate(&thread, mixer, NULL, 500, 0x10000, THREAD_JOINABLE, "mixer") != 0) {
        audioPortStop(port);
        goto fail_port;
    }
    ready = 1;
    return;
fail_port:
    audioPortClose(port);
fail_init:
    audioQuit();
}

void audio_play(int id) { if (id >= 0 && id < SND_COUNT) request[id]++; }

void audio_stop_all(void)
{
    stop_request++;
}

void audio_shutdown(void)
{
    u64 ret;
    int i;
    if (ready) {
        quit = 1;
        sysThreadJoin(thread, &ret);
        audioPortStop(port);
        audioRemoveNotifyEventQueue(key);
        audioPortClose(port);
        audioQuit();
        sysMutexDestroy(lock);
    }
    for (i = 0; i < SND_COUNT; i++)
        free(sounds[i].pcm);
}
