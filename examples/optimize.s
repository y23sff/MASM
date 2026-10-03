.section .text
#export _start
_start:
    mov r0, 40
    jmp work
    mov r0, 9
    add r0, 7
work:
    mov r1, r0
    mov r0, 60
    syscall

.section .text
#export spinner
spinner:
    mov r4, 0
spin:
    nop
    nop
    nop
    nop
    inc r4
    cmp r4, 1000
    jl spin
    ret
