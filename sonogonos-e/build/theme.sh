#!/bin/sh
# 창 안의 색(GTK 3): GTK에 들어 있는 기본 테마(Adwaita)를 꺼내 파란색을 민트로 바꾸고 막대의 모양을 더함. chroot 안에서 실행
set -e
lib=$(ls /usr/lib/x86_64-linux-gnu/libgtk-3.so.0)
for dark in "" -dark; do
    out=/usr/share/themes/SonogonE$dark/gtk-3.0; mkdir -p $out
    gresource extract $lib /org/gtk/libgtk/theme/Adwaita/gtk-contained$dark.css |
        sed 's#url("assets/#url("resource:///org/gtk/libgtk/theme/Adwaita/assets/#g; s/#3584e4/#12A67C/gI; s/#1b6acb/#0B7D5C/gI; s/#15539e/#0B7D5C/gI; s/#1a5fb4/#0B7D5C/gI; s/#185fb4/#0B7D5C/gI; s/#2a7ae0/#0F9A72/gI; s/#4a90d9/#2DB88F/gI; s/#f6f5f4/#F4F7F6/gI; s/#cdc7c2/#D3DCD8/gI; s/#d5d0cc/#D6E0DC/gI; s/#edebe9/#EAF0EE/gI; s/#e6e5e4/#E6ECEA/gI; s/#d6d1cd/#D6DEDB/gI; s/#dfdcd8/#DDE6E2/gI; s/#e1dedb/#E0E8E5/gI' > $out/gtk.css
    if [ "$dark" ]; then
        sed 's/background-color: #ffffff/background-color: #151E1C/g; s/#F4F7F6/#1B2523/g; s/#F1F5F3/#24312D/g; s/#EAF5F1/#2A3A35/g; s/#D3DCD8/#35433F/gI; s/#E0E8E5/#35433F/g; s/color: #16211f/color: #E7EFEC/g; s/rgba(255,255,255/rgba(20,29,27/g; s/#C9D2CF/#3A4844/g' /tmp/panel.css
    else cat /tmp/panel.css; fi >> $out/gtk.css
    printf '[Desktop Entry]\nType=X-GNOME-Metatheme\nName=SonogonE%s\n' "$dark" > /usr/share/themes/SonogonE$dark/index.theme
done
# 알림. 색 이름은 위의 밝은/어두운 테마에서 옴
mkdir -p /usr/share/themes/SonogonE/xfce-notify-4.0; cat > /usr/share/themes/SonogonE/xfce-notify-4.0/gtk.css <<'E'
#XfceNotifyWindow { background-color: @theme_base_color; color: @theme_fg_color; border: 1px solid alpha(#12A67C, 0.35); border-radius: 12px; }
#XfceNotifyWindow label, #XfceNotifyWindow label#body { color: @theme_fg_color; }
#XfceNotifyWindow label#summary { color: @theme_fg_color; font-weight: bold; }
#XfceNotifyWindow progressbar progress { background-image: none; background-color: #12A67C; border: none; }
E
for i in SonogonE SonogonE-dark; do gtk-update-icon-cache -q /usr/share/icons/$i || true; done
glib-compile-schemas /usr/share/glib-2.0/schemas
