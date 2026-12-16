import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property var theme
    required property var i18n
    signal openPreview(int index)

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // Drive offline banner (E-04)
        Rectangle {
            visible: appController.driveOffline
            Layout.fillWidth: true
            height: 56
            radius: 10
            color: Qt.rgba(theme.warning.r, theme.warning.g, theme.warning.b, 0.16)
            border.color: theme.warning
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: i18n.t("offlineTitle") + ": " + appController.currentFolder
                        color: theme.textPrimary
                        font.bold: true
                        font.pixelSize: 13
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                    }
                    Text {
                        text: i18n.t("offlineSubtitle")
                        color: theme.textSecondary
                        font.pixelSize: 11
                    }
                }

                Button {
                    text: i18n.t("rescan")
                    onClicked: appController.rescanCurrentFolder()
                }
            }
        }

        // Top Filter + Sort bar
        Rectangle {
            Layout.fillWidth: true
            height: appController.personModel.count > 0 ? 104 : 52
            radius: 12
            color: theme.surface
            border.color: theme.border
            border.width: 1

            Behavior on height { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8

                // Row 1: Bucket pills + AND/OR toggle + Sort
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Repeater {
                        model: [
                            { id: "all", label: i18n.t("allPhotos") },
                            { id: "unknown", label: i18n.t("unknownFaces") + " (" + appController.unknownFaces + ")" },
                            { id: "no_faces", label: i18n.t("noFaces") + " (" + appController.noFacePhotos + ")" }
                        ]
                        delegate: Rectangle {
                            readonly property bool active: appController.filterBucket === modelData.id
                                                           && (modelData.id !== "all" || appController.selectedPersonCount === 0)
                            height: 30
                            implicitWidth: bucketLbl.implicitWidth + 22
                            radius: 15
                            color: active ? theme.accent : theme.bg
                            border.color: active ? theme.accent : theme.border
                            border.width: 1

                            Text {
                                id: bucketLbl
                                anchors.centerIn: parent
                                text: modelData.label
                                color: active ? theme.accentText : theme.textPrimary
                                font.pixelSize: 12
                                font.weight: active ? Font.DemiBold : Font.Normal
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (modelData.id === "all") {
                                        appController.clearPersonFilters()
                                    } else {
                                        appController.filterBucket = modelData.id
                                    }
                                }
                            }
                        }
                    }

                    // Together AND / OR toggle (F-22, F-23)
                    Rectangle {
                        visible: appController.selectedPersonCount > 0
                        height: 30
                        implicitWidth: modeRow.implicitWidth + 16
                        radius: 15
                        color: Qt.rgba(theme.accentSecondary.r, theme.accentSecondary.g, theme.accentSecondary.b, 0.18)
                        border.color: theme.accentSecondary
                        border.width: 1

                        RowLayout {
                            id: modeRow
                            anchors.centerIn: parent
                            spacing: 6

                            Text {
                                text: i18n.t("together") + " (" + appController.selectedPersonCount + "):"
                                color: theme.textPrimary
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                            }

                            Rectangle {
                                height: 22
                                width: 40
                                radius: 11
                                color: appController.filterMode === "AND" ? theme.accent : "transparent"
                                Text {
                                    anchors.centerIn: parent
                                    text: "AND"
                                    color: appController.filterMode === "AND" ? theme.accentText : theme.textSecondary
                                    font.pixelSize: 11
                                    font.bold: true
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: appController.filterMode = "AND"
                                }
                            }

                            Rectangle {
                                height: 22
                                width: 34
                                radius: 11
                                color: appController.filterMode === "OR" ? theme.accent : "transparent"
                                Text {
                                    anchors.centerIn: parent
                                    text: "OR"
                                    color: appController.filterMode === "OR" ? theme.accentText : theme.textSecondary
                                    font.pixelSize: 11
                                    font.bold: true
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: appController.filterMode = "OR"
                                }
                            }

                            Text {
                                text: "✕"
                                color: theme.textSecondary
                                font.pixelSize: 12
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: appController.clearPersonFilters()
                                }
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    // Photo count badge
                    Text {
                        text: appController.photoModel.count + " " + i18n.t("photosCount")
                        color: theme.textSecondary
                        font.pixelSize: 12
                    }

                    // Sort field selector (F-24)
                    ComboBox {
                        id: sortCombo
                        implicitWidth: 118
                        implicitHeight: 30
                        model: [
                            { key: "date", label: i18n.t("sortDate") },
                            { key: "filename", label: i18n.t("sortName") },
                            { key: "size", label: i18n.t("sortSize") }
                        ]
                        textRole: "label"
                        currentIndex: appController.sortField === "filename" ? 1
                                    : appController.sortField === "size" ? 2 : 0
                        onActivated: function(idx) {
                            appController.sortField = model[idx].key
                        }
                    }

                    Rectangle {
                        width: 30
                        height: 30
                        radius: 8
                        color: theme.bg
                        border.color: theme.border
                        Text {
                            anchors.centerIn: parent
                            text: appController.sortDesc ? "↓" : "↑"
                            color: theme.textPrimary
                            font.pixelSize: 14
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: appController.sortDesc = !appController.sortDesc
                        }
                    }
                }

                // Row 2: Scrollable Person Filter Chips for Together / Single-person filtering
                ListView {
                    visible: appController.personModel.count > 0
                    Layout.fillWidth: true
                    height: 44
                    orientation: ListView.Horizontal
                    spacing: 8
                    clip: true
                    model: appController.personModel

                    delegate: Rectangle {
                        height: 38
                        width: chipRow.implicitWidth + 18
                        radius: 19
                        color: model.selected ? theme.accent : theme.bg
                        border.color: model.selected ? theme.accent : theme.border
                        border.width: 1

                        Behavior on color { ColorAnimation { duration: 140 } }

                        RowLayout {
                            id: chipRow
                            anchors.centerIn: parent
                            spacing: 8

                            Rectangle {
                                width: 26
                                height: 26
                                radius: 13
                                clip: true
                                color: theme.surface
                                Image {
                                    anchors.fill: parent
                                    source: model.faceThumbUrl
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                }
                            }

                            Text {
                                text: model.displayName
                                color: model.selected ? theme.accentText : theme.textPrimary
                                font.pixelSize: 12
                                font.weight: model.selected ? Font.DemiBold : Font.Normal
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: appController.togglePersonFilter(model.personId)
                        }
                    }
                }
            }
        }

        // Photo GridView (F-20, F-41)
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            GridView {
                id: photoGrid
                anchors.fill: parent
                clip: true
                readonly property int idealCell: Math.max(160, Math.min(240, appController.thumbnailSize * 0.8))
                readonly property int columns: Math.max(2, Math.floor(width / idealCell))
                cellWidth: width / columns
                cellHeight: cellWidth
                model: appController.photoModel

                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                delegate: Item {
                    id: cell
                    width: photoGrid.cellWidth
                    height: photoGrid.cellHeight

                    property bool hovered: cardMouse.containsMouse

                    Rectangle {
                        id: card
                        anchors.fill: parent
                        anchors.margins: 6
                        radius: 10
                        clip: true
                        color: theme.surface
                        border.color: cell.hovered ? theme.accent : theme.border
                        border.width: cell.hovered ? 2 : 1

                        scale: cell.hovered ? 1.03 : 1.0
                        Behavior on scale { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }
                        Behavior on border.color { ColorAnimation { duration: 150 } }

                        Image {
                            id: thumbImg
                            anchors.fill: parent
                            source: model.thumbUrl
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            cache: true
                            opacity: status === Image.Ready ? 1.0 : 0.0
                            Behavior on opacity { NumberAnimation { duration: 200 } }
                        }

                        // Subtle bottom gradient caption on hover
                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 36
                            opacity: cell.hovered ? 0.92 : 0.0
                            Behavior on opacity { NumberAnimation { duration: 150 } }
                            gradient: Gradient {
                                GradientStop { position: 0.0; color: "transparent" }
                                GradientStop { position: 1.0; color: "#cc000000" }
                            }

                            Text {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                anchors.margins: 6
                                text: model.filename
                                color: "#ffffff"
                                font.pixelSize: 11
                                elide: Text.ElideMiddle
                            }
                        }

                        // Missing badge (E-02)
                        Rectangle {
                            visible: model.missing
                            anchors.top: parent.top
                            anchors.right: parent.right
                            anchors.margins: 6
                            radius: 6
                            width: 56
                            height: 20
                            color: theme.danger
                            Text {
                                anchors.centerIn: parent
                                text: "Missing"
                                color: "#ffffff"
                                font.pixelSize: 10
                                font.bold: true
                            }
                        }

                        MouseArea {
                            id: cardMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.openPreview(index)
                        }
                    }
                }
            }

            // Empty State (E-09)
            ColumnLayout {
                anchors.centerIn: parent
                visible: appController.photoModel.count === 0
                spacing: 12

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: i18n.t("emptyTitle")
                    color: theme.textPrimary
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: i18n.t("emptySubtitle")
                    color: theme.textSecondary
                    font.pixelSize: 13
                }
                Button {
                    Layout.alignment: Qt.AlignHCenter
                    text: i18n.t("openFolder")
                    onClicked: appController.selectFolder()
                }
            }
        }
    }
}
