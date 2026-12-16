import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "qml"

ApplicationWindow {
    id: win
    visible: true
    width: 1280
    height: 820
    minimumWidth: 920
    minimumHeight: 620
    title: "FaceOrganizer"
    color: theme.bg

    Theme {
        id: theme
        currentTheme: appController.themeName
    }

    I18n {
        id: i18n
        lang: appController.language
    }

    property int activeTab: 0 // 0 = Gallery, 1 = People, 2 = Settings

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ---------------- SIDEBAR ----------------
        Rectangle {
            Layout.preferredWidth: 236
            Layout.fillHeight: true
            color: theme.sidebarBg

            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                color: theme.border
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 14

                // Brand header
                ColumnLayout {
                    spacing: 2
                    Text {
                        text: "FaceOrganizer"
                        color: theme.textPrimary
                        font.pixelSize: 20
                        font.bold: true
                    }
                    Text {
                        text: i18n.t("appSubtitle")
                        color: theme.textSecondary
                        font.pixelSize: 11
                    }
                }

                // Select Folder + Rescan
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Rectangle {
                        Layout.fillWidth: true
                        height: 36
                        radius: 10
                        color: theme.accent
                        Text {
                            anchors.centerIn: parent
                            text: i18n.t("openFolder")
                            color: theme.accentText
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: appController.selectFolder()
                        }
                    }

                    Rectangle {
                        visible: appController.currentFolder.length > 0
                        width: 36
                        height: 36
                        radius: 10
                        color: theme.surface
                        border.color: theme.border
                        Text {
                            anchors.centerIn: parent
                            text: "↻"
                            color: theme.textPrimary
                            font.pixelSize: 16
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: appController.rescanCurrentFolder()
                        }
                    }
                }

                Text {
                    visible: appController.currentFolder.length > 0
                    Layout.fillWidth: true
                    text: appController.currentFolder
                    color: theme.textSecondary
                    font.pixelSize: 10
                    elide: Text.ElideMiddle
                }

                // Navigation Tabs
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: [
                            { idx: 0, label: i18n.t("gallery"), count: appController.totalPhotos },
                            { idx: 1, label: i18n.t("people"), count: appController.totalPersons },
                            { idx: 2, label: i18n.t("settings"), count: -1 }
                        ]
                        delegate: Rectangle {
                            readonly property bool active: win.activeTab === modelData.idx
                            Layout.fillWidth: true
                            height: 40
                            radius: 10
                            color: active ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                                          : (navMouse.containsMouse ? theme.surfaceHover : "transparent")
                            border.color: active ? theme.accent : "transparent"
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12

                                Text {
                                    text: modelData.label
                                    color: active ? theme.accent : theme.textPrimary
                                    font.pixelSize: 13
                                    font.weight: active ? Font.DemiBold : Font.Normal
                                    Layout.fillWidth: true
                                }

                                Text {
                                    visible: modelData.count >= 0
                                    text: modelData.count
                                    color: theme.textSecondary
                                    font.pixelSize: 11
                                }
                            }

                            MouseArea {
                                id: navMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: win.activeTab = modelData.idx
                            }
                        }
                    }
                }

                Item { Layout.fillHeight: true }

                // Animated Indexing Progress Card (F-05, F-42)
                Rectangle {
                    visible: appController.indexing
                    Layout.fillWidth: true
                    implicitHeight: progressCol.implicitHeight + 20
                    radius: 12
                    color: theme.surface
                    border.color: theme.accent
                    border.width: 1

                    ColumnLayout {
                        id: progressCol
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            // Animated pulse ring
                            Rectangle {
                                width: 10
                                height: 10
                                radius: 5
                                color: appController.paused ? theme.warning : theme.accent
                                SequentialAnimation on opacity {
                                    running: appController.indexing && !appController.paused
                                    loops: Animation.Infinite
                                    NumberAnimation { from: 1.0; to: 0.25; duration: 600 }
                                    NumberAnimation { from: 0.25; to: 1.0; duration: 600 }
                                }
                            }

                            Text {
                                text: appController.statusText
                                color: theme.textPrimary
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        // Smooth progress bar
                        Rectangle {
                            Layout.fillWidth: true
                            height: 6
                            radius: 3
                            color: theme.bg
                            clip: true

                            Rectangle {
                                height: parent.height
                                radius: 3
                                color: theme.accent
                                width: appController.progressTotal > 0
                                       ? parent.width * Math.min(1.0, appController.progressCurrent / appController.progressTotal)
                                       : parent.width * 0.25
                                Behavior on width { NumberAnimation { duration: 150 } }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: appController.progressCurrent + " / " + appController.progressTotal
                                  + (appController.currentFile.length > 0 ? "  " + appController.currentFile : "")
                            color: theme.textSecondary
                            font.pixelSize: 10
                            elide: Text.ElideMiddle
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Button {
                                Layout.fillWidth: true
                                implicitHeight: 26
                                font.pixelSize: 11
                                text: appController.paused ? i18n.t("resume") : i18n.t("pause")
                                onClicked: appController.paused ? appController.resumeIndexing()
                                                                : appController.pauseIndexing()
                            }

                            Button {
                                implicitHeight: 26
                                font.pixelSize: 11
                                text: i18n.t("stop")
                                onClicked: appController.stopIndexing()
                            }
                        }
                    }
                }

                // Read-only badge
                Text {
                    Layout.fillWidth: true
                    text: i18n.t("readOnlyNote")
                    color: theme.textSecondary
                    font.pixelSize: 10
                    wrapMode: Text.WordWrap
                }
            }
        }

        // ---------------- MAIN CONTENT AREA ----------------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 16
            spacing: 10

            // Warning banner (e.g., missing ONNX models)
            Rectangle {
                visible: appController.warningBanner.length > 0
                Layout.fillWidth: true
                height: 44
                radius: 10
                color: Qt.rgba(theme.warning.r, theme.warning.g, theme.warning.b, 0.16)
                border.color: theme.warning
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12

                    Text {
                        text: appController.warningBanner
                        color: theme.textPrimary
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Text {
                        text: "✕"
                        color: theme.textPrimary
                        font.pixelSize: 14
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: appController.clearWarning()
                        }
                    }
                }
            }

            // Tab Views with smooth opacity fade (F-41)
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                GalleryView {
                    anchors.fill: parent
                    theme: theme
                    i18n: i18n
                    visible: opacity > 0.01
                    opacity: win.activeTab === 0 ? 1.0 : 0.0
                    Behavior on opacity { NumberAnimation { duration: 160 } }
                    onOpenPreview: function(idx) {
                        previewOverlay.openAt(idx);
                    }
                }

                PeopleView {
                    anchors.fill: parent
                    theme: theme
                    i18n: i18n
                    visible: opacity > 0.01
                    opacity: win.activeTab === 1 ? 1.0 : 0.0
                    Behavior on opacity { NumberAnimation { duration: 160 } }
                    onJumpToGallery: win.activeTab = 0
                }

                // Settings View (Themes F-40, Language EN/ID, Thumbnail size)
                Flickable {
                    anchors.fill: parent
                    visible: opacity > 0.01
                    opacity: win.activeTab === 2 ? 1.0 : 0.0
                    Behavior on opacity { NumberAnimation { duration: 160 } }
                    contentHeight: settingsCol.implicitHeight + 24
                    clip: true

                    ColumnLayout {
                        id: settingsCol
                        width: Math.min(parent.width, 560)
                        spacing: 18

                        Text {
                            text: i18n.t("settings")
                            color: theme.textPrimary
                            font.pixelSize: 22
                            font.bold: true
                        }

                        // Theme Picker (F-40)
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: themeCol.implicitHeight + 28
                            radius: 12
                            color: theme.surface
                            border.color: theme.border

                            ColumnLayout {
                                id: themeCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 10

                                Text {
                                    text: i18n.t("theme")
                                    color: theme.textPrimary
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                }

                                RowLayout {
                                    spacing: 10
                                    Repeater {
                                        model: [
                                            { id: "dark", label: i18n.t("themeDark") },
                                            { id: "light", label: i18n.t("themeLight") },
                                            { id: "midnight", label: i18n.t("themeMidnight") }
                                        ]
                                        delegate: Rectangle {
                                            readonly property bool active: appController.themeName === modelData.id
                                            height: 36
                                            implicitWidth: tLbl.implicitWidth + 28
                                            radius: 10
                                            color: active ? theme.accent : theme.bg
                                            border.color: active ? theme.accent : theme.border

                                            Text {
                                                id: tLbl
                                                anchors.centerIn: parent
                                                text: modelData.label
                                                color: active ? theme.accentText : theme.textPrimary
                                                font.pixelSize: 12
                                                font.weight: active ? Font.DemiBold : Font.Normal
                                            }
                                            MouseArea {
                                                anchors.fill: parent
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: appController.themeName = modelData.id
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // Language Picker (EN / ID)
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: langCol.implicitHeight + 28
                            radius: 12
                            color: theme.surface
                            border.color: theme.border

                            ColumnLayout {
                                id: langCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 10

                                Text {
                                    text: i18n.t("language")
                                    color: theme.textPrimary
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                }

                                RowLayout {
                                    spacing: 10
                                    Repeater {
                                        model: [
                                            { id: "en", label: "English" },
                                            { id: "id", label: "Bahasa Indonesia" }
                                        ]
                                        delegate: Rectangle {
                                            readonly property bool active: appController.language === modelData.id
                                            height: 36
                                            implicitWidth: lLbl.implicitWidth + 28
                                            radius: 10
                                            color: active ? theme.accent : theme.bg
                                            border.color: active ? theme.accent : theme.border

                                            Text {
                                                id: lLbl
                                                anchors.centerIn: parent
                                                text: modelData.label
                                                color: active ? theme.accentText : theme.textPrimary
                                                font.pixelSize: 12
                                                font.weight: active ? Font.DemiBold : Font.Normal
                                            }
                                            MouseArea {
                                                anchors.fill: parent
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: appController.language = modelData.id
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // Thumbnail Size
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: thumbCol.implicitHeight + 28
                            radius: 12
                            color: theme.surface
                            border.color: theme.border

                            ColumnLayout {
                                id: thumbCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 10

                                Text {
                                    text: i18n.t("thumbSize") + ": " + appController.thumbnailSize + " px"
                                    color: theme.textPrimary
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                }

                                Slider {
                                    Layout.fillWidth: true
                                    from: 160
                                    to: 384
                                    stepSize: 32
                                    value: appController.thumbnailSize
                                    onMoved: appController.thumbnailSize = Math.round(value)
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // Full-window Photo Preview Overlay
    PhotoPreviewOverlay {
        id: previewOverlay
        anchors.fill: parent
        theme: theme
        i18n: i18n
    }
}
