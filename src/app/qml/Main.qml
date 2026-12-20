import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScApp

ApplicationWindow {
    id: window

    property bool autoStart: true
    property string initialPage: ""
    property string explorerPath: ""
    property int tourStep: -1
    readonly property bool simple: App.uiMode === "simple"
    property string page: initialPage !== "" ? initialPage : "strings"

    width: 1440
    height: 900
    visible: true
    title: App.fmt(qsTr("window.title"), { version: App.version })
    color: Theme.window

    // The controls style (src/app/style) reads only these roles: mid is an
    // input border, midlight a hairline, light a hover fill, dark an icon, and
    // brightText the ink on an accent fill.
    palette.window: Theme.window
    palette.windowText: Theme.text
    palette.base: Theme.base
    palette.alternateBase: Theme.alternateBase
    palette.text: Theme.text
    palette.button: Theme.button
    palette.buttonText: Theme.text
    palette.brightText: Theme.accentText
    palette.highlight: Theme.highlight
    palette.highlightedText: Theme.highlightedText
    palette.accent: Theme.accent
    palette.toolTipBase: Theme.tooltip
    palette.toolTipText: Theme.text
    palette.placeholderText: Theme.placeholder
    palette.link: Theme.link
    palette.mid: Theme.borderStrong
    palette.midlight: Theme.border
    palette.light: Theme.raised
    palette.dark: Theme.dim
    palette.shadow: Theme.shadow

    readonly property string uiFont: {
        const families = Qt.fontFamilies()
        for (const f of ["Segoe UI Variable Text", "Segoe UI", "Inter", "Noto Sans"])
            if (families.indexOf(f) >= 0)
                return f
        return ""
    }
    font.pixelSize: Theme.fontSize
    onUiFontChanged: if (uiFont !== "") font.family = uiFont

    readonly property var pages: [
        { id: "strings", title: qsTr("tabs.string_editor") },
        { id: "config", title: qsTr("tabs.config") },
        { id: "enhancements", title: qsTr("tabs.enhancements") },
        { id: "blueprints", title: qsTr("tabs.blueprint_tracker") },
        { id: "missions", title: qsTr("tabs.missions") },
        { id: "loadout", title: qsTr("tabs.loadout") },
        { id: "fps_loadout", title: qsTr("tabs.fps_loadout") },
        { id: "gamesettings", title: qsTr("tabs.game_settings") },
        { id: "explorer", title: qsTr("scx.tab_explorer") },
        { id: "log", title: qsTr("tabs.log") },
        { id: "about", title: qsTr("tabs.about") },
        { id: "faq", title: qsTr("tabs.faq") },
        { id: "legal", title: qsTr("tabs.legal") }
    ]
    function pageIndex(id) {
        for (let i = 0; i < pages.length; ++i)
            if (pages[i].id === id)
                return i
        return 0
    }

    Connections {
        target: App
        function onNavigateTo(id) { window.page = id }
    }

    onClosing: (close) => {
        close.accepted = false
        saveGeometry()
        App.requestClose()
    }

    function saveGeometry() {
        if (!autoStart)
            return
        const maximized = visibility === Window.Maximized
        App.windowLayout.saveWindowGeometry({ x: x, y: y, width: width, height: height, maximized: maximized })
    }
    function sizeForMode() {
        if (simple) {
            showNormal()
            width = 560
            height = 420
        } else {
            showMaximized()
        }
    }
    function restoreGeometry() {
        const g = App.windowLayout.windowGeometry()
        if (g.width === undefined) {
            sizeForMode()
            return
        }
        x = g.x; y = g.y; width = g.width; height = g.height
        if (g.maximized)
            showMaximized()
    }
    onSimpleChanged: if (autoStart) sizeForMode()
    minimumWidth: simple ? 420 : 900
    minimumHeight: simple ? 320 : 600

    Connections {
        target: App.windowLayout
        function onWindowProportionsReset() { window.sizeForMode() }
    }

    Component.onCompleted: {
        if (uiFont !== "")
            font.family = uiFont
        if (tourStep >= 0) {
            Qt.callLater(() => { tutorial.start(); for (let i = 0; i < tourStep; ++i) tutorial.next() })
            return
        }
        if (autoStart) {
            restoreGeometry()
            if (tutorial.shouldAutoStart())
                Qt.callLater(tutorial.start)
            else
                Qt.callLater(App.startup)
        }
    }

    TutorialController {
        id: tutorial
        onFinished: if (window.autoStart) App.startup()
    }

    header: ColumnLayout {
        spacing: 0
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 58
            color: Theme.window
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 18
                anchors.rightMargin: 18
                spacing: 12
                Rectangle {
                    implicitWidth: 28
                    implicitHeight: 28
                    radius: 8
                    color: Theme.accentSoft
                    border.color: Theme.alpha(Theme.accent, 0.55)
                    Rectangle {
                        anchors.centerIn: parent
                        width: 10
                        height: 10
                        radius: 2
                        rotation: 45
                        color: Theme.accent
                    }
                }
                ColumnLayout {
                    spacing: 1
                    Label {
                        text: App.appName.toUpperCase()
                        color: Theme.title
                        font.pixelSize: 17
                        font.weight: Font.DemiBold
                        font.letterSpacing: 3.5
                    }
                    Label {
                        text: qsTr("scx.tagline")
                        color: Theme.tagline
                        font.pixelSize: 9
                        font.letterSpacing: 1.8
                    }
                }
                Item { Layout.fillWidth: true }
                AppButton {
                    role: "ghost"
                    visible: !window.simple
                    text: qsTr("toolbar.tutorial_btn")
                    tip: qsTr("toolbar.tutorial_tooltip")
                    enabled: !App.busy && !tutorial.running
                    onClicked: { helpDrawer.close(); tutorial.start() }
                }
                AppButton {
                    objectName: "helpButton"
                    role: "ghost"
                    visible: !window.simple
                    text: qsTr("toolbar.help_btn")
                    tip: qsTr("toolbar.help_tooltip")
                    checkable: true
                    checked: helpDrawer.opened
                    onClicked: helpDrawer.opened ? helpDrawer.close() : helpDrawer.open()
                }
                Rectangle {
                    visible: !window.simple
                    implicitWidth: 1
                    implicitHeight: 22
                    color: Theme.border
                }
                Label { text: qsTr("scx.channel_label"); color: Theme.placeholder; font.pixelSize: Theme.smallFont + 1 }
                ComboBox {
                    id: channelCombo
                    objectName: "channelCombo"
                    model: App.channels
                    currentIndex: App.channels.indexOf(App.channel)
                    enabled: !App.busy
                    onActivated: (i) => App.channel = App.channels[i]
                    implicitWidth: 140
                    delegate: ItemDelegate {
                        required property int index
                        required property string modelData
                        width: channelCombo.width
                        text: modelData + (App.installedChannels.indexOf(modelData) >= 0 ? "" : "  —  " + qsTr("scx.not_installed"))
                        highlighted: channelCombo.highlightedIndex === index
                    }
                }
            }
        }
        NavBar {
            Layout.fillWidth: true
            visible: !window.simple
            pages: window.pages
            current: window.page
            onSelected: (id) => window.page = id
        }
    }

    footer: StatusFooter {}

    SimplePage {
        anchors.fill: parent
        visible: window.simple
    }

    StackLayout {
        anchors.fill: parent
        visible: !window.simple
        currentIndex: window.pageIndex(window.page)

        StringsPage {}
        ConfigPage {}
        EnhancementsPage {}
        BlueprintsPage {}
        MissionsPage { active: window.page === "missions" }
        LoadoutPage { active: window.page === "loadout" }
        FpsLoadoutPage { active: window.page === "fps_loadout" }
        GameSettingsPage { active: window.page === "gamesettings" }
        ExplorerPage { active: window.page === "explorer"; revealPath: window.explorerPath }
        LogPage {}
        DocsPage { document: "ABOUT" }
        DocsPage { document: "FAQ" }
        DocsPage { document: "LEGAL" }
    }

    Drawer {
        id: helpDrawer
        edge: Qt.RightEdge
        width: Math.min(560, window.width * 0.45)
        height: window.height
        modal: false
        interactive: opened
        background: Rectangle { color: Theme.window; border.color: Theme.border }
        DocsPage { anchors.fill: parent; document: "HELP" }
    }

    ProgressOverlay {}
    PromptHost {}
    CoachMarkOverlay {
        parent: Overlay.overlay
        anchors.fill: parent
        tutorial: tutorial
        searchRoot: window.contentItem.parent
        onShowPage: (id) => window.page = id
    }
}
