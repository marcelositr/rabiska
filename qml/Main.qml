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
        anchors.margins: 28
        spacing: 18

        Label {
            text: Qt.formatDate(new Date(), "dddd, d 'de' MMMM")
            font.pixelSize: 14
            opacity: 0.65
        }

        TextField {
            id: captureField
            Layout.fillWidth: true
            placeholderText: qsTr("Escreva e aperte Enter")
            focus: true
            selectByMouse: true
            onAccepted: {
                if (captureController.capture(text))
                    clear()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Label {
                text: qsTr("Hoje")
                font.pixelSize: 20
                font.bold: true
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                text: qsTr("Desfazer")
                enabled: true
                onClicked: captureController.undo()
            }
        }

        ListView {
            id: entryList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: captureController.entries

            delegate: RowLayout {
                required property var modelData
                width: entryList.width
                spacing: 10

                ToolButton {
                    text: modelData.status === 1 ? "X" : modelData.kind === 1 ? "•" : modelData.kind === 2 ? "○" : modelData.kind === 3 ? "–" : " "
                    onClicked: captureController.complete(modelData.id)
                }

                TextField {
                    Layout.fillWidth: true
                    text: modelData.text
                    background: Item {}
                    selectByMouse: true
                    onEditingFinished: {
                        if (text !== modelData.text)
                            captureController.edit(modelData.id, text)
                    }
                    font.strikeout: modelData.status === 1
                    opacity: modelData.status === 1 ? 0.55 : 1.0
                }

                ToolButton {
                    text: "×"
                    onClicked: captureController.discard(modelData.id)
                }
            }
        }

        Label {
            Layout.fillWidth: true
            visible: captureController.error.length > 0
            text: captureController.error
            color: "tomato"
            wrapMode: Text.WordWrap
        }
    }

    Component.onCompleted: captureField.forceActiveFocus()
}
