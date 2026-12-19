pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import App.Controls

Dialog {
    id: aboutDialog

    // Read when the dialog opens: the window has no graphics device before it first renders.
    property string graphics
    property string display

    objectName: "aboutDialog"
    width: Math.min(480, parent.width - Theme.spacing * 2)
    padding: Theme.spacing * 2
    topPadding: 0
    height: Math.min(implicitHeight, parent.height - Theme.spacing * 2)
    onAboutToShow: {
        aboutDialog.graphics = AppController.graphics(ApplicationWindow.window);
        aboutDialog.display = AppController.display(ApplicationWindow.window);
    }

    component DetailKey: Label {
        color: Theme.mutedText
    }

    component DetailValue: Label {
        Layout.fillWidth: true
        color: Theme.text
        wrapMode: Text.Wrap
    }

    header: Item {
        implicitHeight: closeButton.implicitHeight + Theme.spacing

        ToolButton {
            id: closeButton

            objectName: "aboutClose"
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.spacing / 2
            icon.source: Theme.icon("x")
            text: qsTr("Close")
            onClicked: aboutDialog.close()
        }
    }

    component InfoBox: GroupBox {
        id: infoBox

        Layout.fillWidth: true
        padding: Theme.spacing
        topPadding: implicitLabelHeight + Theme.spacing / 2

        label: Label {
            x: (infoBox.width - width) / 2
            z: 1
            text: infoBox.title
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            padding: Theme.spacing / 2

            background: Rectangle {
                radius: Theme.radius
                color: Theme.hover
                border.color: Theme.border
            }
        }

        contentItem: GridLayout {
            columns: 2
            columnSpacing: Theme.spacing
            rowSpacing: Theme.spacing / 2
        }

        background: Rectangle {
            y: infoBox.implicitLabelHeight / 2
            height: infoBox.height - y
            radius: Theme.radius
            color: Theme.window
            border.color: Theme.border
        }
    }

    contentItem: ScrollView {
        id: aboutScroll

        objectName: "aboutScroll"
        implicitHeight: contentColumn.implicitHeight

        // Declared, rather than the one ScrollView makes, to scroll like the app's lists.
        Flickable {
            clip: true
            contentHeight: contentColumn.implicitHeight
            pixelAligned: true
            maximumFlickVelocity: Theme.flickMaximumVelocity

            ColumnLayout {
                id: contentColumn

                width: parent.width
                spacing: Theme.spacing

                Image {
                    Layout.alignment: Qt.AlignHCenter
                    source: "app.svg"
                    sourceSize: Qt.size(72, 72)
                }

                Label {
                    Layout.fillWidth: true
                    text: Application.displayName
                    font.pixelSize: 22
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                }

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Version %1").arg(Application.version)
                    horizontalAlignment: Text.AlignHCenter
                }

                InfoBox {
                    objectName: "buildInfoBox"
                    title: qsTr("Build info")

                    DetailKey {
                        text: qsTr("Build")
                    }
                    DetailValue {
                        text: "%1 · %2".arg(AppController.buildDetails.buildType,
                                            AppController.buildDetails.gitSha)
                    }
                    DetailKey {
                        text: qsTr("Built (UTC)")
                    }
                    DetailValue {
                        text: AppController.buildDetails.timestamp
                    }
                    DetailKey {
                        text: qsTr("Compiler")
                    }
                    DetailValue {
                        text: AppController.buildDetails.compiler
                    }
                    DetailKey {
                        text: qsTr("Target")
                    }
                    DetailValue {
                        text: AppController.buildDetails.system
                    }
                    DetailKey {
                        text: qsTr("Qt")
                    }
                    DetailValue {
                        text: "%1 · %2".arg(AppController.buildDetails.qtVersion,
                                            AppController.buildDetails.sharedQt ? qsTr("shared") :
                                                                                  qsTr("static"))
                    }
                }

                InfoBox {
                    objectName: "runtimeInfoBox"
                    title: qsTr("Runtime info")

                    DetailKey {
                        text: qsTr("System")
                    }
                    DetailValue {
                        text: AppController.runtimeInfo.operatingSystem
                    }
                    DetailKey {
                        text: qsTr("Kernel")
                    }
                    DetailValue {
                        text: AppController.runtimeInfo.kernelVersion
                    }
                    DetailKey {
                        text: qsTr("CPU")
                    }
                    DetailValue {
                        text: AppController.runtimeInfo.cpu
                    }
                    DetailKey {
                        text: qsTr("Graphics")
                    }
                    DetailValue {
                        objectName: "graphicsValue"
                        text: aboutDialog.graphics
                    }
                    DetailKey {
                        text: qsTr("Display")
                    }
                    DetailValue {
                        text: aboutDialog.display
                    }
                    DetailKey {
                        text: qsTr("Locale")
                    }
                    DetailValue {
                        text: AppController.runtimeInfo.locale
                    }
                }

                MenuSeparator {
                    Layout.fillWidth: true
                }

                ColumnLayout {
                    Layout.fillWidth: true

                    Button {
                        Layout.fillWidth: true
                        text: AppController.opensFolders ? qsTr("Open log folder") : qsTr(
                                                               "Open log")
                        onClicked: AppController.openLog()
                    }
                    Button {
                        Layout.fillWidth: true
                        text: AppController.opensFolders ? qsTr("Open licenses folder") : qsTr(
                                                               "Open licenses")
                        onClicked: AppController.openLicenses()
                    }
                }

                Label {
                    Layout.fillWidth: true
                    text: qsTr(
                              "Built with Qt, used under the LGPL version 3. The licenses of all third-party components ship with the application.")
                    font.pixelSize: 12
                    color: Theme.mutedText
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                }

                // template:begin
                RowLayout {
                    Layout.alignment: Qt.AlignHCenter

                    Button {
                        text: qsTr("Source code")
                        icon.source: Theme.icon("external-link")
                        onClicked: {
                            if (!Qt.openUrlExternally("https://github.com/deeedob/qt-kickstart"))
                                console.warn("Could not open the source repository");
                        }
                    }
                    Button {
                        text: qsTr("Guide")
                        icon.source: Theme.icon("book-open")
                        onClicked: {
                            if (!Qt.openUrlExternally("https://deeedob.github.io/qt-kickstart/"))
                                console.warn("Could not open the guide");
                        }
                    }
                }
                // template:end
            }
        }
    }
}
