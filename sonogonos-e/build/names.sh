#!/bin/sh
# 앱 이름을 쉬운 말로 바꿈. chroot 안에서 실행
name() { f=/usr/share/applications/$1.desktop; [ -f "$f" ] || { echo "$f 없음" >&2; return; }; sed -i '/^\[Desktop Action/,$!{/^Name\[ko\]=/d}; 0,/^Name=/{/^Name=/a Name[ko]='"$2"'
}' "$f"; }
name xfce4-file-manager "내 파일"; name thunar "내 파일"; name xfce4-terminal-emulator "터미널"; name xfce4-terminal "터미널"
name xfce4-web-browser "인터넷"; name org.xfce.mousepad "메모"; name org.xfce.ristretto "사진"; name xfce-settings-manager "설정"
name thunar-settings "내 파일 설정"; name xfce4-screensaver-preferences "화면 잠금"; name xfce-wmtweaks-settings "창 효과"; name xfce-session-settings "시작과 끝"
name org.xfce.Parole "음악"; name xfce4-screenshooter "화면 찍기" 2>/dev/null || true
for f in xfce4-mail-reader xfce4-terminal-emulator.old org.xfce.mousepad-settings xfce4-about thunar-bulk-rename xfce4-run fcitx5-wayland-launcher im-config xfce4-file-manager.old; do
    [ -f /usr/share/applications/$f.desktop ] && ! grep -q ^NoDisplay= /usr/share/applications/$f.desktop && sed -i '0,/^\[Desktop Entry\]/{/^\[Desktop Entry\]/a NoDisplay=true
}' /usr/share/applications/$f.desktop
done; true
