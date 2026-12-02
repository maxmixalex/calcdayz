ENTRY(_start)
SECTIONS
{
    . = 0x8C052800;
    _code_start = .;
    .text : { *(.text .text.*) *(.rodata .rodata.*) }
    .data : { *(.data .data.*) . = ALIGN(4); LONG(0); _code_end = .; }
    .bss (NOLOAD) : { _bss_start = .; *(.bss .bss.*) *(COMMON) . = ALIGN(4); _bss_end = .; }
    ASSERT(_bss_end <= 0x8C0A5000, "Code and state exceed the ClassPad VRAM-backup work area")
    . = 0x8CFF0000;
    .bootstrap.start : { KEEP(*(.bootstrap.start)) }
    . = 0x8CFF0010;
    .hollyhock_name : { KEEP(*(.hollyhock_name)) }
    .hollyhock_description : { KEEP(*(.hollyhock_description)) }
    .hollyhock_author : { KEEP(*(.hollyhock_author)) }
    .hollyhock_version : { KEEP(*(.hollyhock_version)) }
    .bootstrap.text : { KEEP(*(.bootstrap.text)) }
    .bootstrap.data : { KEEP(*(.bootstrap.data)) }
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
