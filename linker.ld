/* Start running at kmain (instead of the default _start). */
ENTRY(kmain)

/* The segment Limine will load, with permissions:
    4 = read, 2 = write, 1 = execute, added up (like chmod). */
PHDRS
{
    text PT_LOAD FLAGS(5);    /* 4+1: read + execute */
    rodata PT_LOAD FLAGS(4);  /* 4: read only */
    data PT_LOAD FLAGS(6);    /* 4+2: read + write */
}

SECTIONS
{
    /* "." is the current address. Start at the top 2 giB. */
    . = 0xffffffff80000000;

    /* Every .text section from every object file -> the text segment. */
    .text : { *(.text .text.*) } :text

    /* Permissions apply to whole 4 KiB pages, so each segment
        starts on a fresh page. */
    . = ALIGN(4096);
    .rodata : { *(.rodata .rodata.*) } :rodata

    . = ALIGN(4096);
    .data : { *(.data .data.*) } :data
    .bss  : { *(.bss .bss.*) *(COMMON) } :data

    /* Leftovers that only matter with exceptions or for tools: drop them. */
    /DISCARD/ : { *(.eh_frame*) *(.note .note.*) }
}