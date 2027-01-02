#include "world.h"
#include "game.h"
#include "gfx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
void host_save_ppm(const char*);
static float marked_x, marked_z;
static int have_marked_position;
/* usage: game_host script  — script lines: "run N lx ly buttons", "shot file", "tp x y yaw", "car", "time h", "trade" */
void game_debug_lineup(int,int,int);
int main(int argc,char**argv){
  gfx_init(); game_init(); FILE*f=fopen(argv[1],"r"); char line[256]; unsigned prev=0;
  while(fgets(line,256,f)){ char cmd[32]; if(sscanf(line,"%31s",cmd)<1) continue;
    if(!strcmp(cmd,"run")){ int n; float lx,ly; unsigned b; sscanf(line,"run %d %f %f %u",&n,&lx,&ly,&b); for(int i=0;i<n;i++){ Pad p={lx,ly,b,b&~prev}; prev=b; game_frame(&p,1/30.0f); } }
    else if(!strcmp(cmd,"shot")){ char fn[128]; sscanf(line,"shot %127s",fn); Pad p={0,0,0,0}; game_frame(&p,0.0f); host_save_ppm(fn); }
    else if(!strcmp(cmd,"tp")){ float x,y,yw; sscanf(line,"tp %f %f %f",&x,&y,&yw); game_debug_teleport(x,y,yw); }
    else if(!strcmp(cmd,"car")) game_debug_enter_car();
    else if(!strcmp(cmd,"race")) game_debug_race();
    else if(!strcmp(cmd,"train")){ float b=30,o=14; sscanf(line,"train %f %f",&b,&o); game_debug_train(b,o); }
    else if(!strcmp(cmd,"scene")) game_debug_scene();
    else if(!strcmp(cmd,"ch3")){ extern void game_debug_ch3(int); int s=0; sscanf(line,"ch3 %d",&s); game_debug_ch3(s); }
    else if(!strcmp(cmd,"faronly")){ extern int far_only; far_only^=1; }
    else if(!strcmp(cmd,"low")){ extern int cine_hi; cine_hi=0; }
    else if(!strcmp(cmd,"lineup")){ int f,n,pf; if(sscanf(line,"lineup %d %d %d",&f,&n,&pf)==3) game_debug_lineup(f,n,pf); }
    else if(!strcmp(cmd,"terrain-attitude-audit")){ int n=game_debug_terrain_attitude_audit(); if(n<0){fprintf(stderr,"terrain vehicle-attitude audit FAILED (%d)\n",n);return 9;} }
    else if(!strcmp(cmd,"traffic-audit")){ int n=game_debug_traffic_audit(); if(n<0){fprintf(stderr,"traffic junction audit FAILED\\n");return 4;} fprintf(stderr,"traffic junction audit passed: %d incoming junction approaches checked\\n",n); }
    else if(!strcmp(cmd,"traffic-spawn")){ int n=0;if(sscanf(line,"traffic-spawn %d",&n)!=1||game_debug_traffic_spawn(n)!=n){fprintf(stderr,"traffic spawn FAILED\\n");return 5;}fprintf(stderr,"traffic spawn passed: %d vehicles\\n",n); }
    else if(!strcmp(cmd,"traffic-check")){ int n=game_debug_traffic_check();if(n<0){fprintf(stderr,"traffic simulation FAILED (%d)\\n",n);return 6;}fprintf(stderr,"traffic simulation passed: %d vehicles advanced\\n",n); }
    else if(!strcmp(cmd,"collision-check")){ int n=game_debug_car_collision_test();if(n<0){fprintf(stderr,"vehicle collision FAILED (%d)\\n",n);return 8;} }
    else if(!strcmp(cmd,"carat")){ float x,y,yw; if(sscanf(line,"carat %f %f %f",&x,&y,&yw)!=3){fprintf(stderr,"bad carat command\\n");return 2;} game_debug_host_car_at(x,y,yw); }
    else if(!strcmp(cmd,"time")){ float h; sscanf(line,"time %f",&h); game_debug_set_time(h); }
    else if(!strcmp(cmd,"heat")){ float h; sscanf(line,"heat %f",&h); game_debug_heat(h); }
    else if(!strcmp(cmd,"cop-status")){ float nr; int n=game_debug_cop_status(&nr); fprintf(stderr,"cops=%d nearest=%.1f\n",n,nr); }
    else if(!strcmp(cmd,"ch4")){ extern void game_debug_ch4(int); int s=0; sscanf(line,"ch4 %d",&s); game_debug_ch4(s); }
    else if(!strcmp(cmd,"story")){ extern void game_debug_story(int); int s=0; sscanf(line,"story %d",&s); game_debug_story(s); }
    else if(!strcmp(cmd,"wpn")){ extern void game_debug_wpn(int); int w=1; sscanf(line,"wpn %d",&w); game_debug_wpn(w); }
    else if(!strcmp(cmd,"overhang")){ void world_debug_overhang(void); world_debug_overhang(); }
    else if(!strcmp(cmd,"bridges")){ void world_debug_bridge_test(void); world_debug_bridge_test(); }
    else if(!strcmp(cmd,"jobs")) game_debug_jobs();
    else if(!strcmp(cmd,"jobstep")) game_debug_job_step();
    else if(!strcmp(cmd,"trade")) game_debug_open_trade();
    else if(!strcmp(cmd,"tradeat")){ int s; if(sscanf(line,"tradeat %d",&s)!=1){fprintf(stderr,"bad tradeat command\n");return 2;} game_debug_open_trade_at(s); }
    else if(!strcmp(cmd,"menu")){ game_open_menu(); }
    else if(!strcmp(cmd,"trademsg")){ game_debug_trade_message("NEW DAY","TOWN IS FLOODED WITH WEED. DIRT CHEAP.",NULL); }
    else if(!strcmp(cmd,"mark-position")){ game_debug_get_position(&marked_x,&marked_z); have_marked_position=1; }
    else if(!strcmp(cmd,"expect-moved")){ float minimum,x,z; if(sscanf(line,"expect-moved %f",&minimum)!=1||minimum<0){fprintf(stderr,"bad expect-moved command\\n");return 2;} if(!have_marked_position){fprintf(stderr,"expect-moved called before mark-position\\n");return 2;} game_debug_get_position(&x,&z); float dx=x-marked_x,dz=z-marked_z,dist2=dx*dx+dz*dz; if(dist2<minimum*minimum){fprintf(stderr,"movement assertion failed: displacement=%.3f m minimum=%.3f m\\n",sqrtf(dist2),minimum);return 7;} fprintf(stderr,"movement assertion passed: displacement=%.3f m\\n",sqrtf(dist2)); }
    else if(!strcmp(cmd,"expect")){ float xmin,xmax,zmin,zmax,x,z; if(sscanf(line,"expect %f %f %f %f",&xmin,&xmax,&zmin,&zmax)!=4){fprintf(stderr,"bad expect command\n");return 2;} game_debug_get_position(&x,&z); if(x<xmin||x>xmax||z<zmin||z>zmax){fprintf(stderr,"position assertion failed: x=%.3f z=%.3f expected x=[%.3f,%.3f] z=[%.3f,%.3f]\n",x,z,xmin,xmax,zmin,zmax);return 3;} fprintf(stderr,"position assertion passed: x=%.3f z=%.3f\n",x,z); } }
  fprintf(stderr,"builds %d ",world_builds); fprintf(stderr,"tris %d calls %d heap %d KB\n",gfx_frame_tris,gfx_frame_calls,gfx_heap_kb); return 0; }
