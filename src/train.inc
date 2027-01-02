/* A freight train on the main line, which crosses the whole map. The route is stitched from the map's rail
   pieces at start up; the train runs it end to end, waits out of sight past the edge, then comes back. */
#define TR_PTS 320
#define TR_CARS 10
#define TR_GAP 17.6f     /* coupler to coupler */
#define TR_HALF 8.4f
#define TR_WIDE 1.55f
#define TR_SPEED 14.0f
#define TR_STEP 6.0f
#define TR_H 1100
static float tr_h[TR_H]; static int tr_nh;   /* rail-top height every few metres */
static float tr_x[TR_PTS],tr_z[TR_PTS],tr_s[TR_PTS]; static int tr_n;
static float tr_head,tr_wait,tr_horn; static int tr_dir=1,tr_hurt;
static Mesh tr_mesh[4],tr_deck,tr_pier;   /* diesel, box car, tank car, hopper; a length of trestle and one pier */
static const uint8_t tr_kind[TR_CARS]={0,0,1,2,2,3,3,1,3,1};

static void tr_end(int line,int last,float*x,float*z){ const VLine*l=&vline[line]; int i=l->v+(last?l->n-1:0); *x=vline_xy[i*2]*MAP_U; *z=vline_xy[i*2+1]*MAP_U; }
static void tr_add(float x,float z){ if(tr_n>=TR_PTS) return; if(x<1.0f||z<1.0f||x>MAP_W*TS-1.0f||z>MAP_H*TS-1.0f) return;   /* track past the map is squashed onto its edge: leave it off */ if(tr_n){ float d=hypotf(x-tr_x[tr_n-1],z-tr_z[tr_n-1]); if(d<0.5f) return; tr_s[tr_n]=tr_s[tr_n-1]+d; } else tr_s[0]=0; tr_x[tr_n]=x; tr_z[tr_n]=z; tr_n++; }
static void tr_route(void){
  static uint8_t used[N_LINES]; memset(used,0,sizeof used); tr_n=0;
  int line=-1,rev=0; float best=1e9f,bx=1e9f;   /* start at the main line's north end (the branch runs off along the map edge) */
  for(int i=0;i<N_LINES;i++) if(vline[i].kind==4) for(int e=0;e<2;e++){ float x,z; tr_end(i,e,&x,&z); if(z<best-1.0f||(z<best+1.0f&&x<bx)){ best=fminf(best,z); bx=x; line=i; rev=e; } }
  while(line>=0){ used[line]=1; const VLine*l=&vline[line];
    for(int k=0;k<l->n;k++){ int i=l->v+(rev?l->n-1-k:k); tr_add(vline_xy[i*2]*MAP_U,vline_xy[i*2+1]*MAP_U); }
    if(tr_n<2) break;
    float ex=tr_x[tr_n-1],ez=tr_z[tr_n-1],hx=ex-tr_x[tr_n-2],hz=ez-tr_z[tr_n-2],hl=hypotf(hx,hz); hx/=hl; hz/=hl;
    line=-1; float straight=0.5f;   /* carry on along whichever piece bends least; never double back */
    for(int i=0;i<N_LINES;i++) if(!used[i]&&vline[i].kind==4) for(int e=0;e<2;e++){ float x,z,qx,qz; tr_end(i,e,&x,&z); if(hypotf(x-ex,z-ez)>7.0f) continue;
      const VLine*m=&vline[i]; int j=m->v+(e?m->n-2:1); qx=vline_xy[j*2]*MAP_U-x; qz=vline_xy[j*2+1]*MAP_U-z; float q=hypotf(qx,qz); if(q<0.01f) continue;
      float c=(qx*hx+qz*hz)/q; if(c>straight){ straight=c; line=i; rev=e; } } }
}
/* the point s metres along the route; past either end it runs straight on, off the map */
static void tr_at(float s,float*x,float*z){ int lo=0,hi=tr_n-1; while(hi-lo>1){ int m=(lo+hi)/2; if(tr_s[m]<=s) lo=m; else hi=m; } float t=(s-tr_s[lo])/(tr_s[hi]-tr_s[lo]); *x=tr_x[lo]+(tr_x[hi]-tr_x[lo])*t; *z=tr_z[lo]+(tr_z[hi]-tr_z[lo])*t; }
/* The ground under the line, with valleys filled in to a steady grade: where that leaves a gap, a trestle is drawn. */
static void tr_profile(void){
  tr_nh=(int)(tr_s[tr_n-1]/TR_STEP)+2; if(tr_nh>TR_H) tr_nh=TR_H;
  for(int i=0;i<tr_nh;i++){ float x,z; tr_at(i*TR_STEP,&x,&z); tr_h[i]=surf_y(x,z,-1.0e9f); }
  for(int i=1;i<tr_nh;i++) tr_h[i]=fmaxf(tr_h[i],tr_h[i-1]-0.03f*TR_STEP);
  for(int i=tr_nh-2;i>=0;i--) tr_h[i]=fmaxf(tr_h[i],tr_h[i+1]-0.03f*TR_STEP); }
/* The trestle: every length of line carried clear of the ground, worked out once. The world asks about it to
   stand people and cars on it, so the test has to be cheap for anywhere else on the map. */
#define TR_BR 180
#define TR_DECK 4.4f     /* half width: room to drive past a standing train's side */
typedef struct { float x,z,ux,uz,h0,h1,gap; } TrSeg;
static TrSeg tr_br[TR_BR]; static int tr_nbr; static float tr_box_[4];
int rail_deck(float x,float z,float*h,float*off){
  if(x<tr_box_[0]||z<tr_box_[1]||x>tr_box_[2]||z>tr_box_[3]) return 0;
  for(int i=0;i<tr_nbr;i++){ const TrSeg*b=&tr_br[i]; float dx=x-b->x,dz=z-b->z; if(fabsf(dx)>8.0f||fabsf(dz)>8.0f) continue;
    float al=dx*b->ux+dz*b->uz,ac=fabsf(dx*b->uz-dz*b->ux); if(fabsf(al)>TR_STEP*0.5f+0.15f||ac>TR_DECK) continue;
    *h=b->h0+(b->h1-b->h0)*(al/TR_STEP+0.5f)+0.12f; *off=ac; return 1; }
  return 0; }
int rail_lifted(float x,float z){ float h,off; if(!rail_deck(x,z,&h,&off)||off>1.6f) return 0; return h-surf_y(x,z,-1.0e9f)>0.6f; }
static void tr_mark(void){ tr_nbr=0; tr_box_[0]=tr_box_[1]=1e9f; tr_box_[2]=tr_box_[3]=-1e9f;
  for(int i=0;i+1<tr_nh&&tr_nbr<TR_BR;i++){ float s=(i+0.5f)*TR_STEP,x,z,x2,z2; tr_at(s,&x,&z); float gap=(tr_h[i]+tr_h[i+1])*0.5f-surf_y(x,z,-1.0e9f); if(gap<0.3f) continue;
    tr_at(s+2.0f,&x2,&z2); float ux=x2-x,uz=z2-z,l=hypotf(ux,uz)+1e-6f; TrSeg*b=&tr_br[tr_nbr++]; *b=(TrSeg){x,z,ux/l,uz/l,tr_h[i],tr_h[i+1],gap};
    tr_box_[0]=fminf(tr_box_[0],x-8); tr_box_[1]=fminf(tr_box_[1],z-8); tr_box_[2]=fmaxf(tr_box_[2],x+8); tr_box_[3]=fmaxf(tr_box_[3],z+8); } }
static float tr_height(float s){ float t=s/TR_STEP; if(t<0)t=0; int i=(int)t; if(i>tr_nh-2){ i=tr_nh-2; t=tr_nh-1; } t-=i; return tr_h[i]+(tr_h[i+1]-tr_h[i])*t; }
/* car k: centre (on the rail), heading and pitch. Returns 0 while that car is past the edge of the line. */
static int tr_car(int k,V3*p,float*yaw,float*pitch){
  float s=tr_head-tr_dir*(k*TR_GAP+TR_HALF); if(tr_wait>0||s<0||s>tr_s[tr_n-1]) return 0;
  float ax,az,bx,bz; tr_at(s+tr_dir*5.5f,&ax,&az); tr_at(s-tr_dir*5.5f,&bx,&bz);
  float ay=tr_height(s+tr_dir*5.5f),by=tr_height(s-tr_dir*5.5f);
  *p=v3((ax+bx)*0.5f,(ay+by)*0.5f+0.12f,(az+bz)*0.5f); *yaw=atan2f(ax-bx,az-bz); *pitch=atan2f(by-ay,11.0f); return 1; }

static void tr_box(Mesh*m,V3 c,V3 s,uint32_t col){ c.y-=s.y*0.5f; m_box(m,c,s,col); }   /* placed by its middle */
static void tr_wheels(Mesh*m){ uint32_t dk=RGBA(30,30,34,255),st=RGBA(96,92,88,255);
  for(int e=-1;e<=1;e+=2){ tr_box(m,v3(0,0.62f,e*5.5f),v3(1.2f,0.3f,2.9f),dk);
    for(int a=-1;a<=1;a+=2) for(int sx=-1;sx<=1;sx+=2) m_tube(m,v3(sx*0.66f,0.46f,e*5.5f+a*0.85f),v3(sx*0.82f,0.46f,e*5.5f+a*0.85f),0.46f,0.46f,st,8,1.0f);
    tr_box(m,v3(0,0.95f,e*8.55f),v3(0.35f,0.25f,0.7f),dk); } }
static void tr_build(void){
  uint32_t black=RGBA(24,24,28,255),white=RGBA(222,222,226,255),glass=RGBA(90,130,160,255),yellow=RGBA(236,186,40,255),rust=RGBA(128,58,40,255),rust2=RGBA(96,44,32,255),grey=RGBA(108,112,120,255),grey2=RGBA(76,80,88,255);
  mdl_detail=1;
  Mesh*m=&tr_mesh[0];   /* diesel, cab at +z */
  tr_wheels(m); tr_box(m,v3(0,1.25f,0),v3(3.0f,0.35f,16.8f),black);
  tr_box(m,v3(0,2.65f,-2.0f),v3(2.1f,2.45f,11.6f),black); tr_box(m,v3(0,3.95f,-4.5f),v3(1.5f,0.2f,3.4f),grey2);
  tr_box(m,v3(0,3.0f,5.2f),v3(3.0f,3.1f,2.7f),black); tr_box(m,v3(0,3.75f,5.25f),v3(3.06f,0.85f,2.2f),glass); tr_box(m,v3(0,3.75f,6.57f),v3(2.5f,0.8f,0.05f),glass);
  tr_box(m,v3(0,2.15f,7.5f),v3(2.4f,1.45f,1.6f),black); tr_box(m,v3(0,2.2f,8.32f),v3(2.4f,0.9f,0.05f),white); tr_box(m,v3(0,2.95f,8.33f),v3(0.5f,0.22f,0.05f),RGBA(255,244,190,255));
  for(int sx=-1;sx<=1;sx+=2){ tr_box(m,v3(sx*1.07f,2.2f,-2.0f),v3(0.06f,0.3f,11.6f),white); tr_box(m,v3(sx*1.45f,2.35f,-1.0f),v3(0.06f,0.07f,14.0f),yellow);
    for(int i=0;i<6;i++) tr_box(m,v3(sx*1.45f,1.85f,-8.0f+i*2.8f),v3(0.06f,1.0f,0.06f),yellow); }
  m=&tr_mesh[1];   /* box car */
  tr_wheels(m); tr_box(m,v3(0,1.25f,0),v3(2.8f,0.3f,16.6f),black);
  tr_box(m,v3(0,2.95f,0),v3(3.0f,3.1f,16.2f),rust); tr_box(m,v3(0,4.56f,0),v3(2.7f,0.14f,16.3f),rust2);
  for(int sx=-1;sx<=1;sx+=2){ tr_box(m,v3(sx*1.53f,2.9f,0),v3(0.07f,2.8f,3.4f),rust2); for(int i=-3;i<=3;i++) if(i<-1||i>1) tr_box(m,v3(sx*1.52f,2.95f,i*2.4f),v3(0.06f,3.0f,0.14f),rust2); }
  m=&tr_mesh[2];   /* tank car */
  tr_wheels(m); tr_box(m,v3(0,1.25f,0),v3(2.4f,0.3f,16.6f),black);
  m_tube(m,v3(0,2.8f,-7.6f),v3(0,2.8f,7.6f),1.42f,1.42f,black,14,1.0f); tr_box(m,v3(0,4.3f,0),v3(1.1f,0.4f,1.4f),grey2);
  for(int e=-1;e<=1;e+=2) m_tube(m,v3(0,2.8f,e*3.4f),v3(0,2.8f,e*3.4f+0.22f),1.46f,1.46f,white,14,1.0f);
  m=&tr_mesh[3];   /* coal hopper */
  tr_wheels(m); tr_box(m,v3(0,1.25f,0),v3(2.6f,0.3f,16.6f),black);
  tr_box(m,v3(0,3.05f,0),v3(3.0f,2.2f,15.8f),grey); tr_box(m,v3(0,4.22f,0),v3(2.7f,0.16f,15.4f),black); tr_box(m,v3(0,1.7f,0),v3(2.2f,0.7f,6.0f),grey2);
  for(int sx=-1;sx<=1;sx+=2) for(int i=-3;i<=3;i++) tr_box(m,v3(sx*1.53f,3.05f,i*2.45f),v3(0.07f,2.2f,0.16f),grey2);
  tr_box(&tr_deck,v3(0,-0.4f,0),v3(TR_DECK*2,0.55f,TR_STEP+0.3f),RGBA(104,96,88,255));
  for(int sx=-1;sx<=1;sx+=2){ tr_box(&tr_deck,v3(sx*0.72f,-0.06f,0),v3(0.14f,0.14f,TR_STEP+0.3f),RGBA(172,176,182,255));
    tr_box(&tr_deck,v3(sx*(TR_DECK-0.15f),0.95f,0),v3(0.14f,0.14f,TR_STEP+0.3f),RGBA(126,130,136,255)); tr_box(&tr_deck,v3(sx*(TR_DECK-0.15f),0.45f,0),v3(0.12f,0.95f,0.14f),RGBA(96,100,108,255)); }
  for(int i=-2;i<=2;i++) tr_box(&tr_deck,v3(0,-0.11f,i*1.2f),v3(2.4f,0.06f,0.32f),RGBA(84,60,42,255));
  m_box(&tr_pier,v3(0,0,0),v3(5.4f,1.0f,0.9f),RGBA(132,128,120,255));   /* one metre tall, stretched to fit */
  mesh_trim(&tr_deck); mesh_trim(&tr_pier);
  for(int i=0;i<4;i++) mesh_trim(&tr_mesh[i]); }

static void train_init(void){
  tr_route(); if(tr_n<2) return; tr_profile(); tr_mark(); tr_build();
  /* first pass is due by the train station shortly after the game starts */
  float sx=(spotm[4][0]+0.5f)*TS,sz=(spotm[4][1]+0.5f)*TS,best=1e18f,at=0; for(int i=0;i<tr_n;i++){ float d=(tr_x[i]-sx)*(tr_x[i]-sx)+(tr_z[i]-sz)*(tr_z[i]-sz); if(d<best){ best=d; at=tr_s[i]; } }
  tr_head=at>300?at-300:0; tr_dir=1; tr_wait=0; }

/* Is (x,z) within the train, allowing pad metres round it? side: metres off the centre line, +1 is the car's left. */
static struct { V3 p; float fx,fz; uint8_t on; } tr_now[TR_CARS]; static float tr_near[4];
static void tr_place(void){ tr_near[0]=tr_near[1]=1e9f; tr_near[2]=tr_near[3]=-1e9f;
  for(int k=0;k<TR_CARS;k++){ V3 p; float yaw,pitch; tr_now[k].on=tr_car(k,&p,&yaw,&pitch); if(!tr_now[k].on) continue; tr_now[k].p=p; tr_now[k].fx=sinf(yaw); tr_now[k].fz=cosf(yaw);
    tr_near[0]=fminf(tr_near[0],p.x-16); tr_near[1]=fminf(tr_near[1],p.z-16); tr_near[2]=fmaxf(tr_near[2],p.x+16); tr_near[3]=fmaxf(tr_near[3],p.z+16); } }
static int tr_hit(V3 q,float pad,float*side,float*rx,float*rz){
  if(q.x<tr_near[0]||q.z<tr_near[1]||q.x>tr_near[2]||q.z>tr_near[3]) return 0;
  for(int k=0;k<TR_CARS;k++){ if(!tr_now[k].on) continue; V3 p=tr_now[k].p; float dx=q.x-p.x,dz=q.z-p.z; if(fabsf(dx)>16||fabsf(dz)>16) continue;
    if(fabsf(q.y-p.y)>3.5f) continue;   /* on a bridge over the line */
    float fx=tr_now[k].fx,fz=tr_now[k].fz,al=dx*fx+dz*fz,ac=dx*fz-dz*fx;
    if(fabsf(al)<TR_GAP*0.5f+pad&&fabsf(ac)<TR_WIDE+pad){ *side=ac; *rx=fz; *rz=-fx; return 1; } }
  return 0; }
/* drivers wait at a crossing rather than drive into the side of it */
static int train_blocks(const Car*c){ float side,rx,rz; V3 q=c->p; q.x+=sinf(c->yaw)*7.0f; q.z+=cosf(c->yaw)*7.0f; return tr_n>1&&tr_hit(q,2.5f,&side,&rx,&rz)&&!tr_hit(c->p,0.5f,&side,&rx,&rz); }
static void tr_shove(V3*p,float side,float rx,float rz,float r){ float push=(TR_WIDE+r-fabsf(side))*(side<0?-1:1); p->x+=rx*push; p->z+=rz*push; }

static void train_update(float dt){
  if(tr_n<2||dt<=0) return;
  float len=tr_s[tr_n-1],tail=TR_CARS*TR_GAP;
  if(tr_wait>0){ tr_near[2]=-1e9f; tr_wait-=dt; if(tr_wait<=0){ tr_dir=-tr_dir; tr_head=tr_dir>0?0:len; } return; }
  tr_head+=tr_dir*TR_SPEED*dt; if(tr_dir>0?tr_head-tail>len:tr_head+tail<0){ tr_wait=25.0f; return; }
  tr_place();
  float side,rx,rz; if(tr_hurt>0) tr_hurt--;
  if(tr_head>0&&tr_head<len){ float hx,hz; tr_at(tr_head,&hx,&hz); float d=hypotf(hx-pl.p.x,hz-pl.p.z); tr_horn-=dt; if(d<170&&tr_horn<=0){ sfx_play(SFX_TRAINHORN,fmaxf(0.15f,1.0f-d/185.0f)); tr_horn=7.0f; } }
  if(pl.car<0&&!pl.dead&&tr_hit(pl.p,0.35f,&side,&rx,&rz)){ tr_shove(&pl.p,side,rx,rz,0.4f); if(!tr_hurt){ pl.hp-=35; shake=0.5f; sfx_play(SFX_CRASH,1.0f); say("HIT BY THE TRAIN!"); tr_hurt=45; } }
  for(int i=0;i<N_CARS;i++){ Car*c=&cars[i]; if(!c->used||!tr_hit(c->p,1.1f,&side,&rx,&rz)) continue;
    tr_shove(&c->p,side,rx,rz,1.15f); float v=fabsf(c->v); c->v*=0.2f;
    if(i==pl.car){ pl.p=c->p; if(!tr_hurt){ c->hp-=20+v; pl.hp-=10; shake=0.5f; sfx_play(SFX_CRASH,1.0f); say("HIT BY THE TRAIN!"); tr_hurt=45; } } }
  for(int i=0;i<N_PEDS;i++){ Ped*p=&peds[i]; if(!p->used||p->down>0||!tr_hit(p->p,0.3f,&side,&rx,&rz)) continue; tr_shove(&p->p,side,rx,rz,0.4f); p->down=8; p->hp=0; } }

static void trestle_draw(V3 eye,V3 fw,float amb,float r,float g,float b){
  if(eye.x<tr_box_[0]-150||eye.z<tr_box_[1]-150||eye.x>tr_box_[2]+150||eye.z>tr_box_[3]+150) return;
  for(int i=0;i<tr_nbr;i++){ const TrSeg*q=&tr_br[i]; float dx=q->x-eye.x,dz=q->z-eye.z; if(q->gap<0.5f||dx*dx+dz*dz>150.0f*150.0f||!in_view(dx,dz,fw,6)) continue;
    float y=(q->h0+q->h1)*0.5f,T[16],R_[16],X[16],M[16]; mat_trans(T,q->x,y+0.12f,q->z); mat_roty(R_,atan2f(q->ux,q->uz)); mat_rotx(X,atan2f(q->h0-q->h1,TR_STEP)); mat_mul(M,T,R_); mat_mul(M,M,X); mesh_draw(&tr_deck,M,amb,r,g,b);
    if(i%3==0&&q->gap>1.2f){ mat_trans(T,q->x,y-q->gap-0.3f,q->z); mat_mul(M,T,R_); float tall=q->gap-0.2f; M[4]*=tall; M[5]*=tall; M[6]*=tall; mesh_draw(&tr_pier,M,amb,r,g,b); } } }
static void train_draw(V3 eye,V3 fw,float amb,float r,float g,float b){
  if(tr_n<2) return;
  trestle_draw(eye,fw,amb,r,g,b);
  if(tr_wait>0) return;
  for(int k=0;k<TR_CARS;k++){ float s=tr_head-tr_dir*(k*TR_GAP+TR_HALF); if(s<0||s>tr_s[tr_n-1]) continue;
    float cx,cz; tr_at(s,&cx,&cz); float dx=cx-eye.x,dz=cz-eye.z; if(dx*dx+dz*dz>150.0f*150.0f||!in_view(dx,dz,fw,12)) continue;
    V3 p; float yaw,pitch; if(!tr_car(k,&p,&yaw,&pitch)) continue;
    /* the second diesel is turned round, as pairs usually run */
    if(k==1){ yaw+=3.14159f; pitch=-pitch; }
    float T[16],R_[16],X[16],M[16]; mat_trans(T,p.x,p.y,p.z); mat_roty(R_,yaw); mat_rotx(X,pitch); mat_mul(M,T,R_); mat_mul(M,M,X); mesh_draw(&tr_mesh[tr_kind[k]],M,amb,r,g,b); } }

void game_debug_train(float back,float off){   /* stand beside the line, off metres out and back metres behind the engine */
  if(tr_wait>0||tr_head<200||tr_head>tr_s[tr_n-1]-50){ tr_wait=0; tr_dir=1; tr_head=600; }
  float x,z,x2,z2; tr_at(tr_head-tr_dir*back,&x,&z); tr_at(tr_head-tr_dir*(back-2),&x2,&z2); float fx=x2-x,fz=z2-z,l=hypotf(fx,fz); fx/=l; fz/=l;
  float px=x+fz*off,pz=z-fx*off; game_debug_teleport(px/TS,pz/TS,atan2f(x-px,z-pz));
  fprintf(stderr,"TRAIN pts %d len %.0f head %.0f at tile %.1f %.1f\n",tr_n,tr_s[tr_n-1],tr_head,x/TS,z/TS); }
