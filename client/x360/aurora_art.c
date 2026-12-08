// Aurora box cover and background (.asset files from tools/make-aurora-asset-files.py), embedded in the XEX so app
// updates bring them too. The assembler finds them through -Wa,-I (client/x360/CMakeLists.txt).
__asm__(".section .rodata.tube360_aurora,\"a\"\n"
        ".balign 16\n"
        ".global tube360_aurora_gc\n"
        "tube360_aurora_gc:\n"
        ".incbin \"GC58545542.asset\"\n"
        ".global tube360_aurora_gc_end\n"
        "tube360_aurora_gc_end:\n"
        ".balign 16\n"
        ".global tube360_aurora_bk\n"
        "tube360_aurora_bk:\n"
        ".incbin \"BK58545542.asset\"\n"
        ".global tube360_aurora_bk_end\n"
        "tube360_aurora_bk_end:\n"
        ".previous\n");
