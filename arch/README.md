# arch/ — architecture encoder modules

Each file is an architecture module: form table + builder + `arch_module_t`
registration. They depend on `core.h` and have no knowledge of formats.

| module | target | note |
|---|---|---|
| `x86.h` | x86_64, x86-32 | same encoder; 32-bit mode when `x86` is selected; REX rules, RIP-relative vs. absolute addressing handled automatically |
| `arm.h` | arm (A32) | immediates that don't fit in rotated-imm8 fall back to literal pool; every value is compiled |
| `arm64.h` | arm64 (A64) | out-of-range branches use relocs; `ldr/lea` = `adr`; `lod/sto` = `LDR/STR` base+offset |
| `riscv.h` | rv32gc, rv64gc | no flags: `cmp/test` state is tracked; `jcc` expands to comparison on the fly |
| `wasm.h` | wasm32, wasm64 | structural control: forward branch = `block`, backward branch = `loop`; padded LEB128 |

## Common pattern

```c
static const x_form tab[] = {
F("add", OPERAND_REGISTER, OPERAND_IMM, X64_ALUI, 0, 1, 0x00000013u),
...
};

static void arch_trampoline(Context *c, char *mn, OPERAND *ops, void *imms) {
masm_ops *m = (masm_ops *)imms; 
arch_encode(c, mn, m->width, ops[0], m->ia, m->ra, ops[1], m->ib, m->rb);
}

static arch_module_t mod = {"arch_name", trampoline, int_blob, sys_blob};

static void mod_register(void) __attribute__((constructor));
static void mod_register(void) { register_arch_module(&mod); }
```

A new instruction = a row in the table. A new architecture = a new header +
constructor registration.

## Register map

r0..r7 map to argument/return registers according to the architecture (x86-64 SysV, riscv
a0..a7, arm64 x0..x7), `tmp` is the encoder scratch register for each architecture
(r11 / ip / x17 / t0), and `sp` and `fp` are the stack and frame pointers. ## Example: same source, four destinations

```asm
.section .text
#export_start
_start: 
mov r0, 100 
mov r1, 7 
div r0, r1 
lod r2, sp, 16 
sto r0, tmp, 8 
jne r0, r1, end 
nope
last: 
rejection
```

```
masm example.s -a x86_64 -o a.o # movabs+idiv, [rsp+16], [r11+8]
masm example.s -a arm64 -o a.o # sdiv, ldr x2,[sp,16], str x0,[x17,8]
masm example.s -a rv64gc -o a.o # div a0,a0,a1, ld a2,16(sp), sd a0,8(t0)
masm example.s -a wasm32 -o a.wasm # all valid except lod/sto
```
