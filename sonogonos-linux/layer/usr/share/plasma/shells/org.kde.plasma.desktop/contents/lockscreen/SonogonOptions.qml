// '설정 → 꾸미기 → 잠금화면'에서 고른 값 (~/.config/SonogonOS/lockscreen.conf)
import QtQuick
import QtCore

Settings {
    location: StandardPaths.writableLocation(StandardPaths.GenericConfigLocation) + "/SonogonOS/lockscreen.conf"
    category: "Lock"
    property string face: ""
}
