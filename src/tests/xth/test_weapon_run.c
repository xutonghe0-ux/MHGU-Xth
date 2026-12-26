// Test the actual guest-memory resolver and auto-run reader, not a copy.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../../runtime/hle.h"
static unsigned char image[0x2400000],heap[0x40000];
static void *test_guest(uint32_t a) {
 if(a<sizeof image)return image+a;
 assert(a>=0x08000000u && a-0x08000000u<sizeof heap);
 return heap+a-0x08000000u;
}
#undef G2H
#define G2H(a) test_guest((uint32_t)(a))
#include "../../runtime/hle/weapon.c"
bool mousecam_hunter_aiming(uint32_t h){(void)h;return false;}
static const uint32_t h=0x08004000u,gc=0x08001000u,sp=0x08002000u;
static void stamina(float cur,float max){memcpy(G2H(h+0x13e0),&cur,4);memcpy(G2H(h+0x13e4),&max,4);}
int main(void){
 ST32(G_GAMECONTROL,gc);ST32(G_SPLAYER,sp);ST32(gc+0x30,0);
 ST32(sp+0x1c,h);ST32(h,VT_HEAVY);ST32(VT_HEAVY+4*VT_DRAWN,FN_DRAWN);
 ST16(h+PL_ACT_ST,1);ST16(h+PL_ACT_NO,0);
 assert(weapon_hunter()==h&&weapon_auto_run_allowed());
 ST8(h+0x114c,1);assert(!weapon_auto_run_allowed());ST8(h+0x114c,0);
 ST8(h+PL_FLAGS,0x40);assert(!weapon_auto_run_allowed());ST8(h+PL_FLAGS,0);
 for(unsigned n=0x114;n<=0x124;n++){ST16(h+PL_ACT_NO,n);assert(!weapon_auto_run_allowed());}
 for(unsigned n=0x17e;n<=0x181;n++){ST16(h+PL_ACT_NO,n);assert(!weapon_auto_run_allowed());}
 ST16(h+PL_ACT_ST,2);ST16(h+PL_ACT_NO,0x30);assert(!weapon_auto_run_allowed());
 ST16(h+PL_ACT_NO,0x31);assert(!weapon_auto_run_allowed());ST16(h+PL_ACT_ST,1);
 ST16(h+PL_ACT_NO,0x178);assert(!weapon_auto_run_allowed());
 ST16(h+PL_ACT_NO,0x179);assert(!weapon_auto_run_allowed());
 ST16(h+PL_ACT_ST,0x10);ST16(h+PL_ACT_NO,0);assert(!weapon_auto_run_allowed());
 ST16(h+PL_ACT_ST,1);assert(weapon_auto_run_allowed());
 bool rest=false;stamina(900,900);assert(weapon_auto_run_stamina(&rest));
 stamina(150,900);assert(!weapon_auto_run_stamina(&rest)&&rest);
 stamina(899,900);assert(!weapon_auto_run_stamina(&rest)&&rest);
 stamina(900,900);assert(weapon_auto_run_stamina(&rest)&&!rest);
 stamina(140,600);assert(!weapon_auto_run_stamina(&rest));
 ST32(sp+0x1c,0);assert(!weapon_auto_run_stamina(&rest)&&rest);
 ST32(sp+0x1c,h);stamina(480,600);assert(!weapon_auto_run_stamina(&rest)&&rest);
 stamina(600,600);assert(weapon_auto_run_stamina(&rest));
 ST32(sp+0x1c,0);assert(!weapon_auto_run_stamina(&rest)&&!rest);
 ST32(sp+0x1c,0x08009000);ST32(0x08009000+LINK_A,h);
 assert(weapon_hunter()==h&&weapon_auto_run_allowed());
 puts("PASS: production weapon.c guest resolver, stable drawn/Valor flags, common followups, weapon states, stamina HUD threshold, full recovery, session reset, indirect player wrapper");
}
