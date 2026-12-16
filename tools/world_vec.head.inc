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
