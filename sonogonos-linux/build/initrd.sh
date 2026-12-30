#!/bin/bash
# chroot 안에서 실행: 시동 파일(initrd)을 만듭니다.  initrd.sh <boot 폴더> <출력 파일>
set -eu -o pipefail
B=$1 OUT=$2
KV=$(ls /usr/lib/modules | head -n 1)
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
mkdir -p "$D"/{usr/bin,usr/sbin,usr/lib/x86_64-linux-gnu,usr/lib64,etc,run,proc,sys,dev,root,tmp}
for l in bin sbin lib lib64; do ln -s usr/$l "$D/$l"; done

put() {                                              # 파일과, 실행 파일이면 필요한 라이브러리까지
    local f; f=$(realpath "$1")
    mkdir -p "$D$(dirname "$1")" "$D$(dirname "$f")"
    [ -e "$D$f" ] || cp -a "$f" "$D$f"
    [ "$f" = "$1" ] || [ -e "$D$1" ] || cp -a "$1" "$D$1"
    ldd "$f" 2>/dev/null | grep -oE '/[^ ]+' | while read -r lib; do
        [ -e "$D$lib" ] || { mkdir -p "$D$(dirname "$lib")"; cp -L "$lib" "$D$lib"; }
    done || true
}

BB=/usr/bin/busybox                                 # busybox-initramfs에는 dd가 없음
install -m 755 "$BB" "$D/usr/bin/busybox"; ldd "$BB" 2>/dev/null | grep -oE '/[^ ]+' | while read -r l; do mkdir -p "$D$(dirname "$l")"; cp -L "$l" "$D$l"; done || true
for f in /usr/sbin/{losetup,blkid,blockdev,dmsetup,e2fsck,mkfs.ext4,mke2fs} /usr/bin/{dash,mount,kmod,udevadm} /usr/sbin/modprobe \
         /usr/lib/systemd/systemd-udevd /usr/lib/udev/{ata_id,scsi_id} /etc/mke2fs.conf \
         /usr/bin/plymouth /usr/sbin/plymouthd /usr/lib/x86_64-linux-gnu/plymouth/{script.so,label-freetype.so,renderers/drm.so,renderers/frame-buffer.so} \
         /usr/lib/x86_64-linux-gnu/lib{kmod.so.2,blkid.so.1,acl.so.1} `# udev가 실행 중에 불러오는 것` \
         /usr/share/plymouth/plymouthd.defaults /etc/plymouth/plymouthd.conf; do
    [ -e "$f" ] && put "$f" || echo "없음: $f" >&2
done
for r in 50-udev-default 55-dm 60-persistent-storage 60-persistent-storage-dm 60-block 71-seat 80-drivers 95-dm-notify; do
    [ -e /usr/lib/udev/rules.d/$r.rules ] && { mkdir -p "$D/usr/lib/udev/rules.d"; cp /usr/lib/udev/rules.d/$r.rules "$D/usr/lib/udev/rules.d/"; }
done
ln -s dash "$D/usr/bin/sh"                         # busybox의 셸은 자기 안의 명령을 먼저 써서 쓰지 않음
for a in $("$BB" --list); do [ -e "$D/usr/bin/$a" ] || [ -e "$D/usr/sbin/$a" ] || ln -s busybox "$D/usr/bin/$a"; done
mkdir -p "$D/usr/share/plymouth/themes"; cp -r /usr/share/plymouth/themes/sonogon "$D/usr/share/plymouth/themes/"
mkdir -p "$D/usr/share/fonts"; cp /usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf "$D/usr/share/fonts/Plymouth.ttf"; ln -s Plymouth.ttf "$D/usr/share/fonts/Plymouth-monospace.ttf"   # 글꼴이 없으면 plymouth가 멈춤
ln -s sonogon/sonogon.plymouth "$D/usr/share/plymouth/themes/default.plymouth"
cp /usr/lib/os-release "$D/etc/os-release"
printf 'root:x:0:0:root:/root:/bin/sh\n' > "$D/etc/passwd"; printf 'root:x:0:\ndisk:x:6:\n' > "$D/etc/group"; printf 'passwd: files\ngroup: files\n' > "$D/etc/nsswitch.conf"
install -m 755 "$B/sonogon-map" "$D/usr/bin/sonogon-map"; install -m 755 "$B/init" "$D/init"

# 디스크를 읽는 데 필요한 드라이버만 (화면, 네트워크 등은 시스템이 켜진 다음에 불러옴)
M=/usr/lib/modules/$KV
want=$(cd $M/kernel; { find drivers/nvme/host drivers/ata drivers/mmc drivers/ufs drivers/virtio fs/ntfs3 fs/overlayfs \
           drivers/block/virtio_blk* drivers/scsi/{virtio_scsi,sd_mod,hv_storvsc,vmw_pvscsi,scsi_transport_*}* drivers/hv/hv_vmbus* \
           drivers/pci/controller/vmd* drivers/message/fusion drivers/scsi/mpt3sas drivers/scsi/megaraid -name '*.ko*' 2>/dev/null || true; } \
           | grep -vE 'nvme-(fc|rdma|tcp|fabrics)|pata_|/sata_(mv|nv|sil|sx|svw|uli|via|vsc|qstor|promise|inic|dwc)|test' | sed 's#.*/##; s#\.ko.*##')
for m in $want; do modprobe -S "$KV" --show-depends "$m" 2>/dev/null | awk '$1=="insmod"{print $2}'; done | sort -u | while read -r f; do
    t="$D${f%.zst}"; mkdir -p "$(dirname "$t")"
    case $f in *.zst) zstd -qdc "$f" > "$t" ;; *) cp "$f" "$t" ;; esac
done
cp $M/modules.{builtin,builtin.modinfo,order} "$D$M/"
# 라이선스 안내에 적을, 여기에 든 프로그램의 목록 (옛 위치 /lib, /sbin, /bin으로 등록된 것도 찾음)
(cd "$D" && find usr -type f -not -name '*.ko') | sed 's#^#/#; p; s#^/usr/\(lib\|sbin\|bin\)/#/\1/#' > "$OUT.files"
printf '%s\n' /usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf "$M/modules.builtin" "/lib/modules/$KV/modules.builtin" >> "$OUT.files"
{ xargs dpkg -S < "$OUT.files" 2>/dev/null || true; } | grep -v '^diversion' | sed 's/: .*//; s/, /\n/g' | sed 's/:amd64$//' | sort -u > "${OUT%.img}.packages"
rm "$OUT.files"
depmod -b "$D" "$KV"
rm -f "$D$M"/modules.{alias,dep,symbols}  # 이진 색인만 있으면 됨
echo "드라이버 $(find "$D$M" -name '*.ko' | wc -l)개, 풀린 크기 $(du -sm "$D" | cut -f1)MB"
(cd "$D" && find . -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --quiet -R 0:0) | xz -T0 -9 --check=crc32 > "$OUT"
ls -l "$OUT"
