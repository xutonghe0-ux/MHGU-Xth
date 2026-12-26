from pathlib import Path
import sys,struct
root=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(root/'tools'),str(root.parent.parent/'bow_xth_work/deps')]
from nso import Nso
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R2
n=Nso(root.parent.parent/'exefs/main')
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x200000,n.size);u.mem_write(0x200000,bytes(n.image))
s=(root/'runtime/hle/hudbar.c').read_text()
assert '(state&0xffffff00u)|(slot&255u)' in s
for state in [0,0x12345678,0xffffffff,0x000132ff,0xabcd0000]:
 for slot in range(50):
  u.reg_write(UC_ARM_REG_R2,state);u.reg_write(UC_ARM_REG_R0,slot)
  u.emu_start(0x4ffb68,0x4ffb6c,count=1)
  assert u.reg_read(UC_ARM_REG_R2)==((state&0xffffff00)|slot)
print('PASS 250 native ARM slot-update cases preserve all other state bytes')
