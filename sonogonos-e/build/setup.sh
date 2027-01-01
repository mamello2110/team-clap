#!/bin/bash
# 순정 Xubuntu(최소) 위에서(chroot 안) 한 번 실행: 필요 없는 것을 빼고 한글과 사용자를 준비합니다.
set -eu -o pipefail
export DEBIAN_FRONTEND=noninteractive LC_ALL=C.UTF-8
apt="apt-get -y -q -o Dpkg::Options::=--force-confold ${APT_OPTS:-}"
cat > /etc/apt/sources.list.d/ubuntu.sources <<'EOF'
Types: deb
URIs: http://archive.ubuntu.com/ubuntu/
Suites: resolute resolute-updates resolute-security
Components: main restricted universe multiverse
Signed-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg
EOF
rm -f /etc/apt/sources.list.d/cdrom.sources
printf '#!/bin/sh\nexit 101\n' > /usr/sbin/policy-rc.d; chmod +x /usr/sbin/policy-rc.d   # 설치 중에 서비스를 켜지 않게
$apt update
$apt purge snapd 2>&1 | tail -1                      # 늘 메모리를 쓰므로 뺌
$apt install --no-install-recommends fcitx5 fcitx5-hangul fcitx5-frontend-gtk3 fcitx5-frontend-gtk4 fcitx5-frontend-qt6 fcitx5-config-qt \
    language-pack-ko efibootmgr fonts-liberation plymouth-label-ft flatpak mousepad ristretto \
    xfce4-docklike-plugin conky-std picom xsecurelock xss-lock gir1.2-lightdm-1 python3-dbus parole gstreamer1.0-plugins-good gstreamer1.0-libav \
    python3-pyqt6 python3-pyqt6.qtquick python3-pyqt6.qtsvg python3-yaml qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-effects qml6-module-qtquick-layouts qml6-module-qtquick-window qml6-module-qtquick-templates qt6-gtk-platformtheme libnotify-bin 2>&1 | tail -2
apt-mark hold linux-generic linux-image-generic linux-headers-generic >/dev/null   # 커널은 EXE가 설치한 것을 씀

sed -i 's/^# *ko_KR.UTF-8/ko_KR.UTF-8/' /etc/locale.gen; locale-gen ko_KR.UTF-8 >/dev/null
printf 'LANG=ko_KR.UTF-8\n' > /etc/default/locale
ln -sf /usr/share/zoneinfo/Asia/Seoul /etc/localtime; echo Asia/Seoul > /etc/timezone
printf '0.0 0 0.0\n0\nLOCAL\n' > /etc/adjtime         # 윈도우처럼 메인보드 시계를 현지 시각으로 읽음
echo SonogonOS > /etc/hostname
printf '127.0.0.1 localhost\n127.0.1.1 SonogonOS\n::1 localhost ip6-localhost\n' > /etc/hosts
userdel -r ubuntu 2>/dev/null || true
id sonogon >/dev/null 2>&1 || useradd -m -u 1000 -s /bin/bash -c SonogonOS -G adm,cdrom,sudo,dip,plugdev,netdev,audio,video,input sonogon
passwd -d sonogon >/dev/null
rm -f /usr/sbin/policy-rc.d
