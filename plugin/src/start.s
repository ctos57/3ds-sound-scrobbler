.section .crt0, "ax"
.arm
.global _start
_start:
    push {r0-r12, lr}
    mrs r4, cpsr
    mov r5, sp
    bic sp, sp, #7
    bl plugin_main
    mov sp, r5
    msr cpsr_f, r4
    pop {r0-r12, pc}
