
MEMORY
{
    /* Verified 100% free 0xFF flash cave in UG901_BPU1006_V11 (0x9D01B4E0..0x9D01DFFF).
     * Strictly separated from DFU/EEPROM page at 0x9D01E000..0x9D01EFFF! */
    CFW_FLASH (rx) : ORIGIN = 0x9D01B800, LENGTH = 0x2800
}

SECTIONS
{
    .text 0x9D01B800 : {
        *(.text.cfw_header)
        *(.text .text.*)
    } > CFW_FLASH

    .rodata : ALIGN(4) {
        *(.rodata .rodata.*)
    } > CFW_FLASH

    .data : {
        *(.data .data.* .sdata .sdata.*)
    } > CFW_FLASH

    .bss : {
        *(.bss .bss.* .sbss .sbss.*)
    } > CFW_FLASH

    /DISCARD/ : {
        *(.reginfo)
        *(.MIPS.abiflags)
        *(.pdr)
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }

    ASSERT(SIZEOF(.data) == 0, "CFW must have zero .data (use CFW_STATE in SRAM)")
    ASSERT(SIZEOF(.bss)  == 0, "CFW must have zero .bss (use CFW_STATE in SRAM)")
    ASSERT((. - 0x9D01B800) <= 0x2800, "CFW exceeds 10 KiB flash cave!")
}
