#ifndef AUDIO_H
#define AUDIO_H
enum { MUS_NONE, MUS_MENU, MUS_WALK, MUS_DRIVE, MUS_COPS, MUS_RACE };
enum { SFX_PISTOL, SFX_SMG, SFX_SHOTGUN, SFX_ROCKET, SFX_EXPLODE, SFX_PUNCH, SFX_SWISH, SFX_CRASH, SFX_CASH, SFX_CLICK, SFX_EMPTY, SFX_FLAME, SFX_HIT, SFX_HORN, SFX_BEEP, SFX_GO, SFX_BELL, SFX_CHEER, SFX_FLAG, SFX_TRAINHORN, SFX_N };
void sfx_play(int id,float vol);  /* one-shot effect */
void sfx_engine(float x);         /* 0 = off, 0..1 engine revs */
void sfx_siren(float v);          /* 0 = off, 0..1 loudness */
void audio_sfx_volume(int v);
/* race night: on 0/1, your revs 0..1, how loud and how fast the other cars are, which side they are on (-1 left, 1 right), crowd 0..1 */
void sfx_race(float on,float rev,float pack,float pack_rev,float pan,float crowd);
void audio_skip(void);            /* next radio track */
void audio_init(const char*self);            /* starts the music thread (PSP only; no-op on host) */
void audio_mode(int mode);        /* what the game wants playing; fades between modes */
void audio_volume(int v);         /* 0..10 */
void audio_shutdown(void);
#endif
