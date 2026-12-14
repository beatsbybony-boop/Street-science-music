#include "world.h"
#include "font_data.h"
#include "surface_tiles.h"
#ifdef FRESH_MAP_CANDIDATE
#include "terrain_data_candidate.h"
#else
#include "terrain_data.h"
#endif
#include <stdlib.h>
#include <stdio.h>
int tex_shadow, tex_font, tex_glow; float daylight=0.75f; int world_R=40;
static int tex_ground[8], tex_roof, tex_curb, tex_fac[18][2][2]; /* style,night,gf */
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
static uint32_t surface_pixel(int tile,int x,int y){
  static const char *rgb[8]={tile_asphalt_rgb_hex,tile_concrete_rgb_hex,tile_brick_rgb_hex,tile_stone_rgb_hex,tile_siding_rgb_hex,tile_roof_rgb_hex,tile_grass_rgb_hex,tile_dirt_rgb_hex};
  static const char *idx[8]={tile_asphalt_idx_hex,tile_concrete_idx_hex,tile_brick_idx_hex,tile_stone_idx_hex,tile_siding_idx_hex,tile_roof_idx_hex,tile_grass_idx_hex,tile_dirt_idx_hex};
  if(tile<0||tile>7)tile=1;
  /* The source tile is a 16x16 material sample. Expand each source texel
   * across a 4x4 block in the 64px PSP texture so the material detail reads
   * at driving distance instead of repeating four times in every tile. */
  int sx=(x>>2)&15, sy=(y>>2)&15;
  int n=hexval(idx[tile][sy*16+sx])*6;
  int r=hexval(rgb[tile][n])*16+hexval(rgb[tile][n+1]);
  int g=hexval(rgb[tile][n+2])*16+hexval(rgb[tile][n+3]);
  int b=hexval(rgb[tile][n+4])*16+hexval(rgb[tile][n+5]);
  return PX(r,g,b);
}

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
    { int tid=mat<=1?2:(mat<=3?3:(mat==4?4:1)); uint32_t base=surface_pixel(tid,x,y); int br=clampi((int)(base&255)+shade),bg=clampi((int)((base>>8)&255)+shade),bb=clampi((int)((base>>16)&255)+shade); p[y*64+x]=PX(br,bg,bb); }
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
          if(mx||my||transom||lower_sash) c=PX(w[0]*40/100,w[1]*40/100,w[2]*40/100); else if(lit){ int g=(y-y0)*60/ht; c=PX(255,clampi(222-g),clampi(150-g)); } else { int g=(y-y0)*50/ht; c=night?PX(26+g/3,34+g/3,58+g/2):PX(clampi(90+(50-g)),clampi(120+(50-g)),clampi(150+(40-g))); } }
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
          PX(clampi(100+(40-g)),clampi(124+(40-g)),clampi(150+(30-g)));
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
void world_init(void){
  uint32_t buf[64*64]; int n=64;
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(0,x,y);
  tex_ground[0]=gfx_tex_create(n,n,buf,1); /* generated weathered asphalt */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(1,x,y);
  tex_ground[1]=gfx_tex_create(n,n,buf,1); /* photo-derived sidewalk concrete */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(6,x,y);
  tex_ground[2]=gfx_tex_create(n,n,buf,1); /* natural grass */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){int w=(int)(sinf(x*0.4f+y*0.2f)*10+sinf(y*0.55f)*8);buf[y*64+x]=PX(clampi(40+w),clampi(86+w),clampi(124+w));}
  tex_ground[3]=gfx_tex_create(n,n,buf,1); /* water */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(7,x,y);
  tex_ground[4]=gfx_tex_create(n,n,buf,1); /* packed dirt */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++){uint32_t q=surface_pixel(7,x,y);int r=clampi((int)(q&255)-12),g=clampi((int)((q>>8)&255)-5),b=clampi((int)((q>>16)&255)-2);buf[y*64+x]=PX(r,g,b);}
  tex_ground[5]=gfx_tex_create(n,n,buf,1); /* compacted gravel variation */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(3,x,y);
  tex_ground[6]=gfx_tex_create(n,n,buf,1); /* plaza stone */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(6,x,y);
  tex_ground[7]=gfx_tex_create(n,n,buf,1); /* maintained turf */
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(5,x,y);
  tex_roof=gfx_tex_create(n,n,buf,1);
  for(int y=0;y<64;y++)for(int x=0;x<64;x++)buf[y*64+x]=surface_pixel(1,x,y);
  tex_curb=gfx_tex_create(n,n,buf,1);
  for(int s=0;s<18;s++)for(int ni=0;ni<2;ni++)for(int gf=0;gf<2;gf++){make_facade(buf,s,ni,gf,s==17||s==16||s==6||s==7||s==8);facade_post(buf,s,ni,gf,s==17||s==16||s==6||s==7||s==8);tex_fac[s][ni][gf]=gfx_tex_create(64,64,buf,1);}
  {uint32_t sh[32*32];for(int y=0;y<32;y++)for(int x=0;x<32;x++){float d=sqrtf((x-15.5f)*(x-15.5f)+(y-15.5f)*(y-15.5f))/16;int a=d>=1?0:(int)((1-d)*(1-d)*255);sh[y*32+x]=RGBA(255,255,255,a);}tex_shadow=gfx_tex_create(32,32,sh,0);
    for(int y=0;y<32;y++)for(int x=0;x<32;x++){float d=sqrtf((x-15.5f)*(x-15.5f)+(y-15.5f)*(y-15.5f))/16;int a=d>=1?0:(int)(powf(1-d,2.2f)*255);sh[y*32+x]=RGBA(255,255,255,a);}tex_glow=gfx_tex_create(32,32,sh,0);}
  {static uint32_t ft[128*128];for(int cc=0;cc<95;cc++){int cx=(cc%16)*8,cy=(cc/16)*12;for(int y=0;y<12;y++)for(int x=0;x<8;x++)ft[(cy+y)*128+cx+x]=RGBA(255,255,255,font_px[cc*96+y*8+x]);}tex_font=gfx_tex_create(128,128,ft,0);}
}
/* ---- tile queries ---- */
static inline int inb(int x,int y){ return x>=0&&y>=0&&x<MAP_W&&y<MAP_H; }
int tile_building(int x,int y){ return inb(x,y)&&MAP_HT(x,y)>0; }
int tile_water(int x,int y){ if(!inb(x,y)) return 1; int g=MAP_GROUND(x,y); return g==T_WATER0||g==T_WATER1; }
int tile_rail(int x,int y){ return inb(x,y)&&MAP_GROUND(x,y)==T_RAIL; }
int tile_road(int x,int y){ if(!inb(x,y)) return 0; int g=MAP_GROUND(x,y); return g<=T_XWALK_V||g==T_TRK_N||g==T_TRK_S||g==T_DIRT_TRACK; }
int tile_walk(int x,int y){ if(!inb(x,y)) return 0; int g=MAP_GROUND(x,y); return g==T_WALK||g==T_PLAZA||g==T_STONE||g==T_DRAIN||g==T_CHALK; }
/* Resolve the named street beneath a world-space position. The name raster is half-resolution (one cell per 2x2 map tiles). */
const char *street_name_at(float x,float z){ int tx=(int)floorf(x/TS),ty=(int)floorf(z/TS); if(!inb(tx,ty)) return ""; int id=map_street[ty/2][tx/2]; if(id<=0||id>=222||!street_name[id]) return ""; return street_name[id]; }
static int gclass(int g){ if(g<=T_XWALK_V||g==T_TRK_N||g==T_TRK_S) return 0; if(g==T_WALK||g==T_STONE||g==T_DRAIN||g==T_CHALK) return 1; if(g==T_GRASS||g==T_PARK||g==T_TURF_A||g==T_TURF_B) return 2; if(g==T_WATER0||g==T_WATER1) return 3; if(g==T_DIRT||g==T_DIRT_TRACK) return 4; if(g==T_RAIL) return 5; if(g==T_PLAZA) return 6; return 7; }
static float tile_gy(int x,int y){ if(!inb(x,y)) return -0.4f; int g=MAP_GROUND(x,y); int c=gclass(g); return c==1||c==6?0.15f:c==3?-0.45f:0.0f; }
float building_h(int x,int y){ int h=MAP_HT(x,y); if(!h) return 0; return ground_y((x+0.5f)*TS,(y+0.5f)*TS)+2.6f+h*3.3f+(hash2(x/3,y/3)%100)*0.012f; }
int solid_at(float x,float z){ int tx=(int)floorf(x/TS),ty=(int)floorf(z/TS); if(!inb(tx,ty)) return 1; return tile_building(tx,ty)||tile_water(tx,ty); }
/* DEM grid is sampled bilinearly across the full 512 x 512 tile map. */
static float dem_sample(float x,float z){
  float gx=x/(MAP_W*TS)*(TERRAIN_GRID_W-1), gz=z/(MAP_H*TS)*(TERRAIN_GRID_H-1);
  if(gx<0)gx=0; if(gz<0)gz=0;
  if(gx>TERRAIN_GRID_W-1)gx=TERRAIN_GRID_W-1;
  if(gz>TERRAIN_GRID_H-1)gz=TERRAIN_GRID_H-1;
  int ix=(int)gx, iz=(int)gz, ix1=ix+1<TERRAIN_GRID_W?ix+1:ix, iz1=iz+1<TERRAIN_GRID_H?iz+1:iz;
  float fx=gx-ix,fz=gz-iz;
  float a=terrain_elev_dm[iz][ix]*(1-fx)+terrain_elev_dm[iz][ix1]*fx;
  float b=terrain_elev_dm[iz1][ix]*(1-fx)+terrain_elev_dm[iz1][ix1]*fx;
  return (a*(1-fz)+b*fz)*0.1f;
}
/* Interpolate the base surface between tile centres.  The old per-tile
 * height step made sidewalks, plazas and water edges look like stacked
 * blocks.  Sampling this continuous field also keeps feet, tyres and props
 * on the same smoothed surface as the rendered ground mesh. */
static float smooth_tile_base(float x,float z){
  float gx=x/TS-0.5f, gz=z/TS-0.5f;
  int ix=(int)floorf(gx), iz=(int)floorf(gz);
  float fx=gx-ix, fz=gz-iz;
  int x0=ix, x1=ix+1, z0=iz, z1=iz+1;
  if(x0<0)x0=0; if(x1<0)x1=0; if(x0>=MAP_W)x0=MAP_W-1; if(x1>=MAP_W)x1=MAP_W-1;
  if(z0<0)z0=0; if(z1<0)z1=0; if(z0>=MAP_H)z0=MAP_H-1; if(z1>=MAP_H)z1=MAP_H-1;
  float a=tile_gy(x0,z0)*(1-fx)+tile_gy(x1,z0)*fx;
  float b=tile_gy(x0,z1)*(1-fx)+tile_gy(x1,z1)*fx;
  float h=a*(1-fz)+b*fz;
  return h<0.0f?0.0f:h;
}
float ground_y(float x,float z){ return smooth_tile_base(x,z)+dem_sample(x,z); }
/* ---- sky / lighting ---- */
static uint32_t lerpc(uint32_t a,uint32_t b,float t){ int r=(a&255)+(((int)(b&255)-(int)(a&255))*t),g=((a>>8)&255)+((((int)(b>>8)&255)-(int)((a>>8)&255))*t),bb=((a>>16)&255)+((((int)(b>>16)&255)-(int)((a>>16)&255))*t); return RGBA(r,g,bb,255); }
void sky_color(uint32_t*top,uint32_t*hor){ float d=daylight; uint32_t nt=RGBA(10,12,36,255),nh=RGBA(40,34,70,255),dt=RGBA(70,120,200,255),dh=RGBA(210,190,170,255),st=RGBA(60,40,120,255),sh=RGBA(255,150,100,255);
  if(d>0.7f){ float t=(d-0.7f)/0.3f; *top=lerpc(st,dt,t); *hor=lerpc(sh,dh,t);} else if(d>0.3f){ float t=(d-0.3f)/0.4f; *top=lerpc(nt,st,t); *hor=lerpc(nh,sh,t);} else { *top=nt; *hor=nh; } }
/* ---- buckets ---- */
typedef struct { Vtx*v; int n,cap; } Bk;
static Bk gb[8], curb, roofb, facb[18][2], decal_y, decal_w, rail_b, road_overlay;
static void bk_reset(Bk*b){ b->n=0; }
static Vtx* bk_add(Bk*b,int k){ if(b->n+k>b->cap){ b->cap=b->cap?b->cap*2:2048; while(b->cap<b->n+k)b->cap*=2; b->v=realloc(b->v,b->cap*sizeof(Vtx)); } Vtx*r=b->v+b->n; b->n+=k; return r; }
static void bk_quad(Bk*b,V3 a,V3 bb,V3 c,V3 d,float u0,float v0,float u1,float v1,uint32_t ca,uint32_t cb,uint32_t cc,uint32_t cd){
  Vtx*v=bk_add(b,6); v[0]=(Vtx){u0,v1,ca,a.x,a.y,a.z}; v[1]=(Vtx){u1,v1,cb,bb.x,bb.y,bb.z}; v[2]=(Vtx){u1,v0,cc,c.x,c.y,c.z}; v[3]=v[0]; v[4]=v[2]; v[5]=(Vtx){u0,v0,cd,d.x,d.y,d.z}; }
/* Paint the sidewalk wedge outside a rounded road corner.  The asphalt
 * tile remains continuous underneath; this overlay turns the map's square
 * raster corners into a small, multi-segment curb return. */
static uint32_t road_edge_tint(int tx,int ty,int corner,uint32_t road,uint32_t shoulder){
  int ax=tx, bx=tx+1, ay=ty, by=ty+1;
  if(corner==0){ax=tx-1;bx=tx;ay=ty-1;by=ty;}
  else if(corner==1){ax=tx;bx=tx+1;ay=ty-1;by=ty;}
  else if(corner==2){ax=tx;bx=tx+1;ay=ty;by=ty+1;}
  else {ax=tx-1;bx=tx;ay=ty;by=ty+1;}
  int count=tile_road(ax,ay)+tile_road(bx,ay)+tile_road(ax,by)+tile_road(bx,by);
  float t=count*0.25f;
  int rr=(road&255),rg=(road>>8)&255,rb=(road>>16)&255;
  int sr=(shoulder&255),sg=(shoulder>>8)&255,sb=(shoulder>>16)&255;
  return RGBA((int)(sr+(rr-sr)*t),(int)(sg+(rg-sg)*t),(int)(sb+(rb-sb)*t),255);
}
typedef struct { float x,z,u,v,cov; } RoadPt;
static float road_coverage(float x,float z){
  float gx=x/TS-0.5f, gz=z/TS-0.5f;
  int ix=(int)floorf(gx), iz=(int)floorf(gz);
  float fx=gx-ix, fz=gz-iz;
  float a=tile_road(ix,iz)*(1.0f-fx)+tile_road(ix+1,iz)*fx;
  float b=tile_road(ix,iz+1)*(1.0f-fx)+tile_road(ix+1,iz+1)*fx;
  return a*(1.0f-fz)+b*fz;
}
static RoadPt road_lerp(RoadPt a,RoadPt b,float t){
  RoadPt p={a.x+(b.x-a.x)*t,a.z+(b.z-a.z)*t,
    a.u+(b.u-a.u)*t,a.v+(b.v-a.v)*t,0.25f};
  return p;
}
/* Clip each small road patch against the bilinear road-coverage contour.
 * The sidewalk tile is drawn underneath, so the resulting asphalt boundary
 * is genuinely rounded rather than merely darkened at the tile corners. */
static void road_patch(Bk *b,float x0,float x1,float z0,float z1,
                       float u0,float u1,float v0,float v1,
                       uint32_t asphalt,uint32_t shoulder){
  const int SUB=6;
  for(int iz=0;iz<SUB;iz++) for(int ix=0;ix<SUB;ix++){
    float xa=x0+(x1-x0)*(float)ix/SUB, xb=x0+(x1-x0)*(float)(ix+1)/SUB;
    float za=z0+(z1-z0)*(float)iz/SUB, zb=z0+(z1-z0)*(float)(iz+1)/SUB;
    float ua=u0+(u1-u0)*(float)ix/SUB, ub=u0+(u1-u0)*(float)(ix+1)/SUB;
    float va=v0+(v1-v0)*(float)iz/SUB, vb=v0+(v1-v0)*(float)(iz+1)/SUB;
    RoadPt in[4]={{xa,zb,ua,vb,road_coverage(xa,zb)},
                  {xb,zb,ub,vb,road_coverage(xb,zb)},
                  {xb,za,ub,va,road_coverage(xb,za)},
                  {xa,za,ua,va,road_coverage(xa,za)}};
    RoadPt out[8]; int n=0;
    for(int k=0;k<4;k++){
      RoadPt a=in[k], q=in[(k+1)&3]; int ai=a.cov>=0.25f, qi=q.cov>=0.25f;
      if(ai&&qi) out[n++]=q;
      else if(ai&&!qi) out[n++]=road_lerp(a,q,(0.25f-a.cov)/(q.cov-a.cov));
      else if(!ai&&qi){ out[n++]=road_lerp(a,q,(0.25f-a.cov)/(q.cov-a.cov)); out[n++]=q; }
    }
    if(n<3) continue;
    for(int k=1;k<n-1;k++){
      RoadPt p[3]={out[0],out[k],out[k+1]}; Vtx *v=bk_add(b,3);
      for(int j=0;j<3;j++){
        /* Coverage controls the clipped road silhouette only.  Once a
         * vertex is inside that silhouette it must carry the asphalt
         * material; blending it back toward the concrete shoulder paints
         * broad tan seams across narrow roads and junction corners. */
        v[j]=(Vtx){p[j].u,p[j].v,asphalt,p[j].x,
                   ground_y(p[j].x,p[j].z)+0.012f,p[j].z};
      }
    }
  }
}
static void road_corner_wedge(Bk*b,float x,float z,int sx,int sz,float a0,float a1,uint32_t col){
  const float r=0.72f, step=(a1-a0)/6.0f;
  float cx=x+sx*r, cz=z+sz*r;
  V3 centre=v3(x,ground_y(x,z)+0.045f,z);
  for(int i=0;i<6;i++){
    float aa=a0+i*step, ab=aa+step;
    float ax=cx+cosf(aa)*r, az=cz+sinf(aa)*r;
    float bx=cx+cosf(ab)*r, bz=cz+sinf(ab)*r;
    V3 A=v3(ax,ground_y(ax,az)+0.045f,az), B=v3(bx,ground_y(bx,bz)+0.045f,bz);
    Vtx*v=bk_add(b,3);
    v[0]=(Vtx){x*0.5f,z*0.5f,col,centre.x,centre.y,centre.z};
    v[1]=(Vtx){ax*0.5f,az*0.5f,col,A.x,A.y,A.z};
    v[2]=(Vtx){bx*0.5f,bz*0.5f,col,B.x,B.y,B.z};
  }
}
static uint32_t C3(float r,float g,float b){ int R=r>255?255:r<0?0:(int)r,G=g>255?255:g<0?0:(int)g,B=b>255?255:b<0?0:(int)b; return RGBA(R,G,B,255); }
static uint32_t shc(const uint8_t*c,float k,float tr,float tg,float tb){ int r=c[0]*k*tr,g=c[1]*k*tg,b=c[2]*k*tb; return RGBA(r>255?255:r,g>255?255:g,b>255?255:b,255); }
static uint8_t midmark[MAP_H][MAP_W]; /* 1: centre line along z (vertical), 2: along x */
static int mm_init;
static void calc_marks(void){
  for(int y=1;y<MAP_H-1;y++){ int x=0; while(x<MAP_W){ if(!tile_road(x,y)||MAP_GROUND(x,y)>=T_XWALK_H){x++;continue;} int s=x; while(x<MAP_W&&tile_road(x,y)&&MAP_GROUND(x,y)<T_XWALK_H)x++; int w=x-s; if(w>=3&&w<=8){ int ok=1; int mx=s+w/2; for(int k=-3;k<=3;k++){ if(!tile_road(mx,y+k)||!tile_road(s,y+k)||!tile_road(s+w-1,y+k)) ok=0; } if(ok){ midmark[y][s+w/2]|=1; if(w%2==0) midmark[y][s+w/2]|=4; } } } }
  for(int x=1;x<MAP_W-1;x++){ int y=0; while(y<MAP_H){ if(!tile_road(x,y)||MAP_GROUND(x,y)>=T_XWALK_H){y++;continue;} int s=y; while(y<MAP_H&&tile_road(x,y)&&MAP_GROUND(x,y)<T_XWALK_H)y++; int h=y-s; if(h>=3&&h<=8){ int ok=1; int my=s+h/2; for(int k=-3;k<=3;k++){ if(!tile_road(x+k,my)||!tile_road(x+k,s)||!tile_road(x+k,s+h-1)) ok=0; } if(ok){ midmark[s+h/2][x]|=2; if(h%2==0) midmark[s+h/2][x]|=8; } } } }
  mm_init=1; }
static void ground_rows(int x0,int x1,int y0,int y1,V3 eye,V3 fwd,float tm);
static int visible(float cx,float cz,V3 eye,V3 fwd){ float dx=cx-eye.x,dz=cz-eye.z; float d=dx*fwd.x+dz*fwd.z; if(d<-12) return 0; float c=fabsf(dx*fwd.z-dz*fwd.x); return c<d*1.15f+22; }
void world_draw(V3 eye,V3 fwd,float tm){
  if(!mm_init) calc_marks();
  float dl=daylight; float tr=0.62f+0.5f*dl,tg=0.56f+0.44f*dl,tb=0.70f+0.20f*dl; tr+=0.06f; tb-=0.06f; if(dl>0.45f&&dl<0.85f){ tr+=0.12f; tb-=0.08f; }
  float amb=0.55f+0.45f*dl; (void)amb;
  for(int i=0;i<8;i++)bk_reset(&gb[i]); bk_reset(&road_overlay); bk_reset(&curb); bk_reset(&roofb); for(int s=0;s<18;s++)for(int g=0;g<2;g++)bk_reset(&facb[s][g]); bk_reset(&decal_y); bk_reset(&decal_w); bk_reset(&rail_b);
  int R=world_R; int cx=(int)floorf(eye.x/TS),cy=(int)floorf(eye.z/TS);
  uint32_t white=0; (void)white; int night=dl<0.45f;
  uint32_t gcol=C3(255*tr,255*tg,255*tb);
  /* Traverse a circular tile window rather than the corners of a square.
   * The old square visited up to 8,281 cells at R=40 even though the distant
   * corners were outside the intended world radius. Row spans preserve the
   * same maximum range while avoiding those unnecessary tile and visibility
   * tests on the PSP. */
  for(int ty=cy-R;ty<=cy+R;ty++){ if(ty<0||ty>=MAP_H) continue;
    int row=ty-cy; int span=(int)sqrtf((float)(R*R-row*row));
    int tx=cx-span, tx_end=cx+span;
    while(tx<=tx_end){ if(tx<0||tx>=MAP_W){tx++;continue;}
      float wx=(tx+0.5f)*TS,wz=(ty+0.5f)*TS; if(!visible(wx,wz,eye,fwd)){ tx++; continue; }
      int ht=MAP_HT(tx,ty);
      if(ht>0){ /* building tile: roof & walls */
        float baseY=ground_y((tx+0.5f)*TS,(ty+0.5f)*TS); float H=building_h(tx,ty); float buildingHeight=H-baseY; int st=MAP_WALL(tx,ty)-T_W_BRICK; if(st<0||st>17)st=0; int rf=MAP_ROOF(tx,ty)-T_ROOF_TAR; if(rf<0||rf>13)rf=0;
        /* Find a stable footprint anchor so the same mapped building keeps
         * one façade variant on each exposed side and across all its floors. */
        int anchorX=tx,anchorY=ty;
        while(anchorX>0&&MAP_HT(anchorX-1,ty)==ht&&MAP_WALL(anchorX-1,ty)==MAP_WALL(tx,ty)&&MAP_ROOF(anchorX-1,ty)==MAP_ROOF(tx,ty))anchorX--;
        while(anchorY>0&&MAP_HT(anchorX,anchorY-1)==ht&&MAP_WALL(anchorX,anchorY-1)==MAP_WALL(tx,ty)&&MAP_ROOF(anchorX,anchorY-1)==MAP_ROOF(tx,ty))anchorY--;
        unsigned facadeHash=hash2(anchorX,anchorY);
        int facadeStyle=(facadeHash&1u)?st:facade_alt_style(st);
        /* roof run */
        int e=tx; while(e+1<=cx+R&&e+1<MAP_W&&MAP_HT(e+1,ty)>0&&building_h(e+1,ty)==H&&MAP_ROOF(e+1,ty)==MAP_ROOF(tx,ty)&&MAP_WALL(e+1,ty)==MAP_WALL(tx,ty))e++;
        /* Stable roof-surface tone keeps large mapped roof runs from sharing one flat shade. */
        float roofTone=0.92f+(hash2(tx,ty)%17)*0.01f;
        uint32_t rc=shc(roofcol[rf],0.95f*roofTone,tr,tg,tb); float x0=tx*TS,x1=(e+1)*TS,z0=ty*TS,z1=(ty+1)*TS;
        int residential=(st==17||st==16||st==6||st==7||st==8);
        /* Share the deterministic roof pitch with the chimney placement
         * below so its base follows the exact roof plane. */
        float pitch=0.88f+(float)((facadeHash>>3)&7u)*0.055f;
        if(residential){
          /* Gabled roof planes give detached homes a distinct silhouette.
           * The ridge follows the long frontage run; the two pitches share
           * the same muted roof material and remain inside the existing batch. */
          float ridge=H+pitch, midz=(z0+z1)*0.5f;
          uint32_t nearc=shc(roofcol[rf],0.96f*roofTone,tr,tg,tb);
          uint32_t farc=shc(roofcol[rf],0.78f*roofTone,tr,tg,tb);
          bk_quad(&roofb,v3(x0,H,z0),v3(x1,H,z0),v3(x1,ridge,midz),v3(x0,ridge,midz),0,0,(e-tx+1)*0.5f,0.25f,nearc,nearc,nearc,nearc);
          bk_quad(&roofb,v3(x1,H,z1),v3(x0,H,z1),v3(x0,ridge,midz),v3(x1,ridge,midz),0,0,(e-tx+1)*0.5f,0.25f,farc,farc,farc,farc);
          /* A narrow raised ridge cap hides the roof-plane seam and gives
           * the gabled homes a finished shingle/ridge-line silhouette. */
          uint32_t ridgecap=shc((const uint8_t[]){82,79,78},0.94f*roofTone,tr,tg,tb);
          float ridgeZ0=midz-0.105f, ridgeZ1=midz+0.105f;
          float ridgeY=ridge+0.045f;
          bk_quad(&roofb,v3(x0,ridgeY,ridgeZ0),v3(x1,ridgeY,ridgeZ0),
            v3(x1,ridgeY,ridgeZ1),v3(x0,ridgeY,ridgeZ1),0,0,(e-tx+1)*0.5f,1,
            ridgecap,ridgecap,ridgecap,ridgecap);
          /* Close the gable ends with simple shaded triangular panels. */
          uint32_t endc=shc(wallcol[st],0.82f,tr,tg,tb);
          Vtx *g0=bk_add(&roofb,3);
          g0[0]=(Vtx){0,0,endc,x0,H,z0}; g0[1]=(Vtx){0,0,endc,x0,H,z1}; g0[2]=(Vtx){0,0,endc,x0,ridge,midz};
          Vtx *g1=bk_add(&roofb,3);
          g1[0]=(Vtx){0,0,endc,x1,H,z1}; g1[1]=(Vtx){0,0,endc,x1,H,z0}; g1[2]=(Vtx){0,0,endc,x1,ridge,midz};
          /* A tiny attic vent/window gives the gable end a recognizable
           * house detail. Recess, frame and sill are flat-shaded geometry. */
          float vz=midz-0.22f, vy=ridge-0.58f, vw=0.22f, vh=0.30f;
          uint32_t vframe=shc((const uint8_t[]){226,216,192},0.90f,tr,tg,tb);
          uint32_t vglass=shc((const uint8_t[]){47,65,77},0.92f,tr,tg,tb);
          uint32_t vsill=shc((const uint8_t[]){92,77,65},0.90f,tr,tg,tb);
          bk_quad(&roofb,v3(x0-0.014f,vy-vh,vz-vw),v3(x0-0.014f,vy-vh,vz+vw),
            v3(x0-0.014f,vy+vh,vz+vw),v3(x0-0.014f,vy+vh,vz-vw),0,0,1,1,vframe,vframe,vframe,vframe);
          bk_quad(&roofb,v3(x0-0.022f,vy-vh+0.045f,vz-vw+0.045f),v3(x0-0.022f,vy-vh+0.045f,vz+vw-0.045f),
            v3(x0-0.022f,vy+vh-0.045f,vz+vw-0.045f),v3(x0-0.022f,vy+vh-0.045f,vz-vw+0.045f),0,0,1,1,vglass,vglass,vglass,vglass);
          bk_quad(&roofb,v3(x0-0.03f,vy-vh-0.035f,vz-vw-0.035f),v3(x0-0.03f,vy-vh-0.035f,vz+vw+0.035f),
            v3(x0-0.03f,vy-vh,vz+vw+0.035f),v3(x0-0.03f,vy-vh,vz-vw-0.035f),0,0,1,1,vsill,vsill,vsill,vsill);
          bk_quad(&roofb,v3(x1+0.014f,vy-vh,vz+vw),v3(x1+0.014f,vy-vh,vz-vw),
            v3(x1+0.014f,vy+vh,vz-vw),v3(x1+0.014f,vy+vh,vz+vw),0,0,1,1,vframe,vframe,vframe,vframe);
          bk_quad(&roofb,v3(x1+0.022f,vy-vh+0.045f,vz+vw-0.045f),v3(x1+0.022f,vy-vh+0.045f,vz-vw+0.045f),
            v3(x1+0.022f,vy+vh-0.045f,vz-vw+0.045f),v3(x1+0.022f,vy+vh-0.045f,vz+vw-0.045f),0,0,1,1,vglass,vglass,vglass,vglass);
          bk_quad(&roofb,v3(x1+0.03f,vy-vh-0.035f,vz+vw+0.035f),v3(x1+0.03f,vy-vh-0.035f,vz-vw-0.035f),
            v3(x1+0.03f,vy-vh,vz-vw-0.035f),v3(x1+0.03f,vy-vh,vz+vw+0.035f),0,0,1,1,vsill,vsill,vsill,vsill);
          /* Finished eaves: a narrow fascia board and gutter run along both
           * roof edges. These small horizontal details help houses read as
           * built structures rather than bare tile-sized roof wedges. */
          uint32_t fascia=shc((const uint8_t[]){91,77,66},0.92f*roofTone,tr,tg,tb);
          uint32_t gutter=shc((const uint8_t[]){103,108,108},0.90f*roofTone,tr,tg,tb);
          float ex0=x0-0.05f, ex1=x1+0.05f;
          bk_quad(&roofb,v3(ex0,H-0.16f,z0-0.035f),v3(ex1,H-0.16f,z0-0.035f),
            v3(ex1,H+0.015f,z0-0.035f),v3(ex0,H+0.015f,z0-0.035f),0,0,1,1,fascia,fascia,fascia,fascia);
          bk_quad(&roofb,v3(ex1,H-0.16f,z1+0.035f),v3(ex0,H-0.16f,z1+0.035f),
            v3(ex0,H+0.015f,z1+0.035f),v3(ex1,H+0.015f,z1+0.035f),0,0,1,1,fascia,fascia,fascia,fascia);
          bk_quad(&roofb,v3(ex0,H+0.012f,z0-0.12f),v3(ex1,H+0.012f,z0-0.12f),
            v3(ex1,H+0.012f,z0+0.015f),v3(ex0,H+0.012f,z0+0.015f),0,0,1,1,gutter,gutter,gutter,gutter);
          bk_quad(&roofb,v3(ex1,H+0.012f,z1+0.12f),v3(ex0,H+0.012f,z1+0.12f),
            v3(ex0,H+0.012f,z1-0.015f),v3(ex1,H+0.012f,z1-0.015f),0,0,1,1,gutter,gutter,gutter,gutter);
        }else{
          bk_quad(&roofb,v3(x0,H,z1),v3(x1,H,z1),v3(x1,H,z0),v3(x0,H,z0),0,0,(e-tx+1)*0.5f,0.5f,rc,rc,rc,rc);
        }
        /* One chimney on the leading corner of each mapped residential
         * footprint. Boundary tests prevent repeats on each tile row or
         * floating chimneys on attached neighboring houses. */
        if(residential && !tile_building(tx-1,ty) &&
           (!tile_building(tx,ty-1)||building_h(tx,ty-1)<H-0.1f) &&
           (hash2(tx,ty)&1u)==0u){
          float chx=x0+(x1-x0)*0.22f, chz=z0+TS*0.70f;
          float cw=0.34f, ch=0.92f, cd=0.38f;
          /* Seat the chimney on the sloped roof plane rather than at the
           * wall-top elevation; this avoids a buried base on gabled houses. */
          float roofSeat=H+pitch*(1.0f-fabsf(chz-(z0+z1)*0.5f)/(TS*0.5f))+0.025f;
          float ya=roofSeat, yb=ya+ch;
          float xa=chx-cw*0.5f, xb=chx+cw*0.5f;
          float za=chz-cd*0.5f, zb=chz+cd*0.5f;
          uint32_t brick=shc((const uint8_t[]){139,80,68},0.92f,tr,tg,tb);
          uint32_t dark=shc((const uint8_t[]){76,67,60},0.88f,tr,tg,tb);
          uint32_t cap=shc((const uint8_t[]){184,174,157},0.94f,tr,tg,tb);
          bk_quad(&roofb,v3(xa,ya,zb),v3(xb,ya,zb),v3(xb,yb,zb),v3(xa,yb,zb),0,0,1,1,brick,brick,brick,brick);
          bk_quad(&roofb,v3(xb,ya,za),v3(xa,ya,za),v3(xa,yb,za),v3(xb,yb,za),0,0,1,1,dark,dark,dark,dark);
          bk_quad(&roofb,v3(xa,ya,za),v3(xa,ya,zb),v3(xa,yb,zb),v3(xa,yb,za),0,0,1,1,brick,brick,brick,brick);
          bk_quad(&roofb,v3(xb,ya,zb),v3(xb,ya,za),v3(xb,yb,za),v3(xb,yb,zb),0,0,1,1,dark,dark,dark,dark);
          bk_quad(&roofb,v3(xa-0.06f,yb,zb+0.06f),v3(xb+0.06f,yb,zb+0.06f),v3(xb+0.06f,yb,za-0.06f),v3(xa-0.06f,yb,za-0.06f),0,0,1,1,cap,cap,cap,cap);
          /* Dark flue opening inset into the cap. */
          bk_quad(&roofb,v3(chx-0.07f,yb+0.004f,chz-0.07f),v3(chx+0.07f,yb+0.004f,chz-0.07f),
            v3(chx+0.07f,yb+0.004f,chz+0.07f),v3(chx-0.07f,yb+0.004f,chz+0.07f),
            0,0,1,1,dark,dark,dark,dark);
        }
        /* Landmark silhouette: a compact courthouse belfry on the mapped
         * courthouse roof. The map's COURT_X/Y anchor is authoritative; the
         * building guard prevents floating geometry if map data changes. */
        if(ty==COURT_Y && tx<=COURT_X && e>=COURT_X && MAP_HT(COURT_X,COURT_Y)>0){
          float cx2=(COURT_X+0.5f)*TS, cz2=(COURT_Y+0.5f)*TS;
          float tw=2.7f, th=2.25f, cap=1.15f;
          float xa=cx2-tw*0.5f, xb=cx2+tw*0.5f;
          float za=cz2-tw*0.5f, zb=cz2+tw*0.5f;
          uint32_t stone=shc((const uint8_t[]){174,169,157},0.98f,tr,tg,tb);
          uint32_t shade=shc((const uint8_t[]){112,110,105},0.78f,tr,tg,tb);
          uint32_t trim=shc((const uint8_t[]){205,198,181},1.0f,tr,tg,tb);
          float ty0=H+0.08f, ty1=ty0+th;
          /* Four raised belfry faces with a light cornice. */
          bk_quad(&roofb,v3(xa,ty0,za),v3(xb,ty0,za),v3(xb,ty1,za),v3(xa,ty1,za),0,0,1,1,stone,stone,stone,stone);
          bk_quad(&roofb,v3(xb,ty0,zb),v3(xa,ty0,zb),v3(xa,ty1,zb),v3(xb,ty1,zb),0,0,1,1,shade,shade,shade,shade);
          bk_quad(&roofb,v3(xa,ty0,zb),v3(xa,ty0,za),v3(xa,ty1,za),v3(xa,ty1,zb),0,0,1,1,stone,stone,stone,stone);
          bk_quad(&roofb,v3(xb,ty0,za),v3(xb,ty0,zb),v3(xb,ty1,zb),v3(xb,ty1,za),0,0,1,1,shade,shade,shade,shade);
          bk_quad(&roofb,v3(xa-0.16f,ty1,za-0.16f),v3(xb+0.16f,ty1,za-0.16f),v3(xb+0.16f,ty1,zb+0.16f),v3(xa-0.16f,ty1,zb+0.16f),0,0,1,1,trim,trim,trim,trim);
          /* Four sloped cap panels converge to a short peak. */
          float peak=ty1+cap;
          bk_quad(&roofb,v3(xa-0.18f,ty1,za-0.18f),v3(xb+0.18f,ty1,za-0.18f),v3(cx2,peak,cz2),v3(cx2,peak,cz2),0,0,1,1,shade,shade,shade,shade);
          bk_quad(&roofb,v3(xb+0.18f,ty1,za-0.18f),v3(xb+0.18f,ty1,zb+0.18f),v3(cx2,peak,cz2),v3(cx2,peak,cz2),0,0,1,1,stone,stone,stone,stone);
          bk_quad(&roofb,v3(xb+0.18f,ty1,zb+0.18f),v3(xa-0.18f,ty1,zb+0.18f),v3(cx2,peak,cz2),v3(cx2,peak,cz2),0,0,1,1,shade,shade,shade,shade);
          bk_quad(&roofb,v3(xa-0.18f,ty1,zb+0.18f),v3(xa-0.18f,ty1,za-0.18f),v3(cx2,peak,cz2),v3(cx2,peak,cz2),0,0,1,1,stone,stone,stone,stone);
        }
        /* Small deterministic rooftop plant: HVAC housings and vent stacks
         * break up the endless flat roof planes without adding image assets.
         * Only larger roof runs receive equipment, keeping the PSP budget low. */
        if(!residential && e-tx>=2 && ((hash2(tx,ty)&3u)!=0u)){
          float rw=x1-x0, rz=TS;
          float bx=x0+rw*(0.28f+(hash2(tx+7,ty+3)%35)*0.01f);
          float bz=z0+rz*(0.30f+(hash2(tx+2,ty+11)%35)*0.01f);
          float bw=rw>TS*4?1.65f:1.15f, bd=0.92f, bh=0.62f;
          uint32_t sidec=shc((const uint8_t[]){92,94,96},0.88f,tr,tg,tb);
          uint32_t topc=shc((const uint8_t[]){145,147,148},0.95f,tr,tg,tb);
          uint32_t darkc=shc((const uint8_t[]){54,57,60},0.82f,tr,tg,tb);
          float xa=bx-bw*0.5f, xb=bx+bw*0.5f, za=bz-bd*0.5f, zb=bz+bd*0.5f;
          bk_quad(&roofb,v3(xa,H,zb),v3(xb,H,zb),v3(xb,H+bh,zb),v3(xa,H+bh,zb),0,0,1,1,sidec,sidec,sidec,sidec);
          bk_quad(&roofb,v3(xb,H,za),v3(xa,H,za),v3(xa,H+bh,za),v3(xb,H+bh,za),0,0,1,1,darkc,darkc,darkc,darkc);
          bk_quad(&roofb,v3(xa,H,za),v3(xa,H,zb),v3(xa,H+bh,zb),v3(xa,H+bh,za),0,0,1,1,sidec,sidec,sidec,sidec);
          bk_quad(&roofb,v3(xb,H,zb),v3(xb,H,za),v3(xb,H+bh,za),v3(xb,H+bh,zb),0,0,1,1,darkc,darkc,darkc,darkc);
          bk_quad(&roofb,v3(xa,H+bh,zb),v3(xb,H+bh,zb),v3(xb,H+bh,za),v3(xa,H+bh,za),0,0,1,1,topc,topc,topc,topc);
          /* Paired condenser fans: octagonal housings, radial blades and a hub
           * read more clearly than the old square dark decals at PSP distance. */
          for(int fan=0;fan<2;fan++){
            float fx=bx+(fan?0.25f:-0.25f), fy=H+bh+0.018f;
            float fr=0.135f, pi=3.14159265f;
            for(int seg=0;seg<8;seg++){
              float a0=(float)seg*pi*0.25f, a1=(float)(seg+1)*pi*0.25f;
              Vtx *fv=bk_add(&roofb,3);
              fv[0]=(Vtx){0,0,darkc,fx,fy,bz};
              fv[1]=(Vtx){0,0,topc,fx+cosf(a0)*fr,fy,bz+sinf(a0)*fr};
              fv[2]=(Vtx){0,0,topc,fx+cosf(a1)*fr,fy,bz+sinf(a1)*fr};
            }
            uint32_t blade=shc((const uint8_t[]){190,192,190},0.78f,tr,tg,tb);
            for(int bladei=0;bladei<4;bladei++){
              float a=(float)bladei*pi*0.5f+0.45f;
              float ca=cosf(a), sa=sinf(a), len=fr*0.72f, half=0.018f;
              float px=-sa*half, pz=ca*half;
              bk_quad(&roofb,
                v3(fx+ca*0.025f+px,fy+0.004f,bz+sa*0.025f+pz),
                v3(fx+ca*len+px,fy+0.004f,bz+sa*len+pz),
                v3(fx+ca*len-px,fy+0.004f,bz+sa*len-pz),
                v3(fx+ca*0.025f-px,fy+0.004f,bz+sa*0.025f-pz),
                0,0,1,1,blade,blade,blade,blade);
            }
            float hub=0.028f;
            bk_quad(&roofb,v3(fx-hub,fy+0.008f,bz-hub),v3(fx+hub,fy+0.008f,bz-hub),
              v3(fx+hub,fy+0.008f,bz+hub),v3(fx-hub,fy+0.008f,bz+hub),
              0,0,1,1,topc,topc,topc,topc);
          }
        }
        /* Commercial flat roofs retain parapets and coping; gabled homes
         * keep their eaves exposed so the pitched silhouette stays clean. */
        if(!residential){
        /* parapet band along top on exposed sides */
        for(int k=tx;k<=e;k++){ float ax=k*TS,bx=(k+1)*TS;
          if(!tile_building(k,ty-1)||building_h(k,ty-1)<H-0.1f){ uint32_t c=shc(wallcol[st],0.55f,tr,tg,tb); bk_quad(&roofb,v3(ax,H+0.5f,z0),v3(bx,H+0.5f,z0),v3(bx,H,z0),v3(ax,H,z0),0,0,0.01f,0.01f,c,c,c,c); }
          if(!tile_building(k,ty+1)||building_h(k,ty+1)<H-0.1f){ uint32_t c=shc(wallcol[st],0.8f,tr,tg,tb); bk_quad(&roofb,v3(bx,H+0.5f,z1),v3(ax,H+0.5f,z1),v3(ax,H,z1),v3(bx,H,z1),0,0,0.01f,0.01f,c,c,c,c); } }
        if(!tile_building(tx-1,ty)||building_h(tx-1,ty)<H-0.1f){ uint32_t c=shc(wallcol[st],0.7f,tr,tg,tb); bk_quad(&roofb,v3(x0,H+0.5f,z1),v3(x0,H+0.5f,z0),v3(x0,H,z0),v3(x0,H,z1),0,0,0.01f,0.01f,c,c,c,c); }
        if(!tile_building(e+1,ty)||building_h(e+1,ty)<H-0.1f){ uint32_t c=shc(wallcol[st],0.6f,tr,tg,tb); bk_quad(&roofb,v3(x1,H+0.5f,z0),v3(x1,H+0.5f,z1),v3(x1,H,z1),v3(x1,H,z0),0,0,0.01f,0.01f,c,c,c,c); }
        /* Narrow stone coping caps the exposed parapet edges. The slight
         * overhang catches light and gives older downtown rooflines a
         * stepped masonry silhouette without adding separate draw calls. */
        {
          uint32_t capN=shc(wallcol[st],0.92f,tr,tg,tb);
          uint32_t capS=shc(wallcol[st],0.72f,tr,tg,tb);
          for(int k=tx;k<=e;k++){
            float ax=k*TS,bx=(k+1)*TS;
            if(!tile_building(k,ty-1)||building_h(k,ty-1)<H-0.1f)
              bk_quad(&roofb,v3(ax-0.08f,H+0.5f,z0-0.08f),v3(bx+0.08f,H+0.5f,z0-0.08f),v3(bx+0.08f,H+0.5f,z0+0.08f),v3(ax-0.08f,H+0.5f,z0+0.08f),0,0,1,1,capN,capN,capN,capN);
            if(!tile_building(k,ty+1)||building_h(k,ty+1)<H-0.1f)
              bk_quad(&roofb,v3(bx+0.08f,H+0.5f,z1-0.08f),v3(ax-0.08f,H+0.5f,z1-0.08f),v3(ax-0.08f,H+0.5f,z1+0.08f),v3(bx+0.08f,H+0.5f,z1+0.08f),0,0,1,1,capS,capS,capS,capS);
          }
          if(!tile_building(tx-1,ty)||building_h(tx-1,ty)<H-0.1f)
            bk_quad(&roofb,v3(x0-0.08f,H+0.5f,z1+0.08f),v3(x0+0.08f,H+0.5f,z1+0.08f),v3(x0+0.08f,H+0.5f,z0-0.08f),v3(x0-0.08f,H+0.5f,z0-0.08f),0,0,1,1,capN,capN,capN,capN);
          if(!tile_building(e+1,ty)||building_h(e+1,ty)<H-0.1f)
            bk_quad(&roofb,v3(x1+0.08f,H+0.5f,z0-0.08f),v3(x1-0.08f,H+0.5f,z0-0.08f),v3(x1-0.08f,H+0.5f,z1+0.08f),v3(x1+0.08f,H+0.5f,z1+0.08f),0,0,1,1,capS,capS,capS,capS);
        }
        }
        /* Rooftop mechanical plant breaks up the repeated flat commercial
         * roof silhouettes. Units are deterministic per footprint, sit just
         * above the roof plane, and use the existing PSP roof batch. */
        if(!residential && (facadeHash%3u)!=0u){
          int units=1+(int)((facadeHash>>5)&1u);
          for(int unit=0;unit<units;unit++){
            float ux=x0+(x1-x0)*(units==1?0.52f:(unit?0.72f:0.30f));
            float uz=z0+TS*(0.34f+0.30f*(float)((facadeHash>>(unit*3))&3u)/3.0f);
            float uw=0.72f, ud=0.58f, uh=0.48f, uy=H+0.025f;
            uint32_t casing=shc((const uint8_t[]){112,116,118},0.94f,tr,tg,tb);
            uint32_t sidec=shc((const uint8_t[]){76,82,86},0.92f,tr,tg,tb);
            uint32_t topc=shc((const uint8_t[]){158,160,156},0.98f,tr,tg,tb);
            float xa=ux-uw*0.5f, xb=ux+uw*0.5f;
            float za=uz-ud*0.5f, zb=uz+ud*0.5f, yt=uy+uh;
            bk_quad(&roofb,v3(xa,uy,za),v3(xb,uy,za),v3(xb,yt,za),v3(xa,yt,za),0,0,1,1,sidec,sidec,sidec,sidec);
            bk_quad(&roofb,v3(xb,uy,zb),v3(xa,uy,zb),v3(xa,yt,zb),v3(xb,yt,zb),0,0,1,1,sidec,sidec,sidec,sidec);
            bk_quad(&roofb,v3(xa,uy,zb),v3(xa,uy,za),v3(xa,yt,za),v3(xa,yt,zb),0,0,1,1,casing,casing,casing,casing);
            bk_quad(&roofb,v3(xb,uy,za),v3(xb,uy,zb),v3(xb,yt,zb),v3(xb,yt,za),0,0,1,1,casing,casing,casing,casing);
            bk_quad(&roofb,v3(xa,yt,za),v3(xb,yt,za),v3(xb,yt,zb),v3(xa,yt,zb),0,0,1,1,topc,topc,topc,topc);
            /* Dark intake grille and two narrow raised service ribs. */
            uint32_t grille=shc((const uint8_t[]){38,43,47},0.92f,tr,tg,tb);
            for(int rib=0;rib<3;rib++){
              float gx=xa+0.12f+rib*0.12f;
              bk_quad(&roofb,v3(gx,uy+0.08f,za-0.006f),v3(gx+0.045f,uy+0.08f,za-0.006f),v3(gx+0.045f,yt-0.08f,za-0.006f),v3(gx,yt-0.08f,za-0.006f),0,0,1,1,grille,grille,grille,grille);
            }
            bk_quad(&roofb,v3(xa+0.08f,yt+0.012f,za+0.10f),v3(xb-0.08f,yt+0.012f,za+0.10f),v3(xb-0.08f,yt+0.012f,za+0.15f),v3(xa+0.08f,yt+0.012f,za+0.15f),0,0,1,1,sidec,sidec,sidec,sidec);
          }
        }
        /* walls: north (z0 side facing -z) and south for this run; west/east per tile */
        int floors=(int)((buildingHeight-0.3f)/3.4f); if(floors<1)floors=1; float fh=buildingHeight/floors; int house=(st==17||st==16||st==6||st==7||st==8);
        /* Stable per-building material variation prevents long streets of
         * identical mapped facade styles from reading as repeated clones. */
        float facadeTone=0.92f+(facadeHash%17)*0.01f;
        for(int side=0;side<2;side++){ int k=tx; while(k<=e){ int ny=side?ty+1:ty-1; if(tile_building(k,ny)&&building_h(k,ny)>=H-0.1f){k++;continue;} int s2=k; int maxSpan=2+(hash2(s2,ty)%3);
            while(k<=e&&!(tile_building(k,ny)&&building_h(k,ny)>=H-0.1f)&&(k-s2)<maxSpan)k++;
            unsigned segmentHash=hash2(s2,ty);
            int segmentStyle=(segmentHash&1u)?st:facade_alt_style(st);
            int segmentVariant=(segmentHash>>4)%3;
            /* Shift the façade atlas phase per exposed segment. This keeps
             * adjacent storefronts from repeating the same window/sign
             * rhythm while reusing the existing PSP texture buckets. */
            float segmentU=(float)((segmentHash>>8)&3u)*0.25f;
            float segmentTone=0.92f+(segmentHash%17)*0.01f;
            float ax=s2*TS,bx=k*TS,z=side?z1:z0; float len=(bx-ax)/4.8f; float sh=side?0.82f:0.62f;
            uint32_t c=shc((const uint8_t[]){255,255,255},sh*segmentTone,tr,tg,tb);
            for(int f=0;f<floors;f++){ float y0=baseY+f*fh,y1=baseY+(f+1)*fh; int gf=(f==0); Bk*b=&facb[segmentStyle][gf];
              if(side) bk_quad(b,v3(bx,y0,z),v3(ax,y0,z),v3(ax,y1,z),v3(bx,y1,z),len+segmentU,0,segmentU,1,c,c,c,c); else bk_quad(b,v3(ax,y0,z),v3(bx,y0,z),v3(bx,y1,z),v3(ax,y1,z),segmentU,0,len+segmentU,1,c,c,c,c); }
            /* Shallow masonry pilasters and floor string-courses give
             * older downtown commercial façades real depth at PSP distance.
             * They sit just proud of the wall and reuse the existing roof batch. */
            if(!house && floors>=2){
              float face=side?z+0.035f:z-0.035f;
              float pw=0.085f;
              uint32_t stone=shc((const uint8_t[]){202,190,166},0.62f*segmentTone,tr,tg,tb);
              uint32_t shadow=shc(wallcol[segmentStyle],0.48f,tr,tg,tb);
              float posts[2]={ax+0.13f,bx-0.13f};
              for(int pi=0;pi<2;pi++){
                float px=posts[pi];
                if(px>=bx-0.04f) continue;
                bk_quad(&roofb,v3(px-pw,baseY,face),v3(px+pw,baseY,face),
                  v3(px+pw,H-0.06f,face),v3(px-pw,H-0.06f,face),
                  0,0,1,1,stone,stone,stone,stone);
                bk_quad(&roofb,v3(px-pw*1.35f,H-0.06f,face),
                  v3(px+pw*1.35f,H-0.06f,face),v3(px+pw*1.35f,H+0.025f,face),
                  v3(px-pw*1.35f,H+0.025f,face),0,0,1,1,shadow,shadow,shadow,shadow);
              }
              for(int floor=1;floor<floors;floor++){
                float fy=baseY+floor*fh;
                bk_quad(&roofb,v3(ax+0.05f,fy-0.045f,face),
                  v3(bx-0.05f,fy-0.045f,face),v3(bx-0.05f,fy+0.025f,face),
                  v3(ax+0.05f,fy+0.025f,face),0,0,1,1,stone,stone,stone,stone);
              }
            }
            /* Small residential porches break up the continuous wall line
             * on detached-house frontage runs. Keep the treatment sparse and
             * deterministic so dense downtown blocks remain commercial. */
            if(house && (segmentHash%3u)==1u && (bx-ax)>2.2f){
              float pcx=(ax+bx)*0.5f;
              float pw=(bx-ax)>4.2f?1.75f:1.25f;
              float py=baseY+0.16f, pd=0.72f;
              float pz=side?z+pd:z-pd;
              float front=side?pz:z;
              uint32_t deck=shc((const uint8_t[]){132,112,88},0.92f,tr,tg,tb);
              uint32_t post=shc((const uint8_t[]){174,164,145},0.96f,tr,tg,tb);
              uint32_t canopy=shc((const uint8_t[]){92,78,66},0.92f,tr,tg,tb);
              /* Raised timber stoop and two short side steps. */
              if(side){
                bk_quad(&roofb,v3(pcx-pw,py,front),v3(pcx+pw,py,front),v3(pcx+pw,py,pz),v3(pcx-pw,py,pz),0,0,1,1,deck,deck,deck,deck);
                bk_quad(&roofb,v3(pcx-pw*0.55f,py-0.07f,front),v3(pcx+pw*0.55f,py-0.07f,front),v3(pcx+pw*0.55f,py,front),v3(pcx-pw*0.55f,py,front),0,0,1,1,deck,deck,deck,deck);
                for(int q=0;q<2;q++){
                  float xx=pcx+(q?1.0f:-1.0f)*pw*0.78f;
                  bk_quad(&roofb,v3(xx-0.055f,py,front+0.06f),v3(xx+0.055f,py,front+0.06f),v3(xx+0.055f,py+1.82f,front+0.06f),v3(xx-0.055f,py+1.82f,front+0.06f),0,0,1,1,post,post,post,post);
                }
                bk_quad(&roofb,v3(pcx-pw-0.12f,py+1.84f,front-0.06f),v3(pcx+pw+0.12f,py+1.84f,front-0.06f),v3(pcx+pw+0.12f,py+1.84f,pz+0.10f),v3(pcx-pw-0.12f,py+1.84f,pz+0.10f),0,0,1,1,canopy,canopy,canopy,canopy);
              }else{
                bk_quad(&roofb,v3(pcx+pw,py,front),v3(pcx-pw,py,front),v3(pcx-pw,py,pz),v3(pcx+pw,py,pz),0,0,1,1,deck,deck,deck,deck);
                bk_quad(&roofb,v3(pcx+pw*0.55f,py-0.07f,front),v3(pcx-pw*0.55f,py-0.07f,front),v3(pcx-pw*0.55f,py,front),v3(pcx+pw*0.55f,py,front),0,0,1,1,deck,deck,deck,deck);
                for(int q=0;q<2;q++){
                  float xx=pcx+(q?1.0f:-1.0f)*pw*0.78f;
                  bk_quad(&roofb,v3(xx+0.055f,py,front-0.06f),v3(xx-0.055f,py,front-0.06f),v3(xx-0.055f,py+1.82f,front-0.06f),v3(xx+0.055f,py+1.82f,front-0.06f),0,0,1,1,post,post,post,post);
                }
                bk_quad(&roofb,v3(pcx+pw+0.12f,py+1.84f,front+0.06f),v3(pcx-pw-0.12f,py+1.84f,front+0.06f),v3(pcx-pw-0.12f,py+1.84f,pz-0.10f),v3(pcx+pw+0.12f,py+1.84f,pz-0.10f),0,0,1,1,canopy,canopy,canopy,canopy);
              }
            }
            /* Shallow projecting shop awnings: geometry, not just a painted
             * texture stripe. Alternate muted canvas panels across the run. */
            if(!house && st!=10 && st!=11 && st!=12 && st!=13 && st!=14){
              float ay=baseY+2.12f+0.06f*segmentVariant, dep=0.26f+0.06f*segmentVariant;
              float oz=side?(z+dep):(z-dep);
              int panels=(int)((bx-ax)/(0.88f+0.12f*segmentVariant)); if(panels<1)panels=1;
              for(int q=0;q<panels;q++){
                float xa=ax+(bx-ax)*q/panels, xb=ax+(bx-ax)*(q+1)/panels;
                static const uint8_t awningPalette[4][3]={{150,62,48},{54,88,108},{76,108,72},{126,94,66}};
                int awningStyle=(int)((segmentHash>>12)&3u);
                uint32_t ac=(q&1)?shc((const uint8_t[]){224,218,197},0.92f,tr,tg,tb):shc(awningPalette[awningStyle],0.96f,tr,tg,tb);
                if(side){
                  bk_quad(&roofb,v3(xa,ay,z),v3(xb,ay,z),v3(xb,ay,oz),v3(xa,ay,oz),0,0,1,1,ac,ac,ac,ac);
                  bk_quad(&roofb,v3(xa,ay,oz),v3(xb,ay,oz),v3(xb,ay-0.10f,oz),v3(xa,ay-0.10f,oz),0,0,1,1,ac,ac,ac,ac);
                }else{
                  bk_quad(&roofb,v3(xb,ay,z),v3(xa,ay,z),v3(xa,ay,oz),v3(xb,ay,oz),0,0,1,1,ac,ac,ac,ac);
                  bk_quad(&roofb,v3(xb,ay,oz),v3(xa,ay,oz),v3(xa,ay-0.10f,oz),v3(xb,ay-0.10f,oz),0,0,1,1,ac,ac,ac,ac);
                }
              }
            }
            /* Occasional perpendicular blade signs make older downtown
             * storefronts legible from along the sidewalk, not only head-on.
             * Keep them sparse and reuse the existing untextured roof batch. */
            if(!house && st!=10 && st!=11 && st!=12 && st!=13 && st!=14
               && (segmentHash%3u)==0u){
              float sx=(ax+bx)*0.5f, sy=baseY+1.58f, sh=0.62f;
              float out=side?z+0.42f:z-0.42f;
              static const uint8_t bladePalette[4][3]={{42,76,61},{48,64,91},{112,45,48},{126,83,47}};
              const uint8_t *bp=bladePalette[(segmentHash>>10)&3u];
              uint32_t face=shc(bp,0.98f,tr,tg,tb);
              uint32_t edge=shc((const uint8_t[]){38,34,30},0.9f,tr,tg,tb);
              if(side){
                bk_quad(&roofb,v3(sx-0.07f,sy,z),v3(sx+0.07f,sy,z),v3(sx+0.07f,sy+sh,z),v3(sx-0.07f,sy+sh,z),0,0,1,1,edge,edge,edge,edge);
                bk_quad(&roofb,v3(sx-0.07f,sy,out),v3(sx+0.07f,sy,out),v3(sx+0.07f,sy+sh,out),v3(sx-0.07f,sy+sh,out),0,0,1,1,face,face,face,face);
              }else{
                bk_quad(&roofb,v3(sx,sy,z-0.07f),v3(sx,sy,z+0.07f),v3(sx,sy+sh,z+0.07f),v3(sx,sy+sh,z-0.07f),0,0,1,1,edge,edge,edge,edge);
                bk_quad(&roofb,v3(sx,sy,out-0.07f),v3(sx,sy,out+0.07f),v3(sx,sy+sh,out+0.07f),v3(sx,sy+sh,out-0.07f),0,0,1,1,face,face,face,face);
              }
            }
            /* Lewistown's older commercial blocks use pronounced masonry
             * cornices and stepped metal/terra-cotta trim. Add a restrained
             * projecting two-course cornice to taller exposed street fronts. */
            if(floors>=2 && (st%4!=2)){
              float cy=H-0.18f, dep=0.12f+0.04f*segmentVariant, oz=side?(z+dep):(z-dep);
              uint32_t corn=shc((const uint8_t[]){196,177,145},0.92f,tr,tg,tb);
              uint32_t shade=shc(wallcol[st],0.54f+0.04f*segmentVariant,tr,tg,tb);
              if(side){
                bk_quad(&roofb,v3(ax,cy,oz),v3(bx,cy,oz),v3(bx,cy-(0.10f+0.025f*segmentVariant),oz),v3(ax,cy-(0.10f+0.025f*segmentVariant),oz),0,0,1,1,corn,corn,corn,corn);
                bk_quad(&roofb,v3(ax,cy, z),v3(bx,cy,z),v3(bx,cy,oz),v3(ax,cy,oz),0,0,1,1,corn,corn,corn,corn);
                bk_quad(&roofb,v3(ax,cy-(0.10f+0.025f*segmentVariant),oz),v3(bx,cy-(0.10f+0.025f*segmentVariant),oz),v3(bx,cy-(0.18f+0.025f*segmentVariant),oz),v3(ax,cy-(0.18f+0.025f*segmentVariant),oz),0,0,1,1,shade,shade,shade,shade);
              }else{
                bk_quad(&roofb,v3(bx,cy,oz),v3(ax,cy,oz),v3(ax,cy-(0.10f+0.025f*segmentVariant),oz),v3(bx,cy-(0.10f+0.025f*segmentVariant),oz),0,0,1,1,corn,corn,corn,corn);
                bk_quad(&roofb,v3(bx,cy,z),v3(ax,cy,z),v3(ax,cy,oz),v3(bx,cy,oz),0,0,1,1,corn,corn,corn,corn);
                bk_quad(&roofb,v3(bx,cy-(0.10f+0.025f*segmentVariant),oz),v3(ax,cy-(0.10f+0.025f*segmentVariant),oz),v3(ax,cy-(0.18f+0.025f*segmentVariant),oz),v3(bx,cy-(0.18f+0.025f*segmentVariant),oz),0,0,1,1,shade,shade,shade,shade);
              }
            }
          } }
        for(int side=0;side<2;side++){ int nx=side?e+1:tx-1; int px=side?e+1:tx; for(int ty2=ty;ty2<=ty;ty2++){ if(tile_building(nx,ty2)&&building_h(nx,ty2)>=H-0.1f) continue; float x=px*TS; float len=TS/4.8f; float sh=side?0.5f:0.95f; uint32_t c=shc((const uint8_t[]){255,255,255},sh*facadeTone,tr,tg,tb);
            for(int f=0;f<floors;f++){ float y0=baseY+f*fh,y1=baseY+(f+1)*fh; Bk*b=&facb[facadeStyle][f==0];
              if(side) bk_quad(b,v3(x,y0,z0),v3(x,y0,z1),v3(x,y1,z1),v3(x,y1,z0),0,0,len,1,c,c,c,c); else bk_quad(b,v3(x,y0,z1),v3(x,y0,z0),v3(x,y1,z0),v3(x,y1,z1),0,0,len,1,c,c,c,c); } } }
        /* ground beneath building (so no gaps) */
        tx=e+1; continue; }
      /* ground run */
      int g=MAP_GROUND(tx,ty); int cl=gclass(g); float gy=smooth_tile_base((tx+0.5f)*TS,(ty+0.5f)*TS); int e=tx;
      float x0=tx*TS,x1=(tx+1)*TS,z0=ty*TS,z1=(ty+1)*TS; float rep=cl==3?0.25f:0.5f; float uo=cl==3?tm*0.03f:0;
      /* Grass textures already contain restrained natural variation. A per-tile
       * blue-biased vertex tint made large open fields look like a cyan checkerboard. */
      uint32_t c=gcol;
      float y00=ground_y(x0,z0), y10=ground_y(x1,z0), y11=ground_y(x1,z1), y01=ground_y(x0,z1);
      if(cl==0){
        /* The road raster already identifies asphalt cells. Filling each cell
         * with the asphalt base prevents the concrete underlay from showing
         * through as broad tan islands where the center-sampled contour is
         * narrower than a raster cell. Sidewalk and curb tiles remain separate. */
        bk_quad(&gb[0],v3(x0,y01,z1),v3(x1,y11,z1),v3(x1,y10,z0),v3(x0,y00,z0),
                tx*rep+uo,ty*rep,(tx+1)*rep+uo,(ty+1)*rep,
                c,c,c,c);
      } else {
        bk_quad(&gb[cl],v3(x0,y01,z1),v3(x1,y11,z1),v3(x1,y10,z0),v3(x0,y00,z0),tx*rep+uo,ty*rep,(tx+1)*rep+uo,(ty+1)*rep,c,c,c,c);
        /* Road centerlines are rasterized at tile centers. At diagonal joins,
         * bilinear coverage can extend the asphalt contour into a neighboring
         * grass/sidewalk tile. Draw that fractional edge in a late overlay
         * batch so the underlying ground batch cannot paint over the seam. */
        if(cl!=3 && cl!=5 && cl!=4)
          road_patch(&road_overlay,x0,x1,z0,z1,tx*rep+uo,(tx+1)*rep+uo,
                     ty*rep,(ty+1)*rep,C3(255*tr,255*tg,255*tb),C3(154*tr,153*tg,151*tb));
      }
      /* Round exposed outside corners of asphalt runs.  A six-segment
       * concrete return is cheap on PSP and removes the square pixel-step
       * silhouette where a street turns into a sidewalk or plaza. */
      if(cl==0){
        uint32_t sc=C3(178*tr,176*tg,170*tb);
        /* A narrow, continuous curb fillet softens the hard asphalt-to-
         * sidewalk seam along straight edges as well as rounded corners. */
        const float cw=0.24f;
        uint32_t cc=C3(172*tr,170*tg,164*tb);
        if(tile_walk(tx,ty-1)) bk_quad(&curb,v3(x0,ground_y(x0,z0)+0.028f,z0),v3(x1,ground_y(x1,z0)+0.028f,z0),v3(x1,ground_y(x1,z0+cw)+0.012f,z0+cw),v3(x0,ground_y(x0,z0+cw)+0.012f,z0+cw),x0*0.5f,z0*0.5f,x1*0.5f,(z0+cw)*0.5f,cc,cc,cc,cc);
        if(tile_walk(tx,ty+1)) bk_quad(&curb,v3(x1,ground_y(x1,z1)+0.028f,z1),v3(x0,ground_y(x0,z1)+0.028f,z1),v3(x0,ground_y(x0,z1-cw)+0.012f,z1-cw),v3(x1,ground_y(x1,z1-cw)+0.012f,z1-cw),x1*0.5f,z1*0.5f,x0*0.5f,(z1-cw)*0.5f,cc,cc,cc,cc);
        if(tile_walk(tx-1,ty)) bk_quad(&curb,v3(x0,ground_y(x0,z1)+0.028f,z1),v3(x0,ground_y(x0,z0)+0.028f,z0),v3(x0+cw,ground_y(x0+cw,z0)+0.012f,z0),v3(x0+cw,ground_y(x0+cw,z1)+0.012f,z1),x0*0.5f,z1*0.5f,(x0+cw)*0.5f,z0*0.5f,cc,cc,cc,cc);
        if(tile_walk(tx+1,ty)) bk_quad(&curb,v3(x1,ground_y(x1,z0)+0.028f,z0),v3(x1,ground_y(x1,z1)+0.028f,z1),v3(x1-cw,ground_y(x1-cw,z1)+0.012f,z1),v3(x1-cw,ground_y(x1-cw,z0)+0.012f,z0),x1*0.5f,z0*0.5f,(x1-cw)*0.5f,z1*0.5f,cc,cc,cc,cc);
      }
      /* curbs & banks: neighbours lower */
      for(int k=tx;k<=e;k++){ float ax=k*TS,bx=(k+1)*TS;
        float ny=tile_gy(k,ty-1); if(gy-ny>0.01f){ uint32_t cc=cl==3?gcol:C3(215*tr,213*tg,208*tb); bk_quad(&curb,v3(ax,ny,z0),v3(bx,ny,z0),v3(bx,gy,z0),v3(ax,gy,z0),0,0,1,1,cc,cc,cc,cc); }
        ny=tile_gy(k,ty+1); if(gy-ny>0.01f&&MAP_HT(k,ty+1)==0){ uint32_t cc=C3(190*tr,188*tg,184*tb); bk_quad(&curb,v3(bx,ny,z1),v3(ax,ny,z1),v3(ax,gy,z1),v3(bx,gy,z1),0,0,1,1,cc,cc,cc,cc); } }
      float nw=tile_gy(tx-1,ty); if(gy-nw>0.01f){ uint32_t cc=C3(200*tr,198*tg,194*tb); bk_quad(&curb,v3(x0,nw,z1),v3(x0,nw,z0),v3(x0,gy,z0),v3(x0,gy,z1),0,0,1,1,cc,cc,cc,cc); }
      float ne=tile_gy(e+1,ty); if(gy-ne>0.01f){ uint32_t cc=C3(180*tr,178*tg,174*tb); bk_quad(&curb,v3(x1,ne,z0),v3(x1,ne,z1),v3(x1,gy,z1),v3(x1,gy,z0),0,0,1,1,cc,cc,cc,cc); }
      /* markings */
      for(int k=tx;k<=e;k++){ if(cl!=0) break; float ax=k*TS,bx=(k+1)*TS; int mk=midmark[ty][k]; uint32_t y=RGBA(238,196,40,255),w=RGBA(232,230,222,255);
        if((mk&1)&&((ty%2)==0)){ float cx2=ax+TS*0.5f-((mk&4)?TS*0.5f:0); bk_quad(&decal_y,v3(cx2-0.07f,ground_y(cx2-0.07f,z1)+0.025f,z1),v3(cx2+0.07f,ground_y(cx2+0.07f,z1)+0.025f,z1),v3(cx2+0.07f,ground_y(cx2+0.07f,z0)+0.025f,z0),v3(cx2-0.07f,ground_y(cx2-0.07f,z0)+0.025f,z0),0,0,1,1,y,y,y,y); }
        if((mk&2)&&((k%2)==0)){ float cz2=z0+TS*0.5f-((mk&8)?TS*0.5f:0); bk_quad(&decal_y,v3(ax,ground_y(ax,cz2+0.07f)+0.025f,cz2+0.07f),v3(bx,ground_y(bx,cz2+0.07f)+0.025f,cz2+0.07f),v3(bx,ground_y(bx,cz2-0.07f)+0.025f,cz2-0.07f),v3(ax,ground_y(ax,cz2-0.07f)+0.025f,cz2-0.07f),0,0,1,1,y,y,y,y); }
        int gg=MAP_GROUND(k,ty); if(gg==T_XWALK_H||gg==T_XWALK_V){ for(int s=0;s<3;s++){ if(gg==T_XWALK_H){ float zz=z0+TS*(0.17f+0.33f*s); bk_quad(&decal_w,v3(ax,ground_y(ax,zz+0.35f)+0.025f,zz+0.35f),v3(bx,ground_y(bx,zz+0.35f)+0.025f,zz+0.35f),v3(bx,ground_y(bx,zz-0.35f)+0.025f,zz-0.35f),v3(ax,ground_y(ax,zz-0.35f)+0.025f,zz-0.35f),0,0,1,1,w,w,w,w);} else { float xx=ax+TS*(0.17f+0.33f*s); bk_quad(&decal_w,v3(xx-0.35f,ground_y(xx-0.35f,z1)+0.025f,z1),v3(xx+0.35f,ground_y(xx+0.35f,z1)+0.025f,z1),v3(xx+0.35f,ground_y(xx+0.35f,z0)+0.025f,z0),v3(xx-0.35f,ground_y(xx-0.35f,z0)+0.025f,z0),0,0,1,1,w,w,w,w);} } } }
      if(cl==5){
        /* Rail raster cells are directionless; infer the local track axis from
         * neighboring rail cells so north/south corridors do not render as
         * east/west strips. Ties are repeated at a PSP-friendly metric interval. */
        for(int k=tx;k<=e;k++){
          int nx=tile_rail(k-1,ty)+tile_rail(k+1,ty);
          int nz=tile_rail(k,ty-1)+tile_rail(k,ty+1);
          int along_x=nx>=nz;
          float ax=k*TS, az=z0;
          uint32_t timber=C3(104*tr,72*tg,48*tb);
          uint32_t steel=C3(154*tr,158*tg,164*tb);
          if(along_x){
            /* Continuous crushed-stone ballast keeps the two rails visually tied
             * together across tile seams. Keep it just above the terrain. */
            uint32_t ballast=C3(112*tr,108*tg,101*tb);
            bk_quad(&rail_b,v3(ax,ground_y(ax,az+2.30f)+0.022f,az+2.30f),
              v3(ax+TS,ground_y(ax+TS,az+2.30f)+0.022f,az+2.30f),
              v3(ax+TS,ground_y(ax+TS,az+0.10f)+0.022f,az+0.10f),
              v3(ax,ground_y(ax,az+0.10f)+0.022f,az+0.10f),0,0,1,1,
              ballast,ballast,ballast,ballast);
            for(float sx=0.34f;sx<TS;sx+=0.78f){
              float x=ax+sx, half=0.12f;
              float za=az+0.24f, zb=az+2.16f;
              bk_quad(&rail_b,v3(x-half,ground_y(x-half,zb)+0.045f,zb),
                v3(x+half,ground_y(x+half,zb)+0.045f,zb),
                v3(x+half,ground_y(x+half,za)+0.045f,za),
                v3(x-half,ground_y(x-half,za)+0.045f,za),0,0,1,1,
                timber,timber,timber,timber);
            }
            float zA=az+0.4825f,zB=az+0.5825f;
            bk_quad(&rail_b,v3(ax,ground_y(ax,zB)+0.105f,zB),v3(ax+TS,ground_y(ax+TS,zB)+0.105f,zB),
              v3(ax+TS,ground_y(ax+TS,zA)+0.105f,zA),v3(ax,ground_y(ax,zA)+0.105f,zA),0,0,1,1,steel,steel,steel,steel);
            zA=az+1.9175f;zB=az+2.0175f;
            bk_quad(&rail_b,v3(ax,ground_y(ax,zB)+0.105f,zB),v3(ax+TS,ground_y(ax+TS,zB)+0.105f,zB),
              v3(ax+TS,ground_y(ax+TS,zA)+0.105f,zA),v3(ax,ground_y(ax,zA)+0.105f,zA),0,0,1,1,steel,steel,steel,steel);
          }else{
            uint32_t ballast=C3(112*tr,108*tg,101*tb);
            bk_quad(&rail_b,v3(ax+2.30f,ground_y(ax+2.30f,az)+0.022f,az),
              v3(ax+0.10f,ground_y(ax+0.10f,az)+0.022f,az),
              v3(ax+0.10f,ground_y(ax+0.10f,az+TS)+0.022f,az+TS),
              v3(ax+2.30f,ground_y(ax+2.30f,az+TS)+0.022f,az+TS),0,0,1,1,
              ballast,ballast,ballast,ballast);
            for(float sz=0.34f;sz<TS;sz+=0.78f){
              float z=az+sz, half=0.12f;
              float xa=ax+0.24f, xb=ax+2.16f;
              bk_quad(&rail_b,v3(xa,ground_y(xa,z-half)+0.045f,z-half),
                v3(xb,ground_y(xb,z-half)+0.045f,z-half),
                v3(xb,ground_y(xb,z+half)+0.045f,z+half),
                v3(xa,ground_y(xa,z+half)+0.045f,z+half),0,0,1,1,
                timber,timber,timber,timber);
            }
            float xA=ax+0.4825f,xB=ax+0.5825f;
            bk_quad(&rail_b,v3(xB,ground_y(xB,az)+0.105f,az),v3(xA,ground_y(xA,az)+0.105f,az),
              v3(xA,ground_y(xA,az+TS)+0.105f,az+TS),v3(xB,ground_y(xB,az+TS)+0.105f,az+TS),0,0,1,1,steel,steel,steel,steel);
            xA=ax+1.9175f;xB=ax+2.0175f;
            bk_quad(&rail_b,v3(xB,ground_y(xB,az)+0.105f,az),v3(xA,ground_y(xA,az)+0.105f,az),
              v3(xA,ground_y(xA,az+TS)+0.105f,az+TS),v3(xB,ground_y(xB,az+TS)+0.105f,az+TS),0,0,1,1,steel,steel,steel,steel);
          }
        }
      }
      tx=e+1; } }
  /* flush */
  gfx_blend(0);
  /* Draw the concrete shoulder underlay before the clipped asphalt patches. */
  if(gb[1].n){ gfx_tex(tex_ground[1]); gfx_tris(gb[1].v,gb[1].n); }
  for(int i=0;i<8;i++) if(i!=1&&gb[i].n){ gfx_tex(tex_ground[i]); gfx_tris(gb[i].v,gb[i].n); }
  /* Fractional road-edge asphalt must sit above grass/walk ground, but below curbs and markings. */
  if(road_overlay.n){ gfx_tex(tex_ground[0]); gfx_tris(road_overlay.v,road_overlay.n); }
  gfx_tex(tex_curb); gfx_tris(curb.v,curb.n);
  gfx_tex(-1); gfx_tris(decal_y.v,decal_y.n); gfx_tris(decal_w.v,decal_w.n); gfx_tris(rail_b.v,rail_b.n);
  gfx_tex(tex_roof); gfx_tris(roofb.v,roofb.n);
  for(int s=0;s<18;s++)for(int g=0;g<2;g++) if(facb[s][g].n){ gfx_tex(tex_fac[s][night][g]); gfx_tris(facb[s][g].v,facb[s][g].n); }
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
