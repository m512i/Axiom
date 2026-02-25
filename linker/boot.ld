ENTRY(_start)

SECTIONS
{

    . = 0x7C00;

    .stage1 :
    {
        *(.stage1)
        *(.stage1.*)
    }

    . = 0x7E00;

    .stage2 :
    {
        *(.stage2)
        *(.stage2.*)
    }

    .text :
    {
        *(.text)
        *(.text.*)
    }

    .data :
    {
        *(.data)
        *(.data.*)
    }

    .bss :
    {
        *(.bss)
        *(.bss.*)
    }

    /DISCARD/ :
    {
        *(.comment)
        *(.note)
        *(.note.*)
    }
}
