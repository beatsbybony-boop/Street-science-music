/* Story chapter 4, "First night out" (included by game.c): script lines 401-407.  Lorraine signs Bony in, Slade
 * comes over, then the night's heat and feature.  Finishing the feature in any place closes the chapter. */
static const Radio RAD_IN[]={
  {"LORRAINE","Forty-two. Huh. Sign here. And here. That one says if you die, it's not our fuckin' problem."},
  {"SLADE","You must be Bill's boy. I was very fond of your father."},
  {"BONY","You got a real fucked up way of showing it."},
  {"SLADE","Racing is such a dangerous hobby. Things just happen in turn three."},
  {"SLADE","Would you like some sanitizer? No? All right."} };
static const Radio RAD_FEAT[]={
  {"DUTCH","Don't look at that prick. Look at the track. The track never smiled at anybody."},
  {"DUTCH","Keep it low in the corners and don't be a goddamn hero till lap ten."} };
static int ch4_heard, ch4_feat;   /* a retry goes straight to racing */
static int ch4_ready(void){ return !freeroam&&story_done==3&&!ms.act; }
static void ch4_start(void){
  int cash=G.cash; if(G.cash<OV_FEE) G.cash=OV_FEE; job_start(MT_OVAL); G.cash=cash;   /* Dutch covers the entry */
  if(!ms.act) return; ms.story=4; ch4_feat=0; msg_t=0; rad=NULL; if(!ch4_heard) radio(RAD_IN,5); say_lines("CHAPTER 4: FIRST NIGHT OUT",NULL,NULL); }
/* holds the field on the grid while somebody is still talking */
static int ch4_talking(float dt){
  if(ms.stage==2&&!ch4_feat){ ch4_feat=1; if(!ch4_heard){ radio(RAD_FEAT,2); ch4_heard=1; } }
  if(!rad||rad_i>=rad_n) return 0;
  rad_t+=dt; if(rad_t>radio_len(&rad[rad_i])){ rad_i++; rad_t=0; } return 1; }
static void ch4_done(void){
  rad=NULL; story_done=4; FILE*f=fopen("scene1.dat","wb"); if(f){ fputc(4,f); fclose(f); } say_lines("CHAPTER 4 DONE: FIRST NIGHT OUT","SLADE KNOWS YOUR NUMBER NOW.",NULL); }
