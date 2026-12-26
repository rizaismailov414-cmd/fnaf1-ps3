#ifndef AUDIO_H
#define AUDIO_H
enum { SND_AMBIENT, SND_DOOR, SND_CAMERA, SND_STEPS, SND_KNOCK, SND_GAMEOVER, SND_COUNT };
void audio_init(void);      /* при любой ошибке игра идёт без звука */
void audio_play(int id);    /* SND_AMBIENT зацикливается */
void audio_stop_all(void);
void audio_shutdown(void);
#endif
