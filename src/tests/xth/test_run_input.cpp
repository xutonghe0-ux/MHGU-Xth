#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include "../../runtime/auto_run.h"
enum{BTN_Y,BTN_R,C_STICK};
#define B(b) (1ull<<(b))
struct{float r;}DEFS[3]={{0},{0},{.1f}};
struct Layout{float scale[3]={1,1,1};};
struct State{bool run=false,run_rest=false,stick_on=true,menu=false;float h=1000,kx=100,ky=0,bx=0,by=0,fx=161,fy=0;Layout layout;};
static bool option=true,allowed=true,cat_allowed=true;static int weapon=0;static float current=900,maximum=900;
static uint64_t monotonic=100000000000ull,g_town_ns;
uint64_t plat_now_ns(){return monotonic;}
bool config_live_touch_auto_r(){return option;}
bool weapon_auto_run_allowed(){return allowed;}
bool weapon_prowler_run_allowed(){return cat_allowed;}
bool weapon_auto_run_stamina(bool *rest){return auto_run_stamina(rest,current,maximum);}
uint64_t step(State &s,bool quest,uint64_t *buttons){
 uint64_t touch_b=0;
#include "production-run-input.inc"
 return touch_b;
}
int main(){State s;uint64_t b=0;
 assert(step(s,true,&b)==B(BTN_R)&&s.run);
 current=150;b=0;assert(step(s,true,&b)==0&&s.run_rest&&b==0);
 s.stick_on=false;current=600;b=0;step(s,true,&b);assert(s.run_rest);
 s.stick_on=true;current=899;assert(step(s,true,&b)==0&&s.run_rest);
 current=900;assert(step(s,true,&b)==B(BTN_R)&&!s.run_rest);
 allowed=false;b=0;assert(step(s,true,&b)==0);allowed=true;
 b=B(BTN_Y);assert(step(s,true,&b)==0&&b==B(BTN_Y));
 current=150;b=B(BTN_R);assert(step(s,true,&b)==0&&b==B(BTN_R)); // manual R survives
 option=false;b=0;assert(step(s,true,&b)==0&&!s.run_rest);
 g_town_ns=monotonic;assert(step(s,false,&b)==B(BTN_R)); // town defaults on
 s.menu=true;b=0;assert(step(s,false,&b)==0);s.menu=false;
 monotonic+=401000000;b=0;assert(step(s,false,&b)==0); // loading/title has no live town
 option=true;assert(step(s,false,&b)==0);
 weapon=15;b=0;assert(step(s,true,&b)==B(BTN_R)); // a sheathed Prowler can run
 cat_allowed=false;b=0;assert(step(s,true,&b)==0);
 weapon=0;cat_allowed=true;
 puts("PASS: production touch auto-run block: field/town/default-on, low-to-full latch, release-stick persistence, Valor gate, Y/menu suppression, manual R preserved, stale town rejected");
}
