/* COP STOPPER: TRYONE EDITION - top-down Nintendo DS homebrew (libnds)
 * Top screen: the city (software framebuffer). Bottom screen: text HUD / menus.
 * Controls: D-pad move/steer, A fire, B run/handbrake, X enter/exit car, Y rob store,
 *           L next weapon, R reload, SELECT swap Tryone/Mo, START menu (shop, story). */
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

#define WW 480
#define PP 60
#define SW 256
#define SH 192
#define DT (1.0f/30.0f)
#define PIF 3.14159265f
#define COL(r,g,b) ((u16)(RGB15((r)>>3,(g)>>3,(b)>>3)|BIT(15)))
#define C_ROAD COL(58,51,71)
#define C_SIDE COL(233,205,191)
#define C_SEA COL(43,184,204)
#define C_SAND COL(242,222,170)
#define C_DASH COL(216,184,74)
#define C_PINK COL(255,61,168)
#define C_CYAN COL(39,240,255)
#define C_GREEN COL(34,176,90)
#define C_GREEN2 COL(90,225,125)
#define C_GLASS COL(27,34,56)
#define C_GRAY COL(138,141,147)
#define C_YEL COL(255,226,110)
#define C_RED COL(255,70,70)
#define C_WHITE COL(250,250,250)

static const u16 PAL[7]={COL(255,142,199),COL(111,227,214),COL(255,211,107),COL(182,156,255),COL(255,157,122),COL(122,215,255),COL(247,240,232)};
static const u16 PAL2[7]={COL(191,106,149),COL(83,170,160),COL(191,158,80),COL(136,117,191),COL(191,118,92),COL(92,161,191),COL(185,180,174)};
static const u16 SHIRTS[6]={COL(255,156,207),COL(126,232,216),COL(255,224,138),COL(197,173,255),COL(255,95,120),COL(80,160,255)};
static const u16 SKINS[4]={COL(91,58,41),COL(141,95,66),COL(201,154,118),COL(232,184,148)};
static const u16 CARCOL[6]={COL(255,79,163),COL(39,240,255),COL(245,245,245),COL(255,211,107),COL(122,92,255),COL(255,122,69)};

static u16 *B;          /* back buffer */
static int gox,goy;     /* camera offset */

static float rf(float a,float b){return a+((float)rand()/(float)RAND_MAX)*(b-a);}
static int ri(int n){return rand()%n;}
static float clampf(float v,float a,float b){return v<a?a:(v>b?b:v);}
static float sgnf(float v){return v>0?1.0f:(v<0?-1.0f:0.0f);}

/* ---------- drawing ---------- */
static void rect(int x,int y,int w,int h,u16 c){
  int x1=x+w,y1=y+h;
  if(x<0)x=0;
  if(y<0)y=0;
  if(x1>SW)x1=SW;
  if(y1>SH)y1=SH;
  for(int j=y;j<y1;j++)for(int i=x;i<x1;i++)B[j*SW+i]=c;
}
static void circ(int cx,int cy,int r,u16 c){
  for(int j=-r;j<=r;j++){int d=(int)sqrtf((float)(r*r-j*j));rect(cx-d,cy+j,2*d+1,1,c);}
}
static void outline(int x,int y,int w,int h,u16 c){rect(x,y,w,1,c);rect(x,y+h-1,w,1,c);rect(x,y,1,h,c);rect(x+w-1,y,1,h,c);}

/* ---------- world ---------- */
static int solid(float x,float y){
  int ix=(int)x,iy=(int)y;
  if(ix<0||iy<0)return 1;
  int a=ix%PP,b=iy%PP;
  return a>22&&a<58&&b>22&&b<58;
}
static int hitw(float x,float y,float r){
  if(x<r||y<r||x>WW-r||y>WW-r)return 1;
  return solid(x-r,y-r)||solid(x+r,y-r)||solid(x-r,y+r)||solid(x+r,y+r);
}
static void mvx(float*x,float*y,float dx,float dy,float r){
  if(!hitw(*x+dx,*y,r))*x+=dx;
  if(!hitw(*x,*y+dy,r))*y+=dy;
}
static void roadPos(float*x,float*y){
  int k=ri(8);float o=10+rf(-7,7);
  if(ri(2)){*x=rf(5,WW-5);*y=k*PP+o;}else{*x=k*PP+o;*y=rf(5,WW-5);}
}

/* ---------- entities ---------- */
typedef struct{float x,y,a,fear,cd;int hp,type,alive,dead;u16 c1,c2;}Ent; /* type -1 free,0 ped,1 cop,2 gang,3 boss */
#define ME 80
static Ent en[ME];
typedef struct{float x,y,vx,vy,l;int own,dmg;}Bul;
#define MB 48
static Bul bl[MB];
typedef struct{float x,y,a,sp;int ai,drv,h,d;u16 col;}Car;
#define NC 14
static Car cr[NC];
typedef struct{float x,y;int t;float cd;}Store; /* t: 0 gun,1 jewel,2 mart */
#define NS 7
static Store st[NS];
static const int STDEF[NS][3]={{1,0,0},{3,2,1},{5,1,2},{2,4,1},{6,5,0},{4,6,2},{0,3,2}};
static const char*STN[3]={"GUN STORE","JEWELRY","24/7 MART"};
static const int STH[3]={5,6,3};
static const u16 STC[3]={COL(255,61,90),COL(181,107,255),COL(31,224,176)};

typedef struct{float x,y,a,hp,cd,rel,sw;int w,car,ch,relw,pam,sh,rf;}Pl;
static Pl p;
static int own[5],rk,cash,wanted;
static float heat;
static int rb=-1;static float rbt;
static int robs,lastrob=-1;

enum{S_TITLE,S_PLAY,S_MENU,S_DEAD};
static int state=S_TITLE;

static char msgbuf[64];static float msgt;
static void setmsg(const char*s,float t){strncpy(msgbuf,s,63);msgbuf[63]=0;msgt=t;}

static Ent*newEnt(int type,float x,float y){
  for(int i=0;i<ME;i++)if(en[i].type<0){
    Ent*e=&en[i];memset(e,0,sizeof *e);
    e->type=type;e->x=x;e->y=y;e->alive=1;e->a=rf(0,6.28f);e->cd=rf(0,1.5f);
    if(type==0){e->hp=30;e->c1=SHIRTS[ri(6)];e->c2=SKINS[ri(4)];}
    else if(type==1){e->hp=60;e->c1=COL(125,180,238);e->c2=COL(201,154,118);}
    else if(type==2){e->hp=50;e->c1=COL(125,180,238);e->c2=COL(201,154,118);}
    else{e->hp=250;e->c1=COL(11,26,77);e->c2=COL(201,154,118);}
    return e;
  }
  return NULL;
}

/* ---------- story ---------- */
enum{M_CAR,M_GO,M_ROB,M_BUY,M_HUNT};
typedef struct{const char*n,*d;int t,who,r,np,veh,st,cnt,boss,heat;float time;int pts[4][2];int at[2];const char*say[3];const char*out[2];}Mis;
static const Mis MS[]={
 {.n="Wake-Up Call",.d="Steal a car (X near one)",.t=M_CAR,.who=0,.r=200,
  .say={"Mo: Tryone! Briggs and his crew robbed a pawn shop and pinned it on us.","Tryone: Dirty cops. Of course.","Mo: Steal a car and meet me at the garage."},
  .out={"Tryone: Got wheels. Heading over."}},
 {.n="Garage Meet",.d="Drive to Mo at the garage",.t=M_GO,.np=1,.pts={{370,130}},.veh=1,.who=0,.r=250,
  .out={"Mo: You made it. We need cash and real guns first."}},
 {.n="Cash Grab",.d="Rob a jewelry store (Y)",.t=M_ROB,.st=1,.np=1,.pts={{220,139}},.who=1,.r=500,
  .say={"Mo: Jewelry store downtown. The door is wide open.","Mo: Stay on the ring. We are getting paid."},
  .out={"Mo: Bag is full. Now buy something with real stopping power."}},
 {.n="Arms Dealer",.d="Buy a rifle (START at a gun store)",.t=M_BUY,.np=1,.pts={{100,19}},.who=0,.r=100,
  .say={"Tryone: Gun store on the north side. Time to shop."},
  .out={"Tryone: Now that is a rifle. Briggs won't know what hit him."}},
 {.n="Dirty Cops",.d="Take down 6 crooked cops",.t=M_HUNT,.cnt=6,.at={250,250},.who=0,.r=600,
  .say={"Mo: Six of Briggs's crew are splitting the take downtown.","Tryone: They are not keeping a dime."},
  .out={"Mo: Their evidence lockers are rigged to burn!"}},
 {.n="Evidence Run",.d="Reach all 3 drops in 110s",.t=M_GO,.np=3,.pts={{130,310},{250,430},{430,250}},.time=110,.who=1,.r=500,
  .say={"Mo: My turn. Hit all three drops before it burns!"},
  .out={"Mo: That is enough to put Briggs away.","Tryone: If he lives to stand trial."}},
 {.n="Getaway",.d="Hit 4 checkpoints by car in 90s",.t=M_GO,.np=4,.pts={{250,10},{430,130},{250,310},{10,430}},.veh=1,.time=90,.heat=4,.who=1,.r=800,
  .say={"Mo: Briggs knows. Every cop in town is after us. Drive!"},
  .out={"Mo: Lost them. Briggs is at the rail yard. End it tonight."}},
 {.n="Cop Stopper",.d="Stop Briggs and his 7 men",.t=M_HUNT,.cnt=8,.boss=1,.at={370,370},.who=0,.r=2000,
  .say={"Briggs: Two thieves against the whole force?","Mo: The evidence is with every newsroom in town.","Tryone: Time to stop a cop."},
  .out={"Mo: Briggs is done. We did it, Tryone.","Tryone: Cop stopped. Now enjoy the city."}}
};
#define NMS ((int)(sizeof(MS)/sizeof(MS[0])))
static int story,mi,mp,gk,mr;
static float mt,mw;

static const char*dq[3];static int dqn,dqi;static float dtm;
static void startDlg(const char*const*a,int n){
  dqn=0;dqi=0;
  for(int i=0;i<n;i++)if(a[i])dq[dqn++]=a[i];
  dtm=4.0f;
}

static void setM(void){
  if(mi>=NMS){setmsg("STORY COMPLETE! Cop Stopped!",8);return;}
  const Mis*m=&MS[mi];
  mp=0;gk=0;mr=robs;mt=m->time;mw=0;
  p.ch=m->who;
  if(m->t==M_HUNT)for(int i=0;i<m->cnt;i++)newEnt((m->boss&&i==0)?3:2,m->at[0]+rf(-8,8),m->at[1]+rf(-8,8));
  heat+=(float)m->heat;
  startDlg(m->say,3);
  char b[64];snprintf(b,sizeof b,"Ch.%d %s",mi+1,m->n);setmsg(b,5);
}
static void doneM(void){
  const Mis*m=&MS[mi];
  cash+=m->r;mi++;mw=m->out[0]?7.0f:3.0f;
  startDlg(m->out,2);
  char b[64];snprintf(b,sizeof b,"MISSION PASSED +$%d",m->r);setmsg(b,4);
}
static void setStory(int on){
  story=on;mw=0;
  if(!on){
    for(int i=0;i<ME;i++)if(en[i].type>=2)en[i].type=-1;
    dqn=0;setmsg("Story paused. Free roam.",3);
  }else setM();
}

/* ---------- combat ---------- */
static void dmg(Ent*e,int n){
  e->hp-=n;e->fear=5;
  if(e->hp<=0&&e->alive){
    e->alive=0;e->dead=150;
    if(e->type>=2)gk++;
    else{cash+=(e->type==1)?100:20;heat+=(e->type==1)?2.0f:1.0f;}
  }
}
static void noise(float r){
  for(int i=0;i<ME;i++)if(en[i].type==0&&en[i].alive){
    float dx=en[i].x-p.x,dy=en[i].y-p.y;
    if(dx*dx+dy*dy<r*r)en[i].fear=4;
  }
}
static void shoot(float x,float y,float vx,float vy,float l,int own_,int d){
  for(int i=0;i<MB;i++)if(bl[i].l<=0){bl[i].x=x;bl[i].y=y;bl[i].vx=vx;bl[i].vy=vy;bl[i].l=l;bl[i].own=own_;bl[i].dmg=d;return;}
}
static void fire(void){
  float fx=cosf(p.a),fy=sinf(p.a);
  switch(p.w){
    case 0:
      if(p.rel>0)return;
      if(p.pam<=0){p.rel=1.2f;p.relw=0;return;}
      p.pam--;p.cd=.25f;shoot(p.x+fx*6,p.y+fy*6,fx*260,fy*260,.6f,1,35);noise(90);break;
    case 1:
      p.cd=.45f;p.sw=.2f;noise(30);
      for(int i=0;i<ME;i++){
        Ent*e=&en[i];if(e->type<0||!e->alive)continue;
        float dx=e->x-p.x,dy=e->y-p.y,d=sqrtf(dx*dx+dy*dy);
        if(d<16&&d>0.01f&&(dx*fx+dy*fy)/d>.3f)dmg(e,40);
      }
      break;
    case 2:
      if(p.rel>0)return;
      if(p.sh<=0){p.rel=1.8f;p.relw=2;return;}
      p.sh--;p.cd=.8f;
      for(int k=0;k<7;k++){float a=p.a+rf(-.14f,.14f);shoot(p.x+fx*6,p.y+fy*6,cosf(a)*220,sinf(a)*220,.3f,1,20);}
      noise(110);break;
    default:{
      if(p.rel>0)return;
      if(p.rf<=0){if(rk>0){p.rel=2.2f;p.relw=3;}else p.cd=.5f;return;}
      p.rf--;p.cd=(p.w==3)?.1f:.085f;
      float sp=(p.w==3)?.04f:.025f,a=p.a+rf(-sp,sp);
      shoot(p.x+fx*6,p.y+fy*6,cosf(a)*300,sinf(a)*300,.8f,1,(p.w==3)?30:26);noise(120);
    }
  }
}
static void nextW(void){
  static const int o[5]={1,0,2,3,4};
  int i=0;for(int k=0;k<5;k++)if(o[k]==p.w)i=k;
  for(int n=1;n<=5;n++){int w=o[(i+n)%5];if(w==1||own[w]){p.w=w;return;}}
}
static void doReload(void){
  if(p.rel>0)return;
  if(p.w==0&&own[0]&&p.pam<12){p.rel=1.2f;p.relw=0;}
  else if(p.w==2&&own[2]&&p.sh<6){p.rel=1.8f;p.relw=2;}
  else if(p.w>=3&&p.rf<30&&rk>0){p.rel=2.2f;p.relw=3;}
}

/* ---------- shop / menu ---------- */
static int nearStore(int type){
  for(int i=0;i<NS;i++)if((type<0||st[i].t==type)&&fabsf(p.x-st[i].x)<14&&fabsf(p.y-st[i].y)<14)return i;
  return -1;
}
typedef struct{const char*t;int id;}MI;
static MI mn[12];static int mnn,msel;
static void buildMenu(void){
  mnn=0;
  mn[mnn++]=(MI){"Resume",0};
  mn[mnn++]=(MI){story?"Story mode: ON":"Story mode: OFF",1};
  mn[mnn++]=(MI){p.ch?"Playing as MO":"Playing as TRYONE",2};
  if(nearStore(0)>=0){
    mn[mnn++]=(MI){own[0]?"Pistol (owned)":"Pistol $300",10};
    mn[mnn++]=(MI){own[2]?"Pump Shotgun (owned)":"Pump Shotgun $900",11};
    mn[mnn++]=(MI){own[3]?"AK-47 (owned)":"AK-47 $1800",12};
    mn[mnn++]=(MI){own[4]?"M4 Carbine (owned)":"M4 Carbine $2500",13};
    mn[mnn++]=(MI){"Rifle ammo +60 $200",14};
    mn[mnn++]=(MI){"Pistol/shotgun refill $50",15};
  }
}
static void buy(int id){
  int pr=0;
  switch(id){case 10:pr=300;break;case 11:pr=900;break;case 12:pr=1800;break;case 13:pr=2500;break;case 14:pr=200;break;case 15:pr=50;break;}
  if(cash<pr)return;
  switch(id){
    case 10:if(own[0])return;own[0]=1;p.pam=12;p.w=0;break;
    case 11:if(own[2])return;own[2]=1;p.sh=6;p.w=2;break;
    case 12:if(own[3])return;own[3]=1;p.rf=30;rk+=90;p.w=3;break;
    case 13:if(own[4])return;own[4]=1;p.rf=30;rk+=90;p.w=4;break;
    case 14:if(!(own[3]||own[4]))return;rk+=60;break;
    case 15:if(!(own[0]||own[2]))return;p.pam=12;p.sh=6;break;
  }
  cash-=pr;
}

/* ---------- cars ---------- */
static void drive(Car*c,int drv,int held){
  if(drv){
    float a=(float)((held&KEY_UP)?1:0)-(float)((held&KEY_DOWN)?1:0);
    if(a!=0)c->sp+=a*((a*c->sp<0)?160.0f:90.0f)*DT;
    else c->sp-=sgnf(c->sp)*fminf(fabsf(c->sp),40*DT);
    if(held&KEY_B)c->sp-=sgnf(c->sp)*fminf(fabsf(c->sp),150*DT);
    c->sp=clampf(c->sp,-50,150);
    c->a+=((float)((held&KEY_RIGHT)?1:0)-(float)((held&KEY_LEFT)?1:0))*2.2f*DT*clampf(c->sp/40,-1,1);
  }else c->sp-=sgnf(c->sp)*fminf(fabsf(c->sp),60*DT);
  float nx=c->x+cosf(c->a)*c->sp*DT,ny=c->y+sinf(c->a)*c->sp*DT;
  if(hitw(nx,ny,7)){if(drv&&fabsf(c->sp)>70)p.hp-=fabsf(c->sp)*.08f;c->sp*=-.3f;}
  else{c->x=nx;c->y=ny;}
  for(int i=0;i<NC;i++){Car*o=&cr[i];
    if(o!=c&&o->ai&&fabsf(o->x-c->x)<14&&fabsf(o->y-c->y)<14){if(drv)p.hp-=fabsf(c->sp)*.03f;c->sp*=-.3f;}}
  if(fabsf(c->sp)>40)for(int i=0;i<ME;i++){
    Ent*e=&en[i];if(e->type<0||!e->alive)continue;
    if(fabsf(e->x-c->x)<9&&fabsf(e->y-c->y)<9)dmg(e,60);
  }
}
static void enterExit(void){
  if(p.car>=0){
    Car*c=&cr[p.car];c->drv=0;p.car=-1;
    p.x=c->x+cosf(c->a+PIF/2)*11;p.y=c->y+sinf(c->a+PIF/2)*11;
    if(hitw(p.x,p.y,4)){p.x=c->x;p.y=c->y;}
    return;
  }
  int b=-1;float bd=16*16;
  for(int i=0;i<NC;i++){float dx=cr[i].x-p.x,dy=cr[i].y-p.y,d=dx*dx+dy*dy;if(d<bd){bd=d;b=i;}}
  if(b>=0){Car*c=&cr[b];if(c->ai){c->sp=60;c->ai=0;heat+=1;}c->drv=1;p.car=b;}
}
static void tryRob(void){
  if(p.car>=0||rb>=0)return;
  int s=nearStore(-1);if(s<0)return;
  if(st[s].cd>0){setmsg("Already robbed. Come back later.",2);return;}
  rb=s;rbt=3;heat+=(float)STH[st[s].t];setmsg("ROBBERY! Stay put...",2);
}

/* ---------- game setup ---------- */
static void newLife(void){
  int ch=p.ch;
  memset(&p,0,sizeof p);
  p.ch=ch;p.x=10;p.y=10;p.hp=100;p.car=-1;p.w=1;p.pam=12;p.sh=6;p.rf=30;
  for(int i=0;i<ME;i++)en[i].type=-1;
  memset(bl,0,sizeof bl);
  heat=0;wanted=0;rb=-1;dqn=0;
  for(int i=0;i<30;i++){float x,y;roadPos(&x,&y);newEnt(0,x,y);}
  for(int i=0;i<NC;i++){
    Car*c=&cr[i];memset(c,0,sizeof *c);
    int k=ri(8);c->h=i%2;c->d=ri(2)?1:-1;c->ai=1;c->col=CARCOL[i%6];
    float lane=k*PP+(c->d>0?14:6);
    if(c->h){c->x=rf(0,WW);c->y=lane;c->a=(c->d>0)?0:PIF;}
    else{c->x=lane;c->y=rf(0,WW);c->a=(c->d>0)?PIF/2:-PIF/2;}
  }
  if(story)setM();else mw=0;
}

static int target(float*tx,float*ty){
  if(!story||mi>=NMS||mw>0)return 0;
  const Mis*m=&MS[mi];
  switch(m->t){
    case M_GO:*tx=(float)m->pts[mp][0];*ty=(float)m->pts[mp][1];return 1;
    case M_ROB:case M_BUY:*tx=(float)m->pts[0][0];*ty=(float)m->pts[0][1];return 1;
    case M_HUNT:*tx=(float)m->at[0];*ty=(float)m->at[1];return 1;
  }
  return 0;
}

static void missionUpdate(void){
  if(!story||mi>=NMS)return;
  if(mw>0){mw-=DT;if(mw<=0)setM();return;}
  const Mis*m=&MS[mi];
  switch(m->t){
    case M_CAR:if(p.car>=0){doneM();return;}break;
    case M_GO:{
      float dx=p.x-m->pts[mp][0],dy=p.y-m->pts[mp][1];
      if(dx*dx+dy*dy<14*14&&(!m->veh||p.car>=0)){mp++;if(mp>=m->np){doneM();return;}setmsg("Checkpoint!",1.5f);}
    }break;
    case M_ROB:if(robs>mr&&lastrob==m->st){doneM();return;}break;
    case M_BUY:if(own[3]||own[4]){doneM();return;}break;
    case M_HUNT:if(gk>=m->cnt){doneM();return;}break;
  }
  if(m->time>0){mt-=DT;if(mt<=0){setmsg("MISSION FAILED: time up",4);setM();}}
}

/* ---------- update ---------- */
static void update(int held,int down){
  if(msgt>0)msgt-=DT;
  if(dqn>0&&dqi<dqn){dtm-=DT;if(dtm<=0){dqi++;dtm=4.0f;}}
  if(down&KEY_SELECT){p.ch^=1;}
  if(down&KEY_L)nextW();
  if((down&KEY_R)&&p.car<0)doReload();
  if(down&KEY_X)enterExit();
  if(down&KEY_Y)tryRob();

  float dx=(float)((held&KEY_RIGHT)?1:0)-(float)((held&KEY_LEFT)?1:0);
  float dy=(float)((held&KEY_DOWN)?1:0)-(float)((held&KEY_UP)?1:0);
  if(p.car<0){
    if(dx!=0||dy!=0){
      p.a=atan2f(dy,dx);
      float l=sqrtf(dx*dx+dy*dy),s=((held&KEY_B)?60.0f:38.0f)*DT;
      mvx(&p.x,&p.y,dx/l*s,dy/l*s,4);
    }
    if(p.cd>0)p.cd-=DT;
    if(p.sw>0)p.sw-=DT;
    if(p.rel>0){
      p.rel-=DT;
      if(p.rel<=0){
        p.rel=0;
        if(p.relw==0)p.pam=12;
        else if(p.relw==2)p.sh=6;
        else{int n=30-p.rf;if(n>rk)n=rk;p.rf+=n;rk-=n;}
      }
    }
    if((held&KEY_A)&&p.cd<=0){
      if((down&KEY_A)||p.w==1||p.w>=3)fire();
    }
  }else{
    Car*c=&cr[p.car];
    drive(c,1,held);
    p.x=c->x;p.y=c->y;
  }
  /* robbery */
  for(int i=0;i<NS;i++)if(st[i].cd>0)st[i].cd-=DT;
  if(rb>=0){
    float ddx=p.x-st[rb].x,ddy=p.y-st[rb].y;
    if(p.car>=0||ddx*ddx+ddy*ddy>16*16){rb=-1;setmsg("Robbery cancelled",2);}
    else{
      rbt-=DT;
      if(rbt<=0){
        static const int lo[3]={300,900,150},hi[3]={500,1500,300};
        int t=st[rb].t,v=lo[t]+ri(hi[t]-lo[t]+1);
        cash+=v;st[rb].cd=120;
        if(t==0){p.pam=12;p.sh=6;}
        char b[64];snprintf(b,sizeof b,"ROBBED %s +$%d",STN[t],v);setmsg(b,4);
        robs++;lastrob=t;rb=-1;
      }
    }
  }
  /* peds & cops */
  for(int i=0;i<ME;i++){
    Ent*e=&en[i];if(e->type<0)continue;
    if(!e->alive){if(--e->dead<=0)e->type=-1;continue;}
    float ex=p.x-e->x,ey=p.y-e->y,d2=ex*ex+ey*ey;
    if(e->type==0){
      e->fear-=DT;float s=18;
      if(e->fear>0){e->a=atan2f(-ey,-ex);s=55;}
      else if(ri(40)==0)e->a+=rf(-1.5f,1.5f);
      float ox=e->x,oy=e->y;
      mvx(&e->x,&e->y,cosf(e->a)*s*DT,sinf(e->a)*s*DT,3);
      if(e->x==ox&&e->y==oy)e->a+=rf(1,3);
    }else{
      float d=sqrtf(d2);
      if(e->type>=2&&d>110)continue;
      e->cd-=DT;
      float a=atan2f(ey,ex);e->a=a;
      float spd=(e->type==1)?45.0f:(e->type==2?38.0f:32.0f);
      if(d>35)mvx(&e->x,&e->y,cosf(a)*spd*DT,sinf(a)*spd*DT,4);
      if(d<130&&e->cd<=0){e->cd=1.1f;float q=a+rf(-.12f,.12f);shoot(e->x,e->y,cosf(q)*160,sinf(q)*160,1.0f,0,8);}
    }
  }
  /* respawn peds */
  {int n=0;for(int i=0;i<ME;i++)if(en[i].type==0&&en[i].alive)n++;
   if(n<30&&ri(10)==0){float x,y;roadPos(&x,&y);float ex=x-p.x,ey=y-p.y;if(ex*ex+ey*ey>120*120)newEnt(0,x,y);}}
  /* wanted */
  heat-=.08f*DT;if(heat<0)heat=0;
  {int w=0;if(heat>0){w=(int)ceilf(heat/2);if(w>5)w=5;}wanted=w;}
  if(!wanted){for(int i=0;i<ME;i++)if(en[i].type==1)en[i].type=-1;}
  else{
    int n=0;for(int i=0;i<ME;i++)if(en[i].type==1&&en[i].alive)n++;
    if(n<wanted*2&&ri(40)==0){float x,y;roadPos(&x,&y);float ex=x-p.x,ey=y-p.y;if(ex*ex+ey*ey>100*100)newEnt(1,x,y);}
  }
  /* bullets */
  for(int i=0;i<MB;i++){
    Bul*b=&bl[i];if(b->l<=0)continue;
    b->x+=b->vx*DT;b->y+=b->vy*DT;b->l-=DT;
    if(solid(b->x,b->y)){b->l=0;continue;}
    if(b->own){
      for(int k=0;k<ME;k++){Ent*e=&en[k];if(e->type<0||!e->alive)continue;
        float ex=e->x-b->x,ey=e->y-b->y;
        if(ex*ex+ey*ey<36){dmg(e,b->dmg);b->l=0;break;}}
    }else{
      float ex=p.x-b->x,ey=p.y-b->y;
      if(ex*ex+ey*ey<36){p.hp-=(float)b->dmg;b->l=0;}
    }
  }
  /* traffic */
  for(int i=0;i<NC;i++){
    Car*c=&cr[i];
    if(c->ai){
      float s=60*DT*c->d;
      if(c->h){c->x+=s;if(c->x>WW)c->x=0;if(c->x<0)c->x=WW;}
      else{c->y+=s;if(c->y>WW)c->y=0;if(c->y<0)c->y=WW;}
      if(p.car<0&&fabsf(p.x-c->x)<(c->h?10:6)&&fabsf(p.y-c->y)<(c->h?6:10)){p.hp-=40*DT;mvx(&p.x,&p.y,c->h?c->d*2.0f:0,c->h?0:c->d*2.0f,4);}
    }else if(i!=p.car)drive(c,0,0);
  }
  missionUpdate();
  if(p.hp<=0){p.hp=0;state=S_DEAD;cash/=2;if(p.car>=0){cr[p.car].drv=0;}}
}

/* ---------- drawing ---------- */
static void person(float x,float y,float a,u16 shirt,u16 skin,int wpn,int big){
  int sx=(int)x-gox,sy=(int)y-goy;
  if(sx<-10||sy<-10||sx>SW+10||sy>SH+10)return;
  int r=big?6:4;
  circ(sx,sy,r,shirt);circ(sx,sy,r/2,skin);
  if(wpn>=0){
    u16 c=(wpn==1)?C_WHITE:C_GRAY;
    int tx=sx+(int)(cosf(a)*(r+2)),ty=sy+(int)(sinf(a)*(r+2));
    rect(tx-1,ty-1,2,2,c);
    if(wpn>=3)rect(sx+(int)(cosf(a)*(r+4))-1,sy+(int)(sinf(a)*(r+4))-1,2,2,c);
  }
}
static void carDraw(const Car*c){
  int sx=(int)c->x-gox,sy=(int)c->y-goy;
  if(sx<-12||sy<-12||sx>SW+12||sy>SH+12)return;
  float ca=cosf(c->a),sa=sinf(c->a);
  if(fabsf(ca)>fabsf(sa)){
    rect(sx-8,sy-4,16,8,c->col);rect(sx-3,sy-3,6,6,C_GLASS);
    rect(sx+(ca>0?7:-8),sy-3,1,2,C_YEL);rect(sx+(ca>0?7:-8),sy+1,1,2,C_YEL);
    rect(sx-8,sy-5,16,1,(c->drv?C_PINK:C_CYAN));
  }else{
    rect(sx-4,sy-8,8,16,c->col);rect(sx-3,sy-3,6,6,C_GLASS);
    rect(sx-3,sy+(sa>0?7:-8),2,1,C_YEL);rect(sx+1,sy+(sa>0?7:-8),2,1,C_YEL);
    rect(sx-5,sy-8,1,16,(c->drv?C_PINK:C_CYAN));
  }
}
static void draw(void){
  gox=(int)p.x-SW/2;goy=(int)p.y-SH/2;
  for(int i=0;i<SW*SH;i++)B[i]=C_SEA;
  rect(-30-gox,-30-goy,WW+60,WW+60,C_SAND);
  rect(-gox,-goy,WW,WW,C_ROAD);
  /* road dashes */
  for(int k=0;k<8;k++){
    int yy=k*PP+10-goy,xx=k*PP+10-gox;
    if(yy>=0&&yy<SH)for(int x=((-gox)%8+8)%8;x<SW;x+=8)rect(x,yy,4,1,C_DASH);
    if(xx>=0&&xx<SW)for(int y=((-goy)%8+8)%8;y<SH;y+=8)rect(xx,y,1,4,C_DASH);
  }
  /* blocks */
  for(int i=0;i<8;i++)for(int j=0;j<8;j++){
    int bx=i*PP+20-gox,by=j*PP+20-goy;
    if(bx>SW||by>SH||bx<-40||by<-40)continue;
    int pi=(i*3+j*5)%7;
    rect(bx,by,40,40,C_SIDE);
    rect(bx+2,by+2,36,36,PAL[pi]);
    rect(bx+6,by+6,28,28,PAL2[pi]);
    rect(bx+10+((i*7+j*3)%12),by+10+((i+j*5)%12),6,5,C_GRAY);
    outline(bx+2,by+2,36,36,((i+j)&1)?C_PINK:C_CYAN);
    circ(bx+38,by+38,3,C_GREEN);circ(bx+38,by+38,1,C_GREEN2);
    circ(bx+38,by+2,3,C_GREEN);circ(bx+38,by+2,1,C_GREEN2);
  }
  /* stores */
  for(int i=0;i<NS;i++){
    int sx=(int)st[i].x-gox,sy=(int)st[i].y-goy;
    if(sx<-20||sy<-20||sx>SW+20||sy>SH+20)continue;
    rect(sx-10,sy+1,20,3,STC[st[i].t]);
    if(st[i].cd<=0){circ(sx,sy-2,6,STC[st[i].t]);circ(sx,sy-2,4,C_ROAD);}
  }
  /* dead bodies first */
  for(int i=0;i<ME;i++){Ent*e=&en[i];if(e->type>=0&&!e->alive){
    int sx=(int)e->x-gox,sy=(int)e->y-goy;rect(sx-4,sy-1,8,3,e->c1);rect(sx-5,sy-1,2,3,e->c2);}}
  for(int i=0;i<NC;i++)carDraw(&cr[i]);
  for(int i=0;i<ME;i++){Ent*e=&en[i];if(e->type>=0&&e->alive)person(e->x,e->y,e->a,e->c1,e->c2,(e->type>=1)?0:-1,e->type==3);}
  if(p.car<0){
    u16 shirt=p.ch?COL(255,95,168):COL(31,214,196),skin=p.ch?COL(232,184,148):COL(91,58,41);
    person(p.x,p.y,p.a,shirt,skin,p.w,0);
  }
  for(int i=0;i<MB;i++)if(bl[i].l>0)rect((int)bl[i].x-gox,(int)bl[i].y-goy,2,2,bl[i].own?C_YEL:C_RED);
  /* mission marker */
  float tx,ty;
  if(target(&tx,&ty)){
    float dx=tx-p.x,dy=ty-p.y;
    float ax=fabsf(dx),ay=fabsf(dy);
    int sx,sy;
    if(ax<SW/2-8&&ay<SH/2-8){sx=(int)tx-gox;sy=(int)ty-goy;}
    else{float s1=(SW/2-8)/(ax>0.01f?ax:0.01f),s2=(SH/2-8)/(ay>0.01f?ay:0.01f),s=s1<s2?s1:s2;sx=SW/2+(int)(dx*s);sy=SH/2+(int)(dy*s);}
    circ(sx,sy,5,C_YEL);circ(sx,sy,3,C_RED);
  }
  /* top-screen HUD: health bar and wanted stars */
  rect(4,4,42,6,COL(30,10,50));
  rect(5,5,(int)(p.hp*0.4f),4,p.hp>35?COL(76,196,106):C_RED);
  for(int i=0;i<5;i++)rect(4+i*8,13,6,6,i<wanted?C_YEL:COL(80,50,100));
}

/* ---------- bottom screen text ---------- */
static char lastb[900];
static void hud(void){
  char b[900];int n=0;
  const char*wn[5]={"Pistol","Knife","Shotgun","AK-47","M4"};
  if(state==S_TITLE){
    n=snprintf(b,sizeof b,"\n COP STOPPER\n TRYONE EDITION\n\n Free roam is on. Open the\n START menu for Story mode\n and the gun store shop.\n\n D-pad move   A fire\n B run/brake  X car\n Y rob store  L weapon\n R reload  SELECT swap\n\n  >> Press START <<");
  }else if(state==S_DEAD){
    n=snprintf(b,sizeof b,"\n\n\n    W A S T E D\n\n You lost half your cash.\n\n  Press START to retry");
  }else if(state==S_MENU){
    n=snprintf(b,sizeof b," PAUSED   Cash $%d\n\n",cash);
    for(int i=0;i<mnn&&n<700;i++)n+=snprintf(b+n,sizeof b-n," %c %s\n",i==msel?'>':' ',mn[i].t);
    if(nearStore(0)<0)n+=snprintf(b+n,sizeof b-n,"\n Visit a gun store to buy\n guns (START there).");
    n+=snprintf(b+n,sizeof b-n,"\n\n UP/DOWN + A  START/B back");
  }else{
    char w[40];
    if(p.w==1)snprintf(w,sizeof w,"Knife");
    else if(p.rel>0)snprintf(w,sizeof w,"%s reloading",wn[p.w]);
    else if(p.w==0)snprintf(w,sizeof w,"Pistol %d/12",p.pam);
    else if(p.w==2)snprintf(w,sizeof w,"Shotgun %d/6",p.sh);
    else snprintf(w,sizeof w,"%s %d/%d",wn[p.w],p.rf,rk);
    n=snprintf(b,sizeof b," %s   $%d\n HP %d  Wanted %d\n %s\n",p.ch?"MO":"TRYONE",cash,(int)p.hp,wanted,p.car>=0?"Driving":w);
    if(story&&mi<NMS){
      const Mis*m=&MS[mi];
      n+=snprintf(b+n,sizeof b-n,"\n Ch.%d %s\n %s\n",mi+1,m->n,m->d);
      float tx,ty;
      if(target(&tx,&ty)){float dx=tx-p.x,dy=ty-p.y;n+=snprintf(b+n,sizeof b-n," Dist %dm",(int)sqrtf(dx*dx+dy*dy));}
      if(m->time>0&&mw<=0)n+=snprintf(b+n,sizeof b-n,"  Time %ds",(int)mt);
      if(m->t==M_HUNT)n+=snprintf(b+n,sizeof b-n,"  Kills %d/%d",gk,m->cnt);
      n+=snprintf(b+n,sizeof b-n,"\n");
    }else if(story)n+=snprintf(b+n,sizeof b-n,"\n Story complete!\n");
    else n+=snprintf(b+n,sizeof b-n,"\n Free roam\n");
    if(dqn>0&&dqi<dqn)n+=snprintf(b+n,sizeof b-n,"\n %s\n",dq[dqi]);
    if(msgt>0)n+=snprintf(b+n,sizeof b-n,"\n >> %s\n",msgbuf);
    if(rb>=0)n+=snprintf(b+n,sizeof b-n,"\n Robbing... %ds\n",(int)rbt+1);
    else{
      int ns=nearStore(-1);
      if(p.car>=0)n+=snprintf(b+n,sizeof b-n,"\n X: exit car  B: brake\n");
      else if(ns>=0)n+=snprintf(b+n,sizeof b-n,"\n Y: rob %s%s\n",STN[st[ns].t],st[ns].t==0?"\n START: buy guns":"");
      else{
        int nc=0;for(int i=0;i<NC;i++){float dx=cr[i].x-p.x,dy=cr[i].y-p.y;if(dx*dx+dy*dy<256)nc=1;}
        if(nc)n+=snprintf(b+n,sizeof b-n,"\n X: take car\n");
      }
    }
  }
  (void)n;
  if(strcmp(b,lastb)){strcpy(lastb,b);consoleClear();iprintf("%s",b);}
}

/* ---------- main ---------- */
int main(void){
  videoSetMode(MODE_FB0);
  vramSetBankA(VRAM_A_LCD);
  vramSetBankB(VRAM_B_LCD);
  lcdMainOnTop();
  consoleDemoInit();
  srand((unsigned)time(NULL));
  for(int i=0;i<NS;i++){st[i].x=(float)(STDEF[i][0]*PP+40);st[i].y=(float)(STDEF[i][1]*PP+19);st[i].t=STDEF[i][2];st[i].cd=0;}
  memset(&p,0,sizeof p);
#ifdef HOSTTEST
  story=1;cash=100000;
#endif
  newLife();
  B=VRAM_B;
  lastb[0]=0;
  while(1){
    scanKeys();
    int down=(int)keysDown(),held=(int)keysHeld();
    if(state==S_TITLE){
      if(down&KEY_SELECT)p.ch^=1;
      if(down&KEY_START)state=S_PLAY;
    }else if(state==S_PLAY){
      if(down&KEY_START){buildMenu();msel=0;state=S_MENU;}
      else update(held,down);
    }else if(state==S_MENU){
      if(down&KEY_UP){msel--;if(msel<0)msel=mnn-1;}
      if(down&KEY_DOWN){msel++;if(msel>=mnn)msel=0;}
      if(down&(KEY_START|KEY_B))state=S_PLAY;
      if(down&KEY_A){
        int id=mn[msel].id;
        if(id==0)state=S_PLAY;
        else if(id==1){setStory(!story);buildMenu();}
        else if(id==2){p.ch^=1;buildMenu();}
        else{buy(id);buildMenu();}
        if(msel>=mnn)msel=mnn-1;
      }
    }else{
      if(down&KEY_START){newLife();state=S_PLAY;}
    }
    draw();
    hud();
    swiWaitForVBlank();
    videoSetMode(B==VRAM_A?MODE_FB0:MODE_FB1);
    B=(B==VRAM_A)?VRAM_B:VRAM_A;
    swiWaitForVBlank();
  }
  return 0;
}
