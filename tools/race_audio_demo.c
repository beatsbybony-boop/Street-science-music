/* Renders the race-night sounds to a WAV file with the game's own mixer:
   gcc -Isrc tools/race_audio_demo.c -lm -o demo && ./demo race-sounds.wav */
#include <stdio.h>
#include "../src/audio.c"
int main(int argc,char**argv){
  static short pcm[44100*22*2]; int at=0; sfx_synth();
  while(at+512<=44100*22){ float t=at/44100.0f, t1=(at+512)/44100.0f;
#define AT(x) (t<=(x)&&t1>(x))
    if(AT(1.0f)||AT(2.0f)||AT(3.0f)) sfx_play(SFX_BEEP,1);
    if(AT(4.0f)){ sfx_play(SFX_GO,1); sfx_play(SFX_CHEER,1); }
    if(AT(14.0f)) sfx_play(SFX_BELL,1);
    if(AT(19.0f)){ sfx_play(SFX_FLAG,1); sfx_play(SFX_CHEER,1); }
    float rev=t<4?((t>1.4f&&t<1.8f)||(t>2.4f&&t<2.9f)?0.75f:0.18f): t<9?0.25f+0.75f*(t-4)/5: t<19?0.82f+0.18f*sinf((t-9)*2.1f): 1.0f-(t-19)*0.28f;
    float pack=t<4?0.45f:0.35f+0.45f*(0.5f+0.5f*sinf(t*1.3f)), pan=sinf(t*0.9f);
    sfx_race(1,rev,pack,t<4?0.18f:rev*0.95f,pan,t<4?0.6f:0.8f); sfx_mix(pcm+at*2,512); at+=512; }
  FILE*f=fopen(argc>1?argv[1]:"race-sounds.wav","wb"); if(!f) return 1;
  unsigned n=(unsigned)at*4, v; unsigned short h;
  fwrite("RIFF",1,4,f); v=36+n; fwrite(&v,4,1,f); fwrite("WAVEfmt ",1,8,f); v=16; fwrite(&v,4,1,f); h=1; fwrite(&h,2,1,f); h=2; fwrite(&h,2,1,f); v=44100; fwrite(&v,4,1,f); v=176400; fwrite(&v,4,1,f); h=4; fwrite(&h,2,1,f); h=16; fwrite(&h,2,1,f);
  fwrite("data",1,4,f); fwrite(&n,4,1,f); fwrite(pcm,1,n,f); fclose(f); return 0; }
