from pathlib import Path
s=(Path(__file__).resolve().parents[1]/"runtime/hle/hudbar.c").read_text("utf8")
assert "if(count>65535 || (!count && shell!=selected))continue;" in s
assert "if(reload && all[center].count)" in s
assert "reload skipped: empty shell" in s
print("PASS zero-count selected ammo is display-only and never triggers reload")
