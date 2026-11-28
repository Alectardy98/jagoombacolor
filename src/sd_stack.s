    .section .text
    .arm
    .global sd_stack_call
    .type sd_stack_call, %function
sd_stack_call:
    stmfd sp!, {r4,lr}
    mov r4,sp
    ldr sp,=sd_stack_end
    mov r12,r0
    mov r0,r1
    adr lr,1f
    bx r12
1:  mov sp,r4
    ldmfd sp!, {r4,lr}
    bx lr
    .section .sbss.sd_stack,"aw",%nobits
    .balign 8
    .global sd_stack_start
sd_stack_start:
    .space 8192
    .global sd_stack_end
sd_stack_end:
