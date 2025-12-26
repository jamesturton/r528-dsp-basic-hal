/*
 * Linker script for R528/T113 HiFi4 DSP (Call0 ABI)
 *
 * Memory layout for the HiFi4 DSP on Allwinner R528/T113:
 * - DSP local SRAM for instruction/data
 * - Access to system peripherals
 *
 * Note: Adjust these addresses based on your specific configuration
 * and how the ARM core sets up the DSP memory map.
 */

/* Entry point */
ENTRY(_start)

/* Memory regions */
MEMORY
{
    /* DSP Instruction RAM - typically 64KB-256KB depending on configuration */
    IRAM (rwx) : ORIGIN = 0x00400000, LENGTH = 64K
    
    /* DSP Data RAM */
    DRAM (rw)  : ORIGIN = 0x00420000, LENGTH = 64K
}

/* Stack and heap sizes */
__stack_size = 8K;
__heap_size = 16K;

SECTIONS
{
    /* Code section */
    .text : ALIGN(4)
    {
        _stext = .;
        
        /* Reset and exception vectors first */
        KEEP(*(.vectors))
        KEEP(*(.vectors.*))
        
        /* Init code */
        KEEP(*(.init))
        KEEP(*(.init.*))
        
        /* Literal pools - place before/interleaved with code */
        *(.literal .literal.* .stub .gnu.warning .gnu.linkonce.literal.*)
        *(.gnu.linkonce.t.*.literal)
        
        /* Main code */
        *(.text)
        *(.text.*)
        *(.gnu.linkonce.t.*)
        
        /* More literals that might be generated */
        *(.literal.*)
        
        /* Read-only data embedded in text for l32r access */
        . = ALIGN(4);
        *(.rodata)
        *(.rodata.*)
        *(.rodata1)
        *(.gnu.linkonce.r.*)
        
        /* C++ constructors/destructors */
        . = ALIGN(4);
        __CTOR_LIST__ = .;
        KEEP(*(.ctors))
        __CTOR_END__ = .;
        
        __DTOR_LIST__ = .;
        KEEP(*(.dtors))
        __DTOR_END__ = .;
        
        . = ALIGN(4);
        _etext = .;
    } > IRAM

    /* Initialized data */
    .data : ALIGN(4)
    {
        _sdata = .;
        
        *(.data)
        *(.data.*)
        *(.gnu.linkonce.d.*)
        
        . = ALIGN(4);
        _edata = .;
    } > DRAM AT > IRAM

    /* Load address for .data section (for copying at startup) */
    _sidata = LOADADDR(.data);

    /* Uninitialized data (BSS) */
    .bss (NOLOAD) : ALIGN(4)
    {
        _sbss = .;
        __bss_start__ = .;
        
        *(.bss)
        *(.bss.*)
        *(.gnu.linkonce.b.*)
        *(COMMON)
        
        . = ALIGN(4);
        _ebss = .;
        __bss_end__ = .;
    } > DRAM

    /* Heap */
    .heap (NOLOAD) : ALIGN(8)
    {
        __heap_start = .;
        . += __heap_size;
        __heap_end = .;
    } > DRAM

    /* Stack */
    .stack (NOLOAD) : ALIGN(16)
    {
        __stack_start = .;
        . += __stack_size;
        __stack_end = .;
        __stack_top = .;
    } > DRAM

    /* Debug information (optional, removed in release builds) */
    .debug_info     0 : { *(.debug_info)     }
    .debug_abbrev   0 : { *(.debug_abbrev)   }
    .debug_line     0 : { *(.debug_line)     }
    .debug_frame    0 : { *(.debug_frame)    }
    .debug_str      0 : { *(.debug_str)      }
    .debug_loc      0 : { *(.debug_loc)      }
    .debug_ranges   0 : { *(.debug_ranges)   }

    /* Discard sections */
    /DISCARD/ :
    {
        *(.note.GNU-stack)
        *(.comment)
    }
}

/* Provide symbols for startup code */
PROVIDE(_stack_top = __stack_top);
PROVIDE(_heap_start = __heap_start);
PROVIDE(_heap_end = __heap_end);
