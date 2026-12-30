#!/bin/bash
# setup.sh 다음에(chroot 안) 실행: layer/의 파일을 이미 복사한 상태에서 SonogonOS로 꾸밉니다. 여러 번 실행해도 됩니다.
set -eu -o pipefail
export LC_ALL=C.UTF-8

# 부팅 화면
printf '[Daemon]\nTheme=sonogon\nShowDelay=0\n' > /etc/plymouth/plymouthd.conf
update-alternatives --install /usr/share/plymouth/themes/default.plymouth default.plymouth /usr/share/plymouth/themes/sonogon/sonogon.plymouth 500 >/dev/null
update-alternatives --set default.plymouth /usr/share/plymouth/themes/sonogon/sonogon.plymouth >/dev/null

# 이름 (패키지 도구가 쓰는 항목은 그대로 둠)
sed -i 's/^PRETTY_NAME=.*/PRETTY_NAME="SonogonOS 2.2 (Ubuntu 26.04 LTS)"/' /usr/lib/os-release
printf 'SonogonOS \\n \\l\n\n' > /etc/issue

# 원래 배포판의 바탕화면 바로가기와 라이브 세션 항목을 숨김
rm -f /etc/skel/Desktop/*kubuntu* /etc/skel/Desktop/*kfocus* /usr/share/wayland-sessions/kubuntu-live-environment.desktop
rmdir /etc/skel/Desktop 2>/dev/null || true
mkdir -p /usr/local/share/applications
for app in org.kubuntu.web.home org.kubuntu.restore-desktop-links org.kfocus.web.howtos \
           org.kubuntu.driver-manager org.fcitx.fcitx5-migrator org.fcitx.fcitx5-qt6-gui-wrapper org.fcitx.Fcitx5; do
    [ -e "/usr/share/applications/$app.desktop" ] || continue
    sed '/^NoDisplay=/d; s/^\[Desktop Entry\]$/&\nNoDisplay=true/' "/usr/share/applications/$app.desktop" > "/usr/local/share/applications/$app.desktop"
done
# 한국어 이름이 없는 메뉴
app=/usr/share/applications/org.kubuntu.manage-software.desktop
[ -e "$app" ] && sed "s|^Name=.*|&\nName[ko]=프로그램 설치|" "$app" > /usr/local/share/applications/org.kubuntu.manage-software.desktop
rm -f /etc/xdg/autostart/{geoclue-demo-agent,spice-vdagent,kup-daemon,orca-autostart,im-launch}.desktop

# 잠금 화면: 원래 파일은 옆으로 옮겨서, 업데이트가 와도 우리 화면이 남게 함 (우리 파일은 layer/에서 다시 복사됨)
lock=/usr/share/plasma/shells/org.kde.plasma.desktop/contents/lockscreen/LockScreenUi.qml
if ! dpkg-divert --list $lock | grep -q .; then
    cp $lock /tmp/lock.qml; dpkg-divert --quiet --local --no-rename --divert $lock.kde --add $lock; mv /tmp/lock.qml $lock
fi

# 서비스
systemctl --root=/ enable sonogon-chrome.service sonogon-chrome-update.timer sonogon-swap.service sddm.service 2>/dev/null
systemctl --root=/ mask apport.service whoopsie.service fwupd-refresh.timer motd-news.timer snapd.service systemd-networkd-wait-online.service 2>/dev/null
# 프로그램이 멈췄을 때 뜨는 개발자용 창(충돌 관리자)을 끔
systemctl --root=/ --global mask drkonqi-coredump-launcher.socket drkonqi-coredump-pickup.service drkonqi-sentry-postman.path drkonqi-sentry-postman.timer 2>/dev/null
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
