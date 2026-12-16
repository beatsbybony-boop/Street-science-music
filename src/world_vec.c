/* Vector world: real footprints and streets. Textures, sky and 2D helpers come from world.c. */
#include "world.h"
#include "font_data.h"
#include "surface_tiles.h"
#include "real_tiles.h"
#include <stdlib.h>
#include <stdio.h>
int tex_shadow, tex_font, tex_glow; float daylight=0.75f; int world_R=40;
static int tex_ground[9], tex_roof, tex_roof_metal, tex_roof_clay, tex_wall_metal, tex_curb, tex_fac[18][2][2]; /* style,night,gf */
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
static void paint_wear(uint32_t*buf){
  static const char*unused=0; (void)unused;
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){ uint32_t q=surface_pixel(14,x,y); int l=((q&255)*30+((q>>8)&255)*59+((q>>16)&255)*11)/100;
    uint32_t q2=surface_pixel(14,(x+21)&63,(y+37)&63); int l2=(((q2&255)*30+((q2>>8)&255)*59+((q2>>16)&255)*11)/100);
    int v=clampi(170+(l+l2)/2*85/255); buf[y*64+x]=PX(v,v,v); } }
static void make_grass(uint32_t *p){
  /* Low-contrast, seamless turf with broad color drift and fine grass flecks.
   * Keep the palette restrained so large PSP terrain areas don't look noisy. */
  for(int y=0;y<64;y++) for(int x=0;x<64;x++){
    float broad=sinf(x*0.09817f)*sinf(y*0.09817f)*3.0f
               +sinf((x+y)*0.14726f)*2.0f;
    unsigned h=hash2(x,y);
    int grain=(int)(h%9u)-4;
    int fleck=((h>>8)%23u==0u)?3:0;
    int v=(int)broad+grain+fleck;
    p[y*64+x]=PX(clampi(70+v),clampi(108+v),clampi(49+v));
  }
  /* Sparse paired blades add texture at close range without harsh speckle. */
  for(int y=0;y<64;y++) for(int x=0;x<64;x++){
    unsigned h=hash2(x*3+11,y*3+29);
    if((h%37u)==0u){
      int xx=(x+1+(int)((h>>8)%3u))&63;
      int yy=(y+(int)((h>>12)%3u))&63;
      uint32_t c=p[yy*64+xx];
      int r=c&255,g=(c>>8)&255,b=(c>>16)&255;
      p[yy*64+xx]=PX(clampi(r-3),clampi(g+5),clampi(b-2));
    }
  }
}
static void make_concrete(uint32_t *p){
  /* Weathered sidewalk concrete with restrained aggregate and staggered
   * expansion joints. The 64px tile wraps cleanly on every edge. */
  for(int y=0;y<64;y++) for(int x=0;x<64;x++){
    unsigned h=hash2(x,y);
    float stain=sinf(x*0.11f)*sinf(y*0.13f)*2.2f
               +sinf((x+y)*0.071f)*1.7f;
    int grain=(int)(h%9u)-4;
    int d=(int)stain+grain;
    int bx=x&15, by=y&15;
    int row=y>>4;
    int joint=(bx==0)||((by==0)&&(((x>>4)+row)&1)==0);
    if(joint) d-=8;
    else if(bx==1||by==1) d+=2;
    p[y*64+x]=PX(clampi(176+d),clampi(174+d),clampi(168+d));
  }
  /* A few fine, low-contrast hairline marks resemble age rather than damage. */
  for(int n=0;n<5;n++){
    unsigned h=hash2(n*23+17,n*41+9);
    int x0=(int)(h%64u),y0=(int)((h>>8)%64u);
    int step=(h&0x10000u)?1:0, len=3+(int)((h>>20)%6u);
    for(int k=0;k<len;k++){
      int x=(x0+step*k)&63, y=(y0+(step?0:k))&63;
      uint32_t *q=&p[y*64+x];
      int r=*q&255,g=(*q>>8)&255,b=(*q>>16)&255;
      *q=PX(clampi(r-4),clampi(g-4),clampi(b-4));
    }
  }
}
static void make_asphalt(uint32_t *p){
  /* Seamless, low-contrast asphalt: aggregate grain, broad worn patches and
   * hairline repairs. Periodic coordinates keep the 64px tile clean at edges. */
  for(int y=0;y<64;y++) for(int x=0;x<64;x++){
    float a=sinf((float)x*0.19635f)*sinf((float)y*0.19635f);
    float b=sinf((float)(x+y)*0.09817f)*sinf((float)(x-y)*0.13090f);
    unsigned h=hash2(x,y);
    int grain=(int)(h%11u)-5;
    int worn=(int)(a*3.0f+b*2.0f);
    int shade=grain+worn;
    p[y*64+x]=PX(clampi(65+shade),clampi(65+shade),clampi(70+shade));
  }
  /* A few subtle repaired areas with feathered edges; toroidal distance
   * makes every patch repeat seamlessly instead of creating tile borders. */
  for(int n=0;n<5;n++){
    unsigned h=hash2(n*19+7,n*31+13);
    int cx=(int)(h%64u),cy=(int)((h>>8)%64u),rx=5+(int)((h>>16)%8u),ry=3+(int)((h>>24)%5u);
    for(int y=0;y<64;y++)for(int x=0;x<64;x++){
      int dx=abs(x-cx); if(dx>32)dx=64-dx;
      int dy=abs(y-cy); if(dy>32)dy=64-dy;
      float q=(float)(dx*dx)/(rx*rx)+(float)(dy*dy)/(ry*ry);
      if(q<1.0f){
        int edge=(int)((1.0f-q)*5.0f);
        uint32_t *c=&p[y*64+x];
        int r=(*c)&255,g=(*c>>8)&255,b=(*c>>16)&255;
        *c=PX(clampi(r-2+edge),clampi(g-2+edge),clampi(b-2+edge));
      }
    }
  }
  /* Fine sealed cracks, with endpoints wrapped at the tile boundary. */
  for(int n=0;n<7;n++){
    unsigned h=hash2(n*43+5,n*17+29);
    int x=(int)(h%64u),y=(int)((h>>8)%64u);
    int dx=(h&0x10000u)?1:0,dy=dx?0:1,len=5+(int)((h>>20)%13u);
    for(int k=0;k<len;k++){
      int xx=(x+dx*k)&63,yy=(y+dy*k)&63;
      uint32_t *c=&p[yy*64+xx];
      *c=PX(clampi((int)(*c&255)-8),clampi((int)((*c>>8)&255)-8),clampi((int)((*c>>16)&255)-8));
    }
  }
}
static void make_dirt(uint32_t *p){
  /* Packed roadside earth with broad compacted patches and small soil grain. */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){
    unsigned h=hash2(x,y);
    float broad=sinf(x*0.09817f+y*0.04909f)*3.0f
               +sinf(y*0.14726f-x*0.06545f)*2.0f;
    int grain=(int)(h%13u)-6;
    int pebble=((h>>8)%41u==0u)?4:0;
    int d=(int)broad+grain+pebble;
    p[y*64+x]=PX(clampi(126+d),clampi(99+d),clampi(69+d));
  }
  /* A few shallow compressed wheel-worn streaks, with wrapped boundaries. */
  for(int n=0;n<4;n++){
    unsigned h=hash2(n*37+5,n*19+23);
    int cy=(int)((h>>8)%64u),cx=(int)(h%64u);
    for(int y=0;y<64;y++)for(int x=0;x<64;x++){
      int dy=abs(y-cy);if(dy>32)dy=64-dy;
      int dx=abs(x-cx);if(dx>32)dx=64-dx;
      if(dy<=1 && dx<18){
        uint32_t *q=&p[y*64+x];
        *q=PX(clampi((int)(*q&255)-5),clampi((int)((*q>>8)&255)-4),clampi((int)((*q>>16)&255)-3));
      }
    }
  }
}
static void make_gravel(uint32_t *p){
  /* Fine compacted aggregate with restrained pebble clusters; no white noise. */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){
    unsigned h=hash2(x,y);
    int d=(int)(h%15u)-7;
    int cluster=(int)(hash2(x/4,y/4)%7u)-3;
    int warm=(h&0x10000u)?2:0;
    p[y*64+x]=PX(clampi(112+d+cluster),clampi(108+d+cluster),clampi(100+d+cluster-warm));
  }
  /* Occasional darker packed seams and sparse pale stone chips. */
  for(int n=0;n<48;n++){
    unsigned h=hash2(n*13+7,n*31+17);
    int x=(int)(h%64u),y=(int)((h>>8)%64u);
    int d=(h&0x20000u)?7:-8;
    uint32_t *q=&p[y*64+x];
    *q=PX(clampi((int)(*q&255)+d),clampi((int)((*q>>8)&255)+d),clampi((int)((*q>>16)&255)+d));
  }
}
static void make_turf(uint32_t *p){
  /* Maintained park/sports turf: soft mowing bands, fine directional blades,
   * and broad natural color drift. Periodic coordinates avoid visible seams. */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){
    unsigned h=hash2(x,y);
    float drift=sinf(x*0.09817f)*2.0f+sinf(y*0.09817f)*2.0f
               +sinf((x+y)*0.04909f)*1.5f;
    float mow=sinf(y*0.19635f)*2.4f;
    int grain=(int)(h%7u)-3;
    int blade=((h>>8)%29u==0u)?2:0;
    int d=(int)(drift+mow)+grain+blade;
    p[y*64+x]=PX(clampi(84+d),clampi(128+d),clampi(56+d));
  }
  /* A few fine paired blades break up the broad bands at close range. */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){
    unsigned h=hash2(x*5+3,y*5+17);
    if((h%43u)==0u){
      int xx=(x+1+(int)((h>>8)%3u))&63;
      int yy=(y+(int)((h>>12)%2u))&63;
      uint32_t *q=&p[yy*64+xx];
      *q=PX(clampi((int)(*q&255)-2),clampi((int)((*q>>8)&255)+4),clampi((int)((*q>>16)&255)-2));
    }
  }
}
static void make_curb(uint32_t *p){
  /* Weathered poured-concrete curb: shallow cast joints, rounded aggregate
   * and a darker road-side edge. The 64px repeat stays seamless. */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){
    unsigned h=hash2(x,y);
    int grain=(int)(h%9u)-4;
    int broad=(int)(hash2(x/8,y/8)%5u)-2;
    int joint=0;
    if((y&15)==0) joint-=9;
    if(((x+(((y>>4)&1)?16:0))&31)==0) joint-=7;
    if((y&15)==1 || (((x+(((y>>4)&1)?16:0))&31)==1)) joint+=2;
    int edge=(y<3)?-5:0;
    int d=grain+broad+joint+edge;
    p[y*64+x]=PX(clampi(151+d),clampi(150+d),clampi(145+d));
  }
  /* Fine exposed aggregate, deliberately subdued at PSP viewing distance. */
  for(int n=0;n<36;n++){
    unsigned h=hash2(n*29+11,n*17+31);
    int x=(int)(h%64u),y=(int)((h>>8)%64u);
    uint32_t *q=&p[y*64+x];
    int d=(h&0x10000u)?5:-5;
    *q=PX(clampi((int)(*q&255)+d),clampi((int)((*q>>8)&255)+d),clampi((int)((*q>>16)&255)+d));
  }
}
static void noise_tex(uint32_t*p,int n,int r,int g,int b,int amp,int rep){ for(int y=0;y<n;y++)for(int x=0;x<n;x++){ int d=(int)(rnd()%(amp*2+1))-amp; p[y*n+x]=PX(clampi(r+d),clampi(g+d),clampi(b+d)); } }
static void make_roof(uint32_t *p){
  /* Muted asphalt-shingle roof tile. Staggered courses, restrained tab seams,
   * mineral granules and occasional weathering keep roofs from reading as
   * a single flat grey polygon while remaining cheap on PSP memory. */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){
    unsigned h=hash2(x,y);
    int course=y&7;
    int row=y>>3;
    int xx=(x+((row&1)?8:0))&15;
    int base=112+(int)(h%17u)-8;
    if(course==0)base-=13;
    if(course==1)base-=4;
    if(xx==0)base-=8;
    if(course==7)base+=3;
    /* Soft, irregular mineral flecks; no bright pixels that sparkle at range. */
    if((h&31u)==0)base+=5;
    if((h&63u)==1)base-=5;
    p[y*64+x]=PX(clampi(base),clampi(base+1),clampi(base+5));
  }
  /* A few faint runoff streaks and weathered patches, wrapped at tile edges. */
  for(int n=0;n<4;n++){
    unsigned h=hash2(n*23+9,n*41+3);
    int cx=(int)(h%64u),cy=(int)((h>>8)%64u),rx=4+(int)((h>>16)%7u),ry=7+(int)((h>>24)%12u);
    for(int y=0;y<64;y++)for(int x=0;x<64;x++){
      int dx=abs(x-cx);if(dx>32)dx=64-dx;
      int dy=abs(y-cy);if(dy>32)dy=64-dy;
      float q=(float)(dx*dx)/(rx*rx)+(float)(dy*dy)/(ry*ry);
      if(q<1.0f){uint32_t *v=&p[y*64+x];int d=(int)((1.0f-q)*5.0f);
        *v=PX(clampi((int)(*v&255)-d),clampi((int)((*v>>8)&255)-d),clampi((int)((*v>>16)&255)-d));}
    }
  }
}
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
    /* Use the font atlas's complete 8x12 glyphs; the sign face is tall
     * enough to avoid clipping ascenders and descenders at PSP resolution. */
    const char*nm=shopnames[(style*5+gf+night*0)%12]; int len=(int)strlen(nm); int x0=32-len*4; uint32_t tc=(style%6==4)?PX(48,42,35):PX(244,232,204);
    /* Fine inset keyline gives the painted board a readable sign frame. */
    for(int x=2;x<62;x++){ p[1*64+x]=PX(30,20,20); p[14*64+x]=PX(30,20,20); }
    for(int y=1;y<=14;y++){ p[y*64+4]=PX(112,104,91); p[y*64+59]=PX(112,104,91); }
    /* Keep all twelve glyph rows clear of the sign's border. */
    for(int k=0;k<len;k++){ int c=nm[k]-32; for(int yy=0;yy<12;yy++)for(int xx=0;xx<8;xx++){ if(font_px[c*96+yy*8+xx]){ int px=x0+k*8+xx,py=2+yy; if(px>=5&&px<59&&py>=2&&py<=13) p[py*64+px]=tc; } } } }
  if(!gf){ for(int k=0;k<2;k++) if(rnd()%100<30){ int x0=k?40:12; for(int y=52;y<58;y++)for(int x=x0;x<x0+12;x++) p[y*64+x]=PX(150,154,160); } }
}
static void make_textures(void){
  uint32_t buf[64*64]; int n=64;
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(0,x,y);
  { long sm=0; for(int i=0;i<64*64;i++) sm+=buf[i]&255; int mean=(int)(sm/(64*64)); /* calmer, darker asphalt: less photo contrast, closer to a PSP-era road */
    for(int i=0;i<64*64;i++){ int r=buf[i]&255,g=(buf[i]>>8)&255,b=(buf[i]>>16)&255; r=(mean+(r-mean)*55/100)*92/100; g=(mean+(g-mean)*55/100)*92/100; b=(mean+(b-mean)*55/100)*96/100; buf[i]=PX(clampi(r),clampi(g),clampi(b)); } }
  tex_ground[0]=gfx_tex_create(n,n,buf,1); /* generated weathered asphalt */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(1,x,y);
  tex_ground[1]=gfx_tex_create(n,n,buf,1); /* photo-derived sidewalk concrete */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(6,x,y);
  tex_ground[2]=gfx_tex_create(n,n,buf,1); /* natural grass */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){int w=(int)(sinf(x*0.4f+y*0.2f)*10+sinf(y*0.55f)*8);buf[y*64+x]=PX(clampi(40+w),clampi(86+w),clampi(124+w));}
  tex_ground[3]=gfx_tex_create(n,n,buf,1); /* water */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(7,x,y);
  tex_ground[4]=gfx_tex_create(n,n,buf,1); /* packed dirt */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(10,x,y);
  tex_ground[5]=gfx_tex_create(n,n,buf,1); /* compacted gravel variation */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(8,x,y);
  tex_ground[6]=gfx_tex_create(n,n,buf,1); /* plaza stone */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(6,x,y);
  tex_ground[7]=gfx_tex_create(n,n,buf,1); /* maintained turf */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(5,x,y);
  detail_tile(buf,5,215,0); tex_roof=gfx_tex_create(n,n,buf,1);          /* shingles */
  detail_tile(buf,13,222,0); tex_roof_metal=gfx_tex_create(n,n,buf,1);   /* corrugated metal roof, tinted by the aerial colour */
  detail_tile(buf,11,236,1); tex_roof_clay=gfx_tex_create(n,n,buf,1);    /* clay tile, own colour */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(13,x,y); tex_wall_metal=gfx_tex_create(n,n,buf,1);
  paint_wear(buf); tex_ground[8]=gfx_tex_create(n,n,buf,1);
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(12,x,y);
  tex_curb=gfx_tex_create(n,n,buf,1);
  for(int s=0;s<18;s++)for(int ni=0;ni<2;ni++)for(int gf=0;gf<2;gf++){make_facade(buf,s,ni,gf,s==17||s==16||s==6||s==7||s==8);facade_post(buf,s,ni,gf,s==17||s==16||s==6||s==7||s==8);tex_fac[s][ni][gf]=gfx_tex_create(64,64,buf,1);}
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
  if(npc>=cappc){ cappc=cappc?cappc*2:8192; pc=realloc(pc,cappc*sizeof(Piece)); }
  int cx=clampc((int)((ax+bx)*0.5f/CH),NCH),cz=clampc((int)((az+bz)*0.5f/CH),NCH);
  pc[npc]=(Piece){ax,az,bx,bz,d0,line,ch_piece[cz][cx]}; ch_piece[cz][cx]=npc++; }

static V3 lpt(const VLine*l,int i){ return v3(vline_xy[(l->v+i)*2]*MAP_U,0,vline_xy[(l->v+i)*2+1]*MAP_U); }

void world_init(void){
  make_textures();
  memset(map_g,0x22,sizeof map_g);
  for(int z=0;z<NCH;z++)for(int x=0;x<NCH;x++)ch_piece[z][x]=ch_bld[z][x]=-1;
  for(int z=0;z<NBIN;z++)for(int x=0;x<NBIN;x++)bin_head[z][x]=-1;
  /* ponds */
  for(int w=0;w<N_WPOLY;w++){ int n=wpoly[w][1]; if(n<3) continue; V3*p=malloc(n*sizeof(V3)); int*o=malloc(n*3*sizeof(int)); float minx=1e9f,maxx=0,minz=1e9f,maxz=0;
    for(int i=0;i<n;i++){ p[i]=v3(wpoly_xy[(wpoly[w][0]+i)*2]*MAP_U,0,wpoly_xy[(wpoly[w][0]+i)*2+1]*MAP_U); minx=fminf(minx,p[i].x);maxx=fmaxf(maxx,p[i].x);minz=fminf(minz,p[i].z);maxz=fmaxf(maxz,p[i].z); }
    for(int z=(int)(minz/TS);z<=(int)(maxz/TS);z++)for(int x=(int)(minx/TS);x<=(int)(maxx/TS);x++){ float px=(x+0.5f)*TS,pz=(z+0.5f)*TS; int in=0; for(int i=0,j=n-1;i<n;j=i++) if((p[i].z>pz)!=(p[j].z>pz)&&px<(p[j].x-p[i].x)*(pz-p[i].z)/(p[j].z-p[i].z)+p[i].x) in=!in; if(in&&inb(x,z)) map_set(x,z,code_of(T_WATER0)); }
    int no=ear(p,n,o); wtri=realloc(wtri,(nwtri+no)*sizeof(V3)); for(int i=0;i<no;i++)wtri[nwtri++]=p[o[i]]; free(p); free(o); }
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
      if(nref>=capref){ capref=capref?capref*2:16384; refs=realloc(refs,capref*sizeof(Ref)); } refs[nref]=(Ref){i,bin_head[gz][gx]}; bin_head[gz][gx]=nref++; }
    for(int z=(int)(minz/TS);z<=(int)(maxz/TS);z++)for(int x=(int)(minx/TS);x<=(int)(maxx/TS);x++) if(inb(x,z)&&in_poly(b,(x+0.5f)*TS,(z+0.5f)*TS)) map_set(x,z,map_nib(x,z)|8); }
}

/* ================= queries ================= */
int tile_building(int x,int y){ return inb(x,y)&&MAP_HT(x,y); }
int tile_water(int x,int y){ return !inb(x,y)||MAP_GROUND(x,y)==T_WATER0; }
int tile_road(int x,int y){ if(!inb(x,y)) return 0; int g=MAP_GROUND(x,y); return g==T_ROAD||g==T_DIRT_TRACK; }
int tile_walk(int x,int y){ return inb(x,y)&&MAP_GROUND(x,y)==T_WALK; }
/* real terrain: USGS 3DEP heights, one sample per 10 m, split into the same two triangles the ground mesh uses */
static inline float dem_h(int i,int j){ return dem_dm[j*DEM_N+i]*0.1f; }
static float terrain_y(float x,float z){
  float fx=x/DEM_STEP,fz=z/DEM_STEP; if(fx<0)fx=0; if(fz<0)fz=0; if(fx>DEM_N-1.001f)fx=DEM_N-1.001f; if(fz>DEM_N-1.001f)fz=DEM_N-1.001f;
  int i=(int)fx,j=(int)fz; fx-=i; fz-=j;
  float a=dem_h(i,j),b=dem_h(i+1,j),d=dem_h(i,j+1),e=dem_h(i+1,j+1);
  return fx>=fz ? a+fx*(b-a)+fz*(e-b) : a+fx*(e-d)+fz*(d-a); }
static uint8_t bridge_cell[DEM_N*DEM_N/8+1]; static int bridge_ready;
static void bridge_prep(void){ bridge_ready=1;
  for(int k=0;k<N_BRIDGE;k++){ const VBridge*br=&vbridge[k]; float hw=br->hw;
    int i0=(int)((fminf(br->ax,br->bx)-hw)/DEM_STEP),i1=(int)((fmaxf(br->ax,br->bx)+hw)/DEM_STEP),j0=(int)((fminf(br->az,br->bz)-hw)/DEM_STEP),j1=(int)((fmaxf(br->az,br->bz)+hw)/DEM_STEP);
    if(i0<0)i0=0; if(j0<0)j0=0; if(i1>DEM_N-1)i1=DEM_N-1; if(j1>DEM_N-1)j1=DEM_N-1;
    for(int j=j0;j<=j1;j++)for(int i=i0;i<=i1;i++){ int c=j*DEM_N+i; bridge_cell[c>>3]|=1<<(c&7); } } }
float ground_y(float x,float z){
  float h=terrain_y(x,z);
  if(!bridge_ready) bridge_prep();
  { int i=(int)(x/DEM_STEP),j=(int)(z/DEM_STEP); if(i<0||j<0||i>=DEM_N||j>=DEM_N) return h; int c=j*DEM_N+i; if(!(bridge_cell[c>>3]>>(c&7)&1)) return h; }
  /* bridge decks run level between the two banks instead of following the river surface */
  for(int k=0;k<N_BRIDGE;k++){ const VBridge*br=&vbridge[k];
    float dx=br->bx-br->ax,dz=br->bz-br->az,px=x-br->ax,pz=z-br->az,l2=dx*dx+dz*dz+1e-6f,t=(px*dx+pz*dz)/l2; if(t<0||t>1) continue;
    float ox=px-dx*t,oz=pz-dz*t; float d2=ox*ox+oz*oz; if(d2>br->hw*br->hw) continue;
    float deck=br->ha+(br->hb-br->ha)*t; float wgt=(br->hw-sqrtf(d2))*0.7f; if(wgt>1) wgt=1; if(deck>h) h+=(deck-h)*wgt; }
  return h; }
float building_h(int x,int y){ int b=inb(x,y)?bld_at((x+0.5f)*TS,(y+0.5f)*TS):-1; return b<0?0:vbld[b].floors*3.3f; }
/* Streets win over footprints (bridges, breezeways); everything else is the exact outline. */
/* bridge parapets: a thin wall along each raised deck edge */
static int parapet_at(float x,float z){
  int i=(int)(x/DEM_STEP),j=(int)(z/DEM_STEP); if(i<0||j<0||i>=DEM_N||j>=DEM_N) return 0; int c=j*DEM_N+i; if(!bridge_ready||!(bridge_cell[c>>3]>>(c&7)&1)) return 0;
  for(int k=0;k<N_BRIDGE;k++){ const VBridge*br=&vbridge[k];
    float dx=br->bx-br->ax,dz=br->bz-br->az,px=x-br->ax,pz=z-br->az,l2=dx*dx+dz*dz+1e-6f,t=(px*dx+pz*dz)/l2; if(t<0.02f||t>0.98f) continue;
    float ox=px-dx*t,oz=pz-dz*t,d=sqrtf(ox*ox+oz*oz); if(d<br->hw-0.9f||d>br->hw+0.1f) continue;
    float deck=br->ha+(br->hb-br->ha)*t; if(deck-terrain_y(x,z)>1.2f) return 1; }
  return 0; }
int solid_at(float x,float z){ int tx=(int)floorf(x/TS),ty=(int)floorf(z/TS); if(!inb(tx,ty)) return 1; int g=MAP_GROUND(tx,ty);
  if(parapet_at(x,z)) return 1; if(g==T_ROAD||g==T_DIRT_TRACK) return 0; if(g==T_WATER0) return 1; return bld_at(x,z)>=0; }
const char *street_name_at(float x,float z){
  int cx=(int)(x/CH),cz=(int)(z/CH); float best=14.0f*14.0f; int name=0;
  for(int j=cz-1;j<=cz+1;j++)for(int i=cx-1;i<=cx+1;i++){ if(i<0||j<0||i>=NCH||j>=NCH) continue;
    for(int k=ch_piece[j][i];k>=0;k=pc[k].next){ const VLine*l=&vline[pc[k].line]; if(!l->name) continue;
      float dx=pc[k].bx-pc[k].ax,dz=pc[k].bz-pc[k].az,px=x-pc[k].ax,pz=z-pc[k].az,t=(px*dx+pz*dz)/(dx*dx+dz*dz+1e-6f); t=t<0?0:t>1?1:t; px-=dx*t; pz-=dz*t; float d=px*px+pz*pz; if(d<best){best=d;name=l->name;} } }
  return street_name[name]; }

/* ================= meshes ================= */
typedef struct { Vtx*v; int n,cap; int gnd,dev; float lift; } Bk;
static Vtx* bk_add(Bk*b,int k){ if(b->n+k>b->cap){ b->cap=b->cap?b->cap*2:256; while(b->cap<b->n+k)b->cap*=2; b->v=realloc(b->v,b->cap*sizeof(Vtx)); if(!b->v){ fprintf(stderr,"out of memory: scratch %d\n",b->cap); exit(1); } } Vtx*r=b->v+b->n; b->n+=k; return r; }
static float curve_lift(float x,float z){ float h=ground_y(x,z),d=5.0f;
  float c=(ground_y(x+d,z)+ground_y(x-d,z)+ground_y(x,z+d)+ground_y(x,z-d))*0.25f-h; if(c<0)c=-c; c*=0.6f; return c>0.5f?0.5f:c; }
static void tri(Bk*b,V3 a,V3 bb,V3 c,uint32_t col,float uvs){
  if(b->gnd){ a.y+=ground_y(a.x,a.z); bb.y+=ground_y(bb.x,bb.z); c.y+=ground_y(c.x,c.z);
    if(b->lift>0&&b->dev){ /* painted layers ride a little higher where the ground curves; a function of position only, so shared corners never crack */
      a.y+=b->lift+curve_lift(a.x,a.z); bb.y+=b->lift+curve_lift(bb.x,bb.z); c.y+=b->lift+curve_lift(c.x,c.z); }
    else if(b->lift>0){ a.y+=b->lift; bb.y+=b->lift; c.y+=b->lift; } }
  Vtx*v=bk_add(b,3); v[0]=(Vtx){a.x*uvs,a.z*uvs,col,a.x,a.y,a.z}; v[1]=(Vtx){bb.x*uvs,bb.z*uvs,col,bb.x,bb.y,bb.z}; v[2]=(Vtx){c.x*uvs,c.z*uvs,col,c.x,c.y,c.z}; }
static void quad_uv(Bk*b,V3 a,V3 bb,V3 c,V3 d,float u0,float v0,float u1,float v1,uint32_t col){
  Vtx*v=bk_add(b,6); v[0]=(Vtx){u0,v1,col,a.x,a.y,a.z}; v[1]=(Vtx){u1,v1,col,bb.x,bb.y,bb.z}; v[2]=(Vtx){u1,v0,col,c.x,c.y,c.z}; v[3]=v[0]; v[4]=v[2]; v[5]=(Vtx){u0,v0,col,d.x,d.y,d.z}; }
static float tint[3]={1,1,1};
static uint32_t lit(int r,int g,int b,float k){ int R=r*k*tint[0],G=g*k*tint[1],B=b*k*tint[2]; return RGBA(R>255?255:R,G>255?255:G,B>255?255:B,255); }

enum { G_GRASS, G_PAVE, G_ROCK, G_WATER, G_WALK, G_ROAD, G_DIRT, G_PAINT, G_RAIL, G_N };
enum { S_FLAT=36, S_WMETAL, S_RSHINGLE, S_RMETAL, S_RCLAY, S_N };   /* 0..35 facade (style*2+groundfloor), then untextured, metal wall, and three roof materials */
#define NBK (G_N+S_N+1)
typedef struct { Bk g[G_N], s[S_N+1]; } Scratch;
typedef struct { int key, lod, tintk, used, total; Vtx *buf; int off[NBK], cnt[NBK]; } Chunk;
#define NCACHE 48
#define CHUNK_BYTES (4*1024*1024)
static Chunk cache[NCACHE]; static Scratch sc; static int frame_no; static long cache_bytes;
static void drop(Chunk*c){ cache_bytes-=c->total; free(c->buf); c->buf=NULL; c->total=0; memset(c->cnt,0,sizeof c->cnt); c->used=0; }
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
static void disc(Bk*b,float x,float z,float r,uint32_t col,float uvs){
  for(int i=0;i<8;i++){ float a0=i*0.7853982f,a1=(i+1)*0.7853982f; tri(b,v3(x,0,z),v3(x+cosf(a0)*r,0,z+sinf(a0)*r),v3(x+cosf(a1)*r,0,z+sinf(a1)*r),col,uvs); } }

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
static void build_building(Scratch*c,const VBld*b,int near){
  int rr=b->roof&255,rg=(b->roof>>8)&255,rb=(b->roof>>16)&255;
  float fh=b->kind==1?3.6f:3.1f, H=b->floors*fh;
  unsigned h=hash2((int)b->v,(int)b->t);
  float var=0.90f+(h%21)*0.01f;
  int st=b->style, gable=b->kind!=1&&b->nv==4, hip=b->kind!=1&&!gable&&b->nv<=8;
  float cx=0,cz=0; for(int i=0;i<b->nv;i++){ V3 p=bpt(b,i); cx+=p.x; cz+=p.z; } cx/=b->nv; cz/=b->nv;
  int long0=0; if(gable) long0=v3len(v3sub(bpt(b,1),bpt(b,0)))+v3len(v3sub(bpt(b,3),bpt(b,2)))>=v3len(v3sub(bpt(b,2),bpt(b,1)))+v3len(v3sub(bpt(b,0),bpt(b,3)));
  V3 ridge0={0},ridge1={0}; float rise=0;
  if(gable){ int s=long0?1:0; /* the two short edges start at s and s+2 */
    V3 m0=v3mul(v3add(bpt(b,s),bpt(b,s+1)),0.5f), m1=v3mul(v3add(bpt(b,(s+2)&3),bpt(b,(s+3)&3)),0.5f);
    rise=fminf(2.6f,v3len(v3sub(bpt(b,s+1),bpt(b,s)))*0.28f); ridge0=v3(m0.x,H+rise,m0.z); ridge1=v3(m1.x,H+rise,m1.z); }
  /* some footprints are wound the other way, which mirrored their signs and pushed awnings inside: walk every ring the same direction */
  double ar2=0; for(int i=0;i<b->nv;i++){ V3 p=bpt(b,i),q=bpt(b,(i+1)%b->nv); ar2+=(double)p.x*q.z-(double)q.x*p.z; } int rev=ar2<0;
  for(int i=0;i<b->nv;i++){ V3 p=rev?bpt(b,(b->nv-i)%b->nv):bpt(b,i),q=rev?bpt(b,(b->nv-i-1)):bpt(b,(i+1)%b->nv); float dx=q.x-p.x,dz=q.z-p.z,len=sqrtf(dx*dx+dz*dz); if(len<0.3f) continue;
    float nx=dz/len,nz=-dx/len;            /* outward for this winding */
    int wall_flip=0; { float mx=(p.x+q.x)*0.5f,mz=(p.z+q.z)*0.5f; int o1=bld_at(mx+nx*2.2f,mz+nz*2.2f)>=0, o2=bld_at(mx-nx*2.2f,mz-nz*2.2f)>=0; wall_flip=(o1&&!o2); }
    int metal=(st==13||st==14||st==16);
    float sh=(0.80f+0.20f*fabsf(nx*0.45f+nz*0.89f))*var;
    uint32_t col=lit(255,250,242,sh);
    int bays=(int)(len/4.2f+0.5f); if(bays<1)bays=1;
    int seg=near?(int)(len/5.0f)+1:1; if(seg>bays) seg=bays;   /* each piece covers whole bays so signs are never cut mid-letter */
    int front=b->kind!=2&&len>3.5f&&street_side((p.x+q.x)*0.5f,(p.z+q.z)*0.5f,nx,nz);
    for(int s=0;s<seg;s++){ int bb0=bays*s/seg,bb1=bays*(s+1)/seg; if(bb1<=bb0) continue; float t0=(float)bb0/bays,t1=(float)bb1/bays;
      V3 a=v3(p.x+dx*t0,0,p.z+dz*t0),e=v3(p.x+dx*t1,0,p.z+dz*t1); float u0=(float)bb0,u1=(float)bb1;
      /* ground floor */
      /* seen from the street, "right" runs from e to a: order so signs read correctly */
      { int fl=0;
      quad_uv(&c->s[metal&&!front?S_WMETAL:st*2+(front?1:0)],e,a,v3(a.x,fh,a.z),v3(e.x,fh,e.z),fl?bays-u0:bays-u1,0,fl?bays-u1:bays-u0,0.999f,col); }
      if(b->floors>1) quad_uv(&c->s[metal?S_WMETAL:st*2],v3(e.x,fh,e.z),v3(a.x,fh,a.z),v3(a.x,H,a.z),v3(e.x,H,e.z),bays-u1,0,bays-u0,(float)(b->floors-1),col);
      if(near&&b->kind==1){
        /* belt course between the shopfront and the upper storeys */
        { float o=0.16f; V3 a2=v3(a.x+nx*o,fh-0.12f,a.z+nz*o),e2=v3(e.x+nx*o,fh-0.12f,e.z+nz*o);
          quad_uv(&c->s[S_FLAT],a2,e2,v3(e2.x,fh+0.3f,e2.z),v3(a2.x,fh+0.3f,a2.z),0,0,0,0,lit(206,196,176,sh));
          quad_uv(&c->s[S_FLAT],v3(a.x,fh+0.3f,a.z),v3(e.x,fh+0.3f,e.z),v3(e2.x,fh+0.3f,e2.z),v3(a2.x,fh+0.3f,a2.z),0,0,0,0,lit(226,216,196,sh)); }
        /* sloped shopfront awning over street-facing walls, in a colour fixed per building */
        if(front&&b->floors>0&&len>6.0f&&(hash2((int)b->v,i)%5u)<3u){ static const uint8_t ac[6][3]={{150,40,40},{34,90,60},{36,60,110},{200,160,50},{120,50,90},{60,60,66}};
          const uint8_t*q=ac[hash2((int)b->v,i+9)%6u]; float d=1.5f, y0=2.85f, y1=2.35f; V3 a2=v3(a.x+nx*d,y1,a.z+nz*d),e2=v3(e.x+nx*d,y1,e.z+nz*d);
          quad_uv(&c->s[S_FLAT],a2,e2,v3(e.x,y0,e.z),v3(a.x,y0,a.z),0,0,0,0,lit(q[0],q[1],q[2],sh*1.1f));
          quad_uv(&c->s[S_FLAT],v3(a2.x,y1-0.35f,a2.z),v3(e2.x,y1-0.35f,e2.z),e2,a2,0,0,0,0,lit(q[0]*8/10,q[1]*8/10,q[2]*8/10,sh)); } }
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
    roof_tri(rf,cc,d,rA,lit(rr,rg,rb,0.82f),0); roof_tri(rf,cc,rA,rB,lit(rr,rg,rb,0.82f),0); }
  else if(hip){ V3 top=v3(cx,H+1.7f,cz); for(int i=0;i<b->nv;i++){ V3 p=bpt(b,i),q=bpt(b,(i+1)%b->nv); p.y=q.y=H; if(clay){ rr=rg=rb=255; } roof_tri(rf,p,q,top,lit(rr,rg,rb,0.82f+0.09f*(i%4)),0); } }
  else { for(int t=0;t<b->nt;t++){ V3 p[3]; for(int k=0;k<3;k++){ p[k]=bpt(b,vbld_tri[(b->t+t)*3+k]); p[k].y=H; } roof_tri(rf,p[0],p[1],p[2],lit(rr,rg,rb,1.0f),0); }
    if(near&&b->kind==1&&b->floors>=3&&h%5==0){   /* wooden rooftop water tank on legs */
      float x=cx+((h>>8)%5)-2.0f,z=cz+((h>>12)%5)-2.0f; uint32_t wd=lit(112,82,58,1),dk=lit(70,54,40,1),ir=lit(70,72,76,1);
      for(int k=0;k<4;k++) box(fl,x+((k&1)?0.8f:-0.8f),H+0.9f,z+((k&2)?0.8f:-0.8f),0.06f,0.9f,0.06f,dk,dk);
      box(fl,x,H+2.4f,z,1.0f,0.6f,1.0f,wd,dk);
      V3 t=v3(x,H+3.7f,z),p0=v3(x-1.15f,H+3.0f,z-1.15f),p1=v3(x+1.15f,H+3.0f,z-1.15f),p2=v3(x+1.15f,H+3.0f,z+1.15f),p3=v3(x-1.15f,H+3.0f,z+1.15f);
      tri(fl,p0,p1,t,ir,1); tri(fl,p1,p2,t,ir,1); tri(fl,p2,p3,t,ir,1); tri(fl,p3,p0,t,ir,1); }
    if(near&&b->kind==1){ uint32_t u=lit(156,160,164,1); float x=cx-0.9f,z=cz-0.7f;  /* rooftop unit */
      quad_uv(fl,v3(x,H+0.9f,z),v3(x+1.8f,H+0.9f,z),v3(x+1.8f,H+0.9f,z+1.4f),v3(x,H+0.9f,z+1.4f),0,0,0,0,u);
      quad_uv(fl,v3(x,H,z+1.4f),v3(x+1.8f,H,z+1.4f),v3(x+1.8f,H+0.9f,z+1.4f),v3(x,H+0.9f,z+1.4f),0,0,0,0,lit(120,124,130,1)); } }
}

static void box(Bk*b,float x,float y,float z,float hx,float hy,float hz,uint32_t c,uint32_t c2){
  V3 p[8]; for(int i=0;i<8;i++) p[i]=v3(x+((i&1)?hx:-hx),y+((i&4)?hy:-hy),z+((i&2)?hz:-hz));
  quad_uv(b,p[0],p[1],p[5],p[4],0,0,0,0,c); quad_uv(b,p[3],p[2],p[6],p[7],0,0,0,0,c);
  quad_uv(b,p[1],p[3],p[7],p[5],0,0,0,0,c2); quad_uv(b,p[2],p[0],p[4],p[6],0,0,0,0,c2); quad_uv(b,p[4],p[5],p[7],p[6],0,0,0,0,c); }
/* Soldiers' and Sailors' Monument on the island in Monument Square */
#define MONU_X (MAP_W*TS*0.5f+28.0f)
#define MONU_Z (MAP_H*TS*0.5f+14.0f)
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
  Bk*b=&c->s[S_FLAT]; float px=cx-dz*(hw+1.0f),pz=cz+dx*(hw+1.0f);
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
    box(b,hx,4.45f,hz,0.23f,0.11f,0.23f,RGBA(60,235,110,255),RGBA(60,235,110,255)); } }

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
      float g=ground_y(x,z); int kind=(h>>12)%10; int xdom=fabsf(dx)>fabsf(dz);
      if(kind<3){ uint32_t r=lit(190,36,32,1),r2=lit(150,26,24,1); box(b,x,g+0.30f,z,0.11f,0.30f,0.11f,r,r2); box(b,x,g+0.62f,z,0.14f,0.05f,0.14f,r,r2); box(b,x,g+0.40f,z,0.2f,0.05f,0.05f,r,r2); }
      else if(kind<5){ uint32_t u=lit(40,70,160,1),u2=lit(28,52,124,1); box(b,x,g+0.55f,z,0.2f,0.3f,0.28f,u,u2); box(b,x,g+0.2f,z,0.05f,0.2f,0.05f,lit(70,70,74,1),lit(54,54,58,1)); }
      else if(kind<8){ uint32_t t1=lit(58,92,70,1),t2=lit(40,68,52,1); box(b,x,g+0.45f,z,0.24f,0.45f,0.24f,t1,t2); box(b,x,g+0.93f,z,0.27f,0.04f,0.27f,lit(48,48,52,1),lit(36,36,40,1)); }
      else { uint32_t wd=lit(138,92,52,1),wd2=lit(104,68,38,1); float hx_=xdom?0.9f:0.25f,hz_=xdom?0.25f:0.9f; box(b,x,g+0.45f,z,hx_,0.06f,hz_,wd,wd2);
        box(b,x-(xdom?0:side*-0.0f)-(xdom?0:0),g+0.75f,z,xdom?0.9f:0.05f,0.22f,xdom?0.05f:0.9f,wd,wd2);
        box(b,x+(xdom?0.75f:0),g+0.22f,z+(xdom?0:0.75f),0.05f,0.22f,0.05f,lit(60,60,64,1),lit(46,46,50,1)); box(b,x-(xdom?0.75f:0),g+0.22f,z-(xdom?0:0.75f),0.05f,0.22f,0.05f,lit(60,60,64,1),lit(46,46,50,1)); } } } }
static void build_chunk(Chunk*dst,int cx,int cz,int lod){
  Scratch*c=&sc;
  for(int i=0;i<G_N;i++){ c->g[i].n=0; c->g[i].gnd=1; c->g[i].dev=i!=G_WATER; c->g[i].lift=i<=G_ROCK?0.0f:0.08f; } for(int i=0;i<=S_N;i++)c->s[i].n=0;
  float x0=cx*CH,z0=cz*CH; int near=lod==0;
  int gn=near?16:8; float gs=CH/gn;   /* aligned to the 10 m height grid; near chunks use 5 m cells so paved/grass edges follow the aerial photo */
  for(int j=0;j<gn;j++)for(int i=0;i<gn;i++){ V3 a=v3(x0+i*gs,0,z0+j*gs),b=v3(x0+(i+1)*gs,0,z0+j*gs),d=v3(x0+i*gs,0,z0+(j+1)*gs),e=v3(x0+(i+1)*gs,0,z0+(j+1)*gs);
    int u=(int)((x0+(i+0.5f)*gs)/5.0f),v=(int)((z0+(j+0.5f)*gs)/5.0f), paved=cover_paved[(v*COVER_N+u)/8]>>(u&7)&1;
    float k=0.95f+(hash2(cx*16+i,cz*16+j)%10)*0.01f; int layer=paved?G_PAVE:G_GRASS; int rock=0; if(paved){ float cxm=x0+(i+0.5f)*gs,czm=z0+(j+0.5f)*gs; float sx=ground_y(cxm+gs*0.5f,czm)-ground_y(cxm-gs*0.5f,czm),sz=ground_y(cxm,czm+gs*0.5f)-ground_y(cxm,czm-gs*0.5f); if(sx*sx+sz*sz>0.09f*gs*gs){ rock=1; layer=G_ROCK; } }
    uint32_t col=rock?lit(190,176,152,k):paved?lit(172,170,168,k):lit(226,232,208,k); tri(&c->g[layer],a,b,e,col,0.2f); tri(&c->g[layer],a,e,d,col,0.2f); }
  float step=near?5.0f:25.0f;
  for(int k=ch_piece[cz][cx];k>=0;k=pc[k].next){ const Piece*p=&pc[k]; const VLine*l=&vline[p->line]; float w=l->w_dm*0.05f;
    float len=sqrtf((p->bx-p->ax)*(p->bx-p->ax)+(p->bz-p->az)*(p->bz-p->az));
    if(l->kind==3){ strip(&c->g[G_WATER],p,0,w,lit(255,255,255,1),0.08f,step,0,len); disc(&c->g[G_WATER],p->ax,p->az,w,lit(255,255,255,1),0.08f); disc(&c->g[G_WATER],p->bx,p->bz,w,lit(255,255,255,1),0.08f); }
    else if(l->kind==4){ strip(&c->g[G_RAIL],p,0,1.5f,lit(128,118,106,1),1,step,0,len);
      if(near) for(float t=fmodf(1.6f-fmodf(p->d0,1.6f),1.6f);t<len;t+=1.6f) strip(&c->g[G_RAIL],p,0,1.15f,lit(84,60,42,1),1,3.0f,t,t+0.35f);
      strip(&c->g[G_RAIL],p,-0.72f,0.07f,lit(172,176,182,1),1,step,0,len); strip(&c->g[G_RAIL],p,0.72f,0.07f,lit(172,176,182,1),1,step,0,len); }
    else {
      int bk=l->kind==2?G_DIRT:G_ROAD; uint32_t col=l->kind==1?lit(214,208,200,1):lit(245,245,250,1);
      strip(&c->g[bk],p,0,w,col,0.22f,step,0,len); disc(&c->g[bk],p->ax,p->az,w,col,0.22f); disc(&c->g[bk],p->bx,p->bz,w,col,0.22f);
      if(l->kind==0){ uint32_t s=lit(232,228,218,1); strip(&c->g[G_WALK],p,0,w+2.5f,s,0.3f,step,0,len); disc(&c->g[G_WALK],p->ax,p->az,w+2.5f,s,0.3f); disc(&c->g[G_WALK],p->bx,p->bz,w+2.5f,s,0.3f); }
      if(l->oneway){ uint32_t wh=lit(222,222,214,1);
        if(near){ if(l->w_dm>=94) for(float t=fmodf(6.0f-fmodf(p->d0,6.0f),6.0f);t<len;t+=6.0f) strip(&c->g[G_PAINT],p,0,0.07f,wh,1,5.0f,t,t+2.0f);
          for(float t=fmodf(28.0f-fmodf(p->d0+17.0f,28.0f),28.0f);t+3.2f<len;t+=28.0f){ float ux=(p->bx-p->ax)/len,uz=(p->bz-p->az)/len;
            for(int side=-1;side<=1;side+=2){ float o=side*w*0.5f, bx0=p->ax+ux*t-uz*o, bz0=p->az+uz*t+ux*o;
              Piece a={0}; a.ax=bx0; a.az=bz0; a.bx=bx0+ux*2.0f; a.bz=bz0+uz*2.0f; strip(&c->g[G_PAINT],&a,0,0.1f,wh,1,4.0f,0,2.0f);
              tri(&c->g[G_PAINT],v3(a.bx-uz*0.42f,0,a.bz+ux*0.42f),v3(a.bx+uz*0.42f,0,a.bz-ux*0.42f),v3(a.bx+ux*1.1f,0,a.bz+uz*1.1f),wh,1); } } } }
      else if(l->w_dm>=94&&l->kind!=2){ uint32_t y=lit(236,192,44,1);
        if(l->w_dm>=100){ strip(&c->g[G_PAINT],p,-0.14f,0.06f,y,1,step,0,len); strip(&c->g[G_PAINT],p,0.14f,0.06f,y,1,step,0,len); }
        else if(near) for(float t=fmodf(6.0f-fmodf(p->d0,6.0f),6.0f);t<len;t+=6.0f) strip(&c->g[G_PAINT],p,0,0.08f,y,1,5.0f,t,t+2.5f); }
    } }
  if(near){ uint32_t curb=lit(255,252,244,1);   /* after all sidewalks, before any road paints over it */
    for(int k=ch_piece[cz][cx];k>=0;k=pc[k].next){ const Piece*p=&pc[k]; const VLine*l=&vline[p->line]; if(l->kind!=0) continue; float w=l->w_dm*0.05f;
      float len=sqrtf((p->bx-p->ax)*(p->bx-p->ax)+(p->bz-p->az)*(p->bz-p->az));
      strip(&c->g[G_WALK],p,-w-0.14f,0.14f,curb,0.3f,step,0,len); strip(&c->g[G_WALK],p,w+0.14f,0.14f,curb,0.3f,step,0,len); }
    for(int i=0;i<N_XING;i++) if((int)(vxing[i].x*MAP_U/CH)==cx&&(int)(vxing[i].z*MAP_U/CH)==cz) build_xing(c,&vxing[i]); }
  if(near) build_props(c,cx,cz);
  for(int b=ch_bld[cz][cx];b>=0;b=bld_next[b]){ const VBld*vb=&vbld[b]; int n0[S_N+1]; for(int i=0;i<=S_N;i++) n0[i]=c->s[i].n;
    build_building(c,vb,near);
    /* seat it on the slope: floor at the average ground of the footprint, walls run down to the ground at every corner */
    float sum=0; for(int i=0;i<vb->nv;i++){ V3 p=bpt(vb,i); sum+=ground_y(p.x,p.z); } float base=sum/vb->nv;
    for(int i=0;i<=S_N;i++) for(int k=n0[i];k<c->s[i].n;k++){ Vtx*v=&c->s[i].v[k]; if(v->y<0.02f){ float g=ground_y(v->x,v->z); v->y=(g<base?g:base)-0.1f; } else v->y+=base; } }
  for(int k=0;k<N_BRIDGE;k++){ const VBridge*br=&vbridge[k]; float mx=(br->ax+br->bx)*0.5f,mz=(br->az+br->bz)*0.5f; if((int)(mx/CH)!=cx||(int)(mz/CH)!=cz) continue;
    float dx=br->bx-br->ax,dz=br->bz-br->az,len=sqrtf(dx*dx+dz*dz); if(len<0.5f) continue; dx/=len; dz/=len;
    int m=(int)(len/6.0f)+1; uint32_t cc=lit(176,174,168,0.95f),cd=lit(140,138,132,1);
    for(int side=-1;side<=1;side+=2){ float off=side*(br->hw-0.4f);
      for(int q=0;q<m;q++){ float t0=len*q/m,t1=len*(q+1)/m; float x0=br->ax+dx*t0-dz*off,z0=br->az+dz*t0+dx*off,x1=br->ax+dx*t1-dz*off,z1=br->az+dz*t1+dx*off;
        float f0=t0/len,f1=t1/len,y0=br->ha+(br->hb-br->ha)*f0,y1=br->ha+(br->hb-br->ha)*f1;
        float b0=terrain_y(x0,z0)-0.6f,b1=terrain_y(x1,z1)-0.6f; if(y0-b0<0.9f&&y1-b1<0.9f) continue;
        Bk*bk=&c->s[S_FLAT]; quad_uv(bk,v3(x0,b0,z0),v3(x1,b1,z1),v3(x1,y1-0.15f,z1),v3(x0,y0-0.15f,z0),0,0,1,1,cc);
        quad_uv(bk,v3(x1,b1,z1),v3(x0,b0,z0),v3(x0,y0-0.15f,z0),v3(x1,y1-0.15f,z1),0,0,1,1,cc);
        /* parapet along the deck edge: outer face, inner face and top */
        float ix=-dz*side*0.3f,iz=dx*side*0.3f; uint32_t ct=lit(196,194,188,1);
        quad_uv(bk,v3(x0,y0-0.15f,z0),v3(x1,y1-0.15f,z1),v3(x1,y1+0.95f,z1),v3(x0,y0+0.95f,z0),0,0,1,1,cc);
        quad_uv(bk,v3(x1,y1-0.15f,z1),v3(x0,y0-0.15f,z0),v3(x0,y0+0.95f,z0),v3(x1,y1+0.95f,z1),0,0,1,1,cd);
        quad_uv(bk,v3(x0,y0+0.95f,z0),v3(x1,y1+0.95f,z1),v3(x1-ix,y1+0.95f,z1-iz),v3(x0-ix,y0+0.95f,z0-iz),0,0,1,1,ct); } } }
  if(cx==(int)(MONU_X/CH)&&cz==(int)(MONU_Z/CH)){ int n0[S_N+1]; for(int i=0;i<=S_N;i++) n0[i]=c->s[i].n; build_monument(c);
    float g=ground_y(MONU_X,MONU_Z); for(int i=0;i<=S_N;i++) for(int k=n0[i];k<c->s[i].n;k++) c->s[i].v[k].y+=g; }
  /* copy into one block */
  int total=0; for(int i=0;i<NBK;i++){ const Bk*k=i<G_N?&c->g[i]:&c->s[i-G_N]; total+=k->n; }
  cache_bytes-=dst->total; free(dst->buf); dst->buf=NULL; dst->total=0; memset(dst->cnt,0,sizeof dst->cnt);
  int bytes=total*(int)sizeof(Vtx); if(!total) return;
  while(cache_bytes+bytes>CHUNK_BYTES && drop_oldest(dst)) {}
  while(!(dst->buf=malloc(bytes))) if(!drop_oldest(dst)) return;
  dst->total=bytes; cache_bytes+=bytes;
  int at=0; for(int i=0;i<NBK;i++){ const Bk*k=i<G_N?&c->g[i]:&c->s[i-G_N]; dst->off[i]=at; dst->cnt[i]=k->n; if(k->n) memcpy(dst->buf+at,k->v,k->n*sizeof(Vtx)); at+=k->n; }
  gfx_static_ready(dst->buf,total);
}

static Chunk* get_chunk(int cx,int cz,int lod,int tk,int*budget){
  int key=cz*NCH+cx; Chunk*c=NULL,*old=NULL;
  for(int i=0;i<NCACHE;i++){ Chunk*k=&cache[i]; if(k->used&&k->key==key){c=k;break;} if(!old||(old->used&&(!k->used||k->used<old->used))) old=k; }
  if(c){ c->used=frame_no; if((c->lod!=lod||c->tintk!=tk)&&*budget>0){ (*budget)--; c->lod=lod; c->tintk=tk; build_chunk(c,cx,cz,lod); } return c; }
  if(!old||old->used==frame_no) return NULL;
  old->key=key; old->lod=lod; old->tintk=tk; old->used=frame_no; build_chunk(old,cx,cz,lod); return old; }

void world_draw(V3 eye,V3 fwd,float tm){
  (void)tm; frame_no++;
  float dl=daylight; int night=dl<0.45f; int tk=(int)(dl*12+0.5f); float q=tk/12.0f;
  tint[0]=0.50f+0.55f*q; tint[1]=0.48f+0.52f*q; tint[2]=0.66f+0.34f*q; if(q>0.45f&&q<0.85f){ tint[0]+=0.10f; tint[2]-=0.08f; }
  static Chunk *vis[NCACHE]; int nv=0; int budget=3;
  float view=world_R*6.2f; if(view<170) view=170; if(view>250) view=250;
  int ex=(int)(eye.x/CH),ez=(int)(eye.z/CH), R=(int)(view/CH)+1;
  for(int j=ez-R;j<=ez+R;j++)for(int i=ex-R;i<=ex+R;i++){ if(i<0||j<0||i>=NCH||j>=NCH||nv>=NCACHE) continue;
    float dx=(i+0.5f)*CH-eye.x,dz=(j+0.5f)*CH-eye.z,dist=sqrtf(dx*dx+dz*dz), rad=CH*0.75f;
    if(dist>view+rad) continue; float f=dx*fwd.x+dz*fwd.z, side=fabsf(dx*fwd.z-dz*fwd.x); if(f<-rad||side>f*1.15f+rad*1.5f) continue;
    Chunk*c=get_chunk(i,j,dist<92?0:1,tk,&budget); if(c) vis[nv++]=c; }
  gfx_blend(0);
  /* flat ground is painted back-to-front by layer, without writing depth, so nothing flickers */
  static const int gtex[G_N]={2,1,4,3,1,0,4,8,-1};
  gfx_depth_write(1);   /* the bare terrain (grass, paving) writes depth so hills hide what is behind them */
  for(int g=G_GRASS;g<=G_ROCK;g++){ gfx_tex(tex_ground[gtex[g]]); for(int i=0;i<nv;i++) if(vis[i]->cnt[g]) gfx_static_tris(vis[i]->buf+vis[i]->off[g],vis[i]->cnt[g]); }
  gfx_depth_ro(0.0004f); /* everything painted on it is depth-tested against it but never writes */
  for(int g=G_WATER;g<G_N;g++){ gfx_tex(gtex[g]<0?-1:tex_ground[gtex[g]]);
    if(g==G_WATER&&nwtri){ for(int i=0;i+2<nwtri;i+=3){ V3 m=wtri[i]; float wy=fminf(ground_y(wtri[i].x,wtri[i].z),fminf(ground_y(wtri[i+1].x,wtri[i+1].z),ground_y(wtri[i+2].x,wtri[i+2].z)))+0.12f; float dx=m.x-eye.x,dz=m.z-eye.z; if(dx*dx+dz*dz>400.0f*400.0f) continue; Vtx*v=gfx_alloc(3); for(int k=0;k<3;k++)v[k]=(Vtx){wtri[i+k].x*0.08f,wtri[i+k].z*0.08f,lit(255,255,255,1),wtri[i+k].x,wy,wtri[i+k].z}; gfx_tris(v,3); } }
    for(int i=0;i<nv;i++) if(vis[i]->cnt[g]) gfx_static_tris(vis[i]->buf+vis[i]->off[g],vis[i]->cnt[g]); }
  gfx_depth_write(1);
  for(int s=0;s<=S_N;s++){ int any=0; for(int i=0;i<nv;i++) any|=vis[i]->cnt[G_N+s]; if(!any) continue;
    { static int*const roofs[]={0}; (void)roofs; }
    gfx_cull(s<S_FLAT);
    gfx_tex(s<S_FLAT?tex_fac[s/2][night][s&1]: s==S_WMETAL?tex_wall_metal: s==S_RSHINGLE?tex_roof: s==S_RMETAL?tex_roof_metal: s==S_RCLAY?tex_roof_clay: -1);
    for(int i=0;i<nv;i++) if(vis[i]->cnt[G_N+s]) gfx_static_tris(vis[i]->buf+vis[i]->off[G_N+s],vis[i]->cnt[G_N+s]); }
  gfx_cull(0);
}

/* ---- 2D helpers ---- */
void draw_rect(float x,float y,float w,float h,uint32_t c){ Vtx v[6]={{0,0,c,x,y,0},{0,0,c,x+w,y,0},{0,0,c,x+w,y+h,0},{0,0,c,x,y,0},{0,0,c,x+w,y+h,0},{0,0,c,x,y+h,0}}; gfx_tex(-1); gfx_tris(v,6); }
int text_w(const char*s,int sc){ return (int)strlen(s)*7*sc; }
void draw_text(int x,int y,const char*s,uint32_t col,int sc){ int n=0; for(const char*p=s;*p;p++) n++; if(!n) return; Vtx*v=gfx_alloc(n*6); int k=0; float cx=x;
  for(const char*p=s;*p;p++){ int c=*p; if(c<32||c>126)c=63; c-=32; float u0=(c%16)*8/128.f,v0=(c/16)*12/128.f,u1=u0+8/128.f,v1=v0+12/128.f; float x0=cx,x1=cx+8*sc,y0=y,y1=y+12*sc;
    v[k++]=(Vtx){u0,v0,col,x0,y0,0};v[k++]=(Vtx){u1,v0,col,x1,y0,0};v[k++]=(Vtx){u1,v1,col,x1,y1,0};v[k++]=(Vtx){u0,v0,col,x0,y0,0};v[k++]=(Vtx){u1,v1,col,x1,y1,0};v[k++]=(Vtx){u0,v1,col,x0,y1,0}; cx+=7*sc; }
  gfx_blend(1); gfx_tex(tex_font); gfx_tris(v,k); gfx_blend(0); }
void draw_poly_fan(float cx,float cy,float r,int n,uint32_t col,float a0,float a1){ Vtx*v=gfx_alloc(n*3); int k=0; for(int i=0;i<n;i++){ float t0=a0+(a1-a0)*i/n,t1=a0+(a1-a0)*(i+1)/n; v[k++]=(Vtx){0,0,col,cx,cy,0}; v[k++]=(Vtx){0,0,col,cx+cosf(t0)*r,cy+sinf(t0)*r,0}; v[k++]=(Vtx){0,0,col,cx+cosf(t1)*r,cy+sinf(t1)*r,0}; } gfx_tex(-1); gfx_tris(v,k); }
void draw_blob_shadow(V3 p,float r,float a){ Vtx*v=gfx_alloc(6); uint32_t c=RGBA(0,0,0,(int)(a*255)); float y=p.y+0.03f; v[0]=(Vtx){0,0,c,p.x-r,y,p.z-r};v[1]=(Vtx){1,0,c,p.x+r,y,p.z-r};v[2]=(Vtx){1,1,c,p.x+r,y,p.z+r};v[3]=v[0];v[4]=v[2];v[5]=(Vtx){0,1,c,p.x-r,y,p.z+r}; gfx_blend(1); gfx_tex(tex_shadow); gfx_tris(v,6); gfx_blend(0); }
