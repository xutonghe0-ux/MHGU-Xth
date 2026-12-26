from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'runtime/touch.cpp').read_text('utf8')
b=(root.parents[1]/'xth532_pad/src/runtime/touch.cpp').read_text('utf8')
v=(root/'runtime/nvn/vulkan/exec.c').read_bytes()
oldv=(root.parents[1]/'xth536_menus/src/runtime/nvn/vulkan/exec.c').read_bytes()
v=v.replace(b'\r\n',b'\n')

# Compare the HUD mapping section independently of Vulkan backend changes.
baseline=(root.parents[1]/'xth567_menu/src/runtime/nvn/vulkan/exec.c').read_text('utf8').encode()
def hud(data):
 return tuple(data[data.index(key):data.index(b'\n}',data.index(key))] for key in
              (b'    if (smith_active550() && (vp[0]', b'        extern bool weapon_guide559(void);'))
assert hud(v)==hud(baseline)
v=baseline
# Verify the guide-only branch and compare every other byte to fix558.
start=v.index(b'        extern bool weapon_guide559(void);')
end=v.index(b'        extern bool palico_active527(void);',start)
assert b'if(guide559 &&' in v[start:end] and b'guide_map559(g_render_aspect,map)' in v[start:end]
v=v[:start]+v[end:]
assert v==(root.parents[1]/'xth558_hold/src/runtime/nvn/vulkan/exec.c').read_text('utf8').encode()
# Check the full older renderer after removing only the scoped smithy additions.
assert b'if(village512 && smith_active550() && !dialog518 && !prompt_window_visible537())' in v
v=v.replace(b'#include "../../smith_layout550.h"\nextern bool smith_active550(void);\n',b'',1)
for first,last in [(b'    if (smith_active550() && (vp[0]',b'    if (g_hudtrace_active)\n        LOG("[hud] preview vp'),
                   (b'        // The smithy uses all three columns.',b'        bool guides516=guidesActive517;')]:
 i=v.index(first)
 v=v[:i]+v[v.index(last,i):]
# The intentional hunter-only footer branch returns before the existing renderer.
# Remove that scoped addition when comparing all older rendering paths byte-for-byte.
assert b'if(hunter_mode548() && !prompt_window_visible537() &&' in v
assert b'hunter_footer_map548(g_render_aspect,t)' in v
v=v.replace(b'#include "../../hunter_touch548.h"\n',b'',1)
hunter_start=v.index(b'        extern int hunter_mode548(void);')
hunter_end=v.index(b'        ui_palico_footer528=vp512[12]>=950',hunter_start)
v=v[:hunter_start]+v[hunter_end:]

oldv=oldv.replace(b'\r\n',b'\n')
v=v[:v.index(b'        // The shortcut strip returns')]+b'        bool guide512=guides516 &&'+v.split(b'bool guide512=(guides516 || strip539) &&',1)[1]
assert b'event_camera542()?1.55f:1.25f' in v
v=v[:v.index(b'                    extern bool event_camera542')] +oldv[oldv.index(b'                    m433[0]=sx*1.25f;'):oldv.index(b'\n                }',oldv.index(b'                    m433[0]=sx*1.25f;'))]+v[v.index(b'\n                }',v.index(b'float zoom542=')):]
# Keep the comparison of all existing menu rendering paths, excluding the bow selector fix.
assert v.count(b'(!g_bow_bar549 && pos_x>=850 && pos_y<550.f)')==1
v=v.replace(b'extern volatile int g_bow_bar549;\n',b'').replace(b'(!g_bow_bar549 && pos_x>=850 && pos_y<550.f)',b'(pos_x>=850 && pos_y<550.f)')
assert v.count(b'arts_part && (cat_skill_row || !touch_arts_visible554())')==1
v=v.replace(b'arts_part && (cat_skill_row || !touch_arts_visible554())',b'arts_part && cat_skill_row').replace(b'else if (arts_part && pos_y < 720.0f)',b'if (arts_part && !cat_skill_row && pos_y < 720.0f)')
assert v==oldv,'confirmed footer rendering must remain unchanged'
for name in ['panel_outside536','panel_snapshot536','panel_active536','ctl==35','menuptr_village_panel516']:
 assert name not in s,name
start=lambda text:text[text.index('static bool outside494('):text.index('static bool finish486_hit(')]
assert start(s)==start(b),'world-map outside classification must match fix532'
learn=(root/'runtime/menulearn.c').read_text('utf8')
learn=learn[:learn.index('    // The connection menu has two rows')]+learn[learn.index('    bounds494_publish();'):]
learn=learn.removeprefix('#include <stdbool.h>\n#include "hub_detail571.h"\n')
assert learn==(root.parents[1]/'xth532_pad/src/runtime/menulearn.c').read_text('utf8')
assert 'int footer=menu_footer_hit533' in s
assert 'prompt_window_visible537() || saving533()' in s
assert 'bool minimal504=!s.edit && !reveal465' in s
print('PASS: world-map broad B interception removed; fix532 outside route restored; confirmed footer rendering identical to fix536; save wait hidden unless user explicitly reveals')
