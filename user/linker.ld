ENTRY(_start)

PHDRS {
    text PT_LOAD FLAGS(5);   /* PF_R | PF_X */
    data PT_LOAD FLAGS(6);   /* PF_R | PF_W */
}

SECTIONS {
    . = 0x400000;

    .text   : { *(.text .text.*) } :text
    .rodata : { *(.rodata .rodata.*) } :text

    . = ALIGN(4096);

    .data   : { *(.data .data.*) } :data
    .bss    : { *(.bss .bss.* COMMON) } :data

    /DISCARD/ : { *(.eh_frame*) *(.note*) *(.comment*) }
}