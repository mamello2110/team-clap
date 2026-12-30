// 작업 표시줄: 바탕 시스템의 기본 구성에, 밝고 둥글고 바닥에서 살짝 뜬 얇은 모양.
// 메뉴 버튼 그림은 우리 마크(로고 + 네모 S).
loadTemplate('org.kubuntu.desktop.defaultPanel');

for (const panel of panels()) {
    panel.floating = true;
    panel.height = 36;
    panel.opacity = 'opaque';
    for (const widget of panel.widgets()) {
        if (widget.type === 'org.kde.plasma.kickoff') {
            widget.currentConfigGroup = ['General'];
            widget.writeConfig('icon', '/usr/share/sonogon/start.svg');
        }
        if (widget.type === 'org.kde.plasma.icontasks') {      // 맨 앞에 소노곤 AI
            widget.currentConfigGroup = ['General'];
            const now = String(widget.readConfig('launchers', '')).split(',').filter(x => x).map(x => /manage-software|discover/.test(x) ? 'applications:sonogon-market.desktop' : x);
            widget.writeConfig('launchers', ['applications:sonogon-ai.desktop', ...now.map(x => /systemsettings/.test(x) ? 'applications:sonogon-settings.desktop' : x)]);
        }
        if (widget.type === 'org.kde.plasma.digitalclock') {
            widget.currentConfigGroup = ['Appearance'];
            widget.writeConfig('dateDisplayFormat', 2);        // 시각 아래에 날짜
        }
    }
}

for (const d of desktopsForActivity(currentActivity())) {
    d.wallpaperPlugin = 'org.kde.image';
    d.currentConfigGroup = ['Wallpaper', 'org.kde.image', 'General'];
    d.writeConfig('Image', 'file:///usr/share/wallpapers/SonogonOS/');
}
