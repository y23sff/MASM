.section .rodata
msg:
    string "hello from masm\n"

.section .text
#export _start
_start:
    mov r1, 1
    ldr r2, msg
    mov r3, 17
    mov r0, 1
    syscall
    xor r1, r1
    mov r0, 60
    syscall
