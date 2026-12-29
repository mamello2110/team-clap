; 커널 시작점과 인터럽트 입구
bits 32

extern kmain, isr_handler, __bss_start, __bss_end
global _start, isr_table

section .text.start
_start:
    mov edi, __bss_start
    mov ecx, __bss_end
    sub ecx, edi
    shr ecx, 2
    xor eax, eax
    cld
    rep stosd
    mov esp, stack_top

    mov eax, cr0                    ; 계산기가 쓰는 FPU 켜기
    and eax, ~0x0C                  ; EM, TS 끄기
    or eax, 0x22                    ; MP, NE 켜기
    mov cr0, eax
    fninit

    push ebx                        ; struct bootinfo *
    call kmain
.halt:
    cli
    hlt
    jmp .halt

section .text
%macro ISR 1
isr%1:
%if %1 = 8 || (%1 >= 10 && %1 <= 14) || %1 = 17 || %1 = 21 || %1 = 29 || %1 = 30
    push dword %1                   ; 오류 코드는 CPU가 이미 넣음
%else
    push dword 0
    push dword %1
%endif
    jmp isr_common
%endmacro

%assign i 0
%rep 48
    ISR i
%assign i i+1
%endrep

isr_common:
    pushad
    push ds
    push es
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    cld
    push esp                        ; struct regs *
    call isr_handler
    add esp, 4
    pop es
    pop ds
    popad
    add esp, 8
    iretd

section .rodata
isr_table:
%assign i 0
%rep 48
    dd isr%+i
%assign i i+1
%endrep

section .bss
align 16
    resb 65536
stack_top:

section .note.GNU-stack noalloc noexec nowrite progbits
