#ifndef AUDIO_H
#define AUDIO_H
enum { MUS_NONE, MUS_MENU, MUS_WALK, MUS_DRIVE, MUS_COPS };
void audio_init(const char*self);            /* starts the music thread (PSP only; no-op on host) */
void audio_mode(int mode);        /* what the game wants playing; fades between modes */
void audio_volume(int v);         /* 0..10 */
void audio_shutdown(void);
#endif
