; 비트맵 묶음을 커널 안에 넣습니다.
section .rodata
global hangul_bits, glyph_bits, icon_bits
align 4
icon_bits:   incbin "assets/icons.bin"
hangul_bits: incbin "assets/hangul.bin"
glyph_bits:  incbin "assets/glyphs.bin"
section .note.GNU-stack noalloc noexec nowrite progbits
