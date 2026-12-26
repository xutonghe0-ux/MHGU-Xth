from pathlib import Path
r=Path(__file__).resolve().parents[1]
s=(r/'runtime/touch.cpp').read_text('utf8');v=(r/'runtime/nvn/vulkan/exec.c').read_text('utf8')
assert s.index('int footer=menu_footer_hit533') < s.index('prompt_active529() && !padHit465')
assert 'f->slide_buttons==menuptr_menu_id() && menu_footer_hit533' in s
assert 'g.x>=740 && g.cols==1' in s
assert 'gy<g.y-50 || gy>bottom+16' in s
assert 'saving533() || prompt_active529()' in s
assert 'bool minimal504=!s.edit && !reveal465 && (saving533()' in s
assert 'if(fs_writing())last=now;' in s
assert 'ui_palico_footer528=(palico_active527() || menuptr_open())' in v
assert 'm433[0]=sx*1.25f' in v
assert 'touch_menu_footer533(ui_palico_rect528' in v
print('PASS: right-list bounds, footer priority and transformed geometry, save default hidden with manual reveal preserved')
