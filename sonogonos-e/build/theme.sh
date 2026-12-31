#!/bin/sh
# 창 안의 색(GTK 3): GTK에 들어 있는 기본 테마(Adwaita)를 꺼내 파란색을 민트로 바꾸고 막대의 모양을 더함. chroot 안에서 실행
set -e
lib=$(ls /usr/lib/x86_64-linux-gnu/libgtk-3.so.0)
for dark in "" -dark; do
    out=/usr/share/themes/SonogonE$dark/gtk-3.0; mkdir -p $out
    gresource extract $lib /org/gtk/libgtk/theme/Adwaita/gtk-contained$dark.css |
        sed 's#url("assets/#url("resource:///org/gtk/libgtk/theme/Adwaita/assets/#g; s/#3584e4/#12A67C/gI; s/#1b6acb/#0B7D5C/gI; s/#15539e/#0B7D5C/gI; s/#1a5fb4/#0B7D5C/gI; s/#185fb4/#0B7D5C/gI; s/#2a7ae0/#0F9A72/gI; s/#4a90d9/#2DB88F/gI; s/#f6f5f4/#F4F7F6/gI; s/#cdc7c2/#D3DCD8/gI; s/#d5d0cc/#D6E0DC/gI; s/#edebe9/#EAF0EE/gI; s/#e6e5e4/#E6ECEA/gI; s/#d6d1cd/#D6DEDB/gI; s/#dfdcd8/#DDE6E2/gI; s/#e1dedb/#E0E8E5/gI' > $out/gtk.css
    cat /tmp/panel.css >> $out/gtk.css
    printf '[Desktop Entry]\nType=X-GNOME-Metatheme\nName=SonogonE%s\n' "$dark" > /usr/share/themes/SonogonE$dark/index.theme
done
gtk-update-icon-cache -q /usr/share/icons/SonogonE || true
