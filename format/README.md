# format/ — object writer modules

Each file is a format module: its own architecture list (`arch_registry`) and the
relocation table for each architecture (`rel_registry`) reside here. Adding
an architecture does not require modifying existing formats; one simply adds
a line to the relevant format list.

| module | output | supported architectures |
|---|---|---|
| `elf.h` | elf64 (RELA) + elf32 (REL; RELA for rv32gc) | x86_64, x86, arm, arm64, rv32gc, rv64gc |
| `coff.h` | COFF object, embedded addend | x86_64, x86, arm, arm64 |
| `macho.h` | Mach-O object (MH_OBJECT) | x86_64, arm64 |
| `bin.h` | flat binary (text+rodata+data), relocations statically embedded | x86_64, x86, arm, arm64 |
| `wasm.h` | wasm module, `main` export | wasm32, wasm64 |

## Common pattern

```c
static const rdesc coff_arm_rt[NREL] = {
{0, 0}, {0, 0}, {32, 1}, {24, 3}, {24, 3}, ...};

static void coff_register(void) __attribute__((constructor));
static void coff_register(void) {
format_machine_info_t *infos = NULL; 
FMT_MACHINE(c3, "arm", 0x1C0, coff_arm_rt); 
...
static format_module_t m = {"coff", NULL}; m.format_machine_info_arr = infos; 
register_format_module(&m, coff_link);
}
```

`rdesc { bits, info }`: `bits` is the width of the field where the relocation is embedded (32/24/26/21/19, 0 = unsupported), and `info` is the format's relocation number (e.g., ELF R_ARM_ABS32 = 2, COFF IMAGE_REL_ARM_ADDR32 = 1). `rel_embed_fm` writes the addend into the field; ELF32-REL, COFF, Mach-O, and bin all use the same function.

## Example: same source, four formats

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

Relocations are drawn from the format's table; `ldr r2, msg` becomes
R_X86_64_PC32 in elf64, IMAGE_REL_AMD64_REL32 in coff, and X86_64_RELOC_SIGNED
in macho, with the addend correctly embedded in each case.
