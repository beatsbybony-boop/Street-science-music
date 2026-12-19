/* MP3 music streamer for PSP. Tracks live in music/trackNN.mp3 next to the EBOOT. */
#include "audio.h"
#ifdef __PSP__
#include <math.h>
#endif
#ifdef __PSP__
#include <pspkernel.h>
#include <pspaudio.h>
#include <pspmp3.h>
#include <psputility.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static volatile int g_skip=0; static volatile int g_mode=MUS_NONE, g_run=0, g_vol=8;
static const int walk_t[]={4}, drive_t[]={6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21};
static int pick(int mode,int last){
  if(mode==MUS_MENU) return 2; if(mode==MUS_COPS) return 5; if(mode==MUS_WALK) return 4; if(mode==MUS_RACE) return 3;
  const int*l=mode==MUS_WALK?walk_t:drive_t; int n=mode==MUS_WALK?1:16; int t; int tries=0;
  do{ t=l[rand()%n]; }while(t==last&&tries++<8); return t; }
static char mp3buf[16*1024] __attribute__((aligned(64)));
static short pcmbuf[16*(1152/2)] __attribute__((aligned(64)));
static FILE*mf; static unsigned psar_base, tab_off[32], tab_sz[32]; static unsigned cur_base;
static int fill(int h,FILE*f){ unsigned char*dst; int want=0,pos=0; if(sceMp3GetInfoToAddStreamData(h,(void*)&dst,(void*)&want,(void*)&pos)<0) return -1;
  if(fseek(f,cur_base+pos,SEEK_SET)!=0) return -1; int n=(int)fread(dst,1,want,f); if(n<0) n=0; if(sceMp3NotifyAddStreamData(h,n)<0) return -1; return n; }
static int music_thread(SceSize a,void*b){
  int ch=sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL,1152,PSP_AUDIO_FORMAT_STEREO); if(ch<0){ printf("MUSIC: no audio channel %d\n",ch); return 0; }
  int cur_mode=MUS_NONE,last=0; float gain=0; int blocks=0;
  while(g_run){
    int want=g_mode; if(want==MUS_NONE){ sceKernelDelayThread(50000); cur_mode=MUS_NONE; continue; }
    int tr=pick(want,last); last=tr; char path[48]; snprintf(path,48,"track%02d",tr);
    FILE*f=mf; if(!f||tab_sz[tr]==0){ printf("MUSIC: missing %s\n",path); sceKernelDelayThread(500000); if(!g_run) break; if(g_mode==want) { g_mode=MUS_NONE; } continue; }
    cur_base=psar_base+tab_off[tr]; int sz=(int)tab_sz[tr];
    SceMp3InitArg arg; memset(&arg,0,sizeof arg); arg.mp3StreamStart=0; arg.mp3StreamEnd=sz; arg.mp3Buf=(void*)mp3buf; arg.mp3BufSize=sizeof mp3buf; arg.pcmBuf=(void*)pcmbuf; arg.pcmBufSize=sizeof pcmbuf;
    int h=sceMp3ReserveMp3Handle(&arg); if(h<0){ printf("MUSIC: reserve failed %08x\n",h); sceKernelDelayThread(500000); continue; }
    fill(h,f); int r=sceMp3Init(h); if(r<0){ printf("MUSIC: init failed %08x\n",r); sceMp3ReleaseMp3Handle(h); sceKernelDelayThread(500000); continue; }
    sceMp3SetLoopNum(h,0); printf("MUSIC: playing %s mode %d\n",path,want); cur_mode=want; int fade_out=0; blocks=0;
    while(g_run){
      if(g_mode!=cur_mode||g_skip){ fade_out=1; g_skip=0; }
      float target=fade_out?0.0f:1.0f; if(gain<target){ gain+=0.012f; if(gain>target) gain=target; } else if(gain>target){ gain-=0.03f; if(gain<target) gain=target; }
      if(fade_out&&gain<=0.0f) break;
      if(sceMp3CheckStreamDataNeeded(h)>0) fill(h,f);
      short*pcm=0; int n=sceMp3Decode(h,(void*)&pcm); if(n<=0) break;
      int vol=(int)(gain*g_vol*(PSP_AUDIO_VOLUME_MAX/10)); if(vol>PSP_AUDIO_VOLUME_MAX) vol=PSP_AUDIO_VOLUME_MAX;
      sceAudioSetChannelDataLen(ch,n/4); sceAudioOutputBlocking(ch,vol,pcm);
      if(++blocks==40) printf("MUSIC: decoding ok, %d blocks, gain %.2f\n",blocks,gain);
    }
    sceMp3ReleaseMp3Handle(h); 
  }
  sceAudioChRelease(ch); return 0; }

/* ---------------- sound effects: synthesized at start-up, mixed on their own channel ---------------- */
#define SR 22050
#define MAXLEN (SR*2)
static short *sfx_buf[SFX_N]; static int sfx_len[SFX_N]; static float sfx_gain[SFX_N];
static unsigned rs=12345u; static float rnd(void){ rs=rs*1664525u+1013904223u; return ((rs>>9)&0xFFFF)/32768.0f-1.0f; }
static void gen(int id,float secs,float decay,float lp,float f0,float f1,float thump,float noise,float gain){
  int n=(int)(secs*SR); if(n>MAXLEN) n=MAXLEN; short*b=(short*)malloc(n*sizeof(short)); if(!b){ sfx_len[id]=0; return; }
  float y=0,ph=0; for(int i=0;i<n;i++){ float t=(float)i/SR, e=expf(-t*decay); y+=lp*(rnd()-y); float fr=f0+(f1-f0)*(t/secs); ph+=6.2831853f*fr/SR;
    float v=(y*noise+sinf(ph)*thump)*e; if(t<0.002f) v*=t/0.002f; if(v>1)v=1; if(v<-1)v=-1; b[i]=(short)(v*30000); }
  sfx_buf[id]=b; sfx_len[id]=n; sfx_gain[id]=gain; }
static void sfx_synth(void){
  gen(SFX_PISTOL,0.28f,16,0.55f,180,60,0.5f,1.0f,0.8f);
  gen(SFX_SMG,0.14f,28,0.6f,200,80,0.4f,1.0f,0.6f);
  gen(SFX_SHOTGUN,0.55f,9,0.35f,110,40,0.9f,1.0f,1.0f);
  gen(SFX_ROCKET,0.7f,4,0.12f,90,200,0.2f,1.0f,0.7f);
  gen(SFX_EXPLODE,1.6f,2.8f,0.07f,60,25,0.8f,1.0f,1.0f);
  gen(SFX_PUNCH,0.14f,30,0.2f,140,50,0.9f,0.4f,0.8f);
  gen(SFX_SWISH,0.22f,12,0.3f,0,0,0,1.0f,0.35f);
  gen(SFX_CRASH,0.5f,7,0.3f,100,50,0.5f,1.0f,0.9f);
  gen(SFX_CASH,0.32f,6,0.9f,1500,2200,0.6f,0.05f,0.5f);
  gen(SFX_CLICK,0.05f,60,0.8f,900,500,0.6f,0.2f,0.4f);
  gen(SFX_EMPTY,0.06f,50,0.6f,500,300,0.7f,0.3f,0.5f);
  gen(SFX_FLAME,0.35f,5,0.18f,0,0,0,1.0f,0.45f);
  gen(SFX_HIT,0.16f,26,0.5f,260,90,0.7f,0.6f,0.6f);
  gen(SFX_HORN,0.55f,1.5f,0.9f,330,330,0.9f,0.0f,0.4f); }
typedef struct { int id; float pos,vol; } Voice;
static Voice vc[10]; static volatile int q_id[16]; static volatile float q_vol[16]; static volatile int q_h,q_t;
static volatile float g_eng=0,g_sir=0; static volatile int g_sfxvol=8;
void sfx_play(int id,float vol){ int n=(q_h+1)&15; if(n==q_t) return; q_id[q_h]=id; q_vol[q_h]=vol; q_h=n; }
void sfx_engine(float x){ g_eng=x; } void sfx_siren(float v){ g_sir=v; } void audio_sfx_volume(int v){ if(v<0)v=0; if(v>10)v=10; g_sfxvol=v; }
static int sfx_thread(SceSize a,void*b){
  int ch=sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL,512,PSP_AUDIO_FORMAT_STEREO); if(ch<0) return 0; static short out[512*2] __attribute__((aligned(64)));
  float ep=0,ep2=0,sp=0,lfo=0,es=0,ss=0,ey=0;
  while(g_run){
    while(q_t!=q_h){ int id=q_id[q_t]; float v=q_vol[q_t]; q_t=(q_t+1)&15; if(id<0||id>=SFX_N||!sfx_len[id]) continue; int k=0,best=0; float bp=-1; for(k=0;k<10;k++){ if(vc[k].vol<=0){ best=k; bp=1e9f; break; } if(vc[k].pos>bp){ bp=vc[k].pos; best=k; } } vc[best].id=id; vc[best].pos=0; vc[best].vol=v*sfx_gain[id]; }
    float master=g_sfxvol/10.0f; float et=g_eng, st=g_sir;
    for(int i=0;i<512;i++){ float m=0;
      for(int k=0;k<10;k++) if(vc[k].vol>0){ int p=(int)vc[k].pos; if(p>=sfx_len[vc[k].id]){ vc[k].vol=0; continue; } m+=sfx_buf[vc[k].id][p]*vc[k].vol/32768.0f; vc[k].pos+=0.5f; }
      es+=(et-es)*0.0003f; ss+=(st-ss)*0.0005f;
      if(es>0.01f){ float fr=26+es*95; ep+=fr/44100.0f; if(ep>1) ep-=1; ep2+=fr*2.01f/44100.0f; if(ep2>1) ep2-=1; ey+=0.3f*(rnd()-ey); m+=((ep*2-1)*0.5f+(ep2<0.5f?0.5f:-0.5f)*0.35f+ey*0.4f)*0.16f*(0.35f+es*0.65f); }
      if(ss>0.01f){ lfo+=0.7f/44100.0f; if(lfo>1) lfo-=1; float f=780+(lfo<0.5f?lfo*2:2-lfo*2)*420; sp+=f/44100.0f; if(sp>1) sp-=1; float w=sinf(sp*6.2831853f); m+=(w+0.3f*sinf(sp*12.566f))*0.16f*ss; }
      m*=master; if(m>0.95f) m=0.95f; if(m<-0.95f) m=-0.95f; short sv=(short)(m*32000); out[i*2]=sv; out[i*2+1]=sv; }
    sceAudioOutputBlocking(ch,PSP_AUDIO_VOLUME_MAX,out); { static int nb; if(++nb==60) printf("SFX: mixer running, %d sounds synthesized\n",SFX_N); } }
  sceAudioChRelease(ch); return 0; }
static int open_pack(const char*self){ const char*cand[3]={self,"EBOOT.PBP","./EBOOT.PBP"}; for(int i=0;i<3;i++){ if(!cand[i]) continue; FILE*f=fopen(cand[i],"rb"); if(!f) continue; unsigned char h[0x28]; if(fread(h,1,0x28,f)!=0x28||memcmp(h+1,"PBP",3)){ fclose(f); continue; } unsigned po=*(unsigned*)(h+0x24); unsigned char t[8+32*8]; if(fseek(f,po,SEEK_SET)||fread(t,1,sizeof t,f)!=sizeof t||memcmp(t,"SSMU",4)){ fclose(f); continue; } for(int k=0;k<32;k++){ tab_off[k]=*(unsigned*)(t+8+k*8); tab_sz[k]=*(unsigned*)(t+12+k*8); } psar_base=po; mf=f; printf("MUSIC: pack found in %s\n",cand[i]); return 1; } printf("MUSIC: no embedded music pack\n"); return 0; }
void audio_init(const char*self){
  if(g_run) return; if(!open_pack(self)){ }
  if(sceUtilityLoadModule(PSP_MODULE_AV_AVCODEC)<0||sceUtilityLoadModule(PSP_MODULE_AV_MP3)<0){ printf("MUSIC: codec modules failed\n"); return; }
  if(sceMp3InitResource()<0){ printf("MUSIC: mp3 resource failed\n"); return; }
  sfx_synth();
  g_run=1; { int t2=sceKernelCreateThread("sfx",sfx_thread,0x17,0x8000,PSP_THREAD_ATTR_USER,NULL); if(t2>=0) sceKernelStartThread(t2,0,NULL); }
  int t=sceKernelCreateThread("music",music_thread,0x18,0x10000,PSP_THREAD_ATTR_USER,NULL); if(t>=0) sceKernelStartThread(t,0,NULL); else g_run=0; }
void audio_mode(int m){ g_mode=m; }
void audio_skip(void){ g_skip=1; }
void audio_volume(int v){ if(v<0)v=0; if(v>10)v=10; g_vol=v; }
void audio_shutdown(void){ g_run=0; }
#else
void audio_skip(void){} void sfx_play(int id,float v){} void sfx_engine(float x){} void sfx_siren(float v){} void audio_sfx_volume(int v){}
void audio_init(const char*self){} void audio_mode(int m){} void audio_volume(int v){} void audio_shutdown(void){}
#endif
