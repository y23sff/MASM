.section .rodata
fmt:
    string "value=%d\n"

#extern printf
#extern exit

.section .text
#export main
main:
    mov r6, 0
loop:
    cmp r6, 5
    jge done
    push r6
    ldr r1, fmt
    mov r2, r6
    mov r0, 0
    call printf
    pop r6
    inc r6
    jmp loop
done:
    mov r1, 0
    mov r0, 0
    call exit
