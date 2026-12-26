#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../../runtime/ordered_combo.h"
#include "../../runtime/auto_run.h"
int main(void){
 bool rest=false;
 assert(auto_run_stamina(&rest,900,900)&&!rest);
 assert(auto_run_stamina(&rest,150.01f,900)&&!rest);
 assert(!auto_run_stamina(&rest,150,900)&&rest);
 assert(!auto_run_stamina(&rest,480,900)&&rest);
 assert(!auto_run_stamina(&rest,899,900)&&rest);
 assert(auto_run_stamina(&rest,900,900)&&!rest);
 assert(!auto_run_stamina(&rest,NAN,900));
 assert(!auto_run_stamina(&rest,144,600));assert(!auto_run_stamina(&rest,599,600));assert(auto_run_stamina(&rest,600,600));
 assert(auto_run_stamina(&rest,150,150));assert(auto_run_stamina(&rest,150,150));
 char a[128],b[128];
 unsigned r=1u<<7,x=1u<<2,aa=1u;
 ordered_combo_edit("",r,a,sizeof a);assert(!strcmp(a,"R"));
 ordered_combo_edit(a,r|x,b,sizeof b);assert(!strcmp(b,"R+X"));
 ordered_combo_edit(b,r|x|aa,a,sizeof a);assert(!strcmp(a,"R+X+A"));
 assert(ordered_combo_prefix(a,1)==r);assert(ordered_combo_prefix(a,2)==(r|x));assert(ordered_combo_prefix(a,3)==(r|x|aa));
 ordered_combo_edit(a,x|aa,b,sizeof b);assert(!strcmp(b,"X+A"));
 ordered_combo_edit(b,r|x|aa,a,sizeof a);assert(!strcmp(a,"X+A+R"));
 assert(ordered_combo_prefix("r+x+a",3)==(r|x|aa));
 assert(auto_run_sheathed(0,0,1,0)&&auto_run_sheathed(0,0,2,0));
 assert(!auto_run_sheathed(1,0,1,0)&&auto_run_sheathed(2,0,1,0)&&!auto_run_sheathed(0,0,0x10,0)&&!auto_run_sheathed(0,0,0xffff,0));
 assert(!auto_run_sheathed(0x40,0,1,0)&&!auto_run_sheathed(0,1,1,0));
 for(unsigned n=0x114;n<=0x124;n++)assert(!auto_run_sheathed(0,0,1,n));
 for(unsigned n=0x17e;n<=0x181;n++)assert(!auto_run_sheathed(0,0,1,n));
 assert(!auto_run_sheathed(0,0,2,0x30)&&!auto_run_sheathed(0,0,2,0x31));
 assert(!auto_run_sheathed(0,0,1,0x178)&&!auto_run_sheathed(0,0,1,0x179));
 assert(auto_run_enabled(0,0,1)&&auto_run_enabled(1,0,1));
 assert(!auto_run_enabled(0,1,0)&&auto_run_enabled(1,1,0));
 assert(!auto_run_enabled(1,0,0)&&!auto_run_enabled(0,0,0));
 assert(!auto_run_radius(0,160,100));assert(auto_run_radius(0,161,100));
 assert(auto_run_radius(1,146,100));assert(!auto_run_radius(1,145,100));assert(!auto_run_radius(1,999,0));
 puts("PASS: ordered selection/reselection, cumulative input edges, lowercase compatibility; sheathed-state gate and 1.60/1.45 hysteresis");return 0;
}
