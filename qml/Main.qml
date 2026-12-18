import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window

    width: 760
    height: 900
    visible: true
    title: qsTr("Rabiska")

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16

        Label {
            text: qsTr("Rabiska")
            font.pixelSize: 28
            font.bold: true
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("Uma folha eterna de digitação. Escreva na próxima linha.")
            wrapMode: Text.WordWrap
            opacity: 0.72
        }

        TextField {
            id: captureField

            Layout.fillWidth: true
            placeholderText: qsTr("Escreva e aperte Enter")
            focus: true

            onAccepted: {
                // A persistência do Entry entra na Fatia 1.
                clear()
            }
        }

        Item {
            Layout.fillHeight: true
        }
    }

    Component.onCompleted: captureField.forceActiveFocus()
}
