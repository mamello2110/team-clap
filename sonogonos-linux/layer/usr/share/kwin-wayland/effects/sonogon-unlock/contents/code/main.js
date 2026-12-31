// 잠금이 풀리면 잠금 화면을 잠깐 남겨 두었다가 서서히 걷어 냄. 바탕화면은 잠금 화면에 가려져 있는 동안 그려지지 않아서,
// 바로 걷으면(특히 컴퓨터를 켠 뒤 처음) 바탕화면이 그려질 때까지 검은 화면이 번쩍임
"use strict";

const locks = new Set();

function isLock(window) {
    return window.lockScreen || String(window.windowClass).includes("kscreenlocker");
}
function added(window) {
    if (isLock(window)) locks.add(window);
}

effects.stackingOrder.forEach(added);
effects.windowAdded.connect(added);
effects.windowClosed.connect(window => {
    if (!locks.delete(window) && !isLock(window)) return;
    animate({
        window: window,
        duration: animationTime(550),
        type: Effect.Opacity,
        curve: QEasingCurve.InQuart,           // 처음 0.2초쯤은 거의 그대로
        from: 0.99,                           // 1이면 KWin이 아래의 바탕화면을 그리지 않음
        to: 0.0
    });
});
