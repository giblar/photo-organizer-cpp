import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    visible: true
    width: 1200
    height: 800
    title: "FaceOrganizer"

    Rectangle {
        anchors.fill: parent
        color: "#1e1e2e"

        Text {
            anchors.centerIn: parent
            text: "FaceOrganizer — setup OK"
            color: "#cdd6f4"
            font.pixelSize: 24
        }
    }
}