; SonogonOS 부트로더
;
; 1단계(첫 512바이트)는 BIOS가 0x7C00에 올려 줍니다. 여기서 2단계를 읽습니다.
; 2단계는 커널을 1MB 위치에 올리고, 메모리 지도와 그래픽 모드를 준비한 뒤
; 32비트 보호 모드로 넘어가 커널을 시작합니다.
;
; 플로피 이미지, 플로피 에뮬레이션 CD(ISO), 하드디스크 모두 같은 CHS 읽기로 동작합니다.

%ifndef KERNEL_SECTORS
%error "KERNEL_SECTORS를 지정해야 합니다 (Makefile 참고)"
%endif

BOOT_SECTORS  equ 8                 ; 1단계 + 2단계 = 4KB
KERNEL_LBA    equ BOOT_SECTORS
KERNEL_ADDR   equ 0x100000
BOOTINFO      equ 0x0500            ; kernel/boot.h의 struct bootinfo와 같은 배치
E820_BUF      equ 0x1000
E820_MAX      equ 64
VBE_INFO      equ 0x2000
VBE_MODE      equ 0x2200
DISK_SEG      equ 0x1000            ; 물리 주소 0x10000

bits 16
org 0x7C00

    jmp short entry
    nop
    ; 일부 BIOS가 참고하는 디스크 정보 (1.44MB 플로피)
    db 'SONOGON '
    dw 512
    db 1
    dw 1
    db 2
    dw 224
    dw 2880
    db 0xF0
    dw 9
    dw 18
    dw 2
    dd 0
    dd 0
    db 0, 0, 0x29
    dd 0x534F4E4F
    db 'SONOGONOS  '
    db '        '

entry:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    jmp 0:.start                    ; CS를 0으로 맞춤
.start:
    sti
    cld
    mov [drive], dl

    ; 디스크 구조를 물어보고, 실패하면 1.44MB 플로피 값을 씁니다.
    mov ah, 0x08
    xor di, di
    int 0x13
    jc .geometry_done
    and cx, 0x3F
    jz .geometry_done
    mov [spt], cx
    movzx ax, dh
    inc ax
    mov [heads], ax
.geometry_done:
    xor ax, ax
    mov ds, ax
    mov es, ax

    mov ax, 1
    mov cx, BOOT_SECTORS - 1
    mov bx, 0x7E00
.load:
    push ax
    push cx
    push bx
    call read_track
    pop bx
    pop cx
    pop dx                          ; dx = 이번에 읽기 시작한 LBA
    sub cx, ax
    add dx, ax
    shl ax, 9
    add bx, ax
    mov ax, dx
    test cx, cx
    jnz .load
    jmp stage2

; 트랙 끝을 넘지 않는 만큼만 읽습니다.
; 입력: ax = LBA, cx = 남은 섹터 수, es:bx = 버퍼   출력: ax = 읽은 섹터 수
read_track:
    xor dx, dx
    div word [spt]                  ; ax = 트랙, dx = 트랙 안의 섹터
    mov si, [spt]
    sub si, dx
    cmp si, cx
    jbe .count_ok
    mov si, cx
.count_ok:
    mov cx, dx
    inc cx
    xor dx, dx
    div word [heads]                ; ax = 실린더, dx = 헤드
    mov dh, dl
    mov ch, al
    shl ah, 6
    or cl, ah
    mov dl, [drive]
    mov di, 5
.retry:
    mov ax, si
    mov ah, 0x02
    int 0x13
    jnc .done
    xor ax, ax
    int 0x13
    dec di
    jnz .retry
    mov si, msg_disk
    jmp fail
.done:
    mov ax, si
    ret

fail:
    call print
.halt:
    hlt
    jmp .halt

print:                              ; si = 0으로 끝나는 문자열
    lodsb
    test al, al
    jz .done
    mov ah, 0x0E
    mov bx, 7
    int 0x10
    jmp print
.done:
    ret

drive:    db 0
spt:      dw 18
heads:    dw 2
msg_disk: db 13, 10, 'Disk read error', 0

    times 510 - ($ - $$) db 0
    dw 0xAA55

; ------------------------------------------------------------------ 2단계

stage2:
    mov si, msg_loading
    call print

    ; A20: 1MB 위쪽 메모리를 쓰기 위한 준비
    mov ax, 0x2401
    int 0x15
    in al, 0x92
    test al, 2
    jnz .a20_done
    or al, 2
    and al, 0xFE
    out 0x92, al
.a20_done:

    ; 커널: 디스크 -> 0x10000 -> (BIOS 블록 복사) -> 1MB
.load_kernel:
    mov ax, DISK_SEG
    mov es, ax
    xor bx, bx
    mov ax, [lba]
    mov cx, [left]
    call read_track
    add [lba], ax
    sub [left], ax

    push ax
    mov cx, ax
    shl cx, 8                       ; 섹터 -> 워드
    mov eax, [dest]
    mov [move_dst + 2], ax
    shr eax, 16
    mov [move_dst + 4], al
    mov [move_dst + 7], ah
    xor ax, ax
    mov es, ax
    mov si, move_table
    mov ah, 0x87
    int 0x15
    mov si, msg_memory
    jc fail
    pop ax
    movzx eax, ax
    shl eax, 9
    add [dest], eax

    test byte [lba], 0x40           ; 가끔씩 진행 표시
    setnz al
    cmp al, [dot]
    je .no_dot
    mov [dot], al
    mov si, msg_dot
    call print
.no_dot:
    cmp word [left], 0
    jne .load_kernel

    ; 메모리 지도 (E820)
    xor ebx, ebx
    xor bp, bp
    mov di, E820_BUF
.e820:
    mov eax, 0xE820
    mov edx, 0x534D4150
    mov ecx, 24
    int 0x15
    jc .e820_done
    cmp eax, 0x534D4150
    jne .e820_done
    inc bp
    add di, 24
    test ebx, ebx
    jz .e820_done
    cmp bp, E820_MAX
    jb .e820
.e820_done:
    mov [BOOTINFO + 12], bp
    mov word [BOOTINFO + 14], E820_BUF

    ; 그래픽 모드: 원하는 순서대로 찾아서 처음 되는 것을 씁니다.
    mov dword [VBE_INFO], 'VBE2'
    mov di, VBE_INFO
    mov ax, 0x4F00
    int 0x10
    cmp ax, 0x004F
    jne .no_video
    mov bp, wanted
.next_wanted:
    cmp word [bp], 0
    je .no_video
    mov ax, [VBE_INFO + 16]
    mov fs, ax
    mov si, [VBE_INFO + 14]
.next_mode:
    mov cx, [fs:si]
    add si, 2
    cmp cx, 0xFFFF
    je .not_found
    push si
    push cx
    push bp
    push fs
    xor ax, ax
    mov es, ax
    mov di, VBE_MODE
    mov ax, 0x4F01
    int 0x10
    pop fs
    pop bp
    pop cx
    pop si
    cmp ax, 0x004F
    jne .next_mode
    mov al, [VBE_MODE]
    and al, 0x99                    ; 지원 + 컬러 + 그래픽 + 선형 프레임버퍼
    cmp al, 0x99
    jne .next_mode
    cmp byte [VBE_MODE + 27], 6     ; 다이렉트 컬러
    jne .next_mode
    cmp byte [VBE_MODE + 32], 16    ; 빨강이 16번 비트부터 (XRGB)
    jne .next_mode
    mov ax, [VBE_MODE + 18]
    cmp ax, [bp]
    jne .next_mode
    mov ax, [VBE_MODE + 20]
    cmp ax, [bp + 2]
    jne .next_mode
    mov al, [VBE_MODE + 25]
    cmp al, [bp + 4]
    jne .next_mode

    push si
    push bp
    push fs
    mov bx, cx
    or bx, 0x4000
    mov ax, 0x4F02
    int 0x10
    pop fs
    pop bp
    pop si
    cmp ax, 0x004F
    jne .next_mode

    mov eax, [VBE_MODE + 40]
    mov [BOOTINFO + 0], eax
    mov ax, [VBE_MODE + 16]
    mov [BOOTINFO + 4], ax
    mov ax, [VBE_MODE + 18]
    mov [BOOTINFO + 6], ax
    mov ax, [VBE_MODE + 20]
    mov [BOOTINFO + 8], ax
    movzx ax, byte [VBE_MODE + 25]
    mov [BOOTINFO + 10], ax
    jmp .enter_pm
.not_found:
    add bp, 6
    jmp .next_wanted
.no_video:
    mov si, msg_video
    jmp fail

.enter_pm:
    cli
    lgdt [gdt_ptr]
    mov eax, cr0
    or al, 1
    mov cr0, eax
    jmp dword 0x08:pm_entry

bits 32
pm_entry:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x7C00
    mov ebx, BOOTINFO
    mov eax, KERNEL_ADDR
    jmp eax

align 8
gdt:
    dq 0
    dq 0x00CF9A000000FFFF           ; 코드: 0~4GB
    dq 0x00CF92000000FFFF           ; 데이터: 0~4GB
gdt_ptr:
    dw $ - gdt - 1
    dd gdt

align 8
move_table:                         ; INT 15h AH=87h용 표
    times 16 db 0
move_src:
    dw 0xFFFF, 0x0000
    db 0x01, 0x93, 0x00, 0x00       ; 0x010000
move_dst:
    dw 0xFFFF, 0x0000
    db 0x10, 0x93, 0x00, 0x00       ; 0x100000부터 증가
    times 16 db 0

lba:   dw KERNEL_LBA
left:  dw KERNEL_SECTORS
dest:  dd KERNEL_ADDR
dot:   db 0

wanted:                             ; 가로, 세로, 비트
    dw 1024, 768, 32
    dw 1024, 768, 24
    dw 800, 600, 32
    dw 800, 600, 24
    dw 0

msg_loading: db 'SonogonOS ', 0
msg_dot:     db '.', 0
msg_memory:  db 13, 10, 'Memory copy error', 0
msg_video:   db 13, 10, 'This computer has no supported graphics mode (VBE 800x600 or higher).', 0

    times BOOT_SECTORS * 512 - ($ - $$) db 0
