# 비트맵 묶음을 EFI(PE) 파일 안에 넣습니다.
.macro BLOB name, file
    .section .rdata,"dr"
    .globl \name
    .p2align 2
\name:
    .incbin "\file"
.endm
BLOB icon_bits, "assets/icons.bin"
BLOB hangul_bits, "assets/hangul.bin"
BLOB glyph_bits, "assets/glyphs.bin"
