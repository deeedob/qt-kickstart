pragma ComponentBehavior: Bound
pragma Translator: CanvasPage

import QtQuick
import QtQuick.Layouts

import App.Canvas
import App.Controls

// Shows the pen; a tap opens a compact panel to pick its style and, on a vertical slider, its
// width, each with a preview of the stroke.
ToolButton {
    id: root

    required property real penWidth
    required property color penColor
    required property color paperColor
    required property int minimum
    required property int maximum
    required property int penStyle
    signal widthPicked(real width)
    signal stylePicked(int style)

    objectName: "penButton"
    text: qsTr("Pen")
    showToolTip: !penPopup.visible
    onClicked: penPopup.open()

    component StyleTile: AbstractButton {
        id: tile

        required property int tileStyle

        implicitWidth: 52
        implicitHeight: 40
        checked: root.penStyle === tile.tileStyle
        onClicked: root.stylePicked(tile.tileStyle)

        contentItem: StrokeItem {
            preview: true
            penStyle: tile.tileStyle
            penWidth: 6
            penColor: root.penColor
        }

        background: Rectangle {
            radius: Theme.radius / 2
            color: root.paperColor
            border.width: tile.checked || tile.visualFocus ? 2 : 1
            border.color: tile.checked || tile.visualFocus ? Theme.accent : Theme.border
        }

        ToolTip {
            text: tile.text
            visible: tile.hovered
            delay: 600
        }
    }

    contentItem: RowLayout {
        spacing: Theme.spacing / 2

        // Thicker as the pen widens, up to the most the icon space shows.
        StrokeItem {
            implicitWidth: Theme.iconSize
            implicitHeight: Theme.iconSize
            preview: true
            penStyle: root.penStyle
            penWidth: 1.5 + (5 * (root.penWidth - root.minimum) / (root.maximum - root.minimum))
            penColor: Theme.text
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
        color: root.down || penPopup.visible ? Theme.pressed : root.hovered ? Theme.hover :
                                                                              "transparent"

        border.color: root.visualFocus ? Theme.accent : Theme.border
        border.width: root.visualFocus ? 2 : 1
    }

    WheelHandler {
        acceptedModifiers: Qt.NoModifier
        onWheel: event => root.widthPicked(Math.max(root.minimum, Math.min(root.maximum, Math.round(
                                                                               root.penWidth)
                                                                           + Math.sign(
                                                                               event.angleDelta.y))))
    }

    // Beside the button: the styles on the left; preview, a short slider and the value right.
    Popup {
        id: penPopup

        objectName: "penPopup"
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

        contentItem: RowLayout {
            spacing: Theme.spacing / 2

            ColumnLayout {
                objectName: "penStyles"
                Layout.alignment: Qt.AlignTop
                spacing: Theme.spacing / 2

                StyleTile {
                    objectName: "penStylePen"
                    tileStyle: Canvas.StrokeStyle.Pen
                    text: qsTr("Pen")
                }

                StyleTile {
                    objectName: "penStyleInk"
                    tileStyle: Canvas.StrokeStyle.Ink
                    text: qsTr("Ink")
                }

                StyleTile {
                    objectName: "penStyleCalligraphy"
                    tileStyle: Canvas.StrokeStyle.Calligraphy
                    text: qsTr("Calligraphy")
                }
            }

            ColumnLayout {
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
                    onMoved: root.widthPicked(value)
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
}
