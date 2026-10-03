import re

M = {'OPERAND_REG':'r','OPERAND_REGISTER':'r','OPERAND_IMM':'imm',
     'OPERAND_REL':'label','OPERAND_LABEL':'label','OPERAND_NULL':'-',
     'X64_RI':None,'X64_ANY':None,'ARM_TGT':None,'A64_TGT':None,
     'RV_TGT':None,'W_ANY':None}

def parse(path):
    rows = {}
    for m in re.finditer(r'F\("([^"]+)",\s*([^,]+),\s*([^,]+),', open(path).read()):
        mn = m.group(1)
        ta, tb = m.group(2).strip(), m.group(3).strip()
        exp_a = ['label','imm'] if ta in ('X64_RI','ARM_TGT','A64_TGT','RV_TGT') else \
                ([M.get(ta,ta)] if ta not in ('X64_ANY','W_ANY') else None)
        exp_b = ['label','imm'] if tb in ('X64_RI','ARM_TGT','A64_TGT','RV_TGT') else \
                ([M.get(tb,tb)] if tb not in ('X64_ANY','W_ANY') else None)
        if exp_a is None or exp_b is None:
            rows.setdefault(mn, set()).add(('*','*')); continue
        for a in exp_a:
            for b in exp_b:
                if a == '-' and b == '-': rows.setdefault(mn, set()).add(('-','-'))
                elif b == '-': rows.setdefault(mn, set()).add((a,'-'))
                elif a != '-': rows.setdefault(mn, set()).add((a,b))
    return rows

def fmt(pairs):
    out = []
    for a, b in sorted(pairs, key=lambda p:(p[1]=='imm', p[0]!='-', p[1]!='-', p)):
        out.append('-' if (a=='-' and b=='-') else (a if b=='-' else a+', '+b))
    return ' | '.join(dict.fromkeys(out))

ARCHS = [('x86_64/x86', parse('arch/x86.h')),
         ('x86_16 real mode', parse('arch/x86_16.h')),
         ('arm', parse('arch/arm.h')),
         ('arm64', parse('arch/arm64.h')),
         ('riscv', parse('arch/riscv.h')),
         ('wasm', parse('arch/wasm.h'))]
WASM_DENIES = {'push','pop','call','syscall','int'}

COMMON_SET = {'x86_64/x86', 'arm', 'arm64', 'riscv', 'wasm'}
present, forms = {}, {}
for name, rows in ARCHS:
    if name not in COMMON_SET:
        continue
    for mn, p in rows.items():
        present.setdefault(mn, []).append(name)
        forms.setdefault(mn, []).append(p)

common = {}
for mn, names in present.items():
    if len(names) == 5 and mn not in WASM_DENIES:
        inter = set.intersection(*forms[mn])
        if inter: common[mn] = inter
common4 = {}
for mn, names in present.items():
    if mn in common: continue
    if len([n for n in names if n != 'wasm']) == 4:
        inter = set.intersection(*[f for f, n in zip(forms[mn], present[mn]) if n != 'wasm'])
        if inter: common4[mn] = inter

JCC = ['je','jz','jne','jnz','jb','jc','jnae','jae','jnb','jnc','jbe','jna',
       'ja','jnbe','js','jns','jl','jnge','jge','jnl','jle','jng','jg','jnle',
       'jo','jno','jp','jpe','jnp','jpo']
SETCC = ['set'+x[1:] for x in JCC[:24]]

L = []
L.append('MASM ISA  (r = r0..r7 | tmp | sp | fp; wasm has no sp/fp)')
L.append('')
L.append('=' * 78)
L.append('COMMON ISA  -  assembles identically on all 5 architectures')
L.append('  (masm behaves like a single assembly language: same line, 8 targets)')
L.append('=' * 78)
d = dict(common)
jcc_c = [m for m in JCC if m in d]
for m in jcc_c: d.pop(m)
setc_c = [m for m in SETCC if m in d]
for m in setc_c: d.pop(m)

def emit(cat, mns):
    got = [(m, fmt(d[m])) for m in mns if m in d]
    if not got: return
    L.append(cat + ':')
    for m, p in got: d.pop(m); L.append('  %-9s %s' % (m, p))

emit('arithmetic', ['add','sub','inc','dec','neg','mul','imul','div','idiv'])
emit('logic', ['and','or','xor','not','cmp','test'])
emit('shift', ['shl','sal','shr','sar'])
emit('data movement', ['mov','xchg'])
emit('memory (register indirect)', ['lod','sto'])
emit('control flow', ['jmp','b','ret'])
if jcc_c:
    L.append('conditional branch:  j<cond> label')
    L.append('  %s' % ' '.join(jcc_c))
if setc_c:
    L.append('condition flag:  set<cond> r')
    L.append('  %s' % ' '.join(setc_c))
emit('system', ['nop'])
rest = sorted(d.items())
if rest:
    L.append('other:')
    for m, p in rest: L.append('  %-9s %s' % (m, fmt(p)))
L.append('')
L.append('3-operand:  j<cond> r, r, label  |  j<cond> r, imm, label   (all archs)')
L.append('base+offset memory:  lod rA, rB, imm   sto rA, rB, imm   (x86/arm/arm64/riscv)')
L.append('absolute memory:     load/str r, imm                      (x86/arm/arm64/riscv)')
L.append('')
L.append('=' * 78)
L.append('COMMON ISA (except wasm)  -  identical on x86/x86-32, arm, arm64, riscv')
L.append('=' * 78)
d4 = dict(common4)
setc4 = [m for m in SETCC if m in d4]
for m in setc4: d4.pop(m)
def emit4(cat, mns):
    got = [(m, fmt(d4[m])) for m in mns if m in d4]
    if not got: return
    L.append(cat + ':')
    for m, p in got: d4.pop(m); L.append('  %-9s %s' % (m, p))
emit4('arithmetic', ['inc','dec','neg','not','adc','sbb'])
emit4('data movement', ['xchg'])
emit4('stack', ['push','pop'])
emit4('memory/addressing', ['lea','ldr','load','str'])
emit4('call/system', ['call','syscall','int'])
if setc4:
    L.append('condition flag:  set<cond> r')
    L.append('  %s' % ' '.join(setc4))
rest4 = sorted(d4.items())
if rest4:
    L.append('other:')
    for m, p in rest4: L.append('  %-9s %s' % (m, fmt(p)))
L.append('')

for title, rows in ARCHS:
    L.append('=' * 78)
    if title.startswith('x86_16'):
        L.append('X86 REAL MODE  -  [REAL] region encodings (16 bit, is_priv)')
    else:
        L.append('%s  -  arch specific' % title.upper())
    L.append('-' * 78)
    jextra = [m for m in JCC if m in rows and m not in common]
    sexe = [m for m in SETCC if m in rows and m not in common]
    cexe = sorted(m for m in rows if m.startswith('cmov') and m not in common)
    if jextra: L.append('  j<cond> extra: %s' % ' '.join(jextra))
    if sexe: L.append('  set<cond>: %s' % ' '.join(sexe))
    if cexe: L.append('  cmov<cond> r, r: %s' % ' '.join(cexe))
    skip = set(jextra) | set(sexe) | set(cexe)
    for mn in sorted(rows):
        if mn in skip or mn in JCC or mn in SETCC or mn.startswith('cmov'):
            continue
        if mn in common and rows[mn] <= common[mn]:
            continue
        if mn in common4 and rows[mn] <= common4[mn]:
            continue
        note = '   [wasm rejects]' if title == 'wasm' and mn in WASM_DENIES else ''
        L.append('  %-11s %s%s' % (mn, fmt(rows[mn]), note))
    L.append('')

L.append('=' * 78)
L.append('SYNTAX  (single syntax, all archs)')
L.append('-' * 78)
L.append('  memory:   load/str r, label | r, imm     lod/sto r, r | r, r, imm')
L.append('  sld r, r[, imm]  sign-extending load (byte/word, C char/short promotion)')
L.append('  call r     register-indirect call (function pointers: blr/jalr/call reg)')
L.append('  data:     string/constr "..."   resb/resq n   db/dw/dd/dq v, ...')
L.append('  preprocessor: #include #define #ifdef #ifndef #else #endif #export #extern')
L.append('  kernel:   [REAL] [FAKE] [CPU-ENTRY]  swc masmint masmsys')
L.append('            .InterruptEntry .SyscallEntry   (x86-32 + [REAL] only)')
L.append('  builtins: ARCH_*  FORMAT_* are predefined')
L.append('  comments: ; to end of line, .globl is rejected (use #export)')
open('ISA.txt','w').write('\n'.join(L) + '\n')
print('lines:', len(L))
