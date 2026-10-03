#!/bin/sh
# MASM regression suite: builds masm and checks every arch/format combination.
# needs: gcc, ld, python3, node (wasm tests only)
set -e
cd "$(dirname "$0")/.."
PASS=0
FAIL=0
ok()   { echo "  ok  - $1"; PASS=$((PASS+1)); }
bad()  { echo "  FAIL- $1"; FAIL=$((FAIL+1)); }

echo "== build =="
gcc main.c -O2 -Wall -Wextra -Wno-unused-parameter -o masm
ok "build (no warnings hidden)"

echo "== x86_64 / elf64 (link + run) =="
./masm -a x86_64 -f elf64 test/test.s -o /tmp/vex_t64.o 2>/dev/null
ld /tmp/vex_t64.o -o /tmp/vex_t64
[ "$(/tmp/vex_t64)" = "Hello, World!" ] && ok "hello world x86_64" || bad "hello world x86_64"

echo "== x86 / elf32 (link + run) =="
./masm -a x86 -f elf32 test/x86.s -o /tmp/vex_t32.o 2>/dev/null
ld -m elf_i386 /tmp/vex_t32.o -o /tmp/vex_t32
[ "$(/tmp/vex_t32)" = "Hello, 32bit!" ] && ok "hello world x86 (i386)" || bad "hello world x86 (i386)"

echo "== arm / elf32 (byte exact + relocs) =="
./masm -a arm -f elf32 test/arm.s -o /tmp/vex_arm.o 2>/dev/null
python3 test/check_obj.py elf /tmp/vex_arm.o 40 1 \
  "04001fe50600000004101fe50700000090010ce00c00a0e12a0050e30100000a04001fe50000000004002de504109de4000000ea0000a0e10ef0a0e1" \
  && ok "arm a32 encodings" || bad "arm a32 encodings"
./masm -a arm -f elf32 test/arm_data.s -o /tmp/vex_armd.o 2>/dev/null
python3 test/check_obj.py elf /tmp/vex_armd.o 40 1 - 4:2 12:2 28:2 \
  && ok "arm literal pool relocs (R_ARM_ABS32)" || bad "arm literal pool relocs"

echo "== arm table extras (shifts, setcc) =="
./masm -a arm -f elf32 test/arm_shift.s -o /tmp/vex_ash.o 2>/dev/null
python3 test/check_obj.py elf /tmp/vex_ash.o 40 1 "1001a0e1a201a0e1e300a0e1e40fa0e1010050e10020a0e30120a0030ef0a0e1" \
  && ok "arm shifts + setcc" || bad "arm shifts + setcc"
./masm -a arm64 -f elf64 test/a64_more.s -o /tmp/vex_am.o 2>/dev/null
python3 test/check_obj.py elf /tmp/vex_am.o 183 2 "804682d20020c09300f0c0932120c09a42fc43931f0001ebe3179f9a2414819ac0035fd6" \
  && ok "arm64 ror/rol(extr) + sbfm + cset + csinc" || bad "arm64 table extras"

echo "== arm64 / elf64 (byte exact + relocs) =="
./masm -a arm64 -f elf64 test/arm64.s -o /tmp/vex_a64.o 2>/dev/null
python3 test/check_obj.py elf /tmp/vex_a64.o 183 2 \
  "c00080d2e10080d2007c019b1fa800f140000054000080d2e00f1ff8e14750f8020000141f2003d5c0035fd6" \
  && ok "arm64 a64 encodings" || bad "arm64 a64 encodings"
./masm -a arm64 -f elf64 test/arm64_data.s -o /tmp/vex_a64d.o 2>/dev/null
python3 test/check_obj.py elf /tmp/vex_a64d.o 183 2 - 0:274:0 4:274:0 12:274:3 \
  && ok "arm64 adr relocs (R_AARCH64_ADR_PREL_LO21)" || bad "arm64 adr relocs"

echo "== riscv rv64gc / rv32gc (byte exact + relocs) =="
./masm -a rv64gc test/rv.s -o /tmp/vex_rv64.o 2>/dev/null
python3 test/check_obj.py elf /tmp/vex_rv64.o 243 2 "13056000930570003305b5026304b50013050000130101ff2330a10083350100130101016f0080001300000067800000" \
  && ok "rv64gc encodings" || bad "rv64gc encodings"
./masm -a rv32gc test/rv.s -o /tmp/vex_rv32.o 2>/dev/null
python3 test/check_obj.py elf /tmp/vex_rv32.o 243 1 "13056000930570003305b5026304b50013050000130101ff2320a10083250100130101016f0080001300000067800000" \
  && ok "rv32gc encodings (sw/lw push)" || bad "rv32gc encodings"
./masm -a rv64gc test/rv_data.s -o /tmp/vex_rvd.o 2>/dev/null
python3 test/check_obj.py elf /tmp/vex_rvd.o 243 2 - 0:26:0 4:27:0 8:26:0 12:27:0 20:26:3 24:27:3 \
  && ok "riscv HI20/LO12_I label addressing" || bad "riscv relocs"

echo "== coff (structure, all archs) =="
./masm -a x86_64 -f coff test/test.s     -o /tmp/vex_c64.obj  2>/dev/null
./masm -a x86    -f coff test/x86.s      -o /tmp/vex_c32.obj  2>/dev/null
./masm -a arm    -f coff test/arm_data.s -o /tmp/vex_carm.obj 2>/dev/null
./masm -a arm64  -f coff test/arm64_data.s -o /tmp/vex_ca64.obj 2>/dev/null
python3 test/check_obj.py coff /tmp/vex_c64.obj  0x8664 1 && ok "coff amd64"  || bad "coff amd64"
python3 test/check_obj.py coff /tmp/vex_c32.obj  0x14c  1 && ok "coff i386"   || bad "coff i386"
python3 test/check_obj.py coff /tmp/vex_carm.obj 0x1c0  3 && ok "coff arm"    || bad "coff arm"
python3 test/check_obj.py coff /tmp/vex_ca64.obj 0xaa64 3 && ok "coff arm64"  || bad "coff arm64"

echo "== wasm32 / wasm64 (validate + execute) =="
if command -v node >/dev/null; then
  ./masm -a wasm32 test/wasm.s -o /tmp/vex_w32.wasm 2>/dev/null
  ./masm -a wasm64 test/wasm.s -o /tmp/vex_w64.wasm 2>/dev/null
  ./masm -a wasm32 test/wasm_loop.s -o /tmp/vex_wl32.wasm 2>/dev/null
  ./masm -a wasm64 test/wasm_loop.s -o /tmp/vex_wl64.wasm 2>/dev/null
  node -e '
const fs=require("fs");
for (const f of ["/tmp/vex_w32.wasm","/tmp/vex_w64.wasm","/tmp/vex_wl32.wasm","/tmp/vex_wl64.wasm"]) {
  const m=new WebAssembly.Module(fs.readFileSync(f));
  new WebAssembly.Instance(m,{}).exports.main();
}
console.log("  ok  - wasm modules validate, branches + loops hold");
' && PASS=$((PASS+1)) || bad "wasm"
else
  echo "  skip- node not found"
fi

echo "== X26A parser (include / ifdef / extern / export) =="
./masm -p X26A -a x86_64 test/x26a.s -o /tmp/vex_xa1.o 2>/dev/null
./masm -p X26A -a x86_64 test/x26a_ext.s -o /tmp/vex_xa2.o 2>/dev/null
ld /tmp/vex_xa1.o /tmp/vex_xa2.o -o /tmp/vex_xa
rc=0; /tmp/vex_xa || rc=$?
[ "$rc" -eq 70 ] && ok "x26a nested include+dedupe+ifdef+extern link" || bad "x26a link"
readelf -s /tmp/vex_xa1.o 2>/dev/null | grep -q "UND plus1" \
  && ok "x26a extern symbol is GLOBAL UND" || bad "x26a extern symbol"
./masm -p X26A -a x86_64 -f coff test/x26a.s -o /tmp/vex_xa1.obj 2>/dev/null
python3 test/check_obj.py coff /tmp/vex_xa1.obj 0x8664 1 13 \
  && ok "x26a coff symbols" || bad "x26a coff symbols"
printf '#frobnicate\n' > /tmp/vex_dir.s
./masm -p X26A /tmp/vex_dir.s -o /tmp/vex_x.o 2>/dev/null && bad "unknown directive not caught" \
  || ok "unknown directive caught"
printf '.globl _start\n' > /tmp/vex_gl.s
./masm -p X26A /tmp/vex_gl.s -o /tmp/vex_x.o 2>/dev/null && bad ".globl not rejected" \
  || ok ".globl rejected in x26a"
printf '#export nothere\n' > /tmp/vex_nx.s
./masm -p X26A /tmp/vex_nx.s -o /tmp/vex_x.o 2>/dev/null && bad "bad export not caught" \
  || ok "export of undefined label caught"

echo "== auto width (keyword yok, arch kendi secer) =="
./masm -a x86_64 test/autowidth.s -o /tmp/vex_aw64.o 2>/dev/null
python3 test/check_obj.py elf /tmp/vex_aw64.o 62 2 "48b80000000001000000c3" \
  && ok "x86_64 auto qword (movabs)" || bad "x86_64 auto width"
./masm -a x86 test/autowidth.s -o /tmp/vex_aw32.o 2>/dev/null
python3 test/check_obj.py elf /tmp/vex_aw32.o 3 1 "b800000000c3" \
  && ok "x86 auto dword" || bad "x86 auto width"

echo "== X26A builtin ARCH_/FORMAT_ defines =="
./masm -p X26A -a x86_64 test/x26a_arch.s -o /tmp/vex_ab64.o 2>/dev/null
ld /tmp/vex_ab64.o -o /tmp/vex_ab64
rc=0; /tmp/vex_ab64 || rc=$?
[ "$rc" -eq 42 ] && ok "ARCH_X86_64 branch taken (exit 42)" || bad "ARCH_X86_64"
./masm -p X26A -a arm64 -f elf64 test/x26a_arch.s -o /tmp/vex_abarm.o 2>/dev/null
python3 test/check_obj.py elf /tmp/vex_abarm.o 183 2 "600580d2c0035fd6" \
  && ok "ARCH_ARM64 branch, ARCH_X86_64 ignored" || bad "ARCH_ARM64"
./masm -p X26A -a x86_64 -f coff test/x26a_arch.s -o /tmp/vex_abac.obj 2>/dev/null
python3 -c "
import struct, sys
b = open('/tmp/vex_abac.obj','rb').read()
rawsz = struct.unpack_from('<I', b, 36)[0]
rawptr = struct.unpack_from('<I', b, 40)[0]
t = b[rawptr:rawptr+rawsz]
want = bytes.fromhex('48bf2a0000000000000048b83c000000000000000f0590')
sys.exit(0 if t == want else 1)
" && ok "FORMAT_COFF branch adds nop, FORMAT_ELF64 does not" || bad "FORMAT_COFF"
echo "== kernel / bootsector ([REAL] 16-bit + swc -> pm + 55AA) =="
./masm test/kernel.s -a x86 -f bin -o /tmp/masm_k16.bin 2>/dev/null
python3 -c "
import sys
b = open('/tmp/masm_k16.bin','rb').read()
ok = (b[:2] == bytes.fromhex('b842') and
      b.find(bytes.fromhex('e80000580e5bc1e30403d8')) > 0 and
      b.find(bytes.fromhex('b8100000008ed88ec0')) > 0 and
      b.find(bytes.fromhex('ba02040000')) > 0 and
      len(b) == 512 and b[510:] == bytes.fromhex('55aa'))
sys.exit(0 if ok else 1)
" && ok "bootsector: 16-bit int10 telemetri + swc real->pm (GDT) + pm32 debugcon + 55AA" || bad "bootsector kernel"

printf '[REAL]\n masmint\n ret\n' > /tmp/masm_arm64real.s
./masm -p X26A -a arm64 /tmp/masm_arm64real.s -o /tmp/masm_x.o 2>/dev/null && bad "masmint arm64 yakalanmadi" \
  || ok "gercek mod komutlari arm64'te reddedilir"
printf '.section .text\n_start:\n swc\n' > /tmp/masm_noswc.s
./masm -p X26A -a x86 /tmp/masm_noswc.s -o /tmp/masm_x.o 2>/dev/null && bad "swc gate yok" \
  || ok "swc [REAL] ister"
printf '[CPU-ENTRY]\n ret\n' > /tmp/masm_noentry.s
./masm -p X26A -a x86 /tmp/masm_noentry.s -o /tmp/masm_x.o 2>/dev/null && bad "cpu-entry gate yok" \
  || ok "[CPU-ENTRY] [REAL] ister"

echo "== dd/dw/db + mutlak adres =="
printf '.section .data\nh:\n dd 0x1BADB002, 3\n dw 0xB002\n db 0x1B, -1\n' > /tmp/masm_dd.s
./masm -a x86 /tmp/masm_dd.s -o /tmp/masm_dd.o 2>/dev/null
python3 test/check_obj.py elf /tmp/masm_dd.o 3 1 - 2>/dev/null || true
python3 -c "
import struct, sys
b = open('/tmp/masm_dd.o','rb').read()
shoff = struct.unpack_from('<I', b, 32)[0]
shs = [struct.unpack_from('<IIIIIIIIII', b, shoff+i*40) for i in range(struct.unpack_from('<H', b, 48)[0])]
st = shs[struct.unpack_from('<H', b, 50)[0]]
strtab = b[st[4]:st[4]+st[5]]
for s in shs:
    nm = strtab[s[0]:strtab.index(b'\0', s[0])].decode()
    if nm == '.data':
        d = b[s[4]:s[4]+s[5]]
        ok = d[:10] == bytes.fromhex('02b0ad1b0300000002b0') and d[10:12] == bytes.fromhex('1bff')
        sys.exit(0 if ok else 1)
sys.exit(1)
" && ok "dd/dw/db little endian dogru" || bad "dd/dw/db"
printf '.section .text\n_start:\n mov r1, 3266\n str word r1, 47104\n load r0, 47106\n ret\n' > /tmp/masm_vga.s
./masm -a x86 /tmp/masm_vga.s -o /tmp/masm_vga.o 2>/dev/null
python3 test/check_obj.py elf /tmp/masm_vga.o 3 1 "bfc20c000066893d00b800008b0502b80000c3" \
  && ok "str/load word + mutlak disp32 (VGA)" || bad "mutlak adres"

echo "== cross-arch kernel (tek kaynak, 3 arch) =="
for a in x86 arm64 rv64gc; do
  ff=$( [ "$a" = x86 ] && echo elf32 || echo elf64 )
  ./masm -p X26A -f $ff -a $a test/kernelx.s -o /tmp/masm_kx_$a.o 2>/dev/null || bad "kernelx $a derlenmedi"
done && ok "kernelx.s x86 + arm64 + rv64gc ayni kaynaktan"
./masm -p X26A -f elf32 -a x86 test/kernelx.s -o /tmp/masm_kx_x86.o 2>/dev/null
objdump -d /tmp/masm_kx_x86.o | grep -c "out" | grep -q "^6$" \
  && ok "x86 kernel: 6x port out (MASM + exit 85)" || bad "x86 kernel out sayisi"
python3 -c "
import struct, sys
b = open('/tmp/masm_kx_arm64.o','rb').read()
shoff = struct.unpack_from('<Q', b, 40)[0]
shs = [struct.unpack_from('<IIQQQQIIQQ', b, shoff+i*64) for i in range(struct.unpack_from('<H', b, 60)[0])]
st = shs[struct.unpack_from('<H', b, 62)[0]]
strtab = b[st[4]:st[4]+st[5]]
text = data = None
for s in shs:
    nm = strtab[s[0]:strtab.index(b'\0', s[0])].decode()
    if nm == '.text': text = b[s[4]:s[4]+s[5]]
    if nm == '.data': data = b[s[4]:s[4]+s[5]]
w = [struct.unpack_from('<I', text, i)[0] for i in range(0, len(text), 4)]
ok = (w[2] == 0xD28009A1 and w[3] == 0xF9000221 and w[5] == 0xF9000221
      and w[6] == 0x14000000 and data == bytes.fromhex('00000009'))
sys.exit(0 if ok else 1)
" && ok "arm64 kernel: PL011 0x09000000 + str x1,[x17] MMIO" || bad "arm64 kernel"
python3 -c "
import struct, sys
b = open('/tmp/masm_kx_rv64gc.o','rb').read()
shoff = struct.unpack_from('<Q', b, 40)[0]
shs = [struct.unpack_from('<IIQQQQIIQQ', b, shoff+i*64) for i in range(struct.unpack_from('<H', b, 60)[0])]
st = shs[struct.unpack_from('<H', b, 62)[0]]
strtab = b[st[4]:st[4]+st[5]]
text = data = None
for s in shs:
    nm = strtab[s[0]:strtab.index(b'\0', s[0])].decode()
    if nm == '.text': text = b[s[4]:s[4]+s[5]]
    if nm == '.data': data = b[s[4]:s[4]+s[5]]
w = [struct.unpack_from('<I', text, i)[0] for i in range(0, len(text), 4)]
ok = (w[3] == 0x04D00593 and w[4] == 0x00B2B023 and w[7] == 0x0000006F
      and data == bytes.fromhex('00000010'))
sys.exit(0 if ok else 1)
" && ok "rv64gc kernel: virt UART 0x10000000 + sd MMIO" || bad "rv64 kernel"
python3 -c "
import struct, sys
for f, machine in (('/tmp/masm_kx_arm64.o', 183), ('/tmp/masm_kx_rv64gc.o', 243)):
    b = open(f,'rb').read()
    m = struct.unpack_from('<H', b, 18)[0]
    if m != machine: sys.exit(1)
sys.exit(0)
" && ok "arm64 + rv64 kernel elf'leri dogru makine tipinde (183/243)" || bad "elf makine"

echo "== ortak ISA genisletme: mul/div r,r + arm64 alu imm =="
printf '.section .text\n#export _start\n_start:\n mov r0, 100\n mov r1, 7\n div r0, r1\n mov r1, r0\n mov r0, 60\n syscall\n' > /tmp/masm_div.s
./masm /tmp/masm_div.s -a x86_64 -o /tmp/masm_div.o 2>/dev/null
ld /tmp/masm_div.o -o /tmp/masm_div
rc=0; /tmp/masm_div || rc=$?
[ "$rc" -eq 14 ] && ok "x86_64 div r0, r1 emulasyonu (100/7=14)" || bad "x86 div rr"
printf '.section .text
_start:
 mov r0, 100
 mov r1, 7
 div r0, r1
 ret
' > /tmp/masm_divw.s
./masm /tmp/masm_divw.s -a wasm32 -o /tmp/masm_dv_w.o 2>/dev/null || bad "div rr wasm32"
for a in arm arm64 rv64gc; do
  ./masm /tmp/masm_div.s -a $a -o /tmp/masm_dv_$a.o 2>/dev/null || bad "div rr $a"
done && ok "div r, r 5 archta tek kaynak (wasm: syscall'siz degisken)"
printf '.section .text\n_start:\n mov r0, 255\n and r0, 240\n xor r1, 42\n or r2, 7\n test r0, 192\n ret\n' > /tmp/masm_ai.s
./masm /tmp/masm_ai.s -a arm64 -o /tmp/masm_ai.o 2>/dev/null \
  && ok "arm64 and/or/xor/test r, imm (x17 maddesleme)" || bad "arm64 alu imm"
./masm /tmp/masm_ai.s -a x86_64 -o /tmp/masm_ai2.o 2>/dev/null \
  && ok "x86_64 ayni kaynak" || bad "x86 alu"

echo "== mutlak adresleme + base+offset (C compiler altyapisi) =="
printf '.section .text\n#export _start\n_start:\n mov r0, 100\n div r0, 7\n mov r1, r0\n mov r0, 60\n syscall\n' > /tmp/masm_abs.s
./masm /tmp/masm_abs.s -a x86_64 -o /tmp/masm_abs.o 2>/dev/null
ld /tmp/masm_abs.o -o /tmp/masm_abs
rc=0; /tmp/masm_abs || rc=$?
[ "$rc" -eq 14 ] && ok "x86_64 load/str/div imm: movabs r11 mutlak" || bad "x86_64 mutlak"
for a in x86 arm arm64 rv64gc; do
  printf '.section .text\n_start:\n load r0, 47106\n str r1, 150994944\n ret\n' > /tmp/masm_ai_$a.s
  ./masm /tmp/masm_ai_$a.s -a $a -o /tmp/masm_ai_$a.o 2>/dev/null || bad "mutlak $a"
done && ok "load/str r, imm 4 archta mutlak adresleme"
for a in x86_64 arm64 rv64gc arm; do
  printf '.section .text\n_start:\n lod r0, sp, 16\n sto r1, tmp, 8\n lod r2, r3, 0\n ret\n' > /tmp/masm_lo_$a.s
  ./masm /tmp/masm_lo_$a.s -a $a -o /tmp/masm_lo_$a.o 2>/dev/null || bad "lod3 $a"
done && ok "lod/sto r, r, imm (base+offset, stack erisimi) 4 arch"
printf '.section .text\n_start:\n add r0, r1, 2\n' > /tmp/masm_bad3.s
./masm /tmp/masm_bad3.s -a x86_64 -o /tmp/masm_x.o 2>/dev/null && bad "3op mesela izin verildi" \
  || ok "3-operand yalniz lod/sto"

echo "== mini OS (seri menulu, cross-arch, bootable) =="
for a in x86_64 x86 arm arm64 rv32gc rv64gc wasm32 wasm64; do
  case $a in arm|arm64) df=elf;; *) df=;; esac
  ff=$( [ "$df" = elf ] && ( [ "$a" = arm ] && echo elf32 || echo elf64 ) )
  if [ -n "$ff" ]; then
    ./masm test/minios.s -a $a -f $ff -o /tmp/masm_mios_$a.o 2>/dev/null || bad "minios $a"
  else
    ./masm test/minios.s -a $a -o /tmp/masm_mios_$a.o 2>/dev/null || bad "minios $a"
  fi
done && ok "mini OS tek kaynak 8 arch: x86/x86_64(COM1) arm/arm64(PL011) rv32/rv64(16550) wasm(headless)"
node -e 'new WebAssembly.Instance(new WebAssembly.Module(require("fs").readFileSync("/tmp/masm_mios_wasm32.o")),{}).exports.main()' 2>/dev/null \
  && ok "mini OS wasm32 node'da calisiyor (boot -> q -> ret)" || bad "minios wasm run"
./masm test/minios.s -a arm -f elf32 -o /tmp/masm_mios_arm.o 2>/dev/null
python3 -c "
import struct, sys
b = open('/tmp/masm_mios_arm.o','rb').read()
shoff = struct.unpack_from('<I', b, 32)[0]
shs = [struct.unpack_from('<IIIIIIIIII', b, shoff+i*40) for i in range(struct.unpack_from('<H', b, 48)[0])]
st = shs[struct.unpack_from('<H', b, 50)[0]]
strtab = b[st[4]:st[4]+st[5]]
for s in shs:
    nm = strtab[s[0]:strtab.index(b'\0', s[0])].decode()
    if nm == '.text':
        t = b[s[4]:s[4]+s[5]]
        w = [struct.unpack_from('<I', t, i)[0] for i in range(0, len(t), 4)]
        sys.exit(0 if (0xE59C2018 in w and 0xE5D10000 in w and 0xE58C0000 in w) else 1)
sys.exit(1)
" && ok "mini OS arm32: PL011 ldr [ip,#24] + ldrb [r1] + str [ip]" || bad "minios arm32 MMIO"
ld -m elf_i386 -n -Ttext=0x100000 /tmp/masm_mios_x86.o -o /tmp/masm_mios.elf 2>/dev/null
python3 -c "
import struct, sys
b = open('/tmp/masm_mios.elf','rb').read()
i = b.find(bytes.fromhex('02b0ad1b'))
e = struct.unpack_from('<I', b, 24)[0]
ok = 0 < i < 8192 and e == 0x100000
ok = ok and bytes.fromhex('bafb030000') in b
sys.exit(0 if ok else 1)
" && ok "mini OS bootable: multiboot + entry + COM1 init" || bad "minios bootable"
python3 -c "
import struct, sys
b = open('/tmp/masm_mios_arm64.o','rb').read()
shoff = struct.unpack_from('<Q', b, 40)[0]
shs = [struct.unpack_from('<IIQQQQIIQQ', b, shoff+i*64) for i in range(struct.unpack_from('<H', b, 60)[0])]
st = shs[struct.unpack_from('<H', b, 62)[0]]
strtab = b[st[4]:st[4]+st[5]]
for s in shs:
    nm = strtab[s[0]:strtab.index(b'\0', s[0])].decode()
    if nm == '.text':
        t = b[s[4]:s[4]+s[5]]
        w = [struct.unpack_from('<I', t, i)[0] for i in range(0, len(t), 4)]
        sys.exit(0 if 0xF9400E22 in w else 1)
sys.exit(1)
" && ok "arm64 putc: PL011 FR poll (ldr x2,[x17,#24])" || bad "minios arm64 putc"

echo "== libc buyuk proje (cok extern + dongu + heap) =="
cat > /tmp/masm_libcbig.s <<'EOS'
.section .rodata
f1:
    string "big: %d %d %s\n"
f2:
    string "len=%d\n"
f3:
    string "heap %d ok\n"
s1:
    string "masm"
s2:
    string "libc"
#extern printf
#extern puts
#extern putchar
#extern strlen
#extern strcmp
#extern malloc
#extern free
#extern exit
.section .text
#export main
main:
    mov r6, 0
sum:
    cmp r6, 10
    jge sumdone
    add r6, 1
    jmp sum
sumdone:
    ldr r1, f1
    mov r2, r6
    mov r3, 42
    ldr r4, s1
    mov r0, 0
    call printf
    ldr r1, s2
    call strlen
    mov r2, r0
    ldr r1, f2
    mov r0, 0
    call printf
    ldr r1, s1
    ldr r2, s1
    call strcmp
    cmp r0, 0
    jne bad
    mov r1, 64
    call malloc
    mov r5, r0
    cmp r5, 0
    je bad
    mov r1, r5
    call free
    ldr r1, f3
    mov r2, 64
    mov r0, 0
    call printf
    mov r1, 77
    mov r0, 0
    call exit
bad:
    mov r1, 1
    mov r0, 0
    call exit
EOS
./masm /tmp/masm_libcbig.s -a x86_64 -o /tmp/masm_lcb.o 2>/dev/null
gcc -no-pie /tmp/masm_lcb.o -o /tmp/masm_lcb 2>/dev/null
rc=0
/tmp/masm_lcb > /tmp/masm_lcb.out 2>/dev/null || rc=$?
out=$(cat /tmp/masm_lcb.out)
exp=$(printf 'big: 10 42 masm
len=4
heap 64 ok')
[ "$rc" -eq 77 ] && [ "$out" = "$exp" ] && ok "libc buyuk: 8 extern + printf/strlen/strcmp/malloc" || bad "libc buyuk ($rc)"

echo "== examples klasoru =="
for f in examples/hello.s examples/libc.s examples/minios.s examples/optimize.s; do
  ./masm $f -a x86_64 -o /tmp/masm_ex.o 2>/dev/null || bad "example $f"
done && ok "tum examples derleniyor (x86_64)"
for a in arm64 rv64gc; do
  ./masm examples/minios.s -a $a -o /tmp/masm_ex.o 2>/dev/null || bad "minios example $a"
done && ok "mini OS ornegi cross-arch (arm64 + rv64gc)"

echo "== C compiler aritmetik cekirdegi: mod/udiv/umod =="
printf '.section .text\n#export _start\n_start:\n mov r0, 100\n mod r0, 7\n mov r1, r0\n mov r0, 60\n syscall\n' > /tmp/masm_mod.s
./masm /tmp/masm_mod.s -a x86_64 -o /tmp/masm_mod.o 2>/dev/null
ld /tmp/masm_mod.o -o /tmp/masm_mod
rc=0; /tmp/masm_mod || rc=$?
[ "$rc" -eq 2 ] && ok "mod 100%%7 = 2 (x86_64 idiv + rdx)" || bad "mod davranis ($rc)"
printf '.section .text\n#export _start\n_start:\n mov r0, 100\n udiv r0, 7\n mov r1, r0\n mov r0, 60\n syscall\n' > /tmp/masm_ud.s
./masm /tmp/masm_ud.s -a x86_64 -o /tmp/masm_ud.o 2>/dev/null
ld /tmp/masm_ud.o -o /tmp/masm_ud
rc=0; /tmp/masm_ud || rc=$?
[ "$rc" -eq 14 ] && ok "udiv 100/7 = 14 (xor edx + DIV)" || bad "udiv davranis ($rc)"
printf '.section .text\n#export _start\n_start:\n mov r0, -99\n mod r0, 7\n mov r1, r0\n mov r0, 60\n syscall\n' > /tmp/masm_modn.s
./masm /tmp/masm_modn.s -a x86_64 -o /tmp/masm_modn.o 2>/dev/null
ld /tmp/masm_modn.o -o /tmp/masm_modn
rc=0; /tmp/masm_modn || rc=$?
[ "$rc" -eq 255 ] && ok "mod imzali -99%%7 = -1 (255)" || bad "mod imzali ($rc)"
for a in arm arm64 rv64gc wasm32; do
  printf '.section .text\n_start:\n mov r0, 100\n mov r1, 7\n mod r0, r1\n udiv r0, r1\n umod r2, r1\n ret\n' > /tmp/masm_mm_$a.s
  ./masm /tmp/masm_mm_$a.s -a $a -o /tmp/masm_mm_$a.o 2>/dev/null || bad "mod ailesi $a"
done && ok "mod/udiv/umod arm+arm64+rv64gc derleniyor (sdiv+msub / remu / udiv)"
./masm /tmp/masm_mm_wasm32.s -a wasm32 -o /tmp/masm_mm.wasm 2>/dev/null
node -e 'new WebAssembly.Instance(new WebAssembly.Module(require("fs").readFileSync("/tmp/masm_mm.wasm")),{}).exports.main()' 2>/dev/null \
  && ok "wasm mod ailesi (i32.rem_s/div_u/rem_u) node'da calisiyor" || bad "wasm mod"
./masm /tmp/masm_mm_arm64.s -a arm64 -f elf64 -o /tmp/masm_mm64.o 2>/dev/null
python3 -c "
import struct, sys
b = open('/tmp/masm_mm64.o','rb').read()
shoff = struct.unpack_from('<Q', b, 40)[0]
shs = [struct.unpack_from('<IIQQQQIIQQ', b, shoff+i*64) for i in range(struct.unpack_from('<H', b, 60)[0])]
st = shs[struct.unpack_from('<H', b, 62)[0]]
strtab = b[st[4]:st[4]+st[5]]
for s in shs:
    nm = strtab[s[0]:strtab.index(b'\0', s[0])].decode()
    if nm == '.text':
        t = b[s[4]:s[4]+s[5]]
        w = [struct.unpack_from('<I', t, i)[0] for i in range(0, len(t), 4)]
        sys.exit(0 if (0x9AC10C11 in w and 0x9B118020 in w) else 1)
sys.exit(1)
" && ok "arm64 mod = sdiv x17 + msub bayt dogru" || bad "arm64 mod bayt"

echo "== C compiler: fonksiyon pointer + dq/resq + sld/lod semantik =="
cat > /tmp/masm_fp.s <<'EOS'
.section .text
#export _start
double_it:
    mov r0, r1
    shl r0, 1
    ret
_start:
    ldr tmp, double_it
    mov r1, 21
    call tmp
    mov r1, r0
    mov r0, 60
    syscall
EOS
./masm /tmp/masm_fp.s -a x86_64 -o /tmp/masm_fp.o 2>/dev/null
ld /tmp/masm_fp.o -o /tmp/masm_fp
rc=0; /tmp/masm_fp || rc=$?
[ "$rc" -eq 42 ] && ok "call tmp (register-indirect): ldr adres + call r" || bad "call r ($rc)"
printf '.section .text\n_start:\n call tmp\n ret\n' > /tmp/masm_cr.s
./masm /tmp/masm_cr.s -a arm64 -f elf64 -o /tmp/masm_cr64.o 2>/dev/null
python3 -c "
import struct, sys
b = open('/tmp/masm_cr64.o','rb').read()
shoff = struct.unpack_from('<Q', b, 40)[0]
shs = [struct.unpack_from('<IIQQQQIIQQ', b, shoff+i*64) for i in range(struct.unpack_from('<H', b, 60)[0])]
st = shs[struct.unpack_from('<H', b, 62)[0]]
strtab = b[st[4]:st[4]+st[5]]
for s in shs:
    nm = strtab[s[0]:strtab.index(b'\0', s[0])].decode()
    if nm == '.text':
        w = struct.unpack_from('<I', b[s[4]:s[4]+s[5]], 0)[0]
        sys.exit(0 if w == 0xD63F0220 else 1)
sys.exit(1)
" && ok "arm64 call tmp = blr x17 bayt dogru" || bad "arm64 blr"
./masm /tmp/masm_cr.s -a rv64gc -f elf64 -o /tmp/masm_crrv.o 2>/dev/null
python3 -c "
import struct, sys
b = open('/tmp/masm_crrv.o','rb').read()
shoff = struct.unpack_from('<Q', b, 40)[0]
shs = [struct.unpack_from('<IIQQQQIIQQ', b, shoff+i*64) for i in range(struct.unpack_from('<H', b, 60)[0])]
st = shs[struct.unpack_from('<H', b, 62)[0]]
strtab = b[st[4]:st[4]+st[5]]
for s in shs:
    nm = strtab[s[0]:strtab.index(b'\0', s[0])].decode()
    if nm == '.text':
        w = struct.unpack_from('<I', b[s[4]:s[4]+s[5]], 0)[0]
        sys.exit(0 if w == 0x000280E7 else 1)
sys.exit(1)
" && ok "riscv call tmp = jalr x1,0(x5) bayt dogru" || bad "rv jalr"
printf '.section .data\np:\n dq 0x1122334455667788\n resq 2\n' > /tmp/masm_dq.s
./masm /tmp/masm_dq.s -a x86_64 -o /tmp/masm_dq.o 2>/dev/null
python3 -c "
import struct, sys
b = open('/tmp/masm_dq.o','rb').read()
shoff = struct.unpack_from('<Q', b, 40)[0]
shs = [struct.unpack_from('<IIQQQQIIQQ', b, shoff+i*64) for i in range(struct.unpack_from('<H', b, 60)[0])]
st = shs[struct.unpack_from('<H', b, 62)[0]]
strtab = b[st[4]:st[4]+st[5]]
for s in shs:
    nm = strtab[s[0]:strtab.index(b'\0', s[0])].decode()
    if nm == '.data':
        d = b[s[4]:s[4]+s[5]]
        sys.exit(0 if d == bytes.fromhex('8877665544332211') + b'\x00'*16 else 1)
sys.exit(1)
" && ok "dq little-endian 8B + resq*2 (pointer dizileri)" || bad "dq/resq"
printf '.section .text\n#export _start\n_start:\n mov r1, 128\n sto byte r1, sp, 0\n sld byte r0, sp, 0\n shr r0, 4\n mov r1, r0\n mov r0, 60\n syscall\n' > /tmp/masm_sld.s
./masm /tmp/masm_sld.s -a x86_64 -o /tmp/masm_sld.o 2>/dev/null
ld /tmp/masm_sld.o -o /tmp/masm_sld
rc=0; /tmp/masm_sld || rc=$?
[ "$rc" -eq 248 ] && ok "sld byte = isaret uzanti (C char promotion), [sp] SIB" || bad "sld ($rc)"
printf '.section .text\n#export _start\n_start:\n mov r1, 128\n sto byte r1, sp, 0\n lod byte r0, sp, 0\n shr r0, 4\n mov r1, r0\n mov r0, 60\n syscall\n' > /tmp/masm_lod.s
./masm /tmp/masm_lod.s -a x86_64 -o /tmp/masm_lod.o 2>/dev/null
ld /tmp/masm_lod.o -o /tmp/masm_lod
rc=0; /tmp/masm_lod || rc=$?
[ "$rc" -eq 8 ] && ok "lod byte = sifir uzanti (unsigned char)" || bad "lod ($rc)"

echo "== android executable =="
for a in arm arm64 x86_64; do
  ./masm examples/android.s -a $a -f android -o /tmp/masm_and_$a 2>/dev/null || bad "android $a"
done && ok "android executable: arm + arm64 + x86_64"
python3 -c "
import struct, sys
for f, mach in (('/tmp/masm_and_arm', 40), ('/tmp/masm_and_arm64', 183)):
    b = open(f,'rb').read()
    ok = b[:4] == b'\x7fELF' and struct.unpack_from('<H', b, 18)[0] == mach
    et = struct.unpack_from('<H', b, 16)[0]
    ok = ok and et == 2
    phoff = struct.unpack_from('<I' if b[4]==1 else '<Q', b, 28 if b[4]==1 else 32)[0]
    ps = struct.unpack_from('<H', b, 42 if b[4]==1 else 54)[0]
    pn = struct.unpack_from('<H', b, 44 if b[4]==1 else 56)[0]
    loads = 0
    for i in range(pn):
        ph = b[phoff+i*ps:phoff+(i+1)*ps]
        if b[4] == 2:
            t = struct.unpack_from('<I', ph, 0)[0]
        else:
            t = struct.unpack_from('<I', ph, 0)[0]
        if t == 1: loads += 1
    ok = ok and loads == 4
    if not ok: sys.exit(1)
sys.exit(0)
" && ok "android ELF: ET_EXEC + dogru machine + 4 LOAD segment" || bad "android yapi"
python3 -c "
import struct, sys
b = open('/tmp/masm_and_arm','rb').read()
phoff = struct.unpack_from('<I', b, 28)[0]
dyn = None
for i in range(5):
    ph = b[phoff+i*32:phoff+(i+1)*32]
    if struct.unpack_from('<I', ph, 0)[0] == 2:
        dyn = struct.unpack_from('<I', ph, 4)[0]
d = b[dyn:dyn+16]
t1, v1, t2, v2 = struct.unpack('<IIII', d)
strtab = b[v2:v2+32]
names = [x.decode() for x in strtab.split(b'\x00') if x]
ok = t1 == 4 and t2 == 5 and 'main' in names and 'write' in names and 'exit' in names
sys.exit(0 if ok else 1)
" && ok "android dynamic: DT_SYMTAB/DT_STRTAB + main/write/exit sembolleri" || bad "android dyn"

echo "== bootsector gercek calisma (i8086 emu, QEMU yerine) =="
./masm test/boot.s -a x86 -f bin -o /tmp/masm_boot.bin 2>/dev/null
python3 test/emu86.py /tmp/masm_boot.bin > /tmp/masm_boot.out 2>/dev/null
grep -q "BASARILI" /tmp/masm_boot.out \
  && ok "boot: [REAL] 16-bit 'BOOT' BIOS -> swc GDT/CR0/retf -> pm32 'MASM' + exit 85" \
  || bad "boot emulator"
grep -q "BASARILI" /tmp/masm_boot.out || cat /tmp/masm_boot.out

echo "== error paths =="
echo 'jmp nowhere' | sed 's/^/.section .text\n_start:\n/' > /tmp/vex_undef.s
./masm -a x86_64 /tmp/vex_undef.s -o /tmp/vex_x.o 2>/dev/null && bad "undefined label not caught" \
  || ok "undefined label caught"
printf '.section .text\n_start:\n nop\nL1:\n nop\n b L1\nM:\n nop\n b L1\n' > /tmp/vex_back.s
./masm -a wasm32 /tmp/vex_back.s -o /tmp/vex_x.wasm 2>/dev/null && bad "wasm closed loop not caught" \
  || ok "wasm second back edge after close caught"

echo
echo "passed: $PASS  failed: $FAIL"
[ "$FAIL" -eq 0 ]
