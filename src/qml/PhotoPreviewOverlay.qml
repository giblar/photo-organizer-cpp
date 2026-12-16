import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property var theme
    required property var i18n

    property int currentIndex: -1
    property var currentPhoto: ({})
    property bool showFaceBoxes: true

    visible: opacity > 0.01
    opacity: currentIndex >= 0 ? 1.0 : 0.0
    color: "#eb0d0f17"
    z: 100

    Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

    function openAt(idx) {
        if (idx < 0 || idx >= appController.photoModel.count) {
            return;
        }
        currentIndex = idx;
        currentPhoto = appController.photoModel.get(idx);
        appController.loadFacesForPhoto(currentPhoto.photoId);
        root.forceActiveFocus();
    }

    function close() {
        currentIndex = -1;
    }

    function nextPhoto() {
        if (currentIndex + 1 < appController.photoModel.count) {
            openAt(currentIndex + 1);
        }
    }

    function prevPhoto() {
        if (currentIndex > 0) {
            openAt(currentIndex - 1);
        }
    }

    // Arrow key & Escape navigation (F-33)
    Keys.onLeftPressed: prevPhoto()
    Keys.onRightPressed: nextPhoto()
    Keys.onEscapePressed: close()

    MouseArea {
        anchors.fill: parent
        onClicked: close()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 12

        // Top bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Text {
                text: (currentPhoto.filename || "") + "  (" + (currentIndex + 1) + " / " + appController.photoModel.count + ")"
                color: "#ffffff"
                font.pixelSize: 15
                font.weight: Font.DemiBold
                elide: Text.ElideMiddle
                Layout.fillWidth: true
            }

            Button {
                text: i18n.t("showFaces") + (root.showFaceBoxes ? " ✓" : "")
                onClicked: root.showFaceBoxes = !root.showFaceBoxes
            }

            Button {
                text: "✕"
                onClicked: root.close()
            }
        }

        // Fit-to-screen image canvas (F-30) + Face boxes overlay (F-32)
        Item {
            id: imageContainer
            Layout.fillWidth: true
            Layout.fillHeight: true

            Image {
                id: previewImg
                anchors.fill: parent
                source: currentPhoto.fullUrl || ""
                fillMode: Image.PreserveAspectFit
                asynchronous: true

                // Face bounding boxes mapped onto paintedWidth x paintedHeight
                Item {
                    visible: root.showFaceBoxes && previewImg.status === Image.Ready
                             && (currentPhoto.photoWidth || 0) > 0 && (currentPhoto.photoHeight || 0) > 0
                    width: previewImg.paintedWidth
                    height: previewImg.paintedHeight
                    anchors.centerIn: parent

                    readonly property real sx: width / Math.max(1, currentPhoto.photoWidth || 1)
                    readonly property real sy: height / Math.max(1, currentPhoto.photoHeight || 1)

                    Repeater {
                        model: appController.previewFacesModel
                        delegate: Rectangle {
                            x: model.bboxX * parent.sx
                            y: model.bboxY * parent.sy
                            width: model.bboxW * parent.sx
                            height: model.bboxH * parent.sy
                            color: "transparent"
                            border.color: theme.accent
                            border.width: 2
                            radius: 6

                            Rectangle {
                                anchors.bottom: parent.top
                                anchors.bottomMargin: 4
                                anchors.left: parent.left
                                height: 22
                                width: faceLbl.implicitWidth + 12
                                radius: 6
                                color: theme.accent

                                Text {
                                    id: faceLbl
                                    anchors.centerIn: parent
                                    text: model.personDisplayName
                                    color: theme.accentText
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                }
                            }
                        }
                    }
                }
            }

            // Previous / Next buttons
            Rectangle {
                visible: root.currentIndex > 0
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: 44
                height: 64
                radius: 10
                color: "#88000000"
                Text {
                    anchors.centerIn: parent
                    text: "‹"
                    color: "#ffffff"
                    font.pixelSize: 28
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.prevPhoto()
                }
            }

            Rectangle {
                visible: root.currentIndex >= 0 && root.currentIndex + 1 < appController.photoModel.count
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: 44
                height: 64
                radius: 10
                color: "#88000000"
                Text {
                    anchors.centerIn: parent
                    text: "›"
                    color: "#ffffff"
                    font.pixelSize: 28
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.nextPhoto()
                }
            }
        }

        // Bottom Metadata & Clickable Source Path Bar (F-26, F-27, F-31)
        Rectangle {
            Layout.fillWidth: true
            height: 54
            radius: 10
            color: "#cc1b1e2b"
            border.color: "#44ffffff"
            border.width: 1

            MouseArea {
                anchors.fill: parent
                // absorb clicks so clicking bar doesn't close preview
            }

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 16

                Text {
                    text: (currentPhoto.takenAt || "").replace("T", " ").replace("Z", "")
                    color: "#d0d6e8"
                    font.pixelSize: 12
                }

                Text {
                    text: (currentPhoto.photoWidth || 0) + " × " + (currentPhoto.photoHeight || 0)
                    color: "#d0d6e8"
                    font.pixelSize: 12
                }

                Text {
                    text: appController.formatFileSize(currentPhoto.fileSize || 0)
                    color: "#d0d6e8"
                    font.pixelSize: 12
                }

                // Clickable source path -> opens OS file manager (F-27)
                Rectangle {
                    Layout.fillWidth: true
                    height: 30
                    radius: 8
                    color: pathMouse.containsMouse ? "#33ffffff" : "#18ffffff"
                    border.color: theme.accent
                    border.width: 1

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        spacing: 8

                        Text {
                            text: currentPhoto.path || ""
                            color: theme.accent
                            font.pixelSize: 12
                            font.underline: pathMouse.containsMouse
                            elide: Text.ElideMiddle
                            Layout.fillWidth: true
                        }

                        Text {
                            text: i18n.t("openInExplorer") + " ↗"
                            color: "#ffffff"
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                        }
                    }

                    MouseArea {
                        id: pathMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (currentPhoto.path) {
                                appController.openInFileManager(currentPhoto.path);
                            }
                        }
                    }
                }
            }
        }
    }
}
