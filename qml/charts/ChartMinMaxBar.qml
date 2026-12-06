import QtQuick

import ComponentLibrary

Item {
    id: chartMinMaxBar
    implicitWidth: 32
    implicitHeight: 128

    property int www: 20

    // scale and format of the values, set by the chart
    property real rangeMin: 0
    property real rangeMax: 100
    property bool isTemperature: true
    property bool isWeight: false // kg, shown in lb with the imperial units
    property string valueSuffix: "°"
    property int valueDecimals: 1
    property real meanThreshold: 0.5 // the mean is only shown if min and max are this far apart
    property bool showValue2: false // the range of the second value (humidity), in percents
    property color barColor: Theme.colorGreen

    Component.onCompleted: {
        setTemp()
        computeSize()
    }

    Connections {
        target: settingsManager
        function onTempUnitChanged() { setTemp() }
    }

    onHeightChanged: computeSize()
    onRangeMinChanged: computeSize()
    onRangeMaxChanged: computeSize()

    function computeSize() {
        if (typeof modelData === "undefined" || !modelData) return

        if (modelData.valueMean < -40) {
            rectangle_temp.visible = false
            rectangle_water_low.visible = false
            rectangle_water_high.visible = false
        } else {
            var base = containerbar.height
            var base2 = containerbar.height - rectangle_temp_mean.height
            var h = UtilsNumber.normalize(modelData.valueMax, rangeMin, rangeMax)
            var m = UtilsNumber.normalize(modelData.valueMean, rangeMin, rangeMax)
            var l = UtilsNumber.normalize(modelData.valueMin, rangeMin, rangeMax)

            rectangle_temp.visible = true
            rectangle_temp.y = base - (base * h)
            rectangle_temp.height = ((base * h) - (base * l))

            var isTiny = (rectangle_temp.height < www)
            if (isTiny) {
                rectangle_temp.y -= (www - rectangle_temp.height) / 2
                rectangle_temp.height = www
            }

            // a bar at its minimum size has no room to position the mean
            rectangle_temp_mean.visible = (!isTiny && (modelData.valueMax - modelData.valueMin) > meanThreshold)
            rectangle_temp_mean.y = base2 - ((base2) * m) - rectangle_temp.y

            if ((modelData.valueMax === modelData.valueMin && modelData.value2Max === modelData.value2Min)) {
                text_temp_low.visible = false
                rectangle_water_low.visible = false
            } else {
                text_temp_low.visible = true
                rectangle_water_low.visible = showValue2 && modelData.value2Min > -40
            }
            rectangle_water_high.visible = showValue2 && modelData.value2Max > -40
        }
    }

    function setTemp() {
        if (typeof modelData === "undefined" || !modelData) return

        var th = modelData.valueMax
        var tl = modelData.valueMin

        if (isTemperature && settingsManager.tempUnit === "F") {
            th = UtilsNumber.tempCelsiusToFahrenheit(modelData.valueMax)
            tl = UtilsNumber.tempCelsiusToFahrenheit(modelData.valueMin)
        }
        if (isWeight && settingsManager.tempUnit === "F") {
            th = modelData.valueMax * 2.20462
            tl = modelData.valueMin * 2.20462
        }

        text_temp_high.text = th.toFixed(valueDecimals) + valueSuffix
        text_temp_low.text = tl.toFixed(valueDecimals) + valueSuffix
    }

    ////////////////////////////////////////////////////////////////////////////

    Rectangle {
        id: background
        anchors.fill: parent
        color: (index % 2 === 0) ? Theme.colorBackground : Theme.colorForeground
    }

    Loader { // 'no data' indicator
        anchors.bottom: dayoftheweek.top
        anchors.bottomMargin: 12
        anchors.horizontalCenter: parent.horizontalCenter

        active: (modelData.valueMean < -40)
        asynchronous: true

        sourceComponent: IconSvg {
            width: 20; height: 20;
            color: Theme.colorSubText
            source: "qrc:/IconLibrary/material-symbols/bluetooth_disabled.svg"
        }
    }

    Text {
        id: dayoftheweek
        anchors.bottom: parent.bottom
        anchors.bottomMargin: isPhone ? 10 : 12
        anchors.horizontalCenter: parent.horizontalCenter

        text: modelData.day
        textFormat: Text.PlainText
        font.pixelSize: Theme.fontSizeContent
        font.bold: modelData.today
        color: Theme.colorText
    }

    ////////////////////////////////////////////////////////////////////////////

    Item {
        id: containerbar
        width: parent.width
        anchors.top: parent.top
        anchors.topMargin: 24
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 56

        Rectangle {
            id: rectangle_temp
            anchors.horizontalCenter: parent.horizontalCenter

            width: www
            height: 0
            radius: 16

            color: chartMinMaxBar.barColor
            opacity: 0.9

            border.color: Qt.darker(color, 1.05)
            border.width: 2

            Rectangle {
                id: rectangle_temp_mean
                width: UtilsNumber.alignTo(www*0.666, 2)
                height: width
                radius: width
                anchors.horizontalCenter: parent.horizontalCenter
                color: "white"
                opacity: 0.9
            }

            Text {
                id: text_temp_high
                anchors.bottom: parent.top
                anchors.bottomMargin: 8
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.horizontalCenterOffset: 2

                color: Theme.colorSubText
                font.pixelSize: Theme.fontSizeContentVerySmall
            }

            Text {
                id: text_temp_low
                anchors.top: parent.bottom
                anchors.topMargin: 8
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.horizontalCenterOffset: 2

                color: Theme.colorSubText
                font.pixelSize: Theme.fontSizeContentVerySmall
            }
        }

        ////////

        Rectangle {
            id: rectangle_water_high
            width: 32
            height: 32
            radius: 16
            anchors.bottom: rectangle_temp.top
            anchors.bottomMargin: 32
            anchors.horizontalCenter: parent.horizontalCenter

            color: Theme.colorBlue
            opacity: 0.9

            border.color: Qt.darker(color, 1.1)
            border.width: 2

            Row {
                anchors.centerIn: parent

                Text {
                    id: element_water_high
                    anchors.verticalCenter: parent.verticalCenter
                    color: "white"
                    text: modelData.value2Max.toFixed(0)
                    font.pixelSize: Theme.fontSizeContentVerySmall
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    color: "white"
                    text: "%"
                    font.pixelSize: 8
                }
            }
        }

        Rectangle {
            id: rectangle_water_low
            width: 32
            height: 32
            radius: 16
            anchors.top: rectangle_temp.bottom
            anchors.topMargin: 32
            anchors.horizontalCenter: parent.horizontalCenter

            color: Theme.colorBlue
            opacity: 0.9

            border.color: Qt.darker(color, 1.1)
            border.width: 2

            Row {
                anchors.centerIn: parent

                Text {
                    id: text_water_low
                    anchors.verticalCenter: parent.verticalCenter
                    color: "white"
                    text: modelData.value2Min.toFixed(0)
                    font.pixelSize: Theme.fontSizeContentVerySmall
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    color: "white"
                    text: "%"
                    font.pixelSize: 8
                }
            }
        }
    }
}
