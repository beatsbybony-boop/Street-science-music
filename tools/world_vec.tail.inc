
/* ---- 2D helpers ---- */
void draw_rect(float x,float y,float w,float h,uint32_t c){ Vtx v[6]={{0,0,c,x,y,0},{0,0,c,x+w,y,0},{0,0,c,x+w,y+h,0},{0,0,c,x,y,0},{0,0,c,x+w,y+h,0},{0,0,c,x,y+h,0}}; gfx_tex(-1); gfx_tris(v,6); }
int text_w(const char*s,int sc){ return (int)strlen(s)*7*sc; }
void draw_text(int x,int y,const char*s,uint32_t col,int sc){ int n=0; for(const char*p=s;*p;p++) n++; if(!n) return; Vtx*v=gfx_alloc(n*6); int k=0; float cx=x;
  for(const char*p=s;*p;p++){ int c=*p; if(c<32||c>126)c=63; c-=32; float u0=(c%16)*8/128.f,v0=(c/16)*12/128.f,u1=u0+8/128.f,v1=v0+12/128.f; float x0=cx,x1=cx+8*sc,y0=y,y1=y+12*sc;
    v[k++]=(Vtx){u0,v0,col,x0,y0,0};v[k++]=(Vtx){u1,v0,col,x1,y0,0};v[k++]=(Vtx){u1,v1,col,x1,y1,0};v[k++]=(Vtx){u0,v0,col,x0,y0,0};v[k++]=(Vtx){u1,v1,col,x1,y1,0};v[k++]=(Vtx){u0,v1,col,x0,y1,0}; cx+=7*sc; }
  gfx_blend(1); gfx_tex(tex_font); gfx_tris(v,k); gfx_blend(0); }
void draw_poly_fan(float cx,float cy,float r,int n,uint32_t col,float a0,float a1){ Vtx*v=gfx_alloc(n*3); int k=0; for(int i=0;i<n;i++){ float t0=a0+(a1-a0)*i/n,t1=a0+(a1-a0)*(i+1)/n; v[k++]=(Vtx){0,0,col,cx,cy,0}; v[k++]=(Vtx){0,0,col,cx+cosf(t0)*r,cy+sinf(t0)*r,0}; v[k++]=(Vtx){0,0,col,cx+cosf(t1)*r,cy+sinf(t1)*r,0}; } gfx_tex(-1); gfx_tris(v,k); }
void draw_blob_shadow(V3 p,float r,float a){ Vtx*v=gfx_alloc(6); uint32_t c=RGBA(0,0,0,(int)(a*255)); float y=p.y+0.03f; v[0]=(Vtx){0,0,c,p.x-r,y,p.z-r};v[1]=(Vtx){1,0,c,p.x+r,y,p.z-r};v[2]=(Vtx){1,1,c,p.x+r,y,p.z+r};v[3]=v[0];v[4]=v[2];v[5]=(Vtx){0,1,c,p.x-r,y,p.z+r}; gfx_blend(1); gfx_tex(tex_shadow); gfx_tris(v,6); gfx_blend(0); }
