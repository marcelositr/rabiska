import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: window
    width: 760
    height: 900
    visible: true
    title: qsTr("Rabiska")

    FileDialog {
        id: exportDialog
        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("Markdown (*.md)")]
        defaultSuffix: "md"
        onAccepted: captureController.exportMarkdown(selectedFile.toString())
    }

    FileDialog {
        id: importDialog
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Markdown (*.md)")]
        onAccepted: captureController.importMarkdown(selectedFile.toString())
    }

    Dialog {
        id: scheduleDialog
        modal: true
        title: qsTr("Agendar ou migrar")
        standardButtons: Dialog.Ok | Dialog.Cancel
        property string entryId: ""
        contentItem: TextField {
            id: scheduleField
            placeholderText: qsTr("YYYY-MM ou YYYY-MM-DD")
            selectByMouse: true
        }
        onAccepted: captureController.schedule(entryId, scheduleField.text.trim())
        onOpened: scheduleField.forceActiveFocus()
    }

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
                text: captureController.showingDiscarded ? qsTr("Hoje + descartados") : qsTr("Hoje")
                font.pixelSize: 20
                font.bold: true
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                text: qsTr("Importar")
                onClicked: importDialog.open()
            }
            ToolButton {
                text: qsTr("Exportar")
                onClicked: exportDialog.open()
            }
            ToolButton {
                text: captureController.showingDiscarded ? qsTr("Ocultar descartados") : qsTr("Ver descartados")
                onClicked: captureController.toggleDiscarded()
            }
            ToolButton {
                text: qsTr("Desfazer")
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
                spacing: 6

                ToolButton {
                    text: modelData.status === 2 ? "×" : modelData.status === 1 ? "X" : modelData.kind === 1 ? "•" : modelData.kind === 2 ? "○" : modelData.kind === 3 ? "–" : " "
                    enabled: modelData.status !== 2
                    onClicked: captureController.complete(modelData.id)
                }

                Label {
                    visible: modelData.priority
                    text: "*"
                    font.bold: true
                }

                Label {
                    visible: modelData.inspiration
                    text: "!"
                    font.bold: true
                }

                Label {
                    visible: modelData.status === 2
                    text: qsTr("Descartado · %1").arg(modelData.created_local_date)
                    opacity: 0.6
                    font.pixelSize: 11
                }

                Label {
                    visible: modelData.overdue
                    text: qsTr("Vencida")
                    color: "tomato"
                    font.pixelSize: 11
                }

                TextField {
                    Layout.fillWidth: true
                    text: modelData.text
                    background: Item {}
                    selectByMouse: true
                    readOnly: modelData.status === 2
                    onEditingFinished: {
                        if (text !== modelData.text)
                            captureController.edit(modelData.id, text)
                    }
                    font.strikeout: modelData.status === 1
                    opacity: modelData.status === 1 || modelData.status === 2 ? 0.55 : 1.0
                }

                Label {
                    visible: modelData.collection.length > 0
                    text: "#" + modelData.collection
                    opacity: 0.65
                }

                Label {
                    visible: modelData.scheduled_date.length > 0 || modelData.scheduled_month.length > 0
                    text: ">" + (modelData.scheduled_date || modelData.scheduled_month)
                    opacity: 0.65
                }

                ToolButton {
                    text: ">"
                    enabled: modelData.status !== 2
                    onClicked: {
                        scheduleDialog.entryId = modelData.id
                        scheduleField.text = modelData.scheduled_date || modelData.scheduled_month || ""
                        scheduleDialog.open()
                    }
                }

                ToolButton {
                    text: "×"
                    visible: modelData.status !== 2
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
