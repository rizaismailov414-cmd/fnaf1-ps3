#ifndef GAMEOVER_H
#define GAMEOVER_H
/* pump() обрабатывает системные события; 0 - пользователь выходит в XMB */
void gameover_play(int (*pump)(void));      /* обычный проигрыш */
void gameover_phantom(int (*pump)(void));   /* после него игра закрывается */
#endif
