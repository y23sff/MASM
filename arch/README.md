# arch/ — mimari encoder modülleri

Her dosya bir mimari modülüdür: form tablosu + builder + `arch_module_t`
kaydı. core.h'e bağımlıdırlar, formatlardan hiçbir şey bilmezler.

| modül | hedef | not |
|---|---|---|
| `x86.h` | x86_64, x86-32 | aynı encoder, `x86` seçilince 32-bit mod; REX kuralları, RIP-göreli vs mutlak adresleme otomatik |
| `arm.h` | arm (A32) | immediate'ler rotated-imm8 sığmazsa literal pool'a düşer, her değer derlenir |
| `arm64.h` | arm64 (A64) | menzil aşan dallar reloc, `ldr/lea` = adr, `lod/sto` = LDR/STR base+offset |
| `riscv.h` | rv32gc, rv64gc | bayrak yok: `cmp/test` hatırlanır, `jcc` anında karşılaştırmaya açılır |
| `wasm.h` | wasm32, wasm64 | yapısal kontrol: ileri dallanma block, geri dallanma loop; padded LEB128 |

## Ortak desen

```c
static const x_form tab[] = {
    F("add", OPERAND_REGISTER, OPERAND_IMM, X64_ALUI, 0, 1, 0x00000013u),
    ...
};

static void arch_trampoline(Context *c, char *mn, OPERAND *ops, void *imms) {
  masm_ops *m = (masm_ops *)imms;
  arch_encode(c, mn, m->width, ops[0], m->ia, m->ra, ops[1], m->ib, m->rb);
}

static arch_module_t mod = {"arch_adi", trampoline, int_blob, sys_blob};

static void mod_register(void) __attribute__((constructor));
static void mod_register(void) { register_arch_module(&mod); }
```

Yeni bir komut = tabloya bir satır. Yeni bir mimari = yeni bir başlık +
constructor kaydı.

## Kayıt haritası

r0..r7 mimariye göre argüman/dönüş kayıtlarına eşlenir (x86-64 SysV, riscv
a0..a7, arm64 x0..x7), `tmp` her mimaride encoder karalama kaydıdır
(r11 / ip / x17 / t0), `sp` ve `fp` yığın ve çerçeve işaretçisidir.

## Örnek: aynı kaynak, dört hedef

```asm
.section .text
#export _start
_start:
    mov r0, 100
    mov r1, 7
    div r0, r1
    lod r2, sp, 16
    sto r0, tmp, 8
    jne r0, r1, son
    nop
son:
    ret
```

```
masm ornek.s -a x86_64 -o a.o    # movabs+idiv, [rsp+16], [r11+8]
masm ornek.s -a arm64  -o a.o    # sdiv, ldr x2,[sp,16], str x0,[x17,8]
masm ornek.s -a rv64gc -o a.o    # div a0,a0,a1, ld a2,16(sp), sd a0,8(t0)
masm ornek.s -a wasm32 -o a.wasm # lod/sto hariç hepsi geçerli
```
