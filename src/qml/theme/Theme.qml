pragma Singleton
import QtQuick

QtObject {
    id: theme

    property SystemPalette palette: SystemPalette {
        colorGroup: SystemPalette.Active
    }

    // Robust dark detection: uses Qt colorScheme when available, falls back to system window luminance
    readonly property bool isDark: {
        if (Application.styleHints.colorScheme === Qt.ColorScheme.Dark)
            return true
        if (Application.styleHints.colorScheme === Qt.ColorScheme.Light)
            return false
        const c = palette.window
        const lum = 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b
        return lum < 0.5
    }

    // Crisp Craft/Apple-Notes inspired surface hierarchy (auto-adapts to Light & Dark OS modes)
    readonly property color windowBg: isDark ? "#1E2024" : "#FFFFFF"
    readonly property color sidebarBg: isDark ? "#1A1C20" : "#ECECEE"
    readonly property color listBg: isDark ? "#22252A" : "#FFFFFF"
    readonly property color canvasBg: isDark ? "#1E2024" : "#FFFFFF"
    readonly property color elevatedBg: isDark ? "#2A2D33" : "#FFFFFF"

    // Interactive states
    readonly property color hoverBg: isDark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.045)
    readonly property color pressedBg: isDark ? Qt.rgba(1, 1, 1, 0.11) : Qt.rgba(0, 0, 0, 0.08)
    readonly property color accent: isDark ? "#2495DE" : "#1389D3"
    readonly property color accentText: "#FFFFFF"
    readonly property color accentSoft: Qt.rgba(accent.r, accent.g, accent.b, isDark ? 0.24 : 0.14)
    readonly property color noteSelectedBg: isDark ? "#204A66" : "#AED6EA"
    readonly property color danger: isDark ? "#ef6c6c" : "#c62828"

    // Borders & hairlines
    readonly property color borderSubtle: isDark ? Qt.rgba(1, 1, 1, 0.09) : "#E6E8EC"
    readonly property color borderStrong: isDark ? Qt.rgba(1, 1, 1, 0.18) : "#D0D5DD"

    // Typography colors
    readonly property color textPrimary: isDark ? "#F3F4F6" : "#1F2328"
    readonly property color textSecondary: isDark ? "#A6ADB8" : "#6B7280"
    readonly property color textMuted: isDark ? "#7C838E" : "#9CA3AF"

    // Typography families
    readonly property string fontUi: typeof systemUiFontFamily !== "undefined" ? systemUiFontFamily : "Sans"
    readonly property string fontMono: typeof systemMonoFontFamily !== "undefined" ? systemMonoFontFamily : "Monospace"
    readonly property string fontSerif: "DejaVu Serif"

    // Spacing & Geometry tokens
    readonly property int radiusSmall: 6
    readonly property int radiusMedium: 8
    readonly property int radiusLarge: 12
    readonly property int animFast: 120
    readonly property int animNormal: 180
}
