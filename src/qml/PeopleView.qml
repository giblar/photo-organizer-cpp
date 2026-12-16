import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property var theme
    required property var i18n
    signal jumpToGallery()

    property bool mergeMode: false
    property var mergeSelection: []
    property var renameTargetId: 0
    property string renameTargetName: ""
    property var splitTargetId: 0
    property string splitTargetName: ""
    property var splitSelectedFaces: []

    function toggleMergePick(pid) {
        var list = mergeSelection.slice();
        var idx = list.indexOf(pid);
        if (idx >= 0) {
            list.splice(idx, 1);
        } else {
            if (list.length >= 2) {
                list.shift();
            }
            list.push(pid);
        }
        mergeSelection = list;
    }

    function toggleSplitFace(fid) {
        var list = splitSelectedFaces.slice();
        var idx = list.indexOf(fid);
        if (idx >= 0) {
            list.splice(idx, 1);
        } else {
            list.push(fid);
        }
        splitSelectedFaces = list;
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // People Toolbar (Search F-25, Merge F-15, Re-cluster)
        Rectangle {
            Layout.fillWidth: true
            height: 54
            radius: 12
            color: theme.surface
            border.color: theme.border
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 10

                TextField {
                    Layout.preferredWidth: 260
                    Layout.fillHeight: true
                    placeholderText: i18n.t("searchPeople")
                    text: appController.personSearch
                    onTextChanged: appController.personSearch = text
                    color: theme.textPrimary
                    background: Rectangle {
                        radius: 8
                        color: theme.bg
                        border.color: parent.activeFocus ? theme.accent : theme.border
                    }
                }

                Text {
                    text: appController.personModel.count + " " + i18n.t("peopleCount")
                    color: theme.textSecondary
                    font.pixelSize: 12
                }

                Item { Layout.fillWidth: true }

                Button {
                    visible: root.mergeMode && root.mergeSelection.length === 2
                    text: i18n.t("mergeSelected")
                    onClicked: {
                        appController.mergePersons(root.mergeSelection[0], root.mergeSelection[1]);
                        root.mergeSelection = [];
                        root.mergeMode = false;
                    }
                }

                Button {
                    text: root.mergeMode ? i18n.t("cancel") : i18n.t("mergeMode")
                    onClicked: {
                        root.mergeMode = !root.mergeMode;
                        root.mergeSelection = [];
                    }
                }

                Button {
                    text: i18n.t("recluster")
                    enabled: !appController.indexing
                    onClicked: appController.reclusterFaces(0.35, 5)
                }
            }
        }

        // People Cluster Grid
        GridView {
            id: peopleGrid
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            readonly property int columns: Math.max(2, Math.floor(width / 210))
            cellWidth: width / columns
            cellHeight: 245
            model: appController.personModel

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Item {
                width: peopleGrid.cellWidth
                height: peopleGrid.cellHeight

                readonly property bool mergePicked: root.mergeSelection.indexOf(model.personId) >= 0

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 8
                    radius: 14
                    color: theme.surface
                    border.color: mergePicked ? theme.accent : (cardHover.containsMouse ? theme.accent : theme.border)
                    border.width: mergePicked ? 2 : 1

                    scale: cardHover.containsMouse ? 1.02 : 1.0
                    Behavior on scale { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }

                    MouseArea {
                        id: cardHover
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (root.mergeMode) {
                                root.toggleMergePick(model.personId);
                            } else {
                                appController.selectSinglePersonFilter(model.personId);
                                root.jumpToGallery();
                            }
                        }
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        // Circular face avatar
                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            width: 108
                            height: 108
                            radius: 54
                            clip: true
                            color: theme.bg
                            border.color: mergePicked ? theme.accent : theme.border
                            border.width: 2

                            Image {
                                anchors.fill: parent
                                source: model.faceThumbUrl
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: model.displayName
                            color: theme.textPrimary
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: model.photoCount + " " + i18n.t("photosCount")
                                  + " · " + model.faceCount + " " + i18n.t("facesCount")
                            color: theme.textSecondary
                            font.pixelSize: 11
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            visible: !root.mergeMode

                            Button {
                                Layout.fillWidth: true
                                implicitHeight: 28
                                text: i18n.t("rename")
                                font.pixelSize: 11
                                onClicked: {
                                    root.renameTargetId = model.personId;
                                    root.renameTargetName = model.name;
                                    renameInput.text = model.name;
                                    renameDialog.open();
                                }
                            }

                            Button {
                                Layout.fillWidth: true
                                implicitHeight: 28
                                text: i18n.t("split")
                                font.pixelSize: 11
                                enabled: model.faceCount > 1
                                onClicked: {
                                    root.splitTargetId = model.personId;
                                    root.splitTargetName = model.displayName;
                                    root.splitSelectedFaces = [];
                                    splitNameInput.text = "";
                                    appController.loadFacesForPerson(model.personId);
                                    splitDialog.open();
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // Rename Dialog (F-14)
    Dialog {
        id: renameDialog
        anchors.centerIn: parent
        width: 360
        modal: true
        title: i18n.t("renamePersonTitle")
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 10
            TextField {
                id: renameInput
                Layout.fillWidth: true
                placeholderText: "Name..."
                onAccepted: renameDialog.accept()
            }
        }

        onAccepted: {
            appController.renamePerson(root.renameTargetId, renameInput.text);
        }
    }

    // Split Cluster Dialog (F-16)
    Dialog {
        id: splitDialog
        anchors.centerIn: parent
        width: 560
        height: 480
        modal: true
        title: i18n.t("splitClusterTitle") + " — " + root.splitTargetName
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            Text {
                text: i18n.t("splitClusterHint")
                color: theme.textSecondary
                font.pixelSize: 12
            }

            TextField {
                id: splitNameInput
                Layout.fillWidth: true
                placeholderText: i18n.t("newPersonName")
            }

            GridView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                cellWidth: 96
                cellHeight: 96
                model: appController.splitFacesModel

                delegate: Item {
                    width: 96
                    height: 96
                    readonly property bool picked: root.splitSelectedFaces.indexOf(model.faceId) >= 0

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 4
                        radius: 8
                        clip: true
                        color: theme.bg
                        border.color: picked ? theme.accent : theme.border
                        border.width: picked ? 3 : 1

                        Image {
                            anchors.fill: parent
                            source: model.faceThumbUrl
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                        }

                        Rectangle {
                            visible: picked
                            anchors.top: parent.top
                            anchors.right: parent.right
                            anchors.margins: 4
                            width: 20
                            height: 20
                            radius: 10
                            color: theme.accent
                            Text {
                                anchors.centerIn: parent
                                text: "✓"
                                color: theme.accentText
                                font.pixelSize: 12
                                font.bold: true
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.toggleSplitFace(model.faceId)
                        }
                    }
                }
            }
        }

        onAccepted: {
            if (root.splitSelectedFaces.length > 0) {
                appController.splitPerson(root.splitTargetId, root.splitSelectedFaces, splitNameInput.text);
            }
        }
    }
}
