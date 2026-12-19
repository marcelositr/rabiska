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
    color: theme.paper

    Theme { id: theme }

    palette.window: theme.paper
    palette.windowText: theme.ink
    palette.base: theme.surface
    palette.alternateBase: theme.subtleSurface
    palette.text: theme.ink
    palette.button: theme.surface
    palette.buttonText: theme.ink
    palette.highlight: theme.pen
    palette.highlightedText: theme.paper
    palette.placeholderText: theme.secondaryInk

    component NavButton: ToolButton {
        id: navButton
        property string destination
        checkable: true
        checked: captureController.view === destination
        onClicked: captureController.navigate(destination)
        font.pixelSize: 14
        font.weight: checked ? Font.DemiBold : Font.Normal
        contentItem: Text {
            text: parent.text
            color: parent.checked ? theme.pen : theme.secondaryInk
            font: parent.font
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Item {
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: navButton.checked ? 2 : 0
                color: theme.pen
            }
        }
    }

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
        background: Rectangle {
            color: theme.surface
            border.color: theme.rule
            radius: 3
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 12

        Label {
            text: Qt.formatDate(new Date(), "dddd, d 'de' MMMM")
            color: theme.secondaryInk
            font.pixelSize: 13
        }

        TextField {
            id: captureField
            Layout.fillWidth: true
            Layout.preferredHeight: 58
            placeholderText: qsTr("Escreva e aperte Enter")
            focus: true
            selectByMouse: true
            color: theme.ink
            font.pixelSize: 21
            background: Item {
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: captureField.activeFocus ? 2 : 1
                    color: captureField.activeFocus ? theme.pen : theme.rule
                }
            }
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

            NavButton { text: qsTr("Hoje"); destination: "daily" }
            NavButton { text: qsTr("Mês"); destination: "monthly" }
            NavButton { text: qsTr("Futuro"); destination: "future" }
            NavButton { text: qsTr("Índice"); destination: "index" }
            NavButton { text: qsTr("Busca"); destination: "search" }
            Item { Layout.fillWidth: true }
            ToolButton {
                text: qsTr("Importar")
                onClicked: importDialog.open()
                font.pixelSize: 12
                palette.buttonText: theme.secondaryInk
            }
            ToolButton {
                text: qsTr("Exportar")
                onClicked: exportDialog.open()
                font.pixelSize: 12
                palette.buttonText: theme.secondaryInk
            }
            ToolButton {
                text: theme.dark ? qsTr("Claro") : qsTr("Escuro")
                onClicked: themeSettings.mode = theme.dark ? "light" : "dark"
                font.pixelSize: 12
                palette.buttonText: theme.pen
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                color: theme.ink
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
                palette.buttonText: theme.secondaryInk
            }
            ToolButton {
                visible: captureController.view === "monthly"
                text: "›"
                onClicked: captureController.nextMonth()
                palette.buttonText: theme.secondaryInk
            }
            ToolButton {
                visible: captureController.view === "daily"
                text: captureController.showingDiscarded ? qsTr("Ocultar descartados") : qsTr("Ver descartados")
                onClicked: captureController.toggleDiscarded()
                palette.buttonText: theme.secondaryInk
            }
            ToolButton {
                text: qsTr("Desfazer")
                onClicked: captureController.undo()
                palette.buttonText: theme.secondaryInk
            }
        }

        TextField {
            id: searchField
            Layout.fillWidth: true
            visible: captureController.view === "search"
            placeholderText: qsTr("Buscar no texto e nas coleções")
            text: captureController.searchTerm
            color: theme.ink
            onTextEdited: captureController.setSearchTerm(text)
            background: Rectangle {
                color: "transparent"
                border.color: searchField.activeFocus ? theme.pen : theme.rule
                radius: 2
            }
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
                    color: theme.secondaryInk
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

            delegate: Item {
                required property var modelData
                width: calendarGrid.cellWidth
                height: calendarGrid.cellHeight

                Rectangle {
                    anchors.centerIn: parent
                    width: 27
                    height: 27
                    radius: 14
                    color: "transparent"
                    border.width: modelData.today ? 1.5 : 0
                    border.color: theme.pen
                }
                Text {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 5
                    text: modelData.day
                    color: modelData.today ? theme.pen : theme.ink
                    font.pixelSize: 11
                    font.weight: modelData.today ? Font.DemiBold : Font.Normal
                }
                Text {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: 5
                    text: modelData.count > 0 ? String(modelData.count) : ""
                    color: theme.secondaryInk
                    font.pixelSize: 10
                }
            }
        }

        ListView {
            id: indexList
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: captureController.view === "index"
            clip: true
            spacing: 0
            model: captureController.indexItems

            delegate: Item {
                required property var modelData
                width: indexList.width
                height: 40
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 1
                    color: theme.rule
                }
                RowLayout {
                    anchors.fill: parent
                    ToolButton {
                        Layout.fillWidth: true
                        text: (modelData.type === "month" ? "▦ " : "#") + modelData.name
                        onClicked: {
                            if (modelData.type === "month")
                                captureController.openMonth(modelData.name)
                            else
                                captureController.openCollection(modelData.name)
                        }
                        palette.buttonText: theme.ink
                        background: Item {}
                        contentItem: Text {
                            text: parent.text
                            color: theme.ink
                            font: parent.font
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                    Label {
                        text: modelData.count
                        color: theme.secondaryInk
                        font.family: "monospace"
                        font.pixelSize: 11
                    }
                }
            }
        }

        ListView {
            id: entryList
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: captureController.view !== "index"
            clip: true
            spacing: 0
            model: captureController.entries

            delegate: Item {
                required property var modelData
                width: entryList.width
                height: modelData.is_ghost === true ? 42 : 44

                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 1
                    color: theme.rule
                }

                RowLayout {
                    anchors.fill: parent
                    spacing: 7

                    ToolButton {
                        visible: modelData.is_ghost === true
                        Layout.fillWidth: true
                        text: qsTr("↳ Migrado: ") + modelData.text + "  (" + modelData.ghost_location + ")"
                        onClicked: captureController.openEntry(modelData.id)
                        palette.buttonText: theme.secondaryInk
                        background: Item {}
                    }

                    Label {
                        visible: modelData.is_ghost !== true && captureController.view === "monthly"
                        text: modelData.active_date || ""
                        color: theme.secondaryInk
                        font.family: "monospace"
                        font.pixelSize: 10
                    }

                    ToolButton {
                        visible: modelData.is_ghost !== true
                        text: modelData.status === 2 ? "×" : modelData.status === 1 ? "X" : modelData.kind === 1 ? "+" : modelData.kind === 2 ? "=" : modelData.kind === 3 ? "~" : " "
                        enabled: modelData.status !== 2
                        onClicked: captureController.complete(modelData.id)
                        palette.buttonText: modelData.status === 1 ? theme.secondaryInk : theme.pen
                        font.family: "monospace"
                        font.pixelSize: 13
                        background: Item {}
                    }

                    Label {
                        visible: modelData.is_ghost !== true && modelData.priority
                        text: "*"
                        color: theme.pen
                        font.family: "monospace"
                        font.bold: true
                    }

                    Label {
                        visible: modelData.is_ghost !== true && modelData.inspiration
                        text: "!"
                        color: theme.pen
                        font.family: "monospace"
                        font.bold: true
                    }

                    Label {
                        visible: modelData.is_ghost !== true && modelData.overdue
                        text: qsTr("Vencida")
                        color: theme.error
                        font.pixelSize: 11
                    }

                    TextField {
                        visible: modelData.is_ghost !== true
                        Layout.fillWidth: true
                        text: modelData.text
                        color: theme.ink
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
                        color: theme.secondaryInk
                        font.family: "monospace"
                        font.pixelSize: 10
                    }

                    Label {
                        visible: modelData.is_ghost !== true && (modelData.scheduled_date.length > 0 || modelData.scheduled_month.length > 0)
                        text: ">" + (modelData.scheduled_date || modelData.scheduled_month)
                        color: theme.secondaryInk
                        font.family: "monospace"
                        font.pixelSize: 10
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
                        palette.buttonText: theme.secondaryInk
                        background: Item {}
                    }

                    ToolButton {
                        text: "×"
                        visible: modelData.is_ghost !== true && modelData.status !== 2
                        onClicked: captureController.discard(modelData.id)
                        palette.buttonText: theme.secondaryInk
                        background: Item {}
                    }
                }
            }
        }

        Label {
            Layout.fillWidth: true
            visible: captureController.error.length > 0
            text: captureController.error
            color: theme.error
            wrapMode: Text.WordWrap
        }
    }

    Component.onCompleted: captureField.forceActiveFocus()
}
