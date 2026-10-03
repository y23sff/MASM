.section .text
#export _start
_start:
    mov r0, 40
    mov r1, 42
    jne r0, r1, done
    mov r0, 0
done:
    mov r1, r0
    mov r0, 60
    syscall
