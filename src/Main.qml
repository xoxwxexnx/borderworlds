import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1180
    height: 760
    minimumWidth: 860
    minimumHeight: 560
    visible: true
    title: "Børderworlds"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    // 0: Installed Mods, 1: Browse & Download, 2: Profiles & Saves,
    // 3: Binaries & Compatibility, 4: Config Editor, 5: Settings
    property int page: 0

    readonly property bool typing: newProfileDialog.opened
        || nexusHelpDialog.opened
        || searchField.activeFocus
        || apiKeyField.activeFocus
        || customPathField.activeFocus
        || consoleKeyField.activeFocus
        || configEditor.activeFocus

    Shortcut { sequence: "1"; enabled: !win.typing; onActivated: win.page = 0 }
    Shortcut { sequence: "2"; enabled: !win.typing; onActivated: win.page = 1 }
    Shortcut { sequence: "3"; enabled: !win.typing; onActivated: win.page = 2 }
    Shortcut { sequence: "4"; enabled: !win.typing; onActivated: win.page = 3 }
    Shortcut { sequence: "5"; enabled: !win.typing; onActivated: win.page = 4 }
    Shortcut { sequence: "6"; enabled: !win.typing; onActivated: win.page = 5 }
    Shortcut { sequence: "R"; enabled: !win.typing; onActivated: win.page === 1 ? backend.refreshBrowse() : backend.rescanGames() }
    Shortcut { sequence: "N"; enabled: !win.typing; onActivated: newProfileDialog.open() }
    Shortcut { sequence: "L"; enabled: !win.typing; onActivated: backend.launchGame() }
    Shortcut { sequence: "?"; enabled: !win.typing; onActivated: helpPopup.opened ? helpPopup.close() : helpPopup.open() }
    Shortcut { sequence: "Q"; enabled: !win.typing; onActivated: Qt.quit() }
    Shortcut { sequence: "Escape"; enabled: helpPopup.opened; onActivated: helpPopup.close() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            spacing: 0

            // Left navigation sidebar
            Rectangle {
                Layout.preferredWidth: 272
                Layout.fillHeight: true
                color: theme.colors.lighter_background || theme.background

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12

                    // Brand header
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Image {
                            source: "qrc:/borderworlds.svg"
                            Layout.preferredWidth: 32
                            Layout.preferredHeight: 32
                            sourceSize.width: 32
                            sourceSize.height: 32
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Label {
                                Layout.fillWidth: true
                                text: "Børderworlds"
                                font.pixelSize: 19
                                font.bold: true
                                elide: Text.ElideRight
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("BL1 & BL2 Mod Manager")
                                font.pixelSize: 11
                                color: theme.colors.muted || theme.foreground
                                elide: Text.ElideRight
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 1
                        color: theme.colors.selection || theme.foreground
                        opacity: 0.35
                    }

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("GAMES")
                        font.pixelSize: 11
                        font.bold: true
                        color: theme.colors.muted || theme.foreground
                    }

                    Repeater {
                        model: backend.games
                        delegate: Rectangle {
                            id: gameItem
                            required property var modelData
                            readonly property bool selected: backend.activeGameId === modelData.id
                            Layout.fillWidth: true
                            Layout.preferredHeight: 40
                            radius: Math.min(6, theme.radius)
                            color: selected
                                ? (theme.colors.selection || theme.accent)
                                : (gameHover.hovered ? Qt.rgba(1, 1, 1, theme.light ? 0.06 : 0.05) : "transparent")

                            HoverHandler { id: gameHover }

                            Rectangle {
                                visible: gameItem.selected
                                width: 3
                                height: 20
                                radius: 2
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left
                                anchors.leftMargin: 3
                                color: theme.accent
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 10
                                spacing: 8

                                Rectangle {
                                    Layout.preferredWidth: 8
                                    Layout.preferredHeight: 8
                                    radius: 4
                                    color: modelData.installed
                                        ? (theme.colors.green || theme.accent)
                                        : (theme.colors.muted || theme.foreground)
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: modelData.shortName
                                    elide: Text.ElideRight
                                    font.bold: gameItem.selected
                                }

                                Rectangle {
                                    visible: modelData.sdkInstalled
                                    Layout.preferredHeight: 18
                                    Layout.preferredWidth: sdkTag.implicitWidth + 10
                                    radius: 4
                                    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                                    Label {
                                        id: sdkTag
                                        anchors.centerIn: parent
                                        text: "SDK"
                                        font.pixelSize: 10
                                        font.bold: true
                                        color: theme.accent
                                    }
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.activeGameId = modelData.id
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 1
                        color: theme.colors.selection || theme.foreground
                        opacity: 0.35
                    }

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("MENU")
                        font.pixelSize: 11
                        font.bold: true
                        color: theme.colors.muted || theme.foreground
                    }

                    Repeater {
                        model: [
                            { idx: 0, label: qsTr("Installed Mods"), key: "1", badge: backend.installedMods.length > 0 ? String(backend.installedMods.length) : "", alert: false },
                            { idx: 1, label: qsTr("Browse & Download"), key: "2", badge: "", alert: false },
                            { idx: 2, label: qsTr("Profiles & Saves"), key: "3", badge: "", alert: false },
                            { idx: 3, label: qsTr("Binaries & Checks"), key: "4", badge: backend.compatibilityErrorCount > 0 ? String(backend.compatibilityErrorCount) : "", alert: backend.compatibilityErrorCount > 0 },
                            { idx: 4, label: qsTr("Config Editor"), key: "5", badge: "", alert: false },
                            { idx: 5, label: qsTr("Settings"), key: "6", badge: backend.updateAvailable ? "!" : "", alert: backend.updateAvailable }
                        ]
                        delegate: Rectangle {
                            id: navItem
                            required property var modelData
                            readonly property bool selected: win.page === modelData.idx
                            Layout.fillWidth: true
                            Layout.preferredHeight: 38
                            radius: Math.min(6, theme.radius)
                            color: selected
                                ? (theme.colors.selection || theme.accent)
                                : (navHover.hovered ? Qt.rgba(1, 1, 1, theme.light ? 0.06 : 0.05) : "transparent")

                            HoverHandler { id: navHover }

                            Rectangle {
                                visible: navItem.selected
                                width: 3
                                height: 20
                                radius: 2
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left
                                anchors.leftMargin: 3
                                color: theme.accent
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 10
                                spacing: 8

                                Label {
                                    Layout.fillWidth: true
                                    text: modelData.label
                                    elide: Text.ElideRight
                                    font.bold: navItem.selected
                                }

                                Rectangle {
                                    visible: modelData.badge.length > 0
                                    Layout.preferredHeight: 18
                                    Layout.preferredWidth: Math.max(20, navBadge.implicitWidth + 10)
                                    radius: 9
                                    color: modelData.alert
                                        ? (theme.colors.red || "#f7768e")
                                        : (theme.colors.selection || theme.accent)
                                    Label {
                                        id: navBadge
                                        anchors.centerIn: parent
                                        text: modelData.badge
                                        font.pixelSize: 10
                                        font.bold: true
                                        color: modelData.alert ? theme.accentForeground : theme.foreground
                                    }
                                }

                                Label {
                                    text: modelData.key
                                    font.pixelSize: 11
                                    color: theme.colors.muted || theme.foreground
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: win.page = modelData.idx
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }

                    // Active profile summary box
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: profCol.implicitHeight + 16
                        radius: Math.min(6, theme.radius)
                        color: theme.background
                        border.color: theme.colors.selection || "transparent"

                        ColumnLayout {
                            id: profCol
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 2
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("ACTIVE PROFILE")
                                font.pixelSize: 10
                                font.bold: true
                                color: theme.colors.muted || theme.foreground
                            }
                            Label {
                                Layout.fillWidth: true
                                text: backend.activeProfileId
                                font.bold: true
                                elide: Text.ElideRight
                            }
                        }
                    }

                    Button {
                        objectName: "launchButton"
                        Layout.fillWidth: true
                        highlighted: true
                        enabled: backend.activeGame.installed === true
                        Material.roundedScale: theme.radius
                        onClicked: backend.launchGame()
                        contentItem: Label {
                            text: qsTr("Launch Game")
                            color: theme.accentForeground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            font.bold: true
                        }
                    }
                }
            }

            // Right workspace
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // Top status strip (game + compatibility summary)
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 46
                    color: theme.colors.lighter_background || theme.background

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 24
                        anchors.rightMargin: 24
                        spacing: 12

                        Label {
                            text: backend.activeGame.name || ""
                            font.bold: true
                            font.pixelSize: 14
                        }

                        Rectangle {
                            Layout.preferredHeight: 22
                            Layout.preferredWidth: sdkPill.implicitWidth + 14
                            radius: 11
                            color: backend.activeGame.sdkInstalled
                                ? Qt.rgba(0.62, 0.81, 0.42, 0.2)
                                : Qt.rgba(0.88, 0.69, 0.41, 0.2)
                            Label {
                                id: sdkPill
                                anchors.centerIn: parent
                                text: backend.activeGame.sdkInstalled ? qsTr("SDK Ready") : qsTr("SDK Missing")
                                font.pixelSize: 11
                                font.bold: true
                                color: backend.activeGame.sdkInstalled
                                    ? (theme.colors.green || theme.accent)
                                    : (theme.colors.yellow || theme.accent)
                            }
                        }

                        Rectangle {
                            Layout.preferredHeight: 22
                            Layout.preferredWidth: compatPill.implicitWidth + 14
                            radius: 11
                            color: backend.compatibilityErrorCount > 0
                                ? Qt.rgba(0.97, 0.46, 0.56, 0.22)
                                : (backend.compatibilityWarningCount > 0
                                    ? Qt.rgba(0.88, 0.69, 0.41, 0.22)
                                    : Qt.rgba(0.62, 0.81, 0.42, 0.2))
                            Label {
                                id: compatPill
                                anchors.centerIn: parent
                                text: backend.compatibilityErrorCount > 0
                                    ? qsTr("%1 compatibility issues").arg(backend.compatibilityErrorCount)
                                    : (backend.compatibilityWarningCount > 0
                                        ? qsTr("%1 warnings").arg(backend.compatibilityWarningCount)
                                        : qsTr("Compatible"))
                                font.pixelSize: 11
                                font.bold: true
                                color: backend.compatibilityErrorCount > 0
                                    ? (theme.colors.red || "#f7768e")
                                    : (backend.compatibilityWarningCount > 0
                                        ? (theme.colors.yellow || theme.accent)
                                        : (theme.colors.green || theme.accent))
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: win.page = 3
                            }
                        }

                        Item { Layout.fillWidth: true }

                        Button {
                            visible: backend.updateAvailable
                            highlighted: true
                            enabled: !backend.busy
                            Material.roundedScale: theme.radius
                            onClicked: backend.installAppUpdate()
                            contentItem: Label {
                                text: qsTr("Update to %1").arg(backend.latestVersion)
                                color: theme.accentForeground
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                font.bold: true
                            }
                        }

                        Button {
                            text: qsTr("Settings")
                            flat: true
                            Material.roundedScale: theme.radius
                            onClicked: win.page = 5
                        }
                    }
                }

                // Error banner
                Rectangle {
                    Layout.fillWidth: true
                    visible: backend.errorMessage.length > 0
                    implicitHeight: errorRow.implicitHeight + 16
                    color: theme.colors.red || "#bf616a"

                    RowLayout {
                        id: errorRow
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 12

                        Label {
                            Layout.fillWidth: true
                            text: backend.errorMessage
                            wrapMode: Text.Wrap
                            color: theme.accentForeground
                        }
                        Button {
                            text: qsTr("Dismiss")
                            flat: true
                            Material.roundedScale: theme.radius
                            onClicked: backend.clearError()
                        }
                    }
                }

                // Active download / task progress bar
                ProgressBar {
                    Layout.fillWidth: true
                    visible: backend.busy
                    indeterminate: backend.progress <= 0.0
                    value: backend.progress
                }

                // Pages
                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: win.page

                    // Page 0: Installed Mods
                    Item {
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 24
                            spacing: 14

                            RowLayout {
                                Layout.fillWidth: true
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("Installed Mods")
                                        font.pixelSize: 24
                                        font.bold: true
                                    }
                                    Label {
                                        Layout.fillWidth: true
                                        text: backend.activeGame.installed
                                            ? backend.activeGame.installPath
                                            : qsTr("%1 not detected — set path in Settings").arg(backend.activeGame.name || "")
                                        color: theme.colors.muted || theme.foreground
                                        elide: Text.ElideRight
                                    }
                                }
                                Button {
                                    highlighted: true
                                    Material.roundedScale: theme.radius
                                    onClicked: win.page = 1
                                    contentItem: Label {
                                        text: qsTr("Browse Mods")
                                        color: theme.accentForeground
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }

                            ListView {
                                id: installedList
                                objectName: "installedList"
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 8
                                model: backend.installedMods

                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    height: 70
                                    radius: Math.min(6, theme.radius)
                                    color: theme.colors.lighter_background || theme.background
                                    border.color: theme.colors.selection || "transparent"

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 12
                                        spacing: 12

                                        Switch {
                                            checked: modelData.enabled
                                            onToggled: backend.toggleMod(modelData.id, checked)
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2
                                            Label {
                                                Layout.fillWidth: true
                                                text: modelData.name
                                                font.bold: true
                                                elide: Text.ElideRight
                                            }
                                            Label {
                                                Layout.fillWidth: true
                                                text: "%1 · %2".arg(modelData.source).arg(modelData.kind)
                                                font.pixelSize: 12
                                                color: theme.colors.muted || theme.foreground
                                                elide: Text.ElideRight
                                            }
                                        }

                                        Button {
                                            text: qsTr("Config")
                                            flat: true
                                            Material.roundedScale: theme.radius
                                            onClicked: {
                                                backend.loadModConfig(modelData.id)
                                                win.page = 4
                                            }
                                        }

                                        Button {
                                            text: qsTr("Remove")
                                            flat: true
                                            Material.roundedScale: theme.radius
                                            onClicked: backend.uninstallMod(modelData.id)
                                        }
                                    }
                                }

                                Label {
                                    anchors.centerIn: parent
                                    visible: installedList.count === 0
                                    text: qsTr("No mods installed yet. Open Browse & Download to get started.")
                                    color: theme.colors.muted || theme.foreground
                                }
                            }
                        }
                    }

                    // Page 1: Browse & Download
                    Item {
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 24
                            spacing: 12

                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Browse & Download")
                                    font.pixelSize: 24
                                    font.bold: true
                                }
                                Label {
                                    text: backend.autoDownloadDeps
                                        ? qsTr("Auto-downloads dependencies")
                                        : qsTr("Manual dependencies")
                                    font.pixelSize: 12
                                    color: theme.colors.muted || theme.foreground
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                TextField {
                                    id: searchField
                                    Layout.fillWidth: true
                                    placeholderText: qsTr("Search mods or enter a Nexus Mod ID…")
                                    text: backend.searchQuery
                                    onTextEdited: backend.searchQuery = text
                                    onAccepted: backend.refreshBrowse()
                                }

                                Button {
                                    highlighted: true
                                    Material.roundedScale: theme.radius
                                    onClicked: backend.refreshBrowse()
                                    contentItem: Label {
                                        text: qsTr("Fetch")
                                        color: theme.accentForeground
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Repeater {
                                    model: [
                                        { id: "all", label: qsTr("All Sources") },
                                        { id: "sdk-db", label: qsTr("SDK Mod DB") },
                                        { id: "gamebanana", label: "GameBanana" },
                                        { id: "nexus", label: "Nexus Mods" }
                                    ]
                                    delegate: Button {
                                        required property var modelData
                                        flat: backend.browseSource !== modelData.id
                                        highlighted: backend.browseSource === modelData.id
                                        Material.roundedScale: theme.radius
                                        onClicked: {
                                            backend.browseSource = modelData.id
                                            backend.refreshBrowse()
                                        }
                                        contentItem: Label {
                                            text: modelData.label
                                            color: backend.browseSource === modelData.id
                                                ? theme.accentForeground
                                                : theme.foreground
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                    }
                                }
                            }

                            ListView {
                                id: browseList
                                objectName: "browseList"
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 8
                                model: backend.browseMods

                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    height: 88
                                    radius: Math.min(6, theme.radius)
                                    color: theme.colors.lighter_background || theme.background
                                    border.color: theme.colors.selection || "transparent"

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 12
                                        spacing: 12

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 3
                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: 8
                                                Label {
                                                    text: modelData.name
                                                    font.bold: true
                                                    elide: Text.ElideRight
                                                }
                                                Label {
                                                    text: modelData.source
                                                    font.pixelSize: 11
                                                    color: theme.accent
                                                }
                                                Label {
                                                    visible: modelData.dependencies && modelData.dependencies.length > 0
                                                    text: qsTr("+ %1 deps").arg(modelData.dependencies ? modelData.dependencies.length : 0)
                                                    font.pixelSize: 11
                                                    color: theme.colors.muted || theme.foreground
                                                }
                                            }
                                            Label {
                                                Layout.fillWidth: true
                                                text: modelData.summary
                                                font.pixelSize: 12
                                                wrapMode: Text.Wrap
                                                maximumLineCount: 2
                                                elide: Text.ElideRight
                                                color: theme.colors.muted || theme.foreground
                                            }
                                        }

                                        Button {
                                            text: qsTr("Web")
                                            flat: true
                                            Material.roundedScale: theme.radius
                                            onClicked: backend.openExternalUrl(modelData.pageUrl)
                                        }

                                        Button {
                                            highlighted: !modelData.installed
                                            enabled: !backend.busy
                                            Material.roundedScale: theme.radius
                                            onClicked: backend.installCatalogMod(modelData.id)
                                            contentItem: Label {
                                                text: modelData.installed ? qsTr("Reinstall") : qsTr("Download")
                                                color: !modelData.installed ? theme.accentForeground : theme.foreground
                                                horizontalAlignment: Text.AlignHCenter
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                        }
                                    }
                                }

                                Label {
                                    anchors.centerIn: parent
                                    visible: browseList.count === 0
                                    text: qsTr("No mods matched. Click Fetch to load from GameBanana and Nexus Mods.")
                                    color: theme.colors.muted || theme.foreground
                                }
                            }
                        }
                    }

                    // Page 2: Profiles & Isolated Saves
                    Item {
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 24
                            spacing: 14

                            RowLayout {
                                Layout.fillWidth: true
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("Profiles & Isolated Saves")
                                        font.pixelSize: 24
                                        font.bold: true
                                    }
                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("Each profile keeps its own SaveData folder and enabled mod list. Original saves are backed up automatically.")
                                        wrapMode: Text.Wrap
                                        color: theme.colors.muted || theme.foreground
                                    }
                                }
                                Button {
                                    highlighted: true
                                    Material.roundedScale: theme.radius
                                    onClicked: newProfileDialog.open()
                                    contentItem: Label {
                                        text: qsTr("New Profile")
                                        color: theme.accentForeground
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }

                            ListView {
                                id: profileList
                                objectName: "profileList"
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 8
                                model: backend.profiles

                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    height: 68
                                    radius: Math.min(6, theme.radius)
                                    color: theme.colors.lighter_background || theme.background
                                    border.color: modelData.active ? theme.accent : (theme.colors.selection || "transparent")
                                    border.width: modelData.active ? 2 : 1

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 12
                                        spacing: 12

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2
                                            Label {
                                                Layout.fillWidth: true
                                                text: modelData.active
                                                    ? qsTr("%1 (Active)").arg(modelData.name)
                                                    : modelData.name
                                                font.bold: true
                                                elide: Text.ElideRight
                                            }
                                            Label {
                                                Layout.fillWidth: true
                                                text: qsTr("%1 saves · %2 enabled mods")
                                                    .arg(modelData.saveCount)
                                                    .arg(modelData.modCount)
                                                font.pixelSize: 12
                                                color: theme.colors.muted || theme.foreground
                                                elide: Text.ElideRight
                                            }
                                        }

                                        Button {
                                            visible: !modelData.active
                                            highlighted: true
                                            Material.roundedScale: theme.radius
                                            onClicked: backend.switchProfile(modelData.id)
                                            contentItem: Label {
                                                text: qsTr("Activate")
                                                color: theme.accentForeground
                                                horizontalAlignment: Text.AlignHCenter
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                        }

                                        Button {
                                            visible: !modelData.active && !modelData.vanillaSaves
                                            text: qsTr("Delete")
                                            flat: true
                                            Material.roundedScale: theme.radius
                                            onClicked: backend.deleteProfile(modelData.id)
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Page 3: Binaries & Compatibility Checks
                    Item {
                        Flickable {
                            anchors.fill: parent
                            anchors.margins: 24
                            contentWidth: width
                            contentHeight: setupCol.implicitHeight
                            clip: true

                            ColumnLayout {
                                id: setupCol
                                width: parent.width
                                spacing: 16

                                Label {
                                    text: qsTr("Binaries & Compatibility Checks")
                                    font.pixelSize: 24
                                    font.bold: true
                                }

                                // Live Compatibility Diagnostics
                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: compatCol.implicitHeight + 28
                                    radius: Math.min(6, theme.radius)
                                    color: theme.colors.lighter_background || theme.background
                                    border.color: theme.colors.selection || "transparent"

                                    ColumnLayout {
                                        id: compatCol
                                        anchors.fill: parent
                                        anchors.margins: 14
                                        spacing: 10

                                        RowLayout {
                                            Layout.fillWidth: true
                                            Label {
                                                Layout.fillWidth: true
                                                text: qsTr("Compatibility Check (%1)").arg(backend.activeGame.shortName || "")
                                                font.bold: true
                                                font.pixelSize: 16
                                            }
                                            Button {
                                                text: qsTr("Re-check")
                                                flat: true
                                                Material.roundedScale: theme.radius
                                                onClicked: backend.rescanGames()
                                            }
                                        }

                                        Repeater {
                                            model: backend.compatibilityIssues
                                            delegate: Rectangle {
                                                required property var modelData
                                                Layout.fillWidth: true
                                                implicitHeight: issueRow.implicitHeight + 16
                                                radius: Math.min(4, theme.radius)
                                                color: theme.background
                                                border.color: modelData.severity === "error"
                                                    ? (theme.colors.red || "#f7768e")
                                                    : (modelData.severity === "warning"
                                                        ? (theme.colors.yellow || theme.accent)
                                                        : (theme.colors.green || theme.accent))

                                                RowLayout {
                                                    id: issueRow
                                                    anchors.fill: parent
                                                    anchors.margins: 8
                                                    spacing: 10

                                                    ColumnLayout {
                                                        Layout.fillWidth: true
                                                        spacing: 2
                                                        Label {
                                                            Layout.fillWidth: true
                                                            text: modelData.title
                                                            font.bold: true
                                                            elide: Text.ElideRight
                                                        }
                                                        Label {
                                                            Layout.fillWidth: true
                                                            text: modelData.detail
                                                            font.pixelSize: 12
                                                            wrapMode: Text.Wrap
                                                            color: theme.colors.muted || theme.foreground
                                                        }
                                                    }

                                                    Button {
                                                        visible: modelData.fixAction.length > 0
                                                        highlighted: true
                                                        enabled: !backend.busy
                                                        Material.roundedScale: theme.radius
                                                        onClicked: backend.applyCompatibilityFix(modelData.fixAction)
                                                        contentItem: Label {
                                                            text: modelData.fixLabel
                                                            color: theme.accentForeground
                                                            horizontalAlignment: Text.AlignHCenter
                                                            verticalAlignment: Text.AlignVCenter
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }

                                // PythonSDK Card
                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: sdkCol.implicitHeight + 28
                                    radius: Math.min(6, theme.radius)
                                    color: theme.colors.lighter_background || theme.background
                                    border.color: theme.colors.selection || "transparent"

                                    ColumnLayout {
                                        id: sdkCol
                                        anchors.fill: parent
                                        anchors.margins: 14
                                        spacing: 8

                                        RowLayout {
                                            Layout.fillWidth: true
                                            Label {
                                                Layout.fillWidth: true
                                                text: qsTr("PythonSDK (%1)").arg(backend.activeGame.shortName || "")
                                                font.bold: true
                                                font.pixelSize: 16
                                            }
                                            Label {
                                                text: backend.activeGame.sdkInstalled ? qsTr("Installed") : qsTr("Not installed")
                                                color: backend.activeGame.sdkInstalled
                                                    ? (theme.colors.green || theme.accent)
                                                    : (theme.colors.muted || theme.foreground)
                                            }
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            text: qsTr("Downloads the latest Willow PythonSDK from GitHub and extracts it into your game folder.")
                                            wrapMode: Text.Wrap
                                            color: theme.colors.muted || theme.foreground
                                        }

                                        RowLayout {
                                            spacing: 8
                                            Button {
                                                highlighted: true
                                                enabled: !backend.busy
                                                Material.roundedScale: theme.radius
                                                onClicked: backend.installSdk()
                                                contentItem: Label {
                                                    text: backend.activeGame.sdkInstalled ? qsTr("Update PythonSDK") : qsTr("Install PythonSDK")
                                                    color: theme.accentForeground
                                                    horizontalAlignment: Text.AlignHCenter
                                                    verticalAlignment: Text.AlignVCenter
                                                }
                                            }
                                            Button {
                                                text: qsTr("Copy Steam Launch Options")
                                                Material.roundedScale: theme.radius
                                                onClicked: backend.copyLaunchOptions()
                                            }
                                            Button {
                                                visible: !backend.activeGame.vcRuntimeInstalled
                                                enabled: !backend.busy
                                                text: qsTr("Install VC++ 2022")
                                                Material.roundedScale: theme.radius
                                                onClicked: backend.installVcRuntime()
                                            }
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            text: backend.activeGame.launchOptions || ""
                                            font.family: "monospace"
                                            font.pixelSize: 12
                                            wrapMode: Text.Wrap
                                            color: theme.accent
                                        }
                                    }
                                }

                                // OpenBLCMM Card
                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: blcmmCol.implicitHeight + 28
                                    radius: Math.min(6, theme.radius)
                                    color: theme.colors.lighter_background || theme.background
                                    border.color: theme.colors.selection || "transparent"

                                    ColumnLayout {
                                        id: blcmmCol
                                        anchors.fill: parent
                                        anchors.margins: 14
                                        spacing: 8

                                        RowLayout {
                                            Layout.fillWidth: true
                                            Label {
                                                Layout.fillWidth: true
                                                text: "OpenBLCMM"
                                                font.bold: true
                                                font.pixelSize: 16
                                            }
                                            Label {
                                                text: backend.openBlcmmInstalled ? qsTr("Installed") : qsTr("Not installed")
                                                color: backend.openBlcmmInstalled
                                                    ? (theme.colors.green || theme.accent)
                                                    : (theme.colors.muted || theme.foreground)
                                            }
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            text: qsTr("Downloads OpenBLCMM (Linux Java release) for merging and configuring BL2 text mods like UCP, Exodus, and Reborn.")
                                            wrapMode: Text.Wrap
                                            color: theme.colors.muted || theme.foreground
                                        }

                                        Button {
                                            enabled: !backend.busy
                                            text: backend.openBlcmmInstalled ? qsTr("Update OpenBLCMM") : qsTr("Install OpenBLCMM")
                                            Material.roundedScale: theme.radius
                                            onClicked: backend.installOpenBlcmm()
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Page 4: Config Editor
                    Item {
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 24
                            spacing: 12

                            Label {
                                text: qsTr("Config Editor")
                                font.pixelSize: 24
                                font.bold: true
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                TextField {
                                    id: consoleKeyField
                                    Layout.preferredWidth: 260
                                    placeholderText: qsTr("Console key (e.g. Tilde, F6)")
                                    text: backend.consoleKey
                                    onAccepted: backend.setConsoleKey(text)
                                }
                                Button {
                                    text: qsTr("Apply Console Key")
                                    Material.roundedScale: theme.radius
                                    onClicked: backend.setConsoleKey(consoleKeyField.text)
                                }
                                Item { Layout.fillWidth: true }
                                Button {
                                    text: qsTr("Load Game INI")
                                    flat: true
                                    Material.roundedScale: theme.radius
                                    onClicked: backend.loadGameIniConfig()
                                }
                                Button {
                                    highlighted: true
                                    Material.roundedScale: theme.radius
                                    onClicked: backend.saveConfigText(configEditor.text)
                                    contentItem: Label {
                                        text: qsTr("Save File")
                                        color: theme.accentForeground
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Editing: %1").arg(backend.configFileName)
                                font.pixelSize: 12
                                color: theme.colors.muted || theme.foreground
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                radius: Math.min(6, theme.radius)
                                color: theme.colors.lighter_background || theme.background
                                border.color: theme.colors.selection || "transparent"

                                ScrollView {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    TextArea {
                                        id: configEditor
                                        text: backend.configText
                                        font.family: "monospace"
                                        font.pixelSize: 12
                                        wrapMode: TextEdit.NoWrap
                                    }
                                }
                            }
                        }
                    }

                    // Page 5: Dedicated Settings Menu
                    Item {
                        Flickable {
                            anchors.fill: parent
                            anchors.margins: 24
                            contentWidth: width
                            contentHeight: settingsCol.implicitHeight
                            clip: true

                            ColumnLayout {
                                id: settingsCol
                                width: parent.width
                                spacing: 16

                                Label {
                                    text: qsTr("Settings")
                                    font.pixelSize: 24
                                    font.bold: true
                                }

                                // Updates Card
                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: updCol.implicitHeight + 28
                                    radius: Math.min(6, theme.radius)
                                    color: theme.colors.lighter_background || theme.background
                                    border.color: backend.updateAvailable ? theme.accent : (theme.colors.selection || "transparent")

                                    ColumnLayout {
                                        id: updCol
                                        anchors.fill: parent
                                        anchors.margins: 14
                                        spacing: 8

                                        RowLayout {
                                            Layout.fillWidth: true
                                            Label {
                                                Layout.fillWidth: true
                                                text: qsTr("Børderworlds Updates (v%1)").arg(backend.appVersion)
                                                font.bold: true
                                                font.pixelSize: 16
                                            }
                                            Label {
                                                text: backend.updateAvailable
                                                    ? qsTr("New version: %1").arg(backend.latestVersion)
                                                    : qsTr("Up to date")
                                                color: backend.updateAvailable
                                                    ? theme.accent
                                                    : (theme.colors.green || theme.foreground)
                                            }
                                        }

                                        RowLayout {
                                            spacing: 8
                                            Button {
                                                text: qsTr("Check for Updates")
                                                enabled: !backend.busy
                                                Material.roundedScale: theme.radius
                                                onClicked: backend.checkForUpdates()
                                            }
                                            Button {
                                                visible: backend.updateAvailable
                                                highlighted: true
                                                enabled: !backend.busy
                                                Material.roundedScale: theme.radius
                                                onClicked: backend.installAppUpdate()
                                                contentItem: Label {
                                                    text: qsTr("Install Update (%1)").arg(backend.latestVersion)
                                                    color: theme.accentForeground
                                                    horizontalAlignment: Text.AlignHCenter
                                                    verticalAlignment: Text.AlignVCenter
                                                }
                                            }
                                        }
                                    }
                                }

                                // Automation & Safety Card
                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: autoCol.implicitHeight + 28
                                    radius: Math.min(6, theme.radius)
                                    color: theme.colors.lighter_background || theme.background
                                    border.color: theme.colors.selection || "transparent"

                                    ColumnLayout {
                                        id: autoCol
                                        anchors.fill: parent
                                        anchors.margins: 14
                                        spacing: 8

                                        Label {
                                            text: qsTr("Downloads & Save Safety")
                                            font.bold: true
                                            font.pixelSize: 16
                                        }

                                        Switch {
                                            text: qsTr("Automatically download required mod dependencies & PythonSDK")
                                            checked: backend.autoDownloadDeps
                                            onToggled: backend.autoDownloadDeps = checked
                                        }

                                        Switch {
                                            text: qsTr("Automatically back up original saves before profile swaps")
                                            checked: backend.autoBackupSaves
                                            onToggled: backend.autoBackupSaves = checked
                                        }
                                    }
                                }

                                // Nexus Mods Integration Card
                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: nexusCol.implicitHeight + 28
                                    radius: Math.min(6, theme.radius)
                                    color: theme.colors.lighter_background || theme.background
                                    border.color: theme.colors.selection || "transparent"

                                    ColumnLayout {
                                        id: nexusCol
                                        anchors.fill: parent
                                        anchors.margins: 14
                                        spacing: 10

                                        Label {
                                            text: qsTr("Nexus Mods Integration")
                                            font.bold: true
                                            font.pixelSize: 16
                                        }

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8
                                            TextField {
                                                id: apiKeyField
                                                Layout.fillWidth: true
                                                placeholderText: qsTr("Nexus Mods Personal API Key")
                                                echoMode: TextInput.Password
                                                text: backend.nexusApiKey
                                                onAccepted: backend.nexusApiKey = text
                                            }
                                            Button {
                                                text: qsTr("Get API Key")
                                                flat: true
                                                Material.roundedScale: theme.radius
                                                onClicked: nexusHelpDialog.open()
                                            }
                                            Button {
                                                highlighted: true
                                                Material.roundedScale: theme.radius
                                                onClicked: backend.nexusApiKey = apiKeyField.text
                                                contentItem: Label {
                                                    text: qsTr("Save Key")
                                                    color: theme.accentForeground
                                                    horizontalAlignment: Text.AlignHCenter
                                                    verticalAlignment: Text.AlignVCenter
                                                }
                                            }
                                        }

                                        RowLayout {
                                            spacing: 8
                                            Button {
                                                text: qsTr("Register nxm:// Handler")
                                                Material.roundedScale: theme.radius
                                                onClicked: backend.registerNxmHandler()
                                            }
                                            Label {
                                                Layout.fillWidth: true
                                                text: qsTr("Lets free Nexus accounts click 'Mod Manager Download' in any browser.")
                                                font.pixelSize: 12
                                                wrapMode: Text.Wrap
                                                color: theme.colors.muted || theme.foreground
                                            }
                                        }
                                    }
                                }

                                // Game Paths Card
                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: pathCol.implicitHeight + 28
                                    radius: Math.min(6, theme.radius)
                                    color: theme.colors.lighter_background || theme.background
                                    border.color: theme.colors.selection || "transparent"

                                    ColumnLayout {
                                        id: pathCol
                                        anchors.fill: parent
                                        anchors.margins: 14
                                        spacing: 10

                                        RowLayout {
                                            Layout.fillWidth: true
                                            Label {
                                                Layout.fillWidth: true
                                                text: qsTr("Game Install Directory (%1)").arg(backend.activeGame.shortName || "")
                                                font.bold: true
                                                font.pixelSize: 16
                                            }
                                            Button {
                                                text: qsTr("Rescan Steam")
                                                flat: true
                                                Material.roundedScale: theme.radius
                                                onClicked: backend.rescanGames()
                                            }
                                        }

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8
                                            TextField {
                                                id: customPathField
                                                Layout.fillWidth: true
                                                placeholderText: qsTr("Custom install path for %1 (leave blank for Steam auto-detect)").arg(backend.activeGame.shortName || "")
                                                text: backend.activeGame.installPath || ""
                                                onAccepted: backend.setCustomGamePath(backend.activeGameId, text)
                                            }
                                            Button {
                                                text: qsTr("Set Path")
                                                Material.roundedScale: theme.radius
                                                onClicked: backend.setCustomGamePath(backend.activeGameId, customPathField.text)
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Bottom status bar
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 30
                    color: theme.colors.lighter_background || theme.background

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        Label {
                            Layout.fillWidth: true
                            text: backend.statusMessage.length > 0
                                ? backend.statusMessage
                                : qsTr("Ready · Press ? for shortcuts")
                            font.pixelSize: 12
                            color: theme.colors.muted || theme.foreground
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }
    }

    // New Profile Dialog
    Dialog {
        id: newProfileDialog
        objectName: "newProfileDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("New Profile")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || theme.accent
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: {
            profileNameField.text = ""
            copySavesCheck.checked = false
            profileNameField.forceActiveFocus()
        }
        onAccepted: if (profileNameField.text.trim() !== "") {
            backend.createProfile(profileNameField.text.trim(), copySavesCheck.checked)
        }

        ColumnLayout {
            implicitWidth: 340
            spacing: 10
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            TextField {
                id: profileNameField
                Layout.fillWidth: true
                placeholderText: qsTr("Profile name (e.g. Loot Randomizer)")
                onAccepted: newProfileDialog.accept()
            }

            CheckBox {
                id: copySavesCheck
                text: qsTr("Copy current saves into this profile")
            }
        }
    }

    // Nexus API Key Instructions Dialog
    Dialog {
        id: nexusHelpDialog
        objectName: "nexusHelpDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("How to Get a Nexus Mods API Key")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || theme.accent
            radius: theme.radius
        }
        standardButtons: Dialog.Close

        ColumnLayout {
            implicitWidth: 420
            spacing: 10
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: qsTr("1. Sign in to your free Nexus Mods account on the official API Keys page.")
                wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("2. Scroll down to 'Personal API Key' and click 'Request an API Key'.")
                wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("3. Copy the key, paste it into Børderworlds Settings, and click Save Key.")
                wrapMode: Text.Wrap
            }

            Button {
                Layout.fillWidth: true
                highlighted: true
                Material.roundedScale: theme.radius
                onClicked: backend.openExternalUrl("https://next.nexusmods.com/settings/api-keys")
                contentItem: Label {
                    text: qsTr("Open Nexus API Keys Page")
                    color: theme.accentForeground
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    font.bold: true
                }
            }
        }
    }

    // Shortcuts Help Overlay
    Popup {
        id: helpPopup
        objectName: "helpPopup"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 20
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || theme.accent
            radius: theme.radius
        }

        ColumnLayout {
            implicitWidth: 360
            spacing: 8
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                text: qsTr("Keyboard Shortcuts")
                font.pixelSize: 18
                font.bold: true
            }
            Label { text: qsTr("1–6   Switch views") }
            Label { text: qsTr("N     Create new save profile") }
            Label { text: qsTr("R     Refresh mods / rescan Steam") }
            Label { text: qsTr("L     Launch active game") }
            Label { text: qsTr("?     Toggle this help") }
            Label { text: qsTr("Q     Quit Børderworlds") }
        }
    }
}
