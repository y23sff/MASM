[REAL]
[CPU-ENTRY]

    mov r0, 0x0E42
    int 0x10
    mov r0, 0x0E4F
    int 0x10
    mov r0, 0x0E4F
    int 0x10
    mov r0, 0x0E54
    int 0x10

    swc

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

halt:
    hlt
    jmp halt
