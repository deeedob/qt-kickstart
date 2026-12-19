pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import App.Canvas // demo
import App.Controls
import App.Notify
import App.Sketchbook // demo

ApplicationWindow {
    id: window

    required property SketchbookViewModel sketchbook // demo
    required property CanvasStore canvas // demo
    required property NotificationManager notifications

    width: 960
    height: 680
    visible: true
    title: Application.displayName
    // On phones the window reaches under the status and navigation bars, so the header's color
    // continues behind the status bar. ApplicationWindow keeps its content clear of them.
    flags: Qt.platform.os === "android" || Qt.platform.os === "ios" ? Qt.Window | Qt.ExpandedClientAreaHint :
                                                                      Qt.Window

    function goBack(): void {
        console.info(navigationLog, "Returning to sketchbook");
        stack.pop();
    }

    // demo:begin
    onClosing: function (close) {
        close.accepted = window.sketchbook.requestClose();
    }
    // demo:end

    Binding {
        target: Theme
        property: "dark"
        value: AppController.darkTheme
    }

    // The system draws its bars, and on Android their icons, to match.
    Binding {
        target: Application.styleHints
        property: "colorScheme"
        value: AppController.darkTheme ? Qt.ColorScheme.Dark : Qt.ColorScheme.Light
    }

    LoggingCategory {
        id: navigationLog
        name: "app.navigation"
    }

    header: ToolBar {
        id: appBar

        readonly property bool compact: window.width < Theme.compactWidth

        // The header is not padded for the system bars by itself; its background still fills them.
        topPadding: SafeArea.margins.top
        leftPadding: SafeArea.margins.left
        rightPadding: SafeArea.margins.right

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.spacing / 2
            anchors.rightMargin: Theme.spacing / 2

            ToolButton {
                icon.source: Theme.icon("arrow-left")
                text: qsTr("Back")
                visible: stack.depth > 1
                onClicked: window.goBack()
            }

            Label {
                Layout.fillWidth: true
                Layout.leftMargin: Theme.spacing / 2
                text: window.title
                font.pixelSize: 16
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                visible: stack.depth === 1 // demo
            }

            // demo:begin
            RowLayout {
                Layout.fillWidth: true
                visible: stack.depth > 1
                spacing: Theme.spacing

                Item {
                    id: sketchTitle

                    Layout.fillWidth: true
                    Layout.minimumWidth: 80
                    implicitWidth: 180
                    implicitHeight: Theme.controlHeight

                    property bool editing: false

                    function focusEditor(): void {
                        if (sketchTitle.editing) {
                            sketchNameField.forceActiveFocus();
                            sketchNameField.selectAll();
                        }
                    }

                    Label {
                        anchors.fill: parent
                        visible: !sketchTitle.editing
                        text: window.sketchbook.openName
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight

                        MouseArea {
                            anchors.fill: parent
                            onDoubleClicked: {
                                sketchTitle.editing = true;
                                sketchNameField.text = window.sketchbook.openName;
                                Qt.callLater(sketchTitle.focusEditor);
                            }
                        }
                    }

                    TextField {
                        id: sketchNameField

                        anchors.fill: parent
                        visible: sketchTitle.editing
                        placeholderText: qsTr("Sketch name")
                        onEditingFinished: {
                            if (sketchTitle.editing)
                                window.sketchbook.renameOpen(text);
                            sketchTitle.editing = false;
                        }
                        Keys.onEscapePressed: {
                            sketchTitle.editing = false;
                            sketchNameField.focus = false;
                        }
                    }
                }

                Label {
                    objectName: "sketchCounts"
                    Layout.maximumWidth: implicitWidth
                    text: qsTr("%n stroke(s)", "", window.canvas.strokeCount) + " · " + qsTr("%n point(s)",
                                                                                             "", window.canvas.pointCount)
                    font.pixelSize: appBar.compact ? 12 : window.font.pixelSize
                    color: Theme.mutedText
                    elide: Text.ElideRight
                }
            }
            // demo:end

            ToolButton {
                visible: !appBar.compact
                icon.source: Theme.icon(AppController.darkTheme ? "sun" : "moon")
                text: AppController.darkTheme ? qsTr("Switch to light theme") : qsTr(
                                                    "Switch to dark theme")
                onClicked: AppController.darkTheme = !AppController.darkTheme
            }

            LanguageSelector {
                visible: !appBar.compact
                language: AppController.language
                onLanguageSelected: language => AppController.language = language
            }

            ToolButton {
                visible: !appBar.compact
                icon.source: Theme.icon("info")
                text: qsTr("About")
                onClicked: about.open()
            }

            AppMenu {
                visible: appBar.compact
                onAboutRequested: about.open()
            }
        }
    }

    StackView {
        id: stack

        objectName: "pageStack"
        anchors.fill: parent
        // demo:begin
        initialItem: SketchbookPage {
            viewModel: window.sketchbook
            onOpened: {
                console.info(navigationLog, "Opening canvas");
                stack.push(canvasPage);
            }
        }
        // demo:end
    }

    // demo:begin
    Component {
        id: canvasPage

        CanvasPage {
            store: window.canvas
        }
    }

    Binding {
        window.title: window.sketchbook.openName
        when: stack.depth > 1
    }
    // demo:end

    // Android's back gesture arrives as the Back key; unhandled, the system hides the app.
    // Open popups close on it by themselves.
    Shortcut {
        sequence: "Back"
        enabled: stack.depth > 1
        onActivated: window.goBack()
    }

    AboutDialog {
        id: about
    }

    NotificationHost {
        anchors.fill: parent
        manager: window.notifications
    }

    // demo:begin
    Connections {
        target: window.sketchbook

        function onCloseReady(): void {
            window.close();
        }
    }
    // demo:end
}
