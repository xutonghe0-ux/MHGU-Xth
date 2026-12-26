from pathlib import Path
import sys,struct
root=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(root/'tools'),str(root.parent.parent/'bow_xth_work/deps')]
from nso import Nso
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R7
n=Nso(root.parent.parent/'exefs/main')
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x200000,n.size);u.mem_write(0x200000,bytes(n.image));u.mem_map(0x8000000,0x4000)
s=(root/'runtime/hle/hudbar.c').read_text()
select=s[s.index('static void ammo_select620'):s.index('static AmmoSlot617 ammo617')]
assert '0x4fec70u' in select and '0x4ffc1cu' not in select
# Execute the original refresh's capacity commit after the native capacity query.
for capacity in range(32):
 for previous in [0,0x0500,0xffff]:
  u.mem_write(0x8002b80,struct.pack('<IH',0x12345678,previous))
  u.reg_write(UC_ARM_REG_R7,0x8002b80);u.reg_write(UC_ARM_REG_R0,capacity)
  u.emu_start(0x4fed58,0x4fed78,count=8)
  state,cap=struct.unpack('<IH',u.mem_read(0x8002b80,6))
  assert state==0x12345678 and cap==(previous&0xff00)|min(capacity,13)
print('PASS original ARM capacity refresh 96 cases including exhausted-to-stocked transitions')
