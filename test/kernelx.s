.section .text
#export _start
_start:
#ifdef ARCH_X86
    mov r3, 0x402
    mov r0, 77
    out r3, r0
    mov r0, 65
    out r3, r0
    mov r0, 83
    out r3, r0
    mov r0, 77
    out r3, r0
    mov r0, 10
    out r3, r0
    mov r3, 0x501
    mov r0, 85
    out r3, r0
#endif
#ifdef ARCH_ARM64
    load tmp, uart
    mov r1, 77
    sto r1, tmp
    mov r1, 10
    sto r1, tmp
#endif
#ifdef ARCH_RV64GC
    load tmp, uart
    mov r1, 77
    sto r1, tmp
    mov r1, 10
    sto r1, tmp
#endif
sleep:
    jmp sleep

.section .data
#ifdef ARCH_ARM64
uart:
    dd 0x09000000
#endif
#ifdef ARCH_RV64GC
uart:
    dd 0x10000000
#endif
