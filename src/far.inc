/* The far town: a plain, untextured copy of every square - land, streets and buildings as solid shapes.
   It is tiny and quick to make, so it stands in wherever the full square is not loaded yet, and carries on out
   past the full detail, so the town never has holes in it or ends at a line.  Big-memory machines only. */
#define FAR_VIEW 430.0f
#define FAR_CAP (6*1024*1024)
#define FAR_TMP 9000
typedef struct { Vtx*buf; int ng,nr,nb,used; short tk; } Far;    /* ground, road, building vertex counts */
static Far farm[NCH][NCH]; static long far_bytes; static Vtx far_tmp[FAR_TMP]; static int far_n;
static int full_here[NCH][NCH];          /* the frame the full square was last drawn */
static uint32_t far_col(uint32_t c,float k){ return lit(c&255,(c>>8)&255,(c>>16)&255,k); }
static void far_tri(V3 a,V3 b,V3 c,uint32_t col){ if(far_n+3>FAR_TMP) return;
  far_tmp[far_n++]=(Vtx){0,0,col,a.x,a.y,a.z}; far_tmp[far_n++]=(Vtx){0,0,col,b.x,b.y,b.z}; far_tmp[far_n++]=(Vtx){0,0,col,c.x,c.y,c.z}; }
static void far_quad(V3 a,V3 b,V3 c,V3 d,uint32_t col){ far_tri(a,b,c,col); far_tri(a,c,d,col); }
static void far_build(int cx,int cz,int tk){
  Far*f=&farm[cz][cx]; float x0=cx*CH,z0=cz*CH; far_n=0;
  { const int gn=8; const float gs=CH/gn; float h[9][9];
    for(int j=0;j<=gn;j++)for(int i=0;i<=gn;i++) h[j][i]=gnd0(x0+i*gs,z0+j*gs)-0.05f;
    for(int j=0;j<gn;j++)for(int i=0;i<gn;i++){ float x=x0+i*gs,z=z0+j*gs; int u=(int)((x+gs*0.5f)/5.0f),v=(int)((z+gs*0.5f)/5.0f), paved=cover_paved[(v*COVER_N+u)/8]>>(u&7)&1;
      uint32_t col=far_col(avg_ground[paved?0:2],(paved?0.97f:0.9f)+(hash2(cx*8+i,cz*8+j)%8)*0.01f);
      far_quad(v3(x,h[j][i],z),v3(x+gs,h[j][i+1],z),v3(x+gs,h[j+1][i+1],z+gs),v3(x,h[j+1][i],z+gs),col); } }
  int ng=far_n;
  for(int k=ch_piece[cz][cx];k>=0;k=pc[k].next){ const Piece*p=&pc[k]; const VLine*l=&vline[p->line]; float w=l->w_dm*0.05f;
    float dx=p->bx-p->ax,dz=p->bz-p->az,len=sqrtf(dx*dx+dz*dz); if(len<0.3f) continue; dx/=len; dz/=len;
    uint32_t col=l->kind==3?far_col(avg_ground[3],1.0f):l->kind==4?lit(110,96,86,1):l->kind==2?far_col(avg_ground[4],1.0f):far_col(avg_ground[0],1.0f);
    if(l->kind==4) w=1.5f;
    float ref=0; int up=l->kind!=3&&l->kind!=4&&on_deck(p->ax,p->az,p->bx,p->bz,&ref);
    float ya=(up?surf_y(p->ax,p->az,ref):gnd0(p->ax,p->az))+0.25f,yb=(up?surf_y(p->bx,p->bz,ref):gnd0(p->bx,p->bz))+0.25f;
    float ax=p->ax-dx*1.0f,az=p->az-dz*1.0f,bx=p->bx+dx*1.0f,bz=p->bz+dz*1.0f;     /* overlap the next piece */
    if(l->kind==0){ float s=w+2.4f; far_quad(v3(ax-dz*s,ya-0.1f,az+dx*s),v3(bx-dz*s,yb-0.1f,bz+dx*s),v3(bx+dz*s,yb-0.1f,bz-dx*s),v3(ax+dz*s,ya-0.1f,az-dx*s),far_col(avg_ground[1],0.95f)); }
    far_quad(v3(ax-dz*w,ya,az+dx*w),v3(bx-dz*w,yb,bz+dx*w),v3(bx+dz*w,yb,bz-dx*w),v3(ax+dz*w,ya,az-dx*w),col); }
  int nr=far_n-ng;
  for(int b=ch_bld[cz][cx];b>=0;b=bld_next[b]){ const VBld*vb=&vbld[b];
    float ar=0; V3 o=bpt(vb,0); for(int i=1;i+1<vb->nv;i++){ V3 p=v3sub(bpt(vb,i),o),q=v3sub(bpt(vb,i+1),o); ar+=p.x*q.z-q.x*p.z; }
    if(fabsf(ar)<60.0f) continue;                                       /* sheds are not worth it from here */
    float lo,base=floor_level(vb,&lo); float H=vb->floors*(vb->kind==1?3.6f:3.1f); if(bld_eave[b]) H=bld_eave[b]*0.1f;
    float top=base+H,bot=lo-0.2f;
    uint32_t wall=avg_fac[vb->style%18],roof=RGBA(vb->roof&255,(vb->roof>>8)&255,(vb->roof>>16)&255,255);
    for(int i=0;i<vb->nv;i++){ V3 p=bpt(vb,i),q=bpt(vb,(i+1)%vb->nv); float ex=q.x-p.x,ez=q.z-p.z,l=sqrtf(ex*ex+ez*ez); if(l<0.8f) continue;
      float shade=0.78f+0.22f*fabsf(ex*0.8f+ez*0.6f)/l;
      far_quad(v3(p.x,bot,p.z),v3(q.x,bot,q.z),v3(q.x,top,q.z),v3(p.x,top,p.z),far_col(wall,shade)); }
    float rise=bld_eave[b]?bld_rise[b]*0.1f:(vb->kind==1?0.0f:2.0f);
    if(rise>0.3f&&vb->nv<=8){ V3 m=v3(0,0,0); for(int i=0;i<vb->nv;i++) m=v3add(m,bpt(vb,i)); m=v3mul(m,1.0f/vb->nv); m.y=top+rise;      /* a pointed roof reads as a house from far off */
      for(int i=0;i<vb->nv;i++){ V3 p=bpt(vb,i),q=bpt(vb,(i+1)%vb->nv); float ex=q.x-p.x,ez=q.z-p.z,l=sqrtf(ex*ex+ez*ez)+1e-4f; p.y=q.y=top; far_tri(p,q,m,far_col(roof,0.8f+0.2f*fabsf(ex*0.8f+ez*0.6f)/l)); } }
    else for(int t=0;t<vb->nt;t++){ V3 a=bpt(vb,vbld_tri[(vb->t+t)*3]),m=bpt(vb,vbld_tri[(vb->t+t)*3+1]),c=bpt(vb,vbld_tri[(vb->t+t)*3+2]); a.y=m.y=c.y=top;
      far_tri(a,m,c,far_col(roof,0.92f)); } }
  Vtx*nv=malloc(far_n*sizeof(Vtx)); if(!nv) return;
  for(int i=0;i<far_n;i++){ Vtx t=far_tmp[i]; t.x-=x0; t.z-=z0; nv[i]=t; }
  if(f->buf){ far_bytes-=(long)(f->ng+f->nr+f->nb)*sizeof(Vtx); free(f->buf); } else f->used=frame_no;
  f->buf=nv; f->ng=ng; f->nr=nr; f->nb=far_n-ng-nr; f->tk=tk; far_bytes+=(long)far_n*sizeof(Vtx); gfx_static_ready(nv,far_n); }
static void far_free(int cx,int cz){ Far*f=&farm[cz][cx]; if(!f->buf) return; far_bytes-=(long)(f->ng+f->nr+f->nb)*sizeof(Vtx); free(f->buf); f->buf=NULL; }
/* draw the plain copy of every square in front of the camera that has no full one this frame */
#ifdef HOSTDBG
int far_only;
#endif
static void far_draw(V3 eye,V3 fwd,int tk){
  if(!cine_hi) return;
  static short li[256],lj[256]; static float ld[256]; int n=0;
  int ex=(int)(eye.x/CH),ez=(int)(eye.z/CH),R=(int)(FAR_VIEW/CH)+1;
  for(int j=ez-R;j<=ez+R;j++)for(int i=ex-R;i<=ex+R;i++){ if(i<0||j<0||i>=NCH||j>=NCH||n>=256||full_here[j][i]==frame_no) continue;
    float dx=(i+0.5f)*CH-eye.x,dz=(j+0.5f)*CH-eye.z,dist=sqrtf(dx*dx+dz*dz),rad=CH*0.75f; if(dist>FAR_VIEW) continue;
    float f=dx*fwd.x+dz*fwd.z,side=fabsf(dx*fwd.z-dz*fwd.x); if(f<-rad||side>f*1.15f+rad*1.5f) continue;
    int b=n-1; while(b>=0&&ld[b]>dist){ li[b+1]=li[b]; lj[b+1]=lj[b]; ld[b+1]=ld[b]; b--; } li[b+1]=i; lj[b+1]=j; ld[b+1]=dist; n++; }
  static int made_once; int budget=made_once?2:256; made_once=1;       /* all at once behind the first frame, then a couple a frame */
  for(int a=0;a<n;a++){ Far*f=&farm[lj[a]][li[a]]; if(f->buf&&f->tk==tk) continue;
    if(budget<=0&&(f->buf||ld[a]>160.0f)) continue;                   /* a bare square close by cannot wait */
    while(far_bytes>FAR_CAP){ int oi=-1,oj=0,old=frame_no-60; for(int j=0;j<NCH;j++)for(int i=0;i<NCH;i++) if(farm[j][i].buf&&farm[j][i].used<old&&(&farm[j][i])!=f){ old=farm[j][i].used; oi=i; oj=j; } if(oi<0) break; far_free(oi,oj); }
    far_build(li[a],lj[a],tk); budget--; }
  gfx_tex(-1);
  for(int pass=0;pass<3;pass++){
    if(pass==1) gfx_depth_ro(0.0015f); else gfx_depth_write(1);
    for(int a=0;a<n;a++){ Far*f=&farm[lj[a]][li[a]]; if(!f->buf) continue; f->used=frame_no;
      int off=pass==0?0:pass==1?f->ng:f->ng+f->nr, cnt=pass==0?f->ng:pass==1?f->nr:f->nb;
      if(cnt) gfx_static_tris(f->buf+off,cnt,li[a]*CH,lj[a]*CH); } }
  gfx_depth_write(1); }
/* how far the haze should run */
void world_fog_range(float*n,float*f){ float view=world_view_range()*view_k; if(cine_hi){ *n=view*0.55f; *f=FAR_VIEW; } else { *n=view*0.42f; *f=view*0.98f; } }
