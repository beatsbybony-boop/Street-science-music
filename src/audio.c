/* MP3 music streamer for PSP. The soundtrack is music.bin (made by tools/pack_music.py), kept in the same folder as EBOOT.PBP. */
#include "audio.h"
#include <math.h>
#include <stdlib.h>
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
/* race-night tones and the cheer are made as they play: the PSP has no memory to spare for recordings of them */
static float jing_t,jing_v,cheer_t=9,cheer_v; static int jing=-1;
static float jingle(void){
  float t=jing_t; jing_t+=1.0f/44100.0f;
  if(jing==SFX_TRAINHORN){ if(t>1.8f){ jing=-1; return 0; } float e=t<0.08f?t/0.08f:t>1.45f?(1.8f-t)/0.35f:1.0f, v=0; static const float nt[3]={277,330,415}; for(int k=0;k<3;k++){ float a=6.2831853f*nt[k]*t; v+=sinf(a)+0.5f*sinf(2*a)+0.25f*sinf(3*a); } return v*0.14f*e*jing_v; }
  if(jing==SFX_BEEP){ if(t>0.22f){ jing=-1; return 0; } return sinf(6.2831853f*700*t)*expf(-t*7)*0.5f*jing_v; }
  if(jing==SFX_GO){ if(t>0.75f){ jing=-1; return 0; } return sinf(6.2831853f*1400*t)*expf(-t*2.2f)*0.6f*jing_v; }
  if(jing==SFX_BELL){ if(t>1.4f){ jing=-1; return 0; } float u=fmodf(t,0.28f), e=expf(-u*9.0f)*(t<1.12f?1.0f:expf(-(t-1.12f)*12.0f)); return (sinf(6.2831853f*1046*t)*0.6f+sinf(6.2831853f*1568*t)*0.3f+sinf(6.2831853f*2637*t)*0.15f)*e*0.55f*jing_v; }
  if(t>1.3f){ jing=-1; return 0; }
  { static const float nt[4]={523,659,784,1047}; int k=(int)(t/0.16f); if(k>3)k=3; float u=t-k*0.16f, e=k<3?expf(-u*6.0f):expf(-u*2.5f); if(u<0.005f) e*=u/0.005f; float ph=6.2831853f*nt[k]*t; return (sinf(ph)+0.4f*sinf(ph*2)+0.2f*sinf(ph*3))*e*0.32f*jing_v; } }
static float cheering(void){
  static float lo,hi; float t=cheer_t; if(t>2.0f) return 0; cheer_t+=1.0f/44100.0f;
  float e=t<0.35f?t/0.35f:expf(-(t-0.35f)*1.5f); float x=rnd(); lo+=0.16f*(x-lo); hi+=0.025f*(lo-hi); return (lo-hi)*(1.0f+0.35f*sinf(t*41.0f)*sinf(t*7.3f))*e*1.6f*cheer_v; }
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
static volatile float r_on,r_rev,r_pack,r_prev,r_pan,r_crowd,g_duck=1.0f;
void sfx_play(int id,float vol){ int n=(q_h+1)&15; if(n==q_t) return; q_id[q_h]=id; q_vol[q_h]=vol; q_h=n; }
void sfx_engine(float x){ g_eng=x; } void sfx_siren(float v){ g_sir=v; } void audio_sfx_volume(int v){ if(v<0)v=0; if(v>10)v=10; g_sfxvol=v; }
void sfx_race(float on,float rev,float pack,float pack_rev,float pan,float crowd){ r_on=on; r_rev=rev; r_pack=pack; r_prev=pack_rev; r_pan=pan; r_crowd=crowd; g_duck=on>0?0.45f:1.0f; }
/* a sprint car's V8: firing pulses with a half-speed lope, pushed into clipping for the bark */
typedef struct { float a,b,c,lp; } V8;
static float saw(float*p,float f){ *p+=f/44100.0f; if(*p>=1) *p-=1; return *p*2.0f-1.0f; }
static float v8(V8*e,float rev,float detune){ float f=(62.0f+rev*330.0f)*detune;
  float fire=saw(&e->a,f), half=saw(&e->b,f*0.5f), edge=e->a<0.3f?1.0f:-0.43f, lope=saw(&e->c,f*0.125f);
  float x=(fire*0.7f+half*0.55f+edge*0.45f+rnd()*(e->a<0.45f?0.35f:0.05f))*(1.0f+lope*(0.35f-0.25f*rev));
  x=x*2.4f/(1.0f+fabsf(x*2.4f)); e->lp+=(0.18f+0.4f*rev)*(x-e->lp); return e->lp; }
/* n stereo frames at 44100 Hz */
static void sfx_mix(short*out,int n){
  static float s_ep,s_ep2,s_sp,s_lfo,s_es,s_ss,s_ey; static V8 me,p1,p2; static float on,rv,pk,pv,pan,cr,clo,chi,swell;
  while(q_t!=q_h){ int id=q_id[q_t]; float v=q_vol[q_t]; q_t=(q_t+1)&15; if(id==SFX_CHEER){ cheer_t=0; cheer_v=v; continue; } if(id==SFX_BEEP||id==SFX_GO||id==SFX_BELL||id==SFX_FLAG||id==SFX_TRAINHORN){ jing=id; jing_t=0; jing_v=v; continue; } if(id<0||id>=SFX_N||!sfx_len[id]) continue; int k=0,best=0; float bp=-1; for(k=0;k<10;k++){ if(vc[k].vol<=0){ best=k; bp=1e9f; break; } if(vc[k].pos>bp){ bp=vc[k].pos; best=k; } } vc[best].id=id; vc[best].pos=0; vc[best].vol=v*sfx_gain[id]; }
  float master=g_sfxvol/10.0f; float et=g_eng, st=g_sir, ot=r_on, rt=r_rev, kt=r_pack, vt=r_prev, nt=r_pan, ct=r_crowd;
  /* work on locals: these change 44100 times a second */
  float ep=s_ep,ep2=s_ep2,sp=s_sp,lfo=s_lfo,es=s_es,ss=s_ss,ey=s_ey;
  /* race levels move once per block, and snap to zero so they never decay into denormals */
  on+=(ot-on)*0.34f; rv+=(rt-rv)*0.23f; pk+=(kt-pk)*0.14f; pv+=(vt-pv)*0.14f; pan+=(nt-pan)*0.14f; cr+=(ct-cr)*0.05f;
  if(ot==0&&on<0.01f) on=0; if(kt==0&&pk<0.01f) pk=0; if(ct==0&&cr<0.01f) cr=0;
  int live=0; for(int k=0;k<10;k++) if(vc[k].vol>0) live=1;
  for(int i=0;i<n;i++){ float m=0;
    if(live) for(int k=0;k<10;k++) if(vc[k].vol>0){ int p=(int)vc[k].pos; if(p>=sfx_len[vc[k].id]){ vc[k].vol=0; continue; } m+=sfx_buf[vc[k].id][p]*vc[k].vol/32768.0f; vc[k].pos+=0.5f; }
    es+=(et-es)*0.0003f; ss+=(st-ss)*0.0005f;
    if(es>0.01f){ float fr=26+es*95; ep+=fr/44100.0f; if(ep>1) ep-=1; ep2+=fr*2.01f/44100.0f; if(ep2>1) ep2-=1; ey+=0.3f*(rnd()-ey); m+=((ep*2-1)*0.5f+(ep2<0.5f?0.5f:-0.5f)*0.35f+ey*0.4f)*0.16f*(0.35f+es*0.65f); }
    if(ss>0.01f){ lfo+=0.7f/44100.0f; if(lfo>1) lfo-=1; float f=780+(lfo<0.5f?lfo*2:2-lfo*2)*420; sp+=f/44100.0f; if(sp>1) sp-=1; float w=sinf(sp*6.2831853f); m+=(w+0.3f*sinf(sp*12.566f))*0.16f*ss; }
    if(jing>=0) m+=jingle();
    if(cheer_t<=2.0f) m+=cheering();
    float l=m,r=m;
    if(on>0.01f){ float mine=v8(&me,rv,1.0f)*(0.20f+0.14f*rv)*on; l+=mine; r+=mine;
      if(pk>0.01f){ float o=(v8(&p1,pv,1.07f)+v8(&p2,pv*0.92f,0.93f))*0.17f*pk; l+=o*(1.0f-0.7f*pan); r+=o*(1.0f+0.7f*pan); } }
    if(cr>0.01f){ float x=rnd(); clo+=0.16f*(x-clo); chi+=0.025f*(clo-chi); swell+=0.33f/44100.0f; if(swell>1) swell-=1; float c=(clo-chi)*cr*(0.17f+0.05f*(swell<0.5f?swell*2:2-swell*2)); l+=c; r+=c; }
    l*=master; r*=master; if(l>0.95f) l=0.95f; if(l<-0.95f) l=-0.95f; if(r>0.95f) r=0.95f; if(r<-0.95f) r=-0.95f; out[i*2]=(short)(l*32000); out[i*2+1]=(short)(r*32000); }
  if(et==0&&es<0.005f) es=0; if(st==0&&ss<0.005f) ss=0;
  s_ep=ep; s_ep2=ep2; s_sp=sp; s_lfo=lfo; s_es=es; s_ss=ss; s_ey=ey; }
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
static FILE*mf; static unsigned pack_base, tab_off[32], tab_sz[32]; static unsigned cur_base;
static int fill(int h,FILE*f){ unsigned char*dst; int want=0,pos=0; if(sceMp3GetInfoToAddStreamData(h,(void*)&dst,(void*)&want,(void*)&pos)<0) return -1;
  if(fseek(f,cur_base+pos,SEEK_SET)!=0) return -1; int n=(int)fread(dst,1,want,f); if(n<0) n=0; if(sceMp3NotifyAddStreamData(h,n)<0) return -1; return n; }
static int music_thread(SceSize a,void*b){
  int ch=sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL,1152,PSP_AUDIO_FORMAT_STEREO); if(ch<0){ printf("MUSIC: no audio channel %d\n",ch); return 0; }
  int cur_mode=MUS_NONE,last=0; float gain=0; int blocks=0;
  while(g_run){
    int want=g_mode; if(want==MUS_NONE){ sceKernelDelayThread(50000); cur_mode=MUS_NONE; continue; }
    int tr=pick(want,last); last=tr; char path[48]; snprintf(path,48,"track%02d",tr);
    FILE*f=mf; if(!f||tab_sz[tr]==0){ printf("MUSIC: missing %s\n",path); sceKernelDelayThread(500000); if(!g_run) break; if(g_mode==want) { g_mode=MUS_NONE; } continue; }
    cur_base=pack_base+tab_off[tr]; int sz=(int)tab_sz[tr];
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
      int vol=(int)(gain*g_duck*g_vol*(PSP_AUDIO_VOLUME_MAX/10)); if(vol>PSP_AUDIO_VOLUME_MAX) vol=PSP_AUDIO_VOLUME_MAX;
      sceAudioSetChannelDataLen(ch,n/4); sceAudioOutputBlocking(ch,vol,pcm);
      if(++blocks==40) printf("MUSIC: decoding ok, %d blocks, gain %.2f\n",blocks,gain);
    }
    sceMp3ReleaseMp3Handle(h); 
  }
  sceAudioChRelease(ch); return 0; }

static int sfx_thread(SceSize a,void*b){
  int ch=sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL,512,PSP_AUDIO_FORMAT_STEREO); if(ch<0) return 0; static short out[512*2] __attribute__((aligned(64)));
  while(g_run){ sfx_mix(out,512);
    sceAudioOutputBlocking(ch,PSP_AUDIO_VOLUME_MAX,out); { static int nb; if(++nb==60) printf("SFX: mixer running, %d sounds synthesized\n",SFX_N); } }
  sceAudioChRelease(ch); return 0; }
static int open_pack(const char*self){
  char path[256]; path[0]=0; const char*cut=self?strrchr(self,'/'):NULL;
  if(cut && (size_t)(cut-self)+sizeof "/music.bin"<sizeof path){ int n=(int)(cut-self)+1; memcpy(path,self,n); strcpy(path+n,"music.bin"); }
  const char*cand[2]={path,"music.bin"};
  for(int i=0;i<2;i++){ if(!cand[i][0]) continue; FILE*f=fopen(cand[i],"rb"); if(!f) continue;
    unsigned char t[8+32*8]; if(fread(t,1,sizeof t,f)!=sizeof t||memcmp(t,"SSMU",4)){ fclose(f); continue; }
    for(int k=0;k<32;k++){ tab_off[k]=*(unsigned*)(t+8+k*8); tab_sz[k]=*(unsigned*)(t+12+k*8); }
    pack_base=0; mf=f; printf("MUSIC: pack found in %s\n",cand[i]); return 1; }
  printf("MUSIC: music.bin not found, playing without the soundtrack\n"); return 0; }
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
void audio_skip(void){}
void audio_init(const char*self){} void audio_mode(int m){} void audio_volume(int v){} void audio_shutdown(void){}
#endif
