# SonogonOS 빌드
#   make        build/sonogonos.img(1.44MB 디스크)와 build/sonogonos.iso(CD) 만들기
#   make run    QEMU로 실행
#   make test   QEMU로 부팅해서 자동 점검
CC      := gcc
CFLAGS  := -m32 -march=i686 -mno-sse -mno-mmx -std=gnu11 -O2 -ffreestanding -fno-pic -fno-pie \
           -fno-stack-protector -fno-asynchronous-unwind-tables -fno-strict-aliasing \
           -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -MMD
B       := build
SRC     := $(wildcard kernel/*.c apps/*.c assets/*.c)
OBJ     := $(SRC:%.c=$(B)/%.o) $(B)/kernel/entry.o $(B)/assets/assets.o
QEMU    := qemu-system-i386 -m 128 -rtc base=localtime

all: $(B)/sonogonos.img $(B)/sonogonos.iso

$(B)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c $< -o $@

$(B)/%.o: %.asm
	@mkdir -p $(@D)
	nasm -f elf32 $< -o $@

$(B)/assets/assets.o: $(wildcard assets/*.bin)

$(B)/kernel.elf: $(OBJ) kernel/linker.ld
	ld -m elf_i386 --no-warn-rwx-segments -T kernel/linker.ld -o $@ $(OBJ)

$(B)/kernel.bin: $(B)/kernel.elf
	objcopy -O binary $< $@

# 부트로더 4KB + 커널, 나머지는 0으로 채워 1.44MB 플로피 크기로
$(B)/sonogonos.img: boot/boot.asm $(B)/kernel.bin
	nasm -f bin -DKERNEL_SECTORS=$$(( ($$(stat -c %s $(B)/kernel.bin) + 511) / 512 )) boot/boot.asm -o $(B)/boot.bin
	cat $(B)/boot.bin $(B)/kernel.bin > $@
	test $$(stat -c %s $@) -le 1474560
	truncate -s 1474560 $@

$(B)/sonogonos.iso: $(B)/sonogonos.img
	rm -rf $(B)/iso && mkdir -p $(B)/iso && cp $< $(B)/iso/
	xorriso -as mkisofs -quiet -V SONOGONOS -b sonogonos.img -c boot.cat -o $@ $(B)/iso

run: $(B)/sonogonos.img
	$(QEMU) -drive file=$<,format=raw,if=floppy -boot a

test: all
	python3 tests/smoke.py $(B)

clean:
	rm -rf $(B)

-include $(OBJ:.o=.d)
.PHONY: all run test clean
