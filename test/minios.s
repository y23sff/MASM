#ifdef ARCH_X86
#define X86FAM
#endif
#ifdef ARCH_X86_64
#define X86FAM
#endif
#ifdef ARCH_ARM
#define ARMFAM
#endif
#ifdef ARCH_ARM64
#define ARMFAM
#endif
#ifdef ARCH_RV32GC
#define RVFAM
#endif
#ifdef ARCH_RV64GC
#define RVFAM
#endif
#ifdef ARCH_WASM32
#define WASMFAM
#endif
#ifdef ARCH_WASM64
#define WASMFAM
#endif

.section .text
#export _start

_start:

#ifdef WASMFAM
    mov r0, 113
    ret

#else

#ifdef X86FAM
    mov r3, 0x3FB
    mov r0, 3
    out r3, r0
#endif

    ldr r1, banner
    call puts
menu:
    ldr r1, menutxt
    call puts
loop:
    call getc
    mov r2, r0
    cmp r0, 49
    je opt1
    cmp r0, 50
    je opt2
    cmp r0, 113
    je quit
    jmp loop
opt1:
    ldr r1, hello
    call puts
    jmp menu
opt2:
    mov r4, 48
cnt:
    mov r0, r4
    call putc
    inc r4
    cmp r4, 58
    jl cnt
    mov r0, 10
    call putc
    jmp menu
quit:
    ldr r1, bye
    call puts
halt:
#ifdef X86FAM
    hlt
#endif
    jmp halt

#ifdef X86FAM
puts:
    lod byte r0, r1, 0
    test r0, r0
    jz putsd
    call putc
    inc r1
    jmp puts
putsd:
    ret
putc:
    mov r3, 0x3FD
pcw:
    in r0, r3
    test r0, 32
    jz pcw
    mov r3, 0x3F8
    out r3, r0
    ret
getc:
    mov r3, 0x3FD
gcw:
    in r0, r3
    test r0, 1
    jz gcw
    mov r3, 0x3F8
    in r0, r3
    ret
#endif

#ifdef ARMFAM
puts:
    lod byte r0, r1, 0
    test r0, r0
    jz putsd
    call putc
    inc r1
    jmp puts
putsd:
    ret
putc:
    mov tmp, 0x09000000
pcw:
    lod r2, tmp, 24
    and r2, 32
    jnz pcw
    sto r0, tmp, 0
    ret
getc:
    mov tmp, 0x09000000
gcw:
    lod r2, tmp, 24
    and r2, 16
    jnz gcw
    lod r0, tmp, 0
    ret
#endif

#ifdef RVFAM
puts:
    lod byte r0, r1, 0
    test r0, r0
    jz putsd
    call putc
    inc r1
    jmp puts
putsd:
    ret
putc:
    mov tmp, 0x10000000
pcw:
    lod r2, tmp, 5
    and r2, 32
    jz pcw
    sto r0, tmp, 0
    ret
getc:
    mov tmp, 0x10000000
gcw:
    lod r2, tmp, 5
    and r2, 1
    jz gcw
    lod r0, tmp, 0
    ret
#endif

#endif

.section .rodata
banner:
    string "MASM mini OS 0.2\n"
menutxt:
    string "1 hello  2 count  q quit\n"
hello:
    string "hello from pure MASM\n"
bye:
    string "bye\n"

.section .data
#ifdef ARCH_X86
mbh:
    dd 0x1BADB002
    dd 3
    dd 0xE4524FFB
#endif
