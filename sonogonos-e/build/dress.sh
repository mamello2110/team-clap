#!/bin/bash
# setup.sh 다음에(chroot 안) 실행: layer/와 S의 파일을 복사한 상태에서 SonogonOS E로 꾸밈. 여러 번 실행해도 됨
set -eu -o pipefail
[ -e /usr/lib/sonogon/release ] || { echo 'chroot 안에서만 실행하세요 (build/all.sh)' >&2; exit 1; }
export LC_ALL=C.UTF-8
python3 /tmp/icons.py; sh /tmp/names.sh; sh /tmp/theme.sh

printf '[Daemon]\nTheme=sonogon\nShowDelay=0\n' > /etc/plymouth/plymouthd.conf
update-alternatives --install /usr/share/plymouth/themes/default.plymouth default.plymouth /usr/share/plymouth/themes/sonogon/sonogon.plymouth 500 >/dev/null
update-alternatives --set default.plymouth /usr/share/plymouth/themes/sonogon/sonogon.plymouth >/dev/null

# 이름: 다른 회사의 상표를 쓰지 않음. 원래 파일은 옆으로 옮겨서 업데이트가 와도 우리 이름이 남게 함
divert() { dpkg-divert --list "$1" | grep -q . || dpkg-divert --quiet --local --rename --divert "$1.original" --add "$1"; }
for f in /usr/lib/os-release /etc/lsb-release /etc/issue /etc/issue.net /etc/legal; do divert $f; done
# 크롬: 독이나 다른 앱이 어떤 길로 열어도 우리 실행 파일을 거치게 함 (안 거치면 영어로 된 암호 보관함 창이 뜸). 나중에 설치되거나 업데이트되어도 그대로
divert /usr/bin/google-chrome-stable; ln -sf /usr/lib/sonogon/chrome /usr/bin/google-chrome-stable
read -r _ V < /usr/lib/sonogon/release
printf 'PRETTY_NAME="SonogonOS E %s"\nNAME="SonogonOS E"\nVERSION_ID="%s"\nVERSION="%s"\nVERSION_CODENAME=resolute\nID=sonogonos\nID_LIKE="ubuntu debian"\nUBUNTU_CODENAME=resolute\nLOGO=sonogon\n' "$V" "$V" "$V" > /usr/lib/os-release
printf 'DISTRIB_ID=SonogonOS\nDISTRIB_RELEASE=%s\nDISTRIB_CODENAME=resolute\nDISTRIB_DESCRIPTION="SonogonOS E %s"\n' "$V" "$V" > /etc/lsb-release
printf 'SonogonOS E \\n \\l\n\n' > /etc/issue; echo 'SonogonOS E' > /etc/issue.net
printf '\n각 프로그램의 라이선스는 /usr/share/doc/*/copyright 에 있습니다. 보증은 없습니다.\n\n' > /etc/legal
chmod -x /etc/update-motd.d/{10-help-text,50-motd-news,91-contract-ua-esm-status,91-release-upgrade,95-hwe-eol} 2>/dev/null || true
sed -i 's/\${distro_id}/Ubuntu/g' /etc/apt/apt.conf.d/50unattended-upgrades
: > /etc/apt/sources.list

# 다른 배포판의 로고와 배경화면을 빼고, 업데이트가 와도 다시 들어오지 않게 함
{
    echo '# SonogonOS: 다른 배포판의 상표가 든 그림과 테마'
    for path in '/usr/share/plymouth/themes/xubuntu*' '/usr/share/xfce4/backdrops/xubuntu*' '/usr/share/backgrounds/xfce/xubuntu*' '/usr/share/pixmaps/ubuntu-logo*.*' '/usr/share/pixmaps/xubuntu*.*' '/usr/share/icons/hicolor/*/apps/xubuntu*.*' '/usr/share/icons/elementary-xfce*/apps/*/xubuntu*.*' '/usr/share/icons/elementary-xfce*/apps/*/ubuntu-logo*.*'; do
        rm -rf $path; echo "path-exclude=$path"; case $path in *.*) ;; *) echo "path-exclude=$path/*" ;; esac
    done
} > /etc/dpkg/dpkg.cfg.d/sonogon
# xfdesktop은 설정에 없는 이름의 모니터를 만나면 이 파일을 배경으로 씀. 우리 배경이 나오게
ln -sf ../../backgrounds/sonogon/mint-light.png /usr/share/xfce4/backdrops/xubuntu-wallpaper.png
rm -f /usr/share/xsessions/{xubuntu,xfce,lightdm-xsession}.desktop /usr/share/wayland-sessions/xfce-wayland.desktop   # 우리 화면 하나만
rm -f /usr/share/lightdm/lightdm.conf.d/60-xubuntu.conf /usr/share/lightdm/lightdm-gtk-greeter.conf.d/{01_ubuntu,30_xubuntu}.conf

sed -i 's/^ENABLED=no/ENABLED=yes/' /etc/ufw/ufw.conf; grep -q '^ENABLED=yes' /etc/ufw/ufw.conf      # 방화벽
rm -f /etc/sysctl.d/20-apparmor.conf
printf 'IM_CONFIG_DEFAULT_MODE=none\n' > /etc/default/im-config
[ -e /usr/share/applications/org.fcitx.Fcitx5.desktop ] && cp /usr/share/applications/org.fcitx.Fcitx5.desktop /etc/xdg/autostart/

# 늘 켜져 있지 않아도 되는 것
rm -f /etc/xdg/autostart/{spice-vdagent,xiccd,picom,xfce4-screensaver,ayatana-indicator-application,orca-autostart,im-launch,geoclue-demo-agent}.desktop
systemctl --root=/ enable sonogon-dpkg-repair.service sonogon-chrome.service sonogon-chrome-update.timer sonogon-swap.service sonogon-update-good.service sonogon-login.service lightdm.service 2>/dev/null
systemctl --root=/ --global enable sonogon-update.timer 2>/dev/null
systemctl --root=/ mask apport.service whoopsie.service fwupd-refresh.timer motd-news.timer snapd.service systemd-networkd-wait-online.service NetworkManager-wait-online.service ssl-cert.service networkd-dispatcher.service 2>/dev/null
systemctl --root=/ set-default graphical.target 2>/dev/null
[ -e /etc/default/apport ] && sed -i 's/^enabled=.*/enabled=0/' /etc/default/apport

find /etc/skel -name .keep -delete; rm -rf /etc/skel/Desktop
rm -rf /home/sonogon; cp -a /etc/skel /home/sonogon; chown -R sonogon:sonogon /home/sonogon; chmod 750 /home/sonogon
printf 'tmpfs /tmp tmpfs nosuid,nodev,size=50%%,mode=1777 0 0\n' > /etc/fstab
for d in google-chrome sonogon-market; do chmod 644 /usr/share/applications/$d.desktop /usr/local/share/applications/$d.desktop 2>/dev/null || true; done
update-desktop-database -q /usr/share/applications /usr/local/share/applications 2>/dev/null || true
gtk-update-icon-cache -q /usr/share/icons/hicolor 2>/dev/null || true
ldconfig
for d in /etc /var; do printf 'TIMESTAMP_NSEC=%s\n' "$(date +%s%N)" > $d/.updated; done
