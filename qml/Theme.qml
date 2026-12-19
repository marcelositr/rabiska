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
    readonly property color error: pen
    readonly property bool dark: themeSettings.mode === "dark"
}
