// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: window
    objectName: "rabiskaWindow"
    width: 1040
    height: 760
    minimumWidth: 760
    minimumHeight: 560
    visible: true
    title: qsTr("Rabiska")
    color: theme.paper

    Theme { id: theme }

    component FocusOverlay: Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: theme.pen
        border.width: parent && parent.activeFocus ? 2 : 0
        radius: 2
        z: 1000
    }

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

    component SidebarButton: ToolButton {
        id: sidebarButton
        objectName: "sidebar-" + destination
        property string destination
        checkable: true
        checked: captureController.view === destination
        Layout.fillWidth: true
        Layout.preferredHeight: theme.sidebarItemHeight
        leftPadding: theme.sidebarInset
        rightPadding: theme.space2
        onClicked: captureController.navigate(destination)
        background: Item {
            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: sidebarButton.checked ? 3 : 0
                color: theme.pen
            }
        }
        contentItem: RowLayout {
            spacing: theme.space2
            Label {
                text: sidebarButton.text
                Layout.fillWidth: true
                color: sidebarButton.checked ? theme.pen : theme.secondaryInk
                font.pixelSize: theme.bodySize
                font.weight: sidebarButton.checked ? Font.DemiBold : Font.Normal
            }
        }


            FocusOverlay {}
        }

    property var indexRows: []
    property var activeEntryEditor: null
    property int renderedIndexSectionCount: 0

    Shortcut {
        sequence: "Ctrl+L"
        context: Qt.WindowShortcut
        enabled: !scheduleDialog.visible && !exportDialog.visible && !importDialog.visible
        onActivated: {
            if (captureController.view === "search") {
                captureController.navigate("daily")
                Qt.callLater(function() { captureField.forceActiveFocus() })
            } else {
                captureField.forceActiveFocus()
            }
        }
    }

    Shortcut {
        sequence: "Ctrl+F"
        context: Qt.WindowShortcut
        enabled: !scheduleDialog.visible && !exportDialog.visible && !importDialog.visible
        onActivated: {
            captureController.navigate("search")
            Qt.callLater(function() { searchField.forceActiveFocus() })
        }
    }

    function refreshIndexRows() {
        if (captureController.view !== "index")
            return
        indexRows = collectionFavorites.indexRows(captureController.indexItems)
    }


    Connections {
        target: captureController
        function onViewChanged() {
            window.refreshIndexRows()
            if (captureController.view === "search")
                Qt.callLater(function() { searchField.forceActiveFocus() })
        }
        function onIndexItemsChanged() { window.refreshIndexRows() }
    }

    Connections {
        target: collectionFavorites
        function onFavoritesChanged() { window.refreshIndexRows() }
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
        objectName: "scheduleDialog"
        modal: true
        width: 420
        padding: theme.space4
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.NoButton
        property string entryId: ""
        property string validationMessage: ""
        property bool hasExistingSchedule: false

        header: Label {
            leftPadding: theme.space2
            rightPadding: theme.space2
            topPadding: theme.space2
            text: qsTr("Agendar ou migrar")
            color: theme.ink
            font.pixelSize: theme.titleSize
            font.weight: Font.DemiBold
        }

        contentItem: ColumnLayout {
            spacing: theme.space2

            TextField {
                id: scheduleField
                objectName: "scheduleField"
                Layout.fillWidth: true
                Layout.preferredHeight: theme.captureHeight
                placeholderText: qsTr("2027-02 ou 2027-02-14")
                selectByMouse: true
                color: theme.ink
                font.family: "monospace"
                font.pixelSize: theme.bodySize
                background: Rectangle {
                    color: theme.paper
                    border.color: scheduleField.activeFocus ? theme.pen : theme.rule
                    border.width: scheduleField.activeFocus ? 2 : 1
                    radius: 2
                }
                onAccepted: scheduleDialogButton.clicked()
                onTextEdited: scheduleDialog.validationMessage = ""
                Keys.onEscapePressed: scheduleDialog.reject()
            }

            Label {
                Layout.fillWidth: true
                visible: scheduleDialog.validationMessage.length > 0
                text: scheduleDialog.validationMessage
                color: theme.error
                font.pixelSize: theme.utilitySize
                wrapMode: Text.WordWrap
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Use ano-mês ou uma data completa.")
                color: theme.secondaryInk
                font.pixelSize: theme.utilitySize
                wrapMode: Text.WordWrap
            }
        }

        footer: RowLayout {
            spacing: theme.space2

            Item { Layout.fillWidth: true }

            Button {
                visible: scheduleDialog.hasExistingSchedule
                text: qsTr("Remover agendamento")
                Layout.preferredHeight: theme.sidebarItemHeight
                onClicked: {
                    if (captureController.removeSchedule(scheduleDialog.entryId))
                        scheduleDialog.close()
                    else
                        scheduleDialog.validationMessage = captureController.error
                }
                background: Rectangle {
                    color: theme.surface
                    border.color: scheduleRemoveButton.activeFocus ? theme.pen : theme.rule
                    border.width: scheduleRemoveButton.activeFocus ? 2 : 1
                    radius: 2
                }
                contentItem: Text {
                    text: parent.text
                    color: theme.secondaryInk
                    font.pixelSize: theme.utilitySize
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                id: scheduleRemoveButton

            FocusOverlay {}
        }

            Button {
                text: qsTr("Cancelar")
                Layout.preferredHeight: theme.sidebarItemHeight
                onClicked: scheduleDialog.reject()
                background: Rectangle {
                    color: theme.surface
                    border.color: scheduleCancelButton.activeFocus ? theme.pen : theme.rule
                    border.width: scheduleCancelButton.activeFocus ? 2 : 1
                    radius: 2
                }
                id: scheduleCancelButton
                contentItem: Text {
                    text: parent.text
                    color: theme.ink
                    font.pixelSize: theme.bodySize
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

            FocusOverlay {}
        }

            Button {
                id: scheduleDialogButton
                text: qsTr("Agendar/migrar")
                highlighted: true
                Layout.preferredHeight: theme.sidebarItemHeight
                onClicked: {
                    if (captureController.schedule(scheduleDialog.entryId, scheduleField.text.trim())) {
                        scheduleDialog.validationMessage = ""
                        scheduleDialog.close()
                    } else {
                        scheduleDialog.validationMessage = captureController.error
                        scheduleField.forceActiveFocus()
                    }
                }
                background: Rectangle {
                    color: scheduleDialogButton.highlighted ? theme.pen : theme.surface
                    border.color: scheduleDialogButton.activeFocus ? theme.pen : theme.rule
                    border.width: scheduleDialogButton.activeFocus ? 2 : 1
                    radius: 2
                }
                contentItem: Text {
                    text: parent.text
                    color: theme.paper
                    font.pixelSize: theme.bodySize
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

            FocusOverlay {}
        }
        }

        onOpened: {
            validationMessage = ""
            scheduleField.forceActiveFocus()
        }
        onClosed: captureController.dismissError()
        background: Rectangle {
            color: theme.surface
            border.color: theme.rule
            radius: 3
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: theme.space6
        spacing: 0

        Rectangle {
            Layout.preferredWidth: theme.sidebarWidth
            Layout.fillHeight: true
            color: theme.sidebarSurface

            ColumnLayout {
                anchors.fill: parent
                anchors.topMargin: theme.space4
                anchors.bottomMargin: theme.space3
                spacing: 0

                Column {
                    Layout.fillWidth: true
                    Layout.leftMargin: theme.sidebarInset
                    Layout.bottomMargin: theme.space8
                    spacing: theme.space2
                    Label {
                        text: qsTr("Rabiska")
                        color: theme.ink
                        font.pixelSize: theme.bodySize
                        font.weight: Font.Medium
                    }
                    Rectangle {
                        width: 28
                        height: 2
                        color: theme.pen
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: theme.sidebarGap
                    SidebarButton { text: qsTr("Hoje"); destination: "daily"
}
                    SidebarButton { text: qsTr("Mês"); destination: "monthly"
}
                    SidebarButton { text: qsTr("Futuro"); destination: "future"
}
                    SidebarButton { text: qsTr("Índice"); destination: "index"
}
                    SidebarButton { text: qsTr("Busca"); destination: "search"
}
                }

                Item { Layout.fillHeight: true }

                ToolButton {
                    Layout.fillWidth: true
                    Layout.leftMargin: theme.space2
                    text: theme.dark ? qsTr("Claro") : qsTr("Escuro")
                    onClicked: themeSettings.mode = theme.dark ? "light" : "dark"
                    font.pixelSize: theme.utilitySize
                    palette.buttonText: theme.secondaryInk
                    background: Item {}
                    contentItem: Label {
                        text: parent.text
                        color: theme.secondaryInk
                        font: parent.font
                        leftPadding: 10
                    }


            FocusOverlay {}
        }
                ToolButton {
                    Layout.fillWidth: true
                    Layout.leftMargin: theme.space2
                    text: qsTr("Importar")
                    onClicked: importDialog.open()
                    font.pixelSize: theme.utilitySize
                    palette.buttonText: theme.secondaryInk
                    background: Item {}
                    contentItem: Label {
                        text: parent.text
                        color: theme.secondaryInk
                        font: parent.font
                        leftPadding: 10
                    }


            FocusOverlay {}
        }
                ToolButton {
                    Layout.fillWidth: true
                    Layout.leftMargin: theme.space2
                    text: qsTr("Exportar")
                    onClicked: exportDialog.open()
                    font.pixelSize: theme.utilitySize
                    palette.buttonText: theme.secondaryInk
                    background: Item {}
                    contentItem: Label {
                        text: parent.text
                        color: theme.secondaryInk
                        font: parent.font
                        leftPadding: 10
                    }


            FocusOverlay {}
        }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: theme.space2
                    height: 1
                    color: theme.rule
                }
                ToolButton {
                    Layout.fillWidth: true
                    Layout.leftMargin: theme.space2
                    text: qsTr("Desfazer")
                    onClicked: captureController.undo()
                    font.pixelSize: theme.utilitySize
                    palette.buttonText: theme.secondaryInk
                    background: Item {}
                    contentItem: Label {
                        text: parent.text
                        color: theme.secondaryInk
                        font: parent.font
                        leftPadding: 10
                    }


            FocusOverlay {}
        }
                Label {
                    Layout.fillWidth: true
                    Layout.leftMargin: theme.space2
                    text: qsTr("Ctrl+L captura · Ctrl+F busca · Ctrl+Z desfaz registro")
                    color: theme.secondaryInk
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }
                ToolButton {
                    Layout.fillWidth: true
                    Layout.leftMargin: theme.space2
                    visible: captureController.view === "daily"
                    text: captureController.showingDiscarded ? qsTr("Ocultar descartados") : qsTr("Ver descartados")
                    onClicked: captureController.toggleDiscarded()
                    font.pixelSize: theme.utilitySize
                    palette.buttonText: theme.secondaryInk
                    background: Item {}
                    contentItem: Label {
                        text: parent.text
                        color: theme.secondaryInk
                        font: parent.font
                        leftPadding: 10
                    }


            FocusOverlay {}
        }
            }
        }

        Rectangle {
            Layout.fillHeight: true
            width: 1
            color: theme.rule
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: theme.paper

            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: theme.pageLeftInset
                anchors.rightMargin: theme.pageRightInset
                anchors.topMargin: theme.pageTopInset
                anchors.bottomMargin: theme.pageBottomInset
                spacing: theme.pageSectionGap

                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: theme.space1
                    Label {
                        Layout.fillWidth: true
                        color: theme.ink
                        text: {
                            if (captureController.view === "daily")
                                return captureController.todayLabel
                            if (captureController.view === "monthly")
                                return captureController.monthLabel
                            if (captureController.view === "future")
                                return qsTr("Futuro")
                            if (captureController.view === "index")
                                return qsTr("Índice")
                            if (captureController.view === "search")
                                return qsTr("Busca")
                            const items = captureController.entries
                            return items.length > 0 ? "#" + items[0].collection : qsTr("Coleção")
                        }
                        font.pixelSize: theme.titleSize
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                        maximumLineCount: 1
                    }
                    ToolButton {
                        visible: captureController.view === "monthly"
                        text: "‹"
                        onClicked: captureController.previousMonth()
                        palette.buttonText: theme.secondaryInk
                        font.pixelSize: theme.captureSize
                        background: Item {}


            FocusOverlay {}
        }
                    ToolButton {
                        visible: captureController.view === "monthly"
                        text: "›"
                        onClicked: captureController.nextMonth()
                        palette.buttonText: theme.secondaryInk
                        font.pixelSize: theme.captureSize
                        background: Item {}


            FocusOverlay {}
        }
                }

                TextField {
                    id: searchField
                    objectName: "searchField"
                    Layout.fillWidth: true
                    visible: captureController.view === "search"
                    Layout.preferredHeight: theme.captureHeight
                    font.pixelSize: theme.bodySize
                    placeholderText: qsTr("Buscar no texto e nas coleções")
                    text: captureController.searchTerm
                    color: theme.ink
                    onTextEdited: captureController.setSearchTerm(text)
                    background: Item {
                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: searchField.activeFocus ? 2 : 1
                            color: searchField.activeFocus ? theme.pen : theme.rule
                        }
                    }
                }

                RowLayout {
                    id: captureRow
                    objectName: "captureRow"
                    Layout.fillWidth: true
                    visible: captureController.view !== "search"
                    spacing: 0
                    Label {
                        text: "›"
                        color: theme.secondaryInk
                        font.family: "monospace"
                        font.pixelSize: theme.captureSize
                        Layout.preferredWidth: theme.dailyMarkerColumn
                        horizontalAlignment: Text.AlignRight
                    }
                    TextField {
                        id: captureField
                        objectName: "captureField"
                        Layout.fillWidth: true
                        Layout.preferredHeight: theme.captureHeight
                        placeholderText: qsTr("Escreva e aperte Enter")
                        focus: true
                        selectByMouse: true
                        color: theme.ink
                        font.pixelSize: theme.captureSize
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
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: captureController.view === "monthly"
                    spacing: 0
                    Repeater {
                        model: [qsTr("Seg"), qsTr("Ter"), qsTr("Qua"), qsTr("Qui"), qsTr("Sex"), qsTr("Sáb"), qsTr("Dom")]
                        delegate: Label {
                            required property string modelData
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData
                            color: theme.secondaryInk
                            font.pixelSize: theme.calendarSize
                        }
                    }
                }

                GridView {
                    id: calendarGrid
                    Layout.fillWidth: true
                    Layout.preferredHeight: theme.calendarHeight
                    visible: captureController.view === "monthly"
                    interactive: false
                    reuseItems: true
                    clip: true
                    cellWidth: width / 7
                    cellHeight: theme.calendarCellHeight
                    model: captureController.monthCalendar
                    delegate: Item {
                        required property var modelData
                        width: calendarGrid.cellWidth
                        height: calendarGrid.cellHeight
                        Rectangle {
                            anchors.centerIn: parent
                            width: theme.calendarDayDiameter
                            height: theme.calendarDayDiameter
                            radius: 14
                            color: "transparent"
                            border.width: modelData.today ? 1.5 : 0
                            border.color: theme.pen
                        }
                        Text {
                            anchors.centerIn: parent
                            text: modelData.day
                            color: modelData.today ? theme.pen : theme.ink
                            font.pixelSize: theme.calendarSize
                            font.weight: modelData.today ? Font.DemiBold : Font.Normal
                        }
                        Text {
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            anchors.margins: theme.space1
                            text: modelData.count > 0 ? String(modelData.count) : ""
                            color: theme.secondaryInk
                            font.pixelSize: theme.metadataSize
                        }
                    }
                }

                ListView {
                    id: indexList
                    objectName: "indexList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: captureController.view === "index"
                    reuseItems: true
                    clip: true
                    spacing: 0
                    model: window.indexRows

                    delegate: Item {
                        required property var modelData
                        objectName: modelData.type === "section" ? "indexSectionDelegate" : "indexEntryDelegate"
                        Component.onCompleted: {
                            if (modelData.type === "section")
                                window.renderedIndexSectionCount += 1
                        }
                        Component.onDestruction: {
                            if (modelData.type === "section")
                                window.renderedIndexSectionCount -= 1
                        }
                        width: indexList.width
                        height: modelData.type === "section" ? 28 : theme.indexRowHeight

                        Label {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            objectName: modelData.type === "section" ? "indexSectionLabel" : ""
                            visible: modelData.type === "section"
                            text: modelData.title || ""
                            elide: Text.ElideRight
                            maximumLineCount: 1
                            color: theme.secondaryInk
                            font.pixelSize: theme.utilitySize
                            font.weight: Font.DemiBold
                        }

                        Rectangle {
                            anchors.bottom: parent.bottom
                            width: parent.width
                            height: 1
                            color: theme.rule
                            visible: modelData.type !== "section"
                        }

                        RowLayout {
                            objectName: modelData.type === "section" ? "" : "indexEntryRowLayout"
                            anchors.fill: parent
                            visible: modelData.type !== "section"
                            spacing: theme.space1

                            ToolButton {
                                objectName: "indexNameButton"
                                Layout.fillWidth: true
                                text: modelData.type === "month"
                                      ? "▦ " + String(modelData.name || "")
                                      : modelData.type === "collection"
                                        ? "#" + String(modelData.name || "") : ""
                                onClicked: {
                                    if (modelData.type === "month")
                                        captureController.openMonth(String(modelData.name || ""))
                                    else if (modelData.type === "collection")
                                        captureController.openCollection(String(modelData.name || ""))
                                }
                                palette.buttonText: theme.ink
                                background: Item {}
                                contentItem: Text {
                                    text: parent.text
                                    color: theme.ink
                                    font: parent.font
                                    elide: Text.ElideRight
                                    maximumLineCount: 1
                                    verticalAlignment: Text.AlignVCenter
                                }


            FocusOverlay {}
        }

                            Label {
                                objectName: modelData.type === "section" ? "" : "indexCountLabel"
                                Layout.preferredWidth: 48
                                Layout.minimumWidth: 48
                                Layout.maximumWidth: 48
                                text: String(modelData.count || "")
                                color: theme.secondaryInk
                                font.family: "monospace"
                                font.pixelSize: theme.metadataSize
                                horizontalAlignment: Text.AlignRight
                            }

                            Item {
                                objectName: modelData.type === "section" ? "" : "indexFavoriteSlot"
                                Layout.preferredWidth: 28
                                Layout.minimumWidth: 28
                                Layout.maximumWidth: 28
                                Layout.preferredHeight: theme.indexRowHeight

                                ToolButton {
                                    objectName: "indexFavoriteButton"
                                    anchors.fill: parent
                                    visible: modelData.type === "collection"
                                    enabled: modelData.type === "collection" && String(modelData.name || "").length > 0
                                    text: collectionFavorites.isFavorite(String(modelData.name || "")) ? "★" : "☆"
                                    palette.buttonText: text === "★" ? theme.pen : theme.secondaryInk
                                    font.pixelSize: theme.bodySize
                                    background: Item {}
                                    contentItem: Text {
                                        text: parent.text
                                        color: parent.palette.buttonText
                                        font: parent.font
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                    onClicked: {
                                        if (modelData.type === "collection" && String(modelData.name || "").length > 0)
                                            collectionFavorites.toggleFavorite(String(modelData.name))
                                    }
                                    FocusOverlay {}
                                }
                            }
                        }
                    }
                }

                ListView {
                    id: entryList
                    objectName: "entryList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: captureController.view !== "index"
                    reuseItems: true
                    clip: true
                    spacing: 0
                    model: captureController.entries

                    delegate: Item {
                        id: entryRow
                        required property var modelData
                        property alias editor: rowEditor
                        Component.onCompleted: {
                            if (modelData.is_ghost !== true)
                                window.activeEntryEditor = rowEditor
                        }
                        onModelDataChanged: {
                            if (modelData.is_ghost !== true)
                                window.activeEntryEditor = rowEditor
                            else if (window.activeEntryEditor === rowEditor)
                                window.activeEntryEditor = null
                        }
                        onVisibleChanged: {
                            if (visible && modelData.is_ghost !== true)
                                window.activeEntryEditor = rowEditor
                            else if (!visible && window.activeEntryEditor === rowEditor)
                                window.activeEntryEditor = null
                        }
                        width: entryList.width
                        height: modelData.is_ghost === true ? theme.ghostLineHeight : Math.max(theme.lineHeight, rowEditor.contentHeight + 8)

                        HoverHandler { id: rowHover }

                        Rectangle {
                            x: captureController.view === "monthly" ? theme.monthlyDateColumn : theme.dailyMarkerColumn
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            width: 1
                            color: theme.rule
                        }
                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 1
                            color: theme.rule
                        }

                        ToolButton {
                            anchors.fill: parent
                            visible: modelData.is_ghost === true
                            text: qsTr("↳ Migrado: ") + modelData.text + "  (" + modelData.ghost_location + ")"
                            onClicked: captureController.openEntry(modelData.id)
                            palette.buttonText: theme.secondaryInk
                            font.pixelSize: theme.utilitySize
                            background: Item {}
                            contentItem: Label {
                                text: parent.text
                                color: theme.secondaryInk
                                font: parent.font
                                leftPadding: 12
                                verticalAlignment: Text.AlignVCenter
                            }


            FocusOverlay {}
        }

                        RowLayout {
                            anchors.fill: parent
                            spacing: theme.markerTextGap
                            visible: modelData.is_ghost !== true

                            ToolButton {
                                id: markerAction
                                Layout.preferredWidth: captureController.view === "monthly" ? theme.monthlyDateColumn - theme.space1 : theme.markerWidth
                                text: captureController.view === "monthly"
                                      ? (modelData.active_date || "") + "\n" + (modelData.status === 2 ? "×" : modelData.status === 1 ? "X" : modelData.kind === 1 ? "+" : modelData.kind === 2 ? "=" : modelData.kind === 3 ? "~" : " ")
                                      : (modelData.status === 2 ? "×" : modelData.status === 1 ? "X" : modelData.kind === 1 ? "+" : modelData.kind === 2 ? "=" : modelData.kind === 3 ? "~" : " ")
                                enabled: modelData.status !== 2
                                onClicked: captureController.complete(modelData.id)
                                palette.buttonText: modelData.status === 1 ? theme.secondaryInk : theme.pen
                                font.family: "monospace"
                                font.pixelSize: theme.bodySize
                                background: Item {}
                                contentItem: Text {
                                    text: parent.text
                                    color: parent.palette.buttonText
                                    font: parent.font
                                    horizontalAlignment: Text.AlignRight
                                    verticalAlignment: Text.AlignVCenter
                                }


            FocusOverlay {}
        }

                            Label {
                                visible: modelData.priority
                                text: "*"
                                color: theme.pen
                                font.family: "monospace"
                                font.bold: true
                            }
                            Label {
                                visible: modelData.inspiration
                                text: "!"
                                color: theme.pen
                                font.family: "monospace"
                                font.bold: true
                            }
                            Label {
                                visible: modelData.overdue
                                text: qsTr("Vencida")
                                color: theme.error
                                font.pixelSize: theme.calendarSize
                            }

                            TextArea {
                                id: rowEditor
                                objectName: "rowEditor"
                                Component.onCompleted: {
                                    if (modelData.is_ghost !== true)
                                        window.activeEntryEditor = rowEditor
                                }
                                onVisibleChanged: {
                                    if (visible)
                                        window.activeEntryEditor = rowEditor
                                    else if (window.activeEntryEditor === rowEditor)
                                        window.activeEntryEditor = null
                                }
                                Layout.fillWidth: true
                                Layout.minimumHeight: theme.lineHeight - 8
                                Layout.preferredHeight: Math.max(theme.lineHeight - 8, contentHeight + topPadding + bottomPadding)
                                text: modelData.text
                                color: theme.ink
                                wrapMode: TextEdit.Wrap
                                background: Item {
                                    Rectangle {
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.bottom: parent.bottom
                                        height: rowEditor.activeFocus ? 2 : 1
                                        color: rowEditor.activeFocus ? theme.pen : theme.rule
                                    }
                                }
                                selectByMouse: true
                                readOnly: modelData.status === 2
                                KeyNavigation.priority: KeyNavigation.BeforeItem
                                KeyNavigation.tab: scheduleAction
                                KeyNavigation.backtab: markerAction
                                onEditingFinished: {
                                    if (text !== modelData.text)
                                        captureController.edit(modelData.id, text)
                                }
                                font.strikeout: modelData.status === 1
                                opacity: modelData.status === 1 || modelData.status === 2 ? 0.55 : 1.0
                            }

                            Label {
                                Layout.maximumWidth: 116
                                visible: modelData.collection.length > 0
                                text: "#" + modelData.collection
                                color: theme.secondaryInk
                                font.family: "monospace"
                                font.pixelSize: theme.metadataSize
                                elide: Text.ElideRight
                            }
                            Label {
                                Layout.maximumWidth: 132
                                visible: modelData.scheduled_date.length > 0 || modelData.scheduled_month.length > 0
                                text: ">" + (modelData.scheduled_date || modelData.scheduled_month)
                                color: theme.secondaryInk
                                font.family: "monospace"
                                font.pixelSize: theme.metadataSize
                                elide: Text.ElideRight
                            }
                            ToolButton {
                                id: scheduleAction
                                opacity: rowHover.hovered || rowEditor.activeFocus || activeFocus ? 1.0 : 0.20
                                Accessible.name: qsTr("Agendar esta linha")
                                text: ">"
                                enabled: modelData.status !== 2
                                onClicked: {
                                    scheduleDialog.entryId = modelData.id
                                    scheduleDialog.hasExistingSchedule =
                                        modelData.scheduled_date.length > 0 || modelData.scheduled_month.length > 0
                                    scheduleDialog.validationMessage = ""
                                    scheduleField.text = modelData.scheduled_date || modelData.scheduled_month || ""
                                    scheduleDialog.open()
                                }
                                palette.buttonText: theme.secondaryInk
                                background: Item {}


            FocusOverlay {}
        }
                            ToolButton {
                                id: discardAction
                                enabled: modelData.status !== 2
                                opacity: rowHover.hovered || rowEditor.activeFocus || activeFocus ? 1.0 : 0.20
                                Accessible.name: qsTr("Descartar esta linha")
                                text: "×"
                                onClicked: captureController.discard(modelData.id)
                                palette.buttonText: theme.secondaryInk
                                background: Item {}


            FocusOverlay {}
        }
                        }
                    }
                }

                Label {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: captureController.view !== "monthly" &&
                             (captureController.view === "index" ? window.indexRows.length === 0 : captureController.entries.length === 0)
                    objectName: "emptyStateLabel"
                    text: captureController.view === "search"
                          ? (captureController.searchTerm.trim().length > 0
                             ? qsTr("Nada encontrado.")
                             : qsTr("Digite algo para buscar."))
                          : qsTr("Nada aqui ainda. Rabiska a primeira linha.")
                    color: theme.secondaryInk
                    font.pixelSize: theme.bodySize
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                Label {
                    Layout.fillWidth: true
                    visible: captureController.feedback.length > 0
                    text: captureController.feedback
                    color: theme.secondaryInk
                    font.pixelSize: theme.utilitySize
                    wrapMode: Text.WordWrap
                    elide: Text.ElideRight
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: captureController.error.length > 0
                    spacing: theme.space1

                    Label {
                        Layout.fillWidth: true
                        text: captureController.error
                        color: theme.error
                        wrapMode: Text.WordWrap
                    }

                    ToolButton {
                        text: "×"
                        Accessible.name: qsTr("Dispensar mensagem de erro")
                        palette.buttonText: theme.error
                        onClicked: captureController.dismissError()
                        background: Item {}
                        FocusOverlay {}
                    }
                }
            }
        }
    }

    onActiveChanged: {
        if (active)
            captureController.refresh()
    }

    Component.onCompleted: captureField.forceActiveFocus()
}
