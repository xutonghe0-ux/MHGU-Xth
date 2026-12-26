from pathlib import Path
import re,os,subprocess
root=Path(__file__).resolve().parents[1]
out=root.parent/'build/net555';out.mkdir(exist_ok=True)
rt=root/'runtime'
h=(rt/'config.h').read_text('utf8')
defs=re.search(r'#define TOUCH_SHOW_DEFAULT \{(.*?)\}',h)[1]
assert [int(x) for x in defs.split(',')][-3:]==[1,1,0]
assert '1,1,1,0};' in (rt/'touch.cpp').read_text('utf8')
n=rt/'net'
s=(n/'r_ldn.c').read_text('utf8')
m=(n/'modlist.c').read_text('utf8')
src=(root.parents[1]/'recomp0.23.5/MHGURecomp-0.23.5/runtime/net')
for file in ['ldn.c','vsock.c']:
 def imports(f):return set(re.findall(r'HLE_FUNC\("([^"]+)"',f.read_text('utf8')))
 assert imports(src/file)==imports(n/('r_'+file))
 assert imports(src/file)<=imports(n/'backend_dispatch.c'),imports(src/file)-imports(n/'backend_dispatch.c')
source=r"""
#include <assert.h>
#include "net/modlist.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int mods_loaded(const char **o,int max){o[0]="TestMod";return 1;}
int cheats_running(char (*n)[96],bool *m,int max){strcpy(n[0],"TestCode");*m=true;return 1;}
"""+m[m.index('#define MODS_ASKED'):]+ '\n'+'\n'.join(l for l in s.splitlines() if l.startswith(('#define CODE_LEN ','#define CODE_ALPHABET ','#define PROTO_MIN ','#define PROTO_VERSION ','static bool link_version_ok(')))+'\n'+s[s.index('bool ldn_code_normalize('):s.index('static void code_shown(')]+r"""
int main(void){
 char code[12];assert(ldn_code_normalize("abcd-efgh",code)&&!strcmp(code,"ABCDEFGH"));
 assert(!ldn_code_normalize("abc",code));
 assert(link_version_ok(5)&&link_version_ok(4)&&link_version_ok(3)&&!link_version_ok(2));
 uint8_t buf[MODLIST_MAX];ModListItem items[2];ModListCounts cnt;
 uint32_t len=modlist_build(buf,sizeof buf);
 assert(modlist_parse(buf,len,items,2,&cnt)==2);
 assert(cnt.mods==1&&cnt.cheats==1&&!strcmp(items[0].name,"TestMod")&&!strcmp(items[1].name,"TestCode")&&items[1].master);
 puts("PASS protocol, session code, mod list round trip, exports, defaults");
}
"""
base=Path(__file__).with_name('run_detail541.py').read_text('utf8')
exec(base[base.index("(out/'test.cpp').write_text"):].replace("'/std:c++17','/EHsc'","'/TC','/std:c11'"))
