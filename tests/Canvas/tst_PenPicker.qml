pragma ComponentBehavior: Bound

import QtQuick
import QtTest

import App.Canvas

TestCase {
    id: testCase

    name: "PenPicker"
    width: 400
    height: 400
    visible: true
    when: windowShown

    Component {
        id: pickerComponent

        PenPicker {
            penWidth: 4
            penColor: "black"
            paperColor: "white"
            minimum: 1
            maximum: 72
            penStyle: Canvas.StrokeStyle.Pen
        }
    }

    SignalSpy {
        id: widthSpy

        signalName: "widthPicked"
    }

    SignalSpy {
        id: styleSpy

        signalName: "stylePicked"
    }

    function init(): void {
        failOnWarning(/.?/);
        widthSpy.clear();
        styleSpy.clear();
    }

    function openedPicker(): PenPicker {
        const picker = createTemporaryObject(pickerComponent, testCase);
        widthSpy.target = picker;
        styleSpy.target = picker;
        mouseClick(picker);
        tryCompare(findChild(picker, "penPopup"), "opened", true);
        return picker;
    }

    function test_tapOpensAVerticalSlider(): void {
        const picker = openedPicker();
        const slider = findChild(picker, "penSizeSlider");

        compare(slider.orientation, Qt.Vertical);
        mouseClick(slider, slider.width / 2, slider.topPadding);

        compare(widthSpy.count, 1);
        compare(widthSpy.signalArguments[0][0], picker.maximum);
    }

    function test_previewShowsThePenWidth(): void {
        const picker = openedPicker();
        const preview = findChild(picker, "penSizePreview");

        compare(preview.children[0].width, picker.penWidth);
    }

    function test_tilesPickAStyle(): void {
        const picker = openedPicker();
        const ink = findChild(picker, "penStyleInk");
        const pen = findChild(picker, "penStylePen");
        verify(pen.checked);
        verify(!ink.checked);

        mouseClick(ink);

        compare(styleSpy.count, 1);
        compare(styleSpy.signalArguments[0][0], Canvas.StrokeStyle.Ink);
    }
}
