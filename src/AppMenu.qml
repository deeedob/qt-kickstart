pragma ComponentBehavior: Bound
pragma Translator: Main

import QtQuick
import QtQuick.Layouts

import App.Controls

// The header's application actions behind one button, for windows too narrow to show them all.
ToolButton {
    id: root

    signal aboutRequested

    objectName: "appMenuButton"
    icon.source: Theme.icon("ellipsis-vertical")
    text: qsTr("More options")
    showToolTip: !menu.visible
    onClicked: menu.open()

    Popup {
        id: menu

        objectName: "appMenu"
        x: root.width - width
        y: root.height + Theme.spacing / 2
        padding: Theme.spacing / 2
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

        background: Rectangle {
            color: Theme.surface
            radius: Theme.radius
            border.color: Theme.border
        }

        contentItem: ColumnLayout {
            spacing: 0

            ItemDelegate {
                id: themeItem

                objectName: "themeItem"
                Layout.fillWidth: true
                implicitWidth: 240
                icon.source: Theme.icon(AppController.darkTheme ? "sun" : "moon")
                icon.width: Theme.iconSize
                icon.height: Theme.iconSize
                text: AppController.darkTheme ? qsTr("Switch to light theme") : qsTr(
                                                    "Switch to dark theme")
                onClicked: AppController.darkTheme = !AppController.darkTheme
            }

            // A full row like the others; it opens the language list next to it.
            LanguageSelector {
                objectName: "menuLanguageButton"
                Layout.fillWidth: true
                Layout.preferredHeight: themeItem.height
                leftPadding: themeItem.leftPadding
                spacing: themeItem.spacing
                display: AbstractButton.TextBesideIcon
                language: AppController.language
                onLanguageSelected: language => AppController.language = language
            }

            ItemDelegate {
                objectName: "aboutItem"
                Layout.fillWidth: true
                icon.source: Theme.icon("info")
                icon.width: Theme.iconSize
                icon.height: Theme.iconSize
                text: qsTr("About")
                onClicked: {
                    menu.close();
                    root.aboutRequested();
                }
            }
        }
    }
}
