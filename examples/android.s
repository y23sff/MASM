.section .rodata
msg:
    string "hello from masm on android\n"

.section .text
#export main
main:
    mov r1, 1
    ldr r2, msg
    mov r3, 27
    mov r0, 4
    call write
    mov r0, 0
    call exit

#extern write
#extern exit
