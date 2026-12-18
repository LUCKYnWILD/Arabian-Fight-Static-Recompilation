/* The game in a window (built with /DPLAY) */
#ifndef PLAY_H
#define PLAY_H
void play_init(void);
void play_frame(void);     /* once a frame: show it, read the controls, keep to 60 a second */
#endif
