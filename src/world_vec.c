/* Vector world: real footprints and streets. Textures, sky and 2D helpers come from world.c. */
#include "prof.h"
#include "world.h"
#include "font_data.h"
#include "surface_tiles.h"
#include "real_tiles.h"
#include <stdlib.h>
#include <stdio.h>
int tex_shadow, tex_font, tex_glow; float daylight=0.75f; int world_R=40;
static int tex_shore, tex_ground[9], tex_roof, tex_roof_metal, tex_roof_clay, tex_wall_metal, tex_found, tex_step, tex_curb, tex_fac[18][2][2], tex_photo[9]; /* style,night,gf */
static unsigned rs=12345; static unsigned rnd(void){ rs=rs*1664525u+1013904223u; return rs>>8; }
static unsigned hash2(int x,int y){ unsigned h=x*374761393u+y*668265263u; h=(h^(h>>13))*1274126177u; return h^(h>>16); }
/* Pick a neighboring façade treatment from the same material family. This
 * reuses the existing PSP texture set while preventing long blocks of mapped
 * buildings from sharing identical window and storefront layouts. */
static int facade_alt_style(int style){
  static const uint8_t alt[18]={1,0,3,2,5,4,7,6,6,9,2,4,0,5,4,5,17,16};
  return style>=0&&style<18?alt[style]:0;
}
#define PX(r,g,b) RGBA(r,g,b,255)
static int clampi(int v){return v<0?0:v>255?255:v;}
static int hexval(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c-'A'+10;}
/* the photo-derived tiles in assets/textures, 64x64. ids: 0 asphalt 1 concrete 2 brick 3 limestone 4 siding 5 dark shingles
 * 6 grass 7 dirt 8 stone pavers 9 stucco 10 gravel 11 clay tile 12 curb 13 metal 14 road paint 15 glass */
static uint32_t surface_pixel(int tile,int x,int y){
  if(tile<0||tile>=N_REAL_TILES)tile=1;
  const uint8_t*p=&real_tile[tile][((y&63)*64+(x&63))*3];
  return PX(p[0],p[1],p[2]);
}

/* daytime window glass: the photographed storefront reflection, toned down and mixed into the sky gradient `sky` */
static uint32_t day_glass(int u,int v,uint32_t sky){
  uint32_t g=surface_pixel(15,u&63,v&63);
  int r=((int)(g&255)*7/10+(int)(sky&255)*4/10)*85/100, gg=((int)((g>>8)&255)*7/10+(int)((sky>>8)&255)*4/10)*85/100, b=((int)((g>>16)&255)*7/10+(int)((sky>>16)&255)*4/10)*85/100;
  return PX(clampi(r),clampi(gg),clampi(b)); }
/* a photo tile as a brightness-normalised detail map: the average becomes `mean`, so vertex colour (aerial roof colour, shading) still decides the tone */
static void detail_tile(uint32_t*buf,int tile,int mean,int keep_colour){
  long sum=0; for(int i=0;i<64*64;i++){ uint32_t q=surface_pixel(tile,i&63,i>>6); sum+=((q&255)*30+((q>>8)&255)*59+((q>>16)&255)*11)/100; }
  int avg=(int)(sum/(64*64))+1;
  for(int i=0;i<64*64;i++){ uint32_t q=surface_pixel(tile,i&63,i>>6); int r=q&255,g=(q>>8)&255,b=(q>>16)&255;
    if(!keep_colour){ int l=(r*30+g*59+b*11)/100; r=g=b=l; }
    buf[i]=PX(clampi(r*mean/avg),clampi(g*mean/avg),clampi(b*mean/avg)); } }
/* worn road paint: brightness variation taken from the photographed yellow stripe, so white and yellow paint both look chipped */
static uint32_t avg_ground[9], avg_fac[18];   /* average colour of each surface, for the far town */
static uint32_t tex_avg(const uint32_t*p,int n){ unsigned r=0,g=0,b=0; for(int i=0;i<n;i++){ r+=p[i]&255; g+=(p[i]>>8)&255; b+=(p[i]>>16)&255; } return RGBA(r/n,g/n,b/n,255); }
static void paint_wear(uint32_t*buf){
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){ uint32_t q=surface_pixel(14,x,y); int l=((q&255)*30+((q>>8)&255)*59+((q>>16)&255)*11)/100;
    uint32_t q2=surface_pixel(14,(x+21)&63,(y+37)&63); int l2=(((q2&255)*30+((q2>>8)&255)*59+((q2>>16)&255)*11)/100);
    int v=clampi(170+(l+l2)/2*85/255); buf[y*64+x]=PX(v,v,v); } }
static const uint8_t wallcol[18][3]={{150,68,52},{126,52,44},{196,170,124},{176,150,110},{150,152,158},{120,124,134},{140,100,70},{110,78,54},{176,120,110},{120,140,160},{170,150,110},{196,190,178},{200,70,70},{170,166,156},{130,130,134},{150,150,156},{188,190,182},{210,196,170}};
static const uint8_t roofcol[14][3]={{74,72,78},{150,152,156},{96,120,150},{80,110,84},{176,150,110},{150,60,52},{80,88,100},{100,76,60},{150,170,170},{150,150,150},{120,120,126},{150,130,110},{170,170,172},{130,126,120}};
static void make_facade(uint32_t*p,int style,int night,int gf,int house){
  const uint8_t*w=wallcol[style]; unsigned seed=style*77+night*5+gf; rs=seed*9973+1;
  /* Give each material family its own restrained surface rhythm instead of
   * applying the same generic mortar grid to every building in town. */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){
    int d=(int)(rnd()%9)-4, mat=style%6, joint=0;
    if(mat<=1){ /* running-bond brick */
      int row=y%6, bx=(x+((y/6)&1?5:0))%10;
      if(row==5)joint-=8;
      if(bx==9)joint-=7;
    }else if(mat==2||mat==3){ /* larger cut-stone / block masonry */
      if(y%12==11)joint-=9;
      if(((y/12)&1?(x+8):x)%20==19)joint-=7;
    }else if(mat==4){ /* narrow horizontal clapboard siding */
      if(y%7==6)joint-=8;
      if((x%23==0)&&((y/7)%3==1))joint-=3;
    }else{ /* mottled stucco: no conspicuous repeating mortar */
      d+=(int)(hash2(x/4,y/4)%5u)-2;
      if((x%16==0)&&(y%16==0))joint-=2;
    }
    /* Street-level soot and rain runoff: strongest near the base, with
     * sparse vertical streaks that break up the otherwise flat wall field. */
    int grime=(y>43)?(y-43)/4:0;
    unsigned streak=hash2(x/3,style*19+night*7);
    int runoff=(streak%23u==0u && y>12)?-((y-12)/18):0;
    int shade=d+joint-grime+runoff;
    { int tid=mat<=1?2:(mat<=3?3:(mat==4?4:9)); uint32_t base=surface_pixel(tid,x,y); int br=clampi((int)(base&255)+shade),bg=clampi((int)((base>>8)&255)+shade),bb=clampi((int)((base>>16)&255)+shade); p[y*64+x]=PX(br,bg,bb); }
  }
  if(!gf){ /* style-dependent upper-storey sash proportions */
    int win_x[2], win_w=(style%3==0)?14:((style%3==1)?18:16);
    int y0=(style%4==0)?14:12, ht=(style%4==0)?32:36;
    win_x[0]=(64-(2*win_w+12))/2; win_x[1]=win_x[0]+win_w+12;
    for(int k=0;k<2;k++){ int x0=win_x[k], wd=win_w; int lit=night?(rnd()%100<48):(rnd()%100<8);
      for(int y=y0-3;y<y0+ht+3;y++)for(int x=x0-3;x<x0+wd+3;x++){ int in=x>=x0&&x<x0+wd&&y>=y0&&y<y0+ht; uint32_t c;
        if(in){ int mx=(x==x0+wd/2||x==x0+wd/2-1), my=(y==y0+ht/2);
          int transom=(style%3==1 && y==y0+ht/4);
          int lower_sash=(style%3==2 && y==y0+(ht*2)/3);
          if(mx||my||transom||lower_sash) c=PX(w[0]*40/100,w[1]*40/100,w[2]*40/100); else if(lit){ int g=(y-y0)*60/ht; c=PX(255,clampi(222-g),clampi(150-g)); } else { int g=(y-y0)*50/ht; c=night?PX(26+g/3,34+g/3,58+g/2):day_glass((x-x0)*64/wd,(y-y0)*64/ht,PX(clampi(90+(50-g)),clampi(120+(50-g)),clampi(150+(40-g)))); } }
        else if(y>=y0+ht) c=PX(clampi(w[0]+50),clampi(w[1]+50),clampi(w[2]+50)); else c=PX(w[0]*55/100,w[1]*55/100,w[2]*55/100);
        p[y*64+x]=c; } }
    /* Upper-storey masonry articulation: vary window widths, lintels,
     * sills and sash divisions by wall style, all inside the existing atlas. */
    {
      uint32_t light=PX(clampi(w[0]+42),clampi(w[1]+42),clampi(w[2]+42));
      uint32_t mid=PX(clampi(w[0]+18),clampi(w[1]+18),clampi(w[2]+18));
      uint32_t dark=PX(clampi(w[0]*62/100),clampi(w[1]*62/100),clampi(w[2]*62/100));
      int quoins=(style%4==0||style%4==1);
      if(quoins) for(int y=0;y<64;y+=8) for(int q=0;q<2;q++){
        int x=q?60:1;
        for(int yy=y;yy<y+6&&yy<64;yy++) for(int xx=x;xx<x+3;xx++)
          p[yy*64+xx]=((y/8)&1)?light:mid;
      }
      for(int k=0;k<2;k++){
        int x0=win_x[k], x1=x0+win_w;
        int top=y0-3, sill=y0+ht+2;
        for(int x=x0-4;x<x1+4;x++){
          p[top*64+x]=light; p[(top+1)*64+x]=mid;
          p[sill*64+x]=dark; p[(sill+1)*64+x]=light;
        }
        if(style%3==1){
          for(int y=y0;y<y0+ht;y++) { p[y*64+x0-4]=mid; p[y*64+x1+3]=dark; }
        }
        /* A small keystone and stepped cap on selected older masonry fronts. */
        if(style%5==0){
          int midx=x0+win_w/2;
          p[(top-1)*64+midx]=light;
          if(midx>0) p[(top-2)*64+midx-1]=mid;
          if(midx<63) p[(top-2)*64+midx+1]=mid;
        }
      }
      if(style%5==2||style%5==3)
        for(int x=0;x<64;x++){ p[5*64+x]=mid; p[6*64+x]=light; }
    }
    for(int x=0;x<64;x++){ p[x]=PX(clampi(w[0]+30),clampi(w[1]+30),clampi(w[2]+30)); p[63*64+x]=PX(w[0]*70/100,w[1]*70/100,w[2]*70/100); } /* floor line */
  } else if(!house){ /* shopfront: big glass window, door, awning */
    uint8_t aw[3]={(uint8_t)(style*53%200+40),(uint8_t)(style*91%200+40),(uint8_t)(style*29%200+40)};
    for(int y=0;y<64;y++)for(int x=0;x<64;x++){ if(y>=40&&y<46){ int s=((x/6)&1); p[y*64+x]=s?PX(aw[0],aw[1],aw[2]):PX(235,235,230); if(y>=44)p[y*64+x]=PX(aw[0]*60/100,aw[1]*60/100,aw[2]*60/100);} }
    /* Vary the entrance bay by storefront style: older narrow shops keep a
     * side door, while wider plate-glass fronts shift it toward the center. */
    int doorL=(style%3==0)?40:((style%3==1)?46:34), doorR=doorL+14;
    int glassR=doorL-2;
    for(int y=14;y<40;y++)for(int x=4;x<62;x++){
      int door=x>=doorL&&x<doorR;
      if(door){
        p[y*64+x]=PX(70,48,36);
        if(y>=20&&y<34&&x>=doorL+3&&x<doorR-3)
          p[y*64+x]=night?PX(255,214,130):PX(110,130,150);
        if(y==28&&x==doorR-4)p[y*64+x]=PX(220,200,80);
      }else if(x<glassR){
        int g=(y-14)*40/26, lit=night;
        p[y*64+x]=lit?PX(255,clampi(226-g),clampi(160-g)):
          day_glass((x-4)*64/glassR,(y-14)*64/26,PX(clampi(100+(40-g)),clampi(124+(40-g)),clampi(150+(30-g))));
        if(x==20||y==14)p[y*64+x]=PX(40,40,46);
      }
    }
    /* Give the ground-floor shopfront a believable masonry frame:
     * heavier end piers, a shallow lintel, and finer transom/mullion lines.
     * These stay in the existing facade texture and preserve the same UVs. */
    for(int y=14;y<62;y++) for(int x=0;x<4;x++) p[y*64+x]=PX(clampi(w[0]*72/100),clampi(w[1]*72/100),clampi(w[2]*72/100));
    for(int y=14;y<62;y++) for(int x=60;x<64;x++) p[y*64+x]=PX(clampi(w[0]*72/100),clampi(w[1]*72/100),clampi(w[2]*72/100));
    for(int x=4;x<60;x++){ p[14*64+x]=PX(clampi(w[0]*58/100),clampi(w[1]*58/100),clampi(w[2]*58/100)); p[15*64+x]=PX(clampi(w[0]+34),clampi(w[1]+34),clampi(w[2]+34)); }
    for(int x=6;x<glassR;x+=((style%2)?7:9))
      for(int y=16;y<39;y++) p[y*64+x]=PX(42,48,54);
    for(int x=6;x<glassR;x++) p[20*64+x]=PX(42,48,54);
    for(int y=16;y<39;y++) p[y*64+glassR]=PX(clampi(w[0]*55/100),clampi(w[1]*55/100),clampi(w[2]*55/100));
    /* Door jamb, threshold and a small transom distinguish the entry bay. */
    for(int y=16;y<40;y++) { p[y*64+doorL-1]=PX(clampi(w[0]*58/100),clampi(w[1]*58/100),clampi(w[2]*58/100)); p[y*64+doorR]=PX(clampi(w[0]*58/100),clampi(w[1]*58/100),clampi(w[2]*58/100)); }
    for(int x=doorL;x<doorR;x++) p[16*64+x]=PX(48,44,40);
    for(int x=doorL;x<doorR;x++) p[39*64+x]=PX(58,54,48);
    for(int y=46;y<64;y++)for(int x=0;x<64;x++) if(y>=62) p[y*64+x]=PX(70,70,76);
  } else { /* house ground floor: window + door */
    for(int y=12;y<48;y++)for(int x=8;x<22;x++) p[y*64+x]=night?PX(255,216,140):PX(100,126,150);
    for(int y=8;y<56;y++)for(int x=40;x<54;x++) p[y*64+x]=PX(96,64,44);
  }
}

static const char *shopnames[]={"PIZZA","DELI","LIQUOR","TOYS","DINER","PAWN","CAFE","BARBER","BAR","GROCERY","VIDEO","TAILOR"};
static void facade_post(uint32_t*p,int style,int night,int gf,int house){
  unsigned sd=style*131+gf*17+night; rs=sd*7919+3;
  /* painterly blotches + vertical rain-streak grime */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){ uint32_t c=p[y*64+x]; int r=c&255,g=(c>>8)&255,b=(c>>16)&255; float bl=sinf(x*0.31f+style)*sinf(y*0.27f+gf)*7.0f; float streak=((x*37+style*11)%64<5)?(y<40?-10.0f:0):0; float edge=(y>52?-(y-52)*1.4f:0); float d=bl+streak+edge; p[y*64+x]=RGBA(clampi(r+(int)d),clampi(g+(int)d),clampi(b+(int)d),255); }
  if(gf&&!house){ /* painted band at the base (like VCS storefronts) + signboard */
    const uint8_t*w=wallcol[style]; for(int y=50;y<64;y++)for(int x=0;x<64;x++){ int d=(int)(rnd()%7)-3; p[y*64+x]=PX(clampi(w[0]*45/100+d+30),clampi(w[1]*35/100+d),clampi(w[2]*35/100+d)); }
    static const uint8_t signcol[6][3]={{42,76,61},{48,64,91},{112,45,48},{56,56,54},{202,185,145},{126,83,47}}; const uint8_t *bc=signcol[style%6]; 
    for(int y=1;y<15;y++)for(int x=2;x<62;x++) p[y*64+x]=PX(bc[0],bc[1],bc[2]); for(int x=2;x<62;x++){ p[1*64+x]=PX(30,20,20); p[14*64+x]=PX(30,20,20);}
    /* the board stays blank: real business names are hung on their own buildings (build_sign) */
    for(int y=1;y<=14;y++){ p[y*64+4]=PX(112,104,91); p[y*64+59]=PX(112,104,91); } }
  if(!gf){ for(int k=0;k<2;k++) if(rnd()%100<30){ int x0=k?40:12; for(int y=52;y<58;y++)for(int x=x0;x<x0+12;x++) p[y*64+x]=PX(150,154,160); } }
}
static void make_seamless(uint32_t*b){ /* cross-fade with a half-tile-shifted copy so the tile edges match and no lines show where tiles meet */
  uint32_t t[64*64]; memcpy(t,b,sizeof t);
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){ float wx=sinf(3.14159265f*(x+0.5f)/64),wy=sinf(3.14159265f*(y+0.5f)/64); float w=wx*wx*wy*wy; uint32_t p=t[y*64+x],q=t[((y+32)&63)*64+((x+32)&63)]; uint32_t o=0;
    for(int sh=0;sh<24;sh+=8){ float c=((p>>sh)&255)*w+((q>>sh)&255)*(1-w); o|=(uint32_t)(c+0.5f)<<sh; } b[y*64+x]=o|0xFF000000u; } }
static void make_textures(void){
  uint32_t buf[64*64]; int n=64;
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(0,x,y);
  { long sm=0; for(int i=0;i<64*64;i++) sm+=buf[i]&255; int mean=(int)(sm/(64*64)); /* calmer, darker asphalt: less photo contrast, closer to a PSP-era road */
    for(int i=0;i<64*64;i++){ int r=buf[i]&255,g=(buf[i]>>8)&255,b=(buf[i]>>16)&255; r=(mean+(r-mean)*55/100)*92/100; g=(mean+(g-mean)*55/100)*92/100; b=(mean+(b-mean)*55/100)*96/100; buf[i]=PX(clampi(r),clampi(g),clampi(b)); } }
  make_seamless(buf); avg_ground[0]=tex_avg(buf,n*n); tex_ground[0]=gfx_tex_create(n,n,buf,1); /* generated weathered asphalt */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(1,x,y);
  make_seamless(buf); avg_ground[1]=tex_avg(buf,n*n); tex_ground[1]=gfx_tex_create(n,n,buf,1); /* photo-derived sidewalk concrete */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(6,x,y);
  make_seamless(buf); avg_ground[2]=tex_avg(buf,n*n); tex_ground[2]=gfx_tex_create(n,n,buf,1); /* natural grass */
  { extern const uint8_t river_water[],river_shore[]; extern const uint32_t river_water_pal[],river_shore_pal[];
    for(int i=0;i<64*64;i++) buf[i]=river_water_pal[river_water[i]];
    avg_ground[3]=tex_avg(buf,n*n); tex_ground[3]=gfx_tex_create(n,n,buf,1); /* the owner's river water */
    tex_shore=gfx_tex_static8(64,128,river_shore,river_shore_pal); gfx_tex_repeat(tex_shore); }
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(7,x,y);
  make_seamless(buf); avg_ground[4]=tex_avg(buf,n*n); tex_ground[4]=gfx_tex_create(n,n,buf,1); /* packed dirt */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(10,x,y);
  make_seamless(buf); avg_ground[5]=tex_avg(buf,n*n); tex_ground[5]=gfx_tex_create(n,n,buf,1); /* compacted gravel variation */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(8,x,y);
  make_seamless(buf); avg_ground[6]=tex_avg(buf,n*n); tex_ground[6]=gfx_tex_create(n,n,buf,1); /* plaza stone */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(6,x,y);
  make_seamless(buf); avg_ground[7]=tex_avg(buf,n*n); tex_ground[7]=gfx_tex_create(n,n,buf,1); /* maintained turf */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(5,x,y);
  {
#define PHOTO(i,name,w,h) { extern const uint8_t name[]; extern const uint32_t name##_pal[]; tex_photo[i]=gfx_tex_static8(w,h,name,name##_pal); }
    PHOTO(0,embassy_wall,512,256)
    PHOTO(1,embassy_sign,256,64)
    PHOTO(2,miller_wall,512,256)
    PHOTO(3,miller_sign,512,128)
    PHOTO(4,oip_wall,256,256)
    PHOTO(5,oip_sign,256,64)
    PHOTO(6,oip_awning,256,16)
    PHOTO(7,coleman_wall,512,512)
    PHOTO(8,coleman_sign,256,32)
#undef PHOTO
  }
  detail_tile(buf,5,215,0); tex_roof=gfx_tex_create(n,n,buf,1);          /* shingles */
  detail_tile(buf,13,222,0); tex_roof_metal=gfx_tex_create(n,n,buf,1);   /* corrugated metal roof, tinted by the aerial colour */
  detail_tile(buf,11,236,1); tex_roof_clay=gfx_tex_create(n,n,buf,1);    /* clay tile, own colour */
  { extern const uint8_t found_stone[],found_step[]; extern const uint32_t found_stone_pal[],found_step_pal[];
    tex_found=gfx_tex_static8(64,64,found_stone,found_stone_pal); tex_step=gfx_tex_static8(64,64,found_step,found_step_pal); gfx_tex_repeat(tex_found); gfx_tex_repeat(tex_step); }
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(13,x,y); tex_wall_metal=gfx_tex_create(n,n,buf,1);
  paint_wear(buf); avg_ground[8]=tex_avg(buf,n*n); tex_ground[8]=gfx_tex_create(n,n,buf,1);
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(12,x,y);
  tex_curb=gfx_tex_create(n,n,buf,1);
  for(int s=0;s<18;s++)for(int ni=0;ni<2;ni++)for(int gf=0;gf<2;gf++){make_facade(buf,s,ni,gf,s==17||s==16||s==6||s==7||s==8);facade_post(buf,s,ni,gf,s==17||s==16||s==6||s==7||s==8);if(!ni&&gf) avg_fac[s]=tex_avg(buf,64*64); tex_fac[s][ni][gf]=gfx_tex_create(64,64,buf,1);}
  {uint32_t sh[32*32];for(int y=0;y<32;y++)for(int x=0;x<32;x++){float d=sqrtf((x-15.5f)*(x-15.5f)+(y-15.5f)*(y-15.5f))/16;int a=d>=1?0:(int)((1-d)*(1-d)*255);sh[y*32+x]=RGBA(255,255,255,a);}tex_shadow=gfx_tex_create(32,32,sh,0);
    for(int y=0;y<32;y++)for(int x=0;x<32;x++){float d=sqrtf((x-15.5f)*(x-15.5f)+(y-15.5f)*(y-15.5f))/16;int a=d>=1?0:(int)(powf(1-d,2.2f)*255);sh[y*32+x]=RGBA(255,255,255,a);}tex_glow=gfx_tex_create(32,32,sh,0);}
  {static uint32_t ft[128*128];for(int cc=0;cc<95;cc++){int cx=(cc%16)*8,cy=(cc/16)*12;for(int y=0;y<12;y++)for(int x=0;x<8;x++)ft[(cy+y)*128+cx+x]=RGBA(255,255,255,font_px[cc*96+y*8+x]);}tex_font=gfx_tex_create(128,128,ft,0);}
}
static uint32_t lerpc(uint32_t a,uint32_t b,float t){ int r=(a&255)+(((int)(b&255)-(int)(a&255))*t),g=((a>>8)&255)+((((int)(b>>8)&255)-(int)((a>>8)&255))*t),bb=((a>>16)&255)+((((int)(b>>16)&255)-(int)((a>>16)&255))*t); return RGBA(r,g,bb,255); }
void sky_color(uint32_t*top,uint32_t*hor){ float d=daylight; uint32_t nt=RGBA(10,12,36,255),nh=RGBA(40,34,70,255),dt=RGBA(70,120,200,255),dh=RGBA(210,190,170,255),st=RGBA(60,40,120,255),sh=RGBA(255,150,100,255);
  if(d>0.7f){ float t=(d-0.7f)/0.3f; *top=lerpc(st,dt,t); *hor=lerpc(sh,dh,t);} else if(d>0.3f){ float t=(d-0.3f)/0.4f; *top=lerpc(nt,st,t); *hor=lerpc(nh,sh,t);} else { *top=nt; *hor=nh; } }
/* ================= geometry data ================= */
uint8_t map_g[MAP_H][MAP_W/2];
static int code_of(int t){ for(int i=0;i<6;i++) if(ground_class[i]==t) return i; return 2; }
#define CH 80.0f
#define NCH 64                        /* 64 x 80 m = the whole 5120 m map */
#define PIECE 20.0f
typedef struct { float ax,az,bx,bz,d0; int line, next; } Piece;
static Piece *pc; static int npc,cappc;
static int ch_piece[NCH][NCH], ch_bld[NCH][NCH], bld_next[N_BLD];
#define NBIN 160                      /* 32 m collision bins */
typedef struct { int b,next; } Ref;
static Ref *refs; static int nref,capref; static int bin_head[NBIN][NBIN];
static inline V3 bpt(const VBld*b,int i){ return v3(vbld_xy[(b->v+i)*2]*MAP_U,0,vbld_xy[(b->v+i)*2+1]*MAP_U); }
static inline int inb(int x,int y){ return x>=0&&y>=0&&x<MAP_W&&y<MAP_H; }
static inline int clampc(int v,int n){ return v<0?0:v>=n?n-1:v; }

static int in_poly(const VBld*b,float x,float z){
  int in=0; for(int i=0,j=b->nv-1;i<b->nv;j=i++){ V3 p=bpt(b,i),q=bpt(b,j);
    if((p.z>z)!=(q.z>z) && x<(q.x-p.x)*(z-p.z)/(q.z-p.z)+p.x) in=!in; } return in; }
static int bld_at(float x,float z){
  int gx=(int)(x/32),gz=(int)(z/32); if(gx<0||gz<0||gx>=NBIN||gz>=NBIN) return -1;
  for(int r=bin_head[gz][gx];r>=0;r=refs[r].next) if(in_poly(&vbld[refs[r].b],x,z)) return refs[r].b;
  return -1; }

/* paint a thick segment into the ground raster, keeping the building bit */
static void stamp(float ax,float az,float bx,float bz,float w,int cls,int only_grass){
  float r=w*0.5f; int x0=(int)((fminf(ax,bx)-r)/TS),x1=(int)((fmaxf(ax,bx)+r)/TS),z0=(int)((fminf(az,bz)-r)/TS),z1=(int)((fmaxf(az,bz)+r)/TS);
  float dx=bx-ax,dz=bz-az,l2=dx*dx+dz*dz+1e-6f;
  for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++){ if(!inb(x,z)) continue;
    float px=(x+0.5f)*TS-ax,pz=(z+0.5f)*TS-az,t=(px*dx+pz*dz)/l2; t=t<0?0:t>1?1:t; px-=dx*t; pz-=dz*t;
    if(px*px+pz*pz>r*r) continue;
    if(only_grass&&MAP_GROUND(x,z)!=T_GRASS) continue;
    map_set(x,z,(map_nib(x,z)&8)|code_of(cls)); } }

static V3 *wtri; static int nwtri;       /* triangulated ponds */
static int ear(const V3*p,int n,int*out){
  static int idx[1600]; if(n>1600) return 0; float a=0; for(int i=0,j=n-1;i<n;j=i++) a+=p[j].x*p[i].z-p[i].x*p[j].z; float s=a>0?1:-1;
  for(int i=0;i<n;i++)idx[i]=i; int m=n,no=0,guard=0;
#define CR(A,B,C) (((p[B].x-p[A].x)*(p[C].z-p[A].z)-(p[B].z-p[A].z)*(p[C].x-p[A].x))*s)
  while(m>3&&guard++<4000){ int found=0;
    for(int k=0;k<m;k++){ int i=idx[(k+m-1)%m],j=idx[k],l=idx[(k+1)%m]; if(CR(i,j,l)<=0) continue; int bad=0;
      for(int q=0;q<m&&!bad;q++){ int v=idx[q]; if(v!=i&&v!=j&&v!=l&&CR(i,j,v)>=0&&CR(j,l,v)>=0&&CR(l,i,v)>=0) bad=1; }
      if(bad) continue; out[no++]=i; out[no++]=j; out[no++]=l; memmove(idx+k,idx+k+1,(m-k-1)*sizeof(int)); m--; found=1; break; }
    if(!found) break; }
  if(m==3){ out[no++]=idx[0]; out[no++]=idx[1]; out[no++]=idx[2]; }
#undef CR
  return no; }

static void add_piece(float ax,float az,float bx,float bz,float d0,int line){
  if(npc>=cappc){ int nc=cappc?cappc*2:8192; Piece*np=realloc(pc,nc*sizeof(Piece)); if(!np) return; pc=np; cappc=nc; }
  int cx=clampc((int)((ax+bx)*0.5f/CH),NCH),cz=clampc((int)((az+bz)*0.5f/CH),NCH);
  pc[npc]=(Piece){ax,az,bx,bz,d0,line,ch_piece[cz][cx]}; ch_piece[cz][cx]=npc++; }

static V3 lpt(const VLine*l,int i){ return v3(vline_xy[(l->v+i)*2]*MAP_U,0,vline_xy[(l->v+i)*2+1]*MAP_U); }
static void bridge_prep(void);

void world_init(void){
  make_textures();
  memset(map_g,0x22,sizeof map_g);
  for(int z=0;z<NCH;z++)for(int x=0;x<NCH;x++)ch_piece[z][x]=ch_bld[z][x]=-1;
  for(int z=0;z<NBIN;z++)for(int x=0;x<NBIN;x++)bin_head[z][x]=-1;
  /* ponds */
  for(int w=0;w<N_WPOLY;w++){ int n=wpoly[w][1]; if(n<3) continue; V3*p=malloc(n*sizeof(V3)); int*o=malloc(n*3*sizeof(int)); if(!p||!o){ free(p); free(o); continue; } float minx=1e9f,maxx=0,minz=1e9f,maxz=0;
    for(int i=0;i<n;i++){ p[i]=v3(wpoly_xy[(wpoly[w][0]+i)*2]*MAP_U,0,wpoly_xy[(wpoly[w][0]+i)*2+1]*MAP_U); minx=fminf(minx,p[i].x);maxx=fmaxf(maxx,p[i].x);minz=fminf(minz,p[i].z);maxz=fmaxf(maxz,p[i].z); }
    for(int z=(int)(minz/TS);z<=(int)(maxz/TS);z++)for(int x=(int)(minx/TS);x<=(int)(maxx/TS);x++){ float px=(x+0.5f)*TS,pz=(z+0.5f)*TS; int in=0; for(int i=0,j=n-1;i<n;j=i++) if((p[i].z>pz)!=(p[j].z>pz)&&px<(p[j].x-p[i].x)*(pz-p[i].z)/(p[j].z-p[i].z)+p[i].x) in=!in; if(in&&inb(x,z)) map_set(x,z,code_of(T_WATER0)); }
    int no=ear(p,n,o); if(no>0){ V3*nw=realloc(wtri,(nwtri+no)*sizeof(V3)); if(nw){ wtri=nw; for(int i=0;i<no;i++)wtri[nwtri++]=p[o[i]]; } } free(p); free(o); }
  /* lines: split for culling and paint the raster in layer order */
  for(int i=0;i<N_LINES;i++){ const VLine*l=&vline[i]; float d=0;
    for(int k=0;k+1<l->n;k++){ V3 a=lpt(l,k),b=lpt(l,k+1); float len=v3len(v3sub(b,a)); int m=(int)(len/PIECE)+1;
      for(int s=0;s<m;s++){ float t0=(float)s/m,t1=(float)(s+1)/m; add_piece(a.x+(b.x-a.x)*t0,a.z+(b.z-a.z)*t0,a.x+(b.x-a.x)*t1,a.z+(b.z-a.z)*t1,d+len*t0,i); }
      d+=len; } }
  for(int pass=0;pass<4;pass++) for(int i=0;i<npc;i++){ const VLine*l=&vline[pc[i].line]; float w=l->w_dm*0.1f;
    if(pass==0&&l->kind==3) stamp(pc[i].ax,pc[i].az,pc[i].bx,pc[i].bz,w,T_WATER0,0);
    if(pass==1&&l->kind==4) stamp(pc[i].ax,pc[i].az,pc[i].bx,pc[i].bz,w,T_RAIL,0);
    if(pass==2&&l->kind==0) stamp(pc[i].ax,pc[i].az,pc[i].bx,pc[i].bz,w+5.0f,T_WALK,1);
    if(pass==3&&(l->kind<=2||l->kind==5)) stamp(pc[i].ax,pc[i].az,pc[i].bx,pc[i].bz,fmaxf(w,3.6f),l->kind==2?T_DIRT_TRACK:T_ROAD,0); }
  /* buildings: chunk lists, collision bins, raster bit */
  for(int i=0;i<N_BLD;i++){ const VBld*b=&vbld[i]; float minx=1e9f,maxx=0,minz=1e9f,maxz=0,sx=0,sz=0;
    for(int k=0;k<b->nv;k++){ V3 p=bpt(b,k); minx=fminf(minx,p.x);maxx=fmaxf(maxx,p.x);minz=fminf(minz,p.z);maxz=fmaxf(maxz,p.z); sx+=p.x; sz+=p.z; }
    int cx=clampc((int)(sx/b->nv/CH),NCH),cz=clampc((int)(sz/b->nv/CH),NCH); bld_next[i]=ch_bld[cz][cx]; ch_bld[cz][cx]=i;
    for(int gz=(int)(minz/32);gz<=(int)(maxz/32);gz++)for(int gx=(int)(minx/32);gx<=(int)(maxx/32);gx++){ if(gx<0||gz<0||gx>=NBIN||gz>=NBIN) continue;
      if(nref>=capref){ int nc=capref?capref*2:16384; Ref*nr=realloc(refs,nc*sizeof(Ref)); if(!nr) continue; refs=nr; capref=nc; } refs[nref]=(Ref){i,bin_head[gz][gx]}; bin_head[gz][gx]=nref++; }
    for(int z=(int)(minz/TS);z<=(int)(maxz/TS);z++)for(int x=(int)(minx/TS);x<=(int)(maxx/TS);x++) if(inb(x,z)&&in_poly(b,(x+0.5f)*TS,(z+0.5f)*TS)) map_set(x,z,map_nib(x,z)|8); }
  bridge_prep();
}

/* ================= queries ================= */
int tile_building(int x,int y){ return inb(x,y)&&MAP_HT(x,y); }
int tile_water(int x,int y){ return !inb(x,y)||MAP_GROUND(x,y)==T_WATER0; }
int tile_road(int x,int y){ if(!inb(x,y)) return 0; int g=MAP_GROUND(x,y); return g==T_ROAD||g==T_DIRT_TRACK; }
int tile_walk(int x,int y){ return inb(x,y)&&MAP_GROUND(x,y)==T_WALK; }
/* real terrain: USGS 3DEP heights, one sample per 10 m, split into the same two triangles the ground mesh uses */
static inline float dem_h(int i,int j){ return dem_dm[j*DEM_N+i]*0.1f; }
int rail_lifted(float x,float z);   /* game.c: the train trestle */
static float terrain_y(float x,float z){
  float fx=x/DEM_STEP,fz=z/DEM_STEP; if(fx<0)fx=0; if(fz<0)fz=0; if(fx>DEM_N-1.001f)fx=DEM_N-1.001f; if(fz>DEM_N-1.001f)fz=DEM_N-1.001f;
  int i=(int)fx,j=(int)fz; fx-=i; fz-=j;
  float a=dem_h(i,j),b=dem_h(i+1,j),d=dem_h(i,j+1),e=dem_h(i+1,j+1);
  return fx>=fz ? a+fx*(b-a)+fz*(e-b) : a+fx*(e-d)+fz*(d-a); }
static uint8_t bridge_cell[DEM_N*DEM_N/8+1]; static int bridge_ready;
/* Bridges are their own surface above the terrain, so whatever passes underneath stays down there.
   The mapped bridge ends usually sit part way down the bank, so each end is carried outward until the ground
   stops climbing, and the deck then runs straight from one end to the other. */
#define N_DECK_MAX (N_BRIDGE+96)
static VBridge deck[N_DECK_MAX]; static uint8_t deck_join[N_DECK_MAX]; static int n_deck;
static int br_near(float ax,float az,float bx,float bz){ return fabsf(ax-bx)<1.0f&&fabsf(az-bz)<1.0f; }
static int br_next(float x,float z,const uint8_t*used,int*flip){ for(int k=0;k<N_BRIDGE;k++){ if(used[k]) continue; if(br_near(x,z,vbridge[k].ax,vbridge[k].az)){ *flip=0; return k; } if(br_near(x,z,vbridge[k].bx,vbridge[k].bz)){ *flip=1; return k; } } return -1; }
static int br_degree(float x,float z){ int n=0; for(int k=0;k<N_BRIDGE;k++) n+=br_near(x,z,vbridge[k].ax,vbridge[k].az)+br_near(x,z,vbridge[k].bx,vbridge[k].bz); return n; }
/* how far past end (x,z), heading (ux,uz), the bank keeps rising */
static float br_reach(float x,float z,float ux,float uz){ float top=terrain_y(x,z),s_=0; for(float s=2.5f;s<=25.0f;s+=2.5f){ float h=terrain_y(x+ux*s,z+uz*s); if(h>top+0.35f){ top=h; s_=s; } else if(s-s_>6.0f) break; } return s_; }
static void deck_add(float ax,float az,float bx,float bz,float hw){ if(n_deck<N_DECK_MAX) deck[n_deck++]=(VBridge){ax,az,bx,bz,0,0,hw}; }
static void bridge_chain(int k,int flip,uint8_t*used){
  float px[34],pz[34],hw=vbridge[k].hw; int n=1;
  px[1]=flip?vbridge[k].bx:vbridge[k].ax; pz[1]=flip?vbridge[k].bz:vbridge[k].az;
  while(k>=0&&n<31){ used[k]=1; n++; px[n]=flip?vbridge[k].ax:vbridge[k].bx; pz[n]=flip?vbridge[k].az:vbridge[k].bz; k=br_next(px[n],pz[n],used,&flip); }
  int lo=1,hi=n;
  for(int end=0;end<2;end++){ int i=end?n:1,j=end?n-1:2; float ux=px[i]-px[j],uz=pz[i]-pz[j],l=sqrtf(ux*ux+uz*uz)+1e-4f; ux/=l; uz/=l;
    float s=br_reach(px[i],pz[i],ux,uz); if(s<=0) continue; int to=end?++hi:--lo; px[to]=px[i]+ux*s; pz[to]=pz[i]+uz*s; }
  float total=0,d=0; for(int i=lo;i<hi;i++) total+=hypotf(px[i+1]-px[i],pz[i+1]-pz[i]);
  float h0=terrain_y(px[lo],pz[lo]),h1=terrain_y(px[hi],pz[hi]);
  for(int i=lo;i<hi;i++){ float len=hypotf(px[i+1]-px[i],pz[i+1]-pz[i]); int at=n_deck; deck_add(px[i],pz[i],px[i+1],pz[i+1],hw);
    if(n_deck>at){ deck[at].ha=h0+(h1-h0)*d/total; deck[at].hb=h0+(h1-h0)*(d+len)/total; deck_join[at]=(i>lo?1:0)|(i+1<hi?2:0); } d+=len; } }
static void cut_prep(void);
static void bridge_prep(void){ if(bridge_ready) return; bridge_ready=1;
  static uint8_t used[N_BRIDGE+1];
  for(int k=0;k<N_BRIDGE;k++) if(!used[k]){ if(br_degree(vbridge[k].ax,vbridge[k].az)==1) bridge_chain(k,0,used); else if(br_degree(vbridge[k].bx,vbridge[k].bz)==1) bridge_chain(k,1,used); }
  for(int k=0;k<N_BRIDGE;k++) if(!used[k]) bridge_chain(k,0,used);
  for(int k=0;k<n_deck;k++){ const VBridge*br=&deck[k];
    float pad=br->hw+DEM_STEP;
    int i0=(int)((fminf(br->ax,br->bx)-pad)/DEM_STEP),i1=(int)((fmaxf(br->ax,br->bx)+pad)/DEM_STEP),j0=(int)((fminf(br->az,br->bz)-pad)/DEM_STEP),j1=(int)((fmaxf(br->az,br->bz)+pad)/DEM_STEP);
    if(i0<0)i0=0; if(j0<0)j0=0; if(i1>DEM_N-1)i1=DEM_N-1; if(j1>DEM_N-1)j1=DEM_N-1;
    for(int j=j0;j<=j1;j++)for(int i=i0;i<=i1;i++){ int c=j*DEM_N+i; bridge_cell[c>>3]|=1<<(c&7); } }
  cut_prep(); }
/* does deck k cover (x,z)?  *h its height there, *off how far from its centre line */
static int deck_cover(int k,float x,float z,float*h,float*off){
  const VBridge*br=&deck[k]; float dx=br->bx-br->ax,dz=br->bz-br->az,px=x-br->ax,pz=z-br->az,t=(px*dx+pz*dz)/(dx*dx+dz*dz+1e-6f);
  { float len=sqrtf(dx*dx+dz*dz)+1e-6f;   /* a free end reaches half a metre past itself, so nothing slips through the join with the land */
    if(t<0){ if(!(deck_join[k]&1)&&t*len<-0.6f) return 0; t=0; } if(t>1){ if(!(deck_join[k]&2)&&(t-1)*len>0.6f) return 0; t=1; } }
  float ox=px-dx*t,oz=pz-dz*t,d2=ox*ox+oz*oz; if(d2>br->hw*br->hw) return 0; *h=br->ha+(br->hb-br->ha)*t; *off=sqrtf(d2); return 1; }
static int deck_cell(float x,float z){ if(!bridge_ready) bridge_prep(); int i=(int)(x/DEM_STEP),j=(int)(z/DEM_STEP); if(i<0||j<0||i>=DEM_N||j>=DEM_N) return 0; int c=j*DEM_N+i; return bridge_cell[c>>3]>>(c&7)&1; }
/* is (x,z) well inside the roadway of some other deck at about height h?  then nothing may wall it off */
static int deck_inside(float x,float z,float h,int except){
  if(!deck_cell(x,z)) return 0;
  for(int k=0;k<n_deck;k++){ float hk,off; if(k!=except&&deck_cover(k,x,z,&hk,&off)&&fabsf(hk-h)<2.5f&&off<deck[k].hw-1.0f) return 1; }
  return 0; }
/* the highest deck that something at height y could be standing on */
static int deck_at(float x,float z,float y,float*h){
  if(!deck_cell(x,z)) return 0; int got=0;
  for(int k=0;k<n_deck;k++){ float hk,off; if(!deck_cover(k,x,z,&hk,&off)||y<=hk-1.5f) continue;
    /* the one nearest your own height; from high above, the top one */
    if(!got||(y>1.0e8f?hk>*h:fabsf(hk-y)<fabsf(*h-y))){ *h=hk; got=1; } }
  if(!got) return 0;
  /* where roadways overlap, ease from one into the other so there is no ledge between them */
  { float sum=0,all=0; for(int k=0;k<n_deck;k++){ float hk,off; if(!deck_cover(k,x,z,&hk,&off)||fabsf(hk-*h)>2.0f) continue; float w=(deck[k].hw-off)*(deck[k].hw-off)+0.01f; sum+=w*hk; all+=w; } *h=sum/all; }
  return 1; }
/* does this stretch of street run along a deck (rather than cross under it)?  *ref gets the deck's height */
static int on_deck(float ax,float az,float bx,float bz,float*ref){
  float x=(ax+bx)*0.5f,z=(az+bz)*0.5f; if(!deck_cell(x,z)) return 0; float ux=bx-ax,uz=bz-az; int got=0; float best=3.0f;
  for(int k=0;k<n_deck;k++){ float h,off; if(!deck_cover(k,x,z,&h,&off)||off>best) continue;
    float vx=deck[k].bx-deck[k].ax,vz=deck[k].bz-deck[k].az; if(fabsf(ux*vx+uz*vz)<=0.9f*sqrtf((ux*ux+uz*uz)*(vx*vx+vz*vz))) continue;
    best=off; if(ref) *ref=h; got=1; }
  return got; }
/* real underpasses that the lidar left too tight: the street is dug down to give trucks room */
#define N_CUT 24
#define HEADROOM 3.8f
static struct { float x,z,y; } cut[N_CUT]; static int n_cut;
static void cut_prep(void){
  for(int i=0;i<N_LINES;i++){ const VLine*l=&vline[i]; if(l->kind==3||l->kind==4) continue;
    V3 first=lpt(l,0),last=lpt(l,l->n-1);
    for(int j=0;j+1<l->n;j++){ V3 a=lpt(l,j),b=lpt(l,j+1); float rx=b.x-a.x,rz=b.z-a.z;
      for(int k=0;k<n_deck&&n_cut<N_CUT;k++){ const VBridge*br=&deck[k]; float sx=br->bx-br->ax,sz=br->bz-br->az,den=rx*sz-rz*sx;
        if(fabsf(den)<0.5f*sqrtf((rx*rx+rz*rz)*(sx*sx+sz*sz))) continue;      /* running alongside, not across */
        float t=((br->ax-a.x)*sz-(br->az-a.z)*sx)/den,u=((br->ax-a.x)*rz-(br->az-a.z)*rx)/den; if(t<0||t>1||u<0||u>1) continue;
        /* it has to come out the far side: a street that only joins the bridge road is a junction */
        float h,off; if(deck_cover(k,first.x,first.z,&h,&off)||deck_cover(k,last.x,last.z,&h,&off)) continue;
        float x=a.x+rx*t,z=a.z+rz*t,y=br->ha+(br->hb-br->ha)*u,room=y-terrain_y(x,z); if(room<0.8f||room>=HEADROOM) continue;
        cut[n_cut].x=x; cut[n_cut].z=z; cut[n_cut].y=y-HEADROOM; n_cut++; } } } }
static float probe_y=1.0e9f;   /* height of whoever is asking solid_at(); parapets only stop things up on the deck */
void world_probe(float y){ probe_y=y; }
int oval_walls_off;
int oval_offset(float x,float z,float*d,float*nx,float*nz){
  float dx=x-OV_X,dz=z-OV_Z; if(fabsf(dx)>OV_A+18||fabsf(dz)>OV_B+18) return 0;
  float th=atan2f(dz/OV_B,dx/OV_A),c=cosf(th),s=sinf(th),ux=c/OV_A,uz=s/OV_B,l=sqrtf(ux*ux+uz*uz); ux/=l; uz/=l;
  *d=(dx-OV_A*c)*ux+(dz-OV_B*s)*uz; if(nx){ *nx=ux; *nz=uz; } return 1; }
/* progressive banking: about 5 degrees down the straights and 16 in the turns, steeper the higher you run */
float oval_bank(float x,float z){
  float d; if(!oval_offset(x,z,&d,0,0)||d<=-7.5f||d>=15.0f) return 0;
  float s=sinf(atan2f((z-OV_Z)/OV_B,(x-OV_X)/OV_A)),t=0.087f+0.20f*s*s,u=fminf(d+7.5f,15.0f),h=t*u*(0.7f+0.3f*u/15.0f);
  if(d>8.6f) h*=(15.0f-d)/6.4f; return h; }
int oval_gap(float x,float z){ float ax=1097.0f,az=4075.0f,dx=981.2f-ax,dz=4228.8f-az,t=((x-ax)*dx+(z-az)*dz)/(dx*dx+dz*dz); if(t<0||t>1) return 0; return hypotf(x-ax-dx*t,z-az-dz*t)<6.0f; }
static int oval_wall_at(float x,float z){ float d; if(!oval_offset(x,z,&d,0,0)) return 0; if(fabsf(d-OV_WALL_OUT)>0.45f&&fabsf(d+OV_WALL_IN)>0.45f) return 0; return !oval_gap(x,z); }
static float base_y(float x,float z);
/* solid things standing outside the building outlines (porches, steps, street furniture), gathered as each near square is built */
typedef struct { float x,z; int8_t ux,uz; uint8_t hl,hw; } Ob;   /* direction in 127ths, half sizes in 5 cm */
#define N_OB 700
static Ob ob_new[N_OB]; static int n_ob;
static void ob_box(float x,float z,float ux,float uz,float hl,float hw){ if(n_ob<N_OB) ob_new[n_ob++]=(Ob){x,z,(int8_t)(ux*127.0f),(int8_t)(uz*127.0f),(uint8_t)fminf(255.0f,hl*20.0f+0.5f),(uint8_t)fminf(255.0f,hw*20.0f+0.5f)}; }
static float road_level(float x,float z,float g);
static float gnd0(float x,float z){ return base_y(x,z)+oval_bank(x,z); }   /* the land itself */
/* what something at height y stands on: a deck if it is up there already, else the land below */
int rail_deck(float x,float z,float*h,float*off);   /* game.c: the train trestle */
float surf_y(float x,float z,float y){ float g=gnd0(x,z),h,off; if(deck_at(x,z,y,&h)&&h>g) g=h; if(rail_deck(x,z,&h,&off)&&y>h-1.5f&&h>g) g=h; return g; }
float ground_y(float x,float z){ return surf_y(x,z,1.0e9f); }
int world_under_deck(float x,float z){ float h; return deck_cell(x,z)&&deck_at(x,z,1.0e9f,&h)&&h-gnd0(x,z)>1.5f; }   /* a bridge passes overhead */
/* Streets are graded level from side to side: near a road the land takes the height found on the road's centre line,
   easing back to the natural slope further out. Pieces are looked up through a coarse grid. */
#define RB 32.0f
#define NRB 160
static uint32_t rb_at[NRB*NRB+1]; static uint16_t*rb_ix; static int16_t*rb_h; static int rb_state;   /* rb_h: each piece's two end heights in cm */
#define ROAD_FLAT 4.5f   /* level this far past the kerb (covers the sidewalk and one ground cell) */
#define ROAD_EASE 8.0f
static void road_bins(void){
  rb_state=1; if(npc>65535) return;   /* 1 = building: heights asked for meanwhile are the natural ones */
  bridge_prep(); static uint8_t skip[65536/8]; memset(skip,0,sizeof skip);
  for(int k=0;k<npc;k++) if(vline[pc[k].line].kind>2||on_deck(pc[k].ax,pc[k].az,pc[k].bx,pc[k].bz,0)) skip[k>>3]|=1<<(k&7);
  rb_h=malloc(npc*2*sizeof*rb_h); if(!rb_h) return;
  for(int k=0;k<npc;k++){ rb_h[k*2]=(int16_t)lroundf(terrain_y(pc[k].ax,pc[k].az)*100.0f); rb_h[k*2+1]=(int16_t)lroundf(terrain_y(pc[k].bx,pc[k].bz)*100.0f); }
  for(int pass=0;pass<2;pass++){
    for(int k=0;k<npc;k++){ if(skip[k>>3]>>(k&7)&1) continue; const Piece*p=&pc[k]; float r=vline[p->line].w_dm*0.05f+ROAD_FLAT+ROAD_EASE;
      int x0=clampc((int)((fminf(p->ax,p->bx)-r)/RB),NRB),x1=clampc((int)((fmaxf(p->ax,p->bx)+r)/RB),NRB),z0=clampc((int)((fminf(p->az,p->bz)-r)/RB),NRB),z1=clampc((int)((fmaxf(p->az,p->bz)+r)/RB),NRB);
      for(int j=z0;j<=z1;j++)for(int i=x0;i<=x1;i++){ if(pass==0) rb_at[j*NRB+i]++; else rb_ix[--rb_at[j*NRB+i]]=(uint16_t)k; } }
    if(pass==0){ uint32_t sum=0; for(int i=0;i<NRB*NRB;i++){ sum+=rb_at[i]; rb_at[i]=sum; } rb_at[NRB*NRB]=sum; rb_ix=malloc(sum*sizeof*rb_ix); if(!rb_ix) return; } }
  rb_state=2; }
static float road_level_at(float x,float z,float g);
static float road_level(float x,float z,float g){
  if(!rb_state) road_bins();
  return rb_state==2?road_level_at(x,z,g):g; }
static float road_level_at(float x,float z,float g){
  if(x<0||z<0||x>=RB*NRB||z>=RB*NRB) return g;
  int c=(int)(z/RB)*NRB+(int)(x/RB); float sw=0,sh=0,most=0;
  for(uint32_t q=rb_at[c];q<rb_at[c+1];q++){ const Piece*p=&pc[rb_ix[q]]; float w=vline[p->line].w_dm*0.05f,reach=w+ROAD_FLAT+ROAD_EASE;
    float dx=p->bx-p->ax,dz=p->bz-p->az,px=x-p->ax,pz=z-p->az,t=(px*dx+pz*dz)/(dx*dx+dz*dz+1e-6f); t=t<0?0:t>1?1:t; px-=dx*t; pz-=dz*t; float d2=px*px+pz*pz; if(d2>=reach*reach) continue;
    float d=sqrtf(d2),in=d<w+ROAD_FLAT?1.0f:(reach-d)/ROAD_EASE,off=d>w?d-w:0.0f,wt=in*in/(off*off+0.05f);
    sw+=wt; int k=rb_ix[q]*2; sh+=wt*(rb_h[k]+(rb_h[k+1]-rb_h[k])*t)*0.01f; if(in>most) most=in; }
  return sw>0?g+(sh/sw-g)*most:g; }
/* the land: where a deck is barely off the ground it is banked up to meet it, and underpasses are dug out */
/* The same corners are asked for over and over (six triangles meet at each), so remember recent answers. */
#define HC_N 4096
typedef struct { uint32_t x,z; float v; } Memo;
static Memo memo_land[HC_N],memo_lift[HC_N];
static void build_yield(void);
static inline Memo*memo_at(Memo*t,float x,float z,uint32_t*a,uint32_t*b){ memcpy(a,&x,4); memcpy(b,&z,4); return &t[((*a*2654435761u)^(*b*2246822519u))>>20]; }
static float base_y_at(float x,float z);
static float base_y(float x,float z){
  uint32_t a,b; Memo*m=memo_at(memo_land,x,z,&a,&b);
  if(m->x==a&&m->z==b&&(a|b)) return m->v;
  { static unsigned n; if(!(++n&7)) build_yield(); } float v=base_y_at(x,z); if(rb_state==2){ m->x=a; m->z=b; m->v=v; } return v; }
static float base_y_at(float x,float z){
  float g=road_level(x,z,terrain_y(x,z)),h;
  /* meet a low deck by banking the land up to it, and never let the land stick up through a roadway carried
     on one: a sloping bank at its end, or the grading of a higher road running close beside it */
  if(deck_at(x,z,g,&h)&&(h>g?h-g<=2.2f:g-h<=3.0f)) g=h;
  if(deck_cell(x,z)) for(int k=0;k<n_deck;k++){ const VBridge*br=&deck[k]; if((deck_join[k]&3)==3) continue;   /* ease the land into each free end */
    float dx=br->bx-br->ax,dz=br->bz-br->az,len=sqrtf(dx*dx+dz*dz)+1e-6f,px=x-br->ax,pz=z-br->az,u=(px*dx+pz*dz)/len,off=fabsf(px*dz-pz*dx)/len;
    if(off>br->hw) continue; float past=0,end=0; if(u<0&&!(deck_join[k]&1)){ past=-u; end=br->ha; } else if(u>len&&!(deck_join[k]&2)){ past=u-len; end=br->hb; } else continue;
    if(past<12.0f&&fabsf(end-g)<=2.6f) g+=(end-g)*(1.0f-past/12.0f); }
  for(int i=0;i<n_cut;i++){ float dx=x-cut[i].x,dz=z-cut[i].z; if(fabsf(dx)>40.0f||fabsf(dz)>40.0f) continue; float lim=cut[i].y+fmaxf(0.0f,sqrtf(dx*dx+dz*dz)-9.0f)*0.13f; if(lim<g) g=lim; }
  return g; }
extern const uint8_t bld_eave[N_BLD],bld_rise[N_BLD];   /* from lidar */
float building_h(int x,int y){ int b=inb(x,y)?bld_at((x+0.5f)*TS,(y+0.5f)*TS):-1; return b<0?0:bld_eave[b]?bld_eave[b]*0.1f:vbld[b].floors*3.3f; }
/* Streets win over footprints (bridges, breezeways); everything else is the exact outline. */
/* bridge parapets: a thin wall along each raised deck edge */
static int parapet_at(float x,float z){
  if(!deck_cell(x,z)) return 0;
  for(int k=0;k<n_deck;k++){ float h,off; if(!deck_cover(k,x,z,&h,&off)||off<deck[k].hw-0.9f) continue;
    if(probe_y>h-1.5f&&(probe_y<h+2.5f||probe_y>1.0e8f)&&h-terrain_y(x,z)>1.2f&&!deck_inside(x,z,h,k)) return 1; }
  return 0; }
int solid_at(float x,float z){ int tx=(int)floorf(x/TS),ty=(int)floorf(z/TS); if(!inb(tx,ty)) return 1; int g=MAP_GROUND(tx,ty);
  if(parapet_at(x,z)) return 1;
  if(probe_y<1.0e8f){ float h,off; if(rail_deck(x,z,&h,&off)&&probe_y>h-1.5f&&probe_y<h+2.5f) return off>3.85f&&h-terrain_y(x,z)>1.2f; }   /* on the trestle: its guard rails, and no river underfoot */
  if(probe_y<1.0e8f){ float h; if(deck_at(x,z,probe_y,&h)&&h-terrain_y(x,z)>0.3f&&probe_y<h+2.5f) return 0; }   /* up on a bridge: nothing below is in the way */ if(!oval_walls_off&&oval_wall_at(x,z)) return 1; if(g==T_ROAD||g==T_DIRT_TRACK) return 0; if(g==T_WATER0) return 1; return bld_at(x,z)>=0; }
const char *street_name_at(float x,float z){
  int cx=(int)(x/CH),cz=(int)(z/CH); float best=14.0f*14.0f; int name=0;
  for(int j=cz-1;j<=cz+1;j++)for(int i=cx-1;i<=cx+1;i++){ if(i<0||j<0||i>=NCH||j>=NCH) continue;
    for(int k=ch_piece[j][i];k>=0;k=pc[k].next){ const VLine*l=&vline[pc[k].line]; if(!l->name) continue;
      float dx=pc[k].bx-pc[k].ax,dz=pc[k].bz-pc[k].az,px=x-pc[k].ax,pz=z-pc[k].az,t=(px*dx+pz*dz)/(dx*dx+dz*dz+1e-6f); t=t<0?0:t>1?1:t; px-=dx*t; pz-=dz*t; float d=px*px+pz*pz; if(d<best){best=d;name=l->name;} } }
  return street_name[name]; }

/* ================= meshes ================= */
typedef struct { Vtx*v; int n,cap; int gnd,dev; float lift; } Bk;
static Vtx bk_discard[6];
static void build_yield(void);
static Vtx* bk_add(Bk*b,int k){ if(k>6) k=6; { static unsigned n; if(!(++n&7)) build_yield(); } if(b->n+k>b->cap){ int nc=b->cap?b->cap*2:256; while(nc<b->n+k)nc*=2; Vtx*nv=realloc(b->v,nc*sizeof(Vtx)); if(!nv){ free(b->v); b->v=NULL; b->cap=0; b->n=0; return bk_discard; } b->v=nv; b->cap=nc; } Vtx*r=b->v+b->n; b->n+=k; return r; }
static float curve_lift(float x,float z){ uint32_t a,b; Memo*m=memo_at(memo_lift,x,z,&a,&b);
  if(m->x==a&&m->z==b&&(a|b)) return m->v;
  float h=base_y(x,z),d=5.0f,c=(gnd0(x+d,z)+gnd0(x-d,z)+gnd0(x,z+d)+gnd0(x,z-d))*0.25f-h; if(c<0)c=-c; c*=0.6f; if(c>0.5f)c=0.5f;
  if(rb_state==2){ m->x=a; m->z=b; m->v=c; } return c; }
static int build_far;   /* a distant square is being built: skip the fine height work nobody could see from there */
static int tri_deck; static float tri_ref;   /* set while laying a street that is carried on a bridge, with that bridge's height */
static float tri_y(float x,float z){ float g=base_y(x,z); if(!tri_deck||!deck_cell(x,z)) return g;
  float near_=0,bd=4.0f,h,off; for(int k=0;k<n_deck;k++) if(deck_cover(k,x,z,&h,&off)&&fabsf(h-tri_ref)<bd){ bd=fabsf(h-tri_ref); near_=h; }   /* the deck this street is on */
  if(bd<4.0f&&deck_at(x,z,near_,&h)&&h>g) return h; return g; }
static void tri(Bk*b,V3 a,V3 bb,V3 c,uint32_t col,float uvs){
  if(b->gnd){ a.y+=tri_y(a.x,a.z); bb.y+=tri_y(bb.x,bb.z); c.y+=tri_y(c.x,c.z);
    if(b->lift>0&&b->dev&&!build_far){ /* painted layers ride a little higher where the ground curves; a function of position only, so shared corners never crack */
      a.y+=b->lift+curve_lift(a.x,a.z); bb.y+=b->lift+curve_lift(bb.x,bb.z); c.y+=b->lift+curve_lift(c.x,c.z); }
    else if(b->lift>0){ float up=b->lift+(build_far&&b->dev?0.12f:0.0f); a.y+=up; bb.y+=up; c.y+=up; } }
  Vtx*v=bk_add(b,3); v[0]=(Vtx){a.x*uvs,a.z*uvs,col,a.x,a.y,a.z}; v[1]=(Vtx){bb.x*uvs,bb.z*uvs,col,bb.x,bb.y,bb.z}; v[2]=(Vtx){c.x*uvs,c.z*uvs,col,c.x,c.y,c.z}; }
static void quad_uv(Bk*b,V3 a,V3 bb,V3 c,V3 d,float u0,float v0,float u1,float v1,uint32_t col){
  Vtx*v=bk_add(b,6); v[0]=(Vtx){u0,v1,col,a.x,a.y,a.z}; v[1]=(Vtx){u1,v1,col,bb.x,bb.y,bb.z}; v[2]=(Vtx){u1,v0,col,c.x,c.y,c.z}; v[3]=v[0]; v[4]=v[2]; v[5]=(Vtx){u0,v0,col,d.x,d.y,d.z}; }
static float tint[3]={1,1,1};
static uint32_t lit(int r,int g,int b,float k){ int R=r*k*tint[0],G=g*k*tint[1],B=b*k*tint[2]; return RGBA(R>255?255:R,G>255?255:G,B>255?255:B,255); }

enum { G_GRASS, G_PAVE, G_ROCK, G_WATER, G_SHORE, G_WALK, G_ROAD, G_DIRT, G_PAINT, G_RAIL, G_N };
enum { S_FLAT=36, S_WMETAL, S_RSHINGLE, S_RMETAL, S_RCLAY, S_WALLPHOTO, S_SIGNPHOTO, S_MWALL, S_MSIGN, S_OWALL, S_OSIGN, S_OAWN, S_CWALL, S_CSIGN, S_GLYPH, S_FOUND, S_STEP, S_N };   /* 0..35 facade (style*2+groundfloor), then untextured, metal wall, and three roof materials */
#define NBK (G_N+S_N+1)
typedef struct { Bk g[G_N], s[S_N+1]; } Scratch;
typedef struct { int key, lod, tintk, used, total; Vtx *buf; int off[NBK], cnt[NBK]; Ob *ob; int nob; float ox, oz; } Chunk;
#define NCACHE 160
/* a PSP-2000 or later (and an emulator) keeps far more of the town in memory than an original PSP can */
extern int cine_hi;
#define CHUNK_BYTES ((cine_hi?16:6)*1024*1024)
static Chunk cache[NCACHE]; static Scratch sc; static int frame_no; static long cache_bytes;
static void drop(Chunk*c){ free(c->ob); c->ob=NULL; c->nob=0; cache_bytes-=c->total; free(c->buf); c->buf=NULL; c->total=0; memset(c->cnt,0,sizeof c->cnt); c->used=0; }
static int drop_oldest(const Chunk*keep){ Chunk*o=NULL; for(int i=0;i<NCACHE;i++){ Chunk*k=&cache[i]; if(k==keep||!k->used||k->used==frame_no) continue; if(!o||k->used<o->used) o=k; } if(!o) return 0; drop(o); return 1; }

/* a strip along a piece, cut so no triangle is large (the PSP drops oversized ones near the camera) */
static void strip(Bk*b,const Piece*p,float off,float half,uint32_t col,float uvs,float step,float from,float to){
  float dx=p->bx-p->ax,dz=p->bz-p->az,len=sqrtf(dx*dx+dz*dz); if(len<0.05f) return; dx/=len; dz/=len; float nx=-dz,nz=dx;
  if(to>len)to=len; if(from<0)from=0; if(to<=from) return;
  int m=(int)((to-from)/step)+1, w=(int)(half*2/step)+1;
  for(int s=0;s<m;s++){ float t0=from+(to-from)*s/m,t1=from+(to-from)*(s+1)/m;
    for(int j=0;j<w;j++){ float o0=off-half+2*half*j/w,o1=off-half+2*half*(j+1)/w;
      V3 a=v3(p->ax+dx*t0+nx*o0,0,p->az+dz*t0+nz*o0),bb=v3(p->ax+dx*t1+nx*o0,0,p->az+dz*t1+nz*o0),c=v3(p->ax+dx*t1+nx*o1,0,p->az+dz*t1+nz*o1),d=v3(p->ax+dx*t0+nx*o1,0,p->az+dz*t0+nz*o1);
      tri(b,a,bb,c,col,uvs); tri(b,a,c,d,col,uvs); } } }
/* the round ends that join one stretch of road to the next: two stretches share each joint, so draw it once */
#define JOINT_N 160
static struct { const Bk*b; float x,z,r; int deck; } joint[JOINT_N]; static int n_joint;
static void disc(Bk*b,float x,float z,float r,uint32_t col,float uvs){
  for(int i=0;i<n_joint;i++) if(joint[i].b==b&&joint[i].x==x&&joint[i].z==z&&joint[i].r>=r&&joint[i].deck==tri_deck) return;
  if(n_joint<JOINT_N){ joint[n_joint].b=b; joint[n_joint].x=x; joint[n_joint].z=z; joint[n_joint].r=r; joint[n_joint].deck=tri_deck; n_joint++; }
  int n=build_far?8:16;
  for(int i=0;i<n;i++){ float a0=i*6.2831853f/n,a1=(i+1)*6.2831853f/n; tri(b,v3(x,0,z),v3(x+cosf(a0)*r,0,z+sinf(a0)*r),v3(x+cosf(a1)*r,0,z+sinf(a1)*r),col,uvs); } }

static void roof_tri(Bk*b,V3 a,V3 bb,V3 c,uint32_t col,int depth){
  float ab=v3len(v3sub(bb,a)),bc=v3len(v3sub(c,bb)),ca=v3len(v3sub(a,c)); float mx=fmaxf(ab,fmaxf(bc,ca));
  if(mx<=9.0f||depth>6){ tri(b,a,bb,c,col,0.25f); return; }
  if(ab==mx){ V3 m=v3mul(v3add(a,bb),0.5f); roof_tri(b,a,m,c,col,depth+1); roof_tri(b,m,bb,c,col,depth+1); }
  else if(bc==mx){ V3 m=v3mul(v3add(bb,c),0.5f); roof_tri(b,a,bb,m,col,depth+1); roof_tri(b,a,m,c,col,depth+1); }
  else { V3 m=v3mul(v3add(c,a),0.5f); roof_tri(b,a,bb,m,col,depth+1); roof_tri(b,m,bb,c,col,depth+1); } }

static int street_side(float x,float z,float nx,float nz){
  for(float d=3;d<=11;d+=2.5f){ int tx=(int)((x+nx*d)/TS),tz=(int)((z+nz*d)/TS); if(!inb(tx,tz)) return 0; if(MAP_HT(tx,tz)) return 0; int g=MAP_GROUND(tx,tz); if(g==T_ROAD||g==T_WALK) return 1; }
  return 0; }

static void box(Bk*b,float x,float y,float z,float hx,float hy,float hz,uint32_t c,uint32_t c2);
/* ---------------- downtown landmarks, modelled by hand ----------------
   Footprints are matched by position (county GIS addresses): 1 and 3 West Market St, 16 West Market St,
   17 North Main St, 6 South Main St. Details follow written descriptions; exact colours are estimates. */
typedef struct { Bk*b; V3 o,r,f; float k; } Face;   /* a wall seen from outside: origin at its left end, r = right, f = out */
static V3 fpt(const Face*w,float u,float y,float d){ return v3(w->o.x+w->r.x*u+w->f.x*d,y,w->o.z+w->r.z*u+w->f.z*d); }
/* rectangle on a wall, cut into pieces small enough for the PSP */
static void frect(const Face*w,float u0,float u1,float y0,float y1,float d,uint32_t col){
  int nu=(int)((u1-u0)/4.5f)+1,ny=(int)((y1-y0)/4.5f)+1;
  for(int i=0;i<nu;i++)for(int j=0;j<ny;j++){ float a=u0+(u1-u0)*i/nu,e=u0+(u1-u0)*(i+1)/nu,c=y0+(y1-y0)*j/ny,g=y0+(y1-y0)*(j+1)/ny;
    quad_uv(w->b,fpt(w,a,c,d),fpt(w,e,c,d),fpt(w,e,g,d),fpt(w,a,g,d),0,0,0,0,col); } }
static void fphoto(const Face*w,Bk*bk,float u0,float u1,float y0,float y1,float d,float s0,float t0,float s1,float t1,uint32_t col){
  int nu=(int)((u1-u0)/3.0f)+1,ny=(int)((y1-y0)/3.0f)+1;
  for(int i=0;i<nu;i++)for(int j=0;j<ny;j++){ float a=(float)i/nu,e=(float)(i+1)/nu,c=(float)j/ny,g=(float)(j+1)/ny;   /* c,g: from the bottom */
    quad_uv(bk,fpt(w,u0+(u1-u0)*a,y0+(y1-y0)*c,d),fpt(w,u0+(u1-u0)*e,y0+(y1-y0)*c,d),fpt(w,u0+(u1-u0)*e,y0+(y1-y0)*g,d),fpt(w,u0+(u1-u0)*a,y0+(y1-y0)*g,d),
      s0+(s1-s0)*a,t1+(t0-t1)*g,s0+(s1-s0)*e,t1+(t0-t1)*c,col); } }
static void fslab(const Face*w,float u0,float u1,float y0,float y1,float d,uint32_t top,uint32_t front){   /* ledge, awning, marquee */
  frect(w,u0,u1,y0,y1,d,front);
  quad_uv(w->b,fpt(w,u0,y1,0),fpt(w,u1,y1,0),fpt(w,u1,y1,d),fpt(w,u0,y1,d),0,0,0,0,top);
  quad_uv(w->b,fpt(w,u0,y0,0),fpt(w,u1,y0,0),fpt(w,u1,y0,d),fpt(w,u0,y0,d),0,0,0,0,front);
  quad_uv(w->b,fpt(w,u0,y0,0),fpt(w,u0,y0,d),fpt(w,u0,y1,d),fpt(w,u0,y1,0),0,0,0,0,front);
  quad_uv(w->b,fpt(w,u1,y0,d),fpt(w,u1,y0,0),fpt(w,u1,y1,0),fpt(w,u1,y1,d),0,0,0,0,front); }
static void fwin(const Face*w,float uc,float y0,float wd,float ht,float d,uint32_t frame,uint32_t glass,int arch){
  float a=uc-wd*0.5f,e=uc+wd*0.5f,y1=y0+ht;
  frect(w,a-0.12f,e+0.12f,y0-0.14f,y1+0.1f,d,frame); frect(w,a,e,y0,y1,d+0.05f,glass);
  frect(w,uc-0.035f,uc+0.035f,y0,y1,d+0.09f,frame); frect(w,a,e,y0+ht*0.5f-0.035f,y0+ht*0.5f+0.035f,d+0.09f,frame);
  if(arch) for(int i=0;i<4;i++){ float t0=3.14159f*i/4,t1=3.14159f*(i+1)/4,R=wd*0.5f,Q=R+0.14f;
    tri(w->b,fpt(w,uc,y1,d+0.05f),fpt(w,uc+cosf(t0)*R,y1+sinf(t0)*R,d+0.05f),fpt(w,uc+cosf(t1)*R,y1+sinf(t1)*R,d+0.05f),glass,0);
    quad_uv(w->b,fpt(w,uc+cosf(t0)*R,y1+sinf(t0)*R,d+0.08f),fpt(w,uc+cosf(t0)*Q,y1+sinf(t0)*Q,d+0.08f),fpt(w,uc+cosf(t1)*Q,y1+sinf(t1)*Q,d+0.08f),fpt(w,uc+cosf(t1)*R,y1+sinf(t1)*R,d+0.08f),0,0,0,0,frame); } }
/* a regular prism (columns, tower drums) and a pointed cap (domes) */
static void prism(Bk*b,float x,float z,float y0,float y1,float r0,float r1,int n,float a0,uint32_t c,uint32_t c2){
  for(int i=0;i<n;i++){ float t=a0+6.28318f*i/n,u=a0+6.28318f*(i+1)/n;
    V3 A=v3(x+cosf(t)*r0,y0,z+sinf(t)*r0),B=v3(x+cosf(u)*r0,y0,z+sinf(u)*r0),C=v3(x+cosf(u)*r1,y1,z+sinf(u)*r1),D=v3(x+cosf(t)*r1,y1,z+sinf(t)*r1);
    quad_uv(b,A,B,C,D,0,0,0,0,(i&1)?c:c2); tri(b,D,C,v3(x,y1,z),c,0); } }
/* gable roof over a rectangle running back from a front wall */
static void gable_roof(const Face*w,float u0,float u1,float back,float H,float rise,uint32_t ca,uint32_t cb,uint32_t pedi){
  float um=(u0+u1)*0.5f; int n=(int)(back/4.5f)+1;
  for(int i=0;i<n;i++){ float d0=-back*i/n,d1=-back*(i+1)/n;
    quad_uv(w->b,fpt(w,u0,H,d0),fpt(w,um,H+rise,d0),fpt(w,um,H+rise,d1),fpt(w,u0,H,d1),0,0,0,0,ca);
    quad_uv(w->b,fpt(w,um,H+rise,d0),fpt(w,u1,H,d0),fpt(w,u1,H,d1),fpt(w,um,H+rise,d1),0,0,0,0,cb); }
  tri(w->b,fpt(w,u0,H,0),fpt(w,u1,H,0),fpt(w,um,H+rise,0),pedi,0); tri(w->b,fpt(w,u1,H,-back),fpt(w,u0,H,-back),fpt(w,um,H+rise,-back),pedi,0); }

enum { LM_COURT, LM_WARD, LM_WOLLNER, LM_MCCOY, LM_EMBASSY, LM_MILLER, LM_OIP_R, LM_OIP_L, LM_COLEMAN, LM_N };
static const struct { float x,z,fx,fz; } lm_at[LM_N]={ {-10.6f,-8.0f,0.6f,0.8f}, {-26.0f,2.9f,0.6f,0.8f}, {6.7f,65.4f,-0.62f,-0.78f}, {-3.7f,-65.0f,-0.78f,0.62f}, {55.0f,71.7f,0.79f,-0.61f}, {-36.3f,119.2f,-0.65f,-0.76f}, {129.5f,-19.4f,-0.62f,-0.78f}, {139.1f,-21.5f,-0.62f,-0.78f}, {2.2f,89.4f,-0.63f,-0.776f} };

static void build_landmark(Scratch*c,const VBld*b,int near,int id){
  Bk*B=&c->s[S_FLAT]; int night=tint[0]<0.62f;
  V3 P[32]; int n=0; int nv=b->nv>28?28:b->nv;
  double ar2=0; for(int i=0;i<nv;i++){ V3 p=bpt(b,i),q=bpt(b,(i+1)%nv); ar2+=(double)p.x*q.z-(double)q.x*p.z; } int rev=ar2<0;
  for(int i=0;i<nv;i++) P[n++]=rev?bpt(b,(nv-i)%nv):bpt(b,i);
  if(id==LM_WOLLNER){ /* cut the corner that looks onto the square */
    float sx=MAP_W*TS*0.5f,sz=MAP_H*TS*0.5f; int best=0; for(int i=1;i<n;i++) if(hypotf(P[i].x-sx,P[i].z-sz)<hypotf(P[best].x-sx,P[best].z-sz)) best=i;
    V3 C=P[best],A=P[(best+n-1)%n],D=P[(best+1)%n]; V3 a=v3add(C,v3mul(v3norm(v3sub(A,C)),2.2f)),d=v3add(C,v3mul(v3norm(v3sub(D,C)),2.2f));
    for(int i=n;i>best+1;i--) P[i]=P[i-1]; P[best]=a; P[best+1]=d; n++; }
  static const float HT[LM_N]={10.8f,9.8f,12.6f,7.2f,11.0f,9.3f,10.6f,10.6f,14.5f};
  static const uint8_t WALL[LM_N][3]={{152,70,54},{198,166,114},{146,60,46},{164,86,62},{112,62,46},{160,116,80},{194,162,108},{194,162,108},{228,220,200}};
  float H=HT[id];
  uint32_t white=lit(236,232,220,1), cream=lit(226,212,176,1), stone=lit(168,162,150,1), dark=lit(44,40,40,1);
  uint32_t glass=night?RGBA(236,196,108,255):lit(58,74,96,1), roof=lit(72,72,80,1), roof2=lit(96,94,100,1);
  /* front wall: the outermost long edge facing the right way */
  float fx=lm_at[id].fx,fz=lm_at[id].fz,best=-1e9f; int fe=0;
  for(int i=0;i<n;i++){ V3 p=P[i],q=P[(i+1)%n]; float dx=q.x-p.x,dz=q.z-p.z,len=hypotf(dx,dz); if(len<4) continue;
    if((dz/len)*fx+(-dx/len)*fz<0.7f) continue; float d=(p.x+q.x)*0.5f*fx+(p.z+q.z)*0.5f*fz; if(d>best){ best=d; fe=i; } }
  Face F; float FW;
  { V3 p=P[fe],q=P[(fe+1)%n]; float dx=q.x-p.x,dz=q.z-p.z,len=hypotf(dx,dz); F.b=B; F.o=q; F.r=v3(-dx/len,0,-dz/len); F.f=v3(dz/len,0,-dx/len); FW=len; }
  if(id>=LM_EMBASSY){ float fl=hypotf(fx,fz),ox=fx/fl,oz=fz/fl,rx=oz,rz=-ox; float dmax=-1e9f; for(int i=0;i<n;i++) dmax=fmaxf(dmax,P[i].x*ox+P[i].z*oz);
    float lo=1e9f,hi=-1e9f; for(int i=0;i<n;i++) if(P[i].x*ox+P[i].z*oz>dmax-4.0f){ float t=P[i].x*rx+P[i].z*rz; lo=fminf(lo,t); hi=fmaxf(hi,t); }
    F.o=v3(rx*lo+ox*(dmax+0.1f),0,rz*lo+oz*(dmax+0.1f)); F.r=v3(rx,0,rz); F.f=v3(ox,0,oz); FW=hi-lo; if(id==LM_EMBASSY) H=FW*0.53f; }
  if(id==LM_OIP_R||id==LM_OIP_L){ float mx0=MAP_W*TS*0.5f,mz0=MAP_H*TS*0.5f,ax=mx0+123.3f,az=mz0-49.5f,ex=mx0+109.1f,ez=mz0-38.4f,len=hypotf(ex-ax,ez-az),rx=(ex-ax)/len,rz=(ez-az)/len,cut=len*0.517f;
    float from=id==LM_OIP_L?0:cut; F.r=v3(rx,0,rz); F.f=v3(-rz,0,rx); F.o=v3(ax+rx*from-rz*0.15f,0,az+rz*from+rx*0.15f); FW=id==LM_OIP_L?cut:len-cut; }
  /* walls and the dressing that runs all the way round */
  for(int i=0;i<n;i++){ V3 p=P[i],q=P[(i+1)%n]; float dx=q.x-p.x,dz=q.z-p.z,len=hypotf(dx,dz); if(len<0.3f) continue;
    Face w={B,q,v3(-dx/len,0,-dz/len),v3(dz/len,0,-dx/len),0};
    float sh=0.80f+0.20f*fabsf(w.f.x*0.45f+w.f.z*0.89f);
    uint32_t wc=lit(WALL[id][0],WALL[id][1],WALL[id][2],sh);
    frect(&w,0,len,0,H+(id==LM_COURT||id==LM_MCCOY?0:0.7f),0,wc);
    if(id==LM_COURT){ frect(&w,0,len,H-0.75f,H,0.12f,white); frect(&w,0,len,0,0.6f,0.08f,stone); }
    else if(id==LM_WARD) frect(&w,0,len,H+0.45f,H+0.7f,0.12f,cream);
    else if(id==LM_WOLLNER){ frect(&w,0,len,0,0.95f,0.14f,stone); frect(&w,0,len,H-0.7f,H,0.3f,lit(78,96,82,1));
      if(near){ for(float u=0.25f;u<len-0.2f;u+=0.55f) frect(&w,u,u+0.22f,H-0.95f,H-0.7f,0.28f,lit(78,96,82,1));       /* dentils */
        for(float u=0.1f;u<len-0.6f;u+=1.3f) frect(&w,u,u+0.7f,H+0.7f,H+1.1f,0,wc); } }                              /* crenellated parapet */
    else if(id==LM_EMBASSY) frect(&w,0,len,H,H+0.3f,0.14f,cream);
    else if(id==LM_MILLER) frect(&w,0,len,H+0.45f,H+0.7f,0.12f,stone);
    else if(id==LM_OIP_R||id==LM_OIP_L||id==LM_COLEMAN) frect(&w,0,len,H+0.45f,H+0.7f,0.12f,cream);
    if(!near||len<2.6f) continue;
    int bays=(int)(len/(id==LM_WARD?4.0f:id==LM_COURT?3.6f:3.1f)); if(bays<1) bays=1; float bw=len/bays;
    for(int k=0;k<bays;k++){ float u=(k+0.5f)*bw;
      if(id==LM_COURT){ fwin(&w,u,1.3f,1.25f,2.3f,0.04f,white,glass,0); frect(&w,u-0.13f,u+0.13f,3.6f,4.0f,0.12f,white);   /* keystone */
        fwin(&w,u,5.4f,1.25f,2.0f,0.04f,white,glass,1); }
      else if(id==LM_WARD){ frect(&w,k*bw,k*bw+0.45f,0,H+0.7f,0.22f,lit(212,182,130,sh)); frect(&w,k*bw,k*bw+0.45f,H+0.7f,H+1.05f,0.26f,cream);
        frect(&w,u-bw*0.34f,u+bw*0.34f,0.3f,3.0f,0.05f,glass); frect(&w,u-0.04f,u+0.04f,0.3f,3.0f,0.09f,dark);
        fslab(&w,u-bw*0.38f,u+bw*0.38f,3.05f,3.45f,0.9f,lit(40,104,66,1),lit(30,84,52,1));                            /* green awning */
        fwin(&w,u,4.0f,bw*0.55f,1.0f,0.05f,dark,glass,0);                                                            /* mezzanine */
        frect(&w,u-bw*0.36f,u+bw*0.36f,5.25f,6.25f,0.1f,lit(96,140,128,1));                                           /* glazed tile, diamond motif */
        tri(B,fpt(&w,u-0.55f,5.75f,0.14f),fpt(&w,u,5.32f,0.14f),fpt(&w,u+0.55f,5.75f,0.14f),cream,0);
        tri(B,fpt(&w,u-0.55f,5.75f,0.14f),fpt(&w,u+0.55f,5.75f,0.14f),fpt(&w,u,6.18f,0.14f),cream,0);
        fslab(&w,u-bw*0.33f,u+bw*0.33f,6.4f,10.3f,0.35f,cream,lit(198,166,114,sh));                                   /* two-storey bay */
        fwin(&w,u,6.7f,bw*0.48f,1.5f,0.38f,dark,glass,0); fwin(&w,u,8.6f,bw*0.48f,1.4f,0.38f,dark,glass,0); }
      else if(id==LM_WOLLNER){ frect(&w,u-bw*0.46f,u+bw*0.46f,0.95f,3.5f,0.08f,lit(112,76,46,1));                      /* wood storefront */
        frect(&w,u-bw*0.36f,u+bw*0.36f,1.25f,3.05f,0.12f,glass); fslab(&w,u-bw*0.5f,u+bw*0.5f,3.5f,3.85f,0.3f,lit(140,100,64,1),lit(112,76,46,1));
        fwin(&w,u,4.7f,1.15f,1.75f,0.04f,stone,glass,1); fwin(&w,u,8.0f,1.15f,1.45f,0.04f,stone,glass,1); }
      else if(id==LM_MCCOY){ int door=(i==fe&&k==0); if(door){ frect(&w,u-0.75f,u+0.75f,0,2.75f,0.06f,white); frect(&w,u-0.55f,u+0.55f,0,2.35f,0.1f,lit(52,70,60,1)); }
        else fwin(&w,u,1.0f,0.95f,1.7f,0.04f,white,glass,0);
        fwin(&w,u,4.2f,0.95f,1.6f,0.04f,white,glass,0);
        frect(&w,u-0.95f,u-0.62f,4.2f,5.8f,0.06f,dark); frect(&w,u+0.62f,u+0.95f,4.2f,5.8f,0.06f,dark); }
      else if(id==LM_COLEMAN){ if(i!=fe) for(int r=0;r<3;r++) fwin(&w,u,4.9f+3.3f*r,1.0f,1.9f,0.04f,lit(128,52,44,1),glass,r<2); }
      else if(i!=fe){ fwin(&w,u,6.0f,1.0f,1.8f,0.04f,cream,glass,0); } } }
  /* roofs */
  for(int t=0;t<b->nt;t++){ V3 p[3]; for(int k=0;k<3;k++){ p[k]=bpt(b,vbld_tri[(b->t+t)*3+k]); p[k].y=H-0.02f; } tri(B,p[0],p[1],p[2],roof,0); }
  float mid=FW*0.5f;
  if(id==LM_COURT){
    gable_roof(&F,-0.2f,FW+0.2f,30,H,2.5f,roof,roof2,white);
    float pd=2.3f;                                                              /* portico: four Ionic columns under a pediment */
    for(int s=0;s<3;s++) fslab(&F,0.2f,FW-0.2f,0.18f*s,0.18f*(s+1),pd+0.9f-0.35f*s,stone,stone);
    for(int k=0;k<4;k++){ float u=0.9f+(FW-1.8f)*k/3.0f; V3 q=fpt(&F,u,0,pd);
      prism(B,q.x,q.z,0.54f,H-1.5f,0.38f,0.31f,near?8:5,0,white,lit(206,202,192,1));
      if(near){ prism(B,q.x,q.z,0.54f,0.8f,0.5f,0.5f,6,0,white,white); box(B,q.x,H-1.38f,q.z,0.45f,0.14f,0.45f,white,white); } }
    fslab(&F,0.1f,FW-0.1f,H-1.25f,H,pd+0.45f,white,white);
    tri(B,fpt(&F,0.0f,H,pd+0.5f),fpt(&F,FW,H,pd+0.5f),fpt(&F,mid,H+2.7f,pd+0.5f),white,0);
    tri(B,fpt(&F,1.0f,H+0.25f,pd+0.55f),fpt(&F,FW-1.0f,H+0.25f,pd+0.55f),fpt(&F,mid,H+2.2f,pd+0.55f),lit(206,202,192,1),0);
    quad_uv(B,fpt(&F,0,H,0),fpt(&F,0,H,pd+0.5f),fpt(&F,mid,H+2.7f,pd+0.5f),fpt(&F,mid,H+2.7f,0),0,0,0,0,roof);
    quad_uv(B,fpt(&F,mid,H+2.7f,0),fpt(&F,mid,H+2.7f,pd+0.5f),fpt(&F,FW,H,pd+0.5f),fpt(&F,FW,H,0),0,0,0,0,roof2);
    for(int s=-1;s<=1;s++){ float u=mid+s*3.3f; if(s){ fwin(&F,u,1.3f,1.25f,2.3f,0.04f,white,glass,0); fwin(&F,u,5.4f,1.25f,2.0f,0.04f,white,glass,1); } }
    frect(&F,mid-1.0f,mid+1.0f,0.5f,3.6f,0.1f,white); frect(&F,mid-0.7f,mid+0.7f,0.54f,3.1f,0.14f,lit(84,52,34,1));
    tri(B,fpt(&F,mid-1.2f,3.6f,0.18f),fpt(&F,mid+1.2f,3.6f,0.18f),fpt(&F,mid,4.3f,0.18f),white,0);
    fwin(&F,mid,5.4f,1.25f,2.0f,0.04f,white,glass,1);
    /* three-tier tower: plain base, clock stage, hexagonal cupola with a silvered dome */
    V3 T=fpt(&F,mid,0,-5.0f); float a0=atan2f(F.f.z,F.f.x)+0.7854f;
    prism(B,T.x,T.z,H,H+3.00f,3.1f,3.1f,4,a0,white,lit(214,210,198,1));
    prism(B,T.x,T.z,H+3.00f,H+3.26f,3.4f,3.4f,4,a0,stone,stone);
    prism(B,T.x,T.z,H+3.26f,H+5.70f,2.6f,2.6f,4,a0,white,lit(214,210,198,1));
    prism(B,T.x,T.z,H+5.70f,H+6.00f,3.0f,3.0f,4,a0,stone,stone);
    for(int k=0;k<4;k++){ float t=a0+0.7854f+1.5708f*k; Face cf={B,v3(T.x,0,T.z),v3(sinf(t),0,-cosf(t)),v3(cosf(t),0,sinf(t)),0}; float ap=2.6f*0.7071f+0.06f, yc=H+4.50f;
      for(int s=0;s<8;s++){ float t0=6.28318f*s/8,t1=6.28318f*(s+1)/8; tri(B,fpt(&cf,0,yc,ap),fpt(&cf,cosf(t0)*1.05f,yc+sinf(t0)*1.05f,ap),fpt(&cf,cosf(t1)*1.05f,yc+sinf(t1)*1.05f,ap),lit(250,248,238,1),0); }
      frect(&cf,-0.06f,0.06f,yc,yc+0.8f,ap+0.05f,dark); frect(&cf,0,0.6f,yc-0.06f,yc+0.06f,ap+0.05f,dark);
      frect(&cf,-ap,-ap+0.3f,H+3.26f,H+5.70f,ap,stone); frect(&cf,ap-0.3f,ap,H+3.26f,H+5.70f,ap,stone); }
    prism(B,T.x,T.z,H+6.00f,H+7.65f,1.6f,1.6f,6,0,white,lit(120,120,130,1));
    prism(B,T.x,T.z,H+7.65f,H+7.88f,1.95f,1.95f,6,0,stone,stone);
    { uint32_t sv=lit(206,212,220,1),sv2=lit(166,172,184,1); prism(B,T.x,T.z,H+7.88f,H+8.55f,1.75f,1.35f,6,0,sv,sv2); prism(B,T.x,T.z,H+8.55f,H+9.07f,1.35f,0.6f,6,0,sv,sv2); prism(B,T.x,T.z,H+9.07f,H+9.38f,0.6f,0.1f,6,0,sv,sv2);
      box(B,T.x,H+9.90f,T.z,0.07f,0.7f,0.07f,dark,dark); } }
  else if(id==LM_WARD){
    fslab(&F,mid-3.2f,mid+3.2f,H+0.7f,H+2.1f,0.2f,cream,lit(198,166,114,1));                 /* raised centre of the parapet */
    frect(&F,mid-2.6f,mid+2.6f,H+1.0f,H+1.35f,0.24f,lit(96,140,128,1));
    /* the "Spirit of Progress": a figure holding up a torch */
    frect(&F,mid-0.3f,mid+0.3f,H+1.5f,H+2.9f,0.3f,white); frect(&F,mid-0.18f,mid+0.18f,H+2.9f,H+3.3f,0.3f,white);
    tri(B,fpt(&F,mid+0.2f,H+2.6f,0.32f),fpt(&F,mid+0.9f,H+3.6f,0.32f),fpt(&F,mid+0.35f,H+2.3f,0.32f),white,0);
    tri(B,fpt(&F,mid+0.75f,H+3.55f,0.34f),fpt(&F,mid+1.15f,H+3.55f,0.34f),fpt(&F,mid+0.95f,H+4.1f,0.34f),lit(250,160,40,1),0); }
  else if(id==LM_WOLLNER){
    for(int i=0;i<n;i++){ V3 p=P[i],q=P[(i+1)%n]; float dx=q.x-p.x,dz=q.z-p.z,len=hypotf(dx,dz); if(len<2.6f||len>3.6f) continue;     /* pediment and door on the cut corner */
      Face w={B,q,v3(-dx/len,0,-dz/len),v3(dz/len,0,-dx/len),0};
      tri(B,fpt(&w,0,H,0.34f),fpt(&w,len,H,0.34f),fpt(&w,len*0.5f,H+1.9f,0.34f),lit(78,96,82,1),0);
      frect(&w,len*0.5f-0.7f,len*0.5f+0.7f,0,3.0f,0.17f,lit(112,76,46,1)); frect(&w,len*0.5f-0.45f,len*0.5f+0.45f,0.2f,2.5f,0.21f,glass); break; } }
  else if(id==LM_MCCOY){
    gable_roof(&F,0,FW,13,H,2.6f,roof,roof2,lit(164,86,62,0.9f));
    for(float d=-2.0f;d>-13;d-=9.0f){ V3 q=fpt(&F,FW*0.5f,0,d); box(B,q.x,H+2.9f,q.z,0.45f,0.9f,0.45f,lit(140,66,48,1),lit(112,52,38,1)); } }
  else if(id==LM_OIP_R||id==LM_OIP_L){   /* one storefront across two county parcels: each draws its share */
    extern const float oip_at[5];
    uint32_t pc=night?RGBA(196,188,178,255):lit(255,255,255,1.0f);
    float share=0.517f, s0=id==LM_OIP_L?0:share, s1=id==LM_OIP_L?share:1.0f, top=H+0.7f;   /* share of the whole front held by the left half */
    fphoto(&F,&c->s[S_OWALL],0,FW,0,top,0.03f,s0,0,s1,1,pc);
    /* striped awning sloping out over the sidewalk */
    float ya=top*oip_at[4], yb=ya-1.35f, d=1.7f; Bk*AW=&c->s[S_OAWN];
    for(int k=0;k<4;k++){ float a=FW*k/4,e=FW*(k+1)/4,u0=s0+(s1-s0)*k/4,u1=s0+(s1-s0)*(k+1)/4;
      quad_uv(AW,fpt(&F,a,yb,d),fpt(&F,e,yb,d),fpt(&F,e,ya,0.05f),fpt(&F,a,ya,0.05f),u0,0,u1,1,pc);
      quad_uv(AW,fpt(&F,a,yb-0.3f,d),fpt(&F,e,yb-0.3f,d),fpt(&F,e,yb,d),fpt(&F,a,yb,d),u0,0,u1,1,pc); }
    { float u=id==LM_OIP_L?0.02f:FW-0.02f; uint32_t end=lit(170,130,88,1); tri(B,fpt(&F,u,yb,d),fpt(&F,u,yb,0),fpt(&F,u,ya,0.05f),end,0); }
    /* the sign board, a little proud of the wall; the right half draws all of it */
    if(id==LM_OIP_R){ float whole=FW/(1.0f-share); fphoto(&F,&c->s[S_OSIGN],whole*(oip_at[0]-share),whole*(oip_at[1]-share),top*oip_at[2],top*oip_at[3],0.22f,0,0,1,1,night?RGBA(230,224,206,255):pc); } }
  else if(id==LM_MILLER){   /* front, marquee and lettering from a photograph */
    uint32_t pc=night?RGBA(206,198,188,255):lit(255,255,255,1.0f), glow=night?RGBA(255,250,238,255):lit(255,255,255,1.0f);
    float pw=fminf(18.0f,FW), x0=(FW-pw)*0.5f, sx=pw/554.0f, sy=H/395.0f, top=H+0.7f;
    Bk*WB=&c->s[S_MWALL],*SB=&c->s[S_MSIGN];
    fphoto(&F,WB,x0,x0+pw,0,H,0.03f,0,0,1,1,pc); fphoto(&F,WB,x0,x0+pw,H,top,0.03f,0,0,1,0.06f,pc);
    for(int side=0;side<2;side++){ float a=side?x0+pw:0, e=side?FW:x0; if(e-a<0.3f) continue;   /* the rest of the block: repeat the plain bay at the left of the photo */
      int m=(int)((e-a)/2.3f)+1; for(int k=0;k<m;k++){ float p0=a+(e-a)*k/m,p1=a+(e-a)*(k+1)/m; fphoto(&F,WB,p0,p1,0,H,0.03f,0,0,66.0f/554,1,pc); fphoto(&F,WB,p0,p1,H,top,0.03f,0,0,66.0f/554,0.06f,pc); } }
    float md=2.5f, mu0=x0+70*sx, mu1=x0+456*sx, y0=(437-292)*sy, y1=(437-198)*sy;
    uint32_t board=lit(236,232,224,1), red=lit(196,46,44,1), under=lit(206,202,194,1), lamp=RGBA(255,206,110,255);
    for(int side=0;side<2;side++){ float u=side?mu1:mu0; float band[4]={y0,y0+0.45f,y1,y1}; uint32_t bc[2]={red,board};   /* marquee ends */
      for(int k=0;k<2;k++) quad_uv(B,fpt(&F,u,band[k],0),fpt(&F,u,band[k],md),fpt(&F,u,band[k+1],md),fpt(&F,u,band[k+1],0),0,0,0,0,bc[k]);
      for(float y=y0+0.85f;y<y1-0.1f;y+=0.4f) quad_uv(B,fpt(&F,u+(side?0.02f:-0.02f),y,0.05f),fpt(&F,u+(side?0.02f:-0.02f),y,md-0.05f),fpt(&F,u+(side?0.02f:-0.02f),y+0.05f,md-0.05f),fpt(&F,u+(side?0.02f:-0.02f),y+0.05f,0.05f),0,0,0,0,lit(170,166,160,1)); }
    for(int k=0;k<4;k++){ float a=mu0+(mu1-mu0)*k/4,e=mu0+(mu1-mu0)*(k+1)/4;
      quad_uv(B,fpt(&F,a,y0,0),fpt(&F,e,y0,0),fpt(&F,e,y0,md),fpt(&F,a,y0,md),0,0,0,0,under);
      quad_uv(B,fpt(&F,a,y1,0),fpt(&F,e,y1,0),fpt(&F,e,y1,md),fpt(&F,a,y1,md),0,0,0,0,lit(120,116,112,1));
      quad_uv(B,fpt(&F,a+0.3f,y0-0.02f,0.3f),fpt(&F,a+0.45f,y0-0.02f,0.3f),fpt(&F,a+0.45f,y0-0.02f,md-0.2f),fpt(&F,a+0.3f,y0-0.02f,md-0.2f),0,0,0,0,lamp); }
    fphoto(&F,SB,mu0,mu1,y0,y1,md+0.01f,0,48.0f/142,1,1,glow);
    /* the raised MILLER lettering and crest, in photo pixel positions */
    { static const float M_[]={0,0,.12f,1, .12f,1,.5f,.3f, .5f,.3f,.88f,1, .88f,1,1,0},I_[]={.5f,0,.5f,.62f, .5f,.8f,.5f,.96f},L_[]={.5f,0,.5f,1},
        E_[]={.05f,.36f,.95f,.36f, .95f,.36f,.95f,.62f, .95f,.62f,.05f,.62f, .05f,.62f,.05f,.04f, .05f,.04f,.95f,.04f},R_[]={.15f,0,.15f,.66f, .15f,.44f,.6f,.66f, .6f,.66f,1,.56f};
      static const struct { const float*s; int n; float at,w; } G[6]={{M_,4,0,.30f},{I_,2,.34f,.07f},{L_,1,.43f,.08f},{L_,1,.53f,.08f},{E_,5,.64f,.17f},{R_,3,.84f,.16f}};
      static const float CR[]={251,198,251,182, 251,182,242,173, 242,173,226,173, 283,198,283,182, 283,182,292,173, 292,173,308,173};
      #define MPT(px,py,d) fpt(&F,x0+(px)*sx,(437-(py))*sy,d)
      for(int lay=0;lay<2;lay++){ float d=md-(lay?0.04f:0.14f), shift=lay?0:-2.0f; uint32_t red=lay?lit(198,48,46,1):lit(104,26,26,1), wh=lay?lit(242,238,232,1):lit(140,136,130,1);
        for(int k=0;k<18;k++){ int word=k/6,g=k%6; if(word>1&&k<18){ if(k>=12) { if(k-12>=6) break; const float*q=&CR[(k-12)*4]; float ax=q[0]+shift,ay=q[1],bx=q[2]+shift,by=q[3],dx=bx-ax,dy=by-ay,l=hypotf(dx,dy),nx=-dy/l*5.0f,ny=dx/l*5.0f;
              quad_uv(B,MPT(ax+nx,ay+ny,d),MPT(bx+nx,by+ny,d),MPT(bx-nx,by-ny,d),MPT(ax-nx,ay-ny,d),0,0,0,0,wh); } continue; }
          float bx0=word?334.0f:88.0f, ww=112.0f, hh=word?46.0f:38.0f, base=198.0f;
          for(int t=0;t<G[g].n;t++){ const float*q=&G[g].s[t*4]; float ax=bx0+(G[g].at+q[0]*G[g].w)*ww+shift,ay=base-q[1]*hh,ex=bx0+(G[g].at+q[2]*G[g].w)*ww+shift,ey=base-q[3]*hh,dx=ex-ax,dy=ey-ay,l=hypotf(dx,dy); if(l<0.1f) continue;
            float nx=-dy/l*3.6f,ny=dx/l*3.6f,cx=dx/l*2.0f,cy=dy/l*2.0f;
            quad_uv(B,MPT(ax-cx+nx,ay-cy+ny,d),MPT(ex+cx+nx,ey+cy+ny,d),MPT(ex+cx-nx,ey+cy-ny,d),MPT(ax-cx-nx,ay-cy-ny,d),0,0,0,0,red); } }
        frect(&F,x0+(259+shift)*sx,x0+(275+shift)*sx,(437-198)*sy,(437-158)*sy,d+0.01f,red); }
      #undef MPT
    } }
  else if(id==LM_COLEMAN){   /* drawn front; the entrance canopy stands out over the sidewalk */
    uint32_t pc=night?RGBA(206,198,188,255):lit(255,255,255,1.0f), glow=night?RGBA(255,250,238,255):pc;
    fphoto(&F,&c->s[S_CWALL],0,FW,0,H+0.7f,0.03f,0,0,1,1,pc);
    float u0=FW*0.637f,u1=FW*0.858f,y0=3.85f,y1=4.95f,md=2.0f;
    uint32_t edge=lit(222,212,184,1), iron=lit(52,48,48,1);
    quad_uv(B,fpt(&F,u0,y1,0),fpt(&F,u1,y1,0),fpt(&F,u1,y1,md),fpt(&F,u0,y1,md),0,0,0,0,lit(128,120,104,1));
    quad_uv(B,fpt(&F,u0,y0,0),fpt(&F,u1,y0,0),fpt(&F,u1,y0,md),fpt(&F,u0,y0,md),0,0,0,0,edge);
    quad_uv(B,fpt(&F,u0,y0,0),fpt(&F,u0,y0,md),fpt(&F,u0,y1,md),fpt(&F,u0,y1,0),0,0,0,0,edge);
    quad_uv(B,fpt(&F,u1,y0,md),fpt(&F,u1,y0,0),fpt(&F,u1,y1,0),fpt(&F,u1,y1,md),0,0,0,0,edge);
    fphoto(&F,&c->s[S_CSIGN],u0,u1,y0,y1,md+0.01f,0,0,1,1,glow);
    for(int s=0;s<2;s++){ float u=s?u1-0.5f:u0+0.5f,q=s?u-1.0f:u+1.0f;   /* tie rods back up to the wall */
      quad_uv(B,fpt(&F,u,y1,md-0.2f),fpt(&F,u+0.07f,y1,md-0.2f),fpt(&F,q+0.07f,y1+2.0f,0.08f),fpt(&F,q,y1+2.0f,0.08f),0,0,0,0,iron); } }
  else {   /* Embassy Theatre: the front and marquee come from a photograph */
    uint32_t pc=night?RGBA(236,226,214,255):lit(255,255,255,1.0f), glow=RGBA(255,255,255,255);
    float top=H*360.0f/318.0f;                                                       /* parapet line is 318 of the photo's 360 rows */
    fphoto(&F,&c->s[S_WALLPHOTO],0,FW,0,H,0.02f,0,0.117f,1,1,pc);
    fphoto(&F,&c->s[S_WALLPHOTO],FW*0.284f,FW*0.726f,H,top,0.02f,0.284f,0,0.726f,0.117f,pc);   /* raised centre */
    float md=1.7f,mu0=FW*0.178f,mu1=FW*0.822f,y0=FW*(410-308)/636.0f,y1=FW*(410-238)/636.0f;
    uint32_t edge=lit(34,52,120,1), under=RGBA(255,226,150,255);
    quad_uv(B,fpt(&F,mu0,y1,0),fpt(&F,mu1,y1,0),fpt(&F,mu1,y1,md),fpt(&F,mu0,y1,md),0,0,0,0,edge);
    quad_uv(B,fpt(&F,mu0,y0,0),fpt(&F,mu1,y0,0),fpt(&F,mu1,y0,md),fpt(&F,mu0,y0,md),0,0,0,0,under);
    quad_uv(B,fpt(&F,mu0,y0,0),fpt(&F,mu0,y0,md),fpt(&F,mu0,y1,md),fpt(&F,mu0,y1,0),0,0,0,0,edge);
    quad_uv(B,fpt(&F,mu1,y0,md),fpt(&F,mu1,y0,0),fpt(&F,mu1,y1,0),fpt(&F,mu1,y1,md),0,0,0,0,edge);
    fphoto(&F,&c->s[S_SIGNPHOTO],mu0,mu1,y0,y1,md+0.01f,0,0,1,1,glow); }
}

/* ---------------- county-recorded outbuildings and churches ---------------- */
extern const uint8_t bld_class[N_BLD];
static void build_tagged(Scratch*c,const VBld*b,int near,int cls,float area){
  Bk*B=&c->s[S_FLAT]; int night=tint[0]<0.62f; unsigned h=hash2((int)b->v,(int)b->t);
  V3 P[64]; int n=b->nv>60?60:b->nv;
  double ar2=0; for(int i=0;i<n;i++){ V3 p=bpt(b,i),q=bpt(b,(i+1)%n); ar2+=(double)p.x*q.z-(double)q.x*p.z; } int rev=ar2<0;
  for(int i=0;i<n;i++) P[i]=rev?bpt(b,(n-i)%n):bpt(b,i);
  /* front: the longest wall that looks onto a street, else the longest wall */
  int fe=0; float best=-1; for(int i=0;i<n;i++){ V3 p=P[i],q=P[(i+1)%n]; float dx=q.x-p.x,dz=q.z-p.z,len=hypotf(dx,dz); if(len<0.3f) continue;
    float sc=len+(street_side((p.x+q.x)*0.5f,(p.z+q.z)*0.5f,dz/len,-dx/len)?1000.0f:0.0f); if(sc>best){ best=sc; fe=i; } }
  static const uint8_t SID[6][3]={{214,210,200},{150,58,46},{124,132,138},{168,150,118},{108,124,100},{188,186,180}};
  static const uint8_t STN[3][3]={{150,72,54},{158,150,138},{206,200,188}};
  const uint8_t*wc=cls==1?SID[h%6]:STN[h%3];
  float H=cls==1?2.8f:5.6f; { int k=(int)(b-vbld); if(bld_eave[k]) H=fminf(fmaxf(bld_eave[k]*0.1f,cls==1?2.4f:4.0f),cls==1?6.0f:11.0f); } uint32_t white=lit(232,228,218,1), glass=night?RGBA(236,196,108,255):lit(58,70,104,1);
  for(int i=0;i<n;i++){ V3 p=P[i],q=P[(i+1)%n]; float dx=q.x-p.x,dz=q.z-p.z,len=hypotf(dx,dz); if(len<0.3f) continue;
    Face w={B,q,v3(-dx/len,0,-dz/len),v3(dz/len,0,-dx/len),0}; float sh=0.80f+0.20f*fabsf(w.f.x*0.45f+w.f.z*0.89f);
    frect(&w,0,len,0,H,0,lit(wc[0],wc[1],wc[2],sh));
    if(!near) continue;
    if(cls==1){ if(i==fe&&len>2.8f){ int doors=len>6.5f?2:1; for(int d=0;d<doors;d++){ float u=len*(d+0.5f)/doors, hw=fminf(1.25f,len/doors*0.4f);
          frect(&w,u-hw,u+hw,0,2.25f,0.04f,white); for(int k=1;k<4;k++) frect(&w,u-hw,u+hw,k*0.55f,k*0.55f+0.05f,0.07f,lit(150,146,140,1)); } } }
    else if(len>3.0f){ int bays=(int)(len/3.4f); if(bays<1) bays=1; for(int k=0;k<bays;k++){ float u=(k+0.5f)*len/bays;
          if(i==fe&&k==bays/2){ frect(&w,u-1.0f,u+1.0f,0,2.9f,0.05f,white); frect(&w,u-0.75f,u+0.75f,0,2.6f,0.09f,lit(112,40,34,1));
            tri(B,fpt(&w,u-1.2f,2.9f,0.1f),fpt(&w,u+1.2f,2.9f,0.1f),fpt(&w,u,4.1f,0.1f),white,0); }
          else fwin(&w,u,1.2f,0.95f,2.6f,0.04f,white,glass,1); } } }
  uint32_t ra=cls==1?lit(88,84,86,1):lit(74,70,80,1), rb=cls==1?lit(112,108,108,1):lit(98,92,100,1);
  if(n==4){ int s=hypotf(P[1].x-P[0].x,P[1].z-P[0].z)<=hypotf(P[2].x-P[1].x,P[2].z-P[1].z)?0:1;   /* gable: ridge joins the two short walls */
    V3 A=P[s],Bq=P[s+1],Cq=P[(s+2)&3],D=P[(s+3)&3]; A.y=Bq.y=Cq.y=D.y=H;
    V3 r0=v3mul(v3add(A,Bq),0.5f),r1=v3mul(v3add(Cq,D),0.5f); float rise=fminf(cls==1?1.4f:3.4f,hypotf(Bq.x-A.x,Bq.z-A.z)*(cls==1?0.25f:0.42f)); r0.y=r1.y=H+rise;
    quad_uv(B,Bq,Cq,r1,r0,0,0,0,0,ra); quad_uv(B,D,A,r0,r1,0,0,0,0,rb);
    tri(B,A,Bq,r0,lit(wc[0],wc[1],wc[2],0.9f),0); tri(B,Cq,D,r1,lit(wc[0],wc[1],wc[2],0.85f),0); }
  else for(int t=0;t<b->nt;t++){ V3 p[3]; for(int k=0;k<3;k++){ p[k]=bpt(b,vbld_tri[(b->t+t)*3+k]); p[k].y=H; } tri(B,p[0],p[1],p[2],rb,0); }
  if(cls==2&&area>110){   /* steeple just behind the front door */
    V3 p=P[fe],q=P[(fe+1)%n]; float dx=q.x-p.x,dz=q.z-p.z,len=hypotf(dx,dz);
    float x=(p.x+q.x)*0.5f-dz/len*1.8f, z=(p.z+q.z)*0.5f+dx/len*1.8f, a0=atan2f(dz,dx)+0.7854f;
    prism(B,x,z,H,H+4.6f,1.9f,1.9f,4,a0,white,lit(206,202,192,1));
    prism(B,x,z,H+4.6f,H+4.9f,2.15f,2.15f,4,a0,lit(160,154,146,1),lit(160,154,146,1));
    prism(B,x,z,H+4.9f,H+9.6f,1.6f,0.06f,4,a0,ra,rb);
    box(B,x,H+10.1f,z,0.07f,0.6f,0.07f,white,white); box(B,x,H+10.3f,z,0.3f,0.07f,0.07f,white,white); } }

/* the business's real name, on a painted board over its street door */
extern const uint8_t bld_sign[N_BLD]; extern const char *const bld_sign_name[];
/* the wall a business's sign hangs on: its longest street-facing one, ends in street order */
static int sign_wall(const VBld*b,V3*wp,V3*wq){
  int rev; { double a=0; for(int i=0;i<b->nv;i++){ V3 p=bpt(b,i),q=bpt(b,(i+1)%b->nv); a+=(double)p.x*q.z-(double)q.x*p.z; } rev=a<0; }
  float best=0;
  for(int i=0;i<b->nv;i++){ V3 p=rev?bpt(b,(b->nv-i)%b->nv):bpt(b,i),q=rev?bpt(b,(b->nv-i-1)):bpt(b,(i+1)%b->nv); float dx=q.x-p.x,dz=q.z-p.z,len=hypotf(dx,dz); if(len<3.0f) continue;
    float score=len+(street_side((p.x+q.x)*0.5f,(p.z+q.z)*0.5f,dz/len,-dx/len)?1000.0f:0.0f); if(score>best){ best=score; *wp=p; *wq=q; } }
  return best>0; }
/* the spot on the pavement under the sign of the business whose name contains key */
int business_front(const char*key,float*x,float*z){
  for(int k=0;k<N_BLD;k++){ if(!bld_sign[k]||!strstr(bld_sign_name[bld_sign[k]-1],key)) continue; V3 p,q; if(!sign_wall(&vbld[k],&p,&q)) continue;
    float dx=q.x-p.x,dz=q.z-p.z,len=hypotf(dx,dz);
    for(float d=2.5f;d<8.0f;d+=1.0f){ *x=(p.x+q.x)*0.5f+dz/len*d; *z=(p.z+q.z)*0.5f-dx/len*d; if(!solid_at(*x,*z)) return 1; } }
  return 0; }
static void build_sign(Scratch*c,const VBld*b,float H,const char*nm){
  V3 bp,bq; if(!sign_wall(b,&bp,&bq)) return;
  float dx=bq.x-bp.x,dz=bq.z-bp.z,len=hypotf(dx,dz); Face F={&c->s[S_FLAT],bq,v3(-dx/len,0,-dz/len),v3(dz/len,0,-dx/len),0};
  int n=(int)strlen(nm),cut=n; if(n>15){ int at=-1; for(int i=0;i<n;i++) if(nm[i]==' '&&(at<0||abs(2*i-n)<abs(2*at-n))) at=i; if(at>0) cut=at; }
  int lines=cut<n?2:1,wide=cut<n&&n-cut-1>cut?n-cut-1:cut;
  float cw=wide<=6?0.75f:0.52f,maxw=len-0.5f; if(wide*cw+0.4f>maxw) cw=(maxw-0.4f)/wide;
  float ch=cw*1.45f,bw=wide*cw+0.4f,bh=lines*ch+0.2f,y0=2.7f; if(y0+bh>H-0.05f) y0=fmaxf(1.9f,H-0.05f-bh);
  float u0=(len-bw)*0.5f;
  static const uint8_t pal[6][3]={{34,70,54},{40,54,88},{112,40,42},{40,40,44},{214,198,160},{120,76,40}};
  int k=hash2((int)b->v,n)%6u; uint32_t tc=k==4?lit(40,34,28,1):lit(246,236,210,1);
  frect(&F,u0-0.08f,u0+bw+0.08f,y0-0.08f,y0+bh+0.08f,0.2f,lit(24,20,18,1)); frect(&F,u0,u0+bw,y0,y0+bh,0.23f,lit(pal[k][0],pal[k][1],pal[k][2],1));
  Bk*G=&c->s[S_GLYPH];
  for(int l=0;l<lines;l++){ const char*t=l?nm+cut+1:nm; int m=l?n-cut-1:cut; float u=(len-m*cw)*0.5f,y=y0+0.1f+(lines-1-l)*ch;
    for(int i=0;i<m;i++,u+=cw){ int cc=(unsigned char)t[i]-32; if(cc<=0||cc>=95) continue; float s0=(cc%16)*8/128.0f,t0=(cc/16)*12/128.0f;
      quad_uv(G,fpt(&F,u,y,0.26f),fpt(&F,u+cw,y,0.26f),fpt(&F,u+cw,y+ch,0.26f),fpt(&F,u,y+ch,0.26f),s0,t0,s0+8/128.0f,t0+12/128.0f,tc); } } }

/* ---------------- CVS, Juniata Valley Bank and three South Grand Street houses, modelled from reference views ---------------- */
static void wtext(const Face*w,Bk*G,const char*t,float uc,float y,float cw,float ch,float d,uint32_t col){
  int n=(int)strlen(t); float u=uc-n*cw*0.5f;
  for(int i=0;i<n;i++,u+=cw){ int cc=(unsigned char)t[i]-32; if(cc<=0||cc>=95) continue; float s0=(cc%16)*8/128.0f,t0=(cc/16)*12/128.0f;
    quad_uv(G,fpt(w,u,y,d),fpt(w,u+cw,y,d),fpt(w,u+cw,y+ch,d),fpt(w,u,y+ch,d),s0,t0,s0+8/128.0f,t0+12/128.0f,col); } }
/* footprint edges in street order; returns the count */
static int wall_loop(const VBld*b,V3*P){ int n=b->nv>24?24:b->nv; double a=0; for(int i=0;i<n;i++){ V3 p=bpt(b,i),q=bpt(b,(i+1)%n); a+=(double)p.x*q.z-(double)q.x*p.z; }
  for(int i=0;i<n;i++) P[i]=a<0?bpt(b,(n-i)%n):bpt(b,i); return n; }
static Face wall_face(Bk*B,V3 p,V3 q,float*len){ float dx=q.x-p.x,dz=q.z-p.z,l=hypotf(dx,dz)+1e-6f; Face w={B,q,v3(-dx/l,0,-dz/l),v3(dz/l,0,-dx/l),0}; *len=l; return w; }
static float wall_shade(const Face*w){ return 0.80f+0.20f*fabsf(w->f.x*0.45f+w->f.z*0.89f); }

static void build_cvs(Scratch*c,const VBld*b,int near){
  Bk*B=&c->s[S_FLAT],*G=&c->s[S_GLYPH]; int night=tint[0]<0.62f; V3 P[24]; int n=wall_loop(b,P); float H=5.3f,cx=0,cz=0; for(int i=0;i<n;i++){ cx+=P[i].x/n; cz+=P[i].z/n; }
  uint32_t glass=night?RGBA(240,214,140,255):lit(52,70,84,1), red=lit(186,28,36,1), frame=lit(58,54,52,1);
  for(int i=0;i<n;i++){ float len; Face w=wall_face(B,P[i],P[(i+1)%n],&len); float sh=wall_shade(&w);
    uint32_t brick=lit(158,76,54,sh), cream=lit(222,208,180,sh), trim=lit(236,228,206,sh);
    frect(&w,0,len,0,3.5f,0,brick); frect(&w,0,len,3.5f,H,0.02f,cream); frect(&w,0,len,H,H+0.3f,0.16f,trim); frect(&w,0,len,0,0.35f,0.06f,lit(120,112,104,sh));
    int market=w.f.z>0.6f&&len>30.0f, brown=w.f.x>0.6f&&w.f.z<-0.4f&&len>20.0f, corner=w.f.x>0.9f&&len<6.0f;
    if(market||brown){ /* the taller CVS/pharmacy bay sits next to the shared corner; the drive-thru board is at the far end */
      float s0=market?len-15.0f:0.5f, s1=s0+14.5f, far_=market?6.0f:len-5.5f;
      frect(&w,s0,s1,0,3.4f,0.08f,brick); frect(&w,s0,s1,3.4f,H+1.1f,0.1f,cream); frect(&w,s0,s1,H+1.1f,H+1.4f,0.24f,trim);
      wtext(&w,G,"CVS/pharmacy",(s0+s1)*0.5f,3.9f,1.02f,1.55f,0.16f,red);
      for(int k=0;k<2;k++){ float u=s0+1.0f+k*6.6f; frect(&w,u,u+5.9f,1.55f,3.05f,0.12f,frame); for(int j=0;j<4;j++) frect(&w,u+0.1f+j*1.45f,u+1.4f+j*1.45f,1.65f,2.95f,0.15f,glass); }
      if(near){ frect(&w,far_-4.6f,far_+4.6f,3.65f,4.85f,0.06f,trim); wtext(&w,G,"Drive-Thru Pharmacy",far_,3.95f,0.46f,0.7f,0.1f,red); } }
    if(corner){ /* angled entrance: glass doors, red canopy, the little colonnade over it */
      frect(&w,0.35f,len-0.35f,0,2.7f,0.08f,frame); frect(&w,0.5f,len*0.5f-0.06f,0.1f,2.55f,0.11f,glass); frect(&w,len*0.5f+0.06f,len-0.5f,0.1f,2.55f,0.11f,glass);
      fslab(&w,0.1f,len-0.1f,2.75f,3.25f,1.1f,red,red); frect(&w,0,len,3.5f,H+1.4f,0.12f,cream); frect(&w,0.4f,len-0.4f,3.9f,H+0.6f,0.15f,glass);
      for(int k=0;k<4;k++){ float u=0.35f+k*(len-0.7f)/3.0f; frect(&w,u-0.14f,u+0.14f,3.7f,H+0.8f,0.34f,trim); }
      fslab(&w,0,len,H+0.9f,H+1.45f,0.55f,trim,trim); } }
  for(int i=0;i<n;i++){ V3 p=P[i],q=P[(i+1)%n]; p.y=q.y=H; roof_tri(B,p,q,v3(cx,H+0.05f,cz),lit(92,92,96,1),0); }
  if(near){ box(B,cx-4,H+0.6f,cz,1.4f,0.55f,1.1f,lit(160,164,168,1),lit(126,130,134,1)); box(B,cx+3,H+0.5f,cz+3,1.0f,0.45f,0.8f,lit(160,164,168,1),lit(126,130,134,1)); } }

static void build_jvb(Scratch*c,const VBld*b,int near){
  Bk*B=&c->s[S_FLAT],*G=&c->s[S_GLYPH]; int night=tint[0]<0.62f; V3 P[24]; int n=wall_loop(b,P); float H=3.6f,cx=0,cz=0; for(int i=0;i<n;i++){ cx+=P[i].x/n; cz+=P[i].z/n; }
  uint32_t glass=night?RGBA(214,184,120,255):lit(30,34,40,1), frame=lit(40,36,34,1);
  for(int i=0;i<n;i++){ float len; Face w=wall_face(B,P[i],P[(i+1)%n],&len); float sh=wall_shade(&w);
    uint32_t brick=lit(160,100,74,sh), cream=lit(214,204,184,sh);
    frect(&w,0,len,0,H,0,brick); frect(&w,0,len,H-0.35f,H,0.14f,cream); frect(&w,0,len,0,0.3f,0.06f,lit(130,122,112,sh));
    if(w.f.x<-0.6f&&len>20.0f){ /* North Main Street side: four tall arched windows in cream surrounds, initials to their right */
      for(int k=0;k<4;k++){ float u=len*0.5f-4.9f+k*3.1f; frect(&w,u-1.15f,u+1.15f,0.3f,3.7f,0.1f,cream);
        fwin(&w,u,0.6f,1.5f,2.9f,0.13f,frame,glass,0);
        for(int j=0;j<6;j++){ float t0=3.14159f*j/6,t1=3.14159f*(j+1)/6,uc=u,y=3.65f;
          tri(B,fpt(&w,uc,y,0.3f),fpt(&w,uc+cosf(t0)*1.15f,y+sinf(t0)*1.0f,0.3f),fpt(&w,uc+cosf(t1)*1.15f,y+sinf(t1)*1.0f,0.3f),cream,0);
          tri(B,fpt(&w,uc,y-0.15f,0.33f),fpt(&w,uc+cosf(t0)*0.75f,y-0.15f+sinf(t0)*0.72f,0.33f),fpt(&w,uc+cosf(t1)*0.75f,y-0.15f+sinf(t1)*0.72f,0.33f),glass,0); } }
      wtext(&w,G,"JVB",len-3.6f,1.9f,0.62f,0.9f,0.16f,lit(36,30,28,1));
      for(float u=1.4f;u<len*0.5f-6.5f;u+=2.6f) fwin(&w,u,1.3f,0.8f,0.9f,0.05f,cream,glass,0); }
    else if(w.f.x>0.55f&&w.f.z>0.55f&&len>7.0f){ /* Monument Square entrance under a columned porch */
      frect(&w,len*0.5f-2.2f,len*0.5f+2.2f,0,2.75f,0.05f,frame); for(int k=0;k<3;k++) frect(&w,len*0.5f-2.0f+k*1.38f,len*0.5f-0.72f+k*1.38f,0.15f,2.6f,0.08f,glass);
      fslab(&w,0,len,H-0.5f,H,1.8f,cream,cream);
      for(int k=0;k<4;k++){ float u=0.35f+k*(len-0.7f)/3.0f; V3 p=fpt(&w,u,0,1.6f); box(B,p.x,(H-0.5f)*0.5f,p.z,0.18f,(H-0.5f)*0.5f,0.18f,cream,lit(182,172,154,sh)); } }
    else if(near&&len>6.0f) for(float u=1.8f;u<len-1.2f;u+=3.2f) fwin(&w,u,0.8f,1.1f,2.0f,0.04f,cream,glass,0); }
  for(int i=0;i<n;i++){ V3 p=P[i],q=P[(i+1)%n]; float len; Face w=wall_face(B,p,q,&len); p.x+=w.f.x*0.55f; p.z+=w.f.z*0.55f; q.x+=w.f.x*0.55f; q.z+=w.f.z*0.55f; p.y=q.y=H;
    roof_tri(B,p,q,v3(cx,H+3.4f,cz),lit(70,72,80,0.8f+0.4f*wall_shade(&w)-0.3f),0); } }

/* how far (x,z) is outside every street and its sidewalk; negative means on it */
static float walk_clear(float x,float z){
  float best=50.0f; int cx=(int)(x/CH),cz=(int)(z/CH);
  for(int j=cz-1;j<=cz+1;j++)for(int i=cx-1;i<=cx+1;i++){ if(i<0||j<0||i>=NCH||j>=NCH) continue;
    for(int k=ch_piece[j][i];k>=0;k=pc[k].next){ const Piece*p=&pc[k]; const VLine*l=&vline[p->line]; if(l->kind==3||l->kind==4) continue;
      float ux=p->bx-p->ax,uz=p->bz-p->az,t=((x-p->ax)*ux+(z-p->az)*uz)/(ux*ux+uz*uz+1e-6f); t=t<0?0:t>1?1:t;
      float d=hypotf(x-p->ax-ux*t,z-p->az-uz*t)-l->w_dm*0.05f-(l->kind==0?2.5f:0.5f); if(d<best) best=d; } }
  return best; }
/* the deepest porch, up to `want`, that stays off the sidewalk across the front edge a-b; 0 if even a shallow one will not */
static float porch_depth(V3 a,V3 b,float nx,float nz,float want){
  for(float d=want;d>0.85f;d-=0.3f){ int ok=1; for(int i=0;i<3&&ok;i++){ float t=i*0.5f; ok=walk_clear(a.x+(b.x-a.x)*t+nx*d,a.z+(b.z-a.z)*t+nz*d)>=0; } if(ok) return d; }
  return 0; }

/* where the building being built wants front steps: outer edge of the porch (or the door itself), facing (nx,nz), floor height above the building's own floor */
static struct { float x,z,nx,nz,top,porch; int on; } stoop;
static float stoop_score;
typedef struct { uint8_t wall[3],roof[3],trim[3]; int style; } HouseLook;   /* style 0: front porch under its own gable, 1: low roof band, 2: stone wrap porch */
static void build_grand(Scratch*c,const VBld*b,int near,const HouseLook*h){
  Bk*B=&c->s[S_FLAT]; int night=tint[0]<0.62f; V3 P[24]; int n=wall_loop(b,P);
  float fx=-0.70f,fz=0.714f,rx=fz,rz=-fx,lo=1e9f,hi=-1e9f,back=1e9f,front=-1e9f;   /* toward South Grand Street */
  for(int i=0;i<n;i++){ float u=P[i].x*rx+P[i].z*rz,d=P[i].x*fx+P[i].z*fz; lo=fminf(lo,u); hi=fmaxf(hi,u); back=fminf(back,d); front=fmaxf(front,d); }
  { V3 a=v3(rx*lo+fx*front,0,rz*lo+fz*front),e=v3(rx*hi+fx*front,0,rz*hi+fz*front); float cut=0;
    while(cut<2.4f&&(walk_clear(a.x+fx*(2.8f-cut),a.z+fz*(2.8f-cut))<0||walk_clear(e.x+fx*(2.8f-cut),e.z+fz*(2.8f-cut))<0)) cut+=0.2f;
    front-=cut; }
  Face F={B,v3(rx*lo+fx*front,0,rz*lo+fz*front),v3(rx,0,rz),v3(fx,0,fz),0}; float W=hi-lo,D=front-back,H=5.3f,rise=2.3f;
  uint32_t glass=night?RGBA(236,196,108,255):lit(70,88,108,1), white=lit(232,230,222,1), trim=lit(h->trim[0],h->trim[1],h->trim[2],1), roof=lit(h->roof[0],h->roof[1],h->roof[2],1.05f), roof2=lit(h->roof[0],h->roof[1],h->roof[2],0.8f);
  Face side[4]={F,{B,fpt(&F,W,0,0),v3(-fx,0,-fz),v3(rx,0,rz),0},{B,fpt(&F,W,0,-D),v3(-rx,0,-rz),v3(-fx,0,-fz),0},{B,fpt(&F,0,0,-D),v3(fx,0,fz),v3(-rx,0,-rz),0}};
  for(int s=0;s<4;s++){ float len=(s&1)?D:W,sh=wall_shade(&side[s]); uint32_t wc=lit(h->wall[0],h->wall[1],h->wall[2],sh); frect(&side[s],0,len,0,H,0,wc);
    if(near){ uint32_t lap=lit(h->wall[0]*84/100,h->wall[1]*84/100,h->wall[2]*84/100,sh); for(float y=0.75f;y<H;y+=0.34f) frect(&side[s],0,len,y,y+0.045f,0.015f,lap); frect(&side[s],0,len,0,0.55f,0.05f,lit(112,104,96,sh)); }
    if(s&&near) for(float u=1.8f;u<len-1.2f;u+=3.6f){ fwin(&side[s],u,3.4f,0.8f,1.3f,0.05f,white,glass,0); fwin(&side[s],u,1.2f,0.8f,1.4f,0.05f,white,glass,0); } }
  uint32_t ga=lit(h->wall[0],h->wall[1],h->wall[2],wall_shade(&F)); gable_roof(&F,-0.35f,W+0.35f,D,H,rise,roof,roof2,ga);
  if(near){ quad_uv(B,fpt(&F,-0.4f,H-0.1f,0.06f),fpt(&F,W*0.5f,H+rise-0.08f,0.06f),fpt(&F,W*0.5f,H+rise+0.14f,0.06f),fpt(&F,-0.4f,H+0.12f,0.06f),0,0,0,0,trim);
    quad_uv(B,fpt(&F,W*0.5f,H+rise-0.08f,0.06f),fpt(&F,W+0.4f,H-0.1f,0.06f),fpt(&F,W+0.4f,H+0.12f,0.06f),fpt(&F,W*0.5f,H+rise+0.14f,0.06f),0,0,0,0,trim); }
  fwin(&F,W*0.5f,H+0.5f,0.65f,0.65f,0.07f,h->style==0?trim:white,glass,0);
  for(int k=0;k<2;k++){ float u=W*(k?0.72f:0.28f); fwin(&F,u,3.4f,0.85f,1.35f,0.07f,white,glass,0);
    if(h->style!=2||k==0){ frect(&F,u-0.85f,u-0.55f,3.35f,4.8f,0.08f,h->style==2?lit(44,82,62,1):trim); frect(&F,u+0.55f,u+0.85f,3.35f,4.8f,0.08f,h->style==2?lit(44,82,62,1):trim); } }
  if(h->style==1){ fslab(&F,-0.2f,W+0.2f,2.85f,3.05f,0.8f,roof,trim); frect(&F,W*0.3f,W*0.75f,0.95f,2.55f,0.07f,white); for(int k=0;k<3;k++) frect(&F,W*0.3f+0.1f+k*W*0.15f,W*0.3f+W*0.15f+k*W*0.15f-0.02f,1.05f,2.45f,0.1f,glass);
    frect(&F,W*0.79f,W*0.94f,0.35f,2.55f,0.07f,white); frect(&F,W*0.83f,W*0.90f,1.8f,2.25f,0.1f,glass);
    { V3 d=fpt(&F,W*0.865f,0,0); stoop.on=1; stoop.x=d.x; stoop.z=d.z; stoop.nx=F.f.x; stoop.nz=F.f.z; stoop.top=0.35f; stoop.porch=0; } return; }
  if(h->style==2){ frect(&F,0.1f,W-0.1f,0.55f,2.6f,0.06f,lit(156,116,86,1)); if(near) for(int i=0;i<40;i++){ unsigned q=hash2(i,7); float u=0.2f+(q%1000)/1000.0f*(W-0.8f),y=0.6f+((q>>10)%1000)/1000.0f*1.75f; frect(&F,u,u+0.34f,y,y+0.2f,0.075f,q&1?lit(128,92,70,1):lit(188,152,120,1)); } }
  /* door and front window */
  frect(&F,W*0.62f,W*0.82f,0.7f,2.75f,0.09f,white); frect(&F,W*0.68f,W*0.76f,2.1f,2.5f,0.11f,glass);
  frect(&F,W*0.12f,W*0.5f,1.2f,2.6f,0.09f,h->style==0?trim:white); frect(&F,W*0.14f,W*0.48f,1.3f,2.5f,0.11f,glass);
  float pd=1.9f,eave=2.95f; uint32_t post=h->style==0?trim:white;
  fslab(&F,0,W,0.5f,0.7f,pd,lit(120,104,90,1),post); frect(&F,0,W,0,0.5f,pd-0.05f,lit(h->trim[0]*9/10,h->trim[1]*9/10,h->trim[2]*9/10,1));
  for(int k=0;k<3;k++){ float u=k==0?0.14f:k==1?W*0.58f:W-0.14f; V3 p=fpt(&F,u,0,pd-0.12f); box(B,p.x,(0.7f+eave)*0.5f,p.z,0.09f,(eave-0.7f)*0.5f,0.09f,post,post); }
  if(h->style==0){ Face pf=F; pf.o=fpt(&F,0,0,pd); gable_roof(&pf,-0.2f,W+0.2f,pd,eave,1.15f,roof,roof2,ga); frect(&pf,-0.2f,W+0.2f,eave-0.2f,eave,0.02f,trim); }
  else fslab(&F,-0.2f,W+0.2f,eave,eave+0.2f,pd+0.15f,roof,white);
  if(near){ uint32_t rail=h->style==0?lit(38,34,32,1):white;
    frect(&F,0.1f,W*0.58f,1.45f,1.55f,pd-0.1f,rail); for(float u=0.3f;u<W*0.58f;u+=0.3f) frect(&F,u,u+0.06f,0.7f,1.45f,pd-0.1f,rail);
  }
  { V3 m=fpt(&F,W*0.5f,0,pd*0.5f),e=fpt(&F,W,0,0),o=fpt(&F,0,0,0); float ux=e.x-o.x,uz=e.z-o.z,l=sqrtf(ux*ux+uz*uz)+1e-6f; ob_box(m.x,m.z,ux/l,uz/l,W*0.5f,pd*0.5f); }
  { V3 d=fpt(&F,W*0.75f,0,pd); stoop.on=1; stoop.x=d.x; stoop.z=d.z; stoop.nx=F.f.x; stoop.nz=F.f.z; stoop.top=0.7f; stoop.porch=pd; } }

static int build_special(Scratch*c,const VBld*b,int near,float cx,float cz){
  static const float at[5][2]={{2640.3f,2473.9f},{2575.3f,2520.3f},{2933.3f,3237.0f},{2943.8f,3242.4f},{2927.5f,3229.3f}};
  static const HouseLook look[3]={ {{204,170,134},{92,66,54},{96,62,46},0}, {{214,184,150},{112,88,76},{104,70,52},1}, {{230,230,224},{54,92,76},{226,224,216},2} };
  for(int i=0;i<5;i++){ if(fabsf(cx-at[i][0])>1.0f||fabsf(cz-at[i][1])>1.0f) continue;
    if(i==0) build_cvs(c,b,near); else if(i==1) build_jvb(c,b,near); else build_grand(c,b,near,&look[i-2]);
    return 1; }
  return 0; }

static void build_building(Scratch*c,const VBld*b,int near){
  int rr=b->roof&255,rg=(b->roof>>8)&255,rb=(b->roof>>16)&255;
  float fh=b->kind==1?3.6f:3.1f, H=b->floors*fh, mrise=-1.0f; int floors=b->floors;
  { int k=(int)(b-vbld); if(bld_eave[k]){ H=bld_eave[k]*0.1f; mrise=bld_rise[k]*0.1f; floors=(int)(H/fh+0.5f); if(floors<1) floors=1; fh=H/floors; } }   /* real height and roof shape */
  unsigned h=hash2((int)b->v,(int)b->t);
  float var=0.90f+(h%21)*0.01f; { float rv=0.86f+((h>>11)%29)*0.01f; rr=(int)(rr*rv); rg=(int)(rg*rv); rb=(int)(rb*(0.9f+((h>>16)%21)*0.01f)); if(rr>255)rr=255; if(rg>255)rg=255; if(rb>255)rb=255; }
  int st=b->style, gable=b->kind!=1&&b->nv==4&&mrise!=0.0f, hip=b->kind!=1&&b->nv!=4&&b->nv<=8&&mrise!=0.0f;
  float cx=0,cz=0; for(int i=0;i<b->nv;i++){ V3 p=bpt(b,i); cx+=p.x; cz+=p.z; } cx/=b->nv; cz/=b->nv;
  { float mx=cx-MAP_W*TS*0.5f,mz=cz-MAP_H*TS*0.5f; if(fabsf(mx)<180&&fabsf(mz)<130) for(int i=0;i<LM_N;i++) if(fabsf(mx-lm_at[i].x)<1.5f&&fabsf(mz-lm_at[i].z)<1.5f){ build_landmark(c,b,near,i); return; } }
  if(build_special(c,b,near,cx,cz)) return;
  { int cls=bld_class[b-vbld]; if(cls){ float ar=0; for(int i=0;i<b->nv;i++){ V3 p=bpt(b,i),q=bpt(b,(i+1)%b->nv); ar+=(p.x-cx)*(q.z-cz)-(q.x-cx)*(p.z-cz); } ar=fabsf(ar)*0.5f;
      if(cls>=2||ar<260){ build_tagged(c,b,near,cls,ar); if(near&&bld_sign[b-vbld]) build_sign(c,b,fminf(H,3.0f),bld_sign_name[bld_sign[b-vbld]-1]); return; } } }
  int named=bld_sign[b-vbld]; if(near&&named) build_sign(c,b,H,bld_sign_name[named-1]);
  int long0=0; if(gable) long0=v3len(v3sub(bpt(b,1),bpt(b,0)))+v3len(v3sub(bpt(b,3),bpt(b,2)))>=v3len(v3sub(bpt(b,2),bpt(b,1)))+v3len(v3sub(bpt(b,0),bpt(b,3)));
  V3 ridge0={0},ridge1={0}; float rise=0;
  if(gable){ int s=long0?1:0; /* the two short edges start at s and s+2 */
    V3 m0=v3mul(v3add(bpt(b,s),bpt(b,s+1)),0.5f), m1=v3mul(v3add(bpt(b,(s+2)&3),bpt(b,(s+3)&3)),0.5f);
    float wide=v3len(v3sub(bpt(b,s+1),bpt(b,s))); rise=mrise>0?fminf(mrise,wide*0.75f):fminf(2.6f,wide*0.28f); ridge0=v3(m0.x,H+rise,m0.z); ridge1=v3(m1.x,H+rise,m1.z); }
  /* some footprints are wound the other way, which mirrored their signs and pushed awnings inside: walk every ring the same direction */
  double ar2=0; for(int i=0;i<b->nv;i++){ V3 p=bpt(b,i),q=bpt(b,(i+1)%b->nv); ar2+=(double)p.x*q.z-(double)q.x*p.z; } int rev=ar2<0;
  for(int i=0;i<b->nv;i++){ V3 p=rev?bpt(b,(b->nv-i)%b->nv):bpt(b,i),q=rev?bpt(b,(b->nv-i-1)):bpt(b,(i+1)%b->nv); float dx=q.x-p.x,dz=q.z-p.z,len=sqrtf(dx*dx+dz*dz); if(len<0.3f) continue;
    float nx=dz/len,nz=-dx/len;            /* outward for this winding */
    int metal=(st==13||st==14||st==16);
    float sh=(0.80f+0.20f*fabsf(nx*0.45f+nz*0.89f))*var;
    static const unsigned char TN[8][3]={{255,250,242},{255,238,220},{238,244,252},{240,250,238},{255,236,236},{250,240,215},{246,244,250},{255,244,228}}; const unsigned char*tn=TN[(h>>7)&7];
    uint32_t col=metal?lit(255,250,242,sh):lit(tn[0],tn[1],tn[2],sh);
    int bays=(int)(len/4.2f+0.5f); if(bays<1)bays=1;
    int seg=near?(int)(len/5.0f)+1:1; if(seg>bays) seg=bays;   /* each piece covers whole bays so signs are never cut mid-letter */
    int front=b->kind!=2&&len>3.5f&&street_side((p.x+q.x)*0.5f,(p.z+q.z)*0.5f,nx,nz);
    for(int s=0;s<seg;s++){ int bb0=bays*s/seg,bb1=bays*(s+1)/seg; if(bb1<=bb0) continue; float t0=(float)bb0/bays,t1=(float)bb1/bays;
      V3 a=v3(p.x+dx*t0,0,p.z+dz*t0),e=v3(p.x+dx*t1,0,p.z+dz*t1); float u0=(float)bb0,u1=(float)bb1;
      /* ground floor */
      /* seen from the street, "right" runs from e to a: order so signs read correctly */
      { int fl=0;
      quad_uv(&c->s[metal&&!front?S_WMETAL:st*2+(front?1:0)],e,a,v3(a.x,fh,a.z),v3(e.x,fh,e.z),fl?bays-u0:bays-u1,0,fl?bays-u1:bays-u0,0.999f,col); }
      if(floors>1) quad_uv(&c->s[metal?S_WMETAL:st*2],v3(e.x,fh,e.z),v3(a.x,fh,a.z),v3(a.x,H,a.z),v3(e.x,H,e.z),bays-u1,0,bays-u0,(float)(floors-1),col);
      if(near&&b->kind==1){
        /* belt course between the shopfront and the upper storeys */
        { float o=0.16f; V3 a2=v3(a.x+nx*o,fh-0.12f,a.z+nz*o),e2=v3(e.x+nx*o,fh-0.12f,e.z+nz*o);
          quad_uv(&c->s[S_FLAT],a2,e2,v3(e2.x,fh+0.3f,e2.z),v3(a2.x,fh+0.3f,a2.z),0,0,0,0,lit(206,196,176,sh));
          quad_uv(&c->s[S_FLAT],v3(a.x,fh+0.3f,a.z),v3(e.x,fh+0.3f,e.z),v3(e2.x,fh+0.3f,e2.z),v3(a2.x,fh+0.3f,a2.z),0,0,0,0,lit(226,216,196,sh)); }
        /* sloped shopfront awning over street-facing walls, in a colour fixed per building */
        if(front&&!named&&floors>0&&len>6.0f&&(hash2((int)b->v,i)%5u)<3u&&walk_clear((a.x+e.x)*0.5f+nx*1.5f,(a.z+e.z)*0.5f+nz*1.5f)>-2.2f){ static const uint8_t ac[6][3]={{150,40,40},{34,90,60},{36,60,110},{200,160,50},{120,50,90},{60,60,66}};
          const uint8_t*q=ac[hash2((int)b->v,i+9)%6u]; float d=1.5f, y0=2.85f, y1=2.35f; V3 a2=v3(a.x+nx*d,y1,a.z+nz*d),e2=v3(e.x+nx*d,y1,e.z+nz*d);
          quad_uv(&c->s[S_FLAT],a2,e2,v3(e.x,y0,e.z),v3(a.x,y0,a.z),0,0,0,0,lit(q[0],q[1],q[2],sh*1.1f));
          quad_uv(&c->s[S_FLAT],v3(a2.x,y1-0.35f,a2.z),v3(e2.x,y1-0.35f,e2.z),e2,a2,0,0,0,0,lit(q[0]*8/10,q[1]*8/10,q[2]*8/10,sh)); } }
      if(near&&b->kind==0&&front&&!named&&len>7.0f&&(hash2((int)b->v,i+3)%3u)<2u&&s==0){   /* front porch: deck, posts and a flat roof */
        float hwp=1.9f/len, t0p=0.5f-hwp, t1p=0.5f+hwp; V3 pa=v3(p.x+dx*t0p,0,p.z+dz*t0p),pe=v3(p.x+dx*t1p,0,p.z+dz*t1p);
        float pdp=porch_depth(pa,pe,nx,nz,1.8f);
        if(pdp>0){
        V3 qa=v3(pa.x+nx*pdp,0,pa.z+nz*pdp),qe=v3(pe.x+nx*pdp,0,pe.z+nz*pdp); float yr=2.55f;
        uint32_t wh=lit(214,208,196,sh),dk=lit(140,134,126,sh);
        quad_uv(&c->s[S_FLAT],v3(pa.x,0.3f,pa.z),v3(pe.x,0.3f,pe.z),v3(qe.x,0.3f,qe.z),v3(qa.x,0.3f,qa.z),0,0,0,0,lit(150,146,140,sh));
        quad_uv(&c->s[S_FLAT],v3(pa.x,yr,pa.z),v3(pe.x,yr,pe.z),v3(qe.x,yr,qe.z),v3(qa.x,yr,qa.z),0,0,0,0,lit(96,92,88,sh));
        quad_uv(&c->s[S_FLAT],v3(qa.x,yr-0.3f,qa.z),v3(qe.x,yr-0.3f,qe.z),v3(qe.x,yr,qe.z),v3(qa.x,yr,qa.z),0,0,0,0,wh);
        quad_uv(&c->s[S_FLAT],v3(qe.x,yr-0.3f,qe.z),v3(qa.x,yr-0.3f,qa.z),v3(qa.x,yr,qa.z),v3(qe.x,yr,qe.z),0,0,0,0,wh);
        quad_uv(&c->s[S_FOUND],v3(qa.x,0,qa.z),v3(qe.x,0,qe.z),v3(qe.x,0.3f,qe.z),v3(qa.x,0.3f,qa.z),0,0,0,0,lit(214,208,200,sh));
        quad_uv(&c->s[S_FOUND],v3(pa.x,0,pa.z),v3(qa.x,0,qa.z),v3(qa.x,0.3f,qa.z),v3(pa.x,0.3f,pa.z),0,0,0,0,lit(214,208,200,sh));
        quad_uv(&c->s[S_FOUND],v3(qe.x,0,qe.z),v3(pe.x,0,pe.z),v3(pe.x,0.3f,pe.z),v3(qe.x,0.3f,qe.z),0,0,0,0,lit(214,208,200,sh));
        ob_box((pa.x+qe.x)*0.5f,(pa.z+qe.z)*0.5f,dx/len,dz/len,1.9f,pdp*0.5f);
        if(stoop_score<1000.0f){ stoop_score=1000.0f+len; stoop.on=1; stoop.x=(qa.x+qe.x)*0.5f; stoop.z=(qa.z+qe.z)*0.5f; stoop.nx=nx; stoop.nz=nz; stoop.top=0.3f; stoop.porch=pdp; }
        box(&c->s[S_FLAT],qa.x,1.4f,qa.z,0.1f,1.1f,0.1f,wh,dk); box(&c->s[S_FLAT],qe.x,1.4f,qe.z,0.1f,1.1f,0.1f,wh,dk); } }
      if(near&&b->kind==0&&front&&s==0&&len>stoop_score){ int bays_=bays,k=bays_/2; float t=1.0f-(k+0.73f)/bays_;   /* no porch: steps up to the door painted on this wall */
        stoop_score=len; stoop.on=1; stoop.x=p.x+dx*t; stoop.z=p.z+dz*t; stoop.nx=nx; stoop.nz=nz; stoop.top=0.35f; stoop.porch=0; }
      if(b->kind==1){ /* parapet and cornice */
        quad_uv(&c->s[S_FLAT],v3(a.x,H,a.z),v3(e.x,H,e.z),v3(e.x,H+0.55f,e.z),v3(a.x,H+0.55f,a.z),0,0,0,0,lit(150,132,116,sh));
        if(near) quad_uv(&c->s[S_FLAT],v3(a.x+nx*0.12f,H-0.25f,a.z+nz*0.12f),v3(e.x+nx*0.12f,H-0.25f,e.z+nz*0.12f),v3(e.x+nx*0.12f,H+0.05f,e.z+nz*0.12f),v3(a.x+nx*0.12f,H+0.05f,a.z+nz*0.12f),0,0,0,0,lit(216,206,188,sh)); }
    }
    if(gable){ int s=long0?1:0; if(i==s||i==((s+2)&3)){ V3 top=i==s?ridge0:ridge1; tri(&c->s[S_FLAT],v3(p.x,H,p.z),v3(q.x,H,q.z),top,lit(188,172,150,sh),1); } }
  }
  Bk*fl=&c->s[S_FLAT]; Bk*rf=fl; uint32_t clay=0;
  float area=0; for(int i=0;i<b->nv;i++){ V3 p=bpt(b,i),q=bpt(b,(i+1)%b->nv); area+=p.x*q.z-q.x*p.z; } area=fabsf(area)*0.5f;
  if(b->kind==2||(b->kind==1&&area>700)) rf=&c->s[S_RMETAL];               /* sheds, warehouses, big-box roofs */
  else if(b->kind==0){ if(h%7==0){ rf=&c->s[S_RCLAY]; clay=1; } else rf=&c->s[S_RSHINGLE]; }  /* houses: shingles, the odd clay-tile roof */
  if(near&&b->kind==0&&(gable||hip)&&(h&3)!=3){   /* brick chimney */
    float cxm=gable?ridge0.x*0.7f+ridge1.x*0.3f:cx+1.2f, czm=gable?ridge0.z*0.7f+ridge1.z*0.3f:cz, base=H+(gable?rise*0.6f:0.8f);
    box(fl,cxm,base+0.9f,czm,0.38f,1.1f+(gable?rise*0.4f:0.0f),0.38f,lit(146,74,58,1.0f),lit(120,60,48,1.0f));
    box(fl,cxm,base+2.15f+(gable?rise*0.4f:0.0f),czm,0.46f,0.08f,0.46f,lit(170,166,158,1),lit(150,146,138,1)); }
  if(gable){ int s=long0?0:1; V3 a=bpt(b,s),bb=bpt(b,s+1),cc=bpt(b,(s+2)&3),d=bpt(b,(s+3)&3); a.y=bb.y=cc.y=d.y=H;
    /* a->bb and cc->d are the long eaves; ridge ends pair with the short edges */
    V3 rA=v3len(v3sub(ridge0,a))<v3len(v3sub(ridge1,a))?ridge0:ridge1, rB=rA.x==ridge0.x&&rA.z==ridge0.z?ridge1:ridge0;
    if(clay){ rr=rg=rb=255; }
    roof_tri(rf,a,bb,rB,lit(rr,rg,rb,1.08f),0); roof_tri(rf,a,rB,rA,lit(rr,rg,rb,1.08f),0);
    roof_tri(rf,cc,d,rA,lit(rr,rg,rb,0.82f),0); roof_tri(rf,cc,rA,rB,lit(rr,rg,rb,0.82f),0);
    if(near&&b->kind==0&&(h&1)==0&&rise>1.2f){   /* dormer window on each long slope */
      for(int sd=0;sd<2;sd++){ V3 e0=sd?cc:a,e1=sd?d:bb; V3 em=v3((e0.x+e1.x)*0.5f,H,(e0.z+e1.z)*0.5f),rm=v3((rA.x+rB.x)*0.5f,H+rise,(rA.z+rB.z)*0.5f);
        float f=0.5f; V3 pm=v3(em.x+(rm.x-em.x)*f,H+rise*f,em.z+(rm.z-em.z)*f);
        float ex=e1.x-e0.x,ez=e1.z-e0.z,el=sqrtf(ex*ex+ez*ez); if(el<4.0f) continue; ex/=el; ez/=el;
        float ox=em.x-rm.x,oz=em.z-rm.z,ol=sqrtf(ox*ox+oz*oz); if(ol<0.5f) continue; ox/=ol; oz/=ol;
        float w=0.7f,hgt=1.1f,dp=0.9f; V3 L=v3(pm.x-ex*w,pm.y,pm.z-ez*w),R=v3(pm.x+ex*w,pm.y,pm.z+ez*w);
        V3 Lf=v3(L.x+ox*dp,L.y,L.z+oz*dp),Rf=v3(R.x+ox*dp,R.y,R.z+oz*dp);
        uint32_t wl=lit(236,230,218,1),gl=lit(60,76,92,1);
        quad_uv(fl,Lf,Rf,v3(Rf.x,Rf.y+hgt,Rf.z),v3(Lf.x,Lf.y+hgt,Lf.z),0,0,0,0,wl);
        quad_uv(fl,v3(Lf.x+ex*0.2f,Lf.y+0.25f,Lf.z+ez*0.2f),v3(Rf.x-ex*0.2f,Rf.y+0.25f,Rf.z-ez*0.2f),v3(Rf.x-ex*0.2f+ox*0.02f,Rf.y+hgt-0.2f,Rf.z-ez*0.2f+oz*0.02f),v3(Lf.x+ex*0.2f+ox*0.02f,Lf.y+hgt-0.2f,Lf.z+ez*0.2f+oz*0.02f),0,0,0,0,gl);
        V3 ap=v3((Lf.x+Rf.x)*0.5f-ox*dp*0.9f,Lf.y+hgt+0.55f,(Lf.z+Rf.z)*0.5f-oz*dp*0.9f);
        V3 Lt=v3(Lf.x,Lf.y+hgt,Lf.z),Rt=v3(Rf.x,Rf.y+hgt,Rf.z);
        tri(fl,Lt,Rt,ap,lit(rr,rg,rb,1.0f),1); tri(fl,Lt,v3(L.x,L.y+hgt*0.8f,L.z),ap,lit(rr,rg,rb,0.85f),1); tri(fl,Rt,v3(R.x,R.y+hgt*0.8f,R.z),ap,lit(rr,rg,rb,0.85f),1); } } }

  else if(hip){ V3 top=v3(cx,H+(mrise>0?fminf(mrise,5.0f):1.7f),cz); for(int i=0;i<b->nv;i++){ V3 p=bpt(b,i),q=bpt(b,(i+1)%b->nv); p.y=q.y=H; if(clay){ rr=rg=rb=255; } roof_tri(rf,p,q,top,lit(rr,rg,rb,0.82f+0.09f*(i%4)),0); } }
  else { for(int t=0;t<b->nt;t++){ V3 p[3]; for(int k=0;k<3;k++){ p[k]=bpt(b,vbld_tri[(b->t+t)*3+k]); p[k].y=H; } roof_tri(rf,p[0],p[1],p[2],lit(rr,rg,rb,1.0f),0); }
    if(near&&b->kind==1&&floors>=3&&h%5==0){   /* wooden rooftop water tank on legs */
      float x=cx+((h>>8)%5)-2.0f,z=cz+((h>>12)%5)-2.0f; uint32_t wd=lit(112,82,58,1),dk=lit(70,54,40,1),ir=lit(70,72,76,1);
      for(int k=0;k<4;k++) box(fl,x+((k&1)?0.8f:-0.8f),H+0.9f,z+((k&2)?0.8f:-0.8f),0.06f,0.9f,0.06f,dk,dk);
      box(fl,x,H+2.4f,z,1.0f,0.6f,1.0f,wd,dk);
      V3 t=v3(x,H+3.7f,z),p0=v3(x-1.15f,H+3.0f,z-1.15f),p1=v3(x+1.15f,H+3.0f,z-1.15f),p2=v3(x+1.15f,H+3.0f,z+1.15f),p3=v3(x-1.15f,H+3.0f,z+1.15f);
      tri(fl,p0,p1,t,ir,1); tri(fl,p1,p2,t,ir,1); tri(fl,p2,p3,t,ir,1); tri(fl,p3,p0,t,ir,1); }
    if(near&&b->kind==1&&area>120){   /* stairwell bulkhead and vent pipes */
      float x=cx+0.5f*(((h>>4)%5)-2),z=cz+0.5f*(((h>>9)%5)-2);
      if((h&2)) box(fl,x+3.0f,H+1.2f,z-2.0f,1.1f,1.2f,1.4f,lit(150,136,122,1),lit(128,116,104,1));
      for(int k=0;k<2;k++) box(fl,x-2.5f+k*1.0f,H+0.5f,z+2.2f,0.12f,0.5f,0.12f,lit(110,112,116,1),lit(90,92,96,1)); }
    if(near&&b->kind==1){ uint32_t u=lit(156,160,164,1); float x=cx-0.9f,z=cz-0.7f;  /* rooftop unit */
      quad_uv(fl,v3(x,H+0.9f,z),v3(x+1.8f,H+0.9f,z),v3(x+1.8f,H+0.9f,z+1.4f),v3(x,H+0.9f,z+1.4f),0,0,0,0,u);
      quad_uv(fl,v3(x,H,z+1.4f),v3(x+1.8f,H,z+1.4f),v3(x+1.8f,H+0.9f,z+1.4f),v3(x,H+0.9f,z+1.4f),0,0,0,0,lit(120,124,130,1)); } }
}
/* A strip of muddy bank along one stretch of water's edge from (ax,az) to (bx,bz); (ox,oz) points to land.
   Only the part whose middle lies in this square is laid. It fades out into the water and into the grass. */
static void shore_edge(Bk*b,float ax,float az,float bx,float bz,float ox,float oz,float x0,float z0,float step,int clip){   /* clip: keep only what lies in the square */
  float len=hypotf(bx-ax,bz-az); if(len<0.5f) return;
  if(clip&&(fminf(ax,bx)>x0+CH||fmaxf(ax,bx)<x0||fminf(az,bz)>z0+CH||fmaxf(az,bz)<z0)) return;
  static const float off[4]={-2.6f,-0.9f,2.6f,4.6f},uu[4]={0.0f,0.23f,0.77f,1.0f}; static const uint8_t al[4]={0,255,255,0};
  int m=(int)(len/step)+1; uint32_t base=lit(255,255,255,1)&0x00FFFFFFu;
  for(int s=0;s<m;s++){ float t0=len*s/m,t1=len*(s+1)/m,tm=(t0+t1)*0.5f/len,mx=ax+(bx-ax)*tm,mz=az+(bz-az)*tm;
    if((clip&&(mx<x0||mz<z0||mx>=x0+CH||mz>=z0+CH))||mx<2.0f||mz<2.0f||mx>MAP_W*TS-2.0f||mz>MAP_H*TS-2.0f) continue;
    { int tx=(int)((mx+ox*4.0f)/TS),tz=(int)((mz+oz*4.0f)/TS); if(!inb(tx,tz)) continue; int g=MAP_GROUND(tx,tz); if(g==T_WATER0||g==T_ROAD) continue; }   /* water both sides, or a street there */
    Vtx v[2][4]; for(int e=0;e<2;e++){ float t=e?t1:t0,px=ax+(bx-ax)*t/len,pz=az+(bz-az)*t/len;
      for(int c=0;c<4;c++){ float x=px+ox*off[c],z=pz+oz*off[c]; v[e][c]=(Vtx){uu[c],t/8.4f,base|((uint32_t)al[c]<<24),x,base_y(x,z)+0.14f,z}; } }
    for(int c=0;c<3;c++){ Vtx*q=bk_add(b,6); q[0]=v[0][c]; q[1]=v[0][c+1]; q[2]=v[1][c+1]; q[3]=v[0][c]; q[4]=v[1][c+1]; q[5]=v[1][c]; } } }
static void build_shore(Bk*b,float x0,float z0,float step){
  for(int w=0;w<N_WPOLY;w++){ int n=wpoly[w][1]; if(n<3) continue; const uint16_t*q=&wpoly_xy[wpoly[w][0]*2];
    float area=0; for(int i=0,j=n-1;i<n;j=i++) area+=((float)q[j*2]*q[i*2+1]-(float)q[i*2]*q[j*2+1]);
    for(int i=0,j=n-1;i<n;j=i++){ float ax=q[j*2]*MAP_U,az=q[j*2+1]*MAP_U,bx=q[i*2]*MAP_U,bz=q[i*2+1]*MAP_U,l=hypotf(bx-ax,bz-az)+1e-6f,s=area>0?1.0f:-1.0f;
      shore_edge(b,ax,az,bx,bz,s*(bz-az)/l,-s*(bx-ax)/l,x0,z0,step,1); } } }

static void box(Bk*b,float x,float y,float z,float hx,float hy,float hz,uint32_t c,uint32_t c2){
  V3 p[8]; for(int i=0;i<8;i++) p[i]=v3(x+((i&1)?hx:-hx),y+((i&4)?hy:-hy),z+((i&2)?hz:-hz));
  quad_uv(b,p[0],p[1],p[5],p[4],0,0,0,0,c); quad_uv(b,p[3],p[2],p[6],p[7],0,0,0,0,c);
  quad_uv(b,p[1],p[3],p[7],p[5],0,0,0,0,c2); quad_uv(b,p[2],p[0],p[4],p[6],0,0,0,0,c2); quad_uv(b,p[4],p[5],p[7],p[6],0,0,0,0,c); }
/* Soldiers' and Sailors' Monument on the island in Monument Square */
#define MONU_X (MAP_W*TS*0.5f+28.0f)
#define MONU_Z (MAP_H*TS*0.5f+14.0f)
#define MONU_GRASS_R 11.0f
static void build_monument(Scratch*c){ Bk*b=&c->s[S_FLAT]; uint32_t a=lit(196,190,176,1),d=lit(158,152,140,1),br=lit(86,110,90,1);
  box(b,MONU_X,0.3f,MONU_Z,2.6f,0.3f,2.6f,a,d); box(b,MONU_X,0.9f,MONU_Z,1.8f,0.3f,1.8f,a,d); box(b,MONU_X,2.4f,MONU_Z,1.0f,1.2f,1.0f,a,d);
  box(b,MONU_X,7.0f,MONU_Z,0.45f,3.4f,0.45f,a,d); box(b,MONU_X,10.6f,MONU_Z,0.7f,0.2f,0.7f,a,d); box(b,MONU_X,11.7f,MONU_Z,0.28f,0.9f,0.28f,br,br); }

/* zebra crossing; stop bar and pole at signals; yield triangles and sign at the roundabout */
static void build_xing(Scratch*c,const VXing*x){
  float cx=x->x*MAP_U,cz=x->z*MAP_U,a=x->ang*6.2831853f/256,dx=cosf(a),dz=sinf(a),hw=x->hw_dm*0.1f;
  int light=x->flags&1,yield=x->flags&2,in=x->flags&4;
  uint32_t white=lit(226,226,220,1); Piece p={0};
  for(float o=-hw+0.45f;o<hw-0.2f;o+=1.0f){ p.ax=cx-dx*1.2f-dz*o; p.az=cz-dz*1.2f+dx*o; p.bx=cx+dx*1.2f-dz*o; p.bz=cz+dz*1.2f+dx*o; strip(&c->g[G_PAINT],&p,0,0.25f,white,1,3.0f,0,2.4f); }
  if(!in) return;                                  /* one-way street leading away: nobody stops here */
  /* traffic keeps right, so cars heading into the junction are on the +n side of the arm;
     on a one-way street they use the whole width */
  float side0=0.1f, side1=hw-0.1f;
  if(yield){ for(float o=side0+0.1f;o+0.6f<=side1+0.05f;o+=0.85f){ float t=-2.4f;   /* "shark teeth" pointing at the driver */
        V3 l=v3(cx+dx*t-dz*o,0,cz+dz*t+dx*o), r=v3(cx+dx*t-dz*(o+0.6f),0,cz+dz*t+dx*(o+0.6f)), tip=v3(cx+dx*(t+0.8f)-dz*(o+0.3f),0,cz+dz*(t+0.8f)+dx*(o+0.3f));
        tri(&c->g[G_PAINT],l,r,tip,white,1); } }
  else if(light){ p.ax=cx+dx*2.0f; p.az=cz+dz*2.0f; p.bx=p.ax-dz*side1; p.bz=p.az+dx*side1; strip(&c->g[G_PAINT],&p,0,0.2f,white,1,6.0f,0,side1); }
  Bk*b=&c->s[S_FLAT]; float px=cx-dz*(hw+1.0f),pz=cz+dx*(hw+1.0f); int n0=b->n; ob_box(px,pz,1,0,0.14f,0.14f);
  uint32_t pole=lit(52,70,60,1),dark=lit(36,40,38,1);
  if(yield){ float sx=-dz,sz=dx; box(b,px,0.9f,pz,0.05f,0.9f,0.05f,lit(150,154,158,1),dark);
    /* inverted triangle, red with a white centre, facing the arriving driver */
    for(int k=0;k<2;k++){ float h=k?0.26f:0.52f, y=k?2.14f:2.3f, f=k?0.03f:0.0f; uint32_t col=k?RGBA(240,240,236,255):RGBA(200,30,36,255);
      tri(b,v3(px-sx*h+dx*f,y,pz-sz*h+dz*f),v3(px+sx*h+dx*f,y,pz+sz*h+dz*f),v3(px+dx*f,y-h*1.7f,pz+dz*f),col,1); } }
  else if(light){ float hx=px+dz*2.2f, hz=pz-dx*2.2f; uint32_t head=lit(206,168,30,1);
    box(b,px,2.7f,pz,0.11f,2.7f,0.11f,pole,dark);
    box(b,(px+hx)*0.5f,5.3f,(pz+hz)*0.5f,fabsf(hx-px)*0.5f+0.05f,0.06f,fabsf(hz-pz)*0.5f+0.05f,pole,dark);
    box(b,hx,4.75f,hz,0.2f,0.5f,0.2f,head,head);
    box(b,hx,5.05f,hz,0.23f,0.11f,0.23f,RGBA(120,28,24,255),RGBA(120,28,24,255));
    box(b,hx,4.75f,hz,0.23f,0.11f,0.23f,RGBA(130,100,20,255),RGBA(130,100,20,255));
    box(b,hx,4.45f,hz,0.23f,0.11f,0.23f,RGBA(60,235,110,255),RGBA(60,235,110,255)); }
  if(b->n>n0){ float g=surf_y(px,pz,gnd0(cx,cz)+0.5f); for(int k=n0;k<b->n;k++) b->v[k].y+=g; } }

/* street furniture along sidewalks: hydrants, mailboxes, trash cans, benches */
static void build_props(Scratch*c,int cx,int cz){
  Bk*b=&c->s[S_FLAT];
  for(int k=ch_piece[cz][cx];k>=0;k=pc[k].next){ const Piece*p=&pc[k]; const VLine*l=&vline[p->line]; if(l->kind!=0) continue;
    float dx=p->bx-p->ax,dz=p->bz-p->az,len=sqrtf(dx*dx+dz*dz); if(len<4) continue; dx/=len; dz/=len; float w=l->w_dm*0.05f;
    for(float t=fmodf(19.0f-fmodf(p->d0,19.0f),19.0f);t<len;t+=19.0f){
      unsigned h=hash2((int)(p->d0+t)*7+p->line,p->line*31+3); if(h%100>=44) continue;
      int side=(h>>8)&1?1:-1; float off=side*(w+1.7f);
      float x=p->ax+dx*t-dz*off,z=p->az+dz*t+dx*off; if((int)(x/CH)!=cx||(int)(z/CH)!=cz) continue;
      int tx=(int)(x/TS),tz=(int)(z/TS); if(!inb(tx,tz)||MAP_GROUND(tx,tz)!=T_WALK||solid_at(x,z)) continue;
      float g=gnd0(x,z); int kind=(h>>12)%10; int xdom=fabsf(dx)>fabsf(dz);
      if(kind<8) ob_box(x,z,1,0,0.22f,0.22f); else ob_box(x,z,xdom?1:0,xdom?0:1,0.9f,0.25f);
      if(kind<3){ uint32_t r=lit(190,36,32,1),r2=lit(150,26,24,1); box(b,x,g+0.30f,z,0.11f,0.30f,0.11f,r,r2); box(b,x,g+0.62f,z,0.14f,0.05f,0.14f,r,r2); box(b,x,g+0.40f,z,0.2f,0.05f,0.05f,r,r2); }
      else if(kind<5){ uint32_t u=lit(40,70,160,1),u2=lit(28,52,124,1); box(b,x,g+0.55f,z,0.2f,0.3f,0.28f,u,u2); box(b,x,g+0.2f,z,0.05f,0.2f,0.05f,lit(70,70,74,1),lit(54,54,58,1)); }
      else if(kind<8){ uint32_t t1=lit(58,92,70,1),t2=lit(40,68,52,1); box(b,x,g+0.45f,z,0.24f,0.45f,0.24f,t1,t2); box(b,x,g+0.93f,z,0.27f,0.04f,0.27f,lit(48,48,52,1),lit(36,36,40,1)); }
      else { uint32_t wd=lit(138,92,52,1),wd2=lit(104,68,38,1); float hx_=xdom?0.9f:0.25f,hz_=xdom?0.25f:0.9f; box(b,x,g+0.45f,z,hx_,0.06f,hz_,wd,wd2);
        box(b,x-(xdom?0:side*-0.0f)-(xdom?0:0),g+0.75f,z,xdom?0.9f:0.05f,0.22f,xdom?0.05f:0.9f,wd,wd2);
        box(b,x+(xdom?0.75f:0),g+0.22f,z+(xdom?0:0.75f),0.05f,0.22f,0.05f,lit(60,60,64,1),lit(46,46,50,1)); box(b,x-(xdom?0.75f:0),g+0.22f,z-(xdom?0:0.75f),0.05f,0.22f,0.05f,lit(60,60,64,1),lit(46,46,50,1)); } } } }

/* does another roadway run through (x,z) near height top: the lanes of another deck (its width less the 3 m
   shoulder), or a street on the ground beside this one? */
static int other_road(float x,float z,float top,int k){ float h,off;
  if(deck_cell(x,z)) for(int q=0;q<n_deck;q++) if(q!=k&&deck_cover(q,x,z,&h,&off)&&fabsf(h-top)<2.5f&&off<deck[q].hw-2.5f) return 1;
  for(int pz_=(int)(z/CH)-1;pz_<=(int)(z/CH)+1;pz_++)for(int px_=(int)(x/CH)-1;px_<=(int)(x/CH)+1;px_++){ if(px_<0||pz_<0||px_>=NCH||pz_>=NCH) continue;
    for(int q=ch_piece[pz_][px_];q>=0;q=pc[q].next){ const Piece*p=&pc[q]; const VLine*l=&vline[p->line]; if(l->kind>2) continue;
      float ux=p->bx-p->ax,uz=p->bz-p->az,t=((x-p->ax)*ux+(z-p->az)*uz)/(ux*ux+uz*uz+1e-6f); t=t<0?0:t>1?1:t;
      if(hypotf(x-p->ax-ux*t,z-p->az-uz*t)<l->w_dm*0.05f&&!on_deck(p->ax,p->az,p->bx,p->bz,0)&&fabsf(terrain_y(x,z)-top)<2.5f) return 1; } }
  return 0; }
/* ---- rounded intersection corners: find every node where 3+ streets meet and fill a fillet between each pair of neighbouring streets ---- */
typedef struct{ float x,z,dx,dz,w,len; long long key; } JE;
typedef struct{ int s,n,next; } Junc;
static JE *je; static Junc *jct; static int nje,njct; static int jhead[NCH][NCH]; static int jbuilt;
static int je_cmp(const void*a,const void*b){ long long x=((const JE*)a)->key,y=((const JE*)b)->key; return x<y?-1:x>y; }
static void build_junctions(void){
  jbuilt=1; for(int z=0;z<NCH;z++)for(int x=0;x<NCH;x++) jhead[z][x]=-1;
  int cnt=0; for(int i=0;i<npc;i++) if(vline[pc[i].line].kind==0) cnt+=2;
  je=malloc(sizeof(JE)*(cnt+1)); jct=malloc(sizeof(Junc)*(cnt/2+1)); if(!je||!jct){ nje=njct=0; return; }
  for(int i=0;i<npc;i++){ const Piece*p=&pc[i]; const VLine*l=&vline[p->line]; if(l->kind!=0) continue;
    float dx=p->bx-p->ax,dz=p->bz-p->az,len=sqrtf(dx*dx+dz*dz); if(len<1.0f) continue; float w=l->w_dm*0.05f;
    JE a={p->ax,p->az,dx/len,dz/len,w,len,((long long)lroundf(p->ax*2)<<24)+lroundf(p->az*2)}; je[nje++]=a;
    JE b={p->bx,p->bz,-dx/len,-dz/len,w,len,((long long)lroundf(p->bx*2)<<24)+lroundf(p->bz*2)}; je[nje++]=b; }
  qsort(je,nje,sizeof(JE),je_cmp);
  for(int i=0;i<nje;){ int j=i; while(j<nje&&je[j].key==je[i].key) j++;
    if(j-i>=2&&j-i<=8){ int cx=(int)(je[i].x/CH),cz=(int)(je[i].z/CH); if(cx>=0&&cz>=0&&cx<NCH&&cz<NCH){ jct[njct]=(Junc){i,j-i,jhead[cz][cx]}; jhead[cz][cx]=njct++; } }
    i=j; } }
/* is (x,z) well out in the lanes of some street? A corner curb built for one junction must not lie across another. */
static int in_lanes(float x,float z,int own){
  for(int pz_=(int)(z/CH)-1;pz_<=(int)(z/CH)+1;pz_++)for(int px_=(int)(x/CH)-1;px_<=(int)(x/CH)+1;px_++){ if(px_<0||pz_<0||px_>=NCH||pz_>=NCH) continue;
    for(int q=ch_piece[pz_][px_];q>=0;q=pc[q].next){ const Piece*p=&pc[q]; const VLine*l=&vline[p->line]; if(l->kind!=0||p->line==own) continue;
      float ux=p->bx-p->ax,uz=p->bz-p->az,t=((x-p->ax)*ux+(z-p->az)*uz)/(ux*ux+uz*uz+1e-6f); t=t<0?0:t>1?1:t;
      if(hypotf(x-p->ax-ux*t,z-p->az-uz*t)<l->w_dm*0.05f-0.25f) return 1; } }
  return 0; }
static void build_fillets(Scratch*c,int cx,int cz){
  if(!jbuilt) build_junctions();
  for(int q=jhead[cz][cx];q>=0;q=jct[q].next){ JE e[8]; int n=jct[q].n; for(int i=0;i<n;i++) e[i]=je[jct[q].s+i];
    float ang[8]; for(int i=0;i<n;i++) ang[i]=atan2f(e[i].dz,e[i].dx);
    for(int i=1;i<n;i++){ JE t=e[i]; float ta=ang[i]; int k=i-1; while(k>=0&&ang[k]>ta){ e[k+1]=e[k]; ang[k+1]=ang[k]; k--; } e[k+1]=t; ang[k+1]=ta; }
    float nx=e[0].x,nz=e[0].z;
    if(n==2){   /* a bend: fill only the outer wedge that the two side bands leave open */
      uint32_t sc=lit(232,228,218,1); float wmax=fmaxf(e[0].w,e[1].w);
      float a1=ang[0],a2=ang[1]; if(a2<a1){ float t=a1; a1=a2; a2=t; } float d=a2-a1,from,sweep;
      if(d<3.14159265f){ from=a2+1.5707963f; sweep=3.14159265f-d; } else { from=a1+1.5707963f; sweep=d-3.14159265f; }
      if(sweep>0.02f){ int M=(int)(sweep/0.2f)+1; float r0=wmax-0.1f,r1=wmax+2.5f;
        for(int qq=0;qq<M;qq++){ float t0=from+sweep*qq/M,t1=from+sweep*(qq+1)/M;
          V3 a0=v3(nx+cosf(t0)*r0,0,nz+sinf(t0)*r0),aa=v3(nx+cosf(t0)*r1,0,nz+sinf(t0)*r1),b0=v3(nx+cosf(t1)*r0,0,nz+sinf(t1)*r0),b1=v3(nx+cosf(t1)*r1,0,nz+sinf(t1)*r1);
          tri(&c->g[G_WALK],a0,aa,b1,sc,0.3f); tri(&c->g[G_WALK],a0,b1,b0,sc,0.3f); } }
      continue; }
    for(int i=0;i<n;i++){ const JE*A=&e[i],*B=&e[(i+1)%n]; float cs=A->dx*B->dx+A->dz*B->dz,cr=A->dx*B->dz-A->dz*B->dx; float sn=fabsf(cr);
      float gap=ang[(i+1)%n]-ang[i]; if(gap<=0) gap+=6.2831853f; if(gap<0.44f||gap>2.7f||sn<0.2f) continue;
      float px=-A->dz,pz=A->dx; if(px*B->dx+pz*B->dz<0){ px=-px; pz=-pz; }
      float w1=A->w,w2=B->w,rho=3.4f; float s1=0,s2=0; int ok=0;
      for(int it=0;it<4;it++){ s1=(w2+rho+(w1+rho)*cs)/sn; s2=(w1+rho+(w2+rho)*cs)/sn; if(s1<A->len*0.9f&&s2<B->len*0.9f){ ok=1; break; } rho*=0.7f; }
      if(!ok) continue;
      float Kx=(w2+w1*cs)/sn,Ky=w1, cxl=s1,cyl=w1+rho;
      #define FW(X,Y) v3(nx+A->dx*(X)+px*(Y),0,nz+A->dz*(X)+pz*(Y))
      float a0=atan2f(cs,-sn),a1=4.712389f; /* from theta+pi/2 down to 3pi/2 */
      if(a0<0) a0+=6.2831853f; a0=a1-(3.14159265f-acosf(cs)); float sweep=a1-a0; const int M=6;
      V3 K=FW(Kx,Ky); uint32_t col=lit(245,245,250,1),cb=lit(255,252,244,1); V3 pr=FW(cxl+rho*cosf(a0),cyl+rho*sinf(a0)),prr=FW(cxl+(rho+0.3f)*cosf(a0),cyl+(rho+0.3f)*sinf(a0));
      for(int m=1;m<=M;m++){ float a=a0+sweep*m/M; V3 pa=FW(cxl+rho*cosf(a),cyl+rho*sinf(a)),pb=FW(cxl+(rho+0.3f)*cosf(a),cyl+(rho+0.3f)*sinf(a));
        tri(&c->g[G_ROAD],K,pr,pa,col,0.22f); if(!in_lanes((pr.x+pa.x+prr.x+pb.x)*0.25f,(pr.z+pa.z+prr.z+pb.z)*0.25f,-1)){ tri(&c->g[G_PAINT],pr,prr,pb,cb,0.3f); tri(&c->g[G_PAINT],pr,pb,pa,cb,0.3f); } pr=pa; prr=pb; }
      #undef FW
    } } }
#ifdef SKIPG
#define SKIPG_CHECK(g) if((g)==SKIPG) continue;
#else
#define SKIPG_CHECK(g)
#endif
int world_builds, world_fail, world_fi[3];
static int g_empty;
/* Seat a building on a slope: its floor sits at the highest ground around the footprint so no side is buried
   (limited to 3.5 m above the lowest on very steep lots), and a stone foundation fills the gap on the low side.
   Things standing away from the walls (porch posts and the like) reach down to the ground. */
static float wall_dist2(const VBld*b,float x,float z){ float best=1e18f;
  for(int i=0;i<b->nv;i++){ V3 p=bpt(b,i),q=bpt(b,(i+1)%b->nv); float ux=q.x-p.x,uz=q.z-p.z,t=((x-p.x)*ux+(z-p.z)*uz)/(ux*ux+uz*uz+1e-6f); t=t<0?0:t>1?1:t;
    float dx=x-p.x-ux*t,dz=z-p.z-uz*t,d=dx*dx+dz*dz; if(d<best) best=d; }
  return best; }
static float floor_level(const VBld*vb,float*low){ float lo=1e9f,hi=-1e9f;
  for(int i=0;i<vb->nv;i++){ V3 p=bpt(vb,i),q=bpt(vb,(i+1)%vb->nv);
    for(int k=0;k<2;k++){ float g=gnd0(p.x+(q.x-p.x)*0.5f*k,p.z+(q.z-p.z)*0.5f*k); if(g<lo)lo=g; if(g>hi)hi=g; } }
  if(low) *low=lo; return hi<lo+3.5f?hi:lo+3.5f; }
static void flat_quad(Bk*b,V3 p0,V3 p1,V3 p2,V3 p3,uint32_t col){ quad_uv(b,p0,p1,p2,p3,0,0,0,0,col); }
/* a flight of steps from (x,z) at height top, running toward (dx,dz) down to height foot */
static void flight(Scratch*c,float x,float z,float dx,float dz,float hw,float top,float foot,int n){
  Bk*B=&c->s[S_STEP]; float tread=0.28f,rh=(top-foot)/n,lx=-dz*hw,lz=dx*hw;
  uint32_t face=lit(160,156,150,1),flat=lit(232,228,220,1),side=lit(138,134,128,1);
  for(int i=0;i<n;i++){ float d0=i*tread,d1=d0+tread,y0=top-i*rh,y1=y0-rh,ax=x+dx*d0,az=z+dz*d0,ex=x+dx*d1,ez=z+dz*d1;
    flat_quad(B,v3(ax-lx,y1,az-lz),v3(ax+lx,y1,az+lz),v3(ax+lx,y0,az+lz),v3(ax-lx,y0,az-lz),face);
    if(i==n-1) break;
    flat_quad(B,v3(ax-lx,y1,az-lz),v3(ax+lx,y1,az+lz),v3(ex+lx,y1,ez+lz),v3(ex-lx,y1,ez-lz),flat);
    for(int s=-1;s<=1;s+=2){ float ox=lx*s,oz=lz*s,g0=gnd0(ax+ox,az+oz),g1=gnd0(ex+ox,ez+oz);
      flat_quad(B,v3(ax+ox,fminf(g0,y1)-0.1f,az+oz),v3(ex+ox,fminf(g1,y1)-0.1f,ez+oz),v3(ex+ox,y1,ez+oz),v3(ax+ox,y1,az+oz),side); } } }
/* steps needed to get from top down to the ground at the far end of a flight starting at (x,z) */
static int step_count(float x,float z,float dx,float dz,float top,float*foot){ int n=1; float g=gnd0(x,z);
  for(int it=0;it<3;it++){ n=(int)ceilf((top-g)/0.22f); if(n<1)n=1; if(n>18)n=18; g=gnd0(x+dx*0.28f*n,z+dz*0.28f*n); }
  *foot=fminf(g,top-0.12f); return n; }
static void build_steps(Scratch*c,float base){
  float top=base+stoop.top,x=stoop.x,z=stoop.z,nx=stoop.nx,nz=stoop.nz,tx=-nz,tz=nx,land=stoop.porch>0?0.0f:0.9f,foot;
  if(top-gnd0(x+nx*(land+0.3f),z+nz*(land+0.3f))<0.2f) return;
  float sx=x+nx*land,sz=z+nz*land; int n=step_count(sx,sz,nx,nz,top,&foot); float run=n*0.28f;
  int straight=walk_clear(sx+nx*run,sz+nz*run)>=0&&walk_clear(sx+nx*run+tx*0.7f,sz+nz*run+tz*0.7f)>=0&&walk_clear(sx+nx*run-tx*0.7f,sz+nz*run-tz*0.7f)>=0;
  float side=gnd0(x+tx*3,z+tz*3)<gnd0(x-tx*3,z-tz*3)?1.0f:-1.0f, off=stoop.porch>0?-0.55f:0.45f;   /* no room in front: run down along the wall, toward the low side */
  if(!straight){ float half=stoop.porch>0?1.9f:0.65f; int ok=0;
    for(int t=0;t<2&&!ok;t++,side=ok?side:-side){ sx=x+nx*off+tx*side*half; sz=z+nz*off+tz*side*half; n=step_count(sx,sz,tx*side,tz*side,top,&foot); float len=(n-1)*0.28f+0.1f;
      ok=walk_clear(sx+nx*0.45f,sz+nz*0.45f)>=-0.3f&&walk_clear(sx+tx*side*len+nx*0.45f,sz+tz*side*len+nz*0.45f)>=-0.3f; }
    if(!ok) return; }                                                       /* nowhere for steps that keeps off the sidewalk */
  else if(walk_clear(sx+nx*run,sz+nz*run)<-0.3f) return;
  if(land>0&&walk_clear(x+nx*(straight?land:0.9f),z+nz*(straight?land:0.9f))<-0.4f) return;
  if(land>0){ Bk*B=&c->s[S_STEP]; float w=0.65f,d=straight?land:0.9f; uint32_t flat=lit(232,228,220,1),face=lit(150,146,140,1);   /* the stoop outside the door */
    V3 a=v3(x-tx*w,top,z-tz*w),e=v3(x+tx*w,top,z+tz*w),f=v3(e.x+nx*d,top,e.z+nz*d),g=v3(a.x+nx*d,top,a.z+nz*d);
    flat_quad(B,a,e,f,g,flat);
    V3 ring[4]={a,g,f,e}; for(int k=0;k<3;k++){ V3 p=ring[k],q=ring[k+1];
      flat_quad(B,v3(p.x,fminf(gnd0(p.x,p.z),top)-0.1f,p.z),v3(q.x,fminf(gnd0(q.x,q.z),top)-0.1f,q.z),q,p,face); } }
  { float fx=straight?nx:tx*side,fz=straight?nz:tz*side,hw=straight?0.65f:0.45f,run_=(n-1)*0.28f+0.1f; flight(c,sx,sz,fx,fz,hw,top,foot,n);
    ob_box(sx+fx*run_*0.5f,sz+fz*run_*0.5f,fx,fz,run_*0.5f,hw); if(land>0) ob_box(x+nx*0.45f,z+nz*0.45f,tx,tz,0.65f,0.45f); } }
/* lay the stone and concrete tiles over triangles by where they are: flat ones from above, walls from the side */
static void map_stone(Bk*b,int from){
  if(b->n<=from) return;
  float ox=floorf(b->v[from].x/1.6f)-24,oz=floorf(b->v[from].z/1.6f)-24,oy=floorf(b->v[from].y/1.6f)+24;   /* keep the coordinates positive */
  for(int k=from;k+2<b->n;k+=3){ Vtx*v=&b->v[k];
    float ux=v[1].x-v[0].x,uy=v[1].y-v[0].y,uz=v[1].z-v[0].z,wx=v[2].x-v[0].x,wy=v[2].y-v[0].y,wz=v[2].z-v[0].z;
    float nx=uy*wz-uz*wy,ny=uz*wx-ux*wz,nz=ux*wy-uy*wx; int top=fabsf(ny)>fabsf(nx)+fabsf(nz),alongx=fabsf(nz)>=fabsf(nx);
    for(int i=0;i<3;i++){ float px=v[i].x/1.6f-ox,pz=v[i].z/1.6f-oz; v[i].u=top?px:alongx?px:pz; v[i].v=top?pz:oy-v[i].y/1.6f; } } }
static void seat_building(Scratch*c,const VBld*vb,const int*n0,int near){
  float lo,base=floor_level(vb,&lo);
  for(int i=0;i<=S_N;i++) for(int k=n0[i];k<c->s[i].n;k++){ Vtx*v=&c->s[i].v[k];
    if(v->y<0.02f){ if(wall_dist2(vb,v->x,v->z)<0.12f) v->y=base; else { float g=gnd0(v->x,v->z); v->y=(g<base?g:base)-0.1f; } } else v->y+=base; }
  uint32_t stone=lit(226,220,210,1),shade=lit(190,184,176,1),sill=lit(188,180,166,1);
  for(int i=0;i<vb->nv;i++){ V3 p=bpt(vb,i),q=bpt(vb,(i+1)%vb->nv); float len=hypotf(q.x-p.x,q.z-p.z); int m=near?(int)(len/5.0f)+1:1;
    for(int s=0;s<m;s++){ float t0=(float)s/m,t1=(float)(s+1)/m,ax=p.x+(q.x-p.x)*t0,az=p.z+(q.z-p.z)*t0,ex=p.x+(q.x-p.x)*t1,ez=p.z+(q.z-p.z)*t1;
      float ga=gnd0(ax,az),ge=gnd0(ex,ez); if(ga>base-0.03f&&ge>base-0.03f) continue;
      float ya=(ga<base?ga:base)-0.15f,ye=(ge<base?ge:base)-0.15f;
      quad_uv(&c->s[S_FOUND],v3(ax,ya,az),v3(ex,ye,ez),v3(ex,base-0.14f,ez),v3(ax,base-0.14f,az),0,0,0,0,(i&1)?stone:shade);
      quad_uv(&c->s[S_FLAT],v3(ax,base-0.14f,az),v3(ex,base-0.14f,ez),v3(ex,base,ez),v3(ax,base,az),0,0,0,0,sill); } }
  if(near&&stoop.on) build_steps(c,base);
  map_stone(&c->s[S_FOUND],n0[S_FOUND]); map_stone(&c->s[S_STEP],n0[S_STEP]); }
/* A new square of town takes many milliseconds to build, so it is built a little at a time in the spare
   part of each frame. On the PSP the builder has its own thread, which runs only while the main thread waits for it. */
static int job_slicing;
static void build_chunk(Chunk*dst,int cx,int cz,int lod){ world_builds++; g_empty=0; n_ob=0;
  Scratch*c=&sc;
  for(int i=0;i<G_N;i++){ c->g[i].n=0; c->g[i].gnd=1; c->g[i].dev=i!=G_WATER; c->g[i].lift=i<=G_ROCK?0.0f:(i==G_WALK?0.07f:i==G_PAINT?0.15f:i==G_RAIL?0.11f:i==G_WATER?0.08f:0.11f); } for(int i=0;i<=S_N;i++)c->s[i].n=0;
  float x0=cx*CH,z0=cz*CH; int near=lod==0; build_far=!near; n_joint=0;
  int gn=near?16:8; float gs=CH/gn;   /* aligned to the 10 m height grid; near chunks use 5 m cells so paved/grass edges follow the aerial photo */
  for(int j=0;j<gn;j++)for(int i=0;i<gn;i++){ if(!i) build_yield(); V3 a=v3(x0+i*gs,0,z0+j*gs),b=v3(x0+(i+1)*gs,0,z0+j*gs),d=v3(x0+i*gs,0,z0+(j+1)*gs),e=v3(x0+(i+1)*gs,0,z0+(j+1)*gs);
    int u=(int)((x0+(i+0.5f)*gs)/5.0f),v=(int)((z0+(j+0.5f)*gs)/5.0f), paved=cover_paved[(v*COVER_N+u)/8]>>(u&7)&1; { float mx=x0+(i+0.5f)*gs-MONU_X,mz=z0+(j+0.5f)*gs-MONU_Z; if(mx*mx+mz*mz<MONU_GRASS_R*MONU_GRASS_R) paved=0; }
    float k=0.95f+(hash2(cx*16+i,cz*16+j)%10)*0.01f; int layer=paved?G_PAVE:G_GRASS; int rock=0; if(paved){ float cxm=x0+(i+0.5f)*gs,czm=z0+(j+0.5f)*gs; float sx=gnd0(cxm+gs*0.5f,czm)-gnd0(cxm-gs*0.5f,czm),sz=gnd0(cxm,czm+gs*0.5f)-gnd0(cxm,czm-gs*0.5f); if(sx*sx+sz*sz>0.09f*gs*gs){ rock=1; layer=G_ROCK; } }
    uint32_t col=rock?lit(170,166,128,k):paved?lit(245,245,250,1):lit(226,232,208,k); { float us=paved?0.22f:0.2f; tri(&c->g[layer],a,b,e,col,us); tri(&c->g[layer],a,e,d,col,us); } }
  float step=near?5.0f:25.0f;
  build_shore(&c->g[G_SHORE],x0,z0,near?6.0f:18.0f);
  for(int k=ch_piece[cz][cx];k>=0;k=pc[k].next){ build_yield(); const Piece*p=&pc[k]; const VLine*l=&vline[p->line]; float w=l->w_dm*0.05f;
    float len=sqrtf((p->bx-p->ax)*(p->bx-p->ax)+(p->bz-p->az)*(p->bz-p->az));
    tri_deck=l->kind!=3&&l->kind!=4&&on_deck(p->ax,p->az,p->bx,p->bz,&tri_ref);
    if(l->kind==3){ strip(&c->g[G_WATER],p,0,w,lit(255,255,255,1),0.08f,step,0,len); disc(&c->g[G_WATER],p->ax,p->az,w,lit(255,255,255,1),0.08f); disc(&c->g[G_WATER],p->bx,p->bz,w,lit(255,255,255,1),0.08f);   /* creek and river banks, both sides */
      float nx=-(p->bz-p->az)/(len+0.001f),nz=(p->bx-p->ax)/(len+0.001f); for(int e=-1;e<=1;e+=2) shore_edge(&c->g[G_SHORE],p->ax+e*nx*w,p->az+e*nz*w,p->bx+e*nx*w,p->bz+e*nz*w,e*nx,e*nz,x0,z0,near?6.0f:18.0f,0); }
    else if(l->kind==4){   /* where the train's trestle carries the line, no flat track underneath it */
      float ux=(p->bx-p->ax)/(len+0.001f),uz=(p->bz-p->az)/(len+0.001f); int high=0; for(float t=0;t<=len;t+=5.0f) high|=rail_lifted(p->ax+ux*t,p->az+uz*t);
      for(float a0=0;a0<len;a0+=high?5.0f:len){ float a1=high?fminf(len,a0+5.0f):len; if(high&&rail_lifted(p->ax+ux*(a0+a1)*0.5f,p->az+uz*(a0+a1)*0.5f)) continue;
        strip(&c->g[G_RAIL],p,0,1.5f,lit(128,118,106,1),1,step,a0,a1);
        if(near) for(float t=a0+fmodf(1.6f-fmodf(p->d0+a0,1.6f),1.6f);t<a1;t+=1.6f) strip(&c->g[G_RAIL],p,0,1.15f,lit(84,60,42,1),1,3.0f,t,t+0.35f);
        strip(&c->g[G_RAIL],p,-0.72f,0.07f,lit(172,176,182,1),1,step,a0,a1); strip(&c->g[G_RAIL],p,0.72f,0.07f,lit(172,176,182,1),1,step,a0,a1); } }
    else {
      int bk=l->kind==2?G_DIRT:G_ROAD; uint32_t col=l->kind==1?lit(214,208,200,1):lit(245,245,250,1);
      strip(&c->g[bk],p,0,w,col,0.22f,step,0,len); disc(&c->g[bk],p->ax,p->az,w,col,0.22f); disc(&c->g[bk],p->bx,p->bz,w,col,0.22f);
      if(l->kind==0){ uint32_t s=lit(232,228,218,1); strip(&c->g[G_WALK],p,-w-1.2f,1.3f,s,0.3f,step,0,len); strip(&c->g[G_WALK],p,w+1.2f,1.3f,s,0.3f,step,0,len);   /* side bands only: nothing under the road to poke through it */
      }
      if(l->oneway){ uint32_t wh=lit(222,222,214,1);
        if(near){ if(l->w_dm>=94) for(float t=fmodf(6.0f-fmodf(p->d0,6.0f),6.0f);t<len;t+=6.0f){ float m=(t+1.0f)/len; if(!in_lanes(p->ax+(p->bx-p->ax)*m,p->az+(p->bz-p->az)*m,p->line)) strip(&c->g[G_PAINT],p,0,0.1f,wh,1,5.0f,t,t+2.0f); }
          for(float t=fmodf(28.0f-fmodf(p->d0+17.0f,28.0f),28.0f);t+3.2f<len;t+=28.0f){ float ux=(p->bx-p->ax)/len,uz=(p->bz-p->az)/len;
            for(int side=-1;side<=1;side+=2){ float o=side*w*0.5f, bx0=p->ax+ux*t-uz*o, bz0=p->az+uz*t+ux*o;
              if(in_lanes(bx0+ux*1.5f,bz0+uz*1.5f,p->line)) continue;
              Piece a={0}; a.ax=bx0; a.az=bz0; a.bx=bx0+ux*2.0f; a.bz=bz0+uz*2.0f; strip(&c->g[G_PAINT],&a,0,0.1f,wh,1,4.0f,0,2.0f);
              tri(&c->g[G_PAINT],v3(a.bx-uz*0.42f,0,a.bz+ux*0.42f),v3(a.bx+uz*0.42f,0,a.bz-ux*0.42f),v3(a.bx+ux*1.1f,0,a.bz+uz*1.1f),wh,1); } } } }
      else if(l->w_dm>=94&&l->kind!=2){ uint32_t y=lit(236,192,44,1);
        if(l->w_dm>=100){ strip(&c->g[G_PAINT],p,-0.14f,0.06f,y,1,step,0,len); strip(&c->g[G_PAINT],p,0.14f,0.06f,y,1,step,0,len); }
        else if(near) for(float t=fmodf(6.0f-fmodf(p->d0,6.0f),6.0f);t<len;t+=6.0f) strip(&c->g[G_PAINT],p,0,0.08f,y,1,5.0f,t,t+2.5f); }
    } }
  tri_deck=0;
  if(near){ uint32_t curb=lit(255,252,244,1);   /* after all sidewalks, before any road paints over it */
    for(int k=ch_piece[cz][cx];k>=0;k=pc[k].next){ build_yield(); const Piece*p=&pc[k]; const VLine*l=&vline[p->line]; if(l->kind!=0) continue; float w=l->w_dm*0.05f;
      float len=sqrtf((p->bx-p->ax)*(p->bx-p->ax)+(p->bz-p->az)*(p->bz-p->az));
      tri_deck=on_deck(p->ax,p->az,p->bx,p->bz,&tri_ref);
      strip(&c->g[G_WALK],p,-w-0.14f,0.14f,curb,0.3f,step,0,len); strip(&c->g[G_WALK],p,w+0.14f,0.14f,curb,0.3f,step,0,len); }
    tri_deck=0;
    build_yield(); build_fillets(c,cx,cz); build_yield();
    for(int i=0;i<N_XING;i++) if((int)(vxing[i].x*MAP_U/CH)==cx&&(int)(vxing[i].z*MAP_U/CH)==cz) { build_yield(); build_xing(c,&vxing[i]); } }
  /* West Market Street frontage of the Coleman House and its neighbours: the sidewalk runs right up to the wall */
  { const float H=MAP_W*TS*0.5f; Piece a={0}; a.ax=H-42.2f; a.az=H+85.5f; a.bx=H+0.1f; a.bz=H+50.7f;
    if((int)((a.ax+a.bx)*0.5f/CH)==cx&&(int)((a.az+a.bz)*0.5f/CH)==cz) strip(&c->g[G_WALK],&a,-2.6f,2.9f,lit(232,228,218,1),0.3f,step,0,55.0f); }
  build_yield(); if(near) build_props(c,cx,cz);
  build_yield();
  for(int b=ch_bld[cz][cx];b>=0;b=bld_next[b]){ build_yield(); const VBld*vb=&vbld[b]; int n0[S_N+1]; for(int i=0;i<=S_N;i++) n0[i]=c->s[i].n;
    stoop.on=0; stoop_score=0; build_building(c,vb,near);
    build_yield(); seat_building(c,vb,n0,near); }
  for(int k=0;k<n_deck;k++){ build_yield(); const VBridge*br=&deck[k]; float mx=(br->ax+br->bx)*0.5f,mz=(br->az+br->bz)*0.5f; if((int)(mx/CH)!=cx||(int)(mz/CH)!=cz) continue;
    float dx=br->bx-br->ax,dz=br->bz-br->az,len=sqrtf(dx*dx+dz*dz); if(len<0.5f) continue; dx/=len; dz/=len;
    int m=(int)(len/5.0f)+1; uint32_t cc=lit(176,174,168,0.95f),cd=lit(140,138,132,1),ct=lit(196,194,188,1),under=lit(96,94,90,1),top=lit(120,118,116,1);
    Bk*bk=&c->s[S_FLAT];
    for(int q=0;q<m;q++){ float t0=len*q/m,t1=len*(q+1)/m,f0=t0/len,f1=t1/len,y0=br->ha+(br->hb-br->ha)*f0,y1=br->ha+(br->hb-br->ha)*f1;
      float ax=br->ax+dx*t0,az=br->az+dz*t0,bx=br->ax+dx*t1,bz=br->az+dz*t1,wx=-dz*br->hw,wz=dx*br->hw;
      if(y0-terrain_y(ax,az)<0.9f&&y1-terrain_y(bx,bz)<0.9f) continue;
      /* the slab follows the same eased surface as the road on it, so an overlapping carriageway cannot bury the lanes */
      /* five strips: a shoulder each side, outside the 'road half width = hw-3' line, and three across the lanes */
      float road=br->hw>3.5f?(br->hw-3.0f)/br->hw:0.5f,cut_[6]={-1.0f,-road,-road/3.0f,road/3.0f,road,1.0f};
      for(int u=0;u<5;u++){ float s0=cut_[u],s1=cut_[u+1];
        if(u==0||u==4){ float out=u==0?s0:s1,in=u==0?s1:s0,tm=(y0+y1)*0.5f; int hit=0;   /* never lay a shoulder over the lanes beside it */
          for(int e=0;e<3&&!hit;e++){ float f=e*0.5f,cx_=ax+(bx-ax)*f,cz_=az+(bz-az)*f,v_=(out+in)*0.5f; hit=other_road(cx_+wx*v_,cz_+wz*v_,tm,k)||other_road(cx_+wx*out*0.95f,cz_+wz*out*0.95f,tm,k); }
          if(hit) continue; }
        float qx[4]={ax+wx*s0,bx+wx*s0,bx+wx*s1,ax+wx*s1},qz[4]={az+wz*s0,bz+wz*s0,bz+wz*s1,az+wz*s1},qy[4]={y0,y1,y1,y0};
        for(int v=0;v<4;v++){ float h; if(deck_at(qx[v],qz[v],qy[v],&h)&&fabsf(h-qy[v])<2.5f) qy[v]=h; qy[v]-=0.14f; }
        /* in with the paving: it is drawn before the road paint and the road then goes on top */
        quad_uv(&c->g[G_PAVE],v3(qx[0],qy[0],qz[0]),v3(qx[1],qy[1],qz[1]),v3(qx[2],qy[2],qz[2]),v3(qx[3],qy[3],qz[3]),0,0,1,1,top);
        /* the underside of the same strip */
        quad_uv(&c->g[G_PAVE],v3(qx[1],y1-0.7f,qz[1]),v3(qx[0],y0-0.7f,qz[0]),v3(qx[3],y0-0.7f,qz[3]),v3(qx[2],y1-0.7f,qz[2]),0,0,1,1,under); }
      for(int side=-1;side<=1;side+=2){ float x0=ax+wx*side*0.95f,z0=az+wz*side*0.95f,x1=bx+wx*side*0.95f,z1=bz+wz*side*0.95f,ix=-dz*side*0.3f,iz=dx*side*0.3f;
        if(deck_inside((x0+x1)*0.5f,(z0+z1)*0.5f,(y0+y1)*0.5f,k)) continue;
        /* fascia and parapet: outer face, inner face and top */
        quad_uv(bk,v3(x0,y0-0.7f,z0),v3(x1,y1-0.7f,z1),v3(x1,y1+0.95f,z1),v3(x0,y0+0.95f,z0),0,0,1,1,cc);
        quad_uv(bk,v3(x1,y1-0.1f,z1),v3(x0,y0-0.1f,z0),v3(x0,y0+0.95f,z0),v3(x1,y1+0.95f,z1),0,0,1,1,cd);
        quad_uv(bk,v3(x0,y0+0.95f,z0),v3(x1,y1+0.95f,z1),v3(x1-ix,y1+0.95f,z1-iz),v3(x0-ix,y0+0.95f,z0-iz),0,0,1,1,ct); } }
    /* a pier under the joint, unless a road runs through there */
    if(deck_join[k]&1){ float y=br->ha,g=terrain_y(br->ax,br->az); int clear=y-g>3.0f;
      for(int pz_=(int)(br->az/CH)-1;clear&&pz_<=(int)(br->az/CH)+1;pz_++)for(int px_=(int)(br->ax/CH)-1;clear&&px_<=(int)(br->ax/CH)+1;px_++){ if(px_<0||pz_<0||px_>=NCH||pz_>=NCH) continue;
        for(int q=ch_piece[pz_][px_];q>=0;q=pc[q].next){ const Piece*p=&pc[q]; const VLine*l=&vline[p->line]; if(l->kind==3||on_deck(p->ax,p->az,p->bx,p->bz,0)) continue;
          float ux=p->bx-p->ax,uz=p->bz-p->az,t=((br->ax-p->ax)*ux+(br->az-p->az)*uz)/(ux*ux+uz*uz+1e-6f); t=t<0?0:t>1?1:t; if(hypotf(br->ax-p->ax-ux*t,br->az-p->az-uz*t)<l->w_dm*0.05f+2.0f){ clear=0; break; } } }
      if(clear) box(bk,br->ax,(g+y-0.7f)*0.5f,br->az,1.0f,(y-0.7f-g)*0.5f,1.0f,cd,cc); } }
  if(cx==(int)(MONU_X/CH)&&cz==(int)(MONU_Z/CH)){ int n0[S_N+1]; for(int i=0;i<=S_N;i++) n0[i]=c->s[i].n; build_monument(c);
    float g=ground_y(MONU_X,MONU_Z); for(int i=0;i<=S_N;i++) for(int k=n0[i];k<c->s[i].n;k++) c->s[i].v[k].y+=g; }
  build_yield();
  /* copy into one block */
  int total=0; for(int i=0;i<NBK;i++){ const Bk*k=i<G_N?&c->g[i]:&c->s[i-G_N]; total+=k->n; }
  cache_bytes-=dst->total; free(dst->buf); dst->buf=NULL; dst->total=0; memset(dst->cnt,0,sizeof dst->cnt);
  int bytes=total*(int)sizeof(Vtx); if(!total){ g_empty=1; return; } if(bytes>CHUNK_BYTES){ world_fail++; world_fi[0]=1; world_fi[1]=bytes; return; }
  while(cache_bytes+bytes>CHUNK_BYTES){ if(!drop_oldest(dst)){ world_fail++; world_fi[0]=2; world_fi[1]=bytes; world_fi[2]=cache_bytes; return; } }
  while(!(dst->buf=malloc(bytes))){ if(!drop_oldest(dst)){ world_fail++; world_fi[0]=3; world_fi[1]=bytes; world_fi[2]=cache_bytes; return; } }
  dst->total=bytes; cache_bytes+=bytes;
  if(lod==0&&n_ob){ dst->ob=malloc(n_ob*sizeof(Ob)); if(dst->ob){ memcpy(dst->ob,ob_new,n_ob*sizeof(Ob)); dst->nob=n_ob; } }
  /* The graphics chip keeps only 24 bits of a float: store each block from a point inside it, and the texture
   * positions from a nearby whole tile, so walls and roads do not wobble far from the corner of the map.
   * Done during the copy, so it costs no second trip through the block. */
  int at=0,placed=0; for(int i=0;i<NBK;i++){ const Bk*k=i<G_N?&c->g[i]:&c->s[i-G_N]; dst->off[i]=at; dst->cnt[i]=k->n; if(!k->n) continue;
    if(!placed){ dst->ox=floorf(k->v[0].x); dst->oz=floorf(k->v[0].z); placed=1; }
    float u0=floorf(k->v[0].u),w0=floorf(k->v[0].v); if(fabsf(u0)<8) u0=0; if(fabsf(w0)<8) w0=0;
    Vtx*d=dst->buf+at; float ox=dst->ox,oz=dst->oz; for(int q=0;q<k->n;q++){ Vtx t=k->v[q]; t.u-=u0; t.v-=w0; t.x-=ox; t.z-=oz; d[q]=t; }
    at+=k->n; }
  build_far=0; gfx_static_ready(dst->buf,total);
}
/* the working buffers grow to fit the busiest square ever built; hand that memory back afterwards */
static void scratch_trim(void){ for(int i=0;i<NBK;i++){ Bk*k=i<G_N?&sc.g[i]:&sc.s[i-G_N]; if(k->cap>256){ free(k->v); k->v=NULL; k->cap=0; k->n=0; } } }
/* when memory runs short, draw full detail a shorter way out and see a little less far; ease back afterwards */
static float near_r=80.0f, view_k=1.0f;

/* A piece of town is never blanked while its replacement waits its turn: if the right detail level or time-of-day
   tint is not built yet, whatever we already have for that square is drawn instead. */
static struct { Chunk*dst; int cx,cz,lod,tk,done,failed; } job;
static int thin_cell=-1;   /* a square that did not fit in full detail */
static int job_urgent;     /* a square in view has nothing to show */
static void job_run(void){ int f0=world_fail; build_chunk(job.dst,job.cx,job.cz,job.lod); scratch_trim(); job.failed=world_fail>f0; job.done=1; }
#ifdef __PSP__
#include <pspthreadman.h>
static SceUID sem_go=-1,sem_back=-1,job_thread=-1; static unsigned slice_t0,slice_len;
static int job_main(SceSize n,void*p){ (void)n; (void)p; for(;;){ sceKernelWaitSema(sem_go,1,0); job_run(); sceKernelSignalSema(sem_back,1); } return 0; }
static void build_yield(void){ if(!job_slicing||sceKernelGetSystemTimeLow()-slice_t0<slice_len) return; sceKernelSignalSema(sem_back,1); sceKernelWaitSema(sem_go,1,0); }
static void job_step(unsigned us){
  if(job_thread==-1){ sem_go=sceKernelCreateSema("bgo",0,0,1,0); sem_back=sceKernelCreateSema("bback",0,0,1,0);
    job_thread=sceKernelCreateThread("townbuild",job_main,0x20,96*1024,THREAD_ATTR_USER|THREAD_ATTR_VFPU,0);
    if(job_thread>=0&&sceKernelStartThread(job_thread,0,0)<0){ sceKernelDeleteThread(job_thread); job_thread=-2; } else if(job_thread<0) job_thread=-2; }
  if(job_thread<0){ job_run(); return; }
  slice_t0=sceKernelGetSystemTimeLow(); slice_len=us; job_slicing=1; sceKernelSignalSema(sem_go,1); sceKernelWaitSema(sem_back,1,0); job_slicing=0; }
#else
static void build_yield(void){}
static void job_step(unsigned us){ (void)us; job_run(); }
#endif
/* called once a frame with the time left over before the screen refreshes */
static void world_build_slice(unsigned spare_us){
  static int passed; if(!job.dst) return;
  if(job_urgent&&spare_us<12000) spare_us=12000;
  { extern int world_missing_near; if(world_missing_near&&spare_us<2500) spare_us=2500; }   /* a gap close by: worth a little */
  if(spare_us<800){ if(++passed<4) return; spare_us=800; }   /* a busy frame is left alone, but building never stalls */
  passed=0;
  job_step(spare_us);
  if(!job.done) return;
  Chunk*c=job.dst; int cell=job.cz*NCH+job.cx; job.dst=NULL;
  if(job.failed){ near_r=fmaxf(40.0f,near_r-8.0f); view_k=fmaxf(0.72f,view_k-0.04f); if(!c->buf&&job.lod==0) thin_cell=cell; }
  if(!c->buf&&!g_empty){ c->used=0; return; }
  c->key=(cell*2+job.lod)*16+job.tk; c->lod=job.lod; c->tintk=job.tk; c->used=frame_no+1;
  for(int i=0;i<NCACHE;i++){ Chunk*k=&cache[i]; if(k!=c&&k->used&&k->used<frame_no&&k->key/32==cell) drop(k); } }
/* A piece of town is never blanked while its replacement is being built: if the right detail level or time-of-day
   tint is not ready, whatever we already have for that square is drawn instead. */
static Chunk* get_chunk(int cx,int cz,int lod,int tk){
  int cell=cz*NCH+cx; if(cell==thin_cell) lod=1;
  int key=(cell*2+lod)*16+tk; Chunk*c=NULL,*old=NULL,*stale=NULL;
  for(int i=0;i<NCACHE;i++){ Chunk*k=&cache[i]; if(k==job.dst) continue; if(k->used&&k->key==key){c=k;break;} if(k->used&&k->key/32==cell&&(!stale||k->used>stale->used)) stale=k;
    if(!old||(old->used&&(!k->used||k->used<old->used))) old=k; }
  if(c){ c->used=frame_no; return c; }
  if(stale) stale->used=frame_no;
  if(!job.dst&&old&&old!=stale&&old->used<frame_no){ if(old->used) drop(old); job.dst=old; job.cx=cx; job.cz=cz; job.lod=lod; job.tk=tk; job.done=0; }   /* squares are asked for nearest first */
  return stale; }

/* With nothing on screen waiting, build what will be wanted next: the squares around the eye (so turning the camera
   finds them ready) and further out the way it is travelling.  Only spare frame time is spent on it. */
static void prefetch(V3 eye,int tk,float view){
  static V3 last; static float vx,vz; float dx=eye.x-last.x,dz=eye.z-last.z; last=eye;
  if(dx*dx+dz*dz<25.0f){ vx+=(dx-vx)*0.1f; vz+=(dz-vz)*0.1f; } else vx=vz=0;   /* a jump is not travel */
  if(!cine_hi||job.dst||cache_bytes>CHUNK_BYTES-2*1024*1024) return;
  float ax=vx*90.0f,az=vz*90.0f,al=sqrtf(ax*ax+az*az); if(al>160.0f){ ax*=160.0f/al; az*=160.0f/al; }   /* where we will be in a second and a half */
  float mx=eye.x+ax,mz=eye.z+az; int ox=(int)(mx/CH),oz=(int)(mz/CH),R=(int)(view/CH)+1;
  float best=1e9f; int bi=-1,bj=0,blod=1;
  for(int j=oz-R;j<=oz+R;j++)for(int i=ox-R;i<=ox+R;i++){ if(i<0||j<0||i>=NCH||j>=NCH) continue;
    float px=(i+0.5f)*CH-mx,pz=(j+0.5f)*CH-mz,d=sqrtf(px*px+pz*pz); if(d>view||d>=best) continue;
    int cell=j*NCH+i, lod=(d<near_r&&cell!=thin_cell)?0:1, have=0;
    for(int k=0;k<NCACHE;k++){ Chunk*c=&cache[k]; if(!c->used||c->key/32!=cell) continue;
      if(c->tintk==tk&&c->lod<=lod){ have=1; if(c->used<frame_no-1) c->used=frame_no-1; break; } }
    if(!have){ best=d; bi=i; bj=j; blod=lod; } }
  if(bi<0) return;
  Chunk*old=NULL; for(int k=0;k<NCACHE;k++){ Chunk*c=&cache[k]; if(!old||(old->used&&(!c->used||c->used<old->used))) old=c; }
  if(!old||(old->used&&old->used>=frame_no-1)) return;
  if(old->used) drop(old); job.dst=old; job.cx=bi; job.cz=bj; job.lod=blod; job.tk=tk; job.done=0; }

/* for anyone who needs memory for a moment: let go of the least recently drawn piece of town */
int world_drop_chunk(void){ frame_no++; return drop_oldest(NULL); }

/* does a box at (x,z), lying along (fx,fz) with half length hl and half width hw, touch any of those things? */
int world_prop_hit(float x,float z,float fx,float fz,float hl,float hw){
  int cx=(int)(x/CH),cz=(int)(z/CH);
  for(int i=0;i<NCACHE;i++){ const Chunk*k=&cache[i]; if(!k->used||!k->nob) continue; int cell=k->key/32; if(abs(cell%NCH-cx)>1||abs(cell/NCH-cz)>1) continue;
    for(int j=0;j<k->nob;j++){ const Ob*o=&k->ob[j]; float ohl=o->hl*0.05f,ohw=o->hw*0.05f,oux=o->ux/127.0f,ouz=o->uz/127.0f,dx=o->x-x,dz=o->z-z,r=ohl+ohw+hl+hw; if(dx*dx+dz*dz>r*r) continue;
      /* separating axes of the two boxes */
      float c=fabsf(oux*fx+ouz*fz),s=fabsf(oux*fz-ouz*fx);
      if(fabsf(dx*fx+dz*fz)>hl+ohl*c+ohw*s) continue;
      if(fabsf(dx*fz-dz*fx)>hw+ohl*s+ohw*c) continue;
      if(fabsf(dx*oux+dz*ouz)>ohl+hl*c+hw*s) continue;
      if(fabsf(dx*ouz-dz*oux)>ohw+hl*s+hw*c) continue;
      return 1; } }
  return 0; }

float world_view_range(void){ float view=world_R*5.5f; if(view<150) view=150; if(view>220) view=220; return view; }
int world_missing,world_missing_near;   /* squares in view with nothing to show this frame; near = within 120 m */
#include "far.inc"
#ifdef HOSTDBG
/* every building in town, built in full: what reaches onto a sidewalk below head height? */
void world_debug_overhang(void){
  int hit=0,total=0,by[S_N+1]={0},shown=0;
  for(int cz=0;cz<NCH;cz++)for(int cx=0;cx<NCH;cx++) for(int bi=ch_bld[cz][cx];bi>=0;bi=bld_next[bi]){ const VBld*vb=&vbld[bi]; int n0[S_N+1]; for(int i=0;i<=S_N;i++){ sc.s[i].n=0; n0[i]=0; }
    stoop.on=0; stoop_score=0; build_building(&sc,vb,1); seat_building(&sc,vb,n0,1); total++;
    float worst=0; int wk=-1; V3 at=v3(0,0,0);
    for(int i=0;i<=S_N;i++) for(int k=0;k<sc.s[i].n;k++){ Vtx v=sc.s[i].v[k]; float h=v.y-gnd0(v.x,v.z); if(h>2.3f||h<-1.0f) continue; float d=walk_clear(v.x,v.z); if(d<worst){ worst=d; wk=i; at=v3(v.x,h,v.z); } }
    if(worst<-0.5f){ hit++; by[wk]++; if(shown<12){ shown++; fprintf(stderr,"  over %.1f m bucket %d at tile %.0f,%.0f h=%.1f kind %d\n",-worst,wk,at.x/2.5,at.z/2.5,at.y,vb->kind); } } }
  fprintf(stderr,"overhang: %d of %d buildings; by bucket:",hit,total); for(int i=0;i<=S_N;i++) if(by[i]) fprintf(stderr," %d:%d",i,by[i]); fprintf(stderr,"\n"); }
#endif
void world_draw(V3 eye,V3 fwd,float tm){
  (void)tm; frame_no++;
  float dl=daylight; int tk=(int)(dl*12+0.5f); if(tk<0)tk=0; if(tk>12)tk=12; int night=tk<=5; float q=tk/12.0f;
  tint[0]=0.50f+0.55f*q; tint[1]=0.48f+0.52f*q; tint[2]=0.66f+0.34f*q; if(q>0.45f&&q<0.85f){ tint[0]+=0.10f; tint[2]-=0.08f; }
  static Chunk *vis[NCACHE]; int nv=0;
  gfx_idle=world_build_slice;
  static int fail_seen; if(frame_no%30==15) fail_seen=world_fail;
  if(frame_no%30==0&&world_fail==fail_seen){ near_r=fminf(80.0f,near_r+2.0f); view_k=fminf(1.0f,view_k+0.01f); }
  float view=world_view_range()*view_k;
  int ex=(int)(eye.x/CH),ez=(int)(eye.z/CH), R=(int)(view/CH)+1;
  int ci[NCACHE],cj[NCACHE]; float cd[NCACHE]; int nc=0;
  for(int j=ez-R;j<=ez+R;j++)for(int i=ex-R;i<=ex+R;i++){ if(i<0||j<0||i>=NCH||j>=NCH||nc>=NCACHE) continue;
    float dx=(i+0.5f)*CH-eye.x,dz=(j+0.5f)*CH-eye.z,dist=sqrtf(dx*dx+dz*dz), rad=CH*0.75f;
    if(dist>view+rad) continue; float f=dx*fwd.x+dz*fwd.z, side=fabsf(dx*fwd.z-dz*fwd.x); if(f<-rad||side>f*1.15f+rad*1.5f) continue;
    ci[nc]=i; cj[nc]=j; cd[nc]=dist; nc++; }
  for(int a=1;a<nc;a++){ int ii=ci[a],jj=cj[a],b=a-1; float dd=cd[a]; while(b>=0&&cd[b]>dd){ ci[b+1]=ci[b]; cj[b+1]=cj[b]; cd[b+1]=cd[b]; b--; } ci[b+1]=ii; cj[b+1]=jj; cd[b+1]=dd; }
  world_missing=world_missing_near=0;
  job_urgent=0; for(int a=0;a<nc;a++){ Chunk*c=get_chunk(ci[a],cj[a],cd[a]<near_r?0:1,tk); if(c){ vis[nv++]=c; full_here[cj[a]][ci[a]]=frame_no; } else { world_missing++; if(cd[a]<120.0f) world_missing_near++; if(cd[a]<CH) job_urgent=1; } }
#ifdef HOSTDBG
  if(far_only){ nv=0; memset(full_here,0,sizeof full_here); }
#endif
  prefetch(eye,tk,view);
  gfx_blend(0);
  far_draw(eye,fwd,tk);
  /* flat ground is painted back-to-front by layer, without writing depth, so nothing flickers */
  static const int gtex[G_N]={2,0,4,3,-1,1,0,4,8,-1};
  gfx_depth_write(1);   /* the bare terrain (grass, paving) writes depth so hills hide what is behind them */
  for(int g=G_GRASS;g<=G_ROCK;g++){ SKIPG_CHECK(g) gfx_tex(tex_ground[gtex[g]]); for(int i=0;i<nv;i++) if(vis[i]->cnt[g]) gfx_static_tris(vis[i]->buf+vis[i]->off[g],vis[i]->cnt[g],vis[i]->ox,vis[i]->oz); }
  gfx_depth_ro(0.0004f); /* everything painted on it is depth-tested against it but never writes */
  for(int g=G_WATER;g<G_N;g++){ SKIPG_CHECK(g) gfx_tex(g==G_SHORE?tex_shore:gtex[g]<0?-1:tex_ground[gtex[g]]); gfx_blend(g==G_SHORE);   /* the shoreline fades into water and grass */
    if(g==G_WATER&&nwtri){ for(int i=0;i+2<nwtri;i+=3){ V3 m=wtri[i]; float wy=fminf(gnd0(wtri[i].x,wtri[i].z),fminf(gnd0(wtri[i+1].x,wtri[i+1].z),gnd0(wtri[i+2].x,wtri[i+2].z)))+0.12f; float dx=m.x-eye.x,dz=m.z-eye.z; if(dx*dx+dz*dz>300.0f*300.0f) continue; Vtx*v=gfx_alloc(3); if(!v) continue; for(int k=0;k<3;k++)v[k]=(Vtx){wtri[i+k].x*0.08f,wtri[i+k].z*0.08f,lit(255,255,255,1),wtri[i+k].x,wy,wtri[i+k].z}; gfx_tris(v,3); } }
    for(int i=0;i<nv;i++) if(vis[i]->cnt[g]) gfx_static_tris(vis[i]->buf+vis[i]->off[g],vis[i]->cnt[g],vis[i]->ox,vis[i]->oz); }
  gfx_depth_write(1);
  for(int s=0;s<=S_N;s++){ int any=0; for(int i=0;i<nv;i++) any|=vis[i]->cnt[G_N+s]; if(!any) continue;
    { static int*const roofs[]={0}; (void)roofs; }
    gfx_cull(s<S_FLAT);
    gfx_tex(s<S_FLAT?tex_fac[s/2][night][s&1]: s==S_WMETAL?tex_wall_metal: s==S_RSHINGLE?tex_roof: s==S_RMETAL?tex_roof_metal: s==S_RCLAY?tex_roof_clay: s==S_GLYPH?tex_font: s==S_FOUND?tex_found: s==S_STEP?tex_step: s==S_WALLPHOTO?tex_photo[0]: s==S_SIGNPHOTO?tex_photo[1]: s==S_MWALL?tex_photo[2]: s==S_MSIGN?tex_photo[3]: s==S_OWALL?tex_photo[4]: s==S_OSIGN?tex_photo[5]: s==S_OAWN?tex_photo[6]: s==S_CWALL?tex_photo[7]: s==S_CSIGN?tex_photo[8]: -1);
    for(int i=0;i<nv;i++) if(vis[i]->cnt[G_N+s]) gfx_static_tris(vis[i]->buf+vis[i]->off[G_N+s],vis[i]->cnt[G_N+s],vis[i]->ox,vis[i]->oz); }
  gfx_cull(0);
}

/* ---------------- mini map: streets and footprints drawn as shapes, clipped to the dial ---------------- */
#define RAD_N 24
static Vtx rv[900]; static int rn;
static float rcx,rcy,rrad,rsy,rcs,rk; static V3 rctr; static float rnx[RAD_N],rny[RAD_N];
/* the streets on the dial are worked out every other frame and replayed in between */
#define RKEEP 2700
static Vtx rkeep[RKEEP]; static int nkeep,keep_ok,keep_age; static float keep_x,keep_y,keep_r;
static void rflush(void){ if(!rn) return; Vtx*v=gfx_alloc(rn); if(v){ memcpy(v,rv,rn*sizeof(Vtx)); gfx_tris(v,rn); }
  if(nkeep+rn<=RKEEP){ memcpy(rkeep+nkeep,rv,rn*sizeof(Vtx)); nkeep+=rn; } else keep_ok=0;
  rn=0; }
static void rpoly(const float(*in)[2],int n,uint32_t col){      /* screen-space convex polygon, clipped to the circle */
  float a[40][2],b[40][2]; if(n>8) return; int out=0; float x0=1e9f,x1=-1e9f,y0=1e9f,y1=-1e9f;
  for(int i=0;i<n;i++){ float x=in[i][0]-rcx,y=in[i][1]-rcy; a[i][0]=in[i][0]; a[i][1]=in[i][1]; if(x*x+y*y>rrad*rrad*0.96f) out=1; x0=fminf(x0,x); x1=fmaxf(x1,x); y0=fminf(y0,y); y1=fmaxf(y1,y); }
  if(x0>rrad||x1<-rrad||y0>rrad||y1<-rrad) return;
  if(out){ float lim=rrad*0.99144f;
    for(int e=0;e<RAD_N&&n;e++){ float ex=rnx[e],ey=rny[e]; float dist[40]; int any=0; for(int i=0;i<n;i++){ dist[i]=(a[i][0]-rcx)*ex+(a[i][1]-rcy)*ey-lim; if(dist[i]>0) any=1; } if(!any) continue;
      int m=0; for(int i=0;i<n;i++){ int j=(i+1)%n; float*p=a[i],*q=a[j]; float dp=dist[i],dq=dist[j];
          if(dp<=0&&m<39){ b[m][0]=p[0]; b[m][1]=p[1]; m++; } if((dp<=0)!=(dq<=0)&&m<39){ float t=dp/(dp-dq); b[m][0]=p[0]+(q[0]-p[0])*t; b[m][1]=p[1]+(q[1]-p[1])*t; m++; } }
      n=m; memcpy(a,b,m*sizeof a[0]); } }
  for(int i=2;i<n;i++){ if(rn+3>900) rflush();
    rv[rn++]=(Vtx){0,0,col,a[0][0],a[0][1],0}; rv[rn++]=(Vtx){0,0,col,a[i-1][0],a[i-1][1],0}; rv[rn++]=(Vtx){0,0,col,a[i][0],a[i][1],0}; } }
static void rproj(float wx,float wz,float*o){ float dx=wx-rctr.x,dz=wz-rctr.z; o[0]=rcx+(-rcs*dx+rsy*dz)*rk; o[1]=rcy-(rsy*dx+rcs*dz)*rk; }
#define RSEG_N 700
#define RTRI_N 1400
typedef struct { float ax,az,bx,bz,hw; uint32_t col; } RSeg;
static RSeg rseg[RSEG_N]; static float rtri[RTRI_N][6]; static int nrseg,nrtri; static float rat_x=-1e9f,rat_z=-1e9f;
#define RSTEP 16.0f
static void rgather(V3 at,float reach){
  rat_x=at.x; rat_z=at.z; nrseg=nrtri=0;
  for(int i=0;i<N_LINES;i++){ const VLine*l=&vline[i]; if(l->kind==3) continue;
    uint32_t col=l->kind==0?RGBA(214,210,190,255):l->kind==4?RGBA(128,82,60,255):RGBA(140,136,122,255);
    for(int k=0;k+1<l->n&&nrseg<RSEG_N;k++){ V3 a=lpt(l,k),e=lpt(l,k+1);
      if(fminf(a.x,e.x)>at.x+reach||fmaxf(a.x,e.x)<at.x-reach||fminf(a.z,e.z)>at.z+reach||fmaxf(a.z,e.z)<at.z-reach) continue;
      rseg[nrseg++]=(RSeg){a.x,a.z,e.x,e.z,l->w_dm*0.05f,col}; } }
  for(int i=0;i<N_BLD;i++){ const VBld*b=&vbld[i]; float x=vbld_xy[b->v*2]*MAP_U,z=vbld_xy[b->v*2+1]*MAP_U; if(fabsf(x-at.x)>reach+10||fabsf(z-at.z)>reach+10) continue;
    for(int t=0;t<b->nt&&nrtri<RTRI_N;t++){ for(int k=0;k<3;k++){ V3 p=bpt(b,vbld_tri[(b->t+t)*3+k]); rtri[nrtri][k*2]=p.x; rtri[nrtri][k*2+1]=p.z; } nrtri++; } } }
void world_radar(float cx,float cy,float rad,V3 ctr,float yaw,float range){
  if(!rnx[0]&&!rny[0]) for(int e=0;e<RAD_N;e++){ float t=6.28318f*(e+0.5f)/RAD_N; rnx[e]=cosf(t); rny[e]=sinf(t); }
  gfx_tex(-1);
  if(keep_ok&&keep_age<1&&cx==keep_x&&cy==keep_y&&rad==keep_r){ keep_age++; Vtx*v=nkeep?gfx_alloc(nkeep):0; if(v){ memcpy(v,rkeep,nkeep*sizeof(Vtx)); gfx_tris(v,nkeep); } return; }
  keep_ok=1; keep_age=0; nkeep=0; keep_x=cx; keep_y=cy; keep_r=rad;
  rcx=cx; rcy=cy; rrad=rad; rsy=sinf(yaw); rcs=cosf(yaw); rk=rad/range; rctr=ctr; rn=0;
  if(fabsf(ctr.x-rat_x)>RSTEP||fabsf(ctr.z-rat_z)>RSTEP) rgather(ctr,range+RSTEP+4);
  /* water: two-pixel rows through each water outline that reaches the dial */
  for(int w=0;w<N_WPOLY;w++){ int n=wpoly[w][1]; if(n<3||n>16) continue; const uint16_t*xy=&wpoly_xy[wpoly[w][0]*2]; float s[16][2]; float x0=1e9f,x1=-1e9f,y0=1e9f,y1=-1e9f;
    for(int i=0;i<n;i++){ rproj(xy[i*2]*MAP_U,xy[i*2+1]*MAP_U,s[i]); s[i][0]-=cx; s[i][1]-=cy; x0=fminf(x0,s[i][0]); x1=fmaxf(x1,s[i][0]); y0=fminf(y0,s[i][1]); y1=fmaxf(y1,s[i][1]); }
    if(x0>rad||x1<-rad||y0>rad||y1<-rad) continue;
    float from=fmaxf(-rad+1.0f,floorf(y0/2)*2+1),to=fminf(rad,y1);
    for(float y=from;y<to;y+=2.0f){ float half=sqrtf(fmaxf(0,rad*rad-y*y)); float hit[16]; int nh=0;
      for(int i=0,j=n-1;i<n;j=i++) if((s[j][1]>y)!=(s[i][1]>y)) hit[nh++]=s[j][0]+(y-s[j][1])/(s[i][1]-s[j][1])*(s[i][0]-s[j][0]);
      for(int i=1;i<nh;i++){ float v=hit[i]; int j=i-1; while(j>=0&&hit[j]>v){ hit[j+1]=hit[j]; j--; } hit[j+1]=v; }
      for(int i=0;i+1<nh;i+=2){ float a=fmaxf(hit[i],-half),e=fminf(hit[i+1],half); if(e<=a) continue;
        float r[4][2]={{cx+a,cy+y-1.0f},{cx+e,cy+y-1.0f},{cx+e,cy+y+1.0f},{cx+a,cy+y+1.0f}};
        if(rn+6>900) rflush(); static const int ix[6]={0,1,2,0,2,3}; for(int k=0;k<6;k++) rv[rn++]=(Vtx){0,0,RGBA(52,96,168,255),r[ix[k]][0],r[ix[k]][1],0}; } } }
  /* railway and alleys first, streets over them, buildings on top */
  for(int pass=0;pass<2;pass++) for(int i=0;i<nrseg;i++){ const RSeg*g=&rseg[i]; int street=g->col==RGBA(214,210,190,255); if(street!=pass) continue;
    float hw=g->hw*rk; if(hw<0.6f) hw=0.6f; float p[2],q[2]; rproj(g->ax,g->az,p); rproj(g->bx,g->bz,q); float dx=q[0]-p[0],dy=q[1]-p[1],len=sqrtf(dx*dx+dy*dy); if(len<0.01f) continue; dx*=hw/len; dy*=hw/len;
    float r[4][2]={{p[0]-dx*0.7f+dy,p[1]-dy*0.7f-dx},{q[0]+dx*0.7f+dy,q[1]+dy*0.7f-dx},{q[0]+dx*0.7f-dy,q[1]+dy*0.7f+dx},{p[0]-dx*0.7f-dy,p[1]-dy*0.7f+dx}};
    rpoly((const float(*)[2])r,4,g->col); }
  for(int i=0;i<nrtri;i++){ float tp[3][2]; for(int k=0;k<3;k++) rproj(rtri[i][k*2],rtri[i][k*2+1],tp[k]); rpoly((const float(*)[2])tp,3,RGBA(110,108,128,255)); }
  rflush(); }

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
#endif
