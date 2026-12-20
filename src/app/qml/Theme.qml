pragma Singleton
import QtQuick
import ScApp

// The design tokens. Surfaces stay quiet; one accent (cyan) marks what matters:
// the active tab, primary actions, key figures and links. Amber and red are
// kept for warnings and problems.
QtObject {
    id: theme

    readonly property string name: App.theme
    readonly property var palettes: ({
        "light": {
            window: "#f3f5f8", panel: "#ffffff", base: "#ffffff", alternateBase: "#f2f5f8",
            button: "#eef1f5", raised: "#e6ebf1", border: "#e1e6ed", borderStrong: "#c9d2dc",
            text: "#111a24", dim: "#4a5767", placeholder: "#6c7888", disabled: "#a5afbb",
            title: "#0b1220", tagline: "#6c7888", link: "#0e7490",
            accent: "#0891b2", accentHover: "#0aa2c6", accentPressed: "#0e7490",
            accentSoft: "#1a0891b2", accentText: "#ffffff",
            highlight: "#2b0891b2", highlightedText: "#0b1220",
            groove: "#e1e6ed", chunk: "#0891b2", favoriteRow: "#fff6d6", tooltip: "#ffffff",
            success: "#059669", warning: "#c2780a", danger: "#d92d2d",
            shadow: "#330b1220"
        },
        "dark": {
            window: "#0a0e13", panel: "#10161e", base: "#0d1219", alternateBase: "#121922",
            button: "#17202a", raised: "#1c2632", border: "#1d2631", borderStrong: "#2a3543",
            text: "#e5ecf2", dim: "#9eadbc", placeholder: "#6b7a8c", disabled: "#4a5666",
            title: "#f5f8fb", tagline: "#5d6c7e", link: "#5ee7f7",
            accent: "#22d3ee", accentHover: "#5ee7f7", accentPressed: "#0fb5d0",
            accentSoft: "#2422d3ee", accentText: "#02161b",
            highlight: "#3322d3ee", highlightedText: "#ffffff",
            groove: "#1d2631", chunk: "#22d3ee", favoriteRow: "#221d0d", tooltip: "#17202a",
            success: "#34d399", warning: "#fbbf24", danger: "#f87171",
            shadow: "#99000000"
        }
    })
    readonly property var p: palettes[name] !== undefined ? palettes[name] : palettes["dark"]

    // Surfaces
    readonly property color window: p.window
    readonly property color panel: p.panel
    readonly property color base: p.base
    readonly property color alternateBase: p.alternateBase
    readonly property color button: p.button
    readonly property color raised: p.raised
    readonly property color border: p.border
    readonly property color borderStrong: p.borderStrong
    readonly property color shadow: p.shadow

    // Text
    readonly property color text: p.text
    readonly property color dim: p.dim
    readonly property color placeholder: p.placeholder
    readonly property color disabled: p.disabled
    readonly property color title: p.title
    readonly property color tagline: p.tagline
    readonly property color link: p.link

    // Accent and states
    readonly property color accent: p.accent
    readonly property color accentHover: p.accentHover
    readonly property color accentPressed: p.accentPressed
    readonly property color accentSoft: p.accentSoft
    readonly property color accentText: p.accentText
    readonly property color highlight: p.highlight
    readonly property color highlightedText: p.highlightedText
    readonly property color success: p.success
    readonly property color warning: p.warning
    readonly property color danger: p.danger

    readonly property color groove: p.groove
    readonly property color chunk: p.chunk
    readonly property color favoriteRow: p.favoriteRow
    readonly property color tooltip: p.tooltip
    // Text on an accent-filled button.
    readonly property color buttonText: p.accentText

    // The colour a status role reads as, for text and indicators.
    function action(role) {
        switch (role) {
        case "load":
        case "open":
            return p.accent
        case "apply":
            return p.success
        case "restore":
            return p.warning
        case "needsApply":
            return p.danger
        case "clear":
            return p.dim
        }
        return p.button
    }

    // A colour at a given opacity, for tints and soft borders.
    function alpha(c, a) {
        return Qt.rgba(c.r, c.g, c.b, a)
    }

    readonly property var statusColors: ({
        "Modified": p.success, "Enhanced": p.accent, "Unmodified": p.placeholder, "New": p.warning
    })
    readonly property color gold: p.warning
    readonly property color starOff: p.disabled
    readonly property color em4: p.accent

    readonly property int spacing: 8
    readonly property int radius: 6
    readonly property int radiusLarge: 10
    readonly property int controlHeight: 32
    readonly property int fontSize: 13
    readonly property int smallFont: 11
    readonly property int headingFont: 15
    readonly property int titleFont: 22
    readonly property string monoFont: "Consolas"
}
