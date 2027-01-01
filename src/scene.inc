/* Story cut scenes (included by game.c).  Chapter 1: Mouse is waiting at Bony's door (lines 101-109).
 * Chapter 2: Bony knocks on Dutch's door (lines 201-211). */
typedef struct { int who, clip, shot; const char *text; } SceneLine;   /* who: 0 the other fellow, 1 Bony */
static const SceneLine SC1[] = {
  {0,CL_IDLE,0,"You're out of mustard. I want you to know I am really fuckin' upset about that."},
  {1,CL_LISTEN,2,"Who the hell are you, and why the fuck are you on my porch?"},
  {0,CL_TALK,1,"Name's Mouse. I work for Mr. Slade. This is your meatloaf, by the way. Holy shit, it's good."},
  {1,CL_LISTEN,2,"My dad's dead. Whatever he owed got buried with him, so get the fuck off my steps."},
  {0,CL_TALK,1,"See, everybody fucks that up. Look here. This hoagie is the debt."},
  {0,CL_BIG,0,"Every day you don't pay, the son of a bitch gets longer."},
  {1,CL_LISTEN,2,"That is not how hoagies fuckin' work."},
  {0,CL_IDLE,3,"It's how this one works. Fifty-five hundred bucks. Thirty days. Don't make me come back hungry."},
  {0,CL_TALK,1,"Also, is there egg in this shit? I'm watching my cholesterol."} };
static const SceneLine SC2[] = {
  {0,CL_IDLE,0,"Fuck off. I don't want any."},
  {1,CL_LISTEN,2,"It's Bony. Bill's kid."},
  {0,CL_TALK,3,"...Son of a bitch. You got taller. I don't care for it."},
  {1,CL_LISTEN,2,"I need a car, Dutch."},
  {0,CL_BIG,1,"You need a job and a goddamn haircut. What you don't need is a race car."},
  {1,CL_LISTEN,2,"I'm gonna beat Slade. I'm gonna beat his ass in front of the whole county."},
  {0,CL_TALK,3,"I'll help on one condition. You never call that wreck an accident. Not one goddamn time."},
  {1,CL_LISTEN,2,"I never have."},
  {0,CL_TALK,1,"Good. Want a sunflower seed?"},
  {1,CL_LISTEN,2,"No."},
  {0,CL_IDLE,3,"Wasn't really offering, dumbass."} };
static int sc_ch = 1;   /* which chapter is playing */
#define SC_LINES (sc_ch==2?SC2:SC1)
#define SC_N (sc_ch==2?(int)(sizeof SC2/sizeof SC2[0]):(int)(sizeof SC1/sizeof SC1[0]))
static int sc_line; static float sc_t, sc_all; static V3 sc_mouse, sc_bony, sc_h; static float sc_side = 1; static Pose sc_prev; static int sc_have;
static float sc_length(int i){ return 1.6f + 0.06f*strlen(SC_LINES[i].text); }
static V3 dutch_pos(void){ return tilev(dutchm[0]+0.5f,dutchm[1]+0.5f); }
static void scene_play(int ch){
  /* find the nearest wall from the front of the house, and stand the two of them there */
  V3 o=ch==2?dutch_pos():house_pos(); float best=1e9f; sc_h=v3(0,0,-1); sc_ch=ch;
  for(int k=0;k<32;k++){ float a=6.2831853f*k/32, dx=sinf(a), dz=cosf(a);
    for(float d=1.0f;d<18.0f&&d<best;d+=0.25f) if(solid_at(o.x+dx*d,o.z+dz*d)){ best=d; sc_h=v3(dx,0,dz); break; } }
  if(best>1e8f) best=6.0f;
  float md=best-2.4f; for(int n=0;n<16&&world_prop_hit(o.x+sc_h.x*md,o.z+sc_h.z*md,sc_h.x,sc_h.z,0.5f,0.5f);n++) md-=0.3f;
  sc_mouse=v3add(o,v3mul(sc_h,md)); sc_bony=v3add(o,v3mul(sc_h,md-1.7f));
  sc_mouse.y=ground_y(sc_mouse.x,sc_mouse.z); sc_bony.y=ground_y(sc_bony.x,sc_bony.z);
  V3 sd=v3(sc_h.z,0,-sc_h.x), m=v3mul(v3add(sc_mouse,sc_bony),0.5f); sc_side=solid_at(m.x+sd.x*3.6f,m.z+sd.z*3.6f)?-1.0f:1.0f;
  pl.car=-1; pl.p=sc_bony; pl.yaw=cam_yaw=atan2f(sc_h.x,sc_h.z);
  state=9; sc_line=0; sc_t=sc_all=0; sc_have=0; msg_t=0; banner_t=0; paused=0; }
static void scene_start(void){ scene_play(1); }
/* scene1.dat holds the last chapter finished */
static int story_done;
static int scene_seen(void){ FILE*f=fopen("scene1.dat","rb"); story_done=0; if(f){ int c=fgetc(f); story_done=c>=2&&c<=7?c:1; fclose(f); } return story_done; }
static void story_reset(void){ story_done=0; remove("scene1.dat"); }
static void scene_end(void){ state=0; if(sc_ch>story_done){ story_done=sc_ch; FILE*f=fopen("scene1.dat","wb"); if(f){ fputc(sc_ch,f); fclose(f); } }
  if(sc_ch==2) say_lines("CHAPTER 2: DUTCH","DUTCH IS IN. NOBODY CALLS IT AN ACCIDENT.",story_done==2?"TALK TO HIM AGAIN FOR CHAPTER 3.":NULL);
  else say_lines("CHAPTER 1: HOME","BONY OWES $5500. 30 DAYS TO MAKE IT.",story_done<2?"GO SEE DUTCH ABOUT A CAR. HE'S ON YOUR MAP.":NULL); }
/* Dutch is waiting once chapter 1 is over, in story mode, when you walk up */
static int dutch_waiting(void){ return !freeroam&&story_done==1; }
static void sc_box(V3 c,V3 ax,V3 ay,V3 az,uint32_t col){   /* a small block: centre and three half-axes */
  V3 p[8]; for(int i=0;i<8;i++) p[i]=v3add(c,v3add(v3mul(ax,i&1?1:-1),v3add(v3mul(ay,i&2?1:-1),v3mul(az,i&4?1:-1))));
  static const unsigned char F[6][4]={{0,1,3,2},{4,6,7,5},{0,4,5,1},{2,3,7,6},{0,2,6,4},{1,5,7,3}}; static const float K[6]={0.75f,0.9f,0.6f,1.05f,0.8f,0.85f};
  Vtx*v=gfx_alloc(36); if(!v) return; int n=0;
  for(int f=0;f<6;f++){ int r=(int)((col&255)*K[f]),g=(int)(((col>>8)&255)*K[f]),b=(int)(((col>>16)&255)*K[f]); uint32_t cc=RGBA(r>255?255:r,g>255?255:g,b>255?255:b,255);
    static const int ix[6]={0,1,2,0,2,3}; for(int k=0;k<6;k++){ V3 q=p[F[f][ix[k]]]; v[n++]=(Vtx){0,0,cc,q.x,q.y,q.z}; } }
  gfx_tex(-1); gfx_tris(v,36); }
#include "props.inc"
/* a modelled thing in someone's hand: rt, up and fw are the holder's own directions, sx stretches it sideways */
static void sc_prop(const PropV*m,int n,V3 c,V3 rt,V3 up,V3 fw,float sx,float s,float k){
  Vtx*v=gfx_alloc(n); if(!v) return;
  for(int i=0;i<n;i++){ float x=m[i].x*sx*s,y=m[i].y*s,z=m[i].z*s; uint32_t col=m[i].col; int r=(int)((col&255)*k),g=(int)(((col>>8)&255)*k),b=(int)(((col>>16)&255)*k);
    v[i]=(Vtx){0,0,RGBA(r>255?255:r,g>255?255:g,b>255?255:b,255),c.x+rt.x*x+up.x*y+fw.x*z,c.y+rt.y*x+up.y*y+fw.y*z,c.z+rt.z*x+up.z*y+fw.z*z}; }
  gfx_tex(-1); gfx_tris(v,n); }
#define PROP_N(a) ((int)(sizeof a/sizeof a[0]))
static void scene_mouse(float amb,float tr,float tg,float tb){
  const SceneLine*l=&SC_LINES[sc_line]; const CineModel*cm=sc_ch==2?&cine_dutch:&cine_mouse; float yaw=atan2f(-sc_h.x,-sc_h.z);
  draw_blob_shadow(sc_mouse,0.8f,0.5f);
  if(!cine_hi){ draw_human(&npc[12],sc_mouse,yaw,0,amb,tr,tg,tb,0); return; }   /* original PSP: the everyday model */
  Pose p; cine_sample(cm,&p,l->clip,sc_all);
  int eating=sc_ch==1&&(sc_line==0||sc_line==8), offering=sc_ch==1?(sc_line==4||sc_line==5):sc_line==8;
  int seeds=sc_ch==2&&(sc_line==0||sc_line==6||sc_line==10);   /* Dutch works on his sunflower seeds */
  if(eating){ V3 h=cine_joint(cm,&p,4); float chew=0.5f+0.5f*sinf(sc_all*3.1f); cine_reach(cm,&p,1,v3(h.x-0.08f,h.y-0.27f+0.04f*chew,h.z+0.30f),1.0f); }
  else if(offering) cine_reach(cm,&p,1,v3(-0.24f,1.24f+0.03f*sinf(sc_all*4.0f),0.58f),0.92f);
  if(seeds){ V3 h=cine_joint(cm,&p,4); float t=fmodf(sc_all,2.6f); if(t<1.1f) cine_reach(cm,&p,1,v3(h.x-0.06f,h.y-0.10f,h.z+0.17f),sinf(t/1.1f*3.14159f)); }
  if(sc_ch==2) cine_level_head(cm,&p,0.7f);
  if(sc_have) cine_blend(&p,&sc_prev,fminf(1.0f,sc_t/0.35f));
  if(sc_t<0.35f){} else { sc_prev=p; sc_have=1; }
  cine_draw(cm,&p,sc_mouse,yaw,amb,tr,tg,tb);
  /* the hoagie, in his right hand */
  V3 h=cine_joint(cm,&p,10), e=cine_joint(cm,&p,9), d=v3norm(v3sub(h,e)); h=v3add(h,v3mul(d,0.09f));
  float s=sinf(yaw), c=cosf(yaw); V3 w=v3(sc_mouse.x+h.x*c+h.z*s,sc_mouse.y+h.y,sc_mouse.z-h.x*s+h.z*c), rt=v3(c,0,-s), fw=v3(s,0,c), up=v3(0,1,0);
  float lit=amb+0.3f;
  if(sc_ch==2){ if(sc_line==8) sc_prop(seedbox_v,PROP_N(seedbox_v),v3add(w,v3mul(up,0.03f)),rt,up,fw,1,1.35f,lit); return; }   /* the seed box, held out */
  sc_prop(hoagie_v,PROP_N(hoagie_v),v3add(w,v3mul(up,0.02f)),rt,up,fw,sc_line>=5?1.55f:1.0f,1.25f,lit); }   /* it gets longer */
static void scene_bony(float amb,float tr,float tg,float tb){
  float yaw=atan2f(sc_h.x,sc_h.z);
  draw_blob_shadow(sc_bony,0.65f,0.5f);
  if(!cine_hi){ draw_human(&bony,sc_bony,yaw,0,amb,tr,tg,tb,0); return; }
  Pose p; const SceneLine*l=&SC_LINES[sc_line]; cine_sample(&cine_bony,&p,l->who?CL_TALK:CL_IDLE,sc_all+1.3f);
  cine_level_head(&cine_bony,&p,0.85f); cine_draw(&cine_bony,&p,sc_bony,yaw,amb,tr,tg,tb); }
static void scene_subtitle(const SceneLine*l){
  const char*who=l->who?"BONY":sc_ch==2?"DUTCH":"MOUSE"; draw_text(16,SCR_H-44,who,l->who?RGBA(120,190,255,255):RGBA(255,190,90,255),1);
  char ln[72]; const char*s=l->text; int y=SCR_H-30;
  while(*s&&y<SCR_H-2){ int n=(int)strlen(s); if(n>64){ n=64; while(n>0&&s[n]!=' ') n--; if(!n) n=64; } memcpy(ln,s,n); ln[n]=0; draw_text(16,y,ln,RGBA(255,255,255,255),1); y+=14; s+=n; while(*s==' ') s++; } }
static void scene_frame(const Pad*p,float dt){
  if(dt>0.1f) dt=0.1f; sc_t+=dt; sc_all+=dt; sfx_engine(0); sfx_siren(0); audio_mode(MUS_WALK); update_daylight();
  if(p->pressed&B_START){ scene_end(); }
  else if((p->pressed&B_CROSS&&sc_t>0.25f)||sc_t>sc_length(sc_line)){ if(sc_line+1>=SC_N) scene_end(); else { sc_line++; sc_t=0; } }
  const SceneLine*l=&SC_LINES[sc_line]; float gh=sc_ch==2?-0.16f:0;   /* Dutch stands a head shorter than Mouse */
  V3 sd=v3mul(v3(sc_h.z,0,-sc_h.x),sc_side), m=v3mul(v3add(sc_mouse,sc_bony),0.5f), eye, at; float fov=0.75f, drift=fminf(sc_t,5.0f)*0.025f;
  switch(l->shot){
    case 0: eye=v3add(m,v3add(v3mul(sd,3.5f-drift),v3(-sc_h.x*1.2f,1.55f,-sc_h.z*1.2f))); at=v3add(m,v3(0,1.15f,0)); fov=0.8f; break;
    case 1: eye=v3add(sc_bony,v3add(v3mul(sd,0.85f),v3(-sc_h.x*(0.95f-drift),1.85f,-sc_h.z*(0.95f-drift)))); at=v3add(sc_mouse,v3(0,1.45f+gh,0)); fov=0.72f; break;
    case 2: eye=v3add(sc_mouse,v3add(v3mul(sd,1.0f),v3(sc_h.x*(0.45f-drift),1.80f+gh,sc_h.z*(0.45f-drift)))); at=v3add(sc_bony,v3(0,1.50f,0)); fov=0.52f; break;
    default: eye=v3add(sc_mouse,v3add(v3mul(sd,0.45f),v3(-sc_h.x*(1.35f-drift),1.72f+gh,-sc_h.z*(1.35f-drift)))); at=v3add(sc_mouse,v3(0,1.68f+gh,0)); fov=0.62f; break; }
  uint32_t top,hor; sky_color(&top,&hor); gfx_begin(hor);
  float P[16],V[16],I[16]; mat_persp(P,fov,(float)SCR_W/SCR_H,0.25f,600); mat_lookat(V,eye,at,v3(0,1,0)); cam_r[0]=V[0];cam_r[1]=V[4];cam_r[2]=V[8]; cam_u[0]=V[1];cam_u[1]=V[5];cam_u[2]=V[9];
  gfx_set_cam(P,V); mat_id(I); gfx_model(I); float fog_n,fog_f; world_fog_range(&fog_n,&fog_f); gfx_fog(fog_n,fog_f,hor);
  V3 fw=v3norm(v3(at.x-eye.x,0,at.z-eye.z)); static float tm; tm+=dt; world_draw(eye,fw,tm); gfx_model(I);
  float tr=0.62f+0.5f*daylight,tg=0.58f+0.46f*daylight,tb=0.72f+0.28f*daylight; if(tr>1.05f)tr=1.05f; if(tg>1.02f)tg=1.02f; if(tb>1.0f)tb=1.0f; float amb=0.5f+0.4f*daylight;
  scene_bony(amb,tr,tg,tb);
  scene_mouse(amb,tr,tg,tb);
  gfx_fog(0,0,0); gfx_mode2d(1);
  float slide=fminf(1.0f,sc_all*2.5f);
  draw_rect(0,0,SCR_W,22*slide,RGBA(0,0,0,255)); draw_rect(0,SCR_H-50*slide,SCR_W,50*slide,RGBA(0,0,0,255));
  if(slide>=1){ scene_subtitle(&SC_LINES[sc_line]); draw_text(SCR_W-text_w("X NEXT   START SKIP",1)-10,6,"X NEXT   START SKIP",RGBA(150,150,165,255),1); }
  gfx_mode2d(0); gfx_end(); }
