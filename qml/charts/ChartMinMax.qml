import QtQuick
import QtQuick.Controls

import ComponentLibrary

// Daily min/mean/max bars of one data (and the range of a second one), see DeviceChart

Item {
    id: chartMinMax
    anchors.fill: parent

    // series descriptions (see DeviceChart)
    property var spec: null // the data shown by the bars
    property var spec2: null // optional, only its daily range is shown (in percents)
    property var fallback: null // shown instead of 'spec' when it has no records

    property var shown: spec // spec or fallback, depending on the records

    property int widgetWidthTarget: (isPhone ? 48 : 64)
    property int widgetWidth: 48

    // scale of the bars
    property real rangeMin: 0
    property real rangeMax: 100

    property int maxDays: 0 // 0 means 'as many days as the width allows', more days than that can be scrolled
    property int daysVisible: 0

    function computeLayout() {
        var daysFit = Math.max(Math.floor(width / widgetWidthTarget), 1)
        var daysNew = (maxDays > 0) ? maxDays : daysFit
        widgetWidth = Math.floor(width / Math.min(daysNew, daysFit))

        if (daysVisible !== daysNew) {
            daysVisible = daysNew
            return true
        }
        return false
    }

    function loadGraph() {
        if (typeof currentDevice === "undefined" || !currentDevice) return
        //console.log("chartMinMax // loadGraph() >> " + currentDevice)

        computeLayout()
    }

    function updateGraph() {
        if (typeof currentDevice === "undefined" || !currentDevice || !spec) return
        //console.log("chartMinMax // updateGraph() >> " + currentDevice)

        var s = spec
        var hasData = currentDevice.updateChartData_minmax(s.key, spec2 ? spec2.key : "", daysVisible)
        if (!hasData && fallback) {
            s = fallback
            hasData = currentDevice.updateChartData_minmax(s.key, "", daysVisible)
        }
        shown = s

        // the scale follows the values of the period
        var vmin = 999999
        var vmax = -999999
        var days = currentDevice.aioMinMaxData
        for (var i = 0; i < days.length; i++) {
            if (days[i].valueMean < -40) continue
            vmin = Math.min(vmin, days[i].valueMin)
            vmax = Math.max(vmax, days[i].valueMax)
        }

        mmGraph.visible = (vmax >= vmin)
        noDataIndicator.visible = (vmax < vmin)
        if (vmax >= vmin) {
            var pad = Math.max((vmax - vmin) * 0.25, 5 * Math.pow(10, -(s.decimals ?? 1)))
            rangeMin = (vmin >= 0) ? Math.max(vmin - pad, 0) : (vmin - pad)
            rangeMax = vmax + pad
        }
    }

    function updateGraph_resize() {
        if (typeof currentDevice === "undefined" || !currentDevice) return
        //console.log("chartMinMax // updateGraph_resize() >> " + currentDevice)

        if (computeLayout()) updateGraph()
    }

    function updateMaxDays(days) {
        if (maxDays !== days) {
            maxDays = days
            if (computeLayout()) updateGraph()
        }
    }

    onWidthChanged: updateGraph_resize()

    ////////////////////////////////////////////////////////////////////////////

    Connections {
        target: currentDevice

        function onRtGraphUpdated() {
            // new samples can arrive every second or so, a day of data doesn't need that rate
            if (!refreshTimer.running) refreshTimer.start()
        }
    }

    Timer {
        id: refreshTimer
        interval: 5*60*1000
        onTriggered: if (chartMinMax.visible) chartMinMax.updateGraph()
    }

    ////////////////////////////////////////////////////////////////////////////

    Flickable {
        id: mmGraphFlick
        anchors.fill: parent

        contentWidth: mmGraph.width
        contentHeight: height
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        interactive: (contentWidth > width)
        clip: true

        // the most recent days are on the right
        onContentWidthChanged: contentX = Math.max(0, contentWidth - width)
        onWidthChanged: contentX = Math.max(0, contentWidth - width)

        Row {
            id: mmGraph
            height: mmGraphFlick.height
            x: Math.max(0, mmGraphFlick.width - width)

            spacing: 0
            layoutDirection: Qt.LeftToRight

            Repeater {
                model: currentDevice.aioMinMaxData

                ChartMinMaxBar {
                    width: widgetWidth
                    height: mmGraph.height

                    rangeMin: chartMinMax.rangeMin
                    rangeMax: chartMinMax.rangeMax
                    isTemperature: (chartMinMax.shown && chartMinMax.shown.temperature) ?? false
                    isWeight: (chartMinMax.shown && chartMinMax.shown.weight) ?? false
                    valueSuffix: {
                        var s = chartMinMax.shown
                        if (!s) return ""
                        if (s.temperature) return "°"
                        if (s.weight) return (settingsManager.tempUnit === "F") ? "lb" : "kg"
                        return (s.unit ?? "").trim()
                    }
                    valueDecimals: (chartMinMax.shown && chartMinMax.shown.decimals) ?? 1
                    meanThreshold: 5 * Math.pow(10, -valueDecimals)
                    showValue2: (chartMinMax.spec2 !== null && chartMinMax.shown === chartMinMax.spec)
                    barColor: (chartMinMax.shown && chartMinMax.shown.color) ?? Theme.colorGreen
                }
            }
        }
    }

    ////////////////////////////////////////////////////////////////////////////

    ItemNoData {
        id: noDataIndicator
        anchors.centerIn: parent
        visible: false
    }

    ////////////////////////////////////////////////////////////////////////////
}
