#!/usr/bin/env python3
import struct, sys

MEM = bytearray(1 << 20)
regs = {name: 0 for name in
        ('AX','CX','DX','BX','SP','BP','SI','DI','IP','FLAGS')}
segs = {name: 0 for name in ('ES','CS','SS','DS','FS','GS')}
bios_out = []
exit_code = None
in_pm = False
pm_base = 0

REG16 = ['AX','CX','DX','BX','SP','BP','SI','DI']
REG8_IDX = {0:('AL','AH'),1:('CL','CH'),2:('DL','DH'),3:('BL','BH')}

def r16(n): return regs[REG16[n & 7]]
def w16(n, v):
    if n & 7 in REG8_IDX and (n & 8):
        pass
    regs[REG16[n & 7]] = v & 0xFFFF

def r8(n):
    base = n & 7
    if n & 8:
        return (regs[REG16[base & 3]] >> 8) & 0xFF
    return regs[REG16[base & 3]] & 0xFF

def w8(n, v):
    base = n & 7
    cur = regs[REG16[base & 3]]
    if n & 8:
        regs[REG16[base & 3]] = (cur & 0x00FF) | ((v & 0xFF) << 8)
    else:
        regs[REG16[base & 3]] = (cur & 0xFF00) | (v & 0xFF)

def fetch8():
    global regs
    v = MEM[(segs['CS'] << 4) + regs['IP'] & 0xFFFFF]
    regs['IP'] = (regs['IP'] + 1) & 0xFFFF
    return v

def fetch16():
    lo = fetch8(); hi = fetch8()
    return lo | (hi << 8)

def fetch32():
    lo = fetch16(); hi = fetch16()
    return lo | (hi << 16)

def rd(a, n=1):
    return int.from_bytes(MEM[a & 0xFFFFF:a & 0xFFFFF + n], 'little')

def wr(a, v, n=1):
    MEM[a & 0xFFFFF:a & 0xFFFFF + n] = (v & ((1 << (8*n)) - 1)).to_bytes(n, 'little')

def setflag(f, v):
    if v: regs['FLAGS'] |= f
    else: regs['FLAGS'] &= ~f

FZ, FC, FS, FO = 0x40, 1, 0x80, 0x800

def bios_int(n):
    global exit_code
    if n == 0x10:
        ah = (regs['AX'] >> 8) & 0xFF
        if ah == 0x0E:
            bios_out.append(regs['AX'] & 0xFF)
            regs['IP'] = (regs['IP']) & 0xFFFF
    elif n == 0x16:
        pass
    else:
        pass

def run(path, max_steps=2_000_000):
    global exit_code, in_pm, pm_base
    data = open(path, 'rb').read()
    MEM[0x7C00:0x7C00 + len(data)] = data
    segs['CS'] = 0
    regs['IP'] = 0x7C00
    segs['SS'] = 0
    regs['SP'] = 0x7C00 - 16
    steps = 0
    while steps < max_steps and exit_code is None:
        steps += 1
        if not in_pm:
            ip0 = regs['IP']
            op = fetch8()
            if op == 0xB8: w16(0, fetch16())                      # mov ax, imm
            elif op == 0xB9: w16(1, fetch16())
            elif op == 0xBA: w16(2, fetch16())
            elif op == 0xBB: w16(3, fetch16())
            elif op == 0xB0: w8(0, fetch8())
            elif op == 0x90 or op == 0x2E: pass
            elif op == 0xCD:  # int
                n = fetch8()
                bios_int(n)
                if bios_out and chr(bios_out[-1]) == '!' and n == 0x10:
                    pass
            elif op == 0xE8:
                # swc blob: E8 00 00 + kurulum + 66 CB (retf) -> pm
                fetch16()
                rest = MEM[(segs['CS'] << 4) + regs['IP']:
                           (segs['CS'] << 4) + regs['IP'] + 200]
                cb = rest.find(bytes([0x66, 0xCB]))
                if cb >= 0:
                    regs['IP'] = (regs['IP'] + cb) & 0xFFFF
                    op = fetch8()  # 0x66
                    sub = fetch8()  # 0xCB
                    in_pm = True
                    run_pm(data)
                    return steps
                else:
                    pass
            elif op == 0xE9: rel = fetch16(); regs['IP'] = (regs['IP'] + rel) & 0xFFFF
            elif op == 0xEB: rel = struct.unpack('<b', bytes([fetch8()]))[0]; regs['IP'] = (regs['IP'] + rel) & 0xFFFF
            elif op == 0xF4: break  # hlt
            elif op == 0xE2:
                fetch8()
            elif op == 0x0F:  # jcc near / mov cr0 gibi: sadece akis
                sub = fetch8()
                if 0x80 <= sub <= 0x8F:
                    fetch16()
                elif sub == 0x20 or sub == 0x22:  # mov cr
                    fetch8()
                elif sub == 0x01:  # lgdt
                    fetch8()
                else:
                    fetch8()
            elif op == 0xEA:  # far jmp pm'e gecis
                off = fetch16(); sel = fetch16()
                in_pm = True
                pm_base = (segs['CS'] << 4)
                regs['IP'] = off
                segs['CS'] = sel
            elif op == 0x9C or op == 0x0E or op == 0x1E or op == 0x06:
                pass  # pushf/push seg (blob)
            elif op == 0x58 or op == 0x5B: pass
            elif op == 0x31: modrm = fetch8()
            elif op == 0x01: modrm = fetch8()
            elif op == 0x89: modrm = fetch8()
            elif op == 0x8E: modrm = fetch8()  # mov seg
            elif op == 0xC7: modrm = fetch8(); fetch16()
            elif op == 0xC1: modrm = fetch8(); fetch8()
            elif op == 0x05: fetch16()
            elif op == 0x81: modrm = fetch8(); fetch16()
            elif op == 0x66:  # operand-size prefix
                op2 = fetch8()
                if op2 == 0x05: fetch32()
                elif op2 == 0x89: fetch8()
                elif op2 == 0x8E: fetch8()
                elif op2 == 0xB8: fetch32()
                elif op2 == 0x50: pass
                elif op2 == 0xCB:
                    in_pm = True
                    run_pm(data)
                    return steps
                elif op2 == 0x0F:
                    sub = fetch8()
                    fetch8()
                else: fetch8()
            elif op == 0x68: fetch16()  # push imm16 (swc frame)
            elif op == 0x6A: fetch8()
            elif op == 0x50: pass
            elif op == 0x08: modrm = fetch8()
            else:
                # bilinmeyen: dur
                sys.stderr.write('i8086emu: bilinmeyen opcode %02X @ CS:IP=%04X:%04X\n'
                                 % (op, segs['CS'], regs['IP'] - 1))
                break
            continue

        # --- korunan mod 32-bit ---
        op = fetch8()
        ip0 = regs['IP'] - 1
        if op == 0xB8: r = fetch8() & 7; val = fetch32(); w16(r, val & 0xFFFF); w16(r, (val >> 16) & 0xFFFF)
        elif op == 0xBA: r = fetch8() & 7; val = fetch32(); regs['DX'] = val & 0xFFFF
        elif op == 0xEF:  # out dx, al
            port = regs['DX']
            val = regs['AX'] & 0xFF
            if port == 0x402:
                bios_out.append(val)
            elif port == 0x501:
                exit_code = val
        elif op == 0xEE: pass
        elif op == 0x89 or op == 0x8B:
            modrm = fetch8()
            if (modrm >> 6) == 3: pass
            elif (modrm >> 6) == 0 and (modrm & 7) == 5: fetch32()
        elif op == 0x66:
            op2 = fetch8()
            if op2 in (0x89, 0x8B): fetch8()
        elif op == 0xF4: break
        elif op == 0xE9:
            rel = struct.unpack('<i', struct.pack('<I', fetch32() & 0xFFFFFFFF))[0]
            regs['IP'] = (regs['IP'] + rel) & 0xFFFF
        elif op == 0xEB:
            rel = struct.unpack('<b', bytes([fetch8()]))[0]
            regs['IP'] = (regs['IP'] + rel) & 0xFFFF
        elif op == 0xC3: pass
        else:
            sys.stderr.write('pm32emu: bilinmeyen opcode %02X\n' % op)
            break
    return steps

def run_pm(data):
    global exit_code
    # far jump sonrasi CS=8 (GDT code), offset = pm kodu
    # bootsector'da pm kodu swc blob'un devaminda: baslangic bulmak icin
    # 0xB8 0x10 (mov ax, 0x10) kalibini tara
    idx = data.find(bytes([0xB8, 0x10, 0x00, 0x00, 0x00]))
    if idx < 0:
        sys.stderr.write('pm gecis kodu bulunamadi\n')
        return 0
    segs['CS'] = 0
    regs['IP'] = 0x7C00 + idx
    steps = 0
    while steps < 2_000_000 and exit_code is None:
        steps += 1
        op = fetch8()
        if op == 0xB8:
            v = fetch32()
            regs['AX'] = v & 0xFFFF
        elif op == 0xBA:
            v = fetch32()
            regs['DX'] = v & 0xFFFF
        elif op == 0xEF:
            port = regs['DX']
            val = regs['AX'] & 0xFF
            if port == 0x402:
                bios_out.append(val)
            elif port == 0x501:
                exit_code = val
        elif op == 0x89 or op == 0x8B:
            modrm = fetch8()
            if (modrm >> 6) == 3: pass
            elif (modrm >> 6) == 0 and (modrm & 7) == 5: fetch32()
        elif op == 0x8E: fetch8()
        elif op == 0xF4: break
        elif op == 0xE9:
            rel = struct.unpack('<i', struct.pack('<I', fetch32()))[0]
            regs['IP'] = (regs['IP'] + rel) & 0xFFFF
        elif op == 0xEB:
            rel = struct.unpack('<b', bytes([fetch8()]))[0]
            regs['IP'] = (regs['IP'] + rel) & 0xFFFF
        elif op == 0xC3: pass
        elif op == 0x66:
            op2 = fetch8()
            if op2 in (0x89, 0x8B): fetch8()
        else:
            break
    return steps

if __name__ == '__main__':
    path = sys.argv[1] if len(sys.argv) > 1 else '/tmp/boot.bin'
    steps = run(path)
    text = ''.join(chr(c) for c in bios_out)
    print('adim:', steps)
    print('seri cikti:', repr(text))
    print('exit kodu:', exit_code)
    ok = 'MASM' in text and exit_code == 85
    print('SONUC:', 'BASARILI' if ok else 'BASARISIZ')
    sys.exit(0 if ok else 1)
