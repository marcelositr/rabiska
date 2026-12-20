// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

QtObject {
    readonly property color paper: themeSettings.mode === "dark" ? "#1E1B17" : "#FAF6EE"
    readonly property color surface: themeSettings.mode === "dark" ? "#28231E" : "#FAF6EE"
    readonly property color sidebarSurface: themeSettings.mode === "dark" ? "#24201B" : "#F3EEE4"
    readonly property color ink: themeSettings.mode === "dark" ? "#F0E7D8" : "#23201B"
    readonly property color secondaryInk: themeSettings.mode === "dark" ? "#B8AB98" : "#6F675C"
    readonly property color rule: themeSettings.mode === "dark" ? "#3A332B" : "#E4DACA"
    readonly property color pen: themeSettings.mode === "dark" ? "#7FA8E0" : "#2456A6"
    readonly property color subtleSurface: surface
    // Error text is distinct from the blue pen and exceeds 4.5:1 contrast on paper/surface.
    readonly property color error: themeSettings.mode === "dark" ? "#FF8A80" : "#9B2626"
    readonly property bool dark: themeSettings.mode === "dark"

    // Tipografia
    readonly property int titleSize: 22
    readonly property int captureSize: 18
    readonly property int bodySize: 14
    readonly property int utilitySize: 12
    readonly property int metadataSize: 11
    readonly property int calendarSize: 12
    readonly property int sectionSize: 16
    readonly property string monoFamily: "monospace"

    // Espaçamentos, sempre em múltiplos de 4
    readonly property int space1: 4
    readonly property int space2: 8
    readonly property int space3: 12
    readonly property int space4: 16
    readonly property int space6: 24
    readonly property int space8: 32

    // Geometria compartilhada
    readonly property int sidebarWidth: 184
    readonly property int sidebarInset: 16
    readonly property int sidebarItemHeight: 40
    readonly property int sidebarGap: 4
    readonly property int sidebarLabelInset: 10
    readonly property int utilityButtonHeight: 36
    readonly property int pageLeftInset: 32
    readonly property int pageRightInset: 32
    readonly property int pageTopInset: 24
    readonly property int pageBottomInset: 16
    readonly property int pageSectionGap: 12
    readonly property int captureHeight: 52
    readonly property int lineHeight: 48
    readonly property int ghostLineHeight: 44
    readonly property int monthlyDateColumn: 112
    readonly property int dailyMarkerColumn: 52
    readonly property int markerTextGap: 4
    readonly property int markerWidth: 48
    readonly property int markerColumnGap: 8
    readonly property int statusColumnWidth: 88
    readonly property int statusBadgeGap: 4
    readonly property int collectionColumnWidth: 116
    readonly property int destinationColumnWidth: 132
    readonly property int editorHorizontalPadding: 0
    readonly property int editorVerticalPadding: 0
    readonly property int editorLineHeight: 40
    readonly property int focusLineWidth: 2
    readonly property int separatorWidth: 1
    readonly property int dialogWidth: 480
    readonly property int dialogInset: 16
    readonly property int dialogVerticalPadding: 48
    readonly property int dialogBorderWidth: 1
    readonly property int dialogRadius: 3
    readonly property int dialogButtonHeight: 40
    readonly property int dialogCloseButtonWidth: 112
    readonly property int dialogSecondaryButtonWidth: 96
    readonly property int scheduleRemoveButtonWidth: 148
    readonly property int schedulePrimaryButtonWidth: 128
    readonly property int focusBorderWidth: 2
    readonly property int shortcutKeyWidth: 88
    readonly property int shortcutRowGap: 6
    readonly property int calendarCellHeight: 36
    readonly property int calendarHeight: 216
    readonly property int calendarDayDiameter: 28
    readonly property int indexRowHeight: 44
}
