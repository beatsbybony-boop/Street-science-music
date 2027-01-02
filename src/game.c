#include <malloc.h>
#include <stdlib.h>
#include "cine.h"
#include "prof.h"
#include "world.h"
#include "model.h"
#include "sprint.h"
#include "game.h"
#include "audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define N_CARS 28
#define N_PEDS 22
#define N_GOODS 7
enum { AI_PARKED, AI_TRAFFIC, AI_PLAYER, AI_COP, AI_WRECK, AI_RACER, AI_CHASER };
static void cops_shoot(void*c,float dt,float dist);
typedef struct { int kind, ai, used; V3 p; float yaw, v, steer, spin, hp, roll, pitch; int na, nb; float t, wait; uint32_t col; int mdl; float lane; float flash; float wreck_t; float shoot; } Car;
#define NPC_N 19
#ifndef NPC_NEAR_D
#define NPC_NEAR_D 3
#endif
#ifndef NPC_FAR_D
#define NPC_FAR_D 0
#endif
#ifndef NPC_USE
#define NPC_USE 18
#endif
/* three townsmen wear photo textures; they take these outfit slots and turn up a little more often */
#define NPC_PHOTOS 12
static const int npc_photo[NPC_PHOTOS]={0,4,5,1,2,3,6,7,8,9,10,11};   /* townsfolk whose looks come from photo sheets */
typedef struct { int used; V3 p; float yaw, walk, hp, turn, down, speed; int look; int cloth; int flee; int keep; float face; } Ped;   /* face: the way he is drawn, turning smoothly toward yaw */
static const char *good_name[N_GOODS]={"COKE","SPEED","ACID","SHROOMS","WEED","LUDES","HEROIN"};
static const int glo[N_GOODS]={15000,1500,1000,600,300,10,5000}, ghi[N_GOODS]={29000,4400,4400,1500,900,60,14000};
static const uint8_t gbias[6][N_GOODS]={{100,100,100,100,100,100,100},{105,135,90,100,95,100,115},{95,100,100,110,125,90,90},{125,90,130,100,100,100,105},{80,95,95,90,85,130,125},{100,85,90,75,80,80,80}};
#define N_MODELS 38
#define MDL_TOWN_POLICE 19
#define MDL_POLICE 15
#define MDL_LOW 16
#define SLADE 8   /* driver / livery number of Tommy Slade */
#define MDL_SPRINT 100   /* Car.mdl from here up is a sprint car, one per livery */
#define PLAYER_MDL (MDL_SPRINT+0)
static CarModel models[N_MODELS], models_far[N_MODELS], spr[SPRINT_N], spr_far[SPRINT_N];
#define SPR_TEX(n) extern const uint8_t sprint_tex##n[]; extern const uint32_t sprint_tex##n##_pal[];
SPR_TEX(0) SPR_TEX(1) SPR_TEX(2) SPR_TEX(3) SPR_TEX(4) SPR_TEX(5) SPR_TEX(6) SPR_TEX(7) SPR_TEX(8)
static Humanoid bony, npc[NPC_N], npc_far[NPC_N];
static Mesh tree_far_m, tree_m, lamp_m, hydrant_m, speedway_m;
#define OVS 12
static Mesh oval_m[OVS], clay_m[OVS];
extern const uint8_t clay_atlas[]; extern const uint32_t clay_atlas_pal[];
static Car cars[N_CARS]; static Ped peds[N_PEDS];
static struct { V3 p; float yaw, hp; int car; float punch; int dead; float dead_t; float walk; } pl;
enum { W_FIST, W_BAT, W_PISTOL, W_SMG, W_SHOTGUN, W_FLAME, W_ROCKET, W_N };
typedef struct { int cash, debt, day, inv[N_GOODS], price[6][N_GOODS], last_spot, space, ended; int wh[W_N], wa[W_N]; } GameState;
static GameState G;
static const char *wname[W_N]={"FISTS","BAT","PISTOL","SMG","SHOTGUN","FLAMETHROWER","ROCKET LAUNCHER"};
static const int wprice[W_N]={0,150,300,900,1200,1800,2500}, wpack[W_N]={0,0,12,30,8,100,3}, wapr[W_N]={0,0,100,200,150,400,600}, wmax[W_N]={0,0,60,180,40,300,12};
static int cur_w, cheat_guns, cheat_nowanted, cheat_god, trade_page, cheat_len, cheat_ltr, ntr, fl_n; static char cheat_buf[12];
static float shot_t, flash_t, bat_t, flame_acc; static V3 tr_o[6], tr_e[6]; static Mesh wmesh[W_N];
typedef struct { int on; V3 p, v; float life; } Rocket; static Rocket rk[2]; typedef struct { V3 p; float t; } Expl; static Expl ex[3];
typedef struct { V3 p, v; float t; } Fl; static Fl fl[28]; static V3 ctr_o[4], ctr_e[4]; static float ctr_t[4];
#define WHAS(w) (G.wh[w]||cheat_guns)
static float heat, heat_quiet, gtime=17.6f*60, cam_yaw=3.14159f, cam_dist=5.2f, cam_tilt=0; static float look_off, jump_h, jump_v; static int cam_mode, aim_on, aim_kind, aim_id; static float cam_vel, cam_hold, cam_back, cam_y; static const float CAM_K[3]={1.0f,1.45f,0.7f}; static int freeroam, menu_story; static int state; static int menu_sel, menu_pw, save_found, opt_sel, opt_ret, opt_mus=8, opt_sfx=8;
static void opts_save(void){ FILE*f=fopen("settings.dat","wb"); if(f){ fwrite(&opt_mus,4,1,f); fwrite(&opt_sfx,4,1,f); fclose(f); } }
static void opts_load(void){ FILE*f=fopen("settings.dat","rb"); int a,b; if(f){ if(fread(&a,4,1,f)==1&&fread(&b,4,1,f)==1&&a>=0&&a<=10&&b>=0&&b<=10){ opt_mus=a; opt_sfx=b; } fclose(f); } audio_volume(opt_mus); audio_sfx_volume(opt_sfx); }
static int opt_rs; static float opt_rx,opt_ry; static int rs_seen; /* set once the right stick really moves: emulators report a centred stick even when none is mapped */
static void do_opt_input(const Pad*p){ if(p->rx||p->ry) rs_seen=1; opt_rs=rs_seen; opt_rx=p->rx; opt_ry=p->ry; if(p->pressed&B_UP) opt_sel=(opt_sel+2)%3; if(p->pressed&B_DOWN) opt_sel=(opt_sel+1)%3; if(p->pressed&(B_UP|B_DOWN|B_LEFT|B_RIGHT)) sfx_play(SFX_CLICK,0.8f);
  int d=((p->pressed&B_RIGHT)?1:0)-((p->pressed&B_LEFT)?1:0); if(d){ if(opt_sel==0){ opt_mus+=d; if(opt_mus<0)opt_mus=0; if(opt_mus>10)opt_mus=10; audio_volume(opt_mus); } else if(opt_sel==1){ opt_sfx+=d; if(opt_sfx<0)opt_sfx=0; if(opt_sfx>10)opt_sfx=10; audio_sfx_volume(opt_sfx); sfx_play(SFX_PISTOL,0.7f); } }
  if((p->pressed&B_CIRCLE)||((p->pressed&(B_CROSS|B_START))&&opt_sel==2)){ opts_save(); state=opt_ret; } }
static void draw_opts(void){ draw_rect(0,0,SCR_W,SCR_H,RGBA(8,6,22,238)); const char*t="SOUND"; draw_text(SCR_W/2-text_w(t,3)/2,36,t,RGBA(255,225,60,255),3);
  const char*nm[3]={"MUSIC VOLUME","EFFECTS VOLUME","BACK"}; for(int i=0;i<3;i++){ int y=100+i*40; int sel=i==opt_sel; if(sel) draw_rect(70,y-8,SCR_W-140,30,RGBA(70,40,130,230)); draw_text(86,y,nm[i],sel?RGBA(255,230,90,255):RGBA(225,225,240,255),2);
    if(i<2){ int v=i?opt_sfx:opt_mus; for(int k=0;k<10;k++) draw_rect(320+k*16,y+2,12,14,k<v?RGBA(120,255,120,255):RGBA(60,60,90,255)); } }
  { char rb[64]; if(opt_rs) snprintf(rb,64,"RIGHT STICK: DETECTED  X %+.2f  Y %+.2f",opt_rx,opt_ry); else snprintf(rb,64,"RIGHT STICK: NOT SEEN - USE L TO LOOK"); draw_text(86,226,rb,opt_rs?RGBA(120,255,120,255):RGBA(255,170,90,255),1); } t="LEFT/RIGHT ADJUST   O BACK"; draw_text(SCR_W/2-text_w(t,1)/2,SCR_H-26,t,RGBA(170,180,210,255),1); } static int state; /* 0 play 1 trade 2 end 3 busted/wasted */
static int paused;
static char msg[3][64]; static float msg_t; static int cursor; static char banner[64]; static float banner_t;
static float shake, busted_t; static int spot_near=-1; static uint32_t seed=7;
static unsigned R(void){ seed=seed*1664525u+1013904223u; return seed>>8; }
static float RF(void){ return (R()&65535)/65535.0f; }
static void season_load(void);
static void say(const char*a){ snprintf(banner,64,"%s",a?a:""); banner_t=3.5f; }
static void say_lines(const char*a,const char*b,const char*c){ snprintf(msg[0],64,"%s",a?a:""); snprintf(msg[1],64,"%s",b?b:""); snprintf(msg[2],64,"%s",c?c:""); msg_t=5.0f; }
static V3 tilev(float tx,float ty){ float x=tx*TS,z=ty*TS; return v3(x,ground_y(x,z),z); }
/* Road nodes are bucketed into 80 m cells so spawn and route attachment only
 * inspect nearby nodes instead of scanning all 4584 nodes every time. */
#define NODE_BIN_M 80.0f
#define NODE_BIN_N 64
static int node_bin_head[NODE_BIN_N*NODE_BIN_N], node_bin_next[N_NODES], node_bins_ready;
static void node_bins_init(void){
  if(node_bins_ready) return;
  for(int i=0;i<NODE_BIN_N*NODE_BIN_N;i++) node_bin_head[i]=-1;
  for(int n=0;n<N_NODES;n++){ float x=node_pos[n][0]/NODE_SUB*TS,z=node_pos[n][1]/NODE_SUB*TS;
    int bx=(int)(x/NODE_BIN_M),bz=(int)(z/NODE_BIN_M); if(bx<0)bx=0; if(bz<0)bz=0; if(bx>=NODE_BIN_N)bx=NODE_BIN_N-1; if(bz>=NODE_BIN_N)bz=NODE_BIN_N-1;
    node_bin_next[n]=node_bin_head[bz*NODE_BIN_N+bx]; node_bin_head[bz*NODE_BIN_N+bx]=n; }
  node_bins_ready=1;
}
static int node_bin_range(float x,float z,float radius,int*bx0,int*bz0,int*bx1,int*bz1){
  int x0=(int)floorf((x-radius)/NODE_BIN_M),z0=(int)floorf((z-radius)/NODE_BIN_M),x1=(int)floorf((x+radius)/NODE_BIN_M),z1=(int)floorf((z+radius)/NODE_BIN_M);
  if(x0<0)x0=0; if(z0<0)z0=0; if(x1>=NODE_BIN_N)x1=NODE_BIN_N-1; if(z1>=NODE_BIN_N)z1=NODE_BIN_N-1;
  *bx0=x0;*bz0=z0;*bx1=x1;*bz1=z1; return x0<=x1&&z0<=z1;
}
/* ---------- static props ---------- */
typedef struct { float x,z,scale,yaw; } P2; static P2 *trees; static int ntree; static P2 *lamps; static int nlamp;
/* Static props are bucketed into 16x16-tile cells. Rendering only visits
 * cells around the camera instead of scanning every tree and lamp in town. */
#define PROP_BIN_TILES 16
static int prop_bw,prop_bh;
static int *tree_heads,*lamp_heads,*tree_next,*lamp_next;
static void prop_bin_add(int *heads,int *next,int index,const P2 *p){
  int tx=(int)(p->x/TS),ty=(int)(p->z/TS),bx=tx/PROP_BIN_TILES,by=ty/PROP_BIN_TILES;
  if(bx<0||by<0||bx>=prop_bw||by>=prop_bh)return;
  int bin=by*prop_bw+bx; next[index]=heads[bin]; heads[bin]=index;
}
static V3 ov_at(float th,float d,float up){ float ux=cosf(th)/OV_A,uz=sinf(th)/OV_B,l=sqrtf(ux*ux+uz*uz),x=OV_X+OV_A*cosf(th)+ux/l*d,z=OV_Z+OV_B*sinf(th)+uz/l*d;
  return v3(x-OV_X,ground_y(x,z)+up,z-OV_Z); }
/* quad from a ring of inner points to the next ring outward, wound to face up */
static void ov_band(Mesh*m,float t0,float t1,float d0,float u0,float d1,float u1,uint32_t col){ m_quad(m,ov_at(t0,d0,u0),ov_at(t0,d1,u1),ov_at(t1,d1,u1),ov_at(t1,d0,u0),col,0); }
static void build_oval(void){
  static const float across[7]={-7.5f,-4.6f,-1.8f,1.0f,3.8f,6.2f,8.6f};
  static const uint8_t tile[6]={1,0,2,1,3,3};   /* atlas column per lane, bottom to top: dark groove low, loose cushion up top */
  uint32_t conc=RGBA(214,212,204,255),conc2=RGBA(188,186,180,255),steel=RGBA(96,102,110,255),red=RGBA(170,44,38,255);
  const int N=96;
  for(int i=0;i<N;i++){ float t0=6.2831853f*i/N,t1=6.2831853f*(i+1)/N;
    for(int k=0;k<6;k++) ov_band(&clay_m[i*OVS/N],t0,t1,across[k],0.16f,across[k+1],0.16f,RGBA(120,76,48,255));
    ov_band(&oval_m[i*OVS/N],t0,t1,8.6f,0.12f,15.0f,0.08f,RGBA(78,104,56,255));                                       /* grass bank behind the wall */
    V3 mid=ov_at((t0+t1)*0.5f,OV_WALL_OUT,0); if(!oval_gap(mid.x+OV_X,mid.z+OV_Z)){                          /* outer concrete wall and catch fence */
      ov_band(&oval_m[i*OVS/N],t0,t1,7.6f,0.1f,7.6f,1.15f,i&1?conc:conc2); ov_band(&oval_m[i*OVS/N],t0,t1,7.6f,1.15f,8.1f,1.15f,conc); ov_band(&oval_m[i*OVS/N],t0,t1,8.1f,1.15f,8.1f,0.1f,conc2);
      ov_band(&oval_m[i*OVS/N],t0,t1,7.62f,0.72f,7.62f,0.9f,red);
      if(!(i&1)){ V3 p=ov_at(t0,7.9f,1.1f); m_box(&oval_m[i*OVS/N],p,v3(0.16f,2.1f,0.16f),steel); }
      ov_band(&oval_m[i*OVS/N],t0,t1,7.9f,2.1f,7.9f,2.18f,steel); ov_band(&oval_m[i*OVS/N],t0,t1,7.9f,3.05f,7.9f,3.13f,steel); }
    mid=ov_at((t0+t1)*0.5f,-OV_WALL_IN,0); if(!oval_gap(mid.x+OV_X,mid.z+OV_Z)){                             /* infield barriers */
      ov_band(&oval_m[i*OVS/N],t0,t1,-8.45f,0.05f,-8.3f,0.8f,conc2); ov_band(&oval_m[i*OVS/N],t0,t1,-8.3f,0.8f,-8.05f,0.8f,conc); ov_band(&oval_m[i*OVS/N],t0,t1,-8.05f,0.8f,-7.9f,0.05f,conc); } }
  { static const uint8_t cu[6]={0,1,1,0,1,0},cv[6]={0,0,1,0,1,1}; int tex=gfx_tex_static8(512,128,clay_atlas,clay_atlas_pal)+1;
    for(int s=0;s<OVS;s++){ Mesh*m=&clay_m[s]; if(m->n!=N/OVS*36) continue; m->uv=malloc(m->n*2*sizeof(float)); if(!m->uv) continue; m->tex=tex;
      for(int v=0;v<m->n;v++){ int q=v/6,c=v%6,col=tile[q%6],seg=s*(N/OVS)+q/6;
        m->uv[v*2]=(col*128+(cu[c]?127.5f:0.5f))/512.0f; m->uv[v*2+1]=((cv[c]^(seg&1))?127.5f:0.5f)/128.0f; } } }
  for(int s=0;s<OVS;s++){ mesh_trim(&oval_m[s]); mesh_trim(&clay_m[s]); }
}

static void build_props(void){
  trees=malloc(sizeof(P2)*9000); lamps=malloc(sizeof(P2)*3000);
  prop_bw=(MAP_W+PROP_BIN_TILES-1)/PROP_BIN_TILES; prop_bh=(MAP_H+PROP_BIN_TILES-1)/PROP_BIN_TILES;
  int bins=prop_bw*prop_bh;
  tree_heads=malloc(sizeof(int)*bins); lamp_heads=malloc(sizeof(int)*bins);
  tree_next=malloc(sizeof(int)*9000); lamp_next=malloc(sizeof(int)*3000);
  ntree=0; nlamp=0;
  int props_ok=trees&&lamps&&tree_heads&&lamp_heads&&tree_next&&lamp_next;
  if(props_ok){
    for(int i=0;i<bins;i++){tree_heads[i]=-1;lamp_heads[i]=-1;}
  for(int y=1;y<MAP_H-1;y++)for(int x=1;x<MAP_W-1;x++){ int g=MAP_GROUND(x,y); unsigned h=(x*73856093u)^(y*19349663u); h=(h^(h>>11))*2654435761u; h^=h>>15;
    if((g==T_GRASS||g==T_PARK)&&!MAP_HT(x,y)&&(h%211)==0&&ntree<9000){ trees[ntree]=(P2){(x+0.5f)*TS+((int)((h>>8)%100)-50)*0.01f,(y+0.5f)*TS+((int)((h>>16)%100)-50)*0.01f,0.78f+(float)((h>>20)&255)/255.0f*0.48f,(float)((h>>12)&1023)/1023.0f*6.2831853f}; if(tree_heads&&tree_next)prop_bin_add(tree_heads,tree_next,ntree,&trees[ntree]); ntree++; }
    if(g==T_WALK&&(h%9)==0&&nlamp<3000&&(tile_road(x-1,y)||tile_road(x+1,y)||tile_road(x,y-1)||tile_road(x,y+1))&&((x+y)%3)==0){ lamps[nlamp]=(P2){(x+0.5f)*TS,(y+0.5f)*TS}; if(lamp_heads&&lamp_next)prop_bin_add(lamp_heads,lamp_next,nlamp,&lamps[nlamp]); nlamp++; } }
  } else { free(trees); free(lamps); free(tree_heads); free(lamp_heads); free(tree_next); free(lamp_next); trees=lamps=NULL; tree_heads=lamp_heads=tree_next=lamp_next=NULL; prop_bw=prop_bh=0; }
  mdl_detail=0;
  m_tube(&tree_far_m,v3(0,0,0),v3(0,2.6f,0),0.18f,0.14f,RGBA(86,60,40,255),3,1);
  m_blob(&tree_far_m,v3(0,4.0f,0),v3(2.0f,1.9f,2.0f),RGBA(56,110,46,255),2,5);
  mdl_detail=1;
  /* tree mesh: trunk + canopy blobs */
  m_tube(&tree_m,v3(0,0,0),v3(0,2.6f,0),0.18f,0.12f,RGBA(86,60,40,255),6,1);
  m_blob(&tree_m,v3(0,3.8f,0),v3(1.7f,1.6f,1.7f),RGBA(56,110,46,255),5,8); m_blob(&tree_m,v3(0.6f,4.6f,0.3f),v3(1.2f,1.1f,1.2f),RGBA(70,128,56,255),4,8); m_blob(&tree_m,v3(-0.7f,4.3f,-0.4f),v3(1.1f,1.0f,1.1f),RGBA(48,98,42,255),4,8);
  m_tube(&lamp_m,v3(0,0,0),v3(0,5.6f,0),0.06f,0.045f,RGBA(50,52,58,255),6,1); m_tube(&lamp_m,v3(0,5.6f,0),v3(0.9f,5.9f,0),0.04f,0.04f,RGBA(50,52,58,255),5,1); m_box(&lamp_m,v3(0.95f,5.82f,0),v3(0.5f,0.1f,0.22f),RGBA(70,72,80,255)); m_box(&lamp_m,v3(0.95f,5.74f,0),v3(0.4f,0.04f,0.16f),RGBA(255,236,170,255));
  build_oval();
  /* Synthetic short-track venue dressing, positioned around the Speedway
   * landmark rather than baked into the road/terrain raster. All dimensions
   * are metres; keep the oval itself and its access spur unobstructed. */
  {
    uint32_t steel=RGBA(58,64,72,255), roof=RGBA(76,82,88,255);
    uint32_t concrete=RGBA(112,112,108,255), red=RGBA(150,48,38,255);
    uint32_t seat=RGBA(190,72,42,255), white=RGBA(205,205,194,255);
    /* Raised grandstand: stepped seating, rear concourse and canopy. */
    m_box(&speedway_m,v3(0,5.0f,-132),v3(58,1.2f,8),concrete);
    for(int row=0;row<5;row++)
      m_box(&speedway_m,v3(0,7.0f+row*1.45f,-125.0f-row*2.2f),
            v3(54,0.55f,1.25f),row&1?white:seat);
    m_box(&speedway_m,v3(0,15.0f,-136),v3(60,0.8f,2.0f),steel);
    for(int col=-5;col<=5;col++)
      m_box(&speedway_m,v3(col*10.0f,11.0f,-134),v3(0.35f,5.0f,0.35f),steel);
    /* Pit/paddock garages along the southern apron. */
    m_box(&speedway_m,v3(0,3.2f,132),v3(48,3.2f,9),concrete);
    for(int bay=0;bay<6;bay++){
      float x=-40.0f+bay*16.0f;
      m_box(&speedway_m,v3(x,3.0f,122.7f),v3(6.4f,2.5f,0.22f),steel);
      m_box(&speedway_m,v3(x,2.1f,122.35f),v3(4.8f,1.45f,0.12f),red);
      m_box(&speedway_m,v3(x,5.9f,132),v3(7.4f,0.35f,9.4f),roof);
    }
    /* Race-control / timing tower beside the grandstand. */
    m_box(&speedway_m,v3(65,8,-130),v3(6,8,6),concrete);
    m_box(&speedway_m,v3(65,17,-130),v3(7,1,7),roof);
    m_box(&speedway_m,v3(65,11,-123.7f),v3(4.8f,2.0f,0.18f),white);
    /* Outer safety fence and light standards. */
    m_box(&speedway_m,v3(-65,2.2f,0),v3(0.35f,2.2f,92),steel);
    m_box(&speedway_m,v3(65,2.2f,0),v3(0.35f,2.2f,92),steel);
    m_box(&speedway_m,v3(0,2.2f,-112),v3(66,2.2f,0.35f),steel);
    m_box(&speedway_m,v3(0,2.2f,112),v3(66,2.2f,0.35f),steel);
    for(int lx=-1;lx<=1;lx+=2)for(int lz=-1;lz<=1;lz+=2){
      float x=lx*72.0f,z=lz*112.0f;
      m_tube(&speedway_m,v3(x,0,z),v3(x,25,z),0.38f,0.22f,steel,6,1);
      m_box(&speedway_m,v3(x,25.5f,z),v3(3.0f,0.45f,1.0f),white);
    }
  }
}
/* ---------- cars ---------- */
static const uint32_t carcol[]={RGBA(226,228,230,255),RGBA(150,154,160,255),RGBA(26,26,30,255),RGBA(34,48,88,255),RGBA(112,30,38,255),RGBA(34,66,52,255),RGBA(184,170,138,255),RGBA(88,108,130,255)};
static const struct{int style;uint32_t col;} mspec[N_MODELS]={{CK_SEDAN,RGBA(226,228,230,255)},{CK_SEDAN,RGBA(150,154,160,255)},{CK_SEDAN,RGBA(26,26,30,255)},{CK_SEDAN,RGBA(34,48,88,255)},{CK_SEDAN,RGBA(112,30,38,255)},{CK_SEDAN,RGBA(34,66,52,255)},{CKS_SUV,RGBA(142,146,152,255)},{CKS_SUV,RGBA(28,28,32,255)},{CKS_SUV,RGBA(220,222,226,255)},{CKS_HATCH,RGBA(166,34,36,255)},{CKS_HATCH,RGBA(88,108,130,255)},{CKS_VAN,RGBA(222,224,226,255)},{CKS_VAN,RGBA(176,158,120,255)},{CK_PICKUP,RGBA(108,30,30,255)},{CK_PICKUP,RGBA(218,220,222,255)},{CK_POLICE,RGBA(24,26,34,255)},{CK_LOWRIDER,RGBA(84,38,112,255)},{CKS_WAGON,RGBA(170,150,112,255)},{CK_SEDAN,RGBA(214,168,36,255)},{CK_POLICE,RGBA(24,26,34,255)}};   /* entries past these are repaints; 18 is the gold sedan: never in traffic */
/* Each model: which textured car (-1 = no sheet yet, vertex-coloured van; 18 is the gold story sedan) and which of its paints.
   Repaints are palettes only, so they share the mesh and the pixels. Paint numbers follow PAINT in tools/gen_car_tex.py. */
#define V {-1,0}
static const struct{int8_t skin,paint;} mskin[N_MODELS]={
  {CARTEX_SEDAN,0},{CARTEX_COUPE,0},{CARTEX_SEDAN,1},{CARTEX_SEDAN,2},{CARTEX_COUPE,1},{CARTEX_COUPE,2},
  {CARTEX_SUV,0},{CARTEX_SUV,0},{CARTEX_SUV,0},{CARTEX_BEETLE,0},{CARTEX_BEETLE,1},{CARTEX_VAN,0},{CARTEX_VAN,1},{CARTEX_PICKUP,0},{CARTEX_PICKUP,1},
  {CARTEX_TROOPER,0},{CARTEX_LOWRIDER,1},{CARTEX_WAGON,0},{CARTEX_SEDAN,5},{CARTEX_POLICE,0},
  {CARTEX_SEDAN,3},{CARTEX_SEDAN,4},{CARTEX_COUPE,3},{CARTEX_BEETLE,2},{CARTEX_BEETLE,3},{CARTEX_BEETLE,4},{CARTEX_PICKUP,2},{CARTEX_PICKUP,3},
  {CARTEX_LOWRIDER,0},{CARTEX_LOWRIDER,2},{CARTEX_LOWRIDER,3},{CARTEX_RIVIERA,0},{CARTEX_RIVIERA,1},{CARTEX_RIVIERA,2},{CARTEX_RIVIERA,3},{CARTEX_VAN,2},{CARTEX_VAN,3},{CARTEX_CANDY,0}};
#undef V
#define MDL_GOLD 18
static const uint8_t civ_mdl[]={0,2,3,20,21,1,4,5,22,6,9,10,23,24,25,11,12,17,28,29,30,31,32,33,34,35,36,37,0,1,6};
static const uint8_t pickup_mdl[]={13,14,26,27};
static float kind_vmax(int k){ return k==CK_POLICE?36:k==CK_LOWRIDER?27:k==CK_PICKUP?26:31; }
/* the model from the pool that looks least like the cars already near this spot: never the same car in the same
   paint next door if it can be helped, and preferably not the same car at all */
static int pick_model(const Car*me,const uint8_t*pool,int n,unsigned start){
  int best=pool[start%n], best_pen=1<<30;
  for(int t=0;t<n;t++){ int m=pool[(start+t)%n], pen=0;
    for(int i=0;i<N_CARS;i++){ const Car*o=&cars[i]; if(o==me||!o->used||o->mdl>=MDL_SPRINT) continue;
      float dx=o->p.x-me->p.x, dz=o->p.z-me->p.z, d2=dx*dx+dz*dz; if(d2>70.0f*70.0f) continue;
      int w=d2<25.0f*25.0f?4:1;
      if(o->mdl==m) pen+=20*w; else if(mskin[o->mdl].skin>=0&&mskin[o->mdl].skin==mskin[m].skin) pen+=3*w; }
    if(pen<best_pen){ best_pen=pen; best=m; if(!pen) break; } }
  return best; }
static Car* car_new(int kind,int ai,V3 p,float yaw,uint32_t col){
  int slot=-1, wreck=-1;
  for(int i=0;i<N_CARS;i++){ if(!cars[i].used){ slot=i; break; } if(cars[i].ai==AI_WRECK&&(wreck<0||cars[i].wreck_t>cars[wreck].wreck_t)) wreck=i; }
  if(slot<0) slot=wreck;
  if(slot<0) return NULL;
  Car*c=&cars[slot]; memset(c,0,sizeof*c); c->used=1; c->kind=kind; c->ai=ai; c->p=p; c->yaw=yaw; c->hp=100; c->col=col; c->lane=1.8f; c->na=c->nb=-1;
  { unsigned hh=(unsigned)(fabsf(p.x)*7.3f+fabsf(p.z)*3.1f)*2654435761u; hh^=hh>>15; c->mdl=kind==CK_POLICE?((hh&1)?MDL_POLICE:MDL_TOWN_POLICE):kind==CK_LOWRIDER?MDL_LOW:pick_model(c,kind==CK_PICKUP?pickup_mdl:civ_mdl,kind==CK_PICKUP?(int)sizeof pickup_mdl:(int)sizeof civ_mdl,hh>>3); } return c; }
static int model_for(int kind,uint32_t col){ if(kind==CK_POLICE) return 8; if(kind==CK_LOWRIDER) return 9; if(kind==CK_PICKUP) return 10+((col&7)&1); for(int i=0;i<8;i++) if(carcol[i]==col) return i; return 0; }
static int traffic_spawn_blocked(V3 p,float yaw){
  float sn=sinf(yaw),cs=cosf(yaw); const float L[3]={-1.7f,0,1.7f};
  for(int k=0;k<3;k++) for(int side=-1;side<=1;side+=2){
    float x=p.x+sn*L[k]+cs*side*0.85f;
    float z=p.z+cs*L[k]-sn*side*0.85f;
    world_probe(p.y); int hit=solid_at(x,z); world_probe(1.0e9f); if(hit) return 1;
  }
  return 0;
}
static void spawn_traffic(V3 around){
  static short ring[600]; int nring=0; /* only nodes in the 55-110 m ring: random picks across the whole map almost never land there */
  node_bins_init(); int bx0,bz0,bx1,bz1; if(!node_bin_range(around.x,around.z,110.0f,&bx0,&bz0,&bx1,&bz1)) return;
  for(int bz=bz0;bz<=bz1;bz++)for(int bx=bx0;bx<=bx1;bx++)for(int n=node_bin_head[bz*NODE_BIN_N+bx];n>=0&&nring<600;n=node_bin_next[n]){ float dx=node_pos[n][0]/NODE_SUB*TS-around.x,dz=node_pos[n][1]/NODE_SUB*TS-around.z; float d2=dx*dx+dz*dz; if(d2>=55*55&&d2<=110*110) ring[nring++]=(short)n; }
  if(!nring) return;
  for(int tries=0;tries<12;tries++){ int n=ring[R()%nring]; V3 np=tilev(node_pos[n][0]/NODE_SUB,node_pos[n][1]/NODE_SUB); int links=0; while(links<6&&node_link[n][links]>=0)links++; if(!links) continue;
    int nb=node_link[n][R()%links]; int free_=-1; for(int i=0;i<N_CARS;i++) if(!cars[i].used){free_=i;break;} if(free_<0) return;
    V3 a=np,b=tilev(node_pos[nb][0]/NODE_SUB,node_pos[nb][1]/NODE_SUB); float t=RF()*0.8f; V3 dir=v3norm(v3sub(b,a));
    V3 pos=v3add(v3add(a,v3mul(v3sub(b,a),t)),v3(-dir.z*1.8f,0,dir.x*1.8f));
    float yaw=atan2f(dir.x,dir.z);
    int ok=!traffic_spawn_blocked(pos,yaw);
    for(int i=0;i<N_CARS&&ok;i++) if(cars[i].used){
      float d=v3len(v3sub(cars[i].p,pos)); if(d<12) ok=0;
      else if(cars[i].ai==AI_TRAFFIC&&((cars[i].na==n&&cars[i].nb==nb)||(cars[i].na==nb&&cars[i].nb==n))&&d<30) ok=0;
    }
    if(!ok) continue;
    int k=R()%10<2?CK_PICKUP:R()%10<2?CK_LOWRIDER:CK_SEDAN; uint32_t col=k==CK_LOWRIDER?RGBA(122,52,170,255):carcol[R()%8];
    Car*c=car_new(k,AI_TRAFFIC,pos,yaw,col); if(!c) return; c->na=n; c->nb=nb; c->t=t; c->v=8; return; } }
static Car* spawn_near(V3 around,int kind,int ai,uint32_t col,int armed){ /* pick among nodes 50-95 m away; sampling the whole 4500-node map at random almost never hit the ring */
  int pick=-1,seen=0; node_bins_init(); int bx0,bz0,bx1,bz1; if(!node_bin_range(around.x,around.z,95.0f,&bx0,&bz0,&bx1,&bz1)) return NULL;
  for(int bz=bz0;bz<=bz1;bz++)for(int bx=bx0;bx<=bx1;bx++)for(int n=node_bin_head[bz*NODE_BIN_N+bx];n>=0;n=node_bin_next[n]){ float dx=node_pos[n][0]/NODE_SUB*TS-around.x,dz=node_pos[n][1]/NODE_SUB*TS-around.z; float d2=dx*dx+dz*dz; if(d2<50*50||d2>95*95) continue; seen++; if(R()%seen==0) pick=n; }
  if(pick<0) return NULL; V3 np=tilev(node_pos[pick][0]/NODE_SUB,node_pos[pick][1]/NODE_SUB); Car*c=car_new(kind,ai,np,0,col); if(c){ if(armed) c->mdl=MDL_POLICE; c->v=10; } return c; }
static void spawn_cop(V3 around){ spawn_near(around,CK_POLICE,AI_COP,RGBA(24,26,34,255),1); }
static int near_car(V3 p,float r){ int b=-1; float bd=r; for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai!=AI_PLAYER&&cars[i].ai!=AI_WRECK&&cars[i].ai!=AI_RACER&&cars[i].ai!=AI_CHASER){ float d=v3len(v3sub(cars[i].p,p)); if(d<bd){bd=d;b=i;} } return b; }
static int car_hits_solid(const Car*c){ world_probe(c->p.y); float s=sinf(c->yaw),co=cosf(c->yaw); float L[3]={-1.7f,0,1.7f}; for(int k=0;k<3;k++){ for(int sx=-1;sx<=1;sx+=2){ float x=c->p.x+s*L[k]+co*sx*0.85f, z=c->p.z+co*L[k]-s*sx*0.85f; if(solid_at(x,z)){ world_probe(1.0e9f); return 1; } } } world_probe(1.0e9f); return 0; }
/* Read the four tyre contact heights so cars follow the LiDAR road surface
 * instead of remaining visually level while their centre moves over hills.
 * Keep the response bounded: isolated DEM spikes should not flip a vehicle. */
/* Trees and poles are solid. A lamp pole that has been knocked over keeps the time it was hit in .scale and the way it fell in .yaw. */
static float prop_clock=1.0f;
static int pole_at(int*heads,int*next,P2*list,float x,float z,float fx,float fz,float hl,float hw){
  if(!heads||!next) return -1;
  int bx=(int)(x/TS)/PROP_BIN_TILES,by=(int)(z/TS)/PROP_BIN_TILES;
  for(int j=by-1;j<=by+1;j++)for(int i=bx-1;i<=bx+1;i++){ if(i<0||j<0||i>=prop_bw||j>=prop_bh) continue;
    for(int k=heads[j*prop_bw+i];k>=0;k=next[k]){ float dx=list[k].x-x,dz=list[k].z-z; if(list==lamps&&list[k].scale>0) continue;
      if(fabsf(dx*fx+dz*fz)<hl+0.2f&&fabsf(dx*fz-dz*fx)<hw+0.2f&&!world_under_deck(list[k].x,list[k].z)) return k; } }
  return -1; }
static int thing_at(float x,float z,float fx,float fz,float hl,float hw){
  return world_prop_hit(x,z,fx,fz,hl,hw)||pole_at(tree_heads,tree_next,trees,x,z,fx,fz,hl,hw)>=0||pole_at(lamp_heads,lamp_next,lamps,x,z,fx,fz,hl,hw)>=0; }
/* someone on foot may move from a to b unless that walks them into something (never trap whoever is already inside) */
static int walk_into(V3 a,float x,float z){ return thing_at(x,z,0,1,0.28f,0.28f)&&!thing_at(a.x,a.z,0,1,0.28f,0.28f); }
/* a car against the speedway walls slides along them: push it back and turn it down the wall */
static void oval_scrape(Car*c,V3 old,float dt){
  float od,nx,nz; if(!oval_offset(old.x,old.z,&od,0,0)) return;
  float lo=-1e9f,hi=1e9f; if(od>OV_WALL_OUT) lo=OV_WALL_OUT+1.4f; else if(od<-OV_WALL_IN) hi=-OV_WALL_IN-1.4f; else { lo=-OV_WALL_IN+1.3f; hi=OV_WALL_OUT-1.3f; }
  float push=0,px=0,pz=0;
  for(int k=-1;k<=1;k++){ float x=c->p.x+sinf(c->yaw)*1.7f*k,z=c->p.z+cosf(c->yaw)*1.7f*k,d; if(oval_gap(x,z)||!oval_offset(x,z,&d,&nx,&nz)) continue;
    float e=d>hi?hi-d:d<lo?lo-d:0; if(fabsf(e)>fabsf(push)){ push=e; px=nx; pz=nz; } }
  if(push==0) return;
  c->p.x+=px*push; c->p.z+=pz*push;
  float fx=sinf(c->yaw),fz=cosf(c->yaw),into=fabsf((fx*px+fz*pz)*c->v),tx=-pz,tz=px; if(fx*tx+fz*tz<0){ tx=-tx; tz=-tz; }
  float want=atan2f(tx,tz),dy=want-c->yaw; while(dy>3.14159f)dy-=6.2831853f; while(dy<-3.14159f)dy+=6.2831853f; c->yaw+=dy*fminf(1.0f,dt*6.0f);
  c->v-=c->v*fminf(1.0f,dt*0.8f);
  if(into>7.0f){ c->hp-=into*0.15f; shake=0.2f; if(c->ai==AI_PLAYER) sfx_play(SFX_CRASH,fminf(1.0f,into/20.0f)); } }
static void car_surface_attitude(const Car*c,float*pitch,float*roll){
  if(c->ai!=AI_PLAYER&&c->ai!=AI_RACER){ float dx=c->p.x-pl.p.x,dz=c->p.z-pl.p.z; if(dx*dx+dz*dz>45.0f*45.0f){ *pitch=c->pitch; *roll=c->roll; return; } }   /* too far off to see the tilt */
  float sn=sinf(c->yaw),cs=cosf(c->yaw);
  float front_x=c->p.x+sn*2.05f,front_z=c->p.z+cs*2.05f;
  float rear_x=c->p.x-sn*2.05f,rear_z=c->p.z-cs*2.05f;
  float side_x=cs*0.82f,side_z=-sn*0.82f;
  float fl=surf_y(front_x+side_x,front_z+side_z,c->p.y);
  float fr=surf_y(front_x-side_x,front_z-side_z,c->p.y);
  float rl=surf_y(rear_x+side_x,rear_z+side_z,c->p.y);
  float rr=surf_y(rear_x-side_x,rear_z-side_z,c->p.y);
  float front=(fl+fr)*0.5f,rear=(rl+rr)*0.5f;
  float left=(fl+rl)*0.5f,right=(fr+rr)*0.5f;
  *pitch=-atan2f(front-rear,4.1f);
  *roll=atan2f(right-left,1.64f);
  if(*pitch>0.30f)*pitch=0.30f; if(*pitch< -0.30f)*pitch=-0.30f;
  if(*roll>0.30f)*roll=0.30f; if(*roll< -0.30f)*roll=-0.30f;
}
static void ped_hit_by_car(Ped*p,Car*c);
static void peds_flee_from(V3 p,float radius,float t);
static void step_car(Car*c,float dt,float thr,float brk,float steer_in,float hb){
  float vmax=c->mdl>=MDL_SPRINT?30.0f:kind_vmax(c->kind); float sp=fabsf(c->v);
  if(thr>0) c->v+=thr*(c->v<vmax?((c->mdl>=MDL_SPRINT?12.0f:9.0f)-sp*0.13f):0)*dt;
  if(brk>0){ if(c->v>0.2f){ c->v-=16.0f*dt*brk; if(c->v<0)c->v=0; } else { c->v-=7.0f*dt*brk; if(c->v<-8.0f)c->v=-8.0f; } }
  c->v-=c->v*0.10f*dt+(c->v>0?1:-1)*0.4f*dt*(sp>0.3f);
  if(hb>0){ c->v-=c->v*3.0f*dt; if(fabsf(c->v)<0.5f)c->v=0; }
  if(sp<0.2f&&thr<=0&&brk<=0) c->v=0;
  /* Clamp noisy analog input and progressively reduce steering lock at
   * speed. A little more steering response at road speed keeps the car
   * controllable without the instant yaw snap of an arcade turn. */
  if(steer_in>1.0f)steer_in=1.0f; if(steer_in< -1.0f)steer_in=-1.0f;
  if(fabsf(steer_in)<0.08f)steer_in=0.0f;
  float smax=0.58f/(1+sp*0.055f); float tgt=steer_in*smax;
  c->steer+=(tgt-c->steer)*fminf(1,dt*(6.5f+sp*0.04f));
  /* Handbrake permits a deliberate slide, while normal steering remains
   * traction-limited as speed rises. Reverse steering naturally reverses
   * because yaw is driven by signed vehicle velocity. */
  float yr=c->v/3.15f*tanf(c->steer); if(hb>0) yr*=1.35f; c->yaw+=yr*dt;
  V3 old=c->p; c->p.x+=sinf(c->yaw)*c->v*dt; c->p.z+=cosf(c->yaw)*c->v*dt;
  oval_scrape(c,old,dt); oval_walls_off=1; int hit=car_hits_solid(c); oval_walls_off=0;
  if(c->ai==AI_PLAYER){ float fx=sinf(c->yaw),fz=cosf(c->yaw);
    if(fabsf(c->v)>3.0f){ int k=pole_at(lamp_heads,lamp_next,lamps,c->p.x,c->p.z,fx,fz,2.0f,0.9f);   /* at speed a pole goes over */
      if(k>=0){ float way=c->v<0?-1.0f:1.0f; lamps[k].scale=prop_clock; lamps[k].yaw=atan2f(fx*way,fz*way); c->v*=0.75f; c->hp-=4; shake=0.3f; sfx_play(SFX_CRASH,0.8f); } }
    if(!hit&&thing_at(c->p.x,c->p.z,fx,fz,2.0f,0.9f)&&!thing_at(old.x,old.z,sinf(c->yaw-yr*dt),cosf(c->yaw-yr*dt),2.0f,0.9f)) hit=1; }
  if(hit){ c->p=old; if(fabsf(c->v)>6){ c->hp-=fabsf(c->v)*0.6f; shake=0.3f; if(c->ai==AI_PLAYER) sfx_play(SFX_CRASH,fminf(1.0f,fabsf(c->v)/25.0f)); if(c->ai==AI_PLAYER){ pl.hp-=fabsf(c->v)*0.35f; peds_flee_from(c->p,9.0f,4.0f); } } c->v*=-0.25f; }
  c->p.y=surf_y(c->p.x,c->p.z,c->p.y);
  float terrain_pitch=0.0f,terrain_roll=0.0f;
  car_surface_attitude(c,&terrain_pitch,&terrain_roll);
  c->spin+=c->v*dt/0.42f;
  float roll_target=terrain_roll-yr*sp*0.010f;
  if(roll_target>0.28f)roll_target=0.28f; if(roll_target<-0.28f)roll_target=-0.28f;
  float pitch_target=terrain_pitch+(thr>0?-0.02f:brk>0?0.03f:0.0f);
  if(pitch_target>0.30f)pitch_target=0.30f; if(pitch_target<-0.30f)pitch_target=-0.30f;
  c->roll+=(roll_target-c->roll)*fminf(1.0f,dt*7.0f);
  if(c->roll>0.30f)c->roll=0.30f; if(c->roll<-0.30f)c->roll=-0.30f;
  c->pitch+=(pitch_target-c->pitch)*fminf(1.0f,dt*6.0f);
  if(c->pitch>0.32f)c->pitch=0.32f; if(c->pitch<-0.32f)c->pitch=-0.32f; }
static void car_collisions(float dt);
int traffic_wrong_way=0;
static int traffic_choose_next(int junction,int previous,V3 incoming){
  int links=0; while(links<6&&node_link[junction][links]>=0)links++;
  int next=-1; float best=-2.0f;
  V3 b=tilev(node_pos[junction][0]/NODE_SUB,node_pos[junction][1]/NODE_SUB);
  for(int k=0;k<links;k++){
    int cand=node_link[junction][k];
    if(cand==previous&&links>1) continue;
    V3 p=tilev(node_pos[cand][0]/NODE_SUB,node_pos[cand][1]/NODE_SUB);
    V3 out=v3norm(v3sub(p,b));
    float score=v3dot(incoming,out)+(RF()-0.5f)*0.025f;
    if(score>best){best=score;next=cand;}
  }
  if(next<0&&links) next=node_link[junction][0];
  return next;
}
#ifdef HOSTDBG
int game_debug_traffic_audit(void){
  int tested=0;
  for(int junction=0;junction<N_NODES;junction++){
    int links=0; while(links<6&&node_link[junction][links]>=0)links++;
    if(links<2) continue;
    V3 b=tilev(node_pos[junction][0]/NODE_SUB,node_pos[junction][1]/NODE_SUB);
    for(int k=0;k<links;k++){
      int previous=node_link[junction][k];
      V3 a=tilev(node_pos[previous][0]/NODE_SUB,node_pos[previous][1]/NODE_SUB);
      V3 incoming=v3norm(v3sub(b,a));
      int next=traffic_choose_next(junction,previous,incoming);
      int valid=0; for(int j=0;j<links;j++) if(node_link[junction][j]==next) valid=1;
      if(!valid||(links>1&&next==previous)) return -1;
      tested++;
    }
  }
  return tested;
}
int game_debug_terrain_attitude_audit(void){
  int tested=0,sloped=0,pitch_limited=0,roll_limited=0;
  int pitch_from=-1,pitch_to=-1,roll_from=-1,roll_to=-1;
  float max_pitch=0.0f,max_roll=0.0f,max_raw_pitch=0.0f,max_raw_roll=0.0f;
  for(int n=0;n<N_NODES;n++){
    V3 p=tilev(node_pos[n][0]/NODE_SUB,node_pos[n][1]/NODE_SUB);
    for(int k=0;k<6&&node_link[n][k]>=0;k++){
      int next=node_link[n][k];
      V3 q=tilev(node_pos[next][0]/NODE_SUB,node_pos[next][1]/NODE_SUB);
      V3 d=v3sub(q,p); float len=v3len(d);
      if(len<0.1f) continue;
      Car sample; memset(&sample,0,sizeof sample); sample.p=p;
      sample.yaw=atan2f(d.x,d.z);
      float pitch=0.0f,roll=0.0f;
      car_surface_attitude(&sample,&pitch,&roll);
      float sn=sinf(sample.yaw),cs=cosf(sample.yaw);
      float fx=p.x+sn*2.05f, fz=p.z+cs*2.05f;
      float rx=p.x-sn*2.05f, rz=p.z-cs*2.05f;
      float sx=cs*0.82f, sz=-sn*0.82f;
      float fl=ground_y(fx+sx,fz+sz),fr=ground_y(fx-sx,fz-sz);
      float rl=ground_y(rx+sx,rz+sz),rr=ground_y(rx-sx,rz-sz);
      float raw_pitch=-atan2f((fl+fr-rl-rr)*0.5f,4.1f);
      float raw_roll=atan2f((fr+rr-fl-rl)*0.5f,1.64f);
      if(!isfinite(pitch)||!isfinite(roll)||!isfinite(raw_pitch)||!isfinite(raw_roll)) return -1;
      if(fabsf(raw_pitch)>0.30f) pitch_limited++;
      if(fabsf(raw_roll)>0.30f) roll_limited++;
      if(fabsf(raw_pitch)>max_raw_pitch){max_raw_pitch=fabsf(raw_pitch);pitch_from=n;pitch_to=next;}
      if(fabsf(raw_roll)>max_raw_roll){max_raw_roll=fabsf(raw_roll);roll_from=n;roll_to=next;}
      if(fabsf(pitch)>0.002f||fabsf(roll)>0.002f) sloped++;
      if(fabsf(pitch)>max_pitch) max_pitch=fabsf(pitch);
      if(fabsf(roll)>max_roll) max_roll=fabsf(roll);
      tested++;
    }
  }
#ifdef FRESH_MAP_CANDIDATE
  if(sloped==0) return -2;
#endif
  fprintf(stderr,"terrain attitude audit: edges=%d sloped=%d clamped_pitch=%d clamped_roll=%d max_body_pitch=%.3f max_body_roll=%.3f max_raw_pitch=%.3f edge=%d-%d max_raw_roll=%.3f edge=%d-%d rad\\n",
          tested,sloped,pitch_limited,roll_limited,max_pitch,max_roll,max_raw_pitch,pitch_from,pitch_to,max_raw_roll,roll_from,roll_to);
  return tested>0?tested:-1;
}
static int traffic_test_ids[8],traffic_test_count;
static V3 traffic_test_start[8];
int game_debug_traffic_spawn(int target){
  if(target<1||target>8)return -1;
  for(int tries=0;tries<400;tries++){
    int count=0;for(int i=0;i<N_CARS;i++)if(cars[i].used&&cars[i].ai==AI_TRAFFIC)count++;
    if(count>=target)break;
    spawn_traffic(pl.p);
  }
  traffic_test_count=0;
  for(int i=0;i<N_CARS&&traffic_test_count<target;i++)if(cars[i].used&&cars[i].ai==AI_TRAFFIC){
    traffic_test_ids[traffic_test_count]=i;traffic_test_start[traffic_test_count]=cars[i].p;traffic_test_count++;
  }
  return traffic_test_count;
}
int game_debug_traffic_check(void){
  if(traffic_wrong_way){ fprintf(stderr,"traffic drove the wrong way %d times\\n",traffic_wrong_way); return -4; }
  int moved=0,alive=0;float minmove=1.0e9f,maxmove=0;
  for(int k=0;k<traffic_test_count;k++){
    Car*c=&cars[traffic_test_ids[k]];
    if(!c->used||c->ai!=AI_TRAFFIC)continue;
    alive++;float d=v3len(v3sub(c->p,traffic_test_start[k]));
    if(d>0.75f)moved++;if(d<minmove)minmove=d;if(d>maxmove)maxmove=d;
    if(c->na<0||c->na>=N_NODES||c->nb<0||c->nb>=N_NODES)return -2;
    if(c->p.x<0||c->p.z<0||c->p.x>=MAP_W*TS||c->p.z>=MAP_H*TS)return -3;
  }
  fprintf(stderr,"traffic simulation: spawned=%d alive=%d moved=%d min_displacement=%.2f max_displacement=%.2f\\n",traffic_test_count,alive,moved,minmove,maxmove);
  return alive>=traffic_test_count-3&&moved==alive?traffic_test_count:-1; /* cars that drive out of range are removed on purpose */
}
int game_debug_car_collision_test(void){
  memset(cars,0,sizeof cars);
  memset(peds,0,sizeof peds);
  V3 origin=tilev(100.0f,100.0f);
  Car*a=&cars[0],*b=&cars[1];
  a->used=b->used=1; a->ai=AI_PLAYER; b->ai=AI_PARKED;
  a->kind=b->kind=CK_SEDAN; a->p=origin;
  b->p=v3add(origin,v3(2.2f,0,0));
  a->yaw=b->yaw=1.5707963f; a->v=12.0f; b->v=0.0f;
  a->hp=b->hp=100.0f;
  car_collisions(0.0f);
  float dx=b->p.x-a->p.x,dz=b->p.z-a->p.z;
  float distance=sqrtf(dx*dx+dz*dz);
  if(distance<3.29f||a->hp>=100.0f||b->hp>=100.0f||
     a->v>=12.0f||b->v<=0.0f) return -1;
  fprintf(stderr,"vehicle collision passed: separation=%.2f m player_hp=%.1f other_hp=%.1f\n",distance,a->hp,b->hp);
  return 1;
}
#endif
/* Middle Road Speedway: the dirt oval in the map, centre and half-widths in metres. Cars run it anticlockwise, like a real short track. */
#define OV_LAPS 3
static int race_go;   /* 0 while the field waits for the green flag */
static float oval_angle(V3 p){ return atan2f((p.z-OV_Z)/OV_B,(p.x-OV_X)/OV_A); }
static V3 oval_point(float th,float off){ float x=OV_X+(OV_A+off)*cosf(th),z=OV_Z+(OV_B+off)*sinf(th); return v3(x,ground_y(x,z),z); }
/* progress is the angle travelled, counted only on or near the dirt so cutting the infield earns nothing */
static void oval_track(V3 p,float*last,float*prog){ float th=oval_angle(p),d=*last-th; while(d>3.14159f)d-=6.2831853f; while(d<-3.14159f)d+=6.2831853f;
  float r=hypotf((p.x-OV_X)/OV_A,(p.z-OV_Z)/OV_B); if(r<0.7f||r>1.4f) return; if(fabsf(d)<0.6f) *prog+=d; *last=th; }
/* an opponent: c->lane its line, c->wait its top speed, c->t its progress, c->shoot the angle it was last at */
static void racer_step(Car*c,float dt){
  c->hp=100; if(!race_go){ c->v=0; return; }
  int dirty=c->mdl==MDL_SPRINT+SLADE;
  { float fx=sinf(c->yaw),fz=cosf(c->yaw); for(int i=0;i<N_CARS;i++){ Car*o=&cars[i]; if(!o->used||o==c||(o->ai!=AI_RACER&&o->ai!=AI_PLAYER)||(dirty&&o->ai==AI_PLAYER)) continue;
      float rx=o->p.x-c->p.x,rz=o->p.z-c->p.z,ahead=rx*fx+rz*fz; if(ahead<0.5f||ahead>9.0f) continue;
      float th_=oval_angle(o->p),ux=cosf(th_)/OV_A,uz=sinf(th_)/OV_B,l=sqrtf(ux*ux+uz*uz),off=((o->p.x-oval_point(th_,0).x)*ux+(o->p.z-oval_point(th_,0).z)*uz)/l;
      if(fabsf(off-c->lane)>2.6f) continue; float want_=off>0?off-3.2f:off+3.2f; c->lane+=fmaxf(-3.0f*dt,fminf(3.0f*dt,want_-c->lane)); break; } }
  /* alongside you, or just ahead, he comes down (or up) across your nose */
  if(dirty&&pl.car>=0){ const Car*o=&cars[pl.car]; float fx=sinf(c->yaw),fz=cosf(c->yaw),rx=o->p.x-c->p.x,rz=o->p.z-c->p.z,ahead=rx*fx+rz*fz;
    if(ahead>-6.0f&&ahead<2.0f&&rx*rx+rz*rz<64.0f){ float t_=oval_angle(o->p),ux=cosf(t_)/OV_A,uz=sinf(t_)/OV_B,l=sqrtf(ux*ux+uz*uz),off=((o->p.x-oval_point(t_,0).x)*ux+(o->p.z-oval_point(t_,0).z)*uz)/l;
      off=fmaxf(-4.5f,fminf(4.5f,off)); c->lane+=fmaxf(-2.2f*dt,fminf(2.2f*dt,off-c->lane)); } }
  float th=oval_angle(c->p),ds=hypotf(OV_A*sinf(th),OV_B*cosf(th)); V3 look=oval_point(th-9.0f/ds,c->lane);
  float want=atan2f(look.x-c->p.x,look.z-c->p.z),d=want-c->yaw; while(d>3.14159f)d-=6.2831853f; while(d<-3.14159f)d+=6.2831853f;
  float turn=2.2f*dt; c->yaw+=d>turn?turn:d<-turn?-turn:d; c->steer=fmaxf(-1,fminf(1,d*2));
  float th2=th-16.0f/ds,ds2=hypotf(OV_A*sinf(th2),OV_B*cosf(th2)),rad=ds2*ds2*ds2/(OV_A*OV_B),top=fminf(c->wait,sqrtf(17.0f*rad));
  c->v+=fmaxf(-18.0f*dt,fminf(9.0f*dt,top-c->v)); c->p.x+=sinf(c->yaw)*c->v*dt; c->p.z+=cosf(c->yaw)*c->v*dt; c->p.y=ground_y(c->p.x,c->p.z); c->spin+=c->v*dt*2.8f;
  { float pi_=0,ro=0; car_surface_attitude(c,&pi_,&ro); c->pitch=pi_; c->roll=ro; }
  oval_track(c->p,&c->shoot,&c->t); }
static unsigned ai_turn;
static void car_ai(Car*c,float dt){
  if(c->ai==AI_RACER){ racer_step(c,dt); return; }
  if(c->ai==AI_TRAFFIC){ V3 a=tilev(node_pos[c->na][0]/NODE_SUB,node_pos[c->na][1]/NODE_SUB),b=tilev(node_pos[c->nb][0]/NODE_SUB,node_pos[c->nb][1]/NODE_SUB); V3 ab=v3sub(b,a); float len=v3len(ab)+0.01f; V3 dir=v3mul(ab,1/len);
    float t=v3dot(v3sub(c->p,a),dir)/len; V3 look=v3add(a,v3mul(dir,fminf(len,t*len+7))); look=v3add(look,v3(-dir.z*1.8f,0,dir.x*1.8f)); V3 to=v3sub(look,c->p); float want=atan2f(to.x,to.z); float d=want-c->yaw; while(d>3.14159f)d-=6.2831853f; while(d<-3.14159f)d+=6.2831853f;
    float st=d*1.2f; st=st>1?1:st<-1?-1:st; float thr=1,brk=0; float cruise=c->kind==CK_PICKUP?8.5f:10.5f; if(c->v>cruise){thr=0;}
    /* brake for things ahead */ V3 f=v3(sinf(c->yaw),0,cosf(c->yaw)); for(int i=0;i<N_CARS;i++){ Car*o=&cars[i]; if(!o->used||o==c) continue; if(o->ai==AI_TRAFFIC){ float ofx=sinf(o->yaw),ofz=cosf(o->yaw); if(f.x*ofx+f.z*ofz<0.0f) continue; } V3 r=v3sub(o->p,c->p); float fd=v3dot(r,f); if(fd>0&&fd<9&&fabsf(v3dot(r,v3(-f.z,0,f.x)))<2.4f){ thr=0; brk=fd<5?1:0.4f; } }
    V3 pp=v3sub(pl.p,c->p); float fd=v3dot(pp,f); if(fd>0&&fd<9&&fabsf(v3dot(pp,v3(-f.z,0,f.x)))<2){ thr=0;brk=1; }
    for(int i=0;i<N_PEDS;i++) if(peds[i].used&&!peds[i].down){ V3 r=v3sub(peds[i].p,c->p); float f2=v3dot(r,f); if(f2>0&&f2<8&&fabsf(v3dot(r,v3(-f.z,0,f.x)))<1.6f){ thr=0;brk=1; } }
    step_car(c,dt,thr,brk,st,0);
    if(v3dot(v3sub(c->p,a),dir)>=len-1.25f){ int nn=traffic_choose_next(c->nb,c->na,dir); if(nn<0){ c->used=0; return; } c->na=c->nb; c->nb=nn; }
    /* node_link only holds the legal direction of travel; a car on a link that is not in it would be driving the wrong way down a one-way street */
    { int legal=0; for(int k=0;k<6&&node_link[c->na][k]>=0;k++) if(node_link[c->na][k]==c->nb) legal=1; if(!legal){ traffic_wrong_way++; c->used=0; return; } }
    if(v3len(v3sub(c->p,pl.p))>150) c->used=0; }
  else if(c->ai==AI_COP||c->ai==AI_CHASER){ if(c->flash<0)c->flash=0; c->flash+=dt; V3 target=pl.car>=0?cars[pl.car].p:pl.p; V3 to=v3sub(target,c->p); float dist=v3len(to); float want=atan2f(to.x,to.z); float d=want-c->yaw; while(d>3.14159f)d-=6.2831853f; while(d<-3.14159f)d+=6.2831853f;
    float st=d*1.6f; st=st>1?1:st<-1?-1:st; float thr=1,brk=0; if(fabsf(d)>1.8f){ brk=1;thr=0; } if(dist<6&&pl.car<0){ thr=0;brk=1; }
    step_car(c,dt,c->ai==AI_CHASER?thr*0.86f:thr,brk,st,0); if(c->ai==AI_COP){ cops_shoot(c,dt,dist); if(heat<0.2f&&dist>70) c->used=0; } if(dist>(c->ai==AI_CHASER?140:180)) c->used=0;
    /* ram car-car */ }
  else if(c->ai==AI_PLAYER){} else if(c->ai==AI_PARKED){ if(fabsf(c->v)>0.1f) step_car(c,dt,0,0.2f,0,0); } }
static int traffic_attach_route(Car*c){
  int best=-1; float bestd=1e30f; node_bins_init(); int bx0,bz0,bx1,bz1; if(!node_bin_range(c->p.x,c->p.z,80.0f,&bx0,&bz0,&bx1,&bz1)) return 0;
  for(int bz=bz0;bz<=bz1;bz++)for(int bx=bx0;bx<=bx1;bx++)for(int n=node_bin_head[bz*NODE_BIN_N+bx];n>=0;n=node_bin_next[n]){ float x=node_pos[n][0]/NODE_SUB*TS,z=node_pos[n][1]/NODE_SUB*TS; float dx=x-c->p.x,dz=z-c->p.z,d2=dx*dx+dz*dz; if(d2<bestd){bestd=d2;best=n;} }
  if(best<0||bestd>80.0f*80.0f) return 0;
  int links=0; while(links<6&&node_link[best][links]>=0)links++;
  if(!links) return 0;
  float fx=sinf(c->yaw),fz=cosf(c->yaw); int pick=node_link[best][0]; float bestdot=-2.0f;
  V3 pa=tilev(node_pos[best][0]/NODE_SUB,node_pos[best][1]/NODE_SUB);
  for(int k=0;k<links;k++){ int nb=node_link[best][k]; V3 pb=tilev(node_pos[nb][0]/NODE_SUB,node_pos[nb][1]/NODE_SUB); V3 d=v3norm(v3sub(pb,pa)); float dot=d.x*fx+d.z*fz; if(dot>bestdot){bestdot=dot;pick=nb;} }
  c->na=best; c->nb=pick; c->ai=AI_TRAFFIC; c->lane=1.8f;
  V3 pb=tilev(node_pos[pick][0]/NODE_SUB,node_pos[pick][1]/NODE_SUB); V3 ab=v3sub(pb,pa); float len=v3len(ab)+0.01f; c->t=v3dot(v3sub(c->p,pa),v3mul(ab,1/len))/len; if(c->t<0)c->t=0; if(c->t>0.98f)c->t=0.98f;
  return 1;
}
static V3 car_exit_pos(const Car*c,int prefer_right){
  float fx=sinf(c->yaw),fz=cosf(c->yaw),rx=cosf(c->yaw),rz=-sinf(c->yaw);
  static const float lat[4]={1.9f,-1.9f,2.3f,-2.3f};
  for(int i=0;i<4;i++){ float s=lat[i]*(prefer_right?1:-1); V3 q=v3(c->p.x+rx*s,c->p.y,c->p.z+rz*s); if(q.x<0||q.z<0||q.x>=MAP_W*TS||q.z>=MAP_H*TS) continue; if(solid_at(q.x,q.z)) continue; q.y=ground_y(q.x,q.z); return q; }
  for(int i=0;i<2;i++){ float s=(i?1.0f:-1.0f)*2.8f; V3 q=v3(c->p.x+fx*s,c->p.y,c->p.z+fz*s); if(q.x<0||q.z<0||q.x>=MAP_W*TS||q.z>=MAP_H*TS) continue; if(solid_at(q.x,q.z)) continue; q.y=ground_y(q.x,q.z); return q; }
  V3 q=c->p; q.y=ground_y(q.x,q.z); return q;
}
static int car_pair_penetration(const Car*a,const Car*b,float*nx,float*nz,float*pen){
  const float hl=2.25f,hw=1.0f;
  if(fabsf(a->p.y-b->p.y)>2.5f) return 0;   /* one is on a bridge, the other under it */
  float afx=sinf(a->yaw),afz=cosf(a->yaw),arx=cosf(a->yaw),arz=-sinf(a->yaw);
  float bfx=sinf(b->yaw),bfz=cosf(b->yaw),brx=cosf(b->yaw),brz=-sinf(b->yaw);
  float dx=b->p.x-a->p.x,dz=b->p.z-a->p.z;
  float axes[4][2]={{afx,afz},{arx,arz},{bfx,bfz},{brx,brz}};
  float rvx=afx*a->v-bfx*b->v,rvz=afz*a->v-bfz*b->v,rvlen=sqrtf(rvx*rvx+rvz*rvz);
  float minp=1e9f,mnx=0,mnz=0,bestalign=-1.0f,bax=0,baz=0,bestov=0;
  for(int i=0;i<4;i++){ float ax=axes[i][0],az=axes[i][1];
    float ra=hl*fabsf(ax*afx+az*afz)+hw*fabsf(ax*arx+az*arz);
    float rb=hl*fabsf(ax*bfx+az*bfz)+hw*fabsf(ax*brx+az*brz);
    float dist=fabsf(dx*ax+dz*az); float ov=ra+rb-dist;
    if(ov<=0.0f) return 0;
    if(ov<minp){ minp=ov; float s=(dx*ax+dz*az)>=0?1.0f:-1.0f; mnx=ax*s; mnz=az*s; }
    float align=fabsf(rvx*ax+rvz*az); if(align>bestalign){ bestalign=align; bax=ax; baz=az; bestov=ov; }
  }
  if(rvlen>0.5f&&bestalign>rvlen*0.3f){ float s=(dx*bax+dz*baz)>=0?1.0f:-1.0f; mnx=bax*s; mnz=baz*s; minp=bestov; }
  *nx=mnx; *nz=mnz; *pen=minp; return 1;
}
static void car_collisions(float dt){ (void)dt;
  for(int i=0;i<N_CARS;i++){ Car*a=&cars[i]; if(!a->used) continue;
    for(int j=i+1;j<N_CARS;j++){ Car*b=&cars[j]; if(!b->used) continue;
      float nx,nz,pen;
      if(car_pair_penetration(a,b,&nx,&nz,&pen)){
        a->p.x-=nx*pen*0.5f; a->p.z-=nz*pen*0.5f;
        b->p.x+=nx*pen*0.5f; b->p.z+=nz*pen*0.5f;
        a->p.y=surf_y(a->p.x,a->p.z,a->p.y); b->p.y=surf_y(b->p.x,b->p.z,b->p.y);
        float afx=sinf(a->yaw),afz=cosf(a->yaw),bfx=sinf(b->yaw),bfz=cosf(b->yaw);
        float avx=afx*a->v,avz=afz*a->v,bvx=bfx*b->v,bvz=bfz*b->v;
        float approach=(avx-bvx)*nx+(avz-bvz)*nz;
        if(approach>0.5f){
          if(approach>5){ a->hp-=approach*0.4f; b->hp-=approach*0.4f; shake=fmaxf(shake,0.2f); if(a->ai==AI_PLAYER||b->ai==AI_PLAYER) sfx_play(SFX_CRASH,fminf(1.0f,approach/20.0f));
            if((a->ai==AI_PLAYER||b->ai==AI_PLAYER)&&a->ai!=AI_RACER&&b->ai!=AI_RACER&&a->ai!=AI_CHASER&&b->ai!=AI_CHASER&&approach>8){ pl.hp-=approach*0.2f; heat+=0.3f; } }
          float j=approach*0.5f;
          a->v-=j*(nx*afx+nz*afz);
          b->v+=j*(nx*bfx+nz*bfz);
        }
        if(a->ai==AI_PARKED&&fabsf(a->v)>1.0f) traffic_attach_route(a);
        if(b->ai==AI_PARKED&&fabsf(b->v)>1.0f) traffic_attach_route(b);
      }
    }
    /* peds */ if(fabsf(a->v)>2.5f) for(int k=0;k<N_PEDS;k++){ Ped*p=&peds[k]; if(!p->used||p->down>0) continue; V3 d=v3sub(p->p,a->p); float d2=d.x*d.x+d.z*d.z; if(d2<2.2f*2.2f){ float f=d.x*sinf(a->yaw)+d.z*cosf(a->yaw); if(fabsf(f)<2.6f) ped_hit_by_car(p,a); } else if(d2<7.0f*7.0f&&p->flee<=0){ p->flee=4.0f; p->yaw=atan2f(d.x,d.z); } }
  }
}
/* ---------- peds ---------- */
static void peds_flee_from(V3 p,float radius,float t){
  for(int i=0;i<N_PEDS;i++) if(peds[i].used&&peds[i].down<=0){ V3 d=v3sub(peds[i].p,p); float d2=d.x*d.x+d.z*d.z; if(d2<radius*radius){ peds[i].flee=t; if(d2>0.01f) peds[i].yaw=atan2f(d.x,d.z); } }
}
static void ped_hit_by_car(Ped*p,Car*c){ if(p->down>0) return; if(c->ai==AI_PLAYER) sfx_play(SFX_HIT,1); p->down=8; p->hp=0; if(c->ai==AI_PLAYER){ heat+=1.2f; say("HIT AND RUN!"); } shake=0.2f; peds_flee_from(c->p,12.0f,6.0f); }

/* ---------- weapons ---------- */
static void car_shot_at(Car*c,float dmg){ c->hp-=dmg; if(c->ai==AI_COP){ heat+=0.8f; say("SHOOTING AT POLICE!"); } else { heat+=0.4f; if(c->ai==AI_TRAFFIC) c->v=fmaxf(c->v,6.0f); } if(c->hp<=0&&c->ai!=AI_WRECK){ c->ai=AI_WRECK; c->v=0; c->wreck_t=0; } }
static int ped_shot_down(Ped*pd,float t,const char*msg){ if(!pd->used||pd->down>0) return 0; pd->down=t; pd->hp=0; heat+=1.0f; if(msg) say(msg); return 1; }
/* hitscan: walk a ray out from the player, stop at the first wall, person or car */
static void hitscan(float yo,float range,float cardmg){
  float ya=pl.yaw+yo; V3 fw=v3(sinf(ya),0,cosf(ya)); V3 o=v3(pl.p.x+fw.x*0.5f,pl.p.y+1.15f,pl.p.z+fw.z*0.5f); V3 e=o;
  for(float t=0.8f;t<range;t+=0.5f){ V3 q=v3(pl.p.x+fw.x*t,pl.p.y+1.15f,pl.p.z+fw.z*t); e=q; if(solid_at(q.x,q.z)) break; int hit=0;
    for(int i=0;i<N_PEDS&&!hit;i++){ Ped*pd=&peds[i]; if(!pd->used||pd->down>0) continue; float dx=pd->p.x-q.x,dz=pd->p.z-q.z; if(dx*dx+dz*dz<0.5f*0.5f){ ped_shot_down(pd,7,"SHOT A PEDESTRIAN!"); hit=1; } }
    for(int i=0;i<N_CARS&&!hit;i++){ Car*c=&cars[i]; if(!c->used||c->ai==AI_PLAYER||c->ai==AI_WRECK) continue; float dx=c->p.x-q.x,dz=c->p.z-q.z; if(dx*dx+dz*dz<1.7f*1.7f){ car_shot_at(c,cardmg); hit=1; } }
    if(hit) break; }
  if(ntr<6){ tr_o[ntr]=o; tr_e[ntr]=e; ntr++; } }
static void explode(V3 p){
  for(int i=0;i<3;i++) if(ex[i].t<=0){ ex[i].p=p; ex[i].t=0.7f; break; } shake=0.6f; heat+=1.5f; say("BOOM!"); { float dd=v3len(v3sub(pl.p,p)); sfx_play(SFX_EXPLODE,dd>60?0.15f:1.0f-dd/75.0f); }
  for(int i=0;i<N_PEDS;i++){ Ped*pd=&peds[i]; if(pd->used&&pd->down<=0&&v3len(v3sub(pd->p,p))<8.0f) ped_shot_down(pd,8,NULL); }
  for(int i=0;i<N_CARS;i++){ Car*c=&cars[i]; if(!c->used||c->ai==AI_WRECK) continue; float d=v3len(v3sub(c->p,p)); if(d<9.0f){ float dmg=30+90*(1-d/9); if(c->ai==AI_PLAYER) dmg*=0.4f; c->hp-=dmg; if(c->hp<=0&&c->ai!=AI_PLAYER){ c->ai=AI_WRECK; c->v=0; c->wreck_t=0; } } }
  { float d=v3len(v3sub(pl.p,p)); if(pl.car<0&&d<6.0f) pl.hp-=45*(1-d/6); }
  peds_flee_from(p,25.0f,8.0f); }
/* R holds a target: the nearest thing in front of the camera; D-pad left/right moves to the next one over */
static int aim_pos(int kind,int id,V3*out){ if(kind==0){ Ped*d=&peds[id]; if(!d->used||d->down>0) return 0; *out=d->p; } else { Car*c=&cars[id]; if(!c->used||c->ai==AI_PLAYER||c->ai==AI_WRECK) return 0; *out=c->p; } return 1; }
static float aim_angle(V3 q){ float a=atan2f(q.x-pl.p.x,q.z-pl.p.z)-cam_yaw; while(a>3.14159f)a-=6.2831853f; while(a<-3.14159f)a+=6.2831853f; return a; }
static void aim_update(const Pad*p){
  if(!(p->held&B_R)||(p->held&B_L)){ aim_on=0; return; }
  V3 cur; int have=aim_on&&aim_id>=0&&aim_pos(aim_kind,aim_id,&cur)&&v3len(v3sub(cur,pl.p))<34.0f;
  int dir=(p->pressed&B_LEFT)?1:(p->pressed&B_RIGHT)?-1:0;   /* left is a larger angle */
  if(!have||dir){ float base=have?aim_angle(cur):0,best=1e9f; int bk=-1,bi=-1;
    for(int k=0;k<2;k++) for(int i=0;i<(k?N_CARS:N_PEDS);i++){ V3 q; if(!aim_pos(k,i,&q)) continue; float d=v3len(v3sub(q,pl.p)),a=aim_angle(q); if(d>30.0f||fabsf(a)>0.9f) continue;
      int wall=0; for(float t=1.5f;t<d-1.5f&&!wall;t+=1.5f) wall=solid_at(pl.p.x+(q.x-pl.p.x)*t/d,pl.p.z+(q.z-pl.p.z)*t/d); if(wall) continue;
      float score; if(have&&dir){ score=(a-base)*dir; if(score<=0.001f) continue; } else score=fabsf(a)*10.0f+d*0.3f+k*4.0f;
      if(score<best){ best=score; bk=k; bi=i; } }
    if(bi>=0){ aim_kind=bk; aim_id=bi; have=1; } else if(!have) aim_id=-1; }
  aim_on=1; if(have&&aim_pos(aim_kind,aim_id,&cur)) pl.yaw=atan2f(cur.x-pl.p.x,cur.z-pl.p.z); else pl.yaw=cam_yaw; }
static void use_ammo(int w){ if(!cheat_guns&&G.wa[w]>0) G.wa[w]--; }
static void weapon_update(const Pad*p,float dt,int on_foot){
  if(shot_t>0)shot_t-=dt; if(flash_t>0)flash_t-=dt; else ntr=0; if(bat_t>0)bat_t-=dt;
  for(int i=0;i<4;i++) if(ctr_t[i]>0) ctr_t[i]-=dt; for(int i=0;i<3;i++) if(ex[i].t>0) ex[i].t-=dt;
  for(int i=0;i<2;i++) if(rk[i].on){ Rocket*r=&rk[i]; r->p=v3add(r->p,v3mul(r->v,dt)); r->life-=dt; int boom=r->life<=0||solid_at(r->p.x,r->p.z);
    for(int k=0;k<N_PEDS&&!boom;k++) if(peds[k].used&&peds[k].down<=0&&v3len(v3sub(peds[k].p,r->p))<1.2f) boom=1;
    for(int k=0;k<N_CARS&&!boom;k++) if(cars[k].used&&cars[k].ai!=AI_PLAYER&&cars[k].ai!=AI_WRECK&&v3len(v3sub(cars[k].p,r->p))<2.4f) boom=1;
    if(boom){ r->on=0; explode(r->p); } }
  for(int i=0;i<fl_n;){ fl[i].t-=dt; if(fl[i].t<=0){ fl[i]=fl[--fl_n]; continue; } fl[i].p=v3add(fl[i].p,v3mul(fl[i].v,dt)); fl[i].v.y+=1.5f*dt; i++; }
  if(!on_foot){ /* drive-by: needs the SMG, fires out of the side you are looking */
    if((p->held&B_CIRCLE)&&fabsf(look_off)>1.0f&&fabsf(look_off)<2.0f&&WHAS(W_SMG)&&shot_t<=0){ float keep=pl.yaw; pl.yaw+=look_off; shot_t=0.085f; sfx_play(SFX_SMG,1); use_ammo(W_SMG); hitscan(((int)(R()%100)-50)*0.0009f,45,9); flash_t=0.06f; heat+=0.06f; peds_flee_from(pl.p,20.0f,6.0f); pl.yaw=keep; }
    return; }
  if(p->pressed&(B_LEFT|B_RIGHT)){ int dir=(p->pressed&B_LEFT)?-1:1; for(int k=1;k<=W_N;k++){ int w=(cur_w+dir*k+W_N*4)%W_N; if(w==W_FIST||WHAS(w)){ cur_w=w; break; } } }
  if(cur_w!=W_FIST&&!WHAS(cur_w)) cur_w=W_FIST;
  int w=cur_w; if(w==W_FIST) return; int fp=(p->pressed&B_CIRCLE)!=0, fh=(p->held&B_CIRCLE)!=0; int ok=cheat_guns||G.wa[w]>0;
  V3 fw=v3(sinf(pl.yaw),0,cosf(pl.yaw));
  if(w==W_BAT){ if(fp&&shot_t<=0){ shot_t=0.55f; bat_t=0.3f; sfx_play(SFX_SWISH,1); for(int i=0;i<N_PEDS;i++){ Ped*pd=&peds[i]; if(!pd->used||pd->down>0) continue; V3 d=v3sub(pd->p,pl.p); if(v3len(d)<2.3f&&d.x*fw.x+d.z*fw.z>0) { ped_shot_down(pd,6,"BATTERED A PEDESTRIAN!"); sfx_play(SFX_HIT,1); } } peds_flee_from(pl.p,10.0f,5.0f); } return; }
  if(!fp&&!(fh&&(w==W_SMG||w==W_FLAME))) return;
  if(!ok){ if(fp&&shot_t<=0){ say("CLICK - OUT OF AMMO"); sfx_play(SFX_EMPTY,1); shot_t=0.4f; } return; }
  if(w==W_PISTOL&&shot_t<=0){ shot_t=0.32f; sfx_play(SFX_PISTOL,1); use_ammo(w); hitscan(0,45,22); flash_t=0.09f; heat+=0.12f; shake=fmaxf(shake,0.04f); peds_flee_from(pl.p,20.0f,6.0f); }
  else if(w==W_SMG&&shot_t<=0){ shot_t=0.085f; sfx_play(SFX_SMG,1); use_ammo(w); hitscan(((int)(R()%100)-50)*0.0009f,45,9); flash_t=0.06f; heat+=0.06f; shake=fmaxf(shake,0.03f); peds_flee_from(pl.p,20.0f,6.0f); }
  else if(w==W_SHOTGUN&&shot_t<=0){ shot_t=0.8f; sfx_play(SFX_SHOTGUN,1); use_ammo(w); for(int k=0;k<6;k++) hitscan((k-2.5f)*0.05f,24,10); flash_t=0.12f; heat+=0.3f; shake=fmaxf(shake,0.12f); peds_flee_from(pl.p,22.0f,6.0f); }
  else if(w==W_ROCKET&&shot_t<=0){ shot_t=1.4f; sfx_play(SFX_ROCKET,1); use_ammo(w); for(int k=0;k<2;k++) if(!rk[k].on){ rk[k].on=1; rk[k].p=v3(pl.p.x+fw.x*1.0f,pl.p.y+1.35f,pl.p.z+fw.z*1.0f); rk[k].v=v3mul(fw,32.0f); rk[k].life=2.0f; break; } flash_t=0.1f; ntr=0; shake=fmaxf(shake,0.15f); peds_flee_from(pl.p,20.0f,6.0f); }
  else if(w==W_FLAME){ static float flt; flt-=dt; if(flt<=0){ sfx_play(SFX_FLAME,1); flt=0.22f; } flame_acc+=dt*8; while(flame_acc>=1){ flame_acc-=1; use_ammo(w); } flash_t=0.05f; ntr=0; heat+=dt*0.3f;
    for(int k=0;k<3&&fl_n<28;k++){ Fl*f=&fl[fl_n++]; f->p=v3(pl.p.x+fw.x*0.7f,pl.p.y+1.0f,pl.p.z+fw.z*0.7f); float sp=7.0f+(R()%40)*0.1f,jx=((int)(R()%100)-50)*0.012f,jz=((int)(R()%100)-50)*0.012f; f->v=v3(fw.x*sp+jx,((int)(R()%100)-40)*0.012f,fw.z*sp+jz); f->t=0.45f+(R()%30)*0.01f; }
    for(int i=0;i<N_PEDS;i++){ Ped*pd=&peds[i]; if(!pd->used||pd->down>0) continue; V3 d=v3sub(pd->p,pl.p); float al=d.x*fw.x+d.z*fw.z,la=fabsf(d.x*fw.z-d.z*fw.x); if(al>0.3f&&al<9.0f&&la<al*0.4f+0.5f) ped_shot_down(pd,7,"TORCHED A PEDESTRIAN!"); }
    for(int i=0;i<N_CARS;i++){ Car*c=&cars[i]; if(!c->used||c->ai==AI_PLAYER||c->ai==AI_WRECK) continue; V3 d=v3sub(c->p,pl.p); float al=d.x*fw.x+d.z*fw.z,la=fabsf(d.x*fw.z-d.z*fw.x); if(al>0.3f&&al<10.0f&&la<al*0.4f+1.7f) car_shot_at(c,40*dt); } } }
static void cops_shoot(void*cv,float dt,float dist){ Car*c=(Car*)cv; /* police open fire from 2 stars up */
  if(heat<2.0f||dist>30.0f||dist<2.0f) return; c->shoot-=dt; if(c->shoot>0) return; c->shoot=0.9f+(R()%60)*0.01f;
  V3 tp=pl.car>=0?cars[pl.car].p:pl.p; for(float t=2.0f;t<dist;t+=1.5f){ V3 q=v3(c->p.x+(tp.x-c->p.x)*t/dist,0,c->p.z+(tp.z-c->p.z)*t/dist); if(solid_at(q.x,q.z)) return; }
  for(int i=0;i<4;i++) if(ctr_t[i]<=0){ ctr_o[i]=v3(c->p.x,c->p.y+1.4f,c->p.z); ctr_e[i]=v3(tp.x,tp.y+1.1f,tp.z); ctr_t[i]=0.12f; break; }
  sfx_play(SFX_PISTOL,fmaxf(0.15f,0.6f-dist/60.0f)); if(R()%100<38){ if(pl.car<0) pl.hp-=6; else cars[pl.car].hp-=5; shake=fmaxf(shake,0.1f); } }static void spawn_ped(V3 around){ for(int i=0;i<N_PEDS;i++) if(!peds[i].used){ for(int t=0;t<20;t++){ float a=RF()*6.28f,d=18+RF()*45; float x=around.x+cosf(a)*d,z=around.z+sinf(a)*d; int tx=(int)floorf(x/TS),ty=(int)floorf(z/TS); if(tx<0||ty<0||tx>=MAP_W||ty>=MAP_H) continue; int tg=MAP_GROUND(tx,ty); if(!tile_walk(tx,ty)&&!(tg==T_GRASS&&!MAP_HT(tx,ty)&&(R()&3)==0)) continue; Ped*p=&peds[i]; memset(p,0,sizeof*p); p->used=1; p->p=v3(x,ground_y(x,z),z); p->yaw=RF()*6.28f; p->cloth=R()%NPC_USE; p->hp=20; p->speed=1.0f+RF()*0.6f; return; } return; } }
static void ped_update(Ped*p,float dt){
  if(p->down>0){ p->down-=dt; if(p->down<=0) p->used=0; return; }
  p->turn-=dt; if(p->turn<=0){ p->turn=1+RF()*4; if(p->flee<=0) p->yaw+=(RF()-0.5f)*2.4f; }
  float sp=p->flee>0?4.2f:p->speed; if(p->flee>0)p->flee-=dt; float nx=p->p.x+sinf(p->yaw)*sp*dt,nz=p->p.z+cosf(p->yaw)*sp*dt; int tx=(int)(nx/TS),ty=(int)(nz/TS);
  int okt=0; if(tx>=0&&ty>=0&&tx<MAP_W&&ty<MAP_H){ int tg=MAP_GROUND(tx,ty); okt=tile_walk(tx,ty)||(tile_road(tx,ty)&&(tg==T_XWALK_H||tg==T_XWALK_V))||(tg==T_GRASS&&!MAP_HT(tx,ty)); } world_probe(p->p.y); int no=!okt||solid_at(nx,nz); world_probe(1.0e9f); if(no){ p->yaw+=2.0f+RF(); } else { p->p.x=nx;p->p.z=nz; p->p.y=surf_y(nx,nz,p->p.y);} p->walk+=sp*dt*6.2832f/(p->flee>0?2.6f:1.7f);   /* one captured cycle per stride */
  { float d=p->yaw-p->face; while(d>3.14159f)d-=6.2831853f; while(d<-3.14159f)d+=6.2831853f; p->face+=d*fminf(1.0f,dt*7.0f); }
  if(!p->keep&&v3len(v3sub(p->p,pl.p))>90) p->used=0; }
/* ---------- player ---------- */
static const uint16_t dutch_at[2]={1204,1309}; static uint16_t dutchm[2];   /* Dutch's place, by the garages just up from Bony's (about 80 m) */
static uint16_t spotm[6][2], svcm[5][2]; /* marker/interaction points moved off the roadway onto the nearest sidewalk */
static int dutch_waiting(void);
static int ch3_ready(void); static int story_ready(void); static const char*story_prompt(void); static void story_start(int); static void story_draw(float); static int ch4_ready(void); static void ch4_start(void);
static int story_done; static void ch3_start(void);
static void scene_play(int ch);
static V3 dutch_pos(void);
static void snap_point(const uint16_t*in,uint16_t*out){ int x=in[0],y=in[1]; out[0]=in[0]; out[1]=in[1]; if(!tile_road(x,y)&&tile_walk(x,y)) return;
  for(int r=1;r<=14;r++){ int bx=-1,by=-1,bd=1<<30; for(int dy=-r;dy<=r;dy++)for(int dx=-r;dx<=r;dx++){ if(abs(dx)!=r&&abs(dy)!=r) continue; int tx=x+dx,ty=y+dy; if(tx<0||ty<0||tx>=MAP_W||ty>=MAP_H) continue; if(!tile_walk(tx,ty)||tile_road(tx,ty)||MAP_HT(tx,ty)) continue; int d=dx*dx+dy*dy; if(d<bd){ bd=d; bx=tx; by=ty; } } if(bx>=0){ out[0]=bx; out[1]=by; return; } } }
static void snap_init(void){ for(int i=0;i<6;i++) snap_point(spot_pos[i],spotm[i]); for(int i=0;i<5;i++) snap_point(svc_pos[i],svcm[i]); dutchm[0]=dutch_at[0]; dutchm[1]=dutch_at[1]; }   /* picked by hand: a house front with a clear yard */
static V3 house_pos(void){ return tilev(svc_pos[3][0]+0.5f,svc_pos[3][1]+2.5f); }
static void respawn(V3 at){ pl.p=at; pl.car=-1; pl.hp=100; pl.dead=0; heat=0; for(int i=0;i<N_CARS;i++) if(cars[i].ai==AI_COP) cars[i].used=0; }
static void roll_prices(void){ for(int s=0;s<6;s++)for(int g=0;g<N_GOODS;g++){ int p=glo[g]+R()%(ghi[g]-glo[g]+1); p=p*gbias[s][g]/100; G.price[s][g]=R()%100<16?0:p; } }
static int held(void){ int n=0; for(int i=0;i<N_GOODS;i++)n+=G.inv[i]; return n; }
static void new_day(int spot){ G.day++; G.debt+=G.debt/10; roll_prices(); int r=R()%100,g=R()%N_GOODS; char b[64];
  if(r<10){ G.price[spot][g]=ghi[g]*(3+R()%3); snprintf(b,64,"%s IS BONE DRY! BUYERS PAY CRAZY MONEY.",good_name[g]); say_lines("NEW DAY",b,NULL); }
  else if(r<19){ G.price[spot][g]=glo[g]/4+2; snprintf(b,64,"TOWN IS FLOODED WITH %s. DIRT CHEAP.",good_name[g]); say_lines("NEW DAY",b,NULL); }
  else if(r<27&&G.cash>200){ int loss=G.cash/(4+R()%4); G.cash-=loss; snprintf(b,64,"YOU GOT ROLLED IN AN ALLEY! LOST $%d",loss); say_lines("NEW DAY",b,NULL); }
  else if(r<33&&held()<G.space){ int n=2+R()%6; g=2+R()%4; G.inv[g]+=n; snprintf(b,64,"FOUND A STASHED BACKPACK! +%d %s",n,good_name[g]); say_lines("NEW DAY",b,NULL); }
  else if(r<40&&held()>=8){ int fee=300+held()*6; if(G.cash>=fee){ G.cash-=fee; snprintf(b,64,"COP CHECKPOINT. YOU SLIPPED THEM $%d.",fee); } else { for(int i=0;i<N_GOODS;i++)G.inv[i]=0; snprintf(b,64,"COP CHECKPOINT. THEY TOOK YOUR STASH!"); } say_lines("NEW DAY",b,NULL); }
  else say_lines("NEW DAY",NULL,NULL); }
static void open_trade(int s){ paused=0; if(G.last_spot>=0&&G.last_spot!=s){ if(!freeroam&&G.day>=30){ state=2; return; } G.last_spot=s; new_day(s); } else G.last_spot=s; state=1; cursor=0; }
static int game_state_valid(const GameState*g){
  if(!g) return 0;
  if(g->cash<0||g->cash>100000000) return 0;
  if(g->debt<0||g->debt>100000000) return 0;
  if(g->day<1||g->day>30) return 0;
  if(g->space<1||g->space>10000) return 0;
  if(g->last_spot<-1||g->last_spot>=6) return 0;
  if(g->ended!=0&&g->ended!=1) return 0;
  int total=0; for(int i=0;i<N_GOODS;i++){ if(g->inv[i]<0||g->inv[i]>g->space) return 0; total+=g->inv[i]; }
  if(total>g->space) return 0;
  for(int s=0;s<6;s++) for(int i=0;i<N_GOODS;i++) if(g->price[s][i]<0||g->price[s][i]>1000000) return 0;
  return 1;
}
static int save_game(void){
  if(freeroam) return 1;
  const char*tmp="save.dat.tmp"; FILE*f=fopen(tmp,"wb"); if(!f) return 0;
  int ok=fwrite("SSP1",1,4,f)==4 && fwrite(&G,sizeof G,1,f)==1 && fwrite(&gtime,4,1,f)==1;
  if(fclose(f)!=0) ok=0;
  if(!ok){ remove(tmp); return 0; }
  if(rename(tmp,"save.dat")!=0){ remove(tmp); return 0; }
  return 1;
}
static int load_game(void){
  FILE*f=fopen("save.dat","rb"); if(!f) return 0;
  char m[4]; GameState tmp; float tm=0; int ok=0;
  if(fseek(f,0,SEEK_END)==0){ long sz=ftell(f);
    if(sz==(long)(4+sizeof(GameState)+4) && fseek(f,0,SEEK_SET)==0
       && fread(m,1,4,f)==4 && !memcmp(m,"SSP1",4)
       && fread(&tmp,sizeof tmp,1,f)==1 && fread(&tm,4,1,f)==1
       && isfinite(tm) && tm>=0.0f && tm<=24*60*30.0f && game_state_valid(&tmp)){ G=tmp; gtime=tm; ok=1; }
  }
  fclose(f); return ok;
}
static void train_init(void); static void train_update(float dt); static int train_blocks(const Car*c); static void train_draw(V3 eye,V3 fw,float amb,float r,float g,float b);
void game_init(void){
  world_init(); build_props(); node_bins_init();
  /* Bony himself is built below with the other photo people (original PSP and fallback only) */
  /* outfits taken from the Street Science NPC atlas: jacket, pants, skin, hair, style */
  #define C3(r,g,b) RGBA(r,g,b,255)
  static const uint32_t jk[NPC_N]={C3(32,40,76),C3(224,224,222),C3(52,56,78),C3(104,70,72),C3(60,110,64),C3(34,34,38),C3(176,178,184),C3(200,48,52),C3(36,36,40),C3(228,150,170),C3(236,236,238),C3(170,44,40),C3(30,30,34),C3(36,36,42),C3(196,180,150),C3(60,84,150),C3(230,230,232),C3(190,214,60),C3(40,38,38)},
    pn[NPC_N]={C3(70,92,128),C3(170,152,118),C3(74,92,128),C3(72,92,130),C3(74,94,130),C3(68,88,124),C3(82,104,140),C3(76,104,150),C3(130,134,142),C3(70,96,140),C3(86,114,156),C3(72,92,130),C3(28,28,32),C3(36,36,42),C3(76,96,134),C3(146,134,104),C3(34,36,44),C3(40,50,76),C3(120,124,132)},
    sk[NPC_N]={C3(126,84,60),C3(96,62,44),C3(160,110,80),C3(150,100,74),C3(100,66,48),C3(110,74,54),C3(176,128,98),C3(176,126,98),C3(170,126,98),C3(224,176,146),C3(190,140,108),C3(166,120,92),C3(190,140,110),C3(186,136,108),C3(120,80,56),C3(176,130,100),C3(96,62,44),C3(150,104,78),C3(180,138,110)},
    hr[NPC_N]={C3(24,20,22),C3(26,20,18),C3(30,24,22),C3(28,22,20),C3(22,20,18),C3(24,20,18),C3(60,48,40),C3(40,28,24),C3(30,22,20),C3(218,186,120),C3(50,34,28),C3(30,24,22),C3(22,18,16),C3(40,26,22),C3(24,20,18),C3(34,26,22),C3(24,20,20),C3(24,20,18),C3(36,28,24)};
  static const int hst[NPC_N]={HS_SHORT_SLEEVES,HS_SHORT_SLEEVES,HS_HOODIE,0,HS_SHORT_SLEEVES,HS_SHORT_SLEEVES,HS_HOODIE,HS_LONG_HAIR|HS_SHORTS|HS_SHORT_SLEEVES,HS_LONG_HAIR|HS_SHORT_SLEEVES,HS_LONG_HAIR|HS_SHORT_SLEEVES,HS_LONG_HAIR|HS_SHORTS|HS_SHORT_SLEEVES,0,0,HS_LONG_HAIR,HS_SHORT_SLEEVES,HS_SHORTS|HS_SHORT_SLEEVES,HS_SHORT_SLEEVES,HS_SHORT_SLEEVES,HS_SHORT_SLEEVES};
  for(int d=0;d<2;d++){ mdl_detail=d?NPC_FAR_D:NPC_NEAR_D; Humanoid*set=d?npc_far:npc;
    for(int i=0;i<NPC_USE;i++){ hum_style=
#ifdef NPC_NOSTYLE
0
#else
hst[i]
#endif
; { static const uint32_t accc[6]={C3(150,40,40),C3(40,60,110),C3(60,64,72),C3(120,84,50),C3(40,90,70),C3(190,160,60)}, shoec[5]={C3(238,238,240),C3(34,34,38),C3(120,84,56),C3(200,60,50),C3(70,74,84)};
    int af=0; if(i%4==1||i==9) af|=HS_GLASSES; if(i%5==2) af|=HS_HAT; if(i%6==3) af|=HS_BAG; if(i%5==4||i==11) af|=HS_PACK; if(af&HS_HAT) af&=~HS_LONG_HAIR; if(i%3==0&&!(hum_style&(HS_SHORT_SLEEVES|HS_HOODIE|HS_SHORTS))) af|=HS_TIE; hum_style=(hum_style|af); hum_acc=accc[(i*5+1)%6]; hum_shoe=shoec[(i*3)%5]; }
  build_human(&set[i],jk[i],jk[i]&0xFF7F7F7F,pn[i],sk[i],hr[i],0,0); } } hum_style=0; hum_acc=0; hum_shoe=0;
  { extern const uint8_t npc_tex1[], npc_tex2[], npc_tex3[], npc_tex4[], npc_tex5[], npc_tex6[], npc_tex7[], npc_tex8[], npc_tex9[], npc_tex10[], npc_tex11[], npc_tex12[], npc_tex13[];
    extern const uint32_t npc_tex1_pal[], npc_tex2_pal[], npc_tex3_pal[], npc_tex4_pal[], npc_tex5_pal[], npc_tex6_pal[], npc_tex7_pal[], npc_tex8_pal[], npc_tex9_pal[], npc_tex10_pal[], npc_tex11_pal[], npc_tex12_pal[], npc_tex13_pal[];
    static const uint8_t*const tp[13]={npc_tex1,npc_tex2,npc_tex3,npc_tex4,npc_tex5,npc_tex6,npc_tex7,npc_tex8,npc_tex9,npc_tex10,npc_tex11,npc_tex12,npc_tex13};
    static const uint32_t*const pp[13]={npc_tex1_pal,npc_tex2_pal,npc_tex3_pal,npc_tex4_pal,npc_tex5_pal,npc_tex6_pal,npc_tex7_pal,npc_tex8_pal,npc_tex9_pal,npc_tex10_pal,npc_tex11_pal,npc_tex12_pal,npc_tex13_pal};
    /* face scale, eye row, shirt top, sleeves (0 none, 1 long, 2 tee) and build; the last one is Bony */
    static const struct { AtlasFit f; int style; } ph[13]={
      {{2900,213,474,1},0},{{2920,215,468,0},HS_SHORT_SLEEVES},{{2720,197,468,0},HS_SHORT_SLEEVES},
      {{2900,216,476,2},HS_LONG_HAIR|HS_SHORT_SLEEVES},{{2900,216,470,1},HS_FEM},{{2900,214,470,1},HS_LONG_HAIR},
      {{2900,210,470,1},0},{{2900,216,483,2},HS_FEM|HS_SHORT_SLEEVES},{{2900,218,466,2},HS_SHORT_SLEEVES},
      {{2900,212,476,2},HS_SHORT_SLEEVES},{{2900,208,481,2},HS_SHORT_SLEEVES},{{2900,210,469,0},HS_SHORT_SLEEVES},
      {{2900,210,466,2},HS_SHORT_SLEEVES} };
    for(int i=0;i<13;i++){ int t=gfx_tex_static8(256,256,tp[i],pp[i]), me=i==NPC_PHOTOS, wom=ph[i].style&(HS_FEM|HS_LONG_HAIR);
      for(int d=0;d<(me?1:2);d++){ Humanoid*h=me?&bony:&(d?npc_far:npc)[npc_photo[i]];
        for(int k=0;k<BONY_N;k++) mesh_free(&h->part[k]);
        mdl_detail=me?2:d?NPC_FAR_D:NPC_NEAR_D; hum_style=ph[i].style; build_human(h,jk[0],jk[0]&0xFF7F7F7F,pn[0],sk[6],hr[0],0,0); humanoid_atlas(h,t,&ph[i].f);
        if(!wom) for(int k=0;k<BONY_N;k++) for(int q=0;q<h->part[k].n;q++){ h->part[k].p[q].x*=1.08f; h->part[k].p[q].z*=1.06f; } } }   /* the men are as broad as their pictures */
    hum_style=0; }
  int wheel_tex=gfx_tex_static8(256,256,ct_wheels,ct_wheels_pal), skin_id[N_MODELS];
  for(int d=0;d<2;d++){ mdl_detail=d?0:1; CarModel*set=d?models_far:models;
  for(int i=0;i<N_MODELS;i++){ int car=mskin[i].skin;
    if(car<0){ build_car(&set[i],mspec[i].style,mspec[i].col,0); mesh_free(&set[i].wheel); build_car_wheel(&set[i].wheel,3,set[i].wheel_r,d,wheel_tex); continue; }
    const CarSkin*sk=&car_skins[car];
    if(!d) skin_id[i]=gfx_tex_static8(256,256,sk->px,sk->pal[mskin[i].paint<sk->colours?mskin[i].paint:0]);
    int same=-1; for(int j=0;j<i;j++) if(mskin[j].skin==car && (i==18)==(j==18)){ same=j; break; }   /* the gold car has its own rims */
    if(same>=0){ set[i]=set[same]; set[i].body.tex=skin_id[i]+1; continue; }   /* one mesh per car type, however many paints */
    build_car_skin(&set[i],sk,skin_id[i],d); build_car_wheel(&set[i].wheel,i==18?5:sk->wheel,sk->wheel_r,d,wheel_tex); } }
  { static const uint8_t*const tp[SPRINT_N]={sprint_tex0,sprint_tex1,sprint_tex2,sprint_tex3,sprint_tex4,sprint_tex5,sprint_tex6,sprint_tex7,sprint_tex8};
    static const uint32_t*const pp[SPRINT_N]={sprint_tex0_pal,sprint_tex1_pal,sprint_tex2_pal,sprint_tex3_pal,sprint_tex4_pal,sprint_tex5_pal,sprint_tex6_pal,sprint_tex7_pal,sprint_tex8_pal};
    static const uint32_t trim[SPRINT_N]={RGBA(190,138,40,255),RGBA(23,100,170,255),RGBA(194,31,39,255),RGBA(231,91,23,255),RGBA(26,107,173,255),RGBA(36,74,170,255),RGBA(192,32,28,255),RGBA(238,103,22,255),RGBA(158,14,20,255)};
    int tyre_tex=gfx_tex_static8(256,128,ct_tyres,ct_tyres_pal);
    for(int i=0;i<SPRINT_N;i++){ int t=gfx_tex_static8(256,256,tp[i],pp[i])+1;
      for(int d=0;d<2;d++){ CarModel*c=d?&spr_far[i]:&spr[i]; mdl_detail=d?0:1; build_sprint(c,d?RGBA(120,124,132,255):trim[i]); c->skin.tex=t;
        build_sprint_tyre(&c->wheel,0,c->wheel_r,0.10f,d,tyre_tex); build_sprint_tyre(&c->wheel_rl,1,c->rl_r,0.17f,d,tyre_tex); build_sprint_tyre(&c->wheel_rr,2,c->rr_r,0.25f,d,tyre_tex);   /* far cars share one model: plain steel frame */
        mesh_trim(&c->body); mesh_trim(&c->skin); mesh_trim(&c->wheel); mesh_trim(&c->wheel_rl); mesh_trim(&c->wheel_rr);
        /* memory is tight: the field shares one set of panels and wheels (and one whole far model); only the livery and frame colour differ */
        if(i){ const CarModel*one=d?&spr_far[0]:&spr[0];
          mesh_free(&c->skin); c->skin=one->skin; c->skin.tex=t; mesh_free(&c->wheel); c->wheel=one->wheel; mesh_free(&c->wheel_rl); c->wheel_rl=one->wheel_rl; mesh_free(&c->wheel_rr); c->wheel_rr=one->wheel_rr;
          if(d){ mesh_free(&c->body); c->body=one->body; } } } }
    /* Bony's car (the first) gets gold rear wheels; the others already hold copies of the shared set */
    build_sprint_tyre(&spr[0].wheel_rl,3,spr[0].rl_r,0.17f,0,tyre_tex); build_sprint_tyre(&spr[0].wheel_rr,3,spr[0].rr_r,0.25f,0,tyre_tex); }
  mdl_detail=2;
  memset(wmesh,0,sizeof wmesh);
  { uint32_t dk=RGBA(40,42,48,255),gr=RGBA(120,124,132,255),wd=RGBA(120,78,40,255);
    m_box(&wmesh[W_BAT],v3(0,-0.03f,0.38f),v3(0.06f,0.06f,0.78f),RGBA(184,140,84,255)); m_box(&wmesh[W_BAT],v3(0,-0.025f,0.06f),v3(0.04f,0.04f,0.2f),RGBA(30,30,34,255));
    m_box(&wmesh[W_PISTOL],v3(0,-0.02f,0.12f),v3(0.045f,0.05f,0.22f),dk); m_box(&wmesh[W_PISTOL],v3(0,-0.1f,0.04f),v3(0.04f,0.1f,0.06f),RGBA(30,30,34,255)); m_box(&wmesh[W_PISTOL],v3(0,0.03f,0.12f),v3(0.025f,0.015f,0.2f),gr);
    m_box(&wmesh[W_SMG],v3(0,-0.02f,0.15f),v3(0.05f,0.07f,0.34f),dk); m_box(&wmesh[W_SMG],v3(0,-0.14f,0.1f),v3(0.035f,0.12f,0.05f),RGBA(30,30,34,255)); m_box(&wmesh[W_SMG],v3(0,0,0.4f),v3(0.025f,0.025f,0.16f),gr);
    m_box(&wmesh[W_SHOTGUN],v3(0,0,0.4f),v3(0.04f,0.04f,0.7f),gr); m_box(&wmesh[W_SHOTGUN],v3(0,-0.04f,-0.1f),v3(0.05f,0.08f,0.3f),wd); m_box(&wmesh[W_SHOTGUN],v3(0,-0.04f,0.35f),v3(0.06f,0.06f,0.18f),wd);
    m_box(&wmesh[W_FLAME],v3(0,-0.2f,-0.1f),v3(0.14f,0.28f,0.14f),RGBA(190,40,36,255)); m_box(&wmesh[W_FLAME],v3(0,0,0.3f),v3(0.035f,0.035f,0.5f),RGBA(190,194,202,255)); m_box(&wmesh[W_FLAME],v3(0,0,0.58f),v3(0.055f,0.055f,0.06f),RGBA(240,140,30,255));
    m_box(&wmesh[W_ROCKET],v3(0,0.05f,0.2f),v3(0.11f,0.11f,0.9f),RGBA(84,96,64,255)); m_box(&wmesh[W_ROCKET],v3(0,0.05f,-0.25f),v3(0.14f,0.14f,0.08f),dk); m_box(&wmesh[W_ROCKET],v3(0,0.15f,0.1f),v3(0.03f,0.05f,0.05f),dk); }
  G.cash=2000; G.debt=5500; G.day=1; G.space=100; G.last_spot=-1; roll_prices(); { for(int i=0;i<N_MODELS;i++){ mesh_trim(&models[i].body); mesh_trim(&models[i].wheel); mesh_trim(&models_far[i].body); mesh_trim(&models_far[i].wheel); } for(int i=0;i<NPC_N;i++) for(int j=0;j<BONY_N;j++){ mesh_trim(&npc[i].part[j]); mesh_trim(&npc_far[i].part[j]); } for(int j=0;j<BONY_N;j++) mesh_trim(&bony.part[j]);
#ifdef HOSTDBG
 { long a0=0,a1=0; for(int i=0;i<NPC_USE;i++) for(int j=0;j<BONY_N;j++){ a0+=npc[i].part[j].n; a1+=npc_far[i].part[j].n; } printf("NPCVERTS near %ld far %ld  (x20B = %ld / %ld KB)\n",a0,a1,a0*20/1024,a1*20/1024); }
#endif
 for(int i=0;i<W_N;i++) mesh_trim(&wmesh[i]); } save_found=load_game(); opts_load(); season_load();
  snap_init(); train_init(); respawn(house_pos()); pl.yaw=3.14159f; cam_yaw=3.14159f;
  int road_node=0; float road_dist=1.0e9f; for(int n=0;n<N_NODES;n++){ V3 q=tilev(node_pos[n][0]/NODE_SUB,node_pos[n][1]/NODE_SUB); float d=v3len(v3sub(q,pl.p)); if(d<road_dist){road_dist=d;road_node=n;} } int road_next=-1; float road_len=-1; for(int k=0;k<6;k++){ int n=node_link[road_node][k]; if(n<0)continue; V3 q=tilev(node_pos[n][0]/NODE_SUB,node_pos[n][1]/NODE_SUB); float d=v3len(v3sub(q,tilev(node_pos[road_node][0]/NODE_SUB,node_pos[road_node][1]/NODE_SUB))); if(d>road_len){road_len=d;road_next=n;} } V3 car_spawn=tilev(node_pos[road_node][0]/NODE_SUB,node_pos[road_node][1]/NODE_SUB),car_dir=v3(0,0,1); if(road_next>=0){ V3 q=tilev(node_pos[road_next][0]/NODE_SUB,node_pos[road_next][1]/NODE_SUB); car_dir=v3norm(v3sub(q,car_spawn)); } V3 lane_off=v3(-car_dir.z*1.8f,0,car_dir.x*1.8f); car_spawn=v3add(car_spawn,lane_off); if(solid_at(car_spawn.x,car_spawn.z))car_spawn=v3sub(car_spawn,v3mul(lane_off,2)); Car*c=car_new(CK_LOWRIDER,AI_PARKED,car_spawn,atan2f(car_dir.x,car_dir.z),RGBA(122,52,170,255)); if(c)c->mdl=MDL_LOW;
  for(int i=0;i<N_PARKED;i++){ Car*pc=car_new(parked_pos[i][0]==2?CK_PICKUP:CK_SEDAN,AI_PARKED,tilev(parked_pos[i][1]+0.5f,parked_pos[i][2]+0.5f),parked_pos[i][3]*6.2831853f/4096,carcol[i%8]); }
}
/* ---------- drawing helpers ---------- */
static float cam_r[3],cam_u[3];
enum { MT_DELIVER, MT_CAR, MT_KILL, MT_EVADE, MT_RACE, MT_FARE, MT_LUNCH, MT_HAUL, MT_OVAL, MT_N };
#define MT_SHOP 5 /* the jobs before this one come from Bony's Body Shop; the rest start at their own businesses */
static struct { int act,type,stage,n,tgt,pay,done,car; float t,t0,hp,dmg,cd,ang,prog; int fin; V3 pt[5]; int at[5]; int story; } ms; static int ms_next, ms_done;
static void glow_quad(V3 p,float r,uint32_t col){ Vtx*v=gfx_alloc(6); if(!v) return; V3 R_=v3(cam_r[0]*r,cam_r[1]*r,cam_r[2]*r),U=v3(cam_u[0]*r,cam_u[1]*r,cam_u[2]*r);
  V3 a=v3sub(v3sub(p,R_),U),b=v3sub(v3add(p,R_),U),c=v3add(v3add(p,R_),U),d=v3add(v3sub(p,R_),U); v[0]=(Vtx){0,1,col,a.x,a.y,a.z};v[1]=(Vtx){1,1,col,b.x,b.y,b.z};v[2]=(Vtx){1,0,col,c.x,c.y,c.z};v[3]=v[0];v[4]=v[2];v[5]=(Vtx){0,0,col,d.x,d.y,d.z}; gfx_tex(tex_glow); gfx_tris(v,6); }
static void draw_marker(V3 p,float tm,uint32_t col){  int n=14; Vtx*v=gfx_alloc(n*6); if(!v) return; int k=0; float H=16,r=1.6f; int ra=(col&255),ga=(col>>8)&255,ba=(col>>16)&255;
  for(int i=0;i<n;i++){ float a0=6.2831853f*i/n+tm*0.6f,a1=6.2831853f*(i+1)/n+tm*0.6f; uint32_t lo=RGBA(ra,ga,ba,150),hi=RGBA(ra,ga,ba,0);
    V3 A=v3(p.x+cosf(a0)*r,p.y,p.z+sinf(a0)*r),B=v3(p.x+cosf(a1)*r,p.y,p.z+sinf(a1)*r),C=v3(B.x,p.y+H,B.z),D=v3(A.x,p.y+H,A.z);
    v[k++]=(Vtx){0,0,lo,A.x,A.y,A.z};v[k++]=(Vtx){0,0,lo,B.x,B.y,B.z};v[k++]=(Vtx){0,0,hi,C.x,C.y,C.z};v[k++]=(Vtx){0,0,lo,A.x,A.y,A.z};v[k++]=(Vtx){0,0,hi,C.x,C.y,C.z};v[k++]=(Vtx){0,0,hi,D.x,D.y,D.z}; }
  gfx_tex(-1); gfx_blend(1); gfx_tris(v,k); gfx_blend(0); }
static void tile_rgb(int x,int y,int*r,int*g,int*b){ if(x<0||y<0||x>=MAP_W||y>=MAP_H){*r=20;*g=24;*b=34;return;} if(MAP_HT(x,y)){*r=90;*g=84;*b=96;return;} int gg=MAP_GROUND(x,y); if(tile_road(x,y)){*r=200;*g=196;*b=170;return;} if(tile_water(x,y)){*r=60;*g=100;*b=170;return;} if(gg==T_GRASS||gg==T_PARK||gg==T_TURF_A||gg==T_TURF_B){*r=64;*g=104;*b=64;return;} if(gg==T_RAIL){*r=120;*g=70;*b=50;return;} *r=130;*g=130;*b=134; }
static void outline_text(int x,int y,const char*t,uint32_t c,int sc){ draw_text(x+sc,y+sc,t,RGBA(0,0,0,255),sc); draw_text(x-sc,y+sc,t,RGBA(0,0,0,255),sc); draw_text(x+sc,y-sc,t,RGBA(0,0,0,255),sc); draw_text(x-sc,y-sc,t,RGBA(0,0,0,255),sc); draw_text(x,y,t,c,sc); }
/* real places the jobs send you to, in world metres; moved onto the nearest sidewalk when used */
static const struct { const char*name; float x,z; } jplace[]={
  {"COLEMAN HOUSE",2562,2649},{"SQUARE CAFE",2605,2517},{"MILLER'S HARDWARE",2481,2597},
  {"CVS",2649,2489},{"JUNIATA VALLEY BANK",2568,2529},{"EAST END COFFEE",2656,2528},{"THE COURTHOUSE",2387,2599},
  {"THE POST OFFICE",2478,2707},{"MILLER CINEMA",2522,2677},{"THE BOROUGH BUILDING",2536,2455},{"DOWNTOWN OIP",2687,2537},{"MIDDLE ROAD SPEEDWAY",1080,4075}};   /* the last one is only the race sign-up, never a delivery */
#define N_DEST (N_JOBPLACE-1)
#define N_JOBPLACE ((int)(sizeof jplace/sizeof jplace[0]))
static const int job_at[MT_N-MT_SHOP]={0,1,2,N_JOBPLACE-1};   /* where TAXI FARES, LUNCH RUN and HANDLE WITH CARE start */
static V3 job_pos(int i){ static V3 at[N_JOBPLACE]; static uint8_t got[N_JOBPLACE]; if(got[i]) return at[i]; got[i]=1;
  const char*key=jplace[i].name; if(!strncmp(key,"THE ",4)) key+=4;
  if(!strcmp(key,"MIDDLE ROAD SPEEDWAY")) return at[i]=tilev(1080/TS,4075/TS);   /* the infield of the oval */
  if(!strcmp(key,"MILLER CINEMA")) return at[i]=tilev(2505/TS,2651/TS);   /* the photo landmarks have no board: their own fronts */
  if(!strcmp(key,"DOWNTOWN OIP")) return at[i]=tilev(2674/TS,2514/TS);
  if(!strcmp(key,"COLEMAN HOUSE")) return at[i]=tilev(2541.4f/TS,2622/TS);
  float x,z; if(business_front(key,&x,&z)) return at[i]=tilev(x/TS,z/TS);
  uint16_t in[2]={(uint16_t)(jplace[i].x/TS),(uint16_t)(jplace[i].z/TS)},out[2]; snap_point(in,out); return at[i]=tilev(out[0]+0.5f,out[1]+0.5f); }
static void draw_radar(float cx,float cy,float rad,float yaw){
  V3 c=pl.car>=0?cars[pl.car].p:pl.p; float sy=sinf(yaw),cy2=cosf(yaw); float range=75;
  draw_poly_fan(cx,cy,rad+3.5f,28,RGBA(18,18,22,255),0,6.2831853f); draw_poly_fan(cx,cy,rad+2.0f,28,RGBA(235,235,238,255),0,6.2831853f); draw_poly_fan(cx,cy,rad,28,RGBA(46,70,52,255),0,6.2831853f); world_radar(cx,cy,rad,c,yaw,range);
  #define BLIP(wx,wz,col,sz) { float dx=(wx)-c.x,dz=(wz)-c.z; float sxx=(-cy2*dx+sy*dz)/range*rad, syy=-(sy*dx+cy2*dz)/range*rad; float dd=sqrtf(sxx*sxx+syy*syy); if(dd>rad-3){ sxx*=(rad-3)/dd; syy*=(rad-3)/dd; } draw_rect(cx+sxx-(sz)/2,cy+syy-(sz)/2,sz,sz,col); }
  for(int s=0;s<6;s++) BLIP(spotm[s][0]*TS+TS/2,spotm[s][1]*TS+TS/2,RGBA(255,214,40,255),5)
  if(!ms.act) BLIP(svcm[1][0]*TS+TS/2,svcm[1][1]*TS+TS/2,RGBA(80,160,255,255),5)
  if(!ms.act) for(int j=0;j<MT_N-MT_SHOP;j++){ V3 p=job_pos(job_at[j]); BLIP(p.x,p.z,RGBA(255,130,30,255),5) }
  if(ms.act&&ms.type==MT_OVAL) for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_RACER) BLIP(cars[i].p.x,cars[i].p.z,RGBA(255,90,90,255),4)
  if(ms.act&&ms.type!=MT_EVADE&&ms.type!=MT_OVAL){ V3 mt_=ms.type==MT_KILL||(ms.type==MT_FARE&&ms.stage==0)?peds[ms.tgt].p:ms.type==MT_CAR&&ms.stage==0?cars[ms.tgt].p:ms.pt[ms.stage<ms.n?ms.stage:ms.n-1]; BLIP(mt_.x,mt_.z,RGBA(60,230,255,255),6) }
  if(dutch_waiting()||ch3_ready()||ch4_ready()||story_ready()) BLIP(dutchm[0]*TS+TS/2,dutchm[1]*TS+TS/2,RGBA(230,90,230,255),5)
  for(int s=0;s<5;s++) if(s==3||s==4||s==2) BLIP(svcm[s][0]*TS+TS/2,svcm[s][1]*TS+TS/2,s==2?RGBA(240,240,240,255):RGBA(90,230,120,255),4)
  for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_CHASER) BLIP(cars[i].p.x,cars[i].p.z,RGBA(255,60,60,255),5)
  for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_COP) BLIP(cars[i].p.x,cars[i].p.z,(((int)(gtime*60))&2)?RGBA(70,110,255,255):RGBA(255,50,50,255),4)
  { /* north marker: world -z maps to screen */ float dxn=0,dzn=-1; float sxx=(-cy2*dxn+sy*dzn)/range*rad,syy=-(sy*dxn+cy2*dzn)/range*rad; float dd=sqrtf(sxx*sxx+syy*syy); if(dd>0.01f){ sxx=sxx/dd*(rad-8); syy=syy/dd*(rad-8); } draw_text((int)(cx+sxx-3),(int)(cy+syy-5),"N",RGBA(255,255,255,255),1); }
  /* player arrow (always pointing up, rotated by relative heading) */ float rel=(pl.car>=0?cars[pl.car].yaw:pl.yaw)-yaw; Vtx a[3]; float s2=sinf(rel),c2=cosf(rel); uint32_t w=RGBA(255,255,255,255);
  a[0]=(Vtx){0,0,w,cx+s2*6,cy-c2*6,0}; a[1]=(Vtx){0,0,w,cx+(-c2*4.5f)-s2*4,cy+(-s2*4.5f)+c2*4,0}; a[2]=(Vtx){0,0,w,cx+(c2*4.5f)-s2*4,cy+(s2*4.5f)+c2*4,0}; gfx_tex(-1); gfx_tris(a,3); }
/* ---------- main frame ---------- */
/* sweep: one road junction in every 256 m square of the town that has one */
int game_debug_sweep(int i){
  int seen=0; for(int cz=0;cz<20;cz++) for(int cx=0;cx<20;cx++){ float mx=(cx+0.5f)*256.0f,mz=(cz+0.5f)*256.0f,best=128.0f*128.0f; int at=-1;
      for(int n=0;n<N_NODES;n++){ float dx=node_pos[n][0]/(float)NODE_SUB*TS-mx,dz=node_pos[n][1]/(float)NODE_SUB*TS-mz; if(fabsf(dx)<128&&fabsf(dz)<128&&dx*dx+dz*dz<best){ best=dx*dx+dz*dz; at=n; } }
      if(at<0) continue; if(seen++==i){ game_debug_teleport(node_pos[at][0]/(float)NODE_SUB,node_pos[at][1]/(float)NODE_SUB,0.0f); return 1; } }
  return 0; }
void game_debug_turn(float yaw){ pl.yaw=cam_yaw=yaw; }
/* test only: carry the player's car along a fixed route at a set speed (x,z in metres) */
void game_debug_fly(float x,float z,float yaw){
  if(pl.car<0) game_debug_host_car_at(x/TS,z/TS,yaw);
  if(pl.car<0) return; Car*c=&cars[pl.car]; c->p.x=x; c->p.z=z; c->p.y=ground_y(x,z); c->yaw=yaw; c->v=0; pl.p=c->p; pl.yaw=cam_yaw=yaw; pl.hp=100; heat=0; }
void game_debug_teleport(float tx,float ty,float yaw){
  /* Host scene teleports must also detach from a player-controlled vehicle;
   * otherwise screenshots keep following the old car instead of the landmark. */
  if(pl.car>=0&&pl.car<N_CARS&&cars[pl.car].used){ cars[pl.car].ai=AI_PARKED; cars[pl.car].v=0; }
  pl.car=-1; pl.p=tilev(tx,ty); pl.yaw=yaw; cam_yaw=yaw;
}
void game_debug_get_position(float *x,float *z){
  V3 p=(pl.car>=0&&pl.car<N_CARS&&cars[pl.car].used)?cars[pl.car].p:pl.p;
  if(x)*x=p.x; if(z)*z=p.z;
}
void game_debug_set_time(float h){ gtime=h*60; }
void game_debug_enter_car(void){ /* also used by test scripts */ int c=near_car(pl.p,40); if(c>=0){ pl.car=c; cars[c].ai=AI_PLAYER; } }
void game_debug_host_car_at(float tx,float ty,float yaw){ if(pl.car>=0&&pl.car<N_CARS&&cars[pl.car].used)cars[pl.car].ai=AI_PARKED; pl.p=tilev(tx,ty); pl.yaw=yaw; cam_yaw=yaw; Car*c=car_new(CK_LOWRIDER,AI_PLAYER,pl.p,yaw,RGBA(122,52,170,255)); if(c){c->mdl=MDL_LOW;pl.car=(int)(c-cars);} }
#ifdef HOSTDBG
void game_debug_lineup(int first,int n,int peds_flag){ V3 f=v3(sinf(pl.yaw),0,cosf(pl.yaw)),r=v3(f.z,0,-f.x);
  for(int i=0;i<n;i++){ float off=(i-(n-1)*0.5f)*2.5f; V3 p=v3add(pl.p,v3add(v3mul(f,peds_flag?4.5f:10.0f),v3mul(r,off*(peds_flag?0.5f:2.1f))));
    if(peds_flag){ for(int k=0;k<N_PEDS;k++) if(!peds[k].used){ memset(&peds[k],0,sizeof peds[k]); peds[k].used=1; peds[k].p=p; peds[k].yaw=peds[k].face=pl.yaw+(first<0?1.5708f:3.14159f); peds[k].speed=first<0?1.3f:0; peds[k].hp=100; peds[k].cloth=first<0?i:first+i; peds[k].turn=99; break; } }
    else { Car*c=car_new(CK_SEDAN,AI_PARKED,p,pl.yaw+1.5708f,0); if(c){ c->mdl=first+i; } } } }
#endif
void game_debug_open_trade(void){ open_trade(0); }
void game_debug_open_trade_at(int s){ open_trade(s); }
void game_debug_trade_message(const char*a,const char*b,const char*c){ say_lines(a,b,c); }
void game_debug_heat(float h){ heat=h; for(int i=0;i<3;i++) spawn_cop(pl.p); }
int game_debug_cop_status(float*nearest){ int n=0; float best=9999; for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_COP){ n++; float d=v3len(v3sub(cars[i].p,pl.p)); if(d<best)best=d; } *nearest=best; return n; }
static float dt_avg=0.033f;
/* inside the horizontal field of view (about 42 degrees each side), with a margin for object size */
static int in_view(float dx,float dz,V3 fw,float margin){ float f=dx*fw.x+dz*fw.z, side=fabsf(dx*fw.z-dz*fw.x); return f>-margin && side<f*1.0f+margin*1.5f; }
static uint32_t lerpc_rgb(uint32_t a,uint32_t b,float t){ int r=(a&255)+(int)(((int)(b&255)-(int)(a&255))*t),g=((a>>8)&255)+(int)((((int)(b>>8)&255)-(int)((a>>8)&255))*t),bb=((a>>16)&255)+(int)((((int)(b>>16)&255)-(int)((a>>16)&255))*t); return RGBA(r,g,bb,255); }
static void update_daylight(void){ float h=fmodf(gtime/60.0f,24); float d; if(h<5)d=0; else if(h<7.5f)d=(h-5)/2.5f*0.7f; else if(h<9)d=0.7f+(h-7.5f)/1.5f*0.3f; else if(h<16.5f)d=1; else if(h<19.5f)d=1-(h-16.5f)/3.0f*0.8f; else if(h<21.5f)d=0.2f-(h-19.5f)/2.0f*0.2f; else d=0; daylight=d>1?1:d<0?0:d; }
static void scene_start(void); static int ch4_heard;
static void do_cheat_input(const Pad*p){
  if(p->pressed&B_RIGHT) cheat_ltr=(cheat_ltr+1)%26; if(p->pressed&B_LEFT) cheat_ltr=(cheat_ltr+25)%26; if(p->pressed&B_UP) cheat_ltr=(cheat_ltr+5)%26; if(p->pressed&B_DOWN) cheat_ltr=(cheat_ltr+21)%26;
  if((p->pressed&B_CROSS)&&cheat_len<10){ cheat_buf[cheat_len++]='A'+cheat_ltr; cheat_buf[cheat_len]=0; }
  if((p->pressed&B_SQUARE)&&cheat_len>0) cheat_buf[--cheat_len]=0;
  int ret=menu_pw?5:0; if(p->pressed&B_CIRCLE){ state=ret; menu_pw=0; return; }
  if(p->pressed&(B_START|B_TRI)){ state=ret; menu_pw=0;
    if(!strcmp(cheat_buf,"JABRONI")){ cheat_guns=!cheat_guns; say(cheat_guns?"CHEAT: UNLIMITED GUNS ON":"CHEAT: UNLIMITED GUNS OFF"); }
    else if(!strcmp(cheat_buf,"SKAB")){ cheat_nowanted=!cheat_nowanted; say(cheat_nowanted?"CHEAT: NO WANTED LEVEL ON":"CHEAT: NO WANTED LEVEL OFF"); }
    else if(!strcmp(cheat_buf,"MOUSE")){ scene_start(); return; }
    else if(!strcmp(cheat_buf,"DUTCH")){ scene_play(2); return; }
    else if(!strcmp(cheat_buf,"SEDAN")){ if(!freeroam){ ms.act=0; if(story_done<2) story_done=2; ch3_start(); state=0; paused=0; return; } }
    else if(!strcmp(cheat_buf,"GREEN")){ if(!freeroam){ ms.act=0; if(story_done<3) story_done=3; ch4_heard=0; ch4_start(); state=0; paused=0; return; } }
    else if(!strcmp(cheat_buf,"FIRE")||!strcmp(cheat_buf,"TAPE")||!strcmp(cheat_buf,"FINAL")){ if(!freeroam){ int ch=cheat_buf[0]=='T'?6:cheat_buf[1]=='I'&&cheat_buf[2]=='N'?7:5; ms.act=0; story_done=ch-1; story_start(ch); state=0; paused=0; return; } }
    else if(!strcmp(cheat_buf,"TIMMY")){ cheat_god=!cheat_god; say(cheat_god?"CHEAT: UNLIMITED LIVES ON":"CHEAT: UNLIMITED LIVES OFF"); }
    else say("UNKNOWN CODE"); } }
static void draw_cheat(void){ draw_rect(0,0,SCR_W,SCR_H,RGBA(8,10,24,200)); draw_rect(60,50,360,160,RGBA(22,26,52,240)); draw_rect(60,50,360,22,RGBA(190,150,30,255));
  draw_text(68,54,"ENTER CHEAT CODE",RGBA(20,16,8,255),1); char b[24]; snprintf(b,24,"%s_",cheat_buf); draw_text(80,92,b,RGBA(255,230,90,255),2);
  snprintf(b,24,"LETTER: %c",'A'+cheat_ltr); draw_text(80,130,b,RGBA(210,214,230,255),2);
  draw_text(68,168,"LEFT/RIGHT = LETTER (UP/DOWN = +-5)",RGBA(150,160,200,255),1); draw_text(68,180,"X ADD   SQ DELETE   START OK   O CANCEL",RGBA(150,160,200,255),1); }
static void do_trade_input0(const Pad*p){
  if(trade_page){ if(p->pressed&B_UP) cursor=(cursor+5)%6; if(p->pressed&B_DOWN) cursor=(cursor+1)%6; int w=cursor+1;
    if(p->pressed&B_CROSS){ if(!G.wh[w]){ if(G.cash<wprice[w]) say("NOT ENOUGH CASH."); else { G.cash-=wprice[w]; G.wh[w]=1; G.wa[w]+=wpack[w]; cur_w=w; char b[64]; snprintf(b,64,"BOUGHT %s",wname[w]); say(b); } }
      else if(!wpack[w]) say("YOU ALREADY OWN THAT."); else if(G.wa[w]>=wmax[w]) say("AMMO IS FULL."); else if(G.cash<wapr[w]) say("NOT ENOUGH CASH."); else { G.cash-=wapr[w]; G.wa[w]+=wpack[w]; if(G.wa[w]>wmax[w]) G.wa[w]=wmax[w]; say("BOUGHT AMMO"); } }
    if(p->pressed&B_SQUARE){ trade_page=0; cursor=0; }
    if(p->pressed&B_TRI){ state=0; trade_page=0; if(!save_game()) say("SAVE FAILED"); } return; }
  if(p->pressed&B_SQUARE){ trade_page=1; cursor=0; return; }
  int n=N_GOODS+1; if(p->pressed&B_UP) cursor=(cursor+n-1)%n; if(p->pressed&B_DOWN) cursor=(cursor+1)%n; int s=G.last_spot<0?0:G.last_spot; int big=(p->held&B_R)?1:0;
  if(cursor<N_GOODS){ int pr=G.price[s][cursor];
    if(pr&&(p->pressed&B_CROSS)){ int want=big?10:1; for(int cnt=0;cnt<want&&G.cash>=pr&&held()<G.space;cnt++){ G.cash-=pr; G.inv[cursor]++; } }
    if(pr&&(p->pressed&B_CIRCLE)){ int cnt=big?G.inv[cursor]:(G.inv[cursor]>0?1:0); if(cnt>G.inv[cursor])cnt=G.inv[cursor]; G.inv[cursor]-=cnt; G.cash+=cnt*pr; }
    else if(!pr&&(p->pressed&(B_CIRCLE|B_CROSS))) say("NOBODY HAS ANY TODAY."); }
  else { if(p->pressed&B_CROSS){ int pay=big?G.cash:500; if(pay>G.cash)pay=G.cash; if(pay>G.debt)pay=G.debt; G.cash-=pay; G.debt-=pay; if(G.debt<=0&&!G.ended){ G.ended=1; say("DEBT PAID OFF! YOU'RE FREE."); } } }
  if(p->pressed&B_TRI){ state=0; if(!save_game()) say("SAVE FAILED"); } }
static void do_trade_input(const Pad*p){ int c0=G.cash, k0=cursor, pg=trade_page; do_trade_input0(p); if(G.cash!=c0) sfx_play(SFX_CASH,1); else if(cursor!=k0||trade_page!=pg) sfx_play(SFX_CLICK,1); }
static void draw_trade(void){
  int s=G.last_spot<0?0:G.last_spot; draw_rect(0,0,SCR_W,SCR_H,RGBA(8,10,24,215)); draw_rect(20,10,440,252,RGBA(22,26,52,235)); draw_rect(20,10,440,22,RGBA(190,150,30,255));
  draw_text(28,14,spot_name[s],RGBA(20,16,8,255),1); char b[96]; if(freeroam) snprintf(b,96,"FREE ROAM"); else snprintf(b,96,"DAY %d/30",G.day); draw_text(380,14,b,RGBA(20,16,8,255),1);
  snprintf(b,96,"CASH $%d",G.cash); draw_text(30,36,b,RGBA(120,255,140,255),1); snprintf(b,96,"DEBT $%d",G.debt); draw_text(190,36,b,RGBA(255,100,100,255),1); snprintf(b,96,"POCKETS %d/%d",held(),G.space); draw_text(330,36,b,RGBA(200,200,230,255),1);
  if(trade_page){ draw_text(30,50,"ARMS DEALER",RGBA(255,170,90,255),1);
    for(int i=0;i<6;i++){ int w=i+1,y=66+i*19; uint32_t c=i==cursor?RGBA(255,230,90,255):RGBA(210,214,230,255); if(i==cursor) draw_rect(26,y-3,428,16,RGBA(60,66,120,255)); draw_text(34,y,wname[w],c,1);
      if(!G.wh[w]) snprintf(b,96,"$%d",wprice[w]); else if(wpack[w]) snprintf(b,96,"AMMO $%d",wapr[w]); else snprintf(b,96,"OWNED"); draw_text(190,y,b,c,1);
      if(G.wh[w]&&wpack[w]) snprintf(b,96,"HAVE %d",G.wa[w]); else if(G.wh[w]) snprintf(b,96,"OWNED"); else snprintf(b,96,"--"); draw_text(330,y,b,c,1); }
    if(msg_t>0){ for(int i=0;i<3;i++) if(msg[i][0]) draw_text(30,201+i*11,msg[i],RGBA(255,200,80,255),1); }
    draw_text(30,245,"X BUY WEAPON / AMMO   UP/DOWN   SQ BACK TO DRUGS   TRI LEAVE",RGBA(150,160,200,255),1); return; }
  for(int i=0;i<N_GOODS;i++){ int y=54+i*19; uint32_t c=i==cursor?RGBA(255,230,90,255):RGBA(210,214,230,255); if(i==cursor) draw_rect(26,y-3,428,16,RGBA(60,66,120,255)); draw_text(34,y,good_name[i],c,1); if(G.price[s][i]) snprintf(b,96,"$%d",G.price[s][i]); else snprintf(b,96,"--"); draw_text(170,y,b,c,1); snprintf(b,96,"HAVE %d",G.inv[i]); draw_text(300,y,b,c,1); }
  { int y=54+N_GOODS*19; uint32_t c=cursor==N_GOODS?RGBA(255,230,90,255):RGBA(255,170,170,255); if(cursor==N_GOODS) draw_rect(26,y-3,428,16,RGBA(60,66,120,255)); draw_text(34,y,"LOAN SHARK",c,1); draw_text(170,y,"PAY $500",c,1); draw_text(300,y,"(R = ALL)",c,1); }
  if(msg_t>0){ for(int i=0;i<3;i++) if(msg[i][0]) draw_text(30,201+i*11,msg[i],RGBA(255,200,80,255),1); }
  draw_text(30,245,"X BUY  O SELL  SQ ARMS DEALER  R = x10  TRI LEAVE",RGBA(150,160,200,255),1); }

/* ---------------- missions (given at Bony's Body Shop) ---------------- */
static const char*mt_name[MT_N]={"PACKAGE RUN","STOLEN WHEELS","SETTLE A SCORE","SHAKE THE COPS","DOWNTOWN DASH","TAXI FARES","LUNCH RUN","HANDLE WITH CARE","SPEEDWAY RACE NIGHT"};
static const int mt_pay[MT_N]={400,600,500,700,800,0,650,900,0};
static V3 ms_spot(int i){ return tilev(spotm[i][0]+0.5f,spotm[i][1]+0.5f); }
static int job_here(void){ for(int j=0;j<MT_N-MT_SHOP;j++){ V3 s=job_pos(job_at[j]); if(v3len(v3sub(pl.p,s))<5.0f) return MT_SHOP+j; } return -1; }
static int other_place(int not_){ int i; do i=R()%N_DEST; while(i==not_||v3len(v3sub(job_pos(i),job_pos(not_)))<70); return i; }
static V3 ms_shop(void){ return tilev(svcm[1][0]+0.5f,svcm[1][1]+0.5f); }
static float ms_len(void){ float L=0; V3 a=pl.p; for(int i=0;i<ms.n;i++){ L+=v3len(v3sub(ms.pt[i],a)); a=ms.pt[i]; } return L; }
/* ---------------- speedway season: ten race nights, points, lap times; kept in season.dat ---------------- */
#define SEASON_NIGHTS 10
#define SEASON_BONUS 5000
#define SEASON_MAGIC 0x324E5353   /* "SSN2" */
typedef struct { int magic, season, night, titles, pts[9], wins[9]; float best, record; } Season;   /* driver 0 is Bony, 1..8 match the sprint liveries; 8 is Tommy Slade */
static Season sn; static int heat_bonus=-1, feature_scored; static float race_clock, lap_from, last_lap; static int lap_no;
static float season_t; static int season_back, champ=-1;   /* champ: who took the title on the night just run */
static const char*const DRIVER[9]={"BONY #42","LARSON #57","MACRI #39M","DIETRICH #48","DEITZ #23","DAY #14","ABREU #24","GRAVEL #2","SLADE #13"};
static void season_reset(void){ float rec=sn.record; int titles=sn.titles, no=sn.season; memset(&sn,0,sizeof sn); sn.magic=SEASON_MAGIC; sn.record=rec; sn.titles=titles; sn.season=no+1; }
static void season_load(void){ Season t; FILE*f=fopen("season.dat","rb"); int ok=0; if(f){ ok=fread(&t,sizeof t,1,f)==1&&t.magic==SEASON_MAGIC&&t.night>=0&&t.night<=SEASON_NIGHTS&&t.season>0; fclose(f); } if(ok) sn=t; else { memset(&sn,0,sizeof sn); season_reset(); } }
static void season_save(void){ FILE*f=fopen("season.dat","wb"); if(f){ fwrite(&sn,sizeof sn,1,f); fclose(f); } }
/* places by points, then wins */
static void season_order(int*o){ for(int i=0;i<9;i++){ int j=i; while(j>0&&(sn.pts[i]>sn.pts[o[j-1]]||(sn.pts[i]==sn.pts[o[j-1]]&&sn.wins[i]>sn.wins[o[j-1]]))){ o[j]=o[j-1]; j--; } o[j]=i; } }
static int driver_of(const Car*c){ int d=c->mdl-MDL_SPRINT; return d>=1&&d<=8?d:-1; }
/* the feature is over (or thrown away): hand out the night's points */
static void season_score(int quit){
  static const int PTS[9]={50,44,40,36,32,30,28,26,24};
  if(feature_scored) return; feature_scored=1;
  if(sn.night>=SEASON_NIGHTS) season_reset();
  int order[9],n=0; float at[9];
  for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_RACER&&driver_of(&cars[i])>0&&n<8){ int d=driver_of(&cars[i]); float pr=cars[i].t; int j=n++; while(j>0&&pr>at[j-1]){ at[j]=at[j-1]; order[j]=order[j-1]; j--; } at[j]=pr; order[j]=d; }
  { int j=n++; while(j>0&&!quit&&ms.prog>at[j-1]){ at[j]=at[j-1]; order[j]=order[j-1]; j--; } order[j]=0; }
  for(int k=0;k<n;k++) sn.pts[order[k]]+=PTS[k];
  sn.wins[order[0]]++; if(heat_bonus>=0) sn.pts[heat_bonus]+=2; heat_bonus=-1;
  sn.night++; champ=-1;
  if(sn.night>=SEASON_NIGHTS){ int o[9]; season_order(o); champ=o[0]; if(champ==0){ sn.titles++; G.cash+=SEASON_BONUS; } }
  season_save(); }
/* lap timing for the player; the first lap starts from a standstill on the grid, so it does not count */
static void season_lap(float dt){
  race_clock+=dt; int k=(int)floorf(ms.prog/6.2831853f); if(k<=lap_no) return;
  float t=race_clock-lap_from; lap_from=race_clock; int flying=lap_no>=1; lap_no=k; if(!flying||t<5.0f) return;
  last_lap=t; if(sn.best<=0||t<sn.best) sn.best=t;
  if(sn.record<=0||t<sn.record){ sn.record=t; char b[64]; snprintf(b,64,"NEW TRACK RECORD  %.2f",t); say(b); sfx_play(SFX_CASH,1); season_save(); } }
static void season_open(int from_pause){ season_back=from_pause; season_t=0; state=8; }
static void ms_end(int ok){
  if(!ms.act) return; ms.act=0; if(ms.type==MT_OVAL){ if(ms.stage==2&&race_go&&!feature_scored) season_score(1); race_go=1; if(ms.car>=0&&cars[ms.car].used&&cars[ms.car].mdl==PLAYER_MDL) cars[ms.car].mdl=MDL_LOW; for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_RACER) cars[i].used=0; } for(int i=0;i<N_PEDS;i++) peds[i].keep=0;
  for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_CHASER) cars[i].used=0;
  if(ok){ G.cash+=ms.pay; ms_done++; char b[64]; snprintf(b,64,"MISSION PASSED  +$%d",ms.pay); say_lines("MISSION PASSED",b,NULL); sfx_play(SFX_CASH,1); }
  else sfx_play(SFX_CRASH,0.5f); }
static void ms_fail(const char*why){ if(!ms.act) return; say_lines("MISSION FAILED",why,NULL); ms_end(0); }
/* a passenger waiting on the sidewalk */
static int fare_wait(V3 at){ int i,far_=-1; float fd=0; for(i=0;i<N_PEDS;i++){ if(!peds[i].used) break; float d=v3len(v3sub(peds[i].p,pl.p)); if(d>fd){ fd=d; far_=i; } }
  if(i==N_PEDS) i=far_; if(i<0) return 0; Ped*p=&peds[i]; memset(p,0,sizeof*p); p->used=1; p->p=at; p->cloth=R()%NPC_N; p->hp=60; p->keep=1; ms.tgt=i; return 1; }
static void fare_next(void){
  int from=R()%N_DEST; while(v3len(v3sub(job_pos(from),pl.p))<50) from=R()%N_DEST;
  ms.at[0]=from; ms.at[1]=other_place(from); ms.pt[0]=job_pos(ms.at[0]); ms.pt[1]=job_pos(ms.at[1]); ms.n=2; ms.stage=0;
  if(!fare_wait(ms.pt[0])){ ms.act=0; say("TOO CROWDED."); return; }
  ms.t0=ms.t=(v3len(v3sub(ms.pt[0],pl.p))+v3len(v3sub(ms.pt[1],ms.pt[0])))/7.0f+40.0f; }
#define OV_FEE 200
/* race night: a heat (five cars) sets where you start the feature (eight) */
#define HEAT_LAPS 3
#define FEAT_LAPS 6
static int race_cars(void){ return ms.stage==2?9:5; }
static int race_laps(void){ return ms.story==7?10:ms.stage==2?FEAT_LAPS:HEAT_LAPS; }
/* line the field up two abreast with the player in the given spot (0 = pole) */
static void race_line(int mine){
  static const float heat_top[4]={26.6f,25.4f,24.2f,23.0f}, feat_top[8]={27.2f,26.5f,25.8f,25.1f,24.4f,23.7f,23.0f,22.3f};
  static const int field[8]={SLADE,1,2,3,4,5,6,7};   /* Slade is in every heat, at the sharp end */
  for(int i=0;i<N_CARS;i++){ if(!cars[i].used||cars[i].ai==AI_PLAYER) continue; float r=hypotf((cars[i].p.x-OV_X)/OV_A,(cars[i].p.z-OV_Z)/OV_B); if(cars[i].ai==AI_RACER||r<1.5f) cars[i].used=0; }
  int n=race_cars(),ai=0;
  for(int k=0;k<n;k++){ float th=0.04f+(k/2)*0.11f+(k&1)*0.03f,off=(k&1)?-2.8f:2.8f; V3 p=oval_point(th,off),q=oval_point(th-0.05f,off); float yaw=atan2f(q.x-p.x,q.z-p.z);
    if(k==mine){ Car*c=&cars[ms.car]; c->p=p; c->yaw=yaw; c->v=0; c->steer=0; c->hp=100; pl.car=ms.car; pl.p=p; pl.yaw=cam_yaw=yaw; ms.ang=th; ms.prog=-th; continue; }
    Car*c=car_new(CK_SEDAN,AI_RACER,p,yaw,RGBA(200,200,200,255)); if(!c){ ms_fail("NO ROOM ON THE TRACK."); return; }
    c->mdl=MDL_SPRINT+field[ai]; c->lane=off; c->wait=(ms.stage==2?feat_top[ai]:heat_top[ai])+((int)(R()%25)-12)*0.1f;   /* good nights and bad nights */ c->shoot=th; c->t=-th; c->p.y=ground_y(p.x,p.z); ai++; }
  race_go=0; ms.cd=3.5f; ms.t0=ms.t=ms.stage==2?240.0f:150.0f; race_clock=lap_from=last_lap=0; lap_no=0; feature_scored=0; }
static void race_grid(void){
  if(G.cash<OV_FEE){ ms.act=0; say("IT COSTS $200 TO ENTER."); return; }
  Car*c=car_new(CK_LOWRIDER,AI_PLAYER,oval_point(0.3f,0),0,RGBA(122,52,170,255)); if(!c){ ms.act=0; say("NO ROOM ON THE TRACK."); return; }
  if(pl.car>=0&&pl.car<N_CARS&&cars[pl.car].used&&&cars[pl.car]!=c) cars[pl.car].ai=AI_PARKED;
  c->mdl=PLAYER_MDL; ms.car=(int)(c-cars); ms.stage=0; G.cash-=OV_FEE; heat_bonus=-1; if(sn.night>=SEASON_NIGHTS){ season_reset(); season_save(); } race_line(4); }
static int race_place(void){ int p=1; for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_RACER&&cars[i].t>ms.prog) p++; return p; }
static void job_start(int type){
  memset(&ms,0,sizeof ms); ms.act=1; ms.type=type; ms.car=-1; ms.pay=mt_pay[type]; int here=job_at[type-MT_SHOP];
  if(type==MT_OVAL) race_grid();
  else if(type==MT_FARE) fare_next();
  else if(type==MT_LUNCH){ ms.n=4; int last=here; for(int k=0;k<ms.n;k++){ int i,again; do{ i=other_place(last); again=i==here; for(int j=0;j<k;j++) again|=i==ms.at[j]; }while(again); ms.at[k]=i; ms.pt[k]=job_pos(i); last=i; } ms.t0=ms.t=ms_len()/7.0f+45.0f; }
  else { ms.n=1; do ms.at[0]=other_place(here); while(v3len(v3sub(job_pos(ms.at[0]),job_pos(here)))<150); ms.pt[0]=job_pos(ms.at[0]); ms.t0=ms.t=ms_len()/7.0f+60.0f; }
  if(ms.act) say_lines("NEW JOB",mt_name[type],NULL); }
static void ms_start(void){
  memset(&ms,0,sizeof ms); ms.act=1; ms.type=ms_next%MT_SHOP; ms_next++; ms.stage=0; ms.n=1; ms.pay=mt_pay[ms.type];
  switch(ms.type){
    case MT_DELIVER: ms.pt[0]=ms_spot(3); ms.pt[1]=ms_spot(4); ms.n=2; break;
    case MT_CAR: { ms.pt[0]=ms_spot(2); ms.pt[1]=tilev(svcm[4][0]+0.5f,svcm[4][1]+0.5f); ms.n=2;
      Car*c=car_new(CK_SEDAN,AI_PARKED,tilev(spot_pos[2][0]+0.5f,spot_pos[2][1]+0.5f),0,RGBA(230,190,40,255)); if(!c){ ms.act=0; say("NO ROOM FOR THE CAR."); return; } c->mdl=MDL_GOLD; ms.tgt=(int)(c-cars); break; }
    case MT_KILL: { ms.pt[0]=ms_spot(5); int i; for(i=0;i<N_PEDS;i++) if(!peds[i].used) break; if(i==N_PEDS){ ms.act=0; say("TOO CROWDED."); return; }
      Ped*p=&peds[i]; memset(p,0,sizeof*p); p->used=1; p->p=v3(ms.pt[0].x+3,ms.pt[0].y,ms.pt[0].z); p->yaw=1.0f; p->cloth=12; p->hp=60; p->speed=1.2f; p->keep=1; ms.tgt=i; break; }
    case MT_EVADE: heat=2.6f; ms.n=0; break;
    case MT_RACE: ms.pt[0]=ms_spot(0); ms.pt[1]=ms_spot(3); ms.pt[2]=ms_spot(4); ms.n=3; break; }
  ms.t0=ms.t=(ms.type==MT_EVADE)?240.0f:ms.type==MT_KILL?300.0f:ms_len()/8.0f+35.0f;
  char b[64]; snprintf(b,64,"%s",mt_name[ms.type]); say_lines("NEW MISSION",b,NULL); }
static int story_done;
#include "chapter3.inc"
#include "chapter4.inc"
#include "chapter567.inc"
static void mission_update(float dt){
  if(!ms.act){ return; }
  if(ms.story==3||ms.story==5||ms.story==6){ story_update(dt); return; }
  ms.t-=dt; if(ms.t<=0){ ms_fail("OUT OF TIME."); return; }
  if(cheat_nowanted&&ms.type==MT_EVADE){ ms_end(1); return; }
  Car*pc=pl.car>=0?&cars[pl.car]:NULL;
  switch(ms.type){
    case MT_DELIVER: { if(v3len(v3sub(pl.p,ms.pt[ms.stage]))<6.0f){ if(ms.stage==0){ ms.stage=1; say("GOT IT - TO THE TRAIN STATION"); sfx_play(SFX_CLICK,1); } else ms_end(1); } break; }
    case MT_CAR: { Car*t=&cars[ms.tgt]; if(!t->used||t->hp<=0){ ms_fail("THE CAR WAS DESTROYED."); break; }
      if(ms.stage==0){ if(pc==t){ ms.stage=1; say("NOW DRIVE IT TO THE GARAGE"); } }
      else { if(pc!=t&&pl.car<0&&v3len(v3sub(pl.p,t->p))>60){ ms_fail("YOU LOST THE CAR."); break; } if(pc==t&&v3len(v3sub(pl.p,ms.pt[1]))<8.0f){ if(t->hp>=30) ms_end(1); else ms_fail("THE CAR IS TRASHED."); } } break; }
    case MT_KILL: { Ped*p=&peds[ms.tgt]; if(p->down>0||!p->used){ heat+=0.5f; ms_end(1); } break; }
    case MT_EVADE: { if(ms.t0-ms.t>15.0f&&heat<0.25f) ms_end(1); break; }
    case MT_RACE: { if(!pc){ break; } if(v3len(v3sub(pl.p,ms.pt[ms.stage]))<9.0f){ ms.stage++; sfx_play(SFX_CLICK,1); if(ms.stage>=ms.n) ms_end(1); else say("CHECKPOINT!"); } break; }
    case MT_OVAL: { Car*me=&cars[ms.car];
      if(ms.story==7&&ms.stage==3){ final_ending(dt); break; }
      if(pl.car!=ms.car){ ms_fail("YOU LEFT YOUR CAR."); break; }
      if(me->hp<40) me->hp=40;   /* race cars take the knocks */
      if(ms.stage==1){ ms.t=ms.t0; ms.cd-=dt; if(ms.cd<=0){ ms.stage=2; race_line(ms.n); if(ms.act) say("FEATURE TIME!"); } break; }
      if(ms.story==4&&!race_go&&ch4_talking(dt)){ ms.t=ms.t0; me->v=0; break; }
      if(ms.story==7){ ms.t=ms.t0; radio_tick(dt); if(!race_go&&!radio_done()){ me->v=0; break; }
        if(race_go&&!white_said&&ms.prog>=(FINAL_LAPS-1)*6.2831853f){ white_said=1; RAD(RAD_WHITE); } }
      if(!race_go){ ms.cd-=dt; ms.t=ms.t0; me->v=0; if(ms.cd<=0){ race_go=1; say("GREEN FLAG!"); sfx_play(SFX_GO,1); sfx_play(SFX_CHEER,1); } break; }
      oval_track(me->p,&ms.ang,&ms.prog);
      season_lap(dt);
      if(v3len(v3sub(me->p,v3(OV_X,me->p.y,OV_Z)))>140.0f){ ms_fail("YOU LEFT THE SPEEDWAY."); break; }
      if(ms.prog>=race_laps()*6.2831853f){ sfx_play(SFX_FLAG,1); sfx_play(SFX_CHEER,1); int p=race_place(); static const char*const nth[9]={"1ST","2ND","3RD","4TH","5TH","6TH","7TH","8TH","9TH"}; char b[96];
        if(ms.stage==0){ static const int slot[5]={0,2,4,6,7}; heat_bonus=0; { float top=ms.prog; for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_RACER&&cars[i].t>top){ top=cars[i].t; heat_bonus=driver_of(&cars[i]); } } ms.n=slot[p-1]; ms.stage=1; ms.cd=5.0f; ms.ang=0; if(p==1){ G.cash+=250; sfx_play(SFX_CASH,1); }
          snprintf(b,96,p==1?"YOU WON THE HEAT +$250 - POLE FOR THE FEATURE":"HEAT: %s - YOU START %s IN THE FEATURE",nth[p-1],nth[slot[p-1]]); say(b); }
        else if(ms.story==7) final_finish(p);
        else { static const int prize[9]={2000,1200,800,500,300,200,100,0,0}; ms.pay=prize[p-1]; snprintf(b,96,"YOU CAME IN %s.",nth[p-1]); season_score(0);
          if(ms.story==4){ ms_end(1); say(b); ch4_done(); }
          else { if(ms.pay) ms_end(1); else ms_fail(b); if(p>1&&ms.pay) say(b); } paused=1; season_open(0); } }
      break; }
    case MT_FARE: { Ped*p=&peds[ms.tgt];
      if(ms.stage==0){ if(!p->used||p->down>0){ ms_fail("YOU RAN OVER YOUR FARE."); break; }
        if(pc&&fabsf(pc->v)<3.0f&&v3len(v3sub(pc->p,p->p))<9.0f){ p->used=0; ms.stage=1; sfx_play(SFX_CLICK,1); say("HOP IN!"); } }
      else if(pc&&fabsf(pc->v)<3.0f&&v3len(v3sub(pc->p,ms.pt[1]))<9.0f){ int fare=120+(int)(v3len(v3sub(ms.pt[1],ms.pt[0]))*0.6f)+(int)ms.t; ms.pay+=fare; ms.done++; sfx_play(SFX_CASH,1);
        if(ms.done>=3) ms_end(1); else { char b[64]; snprintf(b,64,"FARE %d OF 3  +$%d",ms.done,fare); say(b); fare_next(); } }
      break; }
    case MT_LUNCH: { if(v3len(v3sub(pl.p,ms.pt[ms.stage]))<(pc?9.0f:5.0f)&&(!pc||fabsf(pc->v)<3.0f)){ ms.stage++; sfx_play(SFX_CLICK,1); if(ms.stage>=ms.n) ms_end(1); else say("ORDER DELIVERED!"); } break; }
    case MT_HAUL: { if(!pc){ ms.car=-1; break; }
      if(ms.car!=pl.car){ ms.car=pl.car; ms.hp=pc->hp; }
      if(pc->hp<ms.hp) ms.dmg+=ms.hp-pc->hp; ms.hp=pc->hp;
      if(ms.dmg>=40){ ms_fail("YOU BROKE THE LOAD."); break; }
      if(fabsf(pc->v)<3.0f&&v3len(v3sub(pc->p,ms.pt[0]))<9.0f){ ms.pay-=(int)(ms.dmg*15.0f); ms_end(1); } break; } }
}
/* straight to the eight-car feature, for the frame-rate test */
void game_debug_race(void){ int cash=G.cash; if(G.cash<OV_FEE) G.cash=OV_FEE; job_start(MT_OVAL); if(ms.act){ ms.stage=2; race_line(4); } G.cash=cash; }
#ifdef HOSTDBG
void game_debug_jobs(void){ for(int i=0;i<N_JOBPLACE;i++){ V3 p=job_pos(i); fprintf(stderr,"PLACE %d %s tile %.1f %.1f off %.1f solid %d\n",i,jplace[i].name,p.x/TS,p.z/TS,hypotf(p.x-jplace[i].x,p.z-jplace[i].z),solid_at(p.x,p.z)); } }
/* put the player where the current job wants them next */
void game_debug_job_step(void){
  if(ms.act&&ms.type==MT_OVAL){ if(race_go){ ms.prog+=2.0f; ms.ang=oval_angle(cars[ms.car].p); } fprintf(stderr,"JOB oval go=%d cd=%.1f prog=%.1f place=%d cash=%d\n",race_go,ms.cd,ms.prog,race_place(),G.cash);
    for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_RACER) fprintf(stderr,"RACER prog=%.2f v=%.1f r=%.2f\n",cars[i].t,cars[i].v,hypotf((cars[i].p.x-OV_X)/OV_A,(cars[i].p.z-OV_Z)/OV_B)); return; }
  if(!ms.act){ fprintf(stderr,"JOB none cash=%d\n",G.cash); return; }
  V3 t=ms.type==MT_FARE&&ms.stage==0?peds[ms.tgt].p:ms.pt[ms.stage<ms.n&&ms.type!=MT_FARE?ms.stage:ms.type==MT_FARE?1:0];
  fprintf(stderr,"JOB %s stage=%d done=%d time=%.0f pay=%d cash=%d car=%d\n",mt_name[ms.type],ms.stage,ms.done,ms.t,ms.pay,G.cash,pl.car);
  if(pl.car>=0){ cars[pl.car].p=v3(t.x+2,t.y,t.z); cars[pl.car].v=0; } pl.p=t; }
#endif
static void mission_markers(float tm){
  uint32_t shop=RGBA(80,160,255,255); if(!ms.act){ V3 s=ms_shop(); draw_marker(s,tm,shop); for(int j=0;j<MT_N-MT_SHOP;j++){ V3 p=job_pos(job_at[j]); if(v3len(v3sub(p,pl.p))<200) draw_marker(p,tm,RGBA(255,130,30,255)); } return; }
  if(ms.type==MT_EVADE||ms.type==MT_OVAL) return;
  V3 t=ms.type==MT_KILL||(ms.type==MT_FARE&&ms.stage==0)?peds[ms.tgt].p:ms.type==MT_CAR&&ms.stage==0?cars[ms.tgt].p:ms.pt[ms.stage<ms.n?ms.stage:ms.n-1];
  draw_marker(t,tm,ms.type==MT_KILL?RGBA(255,60,60,255):RGBA(60,230,255,255)); }
static void mission_hud(void){
  if(ms.act&&ms.story&&!paused&&state==0) radio_hud();
  if(state==0&&ch4_ready()&&pl.car<0&&v3len(v3sub(pl.p,dutch_pos()))<5.0f){ const char*b="CHAPTER 4: FIRST NIGHT OUT - TRIANGLE TO RACE"; int w=text_w(b,1); draw_rect(SCR_W/2-w/2-6,SCR_H-112,w+12,16,RGBA(8,10,18,170)); draw_text(SCR_W/2-w/2,SCR_H-109,b,RGBA(255,230,90,255),1); }
  if(state==0&&story_ready()&&pl.car<0&&v3len(v3sub(pl.p,dutch_pos()))<5.0f){ const char*b=story_prompt(); int w=text_w(b,1); draw_rect(SCR_W/2-w/2-6,SCR_H-112,w+12,16,RGBA(8,10,18,170)); draw_text(SCR_W/2-w/2,SCR_H-109,b,RGBA(255,230,90,255),1); }
  if(state==0&&ch3_ready()&&pl.car<0&&v3len(v3sub(pl.p,dutch_pos()))<5.0f){ const char*b="CHAPTER 3: THE CAR - TRIANGLE TO START"; int w=text_w(b,1); draw_rect(SCR_W/2-w/2-6,SCR_H-112,w+12,16,RGBA(8,10,18,170)); draw_text(SCR_W/2-w/2,SCR_H-109,b,RGBA(230,120,230,255),1); }
  if(!ms.act){ V3 s=ms_shop(); int j=state==0&&pl.car<0?job_here():-1; if(j>=0){ char b[64]; snprintf(b,64,"%s - TRIANGLE TO START",mt_name[j]); int w=text_w(b,1); draw_rect(SCR_W/2-w/2-6,SCR_H-96,w+12,16,RGBA(8,10,18,170)); draw_text(SCR_W/2-w/2,SCR_H-93,b,RGBA(255,160,60,255),1); } if(state==0&&v3len(v3sub(pl.p,s))<5.0f&&pl.car<0){ char b[64]; snprintf(b,64,"%s - TRIANGLE TO START",mt_name[ms_next%MT_SHOP]); int w=text_w(b,1); draw_rect(SCR_W/2-w/2-6,SCR_H-96,w+12,16,RGBA(8,10,18,170)); draw_text(SCR_W/2-w/2,SCR_H-93,b,RGBA(120,190,255,255),1); } return; }
  static const char*obj[MT_N][3]={{"GO TO THE PICKUP (EMBASSY THEATRE)","DELIVER TO THE TRAIN STATION",""},{"FIND THE GOLD SEDAN AT MITCHELL FIELD","DRIVE IT TO BONY'S GARAGE",""},{"FIND AND TAKE OUT THE TARGET (STONE ARCH BRIDGE)","",""},{"LOSE THE COPS!","",""},{"GET IN A CAR - RACE THE CHECKPOINTS","",""},{"","",""},{"","",""},{"","",""},{"","",""}};
  char b[96]; const char*o=obj[ms.type][ms.stage<2?ms.stage:0]; if(ms.type==MT_RACE) snprintf(b,96,"CHECKPOINT %d/%d",ms.stage+1,ms.n); else if(ms.type==MT_FARE){ if(ms.stage==0) snprintf(b,96,pl.car<0?"GET A CAR - FARE AT %s":"PICK UP YOUR FARE AT %s",jplace[ms.at[0]].name); else snprintf(b,96,"TAKE THEM TO %s",jplace[ms.at[1]].name); }
  else if(ms.type==MT_LUNCH) snprintf(b,96,"%d/%d  LUNCH FOR %s",ms.stage+1,ms.n,jplace[ms.at[ms.stage<ms.n?ms.stage:0]].name);
  else if(ms.type==MT_HAUL) snprintf(b,96,pl.car<0?"GET A CAR - LOAD FOR %s":"%s  DAMAGE %d%%",jplace[ms.at[0]].name,(int)(ms.dmg*2.5f));
  else if(ms.type==MT_OVAL){ if((ms.story==4&&!race_go&&rad&&rad_i<rad_n)||(ms.story==7&&(ms.stage==3||(!race_go&&rad&&rad_i<rad_n)))) return;   /* the talk has the top of the screen */
    if(ms.stage!=1&&state==0){ char c[64]; snprintf(c,64,"SEASON %d  NIGHT %d/%d",sn.season,sn.night<SEASON_NIGHTS?sn.night+1:1,SEASON_NIGHTS); draw_rect(SCR_W/2-110,78,220,sn.record>0?30:17,RGBA(8,10,18,170)); draw_text(SCR_W/2-text_w(c,1)/2,81,c,RGBA(255,255,255,255),1);
      if(sn.record>0){ if(last_lap>0) snprintf(c,64,"LAST %.2f  RECORD %.2f",last_lap,sn.record); else snprintf(c,64,"TRACK RECORD %.2f",sn.record); draw_text(SCR_W/2-text_w(c,1)/2,94,c,RGBA(255,230,90,255),1); } }
    const char*nm=ms.stage==2?"FEATURE":"HEAT"; if(ms.stage==1) snprintf(b,96,"HEAT OVER - FEATURE IN %d",(int)ms.cd+1); else if(!race_go) snprintf(b,96,"%s - GET READY... %d",nm,(int)ms.cd+1>3?3:(int)ms.cd+1);
    else { int lap=(int)(ms.prog/6.2831853f)+1; snprintf(b,96,"%s LAP %d/%d   POSITION %d/%d",nm,lap<1?1:lap>race_laps()?race_laps():lap,race_laps(),race_place(),race_cars()); } }
  else snprintf(b,96,"%s",o);
  if(ms.story==3){ int n=chasers(); if(ms.stage==0) snprintf(b,96,"TAKE THE GOLD SEDAN AT MITCHELL FIELD"); else if(n) snprintf(b,96,"SHAKE SLADE'S BOYS - %d ON YOU",n); else snprintf(b,96,"GET IT TO DUTCH'S GARAGES"); }
  if(ms.story==5) snprintf(b,96,ms.stage==0?"BREAKFAST WITH SLADE":ms.stage==1?"GET #42 AWAY FROM THE FIRE":"RAM THE PICKUP - %d OF 4",hunt_hits);
  if(ms.story==6){ if(ms.stage==0) snprintf(b,96,"HEAR THE TAPE"); else snprintf(b,96,"GET THE TAPE TO %s",tape_to); }
  int w=text_w(b,1); draw_rect(SCR_W/2-w/2-6,42,w+12,16,RGBA(8,10,18,170)); draw_text(SCR_W/2-w/2,45,b,RGBA(255,255,255,255),1);
  if(ms.story==3||ms.story==5||ms.story==6||ms.story==7) return;
  char tb[24]; int sec=(int)ms.t; snprintf(tb,24,"%d:%02d",sec/60,sec%60); int tw=text_w(tb,2); draw_rect(SCR_W/2-tw/2-6,60,tw+12,22,RGBA(8,10,18,170)); draw_text(SCR_W/2-tw/2,63,tb,ms.t<20?RGBA(255,80,80,255):RGBA(255,230,100,255),2); }
void game_open_menu(void){ state=5; menu_sel=0; menu_story=0; menu_pw=0; }
static void scene_start(void);
static int scene_seen(void);
static void story_reset(void);
static void new_run(int free_){
  freeroam=free_; ms.act=0; ms_next=0; G.day=1; G.cash=free_?5000:2000; G.debt=free_?0:5500; G.ended=0; memset(G.inv,0,sizeof G.inv); memset(G.wh,0,sizeof G.wh); memset(G.wa,0,sizeof G.wa); cur_w=W_FIST; G.last_spot=-1;
  roll_prices(); respawn(house_pos()); pl.yaw=cam_yaw=3.14159f; msg_t=0; banner_t=0; busted_t=0; paused=0; menu_story=0; state=0;
  if(free_) say_lines("FREE ROAM","NO DEBT. NO CLOCK. THE TOWN IS YOURS.",NULL); else { story_reset(); scene_start(); } }
/* The player as the detailed, textured Bony: a captured walk and run, matched to how fast he is really moving
   and blended into each other and into standing, so nothing snaps. */
static float bony_y;
static void draw_bony(float amb,float tr,float tg,float tb,float dt){
  static V3 last; static float speed, ph, idle_t;
  if(dt>0){ float mx=pl.p.x-last.x,mz=pl.p.z-last.z,d=sqrtf(mx*mx+mz*mz); last=pl.p; if(d>3.0f){ d=0; speed=0; }   /* a jump across town is not a sprint */
    speed+=(d/dt-speed)*fminf(1.0f,dt*10.0f); idle_t+=dt;
    if(fabsf(pl.p.y-bony_y)>1.5f) bony_y=pl.p.y; bony_y+=(pl.p.y-bony_y)*fminf(1.0f,dt*16.0f); }          /* ease over kerbs and steps */
  float run=fminf(1.0f,fmaxf(0.0f,(speed-1.8f)/1.2f)), move=fminf(1.0f,speed/1.1f);
  if(speed>0.15f) ph+=fminf(2.3f,fmaxf(0.55f,speed/(cine_bonylo_stride[0]+(cine_bonylo_stride[1]-cine_bonylo_stride[0])*run)))*dt; else ph=0;
  Pose stand,walk,p; cine_sample(&cine_bonylo,&stand,CL_IDLE,idle_t); cine_sample_loop(&cine_bonylo,&walk,CL_WALK,ph); cine_sample_loop(&cine_bonylo,&p,CL_RUN,ph);
  cine_blend(&p,&walk,run); cine_blend(&p,&stand,move); cine_level_head(&cine_bonylo,&p,0.6f);
  if(cur_w!=W_FIST) cine_reach(&cine_bonylo,&p,1,v3(-0.27f,1.0f,0.27f),1.0f);
  cine_draw(&cine_bonylo,&p,v3(pl.p.x,bony_y+jump_h,pl.p.z),pl.yaw,amb,tr,tg,tb); }
static void do_menu_input(const Pad*p,float dt){ cam_yaw+=dt*0.12f;
  if(menu_story){ /* STORY MODE with a save on the card: carry on, or start over */
    if(p->pressed&(B_UP|B_DOWN)) menu_sel^=1;
    if(p->pressed&B_CIRCLE){ menu_story=0; menu_sel=0; }
    else if(p->pressed&(B_CROSS|B_START)){ if(menu_sel==0&&load_game()){ freeroam=0; respawn(house_pos()); pl.yaw=cam_yaw=3.14159f; menu_story=0; state=0; if(!scene_seen()) scene_start(); } else new_run(0); }
    return; }
  if(p->pressed&B_UP) menu_sel=(menu_sel+3)%4; if(p->pressed&B_DOWN) menu_sel=(menu_sel+1)%4;
  if(p->pressed&(B_CROSS|B_START)){
    if(menu_sel==0){ if(save_found){ menu_story=1; menu_sel=0; } else new_run(0); }
    else if(menu_sel==1) new_run(1);
    else if(menu_sel==2){ opt_ret=5; opt_sel=0; state=6; }
    else { menu_pw=1; cheat_len=0; cheat_buf[0]=0; cheat_ltr=0; state=4; } } }
int world_drop_chunk(void);
/* ---------------- town map: the whole of Lewistown, numbered markers and a key ---------------- */
#define MAP_TEX 256
static uint8_t*map_px;   /* held only while the map is open: the town needs the memory */
static const uint32_t map_pal[256] __attribute__((aligned(16)))={ RGBA(20,24,34,255),RGBA(130,130,134,255),RGBA(64,104,64,255),RGBA(150,100,70,255),RGBA(96,86,108,255),RGBA(60,100,170,255),RGBA(225,220,190,255) };
static int map_tex=-1, map_zoom, map_sel, pause_sel; static float map_cx=MAP_W*TS*0.5f, map_cz=MAP_H*TS*0.5f, map_step; static float map_hx=-1, map_hz, map_hs;
static const float MAP_SPAN[3]={MAP_W*TS,1700.0f,520.0f};
static int map_class(int x,int y){ if(x<0||y<0||x>=MAP_W||y>=MAP_H) return 0; if(MAP_HT(x,y)) return 4; if(tile_road(x,y)) return 6; if(tile_water(x,y)) return 5; int gg=MAP_GROUND(x,y); if(gg==T_GRASS||gg==T_PARK||gg==T_TURF_A||gg==T_TURF_B) return 2; if(gg==T_RAIL) return 3; return 1; }
static void map_paint(float x0,float z0,float span,int j0,int j1){   /* each pixel takes the most telling thing under it: road, water, rail, building, grass */
  float px=span/MAP_TEX; int n=(int)(px/TS+0.5f); if(n<1) n=1; if(n>4) n=4;
  for(int j=j0;j<j1;j++)for(int i=0;i<MAP_TEX;i++){ int best=0; for(int b=0;b<n&&best<6;b++)for(int a=0;a<n&&best<6;a++){ int c=map_class((int)((x0+(i+(a+0.5f)/n)*px)/TS),(int)((z0+(j+(b+0.5f)/n)*px)/TS)); if(c>best) best=c; } map_px[j*MAP_TEX+i]=(uint8_t)best; } }
/* the view, kept inside the world */
static void map_view(float*x0,float*z0,float*span){ float s=MAP_SPAN[map_zoom], lim=MAP_W*TS-s; float a=map_cx-s*0.5f,b=map_cz-s*0.5f; if(a<0)a=0; if(a>lim)a=lim; if(b<0)b=0; if(b>lim)b=lim; *x0=a; *z0=b; *span=s; }
static void map_close(void){ free(map_px); map_px=NULL; state=0; }
/* the whole town is a million squares to look at: paint it a few rows a frame so nothing freezes */
#define MAP_ROWS 3
static int map_row;
static uint8_t map_town[MAP_TEX*MAP_TEX]; static int map_town_done;   /* the whole-town view never changes: paint it once */
static void map_refresh(void){ float x0,z0,s; map_view(&x0,&z0,&s); int moved=!map_px||x0!=map_hx||z0!=map_hz||s!=map_hs;
  if(!map_px){ while(!(map_px=memalign(16,MAP_TEX*MAP_TEX))) if(!world_drop_chunk()) return; }
  int whole=map_zoom==0;
  if(moved){ map_hx=x0; map_hz=z0; map_hs=s; map_row=0;
    if(whole&&map_town_done){ memcpy(map_px,map_town,sizeof map_town); map_row=MAP_TEX; } else memset(map_px,0,MAP_TEX*MAP_TEX); }
  else if(map_row>=MAP_TEX) return;
  if(map_row<MAP_TEX){ int j1=map_row+MAP_ROWS; if(j1>MAP_TEX) j1=MAP_TEX; map_paint(x0,z0,s,map_row,j1); map_row=j1;
    if(whole&&map_row>=MAP_TEX){ memcpy(map_town,map_px,sizeof map_town); map_town_done=1; } }
  if(map_tex<0) map_tex=gfx_tex_static8(MAP_TEX,MAP_TEX,map_px,map_pal); else gfx_tex_update8(map_tex,map_px,map_pal); }
typedef struct { const char*name; V3 p; uint32_t col; } MapMark;
static int map_marks(MapMark*m){
  int n=0; const uint32_t deal=RGBA(255,214,40,255),job=RGBA(255,140,40,255),safe=RGBA(90,230,120,255);
  #define MARK(nm,pos,c) { m[n].name=nm; m[n].p=pos; m[n].col=c; n++; }
  #define TILE(t) v3(((t)[0]+0.5f)*TS,0,((t)[1]+0.5f)*TS)
  MARK("YOU ARE HERE",pl.car>=0?cars[pl.car].p:pl.p,RGBA(255,255,255,255))
  if(ms.act&&ms.type!=MT_EVADE&&ms.type!=MT_OVAL){ V3 t=ms.type==MT_KILL||(ms.type==MT_FARE&&ms.stage==0)?peds[ms.tgt].p:ms.type==MT_CAR&&ms.stage==0?cars[ms.tgt].p:ms.pt[ms.stage<ms.n?ms.stage:ms.n-1]; MARK("JOB OBJECTIVE",t,RGBA(60,230,255,255)) }
  for(int s=0;s<6;s++) if(strcmp(spot_name[s],"MIDDLE ROAD SPEEDWAY")) MARK(spot_name[s],TILE(spotm[s]),deal)
  MARK("BODY SHOP JOBS",TILE(svcm[1]),RGBA(80,160,255,255))
  for(int j=0;j<MT_N-MT_SHOP;j++){ static const char*const jn[MT_N-MT_SHOP]={"TAXI FARES","LUNCH RUN","HANDLE WITH CARE","SPEEDWAY RACES"}; MARK(jn[j],job_pos(job_at[j]),job) }
  if(dutch_waiting()||ch3_ready()||ch4_ready()||story_ready()) MARK("DUTCH'S PLACE",TILE(dutchm),RGBA(230,90,230,255))
  MARK("BONY'S HOUSE",TILE(svcm[3]),safe)
  MARK("BONY'S GARAGE",TILE(svcm[4]),safe)
  MARK("HOSPITAL",TILE(svcm[2]),RGBA(240,240,240,255))
  #undef MARK
  #undef TILE
  return n; }
static void do_map_input(const Pad*p,float dt){ MapMark m[20]; int n=map_marks(m);
  if(p->pressed&(B_CIRCLE|B_START|B_SELECT)){ map_close(); return; }
  if(p->pressed&(B_UP|B_DOWN)){ map_sel+=(p->pressed&B_DOWN)?1:-1; if(map_sel<0) map_sel=n-1; if(map_sel>=n) map_sel=0; map_cx=m[map_sel].p.x; map_cz=m[map_sel].p.z; sfx_play(SFX_CLICK,0.6f); }
  if((p->pressed&(B_R|B_CROSS))&&map_zoom<2){ map_zoom++; map_cx=m[map_sel].p.x; map_cz=m[map_sel].p.z; sfx_play(SFX_CLICK,0.8f); }
  if((p->pressed&(B_L|B_SQUARE))&&map_zoom>0){ map_zoom--; sfx_play(SFX_CLICK,0.8f); }
  map_step-=dt>0?dt:0.0f;
  int dx=(p->lx>0.5f||(p->held&B_RIGHT))-(p->lx<-0.5f||(p->held&B_LEFT)), dz=(p->ly>0.5f)-(p->ly<-0.5f);
  if((dx||dz)&&map_zoom&&map_step<=0){ float x0,z0,s; map_view(&x0,&z0,&s); map_cx=x0+s*0.5f+dx*s*0.125f; map_cz=z0+s*0.5f+dz*s*0.125f; map_step=0.18f; }
  if(!dx&&!dz) map_step=0; }
static void draw_map(float t){ MapMark m[20]; int n=map_marks(m); if(map_sel>=n) map_sel=0; map_refresh(); float x0,z0,span; map_view(&x0,&z0,&span);
  const float X=4,Y=4,S=264;
  draw_rect(0,0,SCR_W,SCR_H,RGBA(10,10,20,255));
  { Vtx*v=gfx_alloc(6); if(v){ uint32_t w=RGBA(255,255,255,255); v[0]=(Vtx){0,0,w,X,Y,0}; v[1]=(Vtx){1,0,w,X+S,Y,0}; v[2]=(Vtx){1,1,w,X+S,Y+S,0}; v[3]=v[0]; v[4]=v[2]; v[5]=(Vtx){0,1,w,X,Y+S,0}; gfx_tex(map_px?map_tex:-1); gfx_tris(v,6); } }
  /* badges push each other apart where places crowd together; a line leads back to the true spot */
  float ax[20],ay[20],bx[20],by[20]; int on[20];
  for(int i=0;i<n;i++){ ax[i]=X+(m[i].p.x-x0)/span*S; ay[i]=Y+(m[i].p.z-z0)/span*S; on[i]=ax[i]>=X&&ax[i]<=X+S&&ay[i]>=Y&&ay[i]<=Y+S; bx[i]=ax[i]; by[i]=ay[i]; }
  for(int it=0;it<60;it++) for(int i=0;i<n;i++) if(on[i]){ for(int j=0;j<n;j++) if(j!=i&&on[j]){ float dx=bx[i]-bx[j],dy=by[i]-by[j]; if(fabsf(dx)<16&&fabsf(dy)<14){ if(fabsf(dx)<0.01f&&fabsf(dy)<0.01f){ dx=cosf(i*2.4f); dy=sinf(i*2.4f); } float d=hypotf(dx,dy); bx[i]+=dx/d*1.2f; by[i]+=dy/d*1.2f; } }
      bx[i]=fminf(fmaxf(bx[i],X+8),X+S-8); by[i]=fminf(fmaxf(by[i],Y+7),Y+S-7); }
  int blink=((int)(t*4))&1;
  for(int k=0;k<n;k++){ int i=k==n-1?map_sel:(k<map_sel?k:k+1); if(!on[i]) continue;   /* the chosen one last, on top */
    float dx=bx[i]-ax[i],dy=by[i]-ay[i],d=hypotf(dx,dy); draw_rect(ax[i]-2,ay[i]-2,4,4,m[i].col);
    if(d>6){ for(float u=0;u<d-5;u+=2) draw_rect(ax[i]+dx*u/d,ay[i]+dy*u/d,1,1,m[i].col); }
    char b[4]; if(i==0) snprintf(b,4,"@"); else snprintf(b,4,"%d",i); float w=b[1]?16:11; int sel=i==map_sel;
    draw_rect(bx[i]-w/2-1,by[i]-7,w+2,14,sel?(blink?RGBA(255,60,150,255):RGBA(255,255,255,255)):RGBA(0,0,0,255)); draw_rect(bx[i]-w/2,by[i]-6,w,12,m[i].col);
    draw_text((int)(bx[i]-(b[1]?7:3.5f)),(int)by[i]-6,b,RGBA(10,8,16,255),1); }
  draw_text((int)(X+S/2-3),(int)Y+2,"N",RGBA(255,255,255,255),1);
  draw_text(276,6,"LEWISTOWN",RGBA(255,225,60,255),2);
  for(int i=0;i<n;i++){ int y=32+i*13, sel=i==map_sel; if(sel) draw_rect(272,y-1,204,13,RGBA(70,40,130,255));
    char b[4]; if(i==0) snprintf(b,4,"@"); else snprintf(b,4,"%d",i); draw_rect(276,y,16,11,m[i].col); draw_text(b[1]?277:280,y,b,RGBA(10,8,16,255),1);
    draw_text(298,y,m[i].name,sel?RGBA(255,230,90,255):RGBA(225,225,240,255),1); }
  draw_text(274,SCR_H-30,"UP/DOWN PICK  O BACK",RGBA(170,180,210,255),1); draw_text(274,SCR_H-16,map_zoom?"L/R ZOOM  STICK MOVE":"R OR X TO ZOOM IN",RGBA(170,180,210,255),1); }
static void open_map(void){ state=7; map_sel=0; map_zoom=0; map_cx=MAP_W*TS*0.5f; map_cz=MAP_H*TS*0.5f; }
static void do_season_input(const Pad*p,float dt){ season_t+=dt; if(season_t<0.8f) return;   /* a thumb still on the gas must not skip it */
  if(p->pressed&(B_CROSS|B_CIRCLE|B_START)){ state=0; if(!season_back) paused=0; champ=-1; sfx_play(SFX_CLICK,0.8f); } }
static void draw_season(void){ char b[96]; int o[9]; season_order(o);
  draw_rect(0,0,SCR_W,SCR_H,RGBA(8,6,22,242)); snprintf(b,96,"SEASON %d",sn.season); draw_text(SCR_W/2-text_w(b,3)/2,6,b,RGBA(255,225,60,255),3);
  if(champ==0) snprintf(b,96,"BONY IS THE CHAMPION!  +$%d",SEASON_BONUS); else if(champ>0) snprintf(b,96,"CHAMPION: %s",DRIVER[champ]); else snprintf(b,96,"%d OF %d RACE NIGHTS RUN",sn.night,SEASON_NIGHTS);
  draw_text(SCR_W/2-text_w(b,1)/2,44,b,champ>=0?RGBA(120,255,140,255):RGBA(200,200,230,255),1);
  draw_text(96,64,"POS  DRIVER",RGBA(150,160,200,255),1); draw_text(304,64,"POINTS  WINS",RGBA(150,160,200,255),1);
  for(int k=0;k<9;k++){ int d=o[k],y=79+k*16; if(d==0) draw_rect(88,y-3,306,17,RGBA(70,40,130,240)); uint32_t c=d==0?RGBA(255,230,90,255):RGBA(225,225,240,255);
    snprintf(b,96,"%d    %s",k+1,DRIVER[d]); draw_text(96,y,b,c,1); snprintf(b,96,"%4d    %2d",sn.pts[d],sn.wins[d]); draw_text(304,y,b,c,1); }
  if(sn.record>0){ char r[24]; snprintf(r,24,"%.2f",sn.record); char l[24]; if(sn.best>0) snprintf(l,24,"%.2f",sn.best); else snprintf(l,24,"--"); snprintf(b,96,"BEST LAP THIS SEASON %s    TRACK RECORD %s",l,r); } else snprintf(b,96,"NO LAP TIMES YET");
  draw_text(SCR_W/2-text_w(b,1)/2,230,b,RGBA(120,190,255,255),1);
  if(sn.titles) { snprintf(b,96,"TITLES WON: %d",sn.titles); draw_text(8,SCR_H-16,b,RGBA(255,225,60,255),1); }
  if(season_t>=0.8f) draw_text(SCR_W-100,SCR_H-16,"X  CLOSE",RGBA(170,180,210,255),1); }
/* ---------------- pause menu ---------------- */
enum { PM_RESUME, PM_MAP, PM_SEASON, PM_MUSIC, PM_EFFECTS, PM_PASSWORD, PM_N };
static void do_pause_input(const Pad*p){
  if(p->pressed&(B_UP|B_DOWN)){ pause_sel=(pause_sel+((p->pressed&B_DOWN)?1:PM_N-1))%PM_N; sfx_play(SFX_CLICK,0.8f); }
  int d=((p->pressed&B_RIGHT)?1:0)-((p->pressed&B_LEFT)?1:0);
  if(d&&pause_sel==PM_MUSIC){ opt_mus+=d; if(opt_mus<0)opt_mus=0; if(opt_mus>10)opt_mus=10; audio_volume(opt_mus); opts_save(); sfx_play(SFX_CLICK,0.8f); }
  if(d&&pause_sel==PM_EFFECTS){ opt_sfx+=d; if(opt_sfx<0)opt_sfx=0; if(opt_sfx>10)opt_sfx=10; audio_sfx_volume(opt_sfx); opts_save(); sfx_play(SFX_PISTOL,0.7f); }
  if(p->pressed&B_CROSS){ if(pause_sel==PM_RESUME) paused=0; else if(pause_sel==PM_MAP) open_map(); else if(pause_sel==PM_SEASON) season_open(1); else if(pause_sel==PM_PASSWORD){ state=4; menu_pw=0; cheat_len=0; cheat_buf[0]=0; cheat_ltr=0; } } }
static void draw_pause(void){
  draw_rect(0,0,SCR_W,SCR_H,RGBA(0,0,0,185)); draw_text(SCR_W/2-text_w("PAUSED",3)/2,8,"PAUSED",RGBA(255,255,255,255),3);
  static const char*const nm[PM_N]={"RESUME","MAP","SPEEDWAY SEASON","MUSIC VOLUME","EFFECTS VOLUME","PASSWORD"};
  for(int i=0;i<PM_N;i++){ int y=50+i*21, sel=i==pause_sel; if(sel) draw_rect(70,y-4,SCR_W-140,19,RGBA(70,40,130,240)); draw_text(86,y,nm[i],sel?RGBA(255,230,90,255):RGBA(225,225,240,255),1);
    if(i==PM_MUSIC||i==PM_EFFECTS){ int v=i==PM_MUSIC?opt_mus:opt_sfx; for(int k=0;k<10;k++) draw_rect(260+k*14,y,10,11,k<v?RGBA(120,255,120,255):RGBA(60,60,90,255)); } }
  static const char*const L[6]={"X SELECT   LEFT/RIGHT ADJUST   START RESUME",
      "ON FOOT: X SPRINT  SQUARE JUMP  CIRCLE ATTACK  TRIANGLE CAR",
      "R AIM   L CAMERA (HOLD + STICK TO LOOK)   L+R LOOK BEHIND",
      "D-PAD LEFT/RIGHT WEAPON   SELECT CAMERA MODE",
      "DRIVING: X GAS  SQUARE BRAKE  R HANDBRAKE  DOWN HORN",
      "D-PAD LEFT/RIGHT MUSIC   L+STICK LOOK   CIRCLE DRIVE-BY"};
  for(int k=0;k<6;k++) draw_text(SCR_W/2-text_w(L[k],1)/2,182+k*14,L[k],k?RGBA(170,180,210,255):RGBA(255,230,90,255),1); }
static void draw_menu(void){ draw_rect(0,0,SCR_W,SCR_H,RGBA(8,6,22,238));
  draw_rect(0,0,SCR_W,6,RGBA(150,90,230,255)); draw_rect(0,SCR_H-6,SCR_W,6,RGBA(150,90,230,255));
  static const uint32_t gc[7]={RGBA(255,60,150,255),RGBA(60,220,255,255),RGBA(255,225,60,255),RGBA(120,255,90,255),RGBA(255,130,40,255),RGBA(190,110,255,255),RGBA(255,255,255,255)};
  const char*t="STREET SCIENCE"; int lw=text_w("W",4)+1, n=14, x0=SCR_W/2-(n*lw)/2, ci=0; static float tm; tm+=0.03f;
  for(int i=0;i<n;i++){ char ch[2]={t[i],0}; if(t[i]==' ') continue; int x=x0+i*lw, y=26+(int)(sinf(i*0.9f+tm)*2.0f)+((i%2)?3:-1); uint32_t c=gc[ci++%7];
    for(int dy=-3;dy<=3;dy++) for(int dx=-3;dx<=3;dx++) if(dx*dx+dy*dy>=5&&dx*dx+dy*dy<=10) draw_text(x+dx,y+dy,ch,RGBA(12,4,30,255),4);
    draw_text(x+3,y+4,ch,RGBA(120,30,110,255),4); draw_text(x,y,ch,c,4); draw_text(x+1,y-1,ch,c,4);
    if(i%3!=1){ int dl=6+((i*7)%13); draw_rect(x+lw/2-1,y+30,3,dl,c); draw_rect(x+lw/2-2,y+30+dl,5,3,c); } }
  t="LEWISTOWN, PA"; draw_text(SCR_W/2-text_w(t,2)/2+1,81,t,RGBA(12,4,30,255),2); draw_text(SCR_W/2-text_w(t,2)/2,80,t,RGBA(255,225,60,255),2);
  static const char*top_[4]={"STORY MODE","FREE ROAM","SOUND","PASSWORD"}, *sub_[2]={"CONTINUE","NEW STORY"};
  const char*const*it=menu_story?sub_:top_; int n_it=menu_story?2:4;
  for(int i=0;i<n_it;i++){ int y=112+i*30; int sel=i==menu_sel; uint32_t c=sel?RGBA(255,230,90,255):RGBA(225,225,240,255);
    if(sel) draw_rect(SCR_W/2-100,y-6,200,28,RGBA(70,40,130,230)); draw_text(SCR_W/2-text_w(it[i],2)/2,y,it[i],c,2); }
  t=menu_story?"X OK   CIRCLE BACK":"UP/DOWN SELECT   X OK"; draw_text(SCR_W/2-text_w(t,1)/2,SCR_H-26,t,RGBA(170,180,210,255),1); }
/* engines, crowd and flags for race night */
static void race_audio(const Pad*p,float dt,float*ev){
  static int beep,white,place,was; static float cheer,rev;
  int live=state==0&&!paused&&ms.act&&ms.type==MT_OVAL&&pl.car>=0;
  if(!live){ sfx_race(0,0,0,0,0,0); if(!ms.act||ms.type!=MT_OVAL) was=0; return; }
  Car*me=&cars[pl.car]; *ev=0;
  if(!was||!race_go){ white=0; place=0; was=1; }
  if(!race_go&&ms.stage!=1){ int c=(int)ceilf(ms.cd); if(c<=3&&c>=1&&c!=beep){ sfx_play(SFX_BEEP,1); beep=c; } } else beep=0;
  float want=fabsf(me->v)/30.0f; if(want>1) want=1; want=0.18f+0.82f*want;
  if((p->held&B_CROSS)&&!race_go) want=0.75f; else if(p->held&B_CROSS) want+=0.08f;   /* rev it on the grid */
  rev+=(want-rev)*fminf(1.0f,dt*8.0f);
  float sum=0,sv=0,side=0,rx=-cosf(me->yaw),rz=sinf(me->yaw);
  for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_RACER){ float dx=cars[i].p.x-me->p.x,dz=cars[i].p.z-me->p.z,d=hypotf(dx,dz),w=1.0f/(1.0f+d/14.0f); w*=w; sum+=w; sv+=w*fminf(1.0f,fabsf(cars[i].v)/30.0f); if(d>0.1f) side+=w*(dx*rx+dz*rz)/d; }
  float pack=sum>0?fminf(1.0f,0.2f+sum*0.9f):0, prv=sum>0?0.18f+0.82f*sv/sum:0, pan=sum>0?side/sum:0;
  if(race_go&&ms.stage!=1){ int pos=race_place(); if(place&&pos<place&&cheer<=0){ sfx_play(SFX_CHEER,0.45f); cheer=4.0f; } place=pos;
    if(!white&&ms.prog>=(race_laps()-1)*6.2831853f){ white=1; sfx_play(SFX_BELL,1); say("WHITE FLAG - LAST LAP!"); } }
  if(cheer>0) cheer-=dt;
  sfx_race(1,rev,pack,prv,pan,race_go?0.8f:0.6f); }
#include "scene.inc"
#include "train.inc"
void game_frame(const Pad*p,float dt){
  if(state==9){ scene_frame(p,dt); return; }
  { float ev=0,sv=0; if(state==0&&!paused&&pl.car>=0){ ev=fabsf(cars[pl.car].v)/32.0f; if(ev>1)ev=1; ev=0.1f+ev*0.9f; } if(state==0&&!paused&&!cheat_nowanted){ float md=1e9f; for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_COP){ float d=v3len(v3sub(cars[i].p,pl.p)); if(d<md) md=d; } if(md<110) sv=(1.0f-md/110.0f); } race_audio(p,dt,&ev); sfx_engine(ev); sfx_siren(sv); }
  audio_mode((state==5||state==6&&opt_ret==5||(state==4&&menu_pw))?MUS_MENU:(heat>=1.0f&&!cheat_nowanted)?MUS_COPS:(ms.act&&(ms.type==MT_RACE||ms.type==MT_OVAL)&&pl.car>=0)?MUS_RACE:pl.car>=0?MUS_DRIVE:MUS_WALK);
  if(dt>0.1f) dt=0.1f;
  float frame_dt=dt;
  if(state==0&&!pl.dead&&!paused&&(p->pressed&B_SELECT)){ cam_mode=(cam_mode+1)%3; say(cam_mode==0?"CAMERA: NORMAL":cam_mode==1?"CAMERA: FAR":"CAMERA: CLOSE"); }
  if(state==0&&paused&&(p->pressed&B_SQUARE)){ state=4; menu_pw=0; cheat_len=0; cheat_buf[0]=0; cheat_ltr=0; }
  if(state==0&&!pl.dead&&(p->pressed&B_START)){ paused=!paused; pause_sel=0; }
  int was_state=state;
  if(state==0&&paused){ do_pause_input(p); if(p->pressed&B_SELECT) open_map(); }
  if(state==0&&paused&&(p->pressed&B_TRI)){ opt_ret=0; opt_sel=0; state=6; }
  if(paused) dt=0.0f;
  if(!paused){ if(banner_t>0) banner_t-=dt; if(msg_t>0) msg_t-=dt; if(shake>0) shake-=dt;
  dt_avg+= (dt-dt_avg)*0.05f; if(dt_avg>0.040f&&world_R>24) world_R--; else if(dt_avg<0.031f&&world_R<40){ static int cnt; if(++cnt>90){cnt=0;world_R++;} }
  gtime+=dt*2.0f; if(gtime>=24*60*30) gtime-=24*60; update_daylight(); }
  Car*pc=pl.car>=0?&cars[pl.car]:NULL; V3 ppos=pc?pc->p:pl.p;
  if(!paused||state!=0){
  if(state==0&&!pl.dead){
    /* Liberty City Stories layout: tap L to swing behind, hold L and use the stick to look; a right stick still works */
    int look=(p->held&B_L)!=0; look_off=0;
    if(p->rx||p->ry) rs_seen=1;
    /* camera: swings rather than snaps. L brings it round behind you, L + stick (or right stick) looks around */
    { float turn=p->rx*2.8f;
      if(pl.car<0){ if(p->pressed&B_L) cam_back=0.45f; if(look){ if(p->held&B_R) look_off=3.14159f; else if(fabsf(p->lx)>0.2f) turn-=p->lx*2.6f; } }
      else if(look){ if(p->ly>0.5f) look_off=3.14159f; else if(p->lx<-0.5f) look_off=1.5708f; else if(p->lx>0.5f) look_off=-1.5708f; }
      cam_vel+=(turn-cam_vel)*fminf(1.0f,dt*9.0f); cam_yaw+=cam_vel*dt;
      if(fabsf(turn)>0.3f){ cam_hold=1.2f; cam_back=0; } else if(cam_hold>0) cam_hold-=dt;
      if(cam_back>0){ cam_back-=dt; float d=pl.yaw-cam_yaw; while(d>3.14159f)d-=6.2831853f; while(d<-3.14159f)d+=6.2831853f; cam_yaw+=d*fminf(1.0f,dt*10.0f); } }
    { float ry=(look&&pl.car<0)?p->ly:p->rs?p->ry:0, want=ry<-0.25f?-ry*7.0f:ry>0.25f?-ry*2.0f:0; cam_tilt+=(want-cam_tilt)*fminf(1.0f,dt*5.0f); }   /* up/down: look at the rooftops */
    if(dutch_waiting()&&!ms.act&&pl.car<0&&heat<1&&v3len(v3sub(pl.p,dutch_pos()))<3.0f){ scene_play(2); return; }
    int took=0; if(ch3_ready()&&pl.car<0&&(p->pressed&B_TRI)&&v3len(v3sub(pl.p,dutch_pos()))<5.0f){ ch3_start(); took=1; }
    else if(ch4_ready()&&pl.car<0&&(p->pressed&B_TRI)&&v3len(v3sub(pl.p,dutch_pos()))<5.0f){ ch4_start(); took=1; }
    else if(story_ready()&&pl.car<0&&(p->pressed&B_TRI)&&v3len(v3sub(pl.p,dutch_pos()))<5.0f){ story_start(story_done+1); took=1; }
    if(!took&&!ms.act&&pl.car<0&&(p->pressed&B_TRI)){ int j=job_here(); if(v3len(v3sub(pl.p,ms_shop()))<5.0f){ ms_start(); took=1; } else if(j>=0){ job_start(j); took=1; } }
    spot_near=-1; for(int s=0;s<6;s++){ float dx=(spotm[s][0]+0.5f)*TS-ppos.x,dz=(spotm[s][1]+0.5f)*TS-ppos.z; if(dx*dx+dz*dz<5.0f*5.0f) spot_near=s; }
    if(!pc){ /* on foot */ float mx=p->lx,my=-p->ly; float mag=sqrtf(mx*mx+my*my); if(mag>1)mag=1; if(look){ mx=0; mag=fabsf(my); if(mag>1)mag=1; } aim_update(p);   /* with L held the stick steers the camera, and you can keep running */ V3 f=v3(sinf(cam_yaw),0,cosf(cam_yaw)),rt=v3(-cosf(cam_yaw),0,sinf(cam_yaw));
      int run=(p->held&B_CROSS)&&!aim_on; float sp=(run?8.6f:3.6f)*mag; V3 mv=v3add(v3mul(f,my),v3mul(rt,mx)); float ml=v3len(mv);
      world_probe(pl.p.y); if(ml>0.1f){ V3 d=v3mul(mv,1/ml); float ty=atan2f(d.x,d.z); float dy=ty-pl.yaw; while(dy>3.14159f)dy-=6.2831853f; while(dy<-3.14159f)dy+=6.2831853f; if(!aim_on) pl.yaw+=dy*fminf(1,dt*12); V3 np=pl.p; np.x+=d.x*sp*dt; if(!walk_into(pl.p,np.x+d.x*0.15f,pl.p.z)&&!solid_at(np.x+d.x*0.35f,np.z=pl.p.z)&&!solid_at(np.x,pl.p.z+0.3f)&&!solid_at(np.x,pl.p.z-0.3f)) pl.p.x=np.x; np.z=pl.p.z+d.z*sp*dt; if(!walk_into(pl.p,pl.p.x,np.z+d.z*0.15f)&&!solid_at(pl.p.x,np.z+d.z*0.35f)&&!solid_at(pl.p.x+0.3f,np.z)&&!solid_at(pl.p.x-0.3f,np.z)) pl.p.z=np.z; pl.walk+=sp*dt*(run?1.25f:2.3f);   /* a stride you can follow at 30 fps */ } else pl.walk=asinf(sinf(pl.walk))*0.85f; /* same leg swing, then ease straight to standing */
      world_probe(1.0e9f); pl.p.y=surf_y(pl.p.x,pl.p.z,pl.p.y);
      /* drift in behind as you run, as in Liberty City Stories; running at the camera leaves it where it is */
      if(mag>0.2f&&!aim_on&&cam_hold<=0) cam_yaw+=sinf(pl.yaw-cam_yaw)*1.5f*mag*dt;

      if((p->pressed&B_SQUARE)&&jump_h<=0){ jump_v=4.4f; jump_h=0.001f; }
      if(jump_h>0){ jump_h+=jump_v*dt; jump_v-=13.0f*dt; if(jump_h<0) jump_h=0; }
      if(pl.punch>0)pl.punch-=dt; if((p->pressed&B_CIRCLE)&&pl.punch<=0&&cur_w==W_FIST){ pl.punch=0.4f; sfx_play(SFX_SWISH,0.8f); for(int i=0;i<N_PEDS;i++) if(peds[i].used&&!peds[i].down){ V3 d=v3sub(peds[i].p,pl.p); if(v3len(d)<1.6f&&d.x*sinf(pl.yaw)+d.z*cosf(pl.yaw)>0){ peds[i].down=6; peds[i].hp=0; heat+=0.9f; say("ASSAULT!"); } } peds_flee_from(pl.p,10.0f,5.0f); }
      if((p->pressed&B_TRI)&&!took){ if(spot_near>=0){ open_trade(spot_near); } else { int c=near_car(pl.p,3.4f); if(c>=0){ Car*ct=&cars[c]; if(ct->ai==AI_TRAFFIC||ct->ai==AI_COP){ heat+=1.5f; say("CARJACKED!"); } pl.car=c; ct->ai=AI_PLAYER; ct->v=0; } } } }
    else { /* driving */ if(p->pressed&B_DOWN){ sfx_play(SFX_HORN,1); peds_flee_from(pc->p,10.0f,3.0f); } if(p->pressed&(B_LEFT|B_RIGHT)) audio_skip(); float thr=(p->held&B_CROSS)?1:0, brk=(p->held&B_SQUARE)?1:0, hb=(p->held&B_R)?1:0; float st=look?0:-p->lx;
      step_car(pc,dt,thr,brk,st,hb); pl.p=v3add(pc->p,v3(0,0,0)); pl.yaw=pc->yaw; /* camera follows */ float dy=pc->yaw-cam_yaw; while(dy>3.14159f)dy-=6.2831853f; while(dy<-3.14159f)dy+=6.2831853f; if(cam_hold<=0&&!look) cam_yaw+=dy*fminf(1,dt*(fabsf(pc->v)>3?2.4f:0.6f));
      if(pc->hp<=0){ pc->ai=AI_WRECK; pc->v=0; pc->wreck_t=0; pl.car=-1; pl.p=car_exit_pos(pc,1); say("CAR WRECKED!"); }
      if(p->pressed&B_TRI){ if(spot_near>=0&&fabsf(pc->v)<3) { open_trade(spot_near); } else if(fabsf(pc->v)<8){ pl.car=-1; pc->ai=AI_PARKED; pl.p=car_exit_pos(pc,1); pc->v=0; } } }
    if(pl.car>=0){ jump_h=0; aim_on=0; }
    /* world sim */ weapon_update(p,dt,pl.car<0);
    PROF(PR_UPDATE); for(int i=0;i<N_CARS;i++){ if(!cars[i].used) continue; if(cars[i].ai==AI_WRECK){ cars[i].wreck_t+=dt; if(cars[i].wreck_t>15.0f){ cars[i].used=0; continue; } } if(cars[i].ai==AI_PLAYER) continue;
      /* traffic well away from the player takes its turn every other frame, with a double step */
      if(cars[i].ai==AI_TRAFFIC&&!train_blocks(&cars[i])){ float dx=cars[i].p.x-pl.p.x,dz=cars[i].p.z-pl.p.z; int every=dx*dx+dz*dz>90.0f*90.0f?4:dx*dx+dz*dz>40.0f*40.0f?2:1; if(every>1){ if((i+ai_turn)%every) continue; car_ai(&cars[i],dt*(float)every); continue; } }
      if(cars[i].ai==AI_TRAFFIC&&train_blocks(&cars[i])){ cars[i].v=0; continue; }
      car_ai(&cars[i],dt); } ai_turn++; car_collisions(dt); train_update(dt); PROF(PR_AI);
    for(int i=0;i<N_PEDS;i++) if(peds[i].used){ float dx=peds[i].p.x-pl.p.x,dz=peds[i].p.z-pl.p.z; if(dx*dx+dz*dz>28.0f*28.0f){ if(!((i+ai_turn)&1)) ped_update(&peds[i],dt*2.0f); } else ped_update(&peds[i],dt); }   /* far walkers take turns */
    PROF(PR_WALK);
    int tc=0,pcnt=0; for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_TRAFFIC) tc++; for(int i=0;i<N_PEDS;i++) if(peds[i].used)pcnt++; float dens=0.4f+0.6f*(daylight>0.3f?1:0.4f); static unsigned turn; turn++; if(tc<(int)(11*dens)&&(turn&7)==0) spawn_traffic(ppos); if(pcnt<(int)(16*dens)&&(turn&3)==1) spawn_ped(ppos);
    PROF(PR_SPAWN);
    /* heat and cops */ int stars=heat>=5?5:(int)heat; int copn=0; float near_cop=999; for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_COP){ copn++; float d=v3len(v3sub(cars[i].p,ppos)); if(d<near_cop)near_cop=d; }
    if(heat>0.01f){ if(near_cop>45) heat_quiet+=dt; else heat_quiet=0; heat-=dt*(heat_quiet>8?0.25f:0.01f); if(heat<0)heat=0; if(heat>=5.99f)heat=5.99f; }
    if(cheat_nowanted){ heat=0; stars=0; for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_COP) cars[i].used=0; copn=0; }
    mission_update(dt);
    if(cheat_god){ pl.hp=100; if(pl.car>=0) cars[pl.car].hp=100; }
    if(stars>0&&copn<(stars>3?3:stars)) { static float cd; cd-=dt; if(cd<=0){ spawn_cop(ppos); cd=3; } }
    if(near_cop<4.2f&&heat>=1&&fabsf(pc?pc->v:0)<7){ busted_t+=dt; if(busted_t>2.2f){ ms_fail("BUSTED."); int lost=G.cash/5; G.cash-=lost; int h=held(); for(int i=0;i<N_GOODS;i++)G.inv[i]=0; char b[64]; snprintf(b,64,"BUSTED! LOST $%d AND %d STASH",lost,h); say_lines("BUSTED",b,NULL); if(pc){pc->ai=AI_PARKED;} respawn(house_pos()); state=3; busted_t=0; } } else busted_t=fmaxf(0,busted_t-dt);
    if(pl.hp<=0){ pl.dead=1; pl.dead_t=3; ms_fail("YOU DIED."); int lost=G.cash/10; G.cash-=lost; say_lines("WASTED",NULL,NULL); if(pc){pc->ai=AI_PARKED;} pl.car=-1; }
  } else if(state==1){ do_trade_input(p); }
  else if(state==4){ if(was_state==4) do_cheat_input(p); }
  else if(state==5){ do_menu_input(p,dt); }
  else if(state==6){ do_opt_input(p); }
  else if(state==8){ if(was_state==8) do_season_input(p,frame_dt); }
  else if(state==7){ if(was_state==7) do_map_input(p,frame_dt); }
  else if(state==2){ if(p->pressed&(B_TRI|B_START)) new_run(0); }
  else if(state==3){ if(p->pressed&(B_TRI|B_CROSS|B_START)||msg_t<=0) state=0; }
  if(pl.dead){ pl.dead_t-=dt; if(pl.dead_t<=0){ respawn(tilev(svc_pos[2][0]+0.5f,svc_pos[2][1]+2.5f)); } }
  }
#ifdef HOSTDBG
  { static int fr; if(++fr%10==0) fprintf(stderr,"f%d car=%d p=(%.1f,%.1f) hp=%.0f carhp=%.0f v=%.1f heat=%.1f\n",fr,pl.car,ppos.x/TS,ppos.z/TS,pl.hp,pl.car>=0?cars[pl.car].hp:0,pl.car>=0?cars[pl.car].v:0,heat); }
#endif
  /* ---------- render ---------- */
  if(state==7){ static float mt; mt+=1.0f/60.0f; PROF(PR_UPDATE); gfx_begin(RGBA(10,10,20,255)); gfx_mode2d(1); draw_map(mt); gfx_mode2d(0); PROF(PR_HUD); gfx_end(); return; }   /* the map covers the screen: no town behind it */
  ppos=pl.car>=0?cars[pl.car].p:pl.p; uint32_t top,hor; sky_color(&top,&hor); { uint32_t gr=((hor&255)*40/100)|((((hor>>8)&255)*52/100)<<8)|((((hor>>16)&255)*30/100)<<16)|0xFF000000u; PROF(PR_UPDATE); gfx_begin(gr); }  /* clear to dark grass so any hairline gap between ground triangles shows green, not bright haze */
  float P[16],V[16],I[16]; mat_persp(P,0.95f,(float)SCR_W/SCR_H,0.4f,600); float yawv=cam_yaw+look_off;
  /* Smooth the speed-based chase-camera pullback so acceleration and
   * braking do not make the camera pop between discrete distances. */
  float desired_cd=pl.car>=0?7.4f+fabsf(cars[pl.car].v)*0.07f:4.7f;
  cam_dist+=(desired_cd-cam_dist)*fminf(1.0f,dt*2.4f);
  float cd=cam_dist*CAM_K[cam_mode], ch=(pl.car>=0?2.7f:2.05f)*(0.4f+0.6f*CAM_K[cam_mode]);
  if(fabsf(ppos.y-cam_y)>4.0f) cam_y=ppos.y; cam_y+=(ppos.y-cam_y)*fminf(1.0f,dt*10.0f);   /* curbs and slopes do not jolt the view */
  V3 tgt=v3(ppos.x,cam_y+(pl.car>=0?1.1f:1.35f),ppos.z); V3 fw=v3(sinf(yawv),0,cosf(yawv)); V3 eye=v3sub(tgt,v3add(v3mul(fw,cd),v3(0,-ch,0))); if(shake>0){ eye.x+=(RF()-0.5f)*shake*0.6f; eye.y+=(RF()-0.5f)*shake*0.4f; }
  /* keep camera out of buildings and above the ground; fall back close to the target if fully blocked */
  { world_probe(ppos.y); V3 want=eye; int found=0;
    static float cam_t=1.0f;
    for(int i=0;i<=20;i++){ float t=1.0f-0.045f*i; V3 q=v3add(tgt,v3mul(v3sub(want,tgt),t)); if(!solid_at(q.x,q.z)){ cam_t+=(t-cam_t)*fminf(1.0f,dt*(t<cam_t?16.0f:3.0f)); eye=v3add(tgt,v3mul(v3sub(want,tgt),cam_t)); float gy=surf_y(eye.x,eye.z,ppos.y)+0.8f; if(eye.y<gy) eye.y=gy; found=1; break; } }
    if(!found){ eye=v3sub(v3add(tgt,v3(0,1.8f,0)),v3mul(fw,1.2f)); float gy=surf_y(eye.x,eye.z,ppos.y)+0.8f; if(eye.y<gy) eye.y=gy; }
    float floor_y=surf_y(eye.x,eye.z,ppos.y)+0.8f; if(eye.y<floor_y) eye.y=floor_y; } world_probe(1.0e9f);
  mat_lookat(V,eye,v3add(v3add(tgt,v3mul(fw,4.5f)),v3(0,cam_tilt,0)),v3(0,1,0)); cam_r[0]=V[0];cam_r[1]=V[4];cam_r[2]=V[8]; cam_u[0]=V[1];cam_u[1]=V[5];cam_u[2]=V[9];
  gfx_mode2d(1); { Vtx q[6]; float h=SCR_H*0.62f; q[0]=(Vtx){0,0,top,0,0,0};q[1]=(Vtx){0,0,top,SCR_W,0,0};q[2]=(Vtx){0,0,hor,SCR_W,h,0};q[3]=q[0];q[4]=q[2];q[5]=(Vtx){0,0,hor,0,h,0}; gfx_tex(-1); gfx_tris(q,6);
    /* sun glow near horizon at golden hour */
    { static int cloud_t=-1,sun_t=-1; static float drift;
      if(cloud_t<0){ static uint32_t cp[64*32],sp[64*64];
        for(int y=0;y<32;y++)for(int x=0;x<64;x++){ float fx=(x-32)/32.0f,fy=(y-20)/14.0f; float d=0; /* three overlapping puffs, flat bottom */
          float p1=1-((fx+0.45f)*(fx+0.45f)/0.18f+(fy+0.15f)*(fy+0.15f)/0.7f), p2=1-((fx)*(fx)/0.30f+(fy+0.45f)*(fy+0.45f)/0.9f), p3=1-((fx-0.5f)*(fx-0.5f)/0.16f+(fy+0.1f)*(fy+0.1f)/0.6f);
          d=fmaxf(p1,fmaxf(p2,p3)); if(fy>0.35f) d*=fmaxf(0,1-(fy-0.35f)*4); if(d<0)d=0; if(d>1)d=1; d=d*d*(3-2*d);
          int sh=255-(int)(60*fmaxf(0,fy+0.2f)); cp[y*64+x]=RGBA(sh,sh,sh>250?255:sh+4,(int)(d*235)); }
        for(int y=0;y<64;y++)for(int x=0;x<64;x++){ float r=sqrtf((x-31.5f)*(x-31.5f)+(y-31.5f)*(y-31.5f))/32; float a=r>=1?0:expf(-r*r*7.0f)*(1-r*r); if(r<0.14f) a=1; sp[y*64+x]=RGBA(255,244,205,(int)(a*255)); }
        cloud_t=gfx_tex_create(64,32,cp,0); sun_t=gfx_tex_create(64,64,sp,0); }
      drift+=dt*0.004f; float pxr=264.0f; float hy=h; gfx_blend(1);
      float kd=daylight; uint32_t cc=lerpc_rgb(RGBA(120,110,150,255),RGBA(255,255,255,255),kd); int ca=(int)(40+190*kd); if(daylight>0.3f&&daylight<0.75f){ cc=lerpc_rgb(cc,RGBA(255,196,170,255),0.5f); }
      if(daylight>0.15f){ /* sun, due south-west, a little above the haze */
        float saz=2.5f; float dd=saz-yawv; while(dd>3.1416f)dd-=6.2832f; while(dd<-3.1416f)dd+=6.2832f; float sx=SCR_W*0.5f-dd*pxr; float sy=hy*(0.62f-0.3f*(daylight>0.9f?1:0.0f)); float sr=18+14*(1-daylight);
        if(sx>-60&&sx<SCR_W+60){ Vtx s[6]; uint32_t sc=RGBA(255,236,190,(int)(255*fminf(1,daylight*1.3f))); float R=sr*3.2f;
          s[0]=(Vtx){0,0,sc,sx-R,sy-R,0};s[1]=(Vtx){1,0,sc,sx+R,sy-R,0};s[2]=(Vtx){1,1,sc,sx+R,sy+R,0};s[3]=s[0];s[4]=s[2];s[5]=(Vtx){0,1,sc,sx-R,sy+R,0}; gfx_tex(sun_t); gfx_tris(s,6); } }
      gfx_tex(cloud_t);
      for(int i=0;i<9;i++){ unsigned hh=(unsigned)(i*2654435761u); float az=(hh%628)/100.0f; float w=110+(hh>>8)%90, hgt=w*0.32f; float yy=14+((hh>>16)%70)*(hy/110.0f)*0.9f; float az2=az+drift*(0.6f+(i%3)*0.3f);
        float dd=az2-yawv; while(dd>3.1416f)dd-=6.2832f; while(dd<-3.1416f)dd+=6.2832f; float x=SCR_W*0.5f-dd*pxr; if(x<-w||x>SCR_W+w) continue;
        float fade=1-yy/(hy*1.0f); if(fade<0.25f)fade=0.25f; uint32_t col=(cc&0xffffff)|((unsigned)(ca*fade*(0.55f+0.45f*((hh>>4)%10)/10.0f))<<24);
        Vtx q[6]; q[0]=(Vtx){0,0,col,x-w*0.5f,yy,0};q[1]=(Vtx){1,0,col,x+w*0.5f,yy,0};q[2]=(Vtx){1,1,col,x+w*0.5f,yy+hgt,0};q[3]=q[0];q[4]=q[2];q[5]=(Vtx){0,1,col,x-w*0.5f,yy+hgt,0}; gfx_tris(q,6); }
      gfx_blend(0); } } gfx_mode2d(0);
  gfx_set_cam(P,V); mat_id(I); gfx_model(I); float fog_n,fog_f; world_fog_range(&fog_n,&fog_f); gfx_fog(fog_n,fog_f,hor); static float tm; tm+=dt; prop_clock+=dt; PROF(PR_SKY); world_draw(eye,fw,tm); PROF(PR_WORLD);
  float tr=0.62f+0.5f*daylight,tg=0.58f+0.46f*daylight,tb=0.72f+0.28f*daylight; if(tr>1.05f)tr=1.05f; if(tg>1.02f)tg=1.02f; if(tb>1.0f)tb=1.0f; float amb=0.5f+0.4f*daylight;
  /* Visit only nearby prop buckets; exact radius and forward tests remain
   * unchanged, so this is a CPU culling optimization with no visual pop. */
  int ptx=(int)(eye.x/TS),pty=(int)(eye.z/TS);
  PROF(PR_CAM); if(tree_heads&&tree_next){int rad=(int)(70/TS)+1,bx0=(ptx-rad)/PROP_BIN_TILES,by0=(pty-rad)/PROP_BIN_TILES,bx1=(ptx+rad)/PROP_BIN_TILES,by1=(pty+rad)/PROP_BIN_TILES;
    if(bx0<0)bx0=0;if(by0<0)by0=0;if(bx1>=prop_bw)bx1=prop_bw-1;if(by1>=prop_bh)by1=prop_bh-1;
    for(int by=by0;by<=by1;by++)for(int bx=bx0;bx<=bx1;bx++)for(int i=tree_heads[by*prop_bw+bx];i>=0;i=tree_next[i]){float dx=trees[i].x-eye.x,dz=trees[i].z-eye.z;if(world_under_deck(trees[i].x,trees[i].z))continue;float d2=dx*dx+dz*dz;if(d2>65*65||!in_view(dx,dz,fw,3))continue;float T[16],Rr[16],S[16],M[16];mat_trans(T,trees[i].x,ground_y(trees[i].x,trees[i].z),trees[i].z);mat_roty(Rr,trees[i].yaw);mat_id(S);S[0]=S[5]=S[10]=trees[i].scale;mat_mul(M,T,Rr);mat_mul(M,M,S);mesh_draw(d2<22*22?&tree_m:&tree_far_m,M,amb,tr,tg,tb);}}
  PROF(PR_TREES); if(lamp_heads&&lamp_next){int rad=(int)(90/TS)+1,bx0=(ptx-rad)/PROP_BIN_TILES,by0=(pty-rad)/PROP_BIN_TILES,bx1=(ptx+rad)/PROP_BIN_TILES,by1=(pty+rad)/PROP_BIN_TILES;
    if(bx0<0)bx0=0;if(by0<0)by0=0;if(bx1>=prop_bw)bx1=prop_bw-1;if(by1>=prop_bh)by1=prop_bh-1;
    for(int by=by0;by<=by1;by++)for(int bx=bx0;bx<=bx1;bx++)for(int i=lamp_heads[by*prop_bw+bx];i>=0;i=lamp_next[i]){float dx=lamps[i].x-eye.x,dz=lamps[i].z-eye.z;if(world_under_deck(lamps[i].x,lamps[i].z))continue;if(lamps[i].scale>0&&prop_clock-lamps[i].scale>60&&dx*dx+dz*dz>60*60)lamps[i].scale=0;if(dx*dx+dz*dz>75*75||!in_view(dx,dz,fw,6))continue;float M[16],Rr[16],T[16];int ty=(int)(lamps[i].z/TS),tx=(int)(lamps[i].x/TS);float ang=tile_road(tx+1,ty)?-1.5708f:tile_road(tx-1,ty)?1.5708f:tile_road(tx,ty+1)?3.14159f*0:0;mat_trans(T,lamps[i].x,ground_y(lamps[i].x,lamps[i].z),lamps[i].z);mat_roty(Rr,ang+1.5708f);mat_mul(M,T,Rr);if(lamps[i].scale>0){float A[16],B[16],C[16],D[16],t=prop_clock-lamps[i].scale,tip=fminf(1.52f,2.6f*t*t);mat_roty(A,lamps[i].yaw);mat_rotx(B,tip);mat_roty(C,ang+1.5708f-lamps[i].yaw);mat_mul(D,B,C);mat_mul(C,A,D);mat_mul(M,T,C);}mesh_draw(&lamp_m,M,amb,1,1,1);
    if(daylight<0.5f&&lamps[i].scale==0){ float k=(0.5f-daylight)*2; gfx_blend(1); glow_quad(v3(lamps[i].x+sinf(ang+1.5708f)*0.95f,ground_y(lamps[i].x,lamps[i].z)+5.7f,lamps[i].z+cosf(ang+1.5708f)*0.95f),1.4f,RGBA(255,230,160,(int)(200*k))); Vtx*v=gfx_alloc(6); if(v){ uint32_t gc=RGBA(255,220,140,(int)(90*k)); float y=ground_y(lamps[i].x,lamps[i].z)+0.05f; V3 c=v3(lamps[i].x+sinf(ang+1.5708f)*2,y,lamps[i].z+cosf(ang+1.5708f)*2); float r=5; v[0]=(Vtx){0,0,gc,c.x-r,y,c.z-r};v[1]=(Vtx){1,0,gc,c.x+r,y,c.z-r};v[2]=(Vtx){1,1,gc,c.x+r,y,c.z+r};v[3]=v[0];v[4]=v[2];v[5]=(Vtx){0,1,gc,c.x-r,y,c.z+r}; gfx_tex(tex_glow); gfx_tris(v,6); } gfx_blend(0); } }
  }
  PROF(PR_LAMPS);
  /* Speedway paddock, grandstand, race-control tower and perimeter lights. */
  for(int si=0;si<6;si++) if(spot_name[si]&&!strcmp(spot_name[si],"MIDDLE ROAD SPEEDWAY")){
    float sx=(spot_pos[si][0]+0.5f)*TS,sz=(spot_pos[si][1]+0.5f)*TS;
    float dx=sx-eye.x,dz=sz-eye.z;
    if(dx*dx+dz*dz<360.0f*360.0f){
      float M[16]; mat_trans(M,sx,ground_y(sx,sz),sz);
      mesh_draw(&speedway_m,M,amb,1,1,1);
      mat_trans(M,OV_X,0,OV_Z); for(int k=0;k<OVS;k++){ float th=6.2831853f*(k+0.5f)/OVS,ox=OV_X+OV_A*cosf(th)-eye.x,oz=OV_Z+OV_B*sinf(th)-eye.z;
        if(ox*sinf(yawv)+oz*cosf(yawv)<-30.0f) continue; mesh_draw(&oval_m[k],M,amb,1,1,1); mesh_draw(&clay_m[k],M,amb,1,1,1); }
    }
    break;
  }
  gfx_model(I);   /* the prop loops above leave their own transform behind */
  /* markers */ for(int s=0;s<6;s++){ float mx=(spotm[s][0]+0.5f)*TS,mz=(spotm[s][1]+0.5f)*TS; V3 mp=v3(mx,ground_y(mx,mz)+0.1f,mz); if(v3len(v3sub(mp,eye))<200) draw_marker(mp,tm,RGBA(255,210,40,255)); }
  float hx=(svcm[3][0]+0.5f)*TS,hz=(svcm[3][1]+0.5f)*TS; V3 hp_=v3(hx,ground_y(hx,hz)+0.1f,hz); draw_marker(hp_,tm,RGBA(60,230,120,255)); mission_markers(tm);
  story_draw(tm);
  if(dutch_waiting()||ch3_ready()||ch4_ready()||story_ready()){ V3 d=dutch_pos(); if(v3len(v3sub(d,eye))<200) draw_marker(v3(d.x,d.y+0.1f,d.z),tm,RGBA(230,90,230,255)); }
  train_draw(eye,fw,amb,tr,tg,tb); gfx_model(I);
  PROF(PR_ENT); /* cars */ for(int i=0;i<N_CARS;i++){ Car*c=&cars[i]; if(!c->used) continue; float dx=c->p.x-eye.x,dz=c->p.z-eye.z; float d2=dx*dx+dz*dz; if(d2>130*130) continue; if(!in_view(dx,dz,fw,6)) continue;
    float car_ground=surf_y(c->p.x,c->p.z,c->p.y); draw_blob_shadow(v3(c->p.x,car_ground,c->p.z),3.1f,0.45f); V3 pp=c->p; pp.y=car_ground; draw_car(c->mdl>=MDL_SPRINT?((c->ai==AI_PLAYER||d2<13*13)?&spr[c->mdl-MDL_SPRINT]:&spr_far[c->mdl-MDL_SPRINT]):d2<24*24?&models[c->mdl]:&models_far[c->mdl],pp,c->yaw,c->roll,c->pitch,c->spin,c->steer,amb,0,0);
    if(daylight<0.5f||c->ai==AI_COP){ float k=c->ai==AI_COP?1:(0.5f-daylight)*2; float s=sinf(c->yaw),co=cosf(c->yaw),cg=surf_y(c->p.x,c->p.z,c->p.y); gfx_blend(1); for(int sx=-1;sx<=1;sx+=2){ float hx=c->p.x+s*2.3f+co*sx*0.62f,hz=c->p.z+co*2.3f-s*sx*0.62f; V3 hl=v3(hx,surf_y(hx,hz,c->p.y)+0.65f,hz); if(daylight<0.5f) glow_quad(hl,0.7f,RGBA(255,246,200,(int)(200*k))); float tx=c->p.x-s*2.34f+co*sx*0.68f,tz=c->p.z-co*2.34f-s*sx*0.68f; V3 tl=v3(tx,ground_y(tx,tz)+0.65f,tz); glow_quad(tl,0.5f,RGBA(255,40,40,(int)(170*(c->ai==AI_PLAYER&&p->held&B_SQUARE?1:0.5f)))); }
      if(c->ai==AI_COP){ int ph=((int)(tm*8))&1; V3 lb=v3(c->p.x,cg+1.9f,c->p.z); glow_quad(v3(lb.x+co*0.4f*(ph?1:-1),lb.y,lb.z-s*0.4f*(ph?1:-1)),1.6f,ph?RGBA(255,40,40,230):RGBA(70,110,255,230)); }
      gfx_blend(0); } }
  PROF(PR_CARS); /* peds */ for(int i=0;i<N_PEDS;i++){ Ped*pd=&peds[i]; if(!pd->used) continue; float dx=pd->p.x-eye.x,dz=pd->p.z-eye.z; float d2=dx*dx+dz*dz; if(d2>50*50) continue; if(!in_view(dx,dz,fw,2)) continue; const Humanoid*hm=d2<15*15?&npc[pd->cloth]:&npc_far[pd->cloth]; draw_blob_shadow(pd->p,0.55f,0.4f);
    if(pd->down>0){ float M[16],T[16],Rr[16],Rx[16]; mat_trans(T,pd->p.x,pd->p.y+0.12f,pd->p.z); mat_roty(Rr,pd->face); mat_rotx(Rx,-1.5f); mat_mul(M,T,Rr); mat_mul(M,M,Rx); draw_human_down(hm,M,amb,tr,tg,tb); }
    else draw_human(hm,pd->p,pd->face,pd->walk,amb,tr,tg,tb,pd->flee>0); }
  PROF(PR_PEDS); /* player */ if(pl.car<0&&!pl.dead){ draw_blob_shadow(pl.p,0.6f,0.5f); int run=(p->held&B_CROSS)&&!aim_on&&(fabsf(p->lx)+fabsf(p->ly)>0.2f); if(cine_hi) draw_bony(amb,tr,tg,tb,paused?0.0f:dt); else draw_human(&bony,v3(pl.p.x,pl.p.y+jump_h,pl.p.z),pl.yaw,pl.walk,amb,tr,tg,tb,run); 
    if(cur_w!=W_FIST){ float T[16],R_[16],L[16],M0[16],M[16],Sw[16]; mat_trans(T,pl.p.x,pl.p.y,pl.p.z); mat_roty(R_,pl.yaw); mat_mul(M0,T,R_); int w=cur_w; float side=cine_hi?-1.0f:1.0f; mat_trans(L,side*(w==W_ROCKET?0.16f:0.27f),w==W_ROCKET?1.38f:1.0f,w==W_ROCKET?0.05f:0.30f); mat_mul(M,M0,L);
      if(w==W_BAT){ float a=bat_t>0?(0.3f-bat_t)/0.3f*2.4f-1.2f:-0.9f; mat_roty(Sw,a); mat_mul(M,M,Sw); } mesh_draw(&wmesh[w],M,amb,tr,tg,tb); } }
  else if(pl.dead){ float M[16],T[16],Rr[16],Rx[16]; mat_trans(T,pl.p.x,pl.p.y+0.12f,pl.p.z); mat_roty(Rr,pl.yaw); mat_rotx(Rx,-1.55f); mat_mul(M,T,Rr); mat_mul(M,M,Rx); if(cine_hi){ Pose q; cine_sample(&cine_bonylo,&q,CL_IDLE,0.0f); cine_lie(&q); cine_draw(&cine_bonylo,&q,pl.p,pl.yaw,amb,tr,tg,tb); } else draw_human_down(&bony,M,amb,tr,tg,tb); }
  { int any=flash_t>0||fl_n>0||ctr_t[0]>0||ctr_t[1]>0||ctr_t[2]>0||ctr_t[3]>0||rk[0].on||rk[1].on||ex[0].t>0||ex[1].t>0||ex[2].t>0; if(any){ gfx_blend(1);
    if(flash_t>0&&cur_w!=W_FIST&&cur_w!=W_BAT&&pl.car<0){ V3 mz=v3(pl.p.x+sinf(pl.yaw)*0.75f,pl.p.y+1.05f,pl.p.z+cosf(pl.yaw)*0.75f); glow_quad(mz,cur_w==W_SHOTGUN?0.6f:0.4f,RGBA(255,210,90,255)); }
    for(int t=0;t<ntr;t++) for(int k=1;k<=8;k++){ float f=k/8.0f; glow_quad(v3(tr_o[t].x+(tr_e[t].x-tr_o[t].x)*f,tr_o[t].y+(tr_e[t].y-tr_o[t].y)*f,tr_o[t].z+(tr_e[t].z-tr_o[t].z)*f),0.08f,RGBA(255,240,170,255)); }
    for(int i=0;i<fl_n;i++){ float a=fl[i].t/0.7f; glow_quad(fl[i].p,0.35f+0.5f*(1-a),a>0.5f?RGBA(255,200,70,255):RGBA(255,90,30,255)); }
    for(int i=0;i<4;i++) if(ctr_t[i]>0) for(int k=1;k<=8;k++){ float f=k/8.0f; glow_quad(v3(ctr_o[i].x+(ctr_e[i].x-ctr_o[i].x)*f,ctr_o[i].y+(ctr_e[i].y-ctr_o[i].y)*f,ctr_o[i].z+(ctr_e[i].z-ctr_o[i].z)*f),0.08f,RGBA(255,120,100,255)); }
    for(int i=0;i<2;i++) if(rk[i].on){ glow_quad(rk[i].p,0.22f,RGBA(255,230,160,255)); glow_quad(v3sub(rk[i].p,v3mul(rk[i].v,0.03f)),0.35f,RGBA(255,120,40,255)); }
    for(int i=0;i<3;i++) if(ex[i].t>0){ float a=ex[i].t/0.7f; glow_quad(ex[i].p,1.5f+(1-a)*5.0f,a>0.5f?RGBA(255,230,140,255):RGBA(255,110,30,255)); glow_quad(v3(ex[i].p.x,ex[i].p.y+1.0f,ex[i].p.z),0.8f+(1-a)*3.0f,RGBA(255,170,60,255)); }
    gfx_blend(0); } }
  gfx_fog(0,0,0);
  /* ---------- HUD ---------- */
  PROF(PR_ENT); gfx_mode2d(1);
  { int h=((int)(gtime/60))%24,m=((int)gtime)%60; char b[64];
    draw_rect(352,2,124,104,RGBA(8,10,18,150));
    snprintf(b,64,"%d:%02d %s",(h%12)?(h%12):12,m,h>=12?"PM":"AM"); draw_text(SCR_W-text_w(b,1)-8,6,b,RGBA(255,255,255,255),1);
    snprintf(b,64,"%08d",G.cash<0?0:G.cash); outline_text(SCR_W-text_w(b,2)-8,20,b,RGBA(70,200,90,255),2);
    snprintf(b,64,"DEBT $%d",G.debt); if(!freeroam) draw_text(SCR_W-text_w(b,1)-8,46,b,RGBA(255,90,90,255),1);
    if(freeroam) snprintf(b,64,"FREE ROAM"); else snprintf(b,64,"DAY %d/30",G.day); draw_text(SCR_W-text_w(b,1)-8,60,b,RGBA(200,220,255,255),1);
    int stars=heat>=5?5:(int)heat; for(int i=0;i<5;i++){ uint32_t c=i<stars?RGBA(255,230,60,255):RGBA(60,62,80,255); { Vtx st[30]; int k=0; for(int q=0;q<10;q++){ float a0=-1.5708f+q*0.62832f,a1=a0+0.62832f; float r0=(q&1)?3.2f:7.5f,r1=(q&1)?7.5f:3.2f; float cx=SCR_W-18-i*17,cy=86; st[k++]=(Vtx){0,0,c,cx,cy,0}; st[k++]=(Vtx){0,0,c,cx+cosf(a0)*r0,cy+sinf(a0)*r0,0}; st[k++]=(Vtx){0,0,c,cx+cosf(a1)*r1,cy+sinf(a1)*r1,0}; } gfx_tex(-1); gfx_tris(st,k); } } }
  draw_radar(58,SCR_H-58,46,cam_yaw);
  { const char *street=street_name_at(ppos.x,ppos.z); if(street[0]){ int w=text_w(street,1); draw_rect(6,22,w+12,16,RGBA(8,10,18,140)); draw_text(12,25,street,RGBA(235,235,220,255),1); } }
  draw_rect(100,SCR_H-44,104,36,RGBA(8,10,18,150));
  draw_text(106,SCR_H-42,"HEALTH",RGBA(255,255,255,255),1);
  if(aim_on&&aim_id>=0&&state==0){ V3 q; if(aim_pos(aim_kind,aim_id,&q)){ float x=q.x,y=q.y+(aim_kind?1.0f:1.2f),z=q.z;
      float vx=V[0]*x+V[4]*y+V[8]*z+V[12],vy=V[1]*x+V[5]*y+V[9]*z+V[13],vz=V[2]*x+V[6]*y+V[10]*z+V[14];
      if(vz<-1.0f){ int sx=(int)(SCR_W*0.5f+vx/-vz*P[0]*SCR_W*0.5f),sy=(int)(SCR_H*0.5f-vy/-vz*P[5]*SCR_H*0.5f); uint32_t rc=RGBA(255,60,50,255);
        draw_rect(sx-11,sy-1,7,2,rc); draw_rect(sx+4,sy-1,7,2,rc); draw_rect(sx-1,sy-11,2,7,rc); draw_rect(sx-1,sy+4,2,7,rc); } } }
  if(cur_w!=W_FIST&&pl.car<0){ char ab[40]; if(cur_w==W_BAT) snprintf(ab,40,"%s",wname[cur_w]); else if(cheat_guns) snprintf(ab,40,"%s INF",wname[cur_w]); else snprintf(ab,40,"%s %d",wname[cur_w],G.wa[cur_w]); int tw=text_w(ab,1)+12; int bw=tw>126?tw:126,bx=SCR_W-bw-4; draw_rect(bx,SCR_H-44,bw,36,RGBA(8,10,18,150)); draw_text(bx+6,SCR_H-42,ab,(cheat_guns||cur_w==W_BAT||G.wa[cur_w]>0)?RGBA(255,255,255,255):RGBA(255,90,90,255),1); draw_text(bx+6,SCR_H-28,"R FIRE  L SWITCH",RGBA(170,180,210,255),1); }
  if(cheat_god||cheat_nowanted||cheat_guns){ draw_text(SCR_W-84,SCR_H-60,"CHEATS ON",RGBA(255,200,80,255),1); }
  draw_rect(106,SCR_H-24,88,8,RGBA(0,0,0,170)); draw_rect(107,SCR_H-23,86*(pl.hp>0?pl.hp/100:0),6,RGBA(220,50,50,255));
  if(pl.car>=0){ char b[32]; draw_rect(360,SCR_H-44,112,36,RGBA(8,10,18,150)); snprintf(b,32,"%d MPH",(int)(fabsf(cars[pl.car].v)*2.237f)); draw_text(SCR_W-text_w(b,2)-10,SCR_H-42,b,RGBA(255,255,255,255),2); draw_rect(SCR_W-102,SCR_H-16,88,5,RGBA(0,0,0,170)); draw_rect(SCR_W-101,SCR_H-15,86*(cars[pl.car].hp>0?cars[pl.car].hp/100:0),3,RGBA(90,200,255,255)); }
  mission_hud();
  if(spot_near>=0&&state==0){ char b[64]; snprintf(b,64,"%s - TRIANGLE TO DEAL",spot_name[spot_near]); int w=text_w(b,1); draw_rect(SCR_W/2-w/2-6,SCR_H-76,w+12,16,RGBA(8,10,18,160)); draw_text(SCR_W/2-w/2,SCR_H-73,b,RGBA(255,230,100,255),1); }
  else if(state==0&&pl.car<0&&near_car(pl.p,3.4f)>=0){ const char*t="TRIANGLE: GET IN"; int w=text_w(t,1); draw_rect(SCR_W/2-w/2-6,SCR_H-76,w+12,16,RGBA(8,10,18,160)); draw_text(SCR_W/2-w/2,SCR_H-73,t,RGBA(255,255,255,255),1); }
  if(banner_t>0) draw_text(SCR_W/2-text_w(banner,2)/2,SCR_H/2-44,banner,RGBA(255,255,255,255),2);
  if(msg_t>0&&state==0&&!paused){ int n=0,w=0; for(int i=0;i<3;i++) if(msg[i][0]){ n=i+1; if(text_w(msg[i],1)>w) w=text_w(msg[i],1); }   /* mission and story news */
    int y=112; if(n){ draw_rect(SCR_W/2-w/2-8,y-4,w+16,n*12+6,RGBA(8,10,18,185)); for(int i=0;i<n;i++) draw_text(SCR_W/2-text_w(msg[i],1)/2,y+i*12,msg[i],RGBA(255,200,80,255),1); } }
  if(paused&&state==0) draw_pause();
  if(state==1) draw_trade();
  if(state==4) draw_cheat();
  if(state==2){ draw_rect(0,0,SCR_W,SCR_H,RGBA(0,0,0,200)); char b[64]; draw_text(150,70,"30 DAYS ARE UP!",RGBA(255,230,90,255),2); snprintf(b,64,"NET WORTH $%d",G.cash-G.debt); draw_text(150,110,b,G.cash-G.debt>0?RGBA(120,255,140,255):RGBA(255,100,100,255),2); draw_text(150,160,"TRIANGLE: PLAY AGAIN",RGBA(220,220,240,255),1); }
  if(state==3||pl.dead){ draw_rect(0,0,SCR_W,SCR_H,RGBA(0,0,0,120)); uint32_t c0=pl.dead?RGBA(230,50,50,255):RGBA(80,130,255,255);
    if(msg[0][0]) draw_text(SCR_W/2-text_w(msg[0],3)/2,SCR_H/2-34,msg[0],c0,3);
    for(int i=1;i<3;i++) if(msg[i][0]) draw_text(SCR_W/2-text_w(msg[i],1)/2,SCR_H/2+10+(i-1)*14,msg[i],RGBA(235,235,240,255),1); }
  if(state==0&&G.day==1&&G.last_spot<0&&gtime<17.9f*60){ const char*t="TRIANGLE: DEAL / ENTER CAR"; int w=text_w(t,1); draw_rect(6,4,w+12,16,RGBA(8,10,18,140)); draw_text(12,7,t,RGBA(255,255,255,255),1); }
  if(state==6) draw_opts();
  if(state==5) draw_menu();
  if(state==8) draw_season();
  gfx_mode2d(0);
  gfx_end(); }

void game_debug_scene(void){ scene_start(); }
void game_debug_scene2(void){ scene_play(2); sc_line=2; }   /* the close-up */
/* host test: walk chapter 3 through (0 start, 1 get in the sedan, 2 lose the boys and reach Dutch) */
void game_debug_ch3(int step){
  if(step==0){ freeroam=0; if(story_done<2) story_done=2; ms.act=0; ch3_start(); state=0; }
  else if(step==1&&ms.story){ if(pl.car>=0) cars[pl.car].ai=AI_PARKED; pl.car=ms.tgt; cars[pl.car].ai=AI_PLAYER; pl.p=cars[pl.car].p; }
  else if(step==2&&ms.story&&pl.car>=0){ for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_CHASER) cars[i].used=0; V3 d=dutch_pos(); cars[pl.car].p=d; cars[pl.car].v=0; pl.p=d; }
  int s=ms.story?ms.stage:-1; fprintf(stderr,"ch3 step %d: msg=%.1f %s act=%d stage=%d done=%d chasers=%d sedan=%d hp=%.0f at %.0f,%.0f\n",step,(double)msg_t,msg[0],ms.act,s,story_done,chasers(),ms.tgt>=0&&cars[ms.tgt].used,pl.hp,(double)pl.p.x/2.5,(double)pl.p.z/2.5); }
/* host test: chapter 4 (0 start, 1 report) */
void game_debug_ch4(int step){
  if(step==0){ freeroam=0; if(story_done<3) story_done=3; ms.act=0; ch4_heard=0; ch4_start(); state=0; }
  if(step==2&&ms.act){ ms.stage=2; race_line(4); race_go=1; ms.prog=FEAT_LAPS*6.2831853f; }
  fprintf(stderr,"ch4 step %d: act=%d story=%d stage=%d go=%d line=%d/%d done=%d\n",step,ms.act,ms.story,ms.stage,race_go,rad_i,rad_n,story_done); }
/* host test: chapters 5-7. 50+ch starts; 1 skips the talk; 2 finishes the current stage */
void game_debug_story(int a){
  if(a>=50){ freeroam=0; ms.act=0; story_done=a-51; story_start(a-50); state=0; }
  else if(a==1){ rad_i=rad_n; }
  else if(a==3&&ms.act){ V3 at=ms.stage==1?fire_at:cars[ms.tgt].p; V3 d=v3sub(at,pl.p); pl.yaw=cam_yaw=atan2f(d.x,d.z); fprintf(stderr,"aim: target %.1f,%.1f you %.1f,%.1f dist %.1f hp %.0f\n",at.x,at.z,pl.p.x,pl.p.z,v3len(d),cars[ms.tgt].hp); }
  else if(a==2&&ms.act){
    if(ms.story==5&&ms.stage==1){ pl.car=ms.tgt; cars[pl.car].ai=AI_PLAYER; cars[pl.car].p=v3add(fire_at,v3(60,0,0)); pl.p=cars[pl.car].p; }
    else if(ms.story==5&&ms.stage==2) hunt_hits=4;
    else if(ms.story==6&&ms.stage==1){ if(pl.car>=0) cars[pl.car].p=ms.pt[1]; pl.p=ms.pt[1]; }
    else if(ms.story==7){ race_go=1; ms.prog=10*6.2831853f; for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_RACER) cars[i].t=0; } }
  fprintf(stderr,"story %d: act=%d ch=%d stage=%d line=%d/%d done=%d chasers=%d car=%d %s\n",a,ms.act,ms.story,ms.stage,rad_i,rad_n,story_done,chasers(),pl.car,msg[0]); }
/* host test: hold a weapon */
void game_debug_wpn(int w){ G.wh[w]=1; G.wa[w]=99; cur_w=w; }
