
/* ---- 2D helpers ---- */
void draw_rect(float x,float y,float w,float h,uint32_t c){ Vtx v[6]={{0,0,c,x,y,0},{0,0,c,x+w,y,0},{0,0,c,x+w,y+h,0},{0,0,c,x,y,0},{0,0,c,x+w,y+h,0},{0,0,c,x,y+h,0}}; gfx_tex(-1); int bl=(c>>24)<255; if(bl)gfx_blend(1); gfx_tris(v,6); if(bl)gfx_blend(0); }
int text_w(const char*s,int sc){ int maxw=0,cur=0; for(const char*p=s;*p;p++){ if(*p=='\n'){ if(cur>maxw)maxw=cur; cur=0; } else if(*p!='\r') cur+=7*sc; } return cur>maxw?cur:maxw; }
void draw_text(int x,int y,const char*s,uint32_t col,int sc){ int n=0; for(const char*p=s;*p;p++) if(*p!='\n'&&*p!='\r') n++; if(!n) return; Vtx*v=gfx_alloc(n*6); if(!v) return; int k=0; float cx=x,cy=y;
  for(const char*p=s;*p;p++){ if(*p=='\n'){ cx=x; cy+=15*sc; continue; } if(*p=='\r') continue; int c=(unsigned char)*p; if(c<32||c>126)c=63; c-=32; float u0=(c%16)*8/128.f,v0=(c/16)*12/128.f,u1=u0+8/128.f,v1=v0+12/128.f; float x0=cx,x1=cx+8*sc,y0=cy,y1=cy+12*sc;
    v[k++]=(Vtx){u0,v0,col,x0,y0,0};v[k++]=(Vtx){u1,v0,col,x1,y0,0};v[k++]=(Vtx){u1,v1,col,x1,y1,0};v[k++]=(Vtx){u0,v0,col,x0,y0,0};v[k++]=(Vtx){u1,v1,col,x1,y1,0};v[k++]=(Vtx){u0,v1,col,x0,y1,0}; cx+=7*sc; }
  gfx_blend(1); gfx_tex(tex_font); gfx_tris(v,k); gfx_blend(0); }
void draw_poly_fan(float cx,float cy,float r,int n,uint32_t col,float a0,float a1){ Vtx*v=gfx_alloc(n*3); if(!v) return; int k=0; for(int i=0;i<n;i++){ float t0=a0+(a1-a0)*i/n,t1=a0+(a1-a0)*(i+1)/n; v[k++]=(Vtx){0,0,col,cx,cy,0}; v[k++]=(Vtx){0,0,col,cx+cosf(t0)*r,cy+sinf(t0)*r,0}; v[k++]=(Vtx){0,0,col,cx+cosf(t1)*r,cy+sinf(t1)*r,0}; } gfx_tex(-1); gfx_tris(v,k); }
void draw_blob_shadow(V3 p,float r,float a){ Vtx*v=gfx_alloc(6); if(!v) return; uint32_t c=RGBA(0,0,0,(int)(a*255)); float y=p.y+0.03f; v[0]=(Vtx){0,0,c,p.x-r,y,p.z-r};v[1]=(Vtx){1,0,c,p.x+r,y,p.z-r};v[2]=(Vtx){1,1,c,p.x+r,y,p.z+r};v[3]=v[0];v[4]=v[2];v[5]=(Vtx){0,1,c,p.x-r,y,p.z+r}; gfx_blend(1); gfx_tex(tex_shadow); gfx_tris(v,6); gfx_blend(0); }

#ifdef HOSTDBG
#include <stdio.h>
/* walk and drive every bridge, then every street that passes under one, and say what goes wrong */
static int car_blocked(float x,float z,float yaw,float y){
  float s=sinf(yaw),co=cosf(yaw); int hit=0; world_probe(y);
  for(int k=-1;k<=1&&!hit;k++) for(int sx=-1;sx<=1;sx+=2) if(solid_at(x+s*1.7f*k+co*sx*0.85f,z+co*1.7f*k-s*sx*0.85f)) hit=1;
  world_probe(1.0e9f); return hit; }
void world_debug_bridge_test(void){
  bridge_prep();
  int chains=0,bad=0,crossings=0,badx=0;
  for(int first=0;first<n_deck;){ int last=first; while(deck_join[last]&2) last++;
    chains++; float len=0; for(int k=first;k<=last;k++) len+=hypotf(deck[k].bx-deck[k].ax,deck[k].bz-deck[k].az);
    float hw=deck[first].hw,lane=fmaxf(0.0f,hw-4.0f),grade=fabsf(deck[last].hb-deck[first].ha)/len;
    float maxstep=0,drop=0,sx=0,sz=0; int blocked=0,drive=0; float bx_=0,bz_=0;
    for(int li=-1;li<=1;li++) for(int rev=0;rev<2;rev++){
      float y=0; int have=0;
      for(int n=0;n<=last-first;n++){ int k=rev?last-n:first+n; const VBridge*br=&deck[k];
        float ax=br->ax,az=br->az,bx=br->bx,bz=br->bz; if(rev){ ax=br->bx; az=br->bz; bx=br->ax; bz=br->az; }
        float l=hypotf(bx-ax,bz-az),ux=(bx-ax)/l,uz=(bz-az)/l,yaw=atan2f(ux,uz),o=li*lane*(rev?-1:1);
        for(float t=0;t<l;t+=0.25f){ float x=ax+ux*t-uz*o,z=az+uz*t+ux*o;
          if(!have){ y=surf_y(x,z,rev?br->hb:br->ha); have=1; }
          float ny=surf_y(x,z,y); if(fabsf(ny-y)>maxstep){ maxstep=fabsf(ny-y); sx=x; sz=z; } y=ny;
          float t_=(br->ax==ax?t:l-t)/l,want=br->ha+(br->hb-br->ha)*t_; if(want-y>drop) drop=want-y;
          world_probe(y); if(solid_at(x,z)){ blocked++; bx_=x; bz_=z; } world_probe(1.0e9f);
          if(car_blocked(x,z,yaw,y)){ drive++; bx_=x; bz_=z; } } } }
    if(maxstep>0.35f||drop>0.35f||blocked||drive||grade>0.14f){ bad++;
      printf("BRIDGE %d at %.0f,%.0f len %.0f: step %.2f (%.0f,%.0f) sink %.2f walk-blocked %d car-blocked %d (%.0f,%.0f) grade %.0f%%\n",chains,deck[first].ax,deck[first].az,len,maxstep,sx,sz,drop,blocked,drive,bx_,bz_,grade*100); }
    first=last+1; }
  /* streets and water under the decks */
  for(int i=0;i<npc;i++){ const Piece*p=&pc[i]; const VLine*l=&vline[p->line]; if(l->kind==3||l->kind==4||on_deck(p->ax,p->az,p->bx,p->bz,0)) continue;
    float len=hypotf(p->bx-p->ax,p->bz-p->az); if(len<0.3f) continue; float ux=(p->bx-p->ax)/len,uz=(p->bz-p->az)/len;
    float worst=1e9f,wx=0,wz=0; int under=0,hit=0,lift=0;
    for(float t=0;t<len;t+=0.5f){ float x=p->ax+ux*t,z=p->az+uz*t,h; if(!deck_at(x,z,1.0e9f,&h)) continue; float g=gnd0(x,z); if(h-g<2.2f) continue;   /* a junction at deck height */
      under=1; if(h-g<worst){ worst=h-g; wx=x; wz=z; } if(surf_y(x,z,g)>g+0.01f) lift=1; if(car_blocked(x,z,atan2f(ux,uz),g)) hit=1; }
    if(!under) continue; crossings++;
    if(worst<3.0f||hit||lift){ badx++; printf("UNDER piece at %.0f,%.0f %s kind %d: headroom %.1f%s%s\n",wx,wz,street_name[l->name],l->kind,worst,hit?" BLOCKED":"",lift?" LIFTED":""); } }
  printf("bridges %d, with faults %d; road pieces under decks %d, with faults %d\n",chains,bad,crossings,badx); }
void world_debug_tilt(void){ bridge_prep(); int n[6]={0},tot=0; float worst=0;
  for(int k=0;k<npc;k++){ const Piece*p=&pc[k]; const VLine*l=&vline[p->line]; if(l->kind>2||on_deck(p->ax,p->az,p->bx,p->bz,0)) continue; float dx=p->bx-p->ax,dz=p->bz-p->az,len=hypotf(dx,dz); if(len<1) continue; float w=l->w_dm*0.05f-0.3f,x=(p->ax+p->bx)/2,z=(p->az+p->bz)/2;
    float d=fabsf(gnd0(x-dz/len*w,z+dx/len*w)-gnd0(x+dz/len*w,z-dx/len*w)); n[d<0.1f?0:d<0.25f?1:d<0.5f?2:d<1?3:d<2?4:5]++; tot++; if(d>worst)worst=d; }
  printf("TILT pieces %d: <.1:%d <.25:%d <.5:%d <1:%d <2:%d more:%d worst %.1f npc %d\n",tot,n[0],n[1],n[2],n[3],n[4],n[5],worst,npc); }
#endif
