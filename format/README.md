# format/ — obje yazıcı modülleri

Her dosya bir format modülüdür: kendi arch listesi (`arch_registry`) ve her
arch için reloc tablosu (`rel_registry`) burada yaşar. Bir arch eklemek
mevcut formatlara dokunmayı gerektirmez; ilgilenen format listesine bir
satır ekler.

| modül | çıktı | desteklediği arch'lar |
|---|---|---|
| `elf.h` | elf64 (RELA) + elf32 (REL; rv32gc istisnası RELA) | x86_64, x86, arm, arm64, rv32gc, rv64gc |
| `coff.h` | COFF obje, gömülü addend | x86_64, x86, arm, arm64 |
| `macho.h` | Mach-O obje (MH_OBJECT) | x86_64, arm64 |
| `bin.h` | düz ikili (text+rodata+data), reloc'lar statik gömülür | x86_64, x86, arm, arm64 |
| `wasm.h` | wasm modülü, `main` export | wasm32, wasm64 |

## Ortak desen

```c
static const rdesc coff_arm_rt[NREL] = {
    {0, 0}, {0, 0}, {32, 1}, {24, 3}, {24, 3}, ...};

static void coff_register(void) __attribute__((constructor));
static void coff_register(void) {
  format_machine_info_t *infos = NULL;
  FMT_MACHINE(c3, "arm", 0x1C0, coff_arm_rt);
  ...
  static format_module_t m = {"coff", NULL};
  m.format_machine_info_arr = infos;
  register_format_module(&m, coff_link);
}
```

`rdesc { bits, info }`: `bits` reloc'un gömüldüğü alan genişliği (32/24/26/
21/19, 0 = desteklenmiyor), `info` formatın reloc numarası (ör. ELF
R_ARM_ABS32 = 2, COFF IMAGE_REL_ARM_ADDR32 = 1). `rel_embed_fm` addend'i
alana yazar; ELF32-REL, COFF, Mach-O ve bin aynı fonksiyonu kullanır.

## Örnek: aynı kaynak, dört format

```asm
.section .rodata
msg:
    string "fmt\n"

.section .text
#export _start
_start:
    ldr r2, msg
    ret
```

```
masm ornek.s -a x86_64 -f elf64 -o a.o
masm ornek.s -a x86_64 -f coff -o a.obj
masm ornek.s -a arm64  -f macho -o a.o
masm ornek.s -a x86    -f bin   -a a.bin
```

Reloc'lar formatın tablosundan çekilir; `ldr r2, msg` elf64'de
R_X86_64_PC32, coff'ta IMAGE_REL_AMD64_REL32, macho'da X86_64_RELOC_SIGNED
olur ve addend her seferinde doğru şekilde gömülür.
