# SonogonOS 빌드
#   make        build/sonogonos.img(1.44MB 디스크)와 build/sonogonos.iso(CD) 만들기
#   make run    QEMU로 실행
#   make web    build/web에 브라우저 버전 만들기 (clang, lld 필요)
#   make exe    build/SonogonOS.exe(부팅 USB를 만들어 주는 윈도우 프로그램) 만들기
#   make test   QEMU로 부팅해서 자동 점검
CC      := gcc
CFLAGS  := -m32 -march=i686 -mno-sse -mno-mmx -std=gnu11 -O2 -ffreestanding -fno-pic -fno-pie \
           -fno-stack-protector -fno-asynchronous-unwind-tables -fno-strict-aliasing \
           -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -MMD
B       := build
SRC     := $(wildcard kernel/*.c pc/*.c apps/*.c assets/*.c)
OBJ     := $(SRC:%.c=$(B)/%.o) $(B)/pc/entry.o $(B)/assets/assets.o
QEMU    := qemu-system-i386 -m 128 -rtc base=localtime

all: $(B)/sonogonos.img $(B)/sonogonos.iso

$(B)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c $< -o $@

$(B)/%.o: %.asm
	@mkdir -p $(@D)
	nasm -f elf32 $< -o $@

$(B)/assets/assets.o: $(wildcard assets/*.bin)

$(B)/kernel.elf: $(OBJ) pc/linker.ld
	ld -m elf_i386 --no-warn-rwx-segments -T pc/linker.ld -o $@ $(OBJ)

$(B)/kernel.bin: $(B)/kernel.elf
	objcopy -O binary $< $@

# 부트로더 4KB + 커널, 나머지는 0으로 채워 1.44MB 플로피 크기로
$(B)/sonogonos.img: boot/boot.asm $(B)/kernel.bin
	nasm -f bin -DKERNEL_SECTORS=$$(( ($$(stat -c %s $(B)/kernel.bin) + 511) / 512 )) boot/boot.asm -o $(B)/boot.bin
	cat $(B)/boot.bin $(B)/kernel.bin > $@
	test $$(stat -c %s $@) -le 1474560
	truncate -s 1474560 $@

# CD: 예전 PC(BIOS)는 sonogonos.img로, 요즘 PC(UEFI)는 efi.img로 켜짐
$(B)/efi.img: $(B)/BOOTX64.EFI
	rm -f $@ && truncate -s 1440K $@ && mkfs.vfat $@ > /dev/null
	mmd -i $@ ::/EFI ::/EFI/BOOT && mcopy -i $@ $< ::/EFI/BOOT/

$(B)/sonogonos.iso: $(B)/sonogonos.img $(B)/efi.img
	rm -rf $(B)/iso && mkdir -p $(B)/iso && cp $^ $(B)/iso/
	xorriso -as mkisofs -quiet -V SONOGONOS -b sonogonos.img -c boot.cat \
	    -eltorito-alt-boot -e efi.img -no-emul-boot -o $@ $(B)/iso

run: $(B)/sonogonos.img
	$(QEMU) -drive file=$<,format=raw,if=floppy -boot a

test: test-bios test-uefi
test-bios: all
	python3 tests/smoke.py $(B)
test-uefi: all $(B)/usb.img
	python3 tests/uefi.py $(B)

# 브라우저 버전: 같은 kernel/과 apps/를 WebAssembly로 컴파일하고 pc/ 대신 web/machine.c를 붙임
WSRC    := $(wildcard kernel/*.c apps/*.c assets/*.c web/*.c)
web: $(B)/web/sonogonos.wasm $(B)/web/index.html

$(B)/web/index.html: web/index.html
	@mkdir -p $(@D)
	cp $< $@

$(B)/web/sonogonos.wasm: $(WSRC) web/assets.S $(wildcard kernel/*.h assets/*.h assets/*.bin)
	@mkdir -p $(@D)
	clang --target=wasm32 -std=gnu11 -O2 -mbulk-memory -ffreestanding -nostdlib -fno-strict-aliasing \
	    -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Wno-initializer-overrides \
	    -Wl,--no-entry -Wl,--strip-all -Wl,-z,stack-size=262144 -Wl,--initial-memory=100663296 \
	    -o $@ $(WSRC) web/assets.S

# UEFI PC용: 역시 같은 kernel/과 apps/에 uefi/를 붙임. USB의 EFI/BOOT/BOOTX64.EFI에 넣으면 켜짐
USRC    := $(wildcard kernel/*.c apps/*.c assets/*.c uefi/*.c) pc/common.c pc/ps2.c uefi/assets.S
UOBJ    := $(addprefix $(B)/x64/,$(addsuffix .obj,$(USRC)))
$(B)/x64/%.obj: %
	@mkdir -p $(@D)
	clang --target=x86_64-unknown-windows -std=gnu11 -O2 -ffreestanding -fshort-wchar -mno-red-zone -mno-stack-arg-probe \
	    -fno-strict-aliasing -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -MMD -c $< -o $@
$(B)/x64/uefi/assets.S.obj: $(wildcard assets/*.bin)
$(B)/BOOTX64.EFI: $(UOBJ)
	lld-link -subsystem:efi_application -entry:efi_main -nodefaultlib -out:$@ $(UOBJ)

# 윈도우용 EXE: 위의 BOOTX64.EFI를 품고 있다가 USB에 넣어 줌 (gcc-mingw-w64-x86-64 필요)
exe: $(B)/SonogonOS.exe
$(B)/SonogonOS.exe: windows/setup.c windows/setup.rc windows/setup.manifest windows/logo.ico $(B)/BOOTX64.EFI
	x86_64-w64-mingw32-windres -c 65001 -I windows -I $(B) windows/setup.rc -o $(B)/setup.res.o
	x86_64-w64-mingw32-gcc -std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers \
	    -municode -mwindows -static -s -o $@ windows/setup.c $(B)/setup.res.o -lcomctl32 -lshell32 -ladvapi32

# 시험용 USB 이미지 (mtools, dosfstools 필요)
$(B)/usb.img: $(B)/BOOTX64.EFI
	rm -f $@ && truncate -s 64M $@ && mkfs.vfat -F 32 $@ > /dev/null
	mmd -i $@ ::/EFI ::/EFI/BOOT && mcopy -i $@ $< ::/EFI/BOOT/

clean:
	rm -rf $(B)

-include $(OBJ:.o=.d) $(UOBJ:.obj=.d)
.PHONY: all run test test-bios test-uefi web exe clean
