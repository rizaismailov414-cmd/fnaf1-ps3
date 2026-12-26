#ifndef VIDEO_H
#define VIDEO_H
int video_init(void);      /* 1 - успех */
void video_present(void);  /* gfx_fb -> буфер RSX + flip */
void video_shutdown(void);
#endif
