"""버추얼박스용 부팅 구역의 틀을 만듭니다: esp.py <initrd.img> <출력 폴더>
우분투의 서명된 부팅 파일 자리는 비워 두고 위치만 esp.h에 적습니다. SonogonOS-VirtualBox.exe가 받아서 채웁니다."""
import os, subprocess, sys, tempfile
initrd, out = sys.argv[1:]
here = os.path.dirname(os.path.abspath(__file__))
FILES = [('BOOTX64.EFI', 'shimx64.efi', 966768), ('grubx64.efi', 'grubx64.efi', 2398088), ('mmx64.efi', 'mmx64.efi', 856280), ('vmlinuz', 'vmlinuz', 17295752)]
image, env = os.path.join(out, 'esp.img'), dict(os.environ, MTOOLS_SKIP_CHECK='1')
if os.path.exists(image): os.remove(image)
with open(image, 'wb') as f: f.truncate(64 << 20)
run = lambda *a: subprocess.run(a, check=True, env=env, stdout=subprocess.DEVNULL)
run('mkfs.vfat', '-F32', '-n', 'SONOGONOS', image)
run('mmd', '-i', image, '::EFI', '::EFI/BOOT', '::boot', '::boot/grub')
run('mcopy', '-i', image, os.path.join(here, '../boot/grub-vm.cfg'), '::boot/grub/grub.cfg')
run('mcopy', '-i', image, initrd, '::EFI/BOOT/initrd.img')
with tempfile.TemporaryDirectory() as d:
    for i, (name, _, size) in enumerate(FILES):
        p = os.path.join(d, name)
        with open(p, 'wb') as f: f.write(b'SONOGON-SLOT-%03d' % i); f.truncate(size)
        run('mcopy', '-i', image, p, '::EFI/BOOT/' + name)
data = bytearray(open(image, 'rb').read())
with open(os.path.join(out, 'esp.h'), 'w') as h:
    h.write(f'#define ESP_SIZE {len(data)}ULL\nstatic const struct {{ const WCHAR *name; ULONGLONG at; }} slots[] = {{\n')
    for i, (_, piece, size) in enumerate(FILES):
        mark = b'SONOGON-SLOT-%03d' % i
        at = data.index(mark); assert data.count(mark) == 1
        data[at:at + 16] = bytes(16); assert not any(data[at:at + size])
        h.write(f'    {{ L"{piece}", {at}ULL }},\n')
    h.write('};\n')
open(image, 'wb').write(data.rstrip(b'\0'))
print('부팅 구역 틀', os.path.getsize(image))
