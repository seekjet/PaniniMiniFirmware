/* nRF52805 memory layout */
MEMORY
{
    FLASH (rx) : ORIGIN = 0x00000000, LENGTH = 192K
    RAM   (rwx): ORIGIN = 0x20000000, LENGTH = 24K
}

/* Stack size */
__stack_size = 0x800; /* 2 KB */

/* Entry point */
ENTRY(Reset_Handler)

SECTIONS
{
    /* Vector table + code */
    .text :
    {
        KEEP(*(.isr_vector))
        *(.text*)
        *(.rodata*)
        KEEP(*(.init))
        KEEP(*(.fini))
    } > FLASH

    /* Flash source for .data initialisation */
    _sidata = LOADADDR(.data);
    /* Initialized data */
    .data : AT (ADDR(.text) + SIZEOF(.text))
    {
        _sdata = .;          /* start of .data in RAM */
        __data_start__ = .;
        *(.data*)
        __data_end__ = .;
        _edata = .;          /* end of .data in RAM */
    } > RAM

    /* Uninitialized data */
    .bss (NOLOAD) :
    {
        _sbss = .;           /* start of .bss */
        __bss_start__ = .;
        *(.bss*)
        *(COMMON)
        __bss_end__ = .;
        _ebss = .;           /* end of .bss */
    } > RAM

    /* Stack */
    .stack (NOLOAD):
    {
        . = ALIGN(8);
        __stack_start__ = .;
        . = . + __stack_size;
        __stack_end__ = .;
    } > RAM

    /* End of RAM */
    __end__ = .;
}
/* Initial stack pointer (used by startup) */
_estack = ORIGIN(RAM) + LENGTH(RAM);
