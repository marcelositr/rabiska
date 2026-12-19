import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: window
    width: 820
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
        anchors.margins: 24
        spacing: 12

        Label {
            text: Qt.formatDate(new Date(), "dddd, d 'de' MMMM")
            font.pixelSize: 13
            opacity: 0.65
        }

        TextField {
            id: captureField
            Layout.fillWidth: true
            placeholderText: qsTr("Escreva e aperte Enter")
            focus: true
            selectByMouse: true
            onAccepted: {
                if (captureController.capture(text)) {
                    clear()
                    captureField.forceActiveFocus()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            ToolButton { text: qsTr("Hoje"); onClicked: captureController.navigate("daily") }
            ToolButton { text: qsTr("Mês"); onClicked: captureController.navigate("monthly") }
            ToolButton { text: qsTr("Futuro"); onClicked: captureController.navigate("future") }
            ToolButton { text: qsTr("Índice"); onClicked: captureController.navigate("index") }
            ToolButton { text: qsTr("Busca"); onClicked: captureController.navigate("search") }
            Item { Layout.fillWidth: true }
            ToolButton { text: qsTr("Importar"); onClicked: importDialog.open() }
            ToolButton { text: qsTr("Exportar"); onClicked: exportDialog.open() }
        }

        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: {
                    if (captureController.view === "daily")
                        return captureController.showingDiscarded ? qsTr("Hoje + descartados") : qsTr("Hoje")
                    if (captureController.view === "monthly")
                        return captureController.monthLabel
                    if (captureController.view === "future")
                        return qsTr("Futuro")
                    if (captureController.view === "index")
                        return qsTr("Índice")
                    if (captureController.view === "search")
                        return qsTr("Busca")
                    return qsTr("Coleção")
                }
                font.pixelSize: 20
                font.bold: true
            }
            ToolButton {
                visible: captureController.view === "monthly"
                text: "‹"
                onClicked: captureController.previousMonth()
            }
            ToolButton {
                visible: captureController.view === "monthly"
                text: "›"
                onClicked: captureController.nextMonth()
            }
            ToolButton {
                visible: captureController.view === "daily"
                text: captureController.showingDiscarded ? qsTr("Ocultar descartados") : qsTr("Ver descartados")
                onClicked: captureController.toggleDiscarded()
            }
            ToolButton {
                text: qsTr("Desfazer")
                onClicked: captureController.undo()
            }
        }

        TextField {
            id: searchField
            Layout.fillWidth: true
            visible: captureController.view === "search"
            placeholderText: qsTr("Buscar no texto e nas coleções")
            text: captureController.searchTerm
            onTextEdited: captureController.setSearchTerm(text)
        }

        RowLayout {
            Layout.fillWidth: true
            visible: captureController.view === "monthly"
            Repeater {
                model: [qsTr("Seg"), qsTr("Ter"), qsTr("Qua"), qsTr("Qui"), qsTr("Sex"), qsTr("Sáb"), qsTr("Dom")]
                delegate: Label {
                    required property string modelData
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData
                    opacity: 0.6
                    font.pixelSize: 11
                }
            }
        }

        GridView {
            id: calendarGrid
            Layout.fillWidth: true
            Layout.preferredHeight: 204
            visible: captureController.view === "monthly"
            interactive: false
            clip: true
            cellWidth: width / 7
            cellHeight: 34
            model: captureController.monthCalendar

            delegate: Rectangle {
                required property var modelData
                width: calendarGrid.cellWidth - 2
                height: calendarGrid.cellHeight - 2
                radius: 4
                color: modelData.today ? "#e8f0fe" : "transparent"
                border.width: modelData.today ? 1 : 0
                border.color: "#8aa7d8"

                Text {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 5
                    text: modelData.day
                    font.pixelSize: 11
                }
                Text {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: 5
                    text: modelData.count > 0 ? "• " + modelData.count : ""
                    font.pixelSize: 10
                    opacity: 0.65
                }
            }
        }

        ListView {
            id: indexList
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: captureController.view === "index"
            clip: true
            spacing: 2
            model: captureController.indexItems

            delegate: RowLayout {
                required property var modelData
                width: indexList.width
                ToolButton {
                    Layout.fillWidth: true
                    text: (modelData.type === "month" ? "▦ " : "#") + modelData.name
                    onClicked: {
                        if (modelData.type === "month")
                            captureController.openMonth(modelData.name)
                        else
                            captureController.openCollection(modelData.name)
                    }
                }
                Label {
                    text: modelData.count
                    opacity: 0.6
                }
            }
        }

        ListView {
            id: entryList
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: captureController.view !== "index"
            clip: true
            spacing: 4
            model: captureController.entries

            delegate: RowLayout {
                required property var modelData
                width: entryList.width
                spacing: 6

                ToolButton {
                    visible: modelData.is_ghost === true
                    Layout.fillWidth: true
                    text: qsTr("↳ Migrado: ") + modelData.text + "  (" + modelData.ghost_location + ")"
                    onClicked: captureController.openEntry(modelData.id)
                }

                Label {
                    visible: captureController.view === "monthly" && modelData.is_ghost !== true
                    text: modelData.active_date || ""
                    font.pixelSize: 11
                    opacity: 0.6
                }

                ToolButton {
                    visible: modelData.is_ghost !== true
                    text: modelData.status === 2 ? "×" : modelData.status === 1 ? "X" : modelData.kind === 1 ? "+" : modelData.kind === 2 ? "=" : modelData.kind === 3 ? "~" : " "
                    enabled: modelData.status !== 2
                    onClicked: captureController.complete(modelData.id)
                }

                Label {
                    visible: modelData.is_ghost !== true && modelData.priority
                    text: "*"
                    font.bold: true
                }

                Label {
                    visible: modelData.is_ghost !== true && modelData.inspiration
                    text: "!"
                    font.bold: true
                }

                Label {
                    visible: modelData.is_ghost !== true && modelData.overdue
                    text: qsTr("Vencida")
                    color: "tomato"
                    font.pixelSize: 11
                }

                TextField {
                    visible: modelData.is_ghost !== true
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
                    visible: modelData.is_ghost !== true && modelData.collection.length > 0
                    text: "#" + modelData.collection
                    opacity: 0.65
                }

                Label {
                    visible: modelData.is_ghost !== true && (modelData.scheduled_date.length > 0 || modelData.scheduled_month.length > 0)
                    text: ">" + (modelData.scheduled_date || modelData.scheduled_month)
                    opacity: 0.65
                }

                ToolButton {
                    visible: modelData.is_ghost !== true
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
                    visible: modelData.is_ghost !== true && modelData.status !== 2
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
