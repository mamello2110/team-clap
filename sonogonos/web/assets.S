# 비트맵 묶음을 WebAssembly 안에 넣습니다.
.macro BLOB name, file
    .section .rodata.\name,"",@
    .globl \name
    .p2align 2
    .type \name,@object
\name:
    .incbin "\file"
.L\name\()_end:
    .size \name, .L\name\()_end-\name
.endm
BLOB icon_bits, "assets/icons.bin"
BLOB hangul_bits, "assets/hangul.bin"
BLOB glyph_bits, "assets/glyphs.bin"
