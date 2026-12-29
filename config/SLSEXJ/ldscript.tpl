MEMORY
{
    text : origin = $ORIGIN
}

SECTIONS
{
    GROUP:
    {
        $SECTIONS
        .stack ALIGN(0x100):{}
    } > text

    // The Last Story's original linker defined __ArenaLo equal to
    // _db_stack_addr (0x8089B3B0) without the standard +0x1f rounding
    // that decomp-toolkit's default template applies. The default
    // template computes 0x8089B3C0, which mismatches the two code
    // references to __ArenaLo (OSInit, InitMetroTRK_BBA).
    _stack_end = _f_sbss2 + SIZEOF(.sbss2);
    _stack_addr = (_stack_end + $STACKSIZE + 0x7) & ~0x7;
    _db_stack_addr = (_stack_addr + 0x2000);
    _db_stack_end = _stack_addr;
    __ArenaLo = _db_stack_addr;
    __ArenaHi = $ARENAHI;
}

FORCEACTIVE
{
    $FORCEACTIVE
}
