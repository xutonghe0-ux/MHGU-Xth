from pathlib import Path
import os, subprocess

root = Path(__file__).resolve().parents[1]
out = root.parent / 'build/volume616'
out.mkdir(parents=True, exist_ok=True)
t = (root / 'runtime/touch.cpp').read_text('utf8')
a = t.index('extern "C" JNIEXPORT jboolean JNICALL Java_com_mhgu_xth_GameActivity_nativeVolumeEnabled616')
b = t.index('#endif', a)
source = r'''
#include <atomic>
#include <cassert>
#include <cstdio>
#include "config.h"
#define JNIEXPORT
#define JNICALL
#define JNI_FALSE false
#define JNI_TRUE true
using jboolean=bool;using JNIEnv=int;using jclass=int;using jint=int;
std::atomic<unsigned> volumeEvent614[2];std::atomic<bool> volumeReady614;
int actions[2]={SW_OFF556,SW_OFF556};
int config_volume614(int i){return actions[i];}
''' + t[a:b] + r'''
bool mapped(int i){return Java_com_mhgu_xth_GameActivity_nativeVolumeEnabled616(nullptr,0,i);}
bool press(int i,bool down){return Java_com_mhgu_xth_GameActivity_nativeVolume614(nullptr,0,i,down);}
int main(){
 assert(!mapped(-1)&&!mapped(2)&&!press(-1,true)&&!press(2,true));
 for(int i=0;i<2;i++)for(int a=0;a<SW_COUNT556;a++){
   actions[i]=a;volumeEvent614[i]=0;
   bool owns=swipe_allowed569(-1,a)&&a!=SW_OFF556;
   assert(mapped(i)==owns);
   volumeReady614=false;assert(press(i,true)==owns);assert(volumeEvent614[i]==0);
   volumeReady614=true;assert(press(i,true)==owns);
   assert(volumeEvent614[i]==(owns?((unsigned(a)<<2)|3u):0));
   assert(press(i,false));assert(!(volumeEvent614[i]&1));
 }
 puts("PASS volume mapping owns assigned keys in all contexts, Off passes through, native input gates");
}
'''
driver = (root / 'tests/run_detail541.py').read_text('utf8')
exec(driver[driver.index("(out/'test.cpp').write_text"):])

j = (root / 'android/app/src/main/java/com/mhgu/xth/GameActivity.java').read_text('utf8')
method = j[j.index('    @Override public boolean dispatchKeyEvent(KeyEvent event)'):j.index('    @Override\n    public boolean dispatchTouchEvent')]
java = '''
class KeyEvent {
 static final int ACTION_DOWN=0,ACTION_UP=1,ACTION_MULTIPLE=2,KEYCODE_VOLUME_UP=24,KEYCODE_VOLUME_DOWN=25;
 int action,key,repeat;
 KeyEvent(int a,int k,int r){action=a;key=k;repeat=r;}
 int getAction(){return action;}int getKeyCode(){return key;}int getRepeatCount(){return repeat;}
}
class Base {int system=0;public boolean dispatchKeyEvent(KeyEvent e){system++;return false;}}
public class Volume616 extends Base {
 boolean[] volumeHeld614=new boolean[2],enabled=new boolean[2];
 int presses=0,releases=0;boolean ready=true;
 boolean nativeVolumeEnabled616(int i){return enabled[i];}
 boolean nativeVolume614(int i,boolean down){if(!down){releases++;return true;}if(!enabled[i])return false;if(ready)presses++;return true;}
''' + method + '''
 void event(int i,int action,int repeat,boolean consumed){
   int before=system;
   boolean result=dispatchKeyEvent(new KeyEvent(action,i==0?24:25,repeat));
   if(result!=consumed || system-before!=(consumed?0:1))throw new AssertionError("dispatch ownership");
 }
 static void check(boolean ok){if(!ok)throw new AssertionError();}
 public static void main(String[] args){
  for(int i=0;i<2;i++){
   Volume616 v=new Volume616();
   v.event(i,0,0,false);v.event(i,0,1,false);v.event(i,1,0,false);
   v.enabled[i]=true;v.event(i,0,0,true);
   for(int r=1;r<=100;r++)v.event(i,0,r,true);
   check(v.presses==1);v.event(i,1,0,true);check(v.releases==1);
   v.ready=false;v.event(i,0,0,true);v.event(i,0,1,true);v.event(i,1,0,true);check(v.presses==1);
   // Simulate focus-loss release followed by Android's remaining repeats/up.
   v.volumeHeld614[i]=false;v.event(i,0,5,true);v.event(i,1,0,true);v.event(i,2,0,true);
   v.ready=true;v.event(i,0,0,true);check(v.presses==2);
   // A rebind to Off mid-hold still consumes the owned sequence through UP.
   v.enabled[i]=false;v.event(i,0,1,true);v.event(i,1,0,true);
   v.event(i,0,0,false);v.event(i,1,0,false);
  }
  System.out.println("PASS real Java dispatcher, 100 repeats per key, menus, focus loss, Off and mid-hold rebind");
 }
}
'''
(out / 'Volume616.java').write_text(java, encoding='utf8')
jdk = root.parent.parent / 'apk_work/tools/jdk/jdk-17.0.20.1+1/bin'
subprocess.run([str(jdk/'javac.exe'), '-encoding', 'UTF-8', '-d', str(out), str(out/'Volume616.java')], check=True)
subprocess.run([str(jdk/'java.exe'), '-cp', str(out), 'Volume616'], check=True)
