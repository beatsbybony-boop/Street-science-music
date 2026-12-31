/* Story chapter 3, "The car" (included by game.c): script lines 301-307.  Take the gold sedan at Mitchell Field,
 * shake Slade's boys, and get it back to Dutch's garages. */
typedef struct { const char*who,*text; } Radio;
static const Radio RAD_OUT[]={
  {"DUTCH","Coconut cream is not a real goddamn pie. It's pudding wearing a hat."},
  {"BONY","Dutch. We're about to rob a fuckin' drug dealer."},
  {"DUTCH","Borrow. And it's our part that prick's got in the trunk."},
  {"DUTCH","Shoofly. Now that is a pie with some goddamn self-respect."} };
static const Radio RAD_SEE[]={{"BONY","Gold sedan. There that ugly bastard is."}};
static const Radio RAD_GO[]={{"MOUSE","HEY! That ain't your fuckin' car! I had a whole lunch in there!"},
  {"DUTCH","Drive, kid! Drive like you owe some asshole money!"}};
static const Radio*rad; static int rad_n,rad_i; static float rad_t; static int saw_car;
static void radio(const Radio*r,int n){ rad=r; rad_n=n; rad_i=0; rad_t=0; }
static float radio_len(const Radio*r){ return 1.8f+0.055f*strlen(r->text); }
static void radio_hud(void){
  if(!rad||rad_i>=rad_n) return; const Radio*r=&rad[rad_i]; const char*s=r->text; int y=64;
  int lines=0; for(const char*q=s;*q;lines++){ int n=(int)strlen(q); if(n>46){ n=46; while(n>0&&q[n]!=' ') n--; if(!n) n=46; } q+=n; while(*q==' ') q++; } draw_rect(SCR_W/2-160,y-3,320,15+lines*12,RGBA(8,10,18,200));
  draw_text(SCR_W/2-154,y,r->who,r->who[0]=='B'?RGBA(120,190,255,255):r->who[0]=='M'?RGBA(255,110,90,255):r->who[0]=='S'?RGBA(150,230,120,255):r->who[0]=='L'?RGBA(230,150,230,255):RGBA(255,190,90,255),1);
  char ln[60]; y+=12; for(int k=0;k<3&&*s;k++){ int n=(int)strlen(s); if(n>46){ n=46; while(n>0&&s[n]!=' ') n--; if(!n) n=46; } memcpy(ln,s,n); ln[n]=0; draw_text(SCR_W/2-154,y,ln,RGBA(255,255,255,255),1); y+=12; s+=n; while(*s==' ') s++; } }
static int chasers(void){ int n=0; for(int i=0;i<N_CARS;i++) if(cars[i].used&&cars[i].ai==AI_CHASER) n++; return n; }
static int ch3_ready(void){ return !freeroam&&story_done==2&&!ms.act; }
static void ch3_start(void){
  memset(&ms,0,sizeof ms); ms.act=1; ms.type=MT_CAR; ms.story=3; ms.car=-1; ms.n=2; ms.pt[0]=ms_spot(2); ms.pt[1]=dutch_pos(); ms.t0=ms.t=600;
  Car*c=car_new(CK_SEDAN,AI_PARKED,tilev(spot_pos[2][0]+0.5f,spot_pos[2][1]+0.5f),0,RGBA(230,190,40,255)); if(!c){ ms.act=0; say("NO ROOM FOR THE CAR."); return; }
  c->mdl=MDL_GOLD; ms.tgt=(int)(c-cars); saw_car=0; msg_t=0; say_lines("CHAPTER 3: THE CAR","THE GOLD SEDAN AT MITCHELL FIELD.",NULL); radio(RAD_OUT,4); }
static void ch3_update(float dt){
  ms.t=ms.t0;   /* no clock on the story */
  if(rad&&rad_i<rad_n){ rad_t+=dt; if(rad_t>radio_len(&rad[rad_i])){ rad_i++; rad_t=0; } }
  Car*t=&cars[ms.tgt]; Car*pc=pl.car>=0?&cars[pl.car]:NULL; V3 me=pc?pc->p:pl.p;
  if(!t->used||t->hp<=0){ ms_fail("THE SEDAN IS WRECKED. SEE DUTCH."); return; }
  if(ms.stage==0){
    if(!saw_car&&v3len(v3sub(me,t->p))<30){ saw_car=1; radio(RAD_SEE,1); }
    if(pc==t){ ms.stage=1; radio(RAD_GO,2); shake=0.2f; for(int k=0;k<2;k++) spawn_near(me,CK_PICKUP,AI_CHASER,k?RGBA(20,20,24,255):RGBA(120,16,20,255),0); } }
  else {
    if(pc!=t&&pl.car<0&&v3len(v3sub(pl.p,t->p))>60){ ms_fail("YOU LOST THE SEDAN. SEE DUTCH."); return; }
    if(pc==t&&v3len(v3sub(me,ms.pt[1]))<16.0f){
      if(chasers()){ static float told; told-=dt; if(told<=0){ told=4; say("NOT WITH THEM ON YOU - SHAKE THEM"); } }
      else { ms.act=0; rad=NULL; story_done=3; FILE*f=fopen("scene1.dat","wb"); if(f){ fputc(3,f); fclose(f); } sfx_play(SFX_CASH,1); say_lines("CHAPTER 3 DONE: THE CAR","DUTCH HAS THE LAST PIECE FOR #42.","SEE HIM AGAIN FOR CHAPTER 4."); } } } }
