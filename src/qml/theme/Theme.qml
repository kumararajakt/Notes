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

    // Adaptive native surface hierarchy
    readonly property color windowBg: palette.window
    readonly property color sidebarBg: isDark ? Qt.darker(palette.window, 1.12) : Qt.darker(palette.window, 1.03)
    readonly property color listBg: isDark ? Qt.darker(palette.window, 1.04) : palette.window
    readonly property color canvasBg: palette.base
    readonly property color elevatedBg: isDark ? Qt.lighter(palette.base, 1.18) : palette.base

    // Interactive states
    readonly property color hoverBg: isDark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.045)
    readonly property color pressedBg: isDark ? Qt.rgba(1, 1, 1, 0.11) : Qt.rgba(0, 0, 0, 0.08)
    readonly property color accent: palette.highlight
    readonly property color accentText: palette.highlightedText
    readonly property color accentSoft: Qt.rgba(accent.r, accent.g, accent.b, isDark ? 0.22 : 0.14)
    readonly property color danger: isDark ? "#ef6c6c" : "#c62828"

    // Borders & hairlines
    readonly property color borderSubtle: isDark ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(0, 0, 0, 0.09)
    readonly property color borderStrong: isDark ? Qt.rgba(1, 1, 1, 0.18) : Qt.rgba(0, 0, 0, 0.18)

    // Typography colors
    readonly property color textPrimary: palette.text
    readonly property color textSecondary: Qt.rgba(textPrimary.r, textPrimary.g, textPrimary.b, 0.72)
    readonly property color textMuted: Qt.rgba(textPrimary.r, textPrimary.g, textPrimary.b, 0.48)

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
