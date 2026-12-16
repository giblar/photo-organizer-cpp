import QtQuick

QtObject {
    id: root
    property string currentTheme: "dark" // "dark", "light", "midnight"

    property color bg: currentTheme === "light" ? "#f4f6fa"
                     : currentTheme === "midnight" ? "#090b12"
                     : "#161822"

    property color sidebarBg: currentTheme === "light" ? "#ffffff"
                            : currentTheme === "midnight" ? "#0e101c"
                            : "#1c1f2e"

    property color surface: currentTheme === "light" ? "#ffffff"
                          : currentTheme === "midnight" ? "#141728"
                          : "#222638"

    property color surfaceHover: currentTheme === "light" ? "#eef2f8"
                               : currentTheme === "midnight" ? "#1d223b"
                               : "#2c3148"

    property color border: currentTheme === "light" ? "#dce2ee"
                         : currentTheme === "midnight" ? "#262c4a"
                         : "#31364f"

    property color textPrimary: currentTheme === "light" ? "#181c26"
                              : currentTheme === "midnight" ? "#eef4ff"
                              : "#e4e8f7"

    property color textSecondary: currentTheme === "light" ? "#5c667a"
                                : currentTheme === "midnight" ? "#8b98c4"
                                : "#98a2c0"

    property color accent: currentTheme === "light" ? "#2563eb"
                         : currentTheme === "midnight" ? "#00e5ff"
                         : "#7aa2f7"

    property color accentSecondary: currentTheme === "light" ? "#7c3aed"
                                  : currentTheme === "midnight" ? "#a855f7"
                                  : "#bb9af7"

    property color accentText: currentTheme === "midnight" ? "#061018" : "#ffffff"

    property color danger: currentTheme === "light" ? "#dc2626" : "#f7768e"
    property color warning: currentTheme === "light" ? "#d97706" : "#e0af68"
    property color success: currentTheme === "light" ? "#16a34a" : "#9ece6a"

    Behavior on bg { ColorAnimation { duration: 220 } }
    Behavior on sidebarBg { ColorAnimation { duration: 220 } }
    Behavior on surface { ColorAnimation { duration: 220 } }
    Behavior on textPrimary { ColorAnimation { duration: 220 } }
    Behavior on accent { ColorAnimation { duration: 220 } }
}
