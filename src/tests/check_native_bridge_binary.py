"""Check the produced game/runtime ABI pair and all 27 generated wrappers."""
from pathlib import Path
import struct, re, json, bisect

ROOT = Path(__file__).resolve().parents[2]

class Elf:
    def __init__(self, path):
        self.data = Path(path).read_bytes()
        assert self.data[:5] == b'\x7fELF\x02'
        off = struct.unpack_from('<Q', self.data, 32)[0]
        size, count = struct.unpack_from('<HH', self.data, 54)
        self.loads = [struct.unpack_from('<IIQQQQQQ', self.data, off+i*size)
                      for i in range(count)]
        off = struct.unpack_from('<Q', self.data, 40)[0]
        size, count = struct.unpack_from('<HH', self.data, 58)
        self.sections = [struct.unpack_from('<IIQQQQIIQQ', self.data, off+i*size)
                         for i in range(count)]
        self.symbols, self.relative = {}, {}
        for section in self.sections:
            if section[1] == 11:
                strings = self.sections[section[6]]
                names = self.data[strings[4]:strings[4]+strings[5]]
                for pos in range(section[4], section[4]+section[5], section[9]):
                    name, info, other, index, value, length = struct.unpack_from('<IBBHQQ', self.data, pos)
                    text = names[name:names.find(b'\0', name)].decode()
                    self.symbols[text] = (index, value, length)
            if section[1] == 4:
                for pos in range(section[4], section[4]+section[5], 24):
                    at, info, addend = struct.unpack_from('<QQq', self.data, pos)
                    if info & 0xffffffff == 1027:
                        self.relative[at] = addend

    def offset(self, address):
        for load in self.loads:
            if load[0] == 1 and load[3] <= address < load[3]+load[5]:
                return address-load[3]+load[2]
        raise ValueError(hex(address))

    def pointer(self, address):
        return self.relative.get(address, struct.unpack_from('<Q', self.data, self.offset(address))[0])

    def u32(self, address):
        return struct.unpack_from('<I', self.data, self.offset(address))[0]

game = Elf(ROOT/'release/fix347-game/libmhgugame.so')
old = Elf(ROOT/'release/fix346-game/libmhgugame.so')
runtime = Elf(ROOT/'src/native/build/fix131-arm64/libmain.so')
for name in ('g_native_bridge_active', 'mhgu_native_entry'):
    assert game.symbols[name][0] == 0, f'{name}: game must import runtime service'
    assert runtime.symbols[name][0] != 0, f'{name}: runtime service must be exported'
assert runtime.symbols['g_native_bridge_active'][2] == 27
assert game.u32(game.symbols['mhgugame_native_bridges'][1]) == 0x0001001b
assert game.u32(game.symbols['mhgugame_draw_gates'][1]) == 1
new_imports = {k for k,v in game.symbols.items() if k and not v[0]} - {k for k,v in old.symbols.items() if k and not v[0]}
assert new_imports == {'g_native_bridge_active', 'mhgu_native_entry'}, new_imports

# mhgugame_tables is ADRP x0; ADD x0,x0,#imm; RET. Decode its
# address rather than relying on stripped local-symbol names or link addresses.
pc = game.symbols['mhgugame_tables'][1]
adrp, add = struct.unpack_from('<II', game.data, game.offset(pc))
instruction, instruction_pc = (add, pc+4) if adrp == 0xd503201f else (adrp, pc)
assert instruction & 0x1f == 0
imm = ((instruction >> 5 & 0x7ffff) << 2) | (instruction >> 29 & 3)
if imm & 0x100000: imm -= 0x200000
if instruction & 0x9f000000 == 0x10000000:
    table = instruction_pc + imm  # linker-relaxed ADR
else:
    assert instruction & 0x9f000000 == 0x90000000 and add & 0xffc003ff == 0x91000000
    table = (pc & ~4095) + (imm << 12) + (add >> 10 & 4095)
addresses, pointers, count_at = game.pointer(table+16), game.pointer(table+32), game.pointer(table+48)
count = game.u32(count_at)
assert count == 72695
address_list = struct.unpack_from('<'+str(count)+'I', game.data, game.offset(addresses))
expected = re.findall(r'NATIVE_BRIDGE\((\d+),\s*(0x[0-9a-f]+)\)',
                      (ROOT/'src/runtime/native_bridge_entries.inc').read_text())
generated = ''.join(p.read_text() for p in (ROOT/'analysis/fix347/build-work').glob('*/gen/main/main_*.c'))
found = re.findall(r'mhgu_native_entry\(c, (\d+), f_([0-9a-f]+)_native_body\)', generated)
assert sorted((int(slot),int(addr,16)) for slot,addr in found) == sorted((int(slot),int(addr,16)) for slot,addr in expected)
result = []
for slot, address in expected:
    address = int(address,16)
    i = bisect.bisect_left(address_list,address)
    assert address_list[i] == address
    native = game.pointer(pointers+8*i)
    assert native != 0
    result.append({'slot':int(slot),'guest':hex(address),'native':hex(native)})
report = {'main_function_count':count,'wrappers':result,'new_imports':sorted(new_imports),'capability':'0x0001001b'}
out = ROOT/'analysis/fix347/binary-check.json'
out.write_text(json.dumps(report,indent=2))
print('PASS: 27 generated native entries, exported runtime services, capability and old draw gates; 72695 main functions retained')
