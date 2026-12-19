/* MP3 music streamer for PSP. Tracks live in music/trackNN.mp3 next to the EBOOT. */
#include "audio.h"
#ifdef __PSP__
#include <pspkernel.h>
#include <pspaudio.h>
#include <pspmp3.h>
#include <psputility.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static volatile int g_mode=MUS_NONE, g_run=0, g_vol=8;
static const int walk_t[]={3,4,6,7,8,9}, drive_t[]={10,11,12,13,14,15,16,17,18,19,20,21,3,4,6,7,8,9};
static int pick(int mode,int last){
  if(mode==MUS_MENU) return 2; if(mode==MUS_COPS) return 5;
  const int*l=mode==MUS_WALK?walk_t:drive_t; int n=mode==MUS_WALK?6:18; int t; int tries=0;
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
      if(g_mode!=cur_mode) fade_out=1;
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
static int open_pack(const char*self){ const char*cand[3]={self,"EBOOT.PBP","./EBOOT.PBP"}; for(int i=0;i<3;i++){ if(!cand[i]) continue; FILE*f=fopen(cand[i],"rb"); if(!f) continue; unsigned char h[0x28]; if(fread(h,1,0x28,f)!=0x28||memcmp(h+1,"PBP",3)){ fclose(f); continue; } unsigned po=*(unsigned*)(h+0x24); unsigned char t[8+32*8]; if(fseek(f,po,SEEK_SET)||fread(t,1,sizeof t,f)!=sizeof t||memcmp(t,"SSMU",4)){ fclose(f); continue; } for(int k=0;k<32;k++){ tab_off[k]=*(unsigned*)(t+8+k*8); tab_sz[k]=*(unsigned*)(t+12+k*8); } psar_base=po; mf=f; printf("MUSIC: pack found in %s\n",cand[i]); return 1; } printf("MUSIC: no embedded music pack\n"); return 0; }
void audio_init(const char*self){
  if(g_run) return; if(!open_pack(self)) return;
  if(sceUtilityLoadModule(PSP_MODULE_AV_AVCODEC)<0||sceUtilityLoadModule(PSP_MODULE_AV_MP3)<0){ printf("MUSIC: codec modules failed\n"); return; }
  if(sceMp3InitResource()<0){ printf("MUSIC: mp3 resource failed\n"); return; }
  g_run=1; int t=sceKernelCreateThread("music",music_thread,0x18,0x10000,PSP_THREAD_ATTR_USER,NULL); if(t>=0) sceKernelStartThread(t,0,NULL); else g_run=0; }
void audio_mode(int m){ g_mode=m; }
void audio_volume(int v){ if(v<0)v=0; if(v>10)v=10; g_vol=v; }
void audio_shutdown(void){ g_run=0; }
#else
void audio_init(const char*self){} void audio_mode(int m){} void audio_volume(int v){} void audio_shutdown(void){}
#endif
