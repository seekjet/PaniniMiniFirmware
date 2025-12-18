.syntax unified
.cpu cortex-m4
.thumb

.extern main
.extern SystemInit

.section .isr_vector, "a", %progbits
.type g_pfnVectors, %object
.global g_pfnVectors
g_pfnVectors:
    .word _estack
    .word Reset_Handler
    .word Default_Handler        /* NMI */
    .word Default_Handler        /* HardFault */
    .word Default_Handler
    .word Default_Handler
    .word Default_Handler
    .word Default_Handler
    .word Default_Handler
    .word Default_Handler
    .word Default_Handler
    .word Default_Handler
    .word Default_Handler
    .word Default_Handler
    .word Default_Handler
    .word Default_Handler

    /* External IRQs */
    .word RTC0_IRQHandler        /* IRQ 11 */
    .word RTC1_IRQHandler        /* IRQ 12 */
    .word Default_Handler        /* IRQ 13 */
    .word Default_Handler        /* IRQ 14 */
    /* rest can be Default_Handler */

.section .text.Reset_Handler
.global Reset_Handler
.type   Reset_Handler, %function
Reset_Handler:
    ldr r0, =_estack
    mov sp, r0

    bl SystemInit
    /* Copy .data from flash to RAM */
    ldr r0, =_sidata
    ldr r1, =_sdata
    ldr r2, =_edata
    1:
    cmp r1, r2
    ittt lt
    ldrlt r3, [r0], #4
    strlt r3, [r1], #4
    blt 1b

    /* Zero .bss */
    ldr r0, =_sbss
    ldr r1, =_ebss
    movs r2, #0
    2:
    cmp r0, r1
    it lt
    strlt r2, [r0], #4
    blt 2b
    bl main

LoopForever:
    b LoopForever

.section .text.Default_Handler
Default_Handler:
    b Default_Handler

.weak RTC0_IRQHandler
RTC0_IRQHandler:
    b Default_Handler

.weak RTC1_IRQHandler
RTC1_IRQHandler:
    b Default_Handler
