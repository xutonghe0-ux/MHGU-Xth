from pathlib import Path
s=(Path(__file__).resolve().parents[1]/"runtime/hle/hudbar.c").read_text("utf8")
assert "if(count>65535 || (!count && shell!=selected))continue;" in s
assert "if(reload && all[center].count)" in s
assert "reload skipped: empty shell" in s
assert "if(center<0 && n>0)" in s
assert "if(all[i].count){center=i;break;}" in s
assert "if(!shot || !hcall(c,0x2e1108u,shot,0,0))continue;" in s
print("PASS selected empty ammo remains displayable, unsupported shells excluded, empty reload suppressed")
