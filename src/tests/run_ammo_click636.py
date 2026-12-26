from pathlib import Path

root = Path(__file__).resolve().parents[1]
source = (root / "runtime/touch.cpp").read_text("utf8")
start = source.index("} else if (ammo_geom(s,z).row.in(x,y)) {")
end = source.index("\n                }\n            }", start)
click = source[start:end]

assert "hudbar_ammo_use620(rows620[row620].id)" in click
bowgun = click.split("} else {", 1)[0]
assert "tap_due(B(BTN_X))" not in bowgun
assert "pulse(s,B(BTN_X),80*MS)" not in bowgun
assert "tap_due(B(BTN_X))" in click.split("} else {", 1)[1]

print("PASS bowgun ammo taps enqueue exactly one select-then-reload request")
