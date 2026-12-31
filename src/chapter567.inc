/* Story chapters 5 "The squeeze", 6 "The tape" and 7 "The big one" with the ending (included by game.c):
 * script lines 501-509, 601-608, 701-707 and 801-807.  Chapters 5 and 6 reuse the job machinery as MT_RACE
 * (the objective is ms.pt[ms.stage]); chapter 7 is a ten-lap feature. */
static const Radio RAD_EGGS[]={
  {"SLADE","Eat your eggs. They're getting cold."},
  {"SLADE","Run second. All season. The debt goes away, and nobody has to be sad."},
  {"BONY","Can I think about it?"}, {"SLADE","Of course. I'll wait."},
  {"MOUSE","Is anybody gonna eat that bacon, or are we all just bein' tense as shit?"},
  {"BONY","I thought about it. Go fuck yourself."},
  {"SLADE","That's a shame. You have such a lovely garage."} };
static const Radio RAD_FIRE[]={{"DUTCH","Fire! Get the goddamn car out! GET IT OUT!"}};
static const Radio RAD_HUNT[]={{"BONY","Those motherfuckers are in the pickup. I'm going after 'em."}};
static const Radio RAD_TAPE[]={
  {"LORRAINE","I've had this a long damn time. I sat on it because I was scared. That's the whole shitty reason."},
  {"BILL","Hey, Dutch, it's me. Pick up if you're there, you cheap bastard."},
  {"BILL","I'm done paying that son of a bitch. Told him tonight. He just smiled and washed his hands."},
  {"BILL","If the kid asks about me, tell him I was fast. Leave the rest of that shit out."},
  {"DUTCH","I never picked up. I was eating a goddamn piece of pie."},
  {"BONY","You didn't know."}, {"DUTCH","I'm gonna go stand outside a while."} };
static const Radio RAD_RUN[]={{"LORRAINE","His people know I took it. Move your asses."}};
static const Radio RAD_BIG[]={
  {"LORRAINE","Feature time. Twenty-five laps. Try not to die, I fuckin' hate the paperwork."},
  {"SLADE","Last chance to be sensible."},
  {"BONY","My dad was done paying you. So am I. Go wash your hands of that."},
  {"SLADE","Turn three is very slippery tonight."} };
static const Radio RAD_WHITE[]={{"DUTCH","White flag! That son of a bitch is gonna try it in three. You know what to do!"},{"BONY","Not this time, motherfucker."}};
static const Radio RAD_END[]={
  {"SLADE","No. No, no, no! FUCK!"}, {"LORRAINE","Racing incident."}, {"DUTCH","Underline that shit."},
  {"MOUSE","So... who the fuck do I work for now? Asking for my insurance."},
  {"LORRAINE","Pie. Everybody. I'm buying. Don't get used to it."}, {"DUTCH","Not coconut."},
  {"BONY","He was fast, Dutch."}, {"DUTCH","Yeah, kid. He was."} };
#define RAD(a) radio(a,(int)(sizeof(a)/sizeof(a[0])))
#define FINAL_LAPS 10
static V3 fire_at; static int fire_on, hunt_hits, hunt_na, hunt_nb, white_said; static float hunt_cd, hunt_t, chase_cd; static const char*tape_to;
static int story_ready(void){ return !freeroam&&!ms.act&&story_done>=4&&story_done<=6; }
static const char*story_prompt(void){ return story_done==4?"CHAPTER 5: THE SQUEEZE - TRIANGLE TO START":story_done==5?"CHAPTER 6: THE TAPE - TRIANGLE TO START":"CHAPTER 7: THE BIG ONE - TRIANGLE TO RACE"; }
static void radio_tick(float dt){ if(rad&&rad_i<rad_n){ rad_t+=dt; if(rad_t>radio_len(&rad[rad_i])){ rad_i++; rad_t=0; } } }
static int radio_done(void){ return !rad||rad_i>=rad_n; }
static void story_save(int ch){ rad=NULL; fire_on=0; story_done=ch; FILE*f=fopen("scene1.dat","wb"); if(f){ fputc(ch,f); fclose(f); } sfx_play(SFX_CASH,1); }
static V3 node_at(int n){ return tilev(node_pos[n][0]/NODE_SUB,node_pos[n][1]/NODE_SUB); }
static int node_near(V3 p){ int best=0; float bd=1e18f; for(int n=0;n<N_NODES;n++){ if(node_link[n][0]<0) continue; V3 q=node_at(n); float d=(q.x-p.x)*(q.x-p.x)+(q.z-p.z)*(q.z-p.z); if(d<bd){ bd=d; best=n; } } return best; }
static void story_start(int ch){
  if(ch==7){ int cash=G.cash; if(G.cash<OV_FEE) G.cash=OV_FEE; job_start(MT_OVAL); G.cash=cash; if(!ms.act) return;
    ms.story=7; ms.stage=2; race_line(4); if(!ms.act) return; white_said=0; msg_t=0; RAD(RAD_BIG); say_lines("CHAPTER 7: THE BIG ONE","TEN LAPS. WIN IT.",NULL); return; }
  memset(&ms,0,sizeof ms); ms.act=1; ms.type=MT_RACE; ms.story=ch; ms.car=-1; ms.n=3; ms.t0=ms.t=600; ms.pt[0]=ms.pt[1]=ms.pt[2]=dutch_pos(); fire_on=0; msg_t=0;
  if(ch==5){ RAD(RAD_EGGS); say_lines("CHAPTER 5: THE SQUEEZE",NULL,NULL); }
  else { RAD(RAD_TAPE); say_lines("CHAPTER 6: THE TAPE",NULL,NULL); } }
/* a car for Bony at the nearest bit of street */
static Car*story_car(int mdl){ int n=node_near(dutch_pos()); V3 q=node_at(n); float yaw=0; if(node_link[n][0]>=0){ V3 d=v3sub(node_at(node_link[n][0]),q); yaw=atan2f(d.x,d.z); }
  Car*c=car_new(CK_LOWRIDER,AI_PARKED,q,yaw,RGBA(122,52,170,255)); if(c){ c->mdl=mdl; c->p.y=ground_y(q.x,q.z); } return c; }
static void fire_update(float dt){
  Car*pc=pl.car>=0?&cars[pl.car]:NULL; V3 me=pc?pc->p:pl.p; heat=0;
  if(ms.stage==0){ if(!radio_done()) return;
    Car*c=story_car(PLAYER_MDL); if(!c){ ms_fail("NO ROOM FOR THE CAR."); return; }
    ms.tgt=(int)(c-cars); fire_at=v3(c->p.x+cosf(c->yaw)*4.0f,c->p.y,c->p.z-sinf(c->yaw)*4.0f); fire_on=1; ms.stage=1; ms.pt[1]=c->p; RAD(RAD_FIRE); shake=0.4f; sfx_play(SFX_EXPLODE,0.7f); return; }
  Car*t=&cars[ms.tgt];
  if(ms.stage==1){ ms.pt[1]=t->p; if(!t->used||t->hp<=0){ ms_fail("THE CAR BURNED. SEE DUTCH."); return; }
    if(v3len(v3sub(t->p,fire_at))<14.0f) t->hp-=2.0f*dt;
    if(pc==t&&v3len(v3sub(me,fire_at))>45.0f){
      /* #42 is safe: he swaps to the lowrider and goes after them */
      t->mdl=MDL_LOW; t->hp=100; int n=node_near(v3(me.x+sinf(t->yaw)*35,me.y,me.z+cosf(t->yaw)*35)); Car*v=car_new(CK_PICKUP,AI_PARKED,node_at(n),t->yaw,RGBA(120,16,20,255)); if(!v){ ms_fail("THEY GOT AWAY."); return; }
      v->p.y=ground_y(v->p.x,v->p.z); ms.tgt=(int)(v-cars); hunt_na=hunt_nb=n; hunt_hits=0; hunt_cd=0; hunt_t=4.0f; ms.stage=2; ms.pt[2]=v->p; RAD(RAD_HUNT); say("#42 IS SAFE - CHASE THE PICKUP"); }
    return; }
  /* the pickup runs the road network, always turning away from you */
  hunt_cd-=dt; hunt_t-=dt; int wreck=!t->used||t->hp<=0||t->ai==AI_WRECK;
  if(!wreck){ t->ai=AI_PARKED; t->v=0; float far_=v3len(v3sub(t->p,me));
    V3 q=node_at(hunt_nb),to=v3sub(q,t->p); float d=hypotf(to.x,to.z), sp=hunt_t>0?7.0f:far_>90?9.0f:14.0f;
    if(d<2.0f){ int best=-1; float bd=-1; for(int k=0;k<6&&node_link[hunt_nb][k]>=0;k++){ int n=node_link[hunt_nb][k]; if(n==hunt_na) continue; float away=v3len(v3sub(node_at(n),me)); if(away>bd){ bd=away; best=n; } }
      if(best<0) best=node_link[hunt_nb][0]>=0?node_link[hunt_nb][0]:hunt_na; hunt_na=hunt_nb; hunt_nb=best; }
    else { float step=fminf(d,sp*dt); t->p.x+=to.x/d*step; t->p.z+=to.z/d*step; t->p.y=surf_y(t->p.x,t->p.z,t->p.y); float want=atan2f(to.x,to.z),turn=want-t->yaw; while(turn>3.14159f)turn-=6.2831853f; while(turn<-3.14159f)turn+=6.2831853f; t->yaw+=turn*fminf(1.0f,dt*8); t->spin+=step*2.8f; }
    if(pc&&far_<4.2f&&hunt_cd<=0){ hunt_cd=1.2f; hunt_hits++; shake=0.3f; sfx_play(SFX_CRASH,0.8f); char b[48]; snprintf(b,48,"HIT %d OF 4",hunt_hits); say(b); }
    ms.pt[2]=t->p;
    if(far_>260){ ms_fail("THEY GOT AWAY. SEE DUTCH."); return; } }
  if(wreck||hunt_hits>=4){ if(t->used){ t->ai=AI_WRECK; t->v=0; t->wreck_t=0; explode(t->p); } heat=0; ms.act=0; story_save(5); say_lines("CHAPTER 5 DONE: THE SQUEEZE","THE GARAGE IS GONE. #42 ISN'T.","SEE DUTCH FOR CHAPTER 6."); } }
static void tape_update(float dt){
  Car*pc=pl.car>=0?&cars[pl.car]:NULL; V3 me=pc?pc->p:pl.p;
  if(ms.stage==0){ if(!radio_done()) return;
    /* across town: whichever job door is furthest from Dutch's (not the speedway) */
    int far_=0; float bd=0; for(int i=0;i<N_DEST;i++){ float d=v3len(v3sub(job_pos(i),dutch_pos())); if(d>bd){ bd=d; far_=i; } }
    tape_to=jplace[far_].name; ms.stage=1; ms.pt[1]=job_pos(far_); if(!pc) story_car(MDL_LOW); chase_cd=4.0f; RAD(RAD_RUN); say("GET THE TAPE ACROSS TOWN"); return; }
  heat=0; chase_cd-=dt;
  if(chase_cd<=0){ chase_cd=10.0f; for(int k=chasers();k<2;k++) spawn_near(me,CK_PICKUP,AI_CHASER,k?RGBA(20,20,24,255):RGBA(120,16,20,255),0); }
  if(v3len(v3sub(me,ms.pt[1]))<14.0f){ for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_CHASER) cars[i].used=0; ms.act=0; story_save(6); say_lines("CHAPTER 6 DONE: THE TAPE","ONE RACE LEFT.","SEE DUTCH FOR CHAPTER 7."); } }
static void story_update(float dt){
  if(ms.story==3){ ch3_update(dt); return; }
  ms.t=ms.t0; radio_tick(dt); if(ms.story==5) fire_update(dt); else tape_update(dt); }
/* chapter 7: called when the chequered flag falls */
static void final_finish(int place){
  season_score(0);
  if(place!=1){ ms_fail("YOU HAVE TO WIN THIS ONE. SEE DUTCH."); return; }
  for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_RACER){ if(cars[i].mdl==MDL_SPRINT+SLADE){ float th=oval_angle(cars[ms.car].p)+0.14f; cars[i].p=oval_point(th,7.0f); cars[i].ai=AI_WRECK; cars[i].v=0; cars[i].wreck_t=0; fire_at=cars[i].p; fire_on=1; explode(cars[i].p); } else cars[i].used=0; }
  heat=0; msg_t=0; ms.stage=3; RAD(RAD_END); }
static void final_ending(float dt){
  ms.t=ms.t0; cars[ms.car].v*=1.0f-fminf(1.0f,dt*2.0f); radio_tick(dt); heat=0;
  if(radio_done()){ ms.pay=2000; ms_end(1); story_save(7); say_lines("THE END","#42 WINS IT FOR BILL.","THE TOWN IS YOURS."); } }
/* flames, drawn with the other glows */
static void story_draw(float tm){
  if(!fire_on||!ms.act) return;
  gfx_blend(1);
  for(int i=0;i<14;i++){ float a=i*2.4f, rise=fmodf(tm*1.6f+i*0.29f,1.0f), r=(i%4)*0.55f;
    glow_quad(v3(fire_at.x+cosf(a)*r,fire_at.y+0.3f+rise*3.2f,fire_at.z+sinf(a)*r),2.3f-rise*1.5f,rise<0.5f?RGBA(255,190,50,220):RGBA(235,80,20,170)); }
  gfx_blend(0); }
