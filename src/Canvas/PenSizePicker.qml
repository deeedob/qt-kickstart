pragma ComponentBehavior: Bound
pragma Translator: CanvasPage

import QtQuick
import QtQuick.Layouts

import App.Controls

// Shows the pen width; a tap opens a compact vertical slider with a preview of the stroke.
ToolButton {
    id: root

    required property real penWidth
    required property color penColor
    required property color paperColor
    required property int minimum
    required property int maximum
    signal picked(real width)

    objectName: "penSizeButton"
    text: qsTr("Pen size")
    showToolTip: !sizePopup.visible
    onClicked: sizePopup.open()

    contentItem: RowLayout {
        spacing: Theme.spacing / 2

        Item {
            implicitWidth: Theme.iconSize
            implicitHeight: Theme.iconSize

            Rectangle {
                anchors.centerIn: parent
                // Proportional, so the dot keeps growing across the whole range.
                width: 3 + (parent.width - 3) * (root.penWidth - root.minimum) / (root.maximum
                                                                                  - root.minimum)
                height: width
                radius: width / 2
                color: Theme.text
            }
        }

        // As wide as the widest value, with tabular digits, so the button never changes size.
        Label {
            id: valueLabel

            Layout.preferredWidth: widestValue.advanceWidth
            text: qsTr("%1 px").arg(Math.round(root.penWidth))
            horizontalAlignment: Text.AlignRight
            font.features: ({
                                "tnum": 1
                            })
            color: Theme.text

            TextMetrics {
                id: widestValue

                font: valueLabel.font
                text: qsTr("%1 px").arg(root.maximum)
            }
        }
    }

    // Outlined, so it reads as a control on touch screens, which show no hover state.
    background: Rectangle {
        implicitWidth: Theme.controlHeight
        implicitHeight: Theme.controlHeight
        radius: Theme.radius
        color: root.down || sizePopup.visible ? Theme.pressed : root.hovered ? Theme.hover :
                                                                               "transparent"

        border.color: root.visualFocus ? Theme.accent : Theme.border
        border.width: root.visualFocus ? 2 : 1
    }

    WheelHandler {
        acceptedModifiers: Qt.NoModifier
        onWheel: event => root.picked(Math.max(root.minimum, Math.min(root.maximum, Math.round(
                                                                          root.penWidth) + Math.sign(
                                                                          event.angleDelta.y))))
    }

    // A narrow strip beside the button: preview on top, a short slider, the value below.
    Popup {
        id: sizePopup

        objectName: "penSizePopup"
        x: root.width + Theme.spacing / 2
        y: 0
        margins: Theme.spacing / 2
        padding: Theme.spacing / 2
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

        background: Rectangle {
            color: Theme.surface
            radius: Theme.radius
            border.color: Theme.border
        }

        contentItem: ColumnLayout {
            spacing: Theme.spacing / 2

            Rectangle {
                objectName: "penSizePreview"
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: 48
                implicitHeight: 48
                clip: true
                radius: Theme.radius / 2
                color: root.paperColor

                Rectangle {
                    anchors.centerIn: parent
                    width: Math.min(root.penWidth, parent.width - 4)
                    height: width
                    radius: width / 2
                    color: root.penColor
                }
            }

            Slider {
                objectName: "penSizeSlider"
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredHeight: 160
                orientation: Qt.Vertical
                from: root.minimum
                to: root.maximum
                stepSize: 1
                value: root.penWidth
                onMoved: root.picked(value)
            }

            Label {
                Layout.alignment: Qt.AlignHCenter
                text: Math.round(root.penWidth)
                font.pixelSize: 12
                font.features: ({
                                    "tnum": 1
                                })
                color: Theme.mutedText
            }
        }
    }
}
