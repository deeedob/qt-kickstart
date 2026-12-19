pragma ComponentBehavior: Bound

import QtQuick
import QtTest

import App.Canvas

TestCase {
    id: testCase

    name: "PenSizePicker"
    width: 400
    height: 400
    visible: true
    when: windowShown

    Component {
        id: pickerComponent

        PenSizePicker {
            penWidth: 4
            penColor: "black"
            paperColor: "white"
            minimum: 1
            maximum: 72
        }
    }

    SignalSpy {
        id: pickedSpy

        signalName: "picked"
    }

    function init(): void {
        failOnWarning(/.?/);
        pickedSpy.clear();
    }

    function openedPicker(): PenSizePicker {
        const picker = createTemporaryObject(pickerComponent, testCase);
        pickedSpy.target = picker;
        mouseClick(picker);
        tryCompare(findChild(picker, "penSizePopup"), "opened", true);
        return picker;
    }

    function test_tapOpensAVerticalSlider(): void {
        const picker = openedPicker();
        const slider = findChild(picker, "penSizeSlider");

        compare(slider.orientation, Qt.Vertical);
        mouseClick(slider, slider.width / 2, slider.topPadding);

        compare(pickedSpy.count, 1);
        compare(pickedSpy.signalArguments[0][0], picker.maximum);
    }

    function test_previewShowsThePenWidth(): void {
        const picker = openedPicker();
        const preview = findChild(picker, "penSizePreview");

        compare(preview.children[0].width, picker.penWidth);
    }
}
