.section .data
callbacks:
    dq inc_it
    dq double_it
slots:
    resq 4

.section .text
#export _start
inc_it:
    inc r1
    ret
double_it:
    shl r1, 1
    ret
_start:
    lod r0, sp, 0
    ldr tmp, double_it
    mov r1, 21
    call tmp
    sto byte r1, sp, 0
    sld byte r2, sp, 0
    mov r1, r2
    mov r0, 60
    syscall
