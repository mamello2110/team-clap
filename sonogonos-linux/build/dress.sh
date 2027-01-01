#!/bin/bash
# setup.sh 다음에(chroot 안) 실행: layer/의 파일을 이미 복사한 상태에서 SonogonOS로 꾸밉니다. 여러 번 실행해도 됩니다.
set -eu -o pipefail
[ -e /usr/lib/sonogon/release ] || { echo 'chroot 안에서만 실행하세요 (build/all.sh)' >&2; exit 1; }
export LC_ALL=C.UTF-8

# 부팅 화면
printf '[Daemon]\nTheme=sonogon\nShowDelay=0\n' > /etc/plymouth/plymouthd.conf
update-alternatives --install /usr/share/plymouth/themes/default.plymouth default.plymouth /usr/share/plymouth/themes/sonogon/sonogon.plymouth 500 >/dev/null
update-alternatives --set default.plymouth /usr/share/plymouth/themes/sonogon/sonogon.plymouth >/dev/null

# 이름: 다른 회사의 상표를 쓰지 않음. 원래 파일은 옆으로 옮겨서 업데이트가 와도 우리 이름이 남게 함
divert() { dpkg-divert --list "$1" | grep -q . || dpkg-divert --quiet --local --rename --divert "$1.original" --add "$1"; }
for f in /usr/lib/os-release /etc/lsb-release /etc/issue /etc/issue.net /etc/legal /etc/xdg/kicker-extra-favoritesrc /etc/xdg/kcm-about-distrorc; do divert $f; done
read -r _ V < /usr/lib/sonogon/release               # 버전은 이 파일 한 곳에서 정함
cat > /usr/lib/os-release <<EOF
PRETTY_NAME="SonogonOS $V"
NAME="SonogonOS"
VERSION_ID="$V"
VERSION="$V"
VERSION_CODENAME=resolute
ID=sonogonos
ID_LIKE="ubuntu debian"
UBUNTU_CODENAME=resolute
LOGO=sonogon
EOF
printf 'DISTRIB_ID=SonogonOS\nDISTRIB_RELEASE=%s\nDISTRIB_CODENAME=resolute\nDISTRIB_DESCRIPTION="SonogonOS %s"\n' "$V" "$V" > /etc/lsb-release
printf 'SonogonOS \\n \\l\n\n' > /etc/issue; echo SonogonOS > /etc/issue.net
printf '\n각 프로그램의 라이선스는 /usr/share/doc/*/copyright 에 있습니다. 보증은 없습니다.\n\n' > /etc/legal
mv /etc/xdg/kicker-extra-favoritesrc.sonogon /etc/xdg/kicker-extra-favoritesrc
sed "s/^Version=.*/Version=$V/" /tmp/kcm-about-distrorc > /etc/xdg/kcm-about-distrorc
chmod -x /etc/update-motd.d/{10-help-text,50-motd-news,91-contract-ua-esm-status,91-release-upgrade,95-hwe-eol} 2>/dev/null || true
# 자동 보안 업데이트는 배포판 이름으로 저장소를 고르므로, 바뀐 이름 대신 저장소의 이름을 바로 적음
sed -i 's/\${distro_id}/Ubuntu/g' /etc/apt/apt.conf.d/50unattended-upgrades
: > /etc/apt/sources.list                               # sources.list.d/ubuntu.sources와 겹침

# 다른 배포판의 로고, 배경화면, 테마를 빼고, 업데이트가 와도 다시 들어오지 않게 함
{
    echo '# SonogonOS: 다른 배포판의 상표가 든 그림과 테마'
    while read -r path; do
        rm -rf $path; echo "path-exclude=$path"; case $path in *.*) ;; *) echo "path-exclude=$path/*" ;; esac
    done <<'EOF'
/usr/share/wallpapers/Kubuntu*
/usr/share/plasma/look-and-feel/org.kubuntu*
/usr/share/plasma/desktoptheme/kubuntu*
/usr/share/plasma/avatars/kubuntu-bug.png
/usr/share/sddm/themes/kubuntu*
/usr/share/sddm/themes/ubuntu-theme
/usr/share/plymouth/themes/kubuntu*
/usr/share/konsole/kubuntu*.*
/usr/share/pixmaps/ubuntu-logo*.*
/usr/share/pixmaps/kubuntu-logo.png
/usr/share/icons/breeze/places/16/start-here-kubuntu.*
/usr/share/icons/breeze-dark/places/16/start-here-kubuntu.*
/usr/share/icons/hicolor/scalable/places/start-here-kubuntu.*
/usr/share/icons/hicolor/scalable/apps/kubuntu-*.*
/usr/share/kubuntu-default-settings/kubuntu_*.svg
EOF
} > /etc/dpkg/dpkg.cfg.d/sonogon

# 방화벽: 밖에서 들어오는 연결은 막고 나가는 것은 그대로. 근처의 프린터 찾기(mDNS)는 ufw의 기본 규칙에서 허용됨.
# 휴대전화 연결(KDE Connect)을 쓰려면: sudo ufw allow kdeconnect
sed -i 's/^ENABLED=no/ENABLED=yes/' /etc/ufw/ufw.conf; grep -q '^ENABLED=yes' /etc/ufw/ufw.conf
# 설치용 USB에만 필요한 설정이 남아, 앱을 가두는 보호(사용자 네임스페이스 제한)가 꺼져 있었음
rm -f /etc/sysctl.d/20-apparmor.conf

# 원래 배포판의 바탕화면 바로가기와 라이브 세션 항목을 숨김
rm -f /etc/skel/Desktop/*kubuntu* /etc/skel/Desktop/*kfocus* /usr/share/wayland-sessions/kubuntu-live-environment.desktop
rmdir /etc/skel/Desktop 2>/dev/null || true
mkdir -p /usr/local/share/applications
for app in org.kubuntu.web.home org.kubuntu.restore-desktop-links org.kfocus.web.howtos org.kubuntu.manage-software \
           org.kubuntu.driver-manager org.fcitx.fcitx5-migrator org.fcitx.fcitx5-qt6-gui-wrapper org.fcitx.Fcitx5; do
    [ -e "/usr/share/applications/$app.desktop" ] || continue
    sed '/^NoDisplay=/d; s/^\[Desktop Entry\]$/&\nNoDisplay=true/' "/usr/share/applications/$app.desktop" > "/usr/local/share/applications/$app.desktop"
done
rm -f /etc/xdg/autostart/{geoclue-demo-agent,spice-vdagent,kup-daemon,orca-autostart,im-launch}.desktop

# 잠금 화면: 원래 파일은 옆으로 옮겨서, 업데이트가 와도 우리 화면이 남게 함 (우리 파일은 layer/에서 다시 복사됨)
lock=/usr/share/plasma/shells/org.kde.plasma.desktop/contents/lockscreen/LockScreenUi.qml
if ! dpkg-divert --list $lock | grep -q .; then
    cp $lock /tmp/lock.qml; dpkg-divert --quiet --local --no-rename --divert $lock.kde --add $lock; mv /tmp/lock.qml $lock
fi

# 사용자 전환: 로그인 프로그램(sddm)의 버그 두 가지를 고침. 고쳐진 판이면 그대로 둠 (패키지가 업데이트되면 원본으로 돌아가므로 dpkg-divert는 하지 않음)
python3 /tmp/sddm-fix.py /usr/bin/sddm
mkdir -p /usr/share/sddm/themes/breeze
printf '[General]\ntype=image\nbackground=/usr/share/wallpapers/SonogonAurora/contents/images/3840x2160.jpg\n' > /usr/share/sddm/themes/breeze/theme.conf.user

# 작업 표시줄에서 나오는 창: 언제나 표시줄과 살짝 떨어지고 네 모서리가 모두 둥글게
f=/usr/share/plasma/shells/org.kde.plasma.desktop/contents/applet/CompactApplet.qml
if ! dpkg-divert --list $f | grep -q .; then cp $f $f.new; dpkg-divert --quiet --local --rename --divert $f.kde --add $f; mv $f.new $f; fi
python3 - $f.kde $f <<'EOF'
import re, sys
t = open(sys.argv[1]).read()
t, a = re.subn(r'\n( +)margin: \(Plasmoid\.containmentDisplayHints[^\n]*', r'\n\1// 소노곤 메뉴는 5mm (화면 크기를 잘못 알려 주는 모니터가 있어 범위를 둠)'
               r'\n\1margin: Plasmoid.pluginName === "org.sonogon.menu" ? Math.max(14, Math.min(34, Math.round(5 * root.Screen.pixelDensity))) : Kirigami.Units.largeSpacing', t)
t, b = re.subn(r'removeBorderStrategy: Plasmoid\.location[^\n]*\n[^\n]*\n[^\n]*', 'removeBorderStrategy: PlasmaCore.AppletPopup.Never', t)
assert a == b == 1, 'CompactApplet.qml이 바뀜'
open(sys.argv[2], 'w').write(t)
EOF

# 업데이트 알림은 우리 것(소프트웨어 업데이트)만. 우분투의 보안 업데이트는 unattended-upgrades가 뒤에서 조용히 함
f=/etc/xdg/autostart/org.kde.discover.notifier.desktop
# (원래 파일을 같은 폴더에 두면 이름이 달라도 켜지므로 다른 곳으로 옮김)
if dpkg-divert --list $f | grep -q original; then rm -f $f; dpkg-divert --quiet --local --rename --remove $f; fi
if [ -e $f ]; then
    dpkg-divert --list $f | grep -q . || dpkg-divert --quiet --local --rename --divert /usr/share/sonogon/discover.notifier.desktop --add $f
    printf '[Desktop Entry]\nType=Application\nName=Discover\nHidden=true\n' > $f
fi

# 서비스
systemctl --root=/ enable sonogon-dpkg-repair.service sonogon-chrome.service sonogon-chrome-update.timer sonogon-wine.timer sonogon-swap.service sonogon-update-good.service sonogon-logo.service sonogon-preload.service sddm.service 2>/dev/null
systemctl --root=/ mask apport.service whoopsie.service fwupd-refresh.timer motd-news.timer snapd.service systemd-networkd-wait-online.service 2>/dev/null
# 프로그램이 멈췄을 때 뜨는 개발자용 창(충돌 관리자)을 끔
systemctl --root=/ --global mask drkonqi-coredump-launcher.socket drkonqi-coredump-pickup.service drkonqi-sentry-postman.path drkonqi-sentry-postman.timer 2>/dev/null
# KDE 시작 화면은 쓰지 않는데(ksplashrc) 프로그램은 40초까지 돌면서 잠금 화면이 준비되는 것을 늦춤
systemctl --root=/ --global mask plasma-ksplash.service 2>/dev/null
[ -e /usr/lib/systemd/system/graphical.target ] && systemctl --root=/ set-default graphical.target 2>/dev/null

# 부팅을 늦추지만 쓰지 않는 것: 시험용 인증서 만들기, systemd-networkd용 알림 (우리는 NetworkManager를 씀)
systemctl --root=/ mask ssl-cert.service networkd-dispatcher.service 2>/dev/null

# 사용자 폴더를 새로 만듦
find /etc/skel -name .keep -delete
rm -rf /home/sonogon; cp -a /etc/skel /home/sonogon; chown -R sonogon:sonogon /home/sonogon; chmod 750 /home/sonogon
[ -e /etc/default/apport ] && sed -i 's/^enabled=.*/enabled=0/' /etc/default/apport
mkdir -p /var/lib/AccountsService/{users,icons} /var/lib/sddm
cp /etc/skel/.face /var/lib/AccountsService/icons/sonogon
printf '[User]\nIcon=/var/lib/AccountsService/icons/sonogon\nSystemAccount=false\n' > /var/lib/AccountsService/users/sonogon

# 파일 시스템: 뿌리는 시동 파일(initrd)이 이미 붙여 둠
printf 'tmpfs /tmp tmpfs nosuid,nodev,size=50%%,mode=1777 0 0\n' > /etc/fstab
kbuildsycoca6 --noincremental >/dev/null 2>&1 || true
gtk-update-icon-cache -q /usr/share/icons/hicolor 2>/dev/null || true

# 여기서 미리 정리해 두고 '최신' 표시를 남겨서, 처음 켤 때 ldconfig 등을 다시 돌리지 않게 함
ldconfig
for d in /etc /var; do
    printf 'TIMESTAMP_NSEC=%s\n' "$(date +%s%N)" > $d/.updated
done
