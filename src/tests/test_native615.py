"""Execute original native charge query and ammo setter, without the game running."""
from pathlib import Path
import sys,struct,hashlib
root=Path(__file__).resolve().parents[1]
workspace=root.parent.parent
sys.path[:0]=[str(root/'tools'),str(workspace/'bow_xth_work/deps')]
from nso import Nso
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_LR
main=workspace/'exefs/main'
assert hashlib.sha256(main.read_bytes()).hexdigest()=='b3935415499549adaf4c0e89822831daa175cfd456a7990791c79be3997645ef'
n=Nso(main);base=0x200000;hunter=0x8000000;stop=0x9000000
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(base,n.size);u.mem_write(base,bytes(n.image));u.mem_map(hunter,0x4000);u.mem_map(stop,0x1000)
for flags in [0,0x100,0xfff8]:
 for level in range(8):
  u.mem_write(hunter+0x2b72,struct.pack('<H',flags|level));u.reg_write(UC_ARM_REG_R0,hunter);u.reg_write(UC_ARM_REG_LR,stop)
  u.emu_start(0x4699b0,stop,count=20);assert u.reg_read(UC_ARM_REG_R0)==level
for shell in range(74):
 u.mem_write(hunter+0x2b70,b'\x55'*32);u.reg_write(UC_ARM_REG_R0,hunter);u.reg_write(UC_ARM_REG_R1,shell);u.reg_write(UC_ARM_REG_LR,stop)
 u.emu_start(0x4ffc1c,stop,count=20)
 assert bytes(u.mem_read(hunter+0x2b70,32))==b'\x55'*8+struct.pack('<I',shell)+b'\x55'*20
print('PASS native615 original ARM charge query 24 cases and ammo selection setter 74 cases')
