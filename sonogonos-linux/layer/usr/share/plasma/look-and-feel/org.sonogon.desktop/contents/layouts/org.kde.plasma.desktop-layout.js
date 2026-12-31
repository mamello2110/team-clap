// 작업 표시줄: 밝고 둥글고 바닥에서 살짝 뜬 얇은 모양. (Kubuntu의 기본 구성과 같은 차례)
const panel = new Panel;
panel.location = 'bottom';
panel.hiding = 'normal';
panel.floating = true;
panel.height = 36;
panel.opacity = 'opaque';

function add(type, groups) {
    const widget = panel.addWidget(type);
    for (const group in groups ?? {}) {
        widget.currentConfigGroup = [group];
        for (const key in groups[group]) widget.writeConfig(key, groups[group][key]);
    }
}
add('org.sonogon.menu', { Shortcuts: { global: 'Alt+F1' } });
add('org.kde.plasma.pager', { General: { wrapPage: 'true' } });
add('org.kde.plasma.icontasks', { General: { launchers: ['applications:sonogon-ai.desktop', 'applications:sonogon-settings.desktop', 'applications:sonogon-market.desktop',
    'applications:org.kde.dolphin.desktop', 'applications:org.kde.konsole.desktop', 'preferred://browser'] } });
add('org.kde.plasma.marginsseparator');
add('org.kde.plasma.kimpanel');
add('org.kde.plasma.systemtray');
add('org.kde.plasma.digitalclock', { Appearance: { showDate: 'true', showSeconds: 'false', dateDisplayFormat: 2 } });      // 시각 아래에 날짜
add('org.kde.plasma.showdesktop');

for (const d of desktopsForActivity(currentActivity())) {
    d.wallpaperPlugin = 'org.kde.image';
    d.currentConfigGroup = ['Wallpaper', 'org.kde.image', 'General'];
    d.writeConfig('Image', 'file:///usr/share/wallpapers/SonogonOS/');
}
