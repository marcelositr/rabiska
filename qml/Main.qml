// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: window
    objectName: "rabiskaWindow"
    width: 1040
    height: 760
    minimumWidth: (Qt.platform.os === "android" || visualTestMode) ? 0 : 760
    minimumHeight: (Qt.platform.os === "android" || visualTestMode) ? 0 : 560
    property bool touchLayout: Qt.platform.os === "android" || visualTestMode
    property bool compactLayout: width < 600
    property bool compactKeyboardSimulation: visualTestMode
        && (settingsDialog.visible || scheduleDialog.visible)
    property bool compactDialogMode: compactLayout || height < 560 || Qt.inputMethod.visible
    property real compactKeyboardTop: {
        if (Qt.inputMethod.visible) {
            const keyboard = Qt.inputMethod.keyboardRectangle
            if (keyboard.height > 0 && keyboard.y > 0)
                return Math.max(0, Math.min(height, keyboard.y))
            return height * 0.42
        }
        return compactKeyboardSimulation ? height * 0.42 : height
    }
    property real compactDialogMaximumHeight: Math.max(0,
        compactKeyboardTop - theme.dialogInset * 2)
    property int expandedEntryMinimumWidth: (captureController.view === "monthly"
        ? theme.monthlyDateColumn - theme.space1 : theme.markerWidth)
        + theme.statusColumnWidth + 144 + theme.collectionColumnWidth
        + theme.destinationColumnWidth
        + 2 * (touchLayout ? 48 : 40) + 6 * theme.markerTextGap
    property bool compactEntryLayout: entryList.width < expandedEntryMinimumWidth
    visible: true
    title: qsTr("Rabiska")
    color: theme.paper

    Theme { id: theme }

    Material.theme: theme.dark ? Material.Dark : Material.Light
    Material.primary: theme.pen
    Material.accent: theme.pen
    Material.background: theme.surface
    Material.foreground: theme.ink

    component FocusOverlay: Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: theme.pen
        border.width: parent && parent.activeFocus ? 2 : 0
        radius: 2
        z: 1000
    }

    component UtilityButton: ToolButton {
        Layout.fillWidth: true
        Layout.leftMargin: theme.space2
        Layout.preferredHeight: theme.utilityButtonHeight
        font.pixelSize: theme.utilitySize
        palette.buttonText: theme.secondaryInk
        background: Item {}
        contentItem: Label {
            text: parent.text
            color: theme.secondaryInk
            font: parent.font
            leftPadding: theme.sidebarLabelInset
            verticalAlignment: Text.AlignVCenter
        }
    }

    component PaperSeparator: Rectangle {
        Layout.fillWidth: true
        height: theme.separatorWidth
        color: theme.rule
    }

    component MetadataLabel: Label {
        color: theme.secondaryInk
        font.family: theme.monoFamily
        font.pixelSize: theme.metadataSize
        elide: Text.ElideRight
        maximumLineCount: 1
        verticalAlignment: Text.AlignVCenter
    }

    component DialogButton: Button {
        id: dialogButton
        property bool emphasized: false
        implicitHeight: window.compactDialogMode ? Math.max(theme.dialogButtonHeight, 48) : theme.dialogButtonHeight
        Layout.minimumHeight: window.compactDialogMode ? 48 : 0
        padding: 0
        font.pixelSize: theme.bodySize
        background: Rectangle {
            color: dialogButton.emphasized ? theme.pen : theme.surface
            border.color: dialogButton.activeFocus ? theme.pen : theme.rule
            border.width: dialogButton.activeFocus ? theme.focusBorderWidth : theme.dialogBorderWidth
            radius: theme.dialogRadius
        }
        contentItem: Text {
            text: dialogButton.text
            color: dialogButton.emphasized ? theme.paper : theme.ink
            font.pixelSize: theme.bodySize
            font.weight: dialogButton.emphasized ? Font.DemiBold : Font.Normal
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideNone
            objectName: dialogButton.objectName + "-label"
        }
    }

    // Drawn geometry keeps navigation glyphs identical across Android fonts and locales.
    component NavigationGlyph: Canvas {
        property string destination: "daily"
        property color tint: theme.secondaryInk

        onDestinationChanged: requestPaint()
        onTintChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.strokeStyle = tint
            ctx.lineWidth = 1.8
            ctx.lineCap = "round"
            ctx.lineJoin = "round"
            ctx.beginPath()

            if (destination === "daily") {
                ctx.moveTo(3, 10)
                ctx.lineTo(12, 3)
                ctx.lineTo(21, 10)
                ctx.moveTo(6, 9)
                ctx.lineTo(6, 20)
                ctx.lineTo(10, 20)
                ctx.lineTo(10, 14)
                ctx.lineTo(14, 14)
                ctx.lineTo(14, 20)
                ctx.lineTo(18, 20)
                ctx.lineTo(18, 9)
            } else if (destination === "monthly") {
                ctx.rect(4, 5, 16, 16)
                ctx.moveTo(4, 9)
                ctx.lineTo(20, 9)
                ctx.moveTo(8, 3)
                ctx.lineTo(8, 7)
                ctx.moveTo(16, 3)
                ctx.lineTo(16, 7)
                ctx.moveTo(8, 13)
                ctx.lineTo(10, 13)
                ctx.moveTo(14, 13)
                ctx.lineTo(16, 13)
                ctx.moveTo(8, 17)
                ctx.lineTo(10, 17)
                ctx.moveTo(14, 17)
                ctx.lineTo(16, 17)
            } else if (destination === "future") {
                ctx.arc(12, 12, 8, 0, Math.PI * 2, false)
                ctx.moveTo(12, 7)
                ctx.lineTo(12, 12)
                ctx.lineTo(16, 14)
            } else if (destination === "index") {
                ctx.moveTo(5, 4)
                ctx.lineTo(5, 20)
                ctx.lineTo(19, 20)
                ctx.lineTo(19, 4)
                ctx.moveTo(9, 8)
                ctx.lineTo(16, 8)
                ctx.moveTo(9, 12)
                ctx.lineTo(16, 12)
                ctx.moveTo(9, 16)
                ctx.lineTo(14, 16)
            } else if (destination === "search") {
                ctx.arc(10.5, 10.5, 6.5, 0, Math.PI * 2, false)
                ctx.moveTo(15.5, 15.5)
                ctx.lineTo(21, 21)
            }

            ctx.stroke()
        }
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
        Layout.preferredHeight: window.touchLayout ? 52 : theme.sidebarItemHeight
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

    function compactDateLabel(value) {
        const text = String(value)
        const separator = text.indexOf(", ")
        if (separator < 0)
            return text

        const weekday = text.slice(0, separator)
        const dateParts = text.slice(separator + 2).split(" de ")
        if (dateParts.length < 3)
            return text

        const weekdays = {
            "domingo": "dom.",
            "segunda-feira": "seg.",
            "terça-feira": "ter.",
            "quarta-feira": "qua.",
            "quinta-feira": "qui.",
            "sexta-feira": "sex.",
            "sábado": "sáb."
        }
        const months = {
            "janeiro": "jan.",
            "fevereiro": "fev.",
            "março": "mar.",
            "abril": "abr.",
            "maio": "mai.",
            "junho": "jun.",
            "julho": "jul.",
            "agosto": "ago.",
            "setembro": "set.",
            "outubro": "out.",
            "novembro": "nov.",
            "dezembro": "dez."
        }

        return (weekdays[weekday] || weekday) + ", " + dateParts[0]
            + " " + (months[dateParts[1]] || dateParts[1])
    }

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

    Shortcut {
        sequences: ["Back"]
        context: Qt.WindowShortcut
        enabled: window.touchLayout && Qt.inputMethod.visible
        onActivated: {
            themeSettings.persistCaptureDraft(captureField.text)
            Qt.inputMethod.hide()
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

    Connections {
        target: Qt.inputMethod
        function onVisibleChanged() {
            if (window.touchLayout && !Qt.inputMethod.visible)
                themeSettings.persistCaptureDraft(captureField.text)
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

    Menu {
        id: mobileActionsMenu

        MenuItem {
            text: qsTr("Configurações")
            onTriggered: settingsDialog.open()
        }
        MenuItem {
            text: qsTr("Desfazer")
            onTriggered: captureController.undo()
        }
        MenuItem {
            visible: captureController.view === "daily"
            text: captureController.showingDiscarded ? qsTr("Ocultar descartados") : qsTr("Ver descartados")
            onTriggered: captureController.toggleDiscarded()
        }
    }

    Dialog {
        id: settingsDialog
        objectName: "settingsDialog"
        modal: true
        width: Math.min(theme.dialogWidth, window.width - theme.dialogInset * 2)
        height: window.compactDialogMode
            ? Math.min(implicitHeight, window.compactDialogMaximumHeight) : implicitHeight
        anchors.horizontalCenter: Overlay.overlay.horizontalCenter
        y: window.compactDialogMode
            ? Math.max(theme.dialogInset, (window.compactKeyboardTop - height) / 2)
            : (Overlay.overlay.height - height) / 2
        padding: theme.space4
        standardButtons: Dialog.NoButton

        contentItem: ColumnLayout {
            id: settingsDialogContent
            spacing: theme.space4

            ScrollView {
                id: settingsScroll
                objectName: "settingsScroll"
                Layout.fillWidth: true
                Layout.fillHeight: window.compactDialogMode
                Layout.minimumHeight: 0
                Layout.preferredHeight: settingsScrollContent.implicitHeight
                implicitHeight: settingsScrollContent.implicitHeight
                padding: 0
                clip: true
                contentWidth: availableWidth
                ScrollBar.vertical.policy: ScrollBar.AsNeeded
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                ColumnLayout {
                    id: settingsScrollContent
                    width: settingsScroll.availableWidth
                    spacing: theme.space4

                    Label {
                        text: qsTr("Aparência")
                        color: theme.ink
                        font.pixelSize: theme.sectionSize
                        font.weight: Font.DemiBold
                    }
                    RowLayout {
                        spacing: theme.space2
                        ToolButton {
                            text: qsTr("Claro")
                            checkable: true
                            checked: !theme.dark
                            onClicked: themeSettings.mode = "light"
                            font.pixelSize: theme.bodySize
                        }
                        ToolButton {
                            text: qsTr("Escuro")
                            checkable: true
                            checked: theme.dark
                            onClicked: themeSettings.mode = "dark"
                            font.pixelSize: theme.bodySize
                        }
                    }
                    PaperSeparator {
                        visible: !window.compactDialogMode
                    }
                    Label {
                        visible: !window.compactDialogMode
                        text: qsTr("Atalhos de teclado")
                        color: theme.ink
                        font.pixelSize: theme.sectionSize
                        font.weight: Font.DemiBold
                    }
                    ColumnLayout {
                        visible: !window.compactDialogMode
                        spacing: theme.shortcutRowGap
                        Repeater {
                            model: [
                                ["Ctrl+L", qsTr("Focar captura")],
                                ["Ctrl+F", qsTr("Abrir busca")],
                                ["Ctrl+Z", qsTr("Desfazer registro")],
                                ["Enter", qsTr("Registrar linha / confirmar")],
                                ["Esc", qsTr("Cancelar diálogo")]
                            ]
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                Label {
                                    text: modelData[0]
                                    color: theme.pen
                                    font.family: theme.monoFamily
                                    font.pixelSize: theme.bodySize
                                    Layout.preferredWidth: theme.shortcutKeyWidth
                                }
                                Label {
                                    text: modelData[1]
                                    color: theme.secondaryInk
                                    font.pixelSize: theme.bodySize
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }
                    PaperSeparator {}
                    Label {
                        text: qsTr("Dados e backup")
                        color: theme.ink
                        font.pixelSize: theme.sectionSize
                        font.weight: Font.DemiBold
                    }
                    RowLayout {
                        spacing: theme.space2
                        DialogButton {
                            text: qsTr("Importar")
                            Layout.fillWidth: true
                            onClicked: importDialog.open()
                        }
                        DialogButton {
                            text: qsTr("Exportar")
                            Layout.fillWidth: true
                            onClicked: exportDialog.open()
                        }
                    }
                    PaperSeparator {}
                    Label {
                        text: qsTr("Sobre")
                        color: theme.ink
                        font.pixelSize: theme.sectionSize
                        font.weight: Font.DemiBold
                    }
                    Label {
                        text: qsTr("Rabiska · versão 0.1.0")
                        color: theme.ink
                        font.pixelSize: theme.bodySize
                    }
                    Label {
                        text: qsTr("Licença GPL-3.0-or-later")
                        color: theme.secondaryInk
                        font.pixelSize: theme.bodySize
                    }
                    Label {
                        text: "github.com/marcelositr/rabiska"
                        color: theme.pen
                        font.pixelSize: theme.bodySize
                        font.underline: true
                        TapHandler { onTapped: Qt.openUrlExternally("https://github.com/marcelositr/rabiska") }
                    }
                }
            }

            DialogButton {
                objectName: "settingsCloseButton"
                text: qsTr("Fechar")
                Layout.alignment: Qt.AlignRight
                Layout.preferredWidth: theme.dialogCloseButtonWidth
                onClicked: settingsDialog.close()
            }
        }
        background: Rectangle {
            color: theme.surface
            border.color: theme.rule
            border.width: theme.dialogBorderWidth
            radius: theme.dialogRadius
        }
    }

    Dialog {
        id: scheduleDialog
        objectName: "scheduleDialog"
        modal: true
        width: Math.min(theme.dialogWidth, window.width - theme.dialogInset * 2)
        height: window.compactDialogMode
            ? Math.min(implicitHeight, window.compactDialogMaximumHeight) : implicitHeight
        anchors.horizontalCenter: Overlay.overlay.horizontalCenter
        y: window.compactDialogMode
            ? Math.max(theme.dialogInset, (window.compactKeyboardTop - height) / 2)
            : (Overlay.overlay.height - height) / 2
        padding: theme.space4
        standardButtons: Dialog.NoButton
        property string entryId: ""
        property string validationMessage: ""
        property bool hasExistingSchedule: false

        function confirmSchedule() {
            if (captureController.schedule(scheduleDialog.entryId, scheduleField.text.trim())) {
                scheduleDialog.validationMessage = ""
                scheduleDialog.close()
            } else {
                scheduleDialog.validationMessage = captureController.error
                scheduleField.forceActiveFocus()
            }
        }

        contentItem: ColumnLayout {
            id: scheduleDialogContent
            spacing: theme.space3

            ScrollView {
                id: scheduleFormScroll
                objectName: "scheduleFormScroll"
                Layout.fillWidth: true
                Layout.fillHeight: window.compactDialogMode
                Layout.minimumHeight: 0
                Layout.preferredHeight: scheduleFormContent.implicitHeight
                implicitHeight: scheduleFormContent.implicitHeight
                padding: 0
                clip: true
                contentWidth: availableWidth
                ScrollBar.vertical.policy: ScrollBar.AsNeeded
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                ColumnLayout {
                    id: scheduleFormContent
                    width: scheduleFormScroll.availableWidth
                    spacing: theme.space3

                    Label {
                        text: qsTr("Agendar ou migrar")
                        color: theme.ink
                        font.pixelSize: theme.titleSize
                        font.weight: Font.DemiBold
                    }
                    TextField {
                        id: scheduleField
                        objectName: "scheduleField"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.maximumWidth: window.compactLayout
                            ? Math.max(0, scheduleDialog.width - theme.space4 * 2) : Number.POSITIVE_INFINITY
                        Layout.preferredHeight: window.touchLayout ? 56 : theme.captureHeight
                        selectByMouse: true
                        color: theme.ink
                        font.family: theme.monoFamily
                        font.pixelSize: theme.bodySize
                        topPadding: theme.space2
                        bottomPadding: theme.space2
                        EnterKey.type: Qt.EnterKeyDone
                        inputMethodHints: Qt.ImhDate | Qt.ImhPreferNumbers | Qt.ImhNoPredictiveText
                        background: Rectangle {
                            color: theme.paper
                            border.color: scheduleField.activeFocus ? theme.pen : theme.rule
                            border.width: scheduleField.activeFocus ? theme.focusBorderWidth : theme.dialogBorderWidth
                            radius: theme.dialogRadius
                        }
                        onAccepted: scheduleDialog.confirmSchedule()
                        onTextEdited: scheduleDialog.validationMessage = ""
                        Keys.onEscapePressed: scheduleDialog.reject()
                    }
                    Label {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        text: qsTr("Use ano-mês (2027-02) ou uma data completa (2027-02-14).")
                        color: theme.secondaryInk
                        font.pixelSize: theme.utilitySize
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        visible: scheduleDialog.validationMessage.length > 0
                        text: scheduleDialog.validationMessage
                        color: theme.error
                        font.pixelSize: theme.utilitySize
                        wrapMode: Text.WordWrap
                    }
                }
            }

            RowLayout {
                objectName: "scheduleWideActions"
                Layout.fillWidth: true
                visible: !window.compactDialogMode
                spacing: theme.space2
                Item { Layout.fillWidth: true }
                DialogButton {
                    objectName: "scheduleWideRemove"
                    visible: scheduleDialog.hasExistingSchedule
                    text: qsTr("Remover agendamento")
                    Layout.preferredWidth: theme.scheduleRemoveButtonWidth
                    onClicked: {
                        if (captureController.removeSchedule(scheduleDialog.entryId))
                            scheduleDialog.close()
                        else
                            scheduleDialog.validationMessage = captureController.error
                    }
                }
                DialogButton {
                    objectName: "scheduleWideCancel"
                    text: qsTr("Cancelar")
                    Layout.preferredWidth: theme.dialogSecondaryButtonWidth
                    onClicked: scheduleDialog.reject()
                }
                DialogButton {
                    id: scheduleDialogButton
                    objectName: "scheduleWideConfirm"
                    text: qsTr("Agendar/migrar")
                    emphasized: true
                    Layout.preferredWidth: theme.schedulePrimaryButtonWidth
                    onClicked: scheduleDialog.confirmSchedule()
                }
            }

            ColumnLayout {
                objectName: "scheduleCompactActions"
                visible: window.compactDialogMode
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: theme.space2

                DialogButton {
                    objectName: "scheduleCompactRemove"
                    visible: scheduleDialog.hasExistingSchedule
                    text: qsTr("Remover agendamento")
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.preferredHeight: 48
                    onClicked: {
                        if (captureController.removeSchedule(scheduleDialog.entryId))
                            scheduleDialog.close()
                        else
                            scheduleDialog.validationMessage = captureController.error
                    }
                }
                RowLayout {
                    objectName: "scheduleCompactPrimaryActions"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: theme.space2
                    DialogButton {
                        objectName: "scheduleCompactCancel"
                        text: qsTr("Cancelar")
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.preferredHeight: 48
                        onClicked: scheduleDialog.reject()
                    }
                    DialogButton {
                        objectName: "scheduleCompactConfirm"
                        text: qsTr("Agendar/migrar")
                        emphasized: true
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.preferredHeight: 48
                        onClicked: scheduleDialog.confirmSchedule()
                    }
                }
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
            border.width: theme.dialogBorderWidth
            radius: theme.dialogRadius
        }
    }

    Rectangle {
        id: visualKeyboardSurface
        objectName: "visualKeyboardSurface"
        visible: window.compactKeyboardSimulation
        x: 0
        y: window.compactKeyboardTop
        width: window.width
        height: Math.max(0, window.height - y)
        z: 0
        color: theme.sidebarSurface
        border.color: theme.rule
        border.width: theme.dialogBorderWidth

        Rectangle {
            width: 36
            height: 3
            radius: 2
            color: theme.secondaryInk
            opacity: 0.65
            anchors.top: parent.top
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.topMargin: theme.space2
        }
        Label {
            anchors.centerIn: parent
            text: qsTr("Área do teclado virtual · simulação CI")
            color: theme.secondaryInk
            font.pixelSize: theme.utilitySize
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: window.compactLayout ? 0 : theme.space6
        spacing: 0

        Rectangle {
            Layout.preferredWidth: theme.sidebarWidth
            Layout.fillHeight: true
            visible: !window.compactLayout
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

                PaperSeparator { Layout.leftMargin: theme.space2; Layout.topMargin: theme.space2 }
                UtilityButton { text: qsTr("Desfazer"); onClicked: captureController.undo() }
                UtilityButton {
                    visible: captureController.view === "daily"
                    text: qsTr("Ver descartados")
                    onClicked: captureController.toggleDiscarded()
                }
                UtilityButton { text: qsTr("Configurações"); onClicked: settingsDialog.open() }
            }
        }

        Rectangle {
            Layout.fillHeight: true
            width: 1
            visible: !window.compactLayout
            color: theme.rule
        }

        Rectangle {
            id: mainContent
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: theme.paper

            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: window.compactLayout ? 16 : theme.pageLeftInset
                anchors.rightMargin: window.compactLayout ? 16 : theme.pageRightInset
                anchors.topMargin: window.compactLayout ? 12 : theme.pageTopInset
                anchors.bottomMargin: window.compactLayout ? 96 : theme.pageBottomInset
                spacing: theme.pageSectionGap

                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: theme.space1
                    Label {
                        Layout.fillWidth: true
                        color: theme.ink
                        text: {
                            if (captureController.view === "daily")
                                return window.compactLayout
                                    ? window.compactDateLabel(captureController.todayLabel)
                                    : captureController.todayLabel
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
                        font.pixelSize: window.compactLayout ? 20 : theme.titleSize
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
                        implicitWidth: window.touchLayout ? 48 : 40
                        implicitHeight: window.touchLayout ? 48 : 40
                        background: Item {}


            FocusOverlay {}
        }
                    ToolButton {
                        visible: captureController.view === "monthly"
                        text: "›"
                        onClicked: captureController.nextMonth()
                        palette.buttonText: theme.secondaryInk
                        font.pixelSize: theme.captureSize
                        implicitWidth: window.touchLayout ? 48 : 40
                        implicitHeight: window.touchLayout ? 48 : 40
                        background: Item {}


            FocusOverlay {}
        }
                    ToolButton {
                        id: mobileActionsButton
                        visible: window.compactLayout
                        text: "⋮"
                        Accessible.name: qsTr("Mais ações")
                        implicitWidth: 48
                        implicitHeight: 48
                        font.pixelSize: 24
                        onClicked: mobileActionsMenu.popup()
                        background: Item {
                            Rectangle {
                                anchors.fill: parent
                                radius: 24
                                color: mobileActionsButton.down ? theme.rule : "transparent"
                            }
                        }
                    }
                }

                TextField {
                    id: searchField
                    objectName: "searchField"
                    Layout.fillWidth: true
                    visible: captureController.view === "search"
                    Layout.preferredHeight: window.touchLayout ? 48 : theme.captureHeight
                    font.pixelSize: theme.bodySize
                    placeholderText: qsTr("Buscar no texto e nas coleções")
                    placeholderTextColor: theme.secondaryInk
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
                        visible: !window.compactLayout
                        color: theme.secondaryInk
                        font.family: "monospace"
                        font.pixelSize: theme.captureSize
                        Layout.preferredWidth: window.compactLayout ? 0 : theme.dailyMarkerColumn
                        horizontalAlignment: Text.AlignRight
                    }
                    TextField {
                        id: captureField
                        objectName: "captureField"
                        Layout.fillWidth: true
                        Layout.preferredHeight: window.touchLayout ? 48 : theme.captureHeight
                        placeholderText: qsTr("Escreva e aperte Enter")
                        placeholderTextColor: theme.secondaryInk
                        focus: true
                        selectByMouse: true
                        color: theme.ink
                        palette.placeholderText: theme.secondaryInk
                        horizontalAlignment: TextInput.AlignLeft
                        verticalAlignment: TextInput.AlignBottom
                        leftPadding: 0
                        rightPadding: 0
                        topPadding: 0
                        bottomPadding: 4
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
                        onTextEdited: themeSettings.captureDraft = text
                        onAccepted: {
                            if (captureController.capture(text)) {
                                clear()
                                themeSettings.persistCaptureDraft("")
                                captureField.forceActiveFocus()
                            }
                        }
                    }
                }

                Label {
                    Layout.fillWidth: true
                    Layout.minimumHeight: visible ? 48 : 0
                    Layout.preferredHeight: visible ? 48 : 0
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
                    wrapMode: Text.WordWrap
                    background: Item {
                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 1
                            color: theme.rule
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
                        width: indexList.width
                        height: modelData.type === "section" ? 32 : (window.touchLayout ? 56 : theme.indexRowHeight)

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
                            anchors.fill: parent
                            visible: modelData.type !== "section"
                            spacing: theme.space1

                            ToolButton {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.minimumHeight: window.touchLayout ? 48 : 40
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
                                Layout.preferredWidth: window.touchLayout ? 48 : 28
                                Layout.minimumWidth: window.touchLayout ? 48 : 28
                                Layout.maximumWidth: window.touchLayout ? 48 : 28
                                Layout.preferredHeight: window.touchLayout ? 56 : theme.indexRowHeight

                                ToolButton {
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
                        objectName: "entryRow"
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
                        height: modelData.is_ghost === true
                            ? (window.touchLayout ? 52 : theme.ghostLineHeight)
                            : window.compactEntryLayout
                                ? entryRows.implicitHeight
                                : Math.max(window.touchLayout ? 52 : theme.lineHeight, rowEditor.contentHeight + 8)

                        HoverHandler { id: rowHover }

                        Rectangle {
                            x: captureController.view === "monthly" && !window.compactEntryLayout
                                ? theme.monthlyDateColumn : theme.dailyMarkerColumn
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

                        ColumnLayout {
                            id: entryRows
                            anchors.fill: parent
                            spacing: 0
                            visible: modelData.is_ghost !== true

                            RowLayout {
                                id: entryMainRow
                                Layout.fillWidth: true
                                spacing: theme.markerTextGap

                            ToolButton {
                                id: markerAction
                                objectName: "markerAction"
                                Layout.preferredWidth: window.compactEntryLayout ? 48
                                    : captureController.view === "monthly" ? theme.monthlyDateColumn - theme.space1 : theme.markerWidth
                                Layout.minimumWidth: window.compactEntryLayout ? 48 : 0
                                Layout.maximumWidth: window.compactEntryLayout ? 48 : Number.POSITIVE_INFINITY
                                Layout.preferredHeight: window.compactEntryLayout ? 48 : implicitHeight
                                Layout.minimumHeight: window.compactEntryLayout && window.touchLayout ? 48 : 0
                                text: captureController.view === "monthly" && !window.compactEntryLayout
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

                            RowLayout {
                                objectName: "expandedStatusColumn"
                                visible: !window.compactEntryLayout
                                Layout.preferredWidth: theme.statusColumnWidth
                                Layout.minimumWidth: theme.statusColumnWidth
                                Layout.maximumWidth: theme.statusColumnWidth
                                spacing: theme.statusBadgeGap
                                Label {
                                    visible: modelData.priority
                                    text: "*"
                                    color: theme.pen
                                    font.family: theme.monoFamily
                                    font.pixelSize: theme.bodySize
                                    font.bold: true
                                }
                                Label {
                                    visible: modelData.inspiration
                                    text: "!"
                                    color: theme.pen
                                    font.family: theme.monoFamily
                                    font.pixelSize: theme.bodySize
                                    font.bold: true
                                }
                                Label {
                                    visible: modelData.overdue
                                    text: qsTr("Vencida")
                                    color: theme.error
                                    font.pixelSize: theme.metadataSize
                                }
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
                                Layout.minimumWidth: window.compactEntryLayout ? 144 : 0
                                Layout.minimumHeight: theme.editorLineHeight
                                Layout.preferredHeight: Math.max(theme.editorLineHeight, contentHeight + topPadding + bottomPadding)
                                leftPadding: theme.editorHorizontalPadding
                                rightPadding: theme.editorHorizontalPadding
                                topPadding: theme.editorVerticalPadding
                                bottomPadding: theme.editorVerticalPadding
                                text: modelData.text
                                color: theme.ink
                                wrapMode: TextEdit.Wrap
                                font.pixelSize: theme.bodySize
                                background: Item {
                                    Rectangle {
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.bottom: parent.bottom
                                        height: rowEditor.activeFocus ? theme.focusLineWidth : 0
                                        color: theme.pen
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

                            MetadataLabel {
                                objectName: "expandedCollection"
                                Layout.maximumWidth: theme.collectionColumnWidth
                                visible: !window.compactEntryLayout && modelData.collection.length > 0
                                text: "#" + modelData.collection
                            }
                            MetadataLabel {
                                objectName: "expandedDestination"
                                Layout.maximumWidth: theme.destinationColumnWidth
                                visible: !window.compactEntryLayout && (modelData.scheduled_date.length > 0 || modelData.scheduled_month.length > 0)
                                text: ">" + (modelData.scheduled_date || modelData.scheduled_month)
                            }
                            ToolButton {
                                id: scheduleAction
                                objectName: "scheduleAction"
                                Layout.preferredWidth: window.touchLayout ? 48 : implicitWidth
                                Layout.minimumWidth: window.compactEntryLayout && window.touchLayout ? 48 : 0
                                Layout.preferredHeight: window.touchLayout ? 48 : implicitHeight
                                Layout.minimumHeight: window.compactEntryLayout && window.touchLayout ? 48 : 0
                                opacity: window.touchLayout ? 1.0 : rowHover.hovered || rowEditor.activeFocus || activeFocus ? 1.0 : 0.20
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
                                objectName: "discardAction"
                                Layout.preferredWidth: window.touchLayout ? 48 : implicitWidth
                                Layout.minimumWidth: window.compactEntryLayout && window.touchLayout ? 48 : 0
                                Layout.preferredHeight: window.touchLayout ? 48 : implicitHeight
                                Layout.minimumHeight: window.compactEntryLayout && window.touchLayout ? 48 : 0
                                enabled: modelData.status !== 2
                                opacity: window.touchLayout ? 1.0 : rowHover.hovered || rowEditor.activeFocus || activeFocus ? 1.0 : 0.20
                                Accessible.name: qsTr("Descartar esta linha")
                                text: "×"
                                onClicked: captureController.discard(modelData.id)
                                palette.buttonText: theme.secondaryInk
                                background: Item {}


            FocusOverlay {}
        }
                            }

                            RowLayout {
                                id: compactMetadataRow
                                objectName: "compactMetadataRow"
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                Layout.leftMargin: theme.markerWidth + theme.markerTextGap
                                Layout.preferredHeight: 24
                                Layout.minimumHeight: 24
                                Layout.maximumHeight: 24
                                visible: window.compactEntryLayout && (
                                    captureController.view === "monthly"
                                    || modelData.priority || modelData.inspiration || modelData.overdue
                                    || modelData.collection.length > 0
                                    || modelData.scheduled_date.length > 0
                                    || modelData.scheduled_month.length > 0)
                                spacing: theme.markerTextGap

                                MetadataLabel {
                                    objectName: "compactMonthDate"
                                    visible: captureController.view === "monthly"
                                    text: String(modelData.active_date || "")
                                    Layout.preferredWidth: 76
                                    Layout.minimumWidth: 0
                                    Layout.maximumWidth: 76
                                }
                                RowLayout {
                                    objectName: "compactStatusSignals"
                                    visible: modelData.priority || modelData.inspiration || modelData.overdue
                                    Layout.preferredWidth: implicitWidth
                                    Layout.minimumWidth: implicitWidth
                                    Layout.maximumWidth: implicitWidth
                                    spacing: theme.statusBadgeGap
                                    Label {
                                        visible: modelData.priority
                                        text: "*"
                                        color: theme.pen
                                        font.family: theme.monoFamily
                                        font.pixelSize: theme.bodySize
                                        font.bold: true
                                        elide: Text.ElideRight
                                        maximumLineCount: 1
                                    }
                                    Label {
                                        visible: modelData.inspiration
                                        text: "!"
                                        color: theme.pen
                                        font.family: theme.monoFamily
                                        font.pixelSize: theme.bodySize
                                        font.bold: true
                                        elide: Text.ElideRight
                                        maximumLineCount: 1
                                    }
                                    Label {
                                        visible: modelData.overdue
                                        text: qsTr("Vencida")
                                        color: theme.error
                                        font.pixelSize: theme.metadataSize
                                        elide: Text.ElideRight
                                        maximumLineCount: 1
                                        Layout.minimumWidth: 0
                                    }
                                }
                                MetadataLabel {
                                    objectName: "compactCollection"
                                    visible: modelData.collection.length > 0
                                    text: "#" + modelData.collection
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    Layout.preferredWidth: theme.collectionColumnWidth
                                    Layout.maximumWidth: theme.collectionColumnWidth
                                }
                                MetadataLabel {
                                    objectName: "compactDestination"
                                    visible: modelData.scheduled_date.length > 0 || modelData.scheduled_month.length > 0
                                    text: ">" + (modelData.scheduled_date || modelData.scheduled_month)
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    Layout.preferredWidth: theme.destinationColumnWidth
                                    Layout.maximumWidth: theme.destinationColumnWidth
                                }
                            }
                        }
                    }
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

            Rectangle {
                id: mobileNavigationBar
                visible: window.compactLayout
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 88
                color: theme.surface

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    height: 1
                    color: theme.rule
                }

                Row {
                    anchors.fill: parent

                    Repeater {
                        model: [
                            { destination: "daily", label: qsTr("Hoje") },
                            { destination: "monthly", label: qsTr("Mês") },
                            { destination: "future", label: qsTr("Futuro") },
                            { destination: "index", label: qsTr("Índice") },
                            { destination: "search", label: qsTr("Busca") }
                        ]

                        delegate: Item {
                            id: navigationItem
                            required property var modelData
                            width: mobileNavigationBar.width / 5
                            height: mobileNavigationBar.height

                            ToolButton {
                                id: navigationButton
                                anchors.fill: parent
                                checkable: true
                                checked: captureController.view === navigationItem.modelData.destination
                                Accessible.name: navigationItem.modelData.label
                                onClicked: captureController.navigate(navigationItem.modelData.destination)
                                padding: 0

                                background: Item {
                                    Rectangle {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        anchors.top: parent.top
                                        anchors.topMargin: 18
                                        width: 56
                                        height: 32
                                        radius: 16
                                        color: theme.pen
                                        opacity: navigationButton.checked ? 1 : 0

                                        Behavior on opacity {
                                            NumberAnimation {
                                                duration: 160
                                                easing.type: Easing.OutCubic
                                            }
                                        }
                                    }
                                }

                                contentItem: Item {
                                    anchors.fill: parent

                                    Column {
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.topMargin: 18
                                        spacing: 4

                                        Item {
                                            width: parent.width
                                            height: 32

                                            NavigationGlyph {
                                                anchors.centerIn: parent
                                                width: 24
                                                height: 24
                                                destination: navigationItem.modelData.destination
                                                tint: navigationButton.checked ? theme.paper : theme.secondaryInk
                                            }
                                        }

                                        Label {
                                            width: parent.width
                                            height: 16
                                            text: navigationItem.modelData.label
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                            color: navigationButton.checked ? theme.pen : theme.secondaryInk
                                            font.pixelSize: 12
                                            font.weight: navigationButton.checked ? Font.DemiBold : Font.Normal
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    onClosing: function(close) {
        themeSettings.persistCaptureDraft(captureField.text)
    }

    onActiveChanged: {
        if (active) {
            captureController.refresh()
        } else if (window.touchLayout) {
            themeSettings.persistCaptureDraft(captureField.text)
        }
    }

    Component.onCompleted: {
        captureField.text = themeSettings.captureDraft
        captureField.forceActiveFocus()
    }
}
