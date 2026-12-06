import QtQuick

import ComponentLibrary

// Tap (or drag) a line chart to read the values at a given time.
// Must be a sibling of the ChartView it works on, declared after it.

Item {
    id: chartIndicator
    anchors.fill: parent

    property var chart: null // the ChartView
    property var series: null // the series used to map positions to timestamps
    property string valueText: "" // shown next to the date (if set)

    readonly property bool active: verticalIndicator.visible
    readonly property real timestamp: verticalIndicator.clickedCoordinates ? verticalIndicator.clickedCoordinates.x : 0

    signal updated() // the indicator has been moved, values should be read again
    signal cleared()

    ////////////////////////////////////////////////////////////////////////////

    // 'mouse' is a position in the chart
    function move(mouse, isMoving) {
        if (!chart || !series || series.count <= 0) return

        var first = series.at(0)
        var last = series.at(series.count-1)

        // map mouse position to graph value // mpmp.x is the timestamp
        var mpmp = chart.mapToValue(Qt.point(mouse.x, mouse.y), series)
        var xxx = mouse.x

        if (isMoving) {
            // dragging outside the graph area?
            if (mpmp.x < first.x) {
                xxx = chart.mapToPosition(first, series).x
                mpmp.x = first.x
            }
            if (mpmp.x > last.x) {
                xxx = chart.mapToPosition(last, series).x
                mpmp.x = last.x
            }
        } else {
            // did we clicked outside the graph area?
            if (mpmp.x < first.x || mpmp.x > last.x) {
                reset()
                return
            }
        }

        // indicators is now visible
        dateIndicator.visible = true
        verticalIndicator.visible = true
        verticalIndicator.x = xxx + chart.x
        verticalIndicator.clickedCoordinates = mpmp

        // update the indicator data
        refresh()
    }

    function reset() {
        var wasActive = verticalIndicator.visible

        dateIndicator.visible = false
        verticalIndicator.visible = false
        verticalIndicator.clickedCoordinates = null

        if (wasActive) cleared()
    }

    function refresh() {
        if (!verticalIndicator.visible) return

        // set date & time
        var date = new Date(verticalIndicator.clickedCoordinates.x)
        var date_string = date.toLocaleDateString(Qt.locale(), Locale.ShortFormat)
        //: "at" is used for DATE at HOUR
        var time_string = qsTr("at") + " " + UtilsNumber.padNumber(date.getHours(), 2) + ":" + UtilsNumber.padNumber(date.getMinutes(), 2)
        dateIndicator.text = date_string + " " + time_string

        updated()
    }

    // Value of a series under the indicator (linear interpolation between records)
    function valueAt(s) {
        if (!s || s.count <= 0 || !verticalIndicator.visible) return -99

        var x = verticalIndicator.clickedCoordinates.x
        var lo = 0
        var hi = s.count - 1
        if (x <= s.at(lo).x) return s.at(lo).y
        if (x >= s.at(hi).x) return s.at(hi).y

        while (hi - lo > 1) {
            var mid = (lo + hi) >> 1
            if (s.at(mid).x <= x) lo = mid
            else hi = mid
        }

        var p0 = s.at(lo)
        var p1 = s.at(hi)
        if (p1.x === p0.x) return p0.y
        return (p0.y + (x - p0.x) * ((p1.y - p0.y) / (p1.x - p0.x)))
    }

    onWidthChanged: reset()

    ////////////////////////////////////////////////////////////////////////////

    MouseArea {
        id: clickableGraphArea

        // the chart, but not where it overflows this item (its margins are negative)
        x: chartIndicator.chart ? Math.max(chartIndicator.chart.x, 0) : 0
        y: chartIndicator.chart ? Math.max(chartIndicator.chart.y, 0) : 0
        width: chartIndicator.chart ? Math.min(chartIndicator.chart.x + chartIndicator.chart.width, chartIndicator.width) - x : 0
        height: chartIndicator.chart ? Math.min(chartIndicator.chart.y + chartIndicator.chart.height, chartIndicator.height) - y : 0

        enabled: chartIndicator.chart && chartIndicator.chart.visible
        acceptedButtons: (Qt.LeftButton | Qt.RightButton)

        onClicked: (mouse) => {
            if (mouse.button === Qt.LeftButton) {
                chartIndicator.move(mapToItem(chartIndicator.chart, mouse.x, mouse.y), false)
                mouse.accepted = true
            }
            else if (mouse.button === Qt.RightButton) {
                chartIndicator.reset()
            }
        }
    }

    ////////////////

    Rectangle {
        id: verticalIndicator
        anchors.top: parent.top
        anchors.topMargin: 0

        // down to the time axis
        height: chartIndicator.chart ? (chartIndicator.chart.y + chartIndicator.chart.plotArea.y + chartIndicator.chart.plotArea.height) : parent.height

        width: 2
        visible: false
        opacity: 0.66
        color: Theme.colorSubText

        property var clickedCoordinates: null

        Behavior on x { NumberAnimation { id: vanim; duration: 333; easing.type: Easing.InOutCubic; } }

        MouseArea {
            id: verticalIndicatorArea
            anchors.fill: parent
            anchors.margins: isMobile ? -24 : -8

            propagateComposedEvents: true
            hoverEnabled: false

            onReleased: {
                if (typeof (plantSensorPages) !== "undefined") plantSensorPages.interactive = isPhone
                vanim.duration = 266
            }
            onPositionChanged: (mouse) => {
                if (typeof (plantSensorPages) !== "undefined") {
                    // So we don't swipe pages as we drag the indicator
                    plantSensorPages.interactive = false
                }
                vanim.duration = 16

                var mouseMapped = mapToItem(chartIndicator.chart, mouse.x, mouse.y)
                chartIndicator.move(mouseMapped, true)
                mouse.accepted = true
            }
        }

        onXChanged: {
            if (isPhone) return // verticalIndicator default to middle
            if (isTablet) return // verticalIndicator default to middle

            var direction = "middle"
            if (verticalIndicator.x > dateIndicator.width + 48)
                direction = "right"
            else if (chartIndicator.width - verticalIndicator.x > dateIndicator.width + 48)
                direction = "left"

            if (direction === "middle") {
                // date indicator is too big, center on screen
                indicators.columns = 2
                indicators.state = "reanchoredmid"
                indicators.layoutDirection = "LeftToRight"
            } else {
                // date indicator is positioned next to the vertical indicator
                indicators.columns = 1
                if (direction === "left") {
                    indicators.state = "reanchoredleft"
                    indicators.layoutDirection = "LeftToRight"
                } else {
                    indicators.state = "reanchoredright"
                    indicators.layoutDirection = "RightToLeft"
                }
            }
        }
    }

    ////////////////

    Grid {
        id: indicators
        anchors.top: parent.top
        anchors.topMargin: isPhone ? 16 : 20
        anchors.leftMargin: isPhone ? 20 : 24
        anchors.rightMargin: isPhone ? 20 : 24
        anchors.horizontalCenter: parent.horizontalCenter

        spacing: 32
        layoutDirection: "LeftToRight"
        columns: 2
        rows: 2

        transitions: Transition { AnchorAnimation { duration: 133; } }

        states: [
            State {
                name: "reanchoredmid"
                AnchorChanges {
                    target: indicators
                    anchors.right: undefined
                    anchors.left: undefined
                    anchors.horizontalCenter: parent.horizontalCenter
                }
            },
            State {
                name: "reanchoredleft"
                AnchorChanges {
                    target: indicators
                    anchors.horizontalCenter: undefined
                    anchors.right: undefined
                    anchors.left: verticalIndicator.right
                }
            },
            State {
                name: "reanchoredright"
                AnchorChanges {
                    target: indicators
                    anchors.horizontalCenter: undefined
                    anchors.left: undefined
                    anchors.right: verticalIndicator.right
                }
            }
        ]

        Text {
            id: dateIndicator

            visible: false
            font.pixelSize: 15
            font.bold: true
            color: Theme.colorSubText

            Rectangle {
                anchors.fill: parent
                anchors.topMargin: -8
                anchors.leftMargin: -12
                anchors.rightMargin: -12
                anchors.bottomMargin: -8

                z: -1
                radius: 4
                color: Theme.colorForeground
                border.width: Theme.componentBorderWidth
                border.color: Theme.colorSeparator
            }
        }

        Text {
            id: dataIndicator

            visible: (dateIndicator.visible && text)
            text: chartIndicator.valueText
            font.pixelSize: 15
            font.bold: true
            color: Theme.colorSubText

            Rectangle {
                anchors.fill: parent
                anchors.topMargin: -8
                anchors.leftMargin: -12
                anchors.rightMargin: -12
                anchors.bottomMargin: -8

                z: -1
                radius: 4
                color: Theme.colorForeground
                border.width: Theme.componentBorderWidth
                border.color: Theme.colorSeparator
            }
        }
    }

    ////////////////

    MouseArea {
        anchors.fill: indicators
        anchors.margins: -8
        enabled: dateIndicator.visible
        onClicked: chartIndicator.reset()
    }

    ////////////////////////////////////////////////////////////////////////////
}
