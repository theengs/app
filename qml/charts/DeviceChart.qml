import QtQuick
import QtCharts

import ComponentLibrary

// The graph of every device screen: curves over an interval (realtime or days), or
// the daily min/max of one of them, with a tap/drag indicator to read the values.
//
// The screen describes its data with 'series', one object per curve:
//   key          data key, as named by Home Assistant (see DeviceSensor::getChartColumn())
//   color        curve color
//   unit         appended to the value in the indicator (ex: " V", "%")
//   decimals     of the value in the indicator and on the min/max bars (default: 1)
//   temperature  the value is a temperature, shown in the unit set by the user
//   weight       the value is a weight in kg, shown in lb with the imperial units
//   bounds       [min, max], the axis never goes beyond them
//   fixed        the axis is 'bounds', whatever the values
//   range        [min, max] the axis always covers, it grows when the values go beyond
//   headroom     extra space above the curve, as a part of its range (to keep a curve low)
//   group        curves of the same group share one scale (ex: the probes of a thermometer)
//   axis         "left" (default) or "right": the side where the scale of this curve is shown
//                (several "right" curves get chips to choose the one whose scale is shown)
//   name         shown on the chips
//   withBands    the scale covers the 'bands' too (battery presets)
//   fallbackFor  key of a curve that is shown instead of this one when it has values
//   events       the values are events (weigh-ins): no gaps, no min/max band
//
// Over days, a curve is the mean of each saved slot, with the band of their min/max behind it,
// and it is broken where data is missing for a while.
//
// and the periods it can be shown over with 'intervals':
//   { txt: "realtime", rt: 60 } the live values of the last 60 minutes
//   { txt: "week", days: 7 }    the records of the last 7 days

Item {
    id: deviceChart

    property var series: []
    property var intervals: []
    property int currentInterval: 0

    property string graphFamily: "" // for the "lines" or "minmax" setting, see SettingsManager
    property string minmaxKey: "" // the data of the min/max bars ("" for no min/max view)
    property string minmaxKey2: "" // its companion, shown as a daily range (humidity)

    // ranges highlighted on the scale of the first curve: { min, max, color, opacity }
    // (a range with min === max is drawn as a line)
    property var bands: []

    property bool indicatorText: true // show the values next to the date of the indicator

    signal indicatorMoved(var values) // value of each curve under the indicator, by key
    signal indicatorCleared()

    ////////////////////////////////////////////////////////////////////////////

    readonly property var interval: (currentInterval >= 0 && currentInterval < intervals.length) ? intervals[currentInterval] : null
    readonly property bool isRealtime: (interval !== null && (interval.rt ?? 0) > 0)
    readonly property int days: (interval !== null) ? (interval.days ?? 0) : 0

    readonly property string graphMode: settingsManager.graphModes[graphFamily] ?? "lines"
    // daily min/max needs more than a day
    readonly property bool isMinMax: (graphMode === "minmax" && minmaxKey !== "" && days >= 7)

    // intervals, as the SelectorMenu model
    property alias intervalModel: intervalModel
    ListModel { id: intervalModel }

    onIntervalsChanged: {
        intervalModel.clear()
        for (var i = 0; i < intervals.length; i++) {
            intervalModel.append({ idx: i, txt: intervals[i].txt, src: "", sz: 16 })
        }
    }

    ////////////////////////////////////////////////////////////////////////////

    // set up the curves for the current device
    function load() {
        if (typeof currentDevice === "undefined" || !currentDevice) return

        indicator.reset()
        clearSegments()

        for (var i = 0; i < pool.length; i++) {
            var s = pool[i]
            var spec = (i < series.length) ? series[i] : null

            s.clear()
            s.name = spec ? spec.key : ""
            s.visible = (spec !== null)
            if (spec) s.color = spec.color
        }

        update()
    }

    // refresh the values
    function update() {
        // not through 'interval', 'days'... from a change handler, these bindings may not be updated yet
        var itv = (currentInterval >= 0 && currentInterval < intervals.length) ? intervals[currentInterval] : null
        if (typeof currentDevice === "undefined" || !currentDevice || !itv) return

        var rt = itv.rt ?? 0
        var d = itv.days ?? 0

        if (rt > 0 && currentDevice.realtimeWindow !== rt) currentDevice.realtimeWindow = rt

        if (graphMode === "minmax" && minmaxKey !== "" && d >= 7) {
            if (minmaxLoader.status === Loader.Ready) {
                minmaxLoader.item.updateMaxDays(d)
                minmaxLoader.item.updateGraph()
            }
            return
        }

        var active = []
        for (var i = 0; i < series.length; i++) active.push(pool[i])
        if (rt <= 0) {
            // the min/max of each slot, for the bands
            for (i = 0; i < series.length; i++) {
                if (series[i].events) continue
                lows[i].name = series[i].key + "|min"
                highs[i].name = series[i].key + "|max"
                active.push(lows[i], highs[i])
            }
        }

        var ranges = (rt > 0) ? currentDevice.getChartData_realtime(axisTime, active)
                              : currentDevice.getChartData_history(axisTime, active, d)

        // the axes cover the bands too
        if (rt <= 0) {
            for (i = 0; i < series.length; i++) {
                var rg = ranges[series[i].key]
                if (rg === undefined || series[i].events) continue
                for (var j = 0; j < lows[i].count; j++) rg[0] = Math.min(rg[0], lows[i].at(j).y)
                for (j = 0; j < highs[i].count; j++) rg[1] = Math.max(rg[1], highs[i].at(j).y)
                ranges[series[i].key] = rg
            }
        }

        // a fallback curve is only shown when the curve it stands for has no values
        for (i = 0; i < series.length; i++) {
            var fb = series[i].fallbackFor
            if (fb && ranges[fb] !== undefined) {
                pool[i].clear()
                delete ranges[series[i].key]
            }
        }

        var count = 0
        for (i = 0; i < series.length; i++) {
            pool[i].visible = (pool[i].count > 0)
            count = Math.max(count, pool[i].count)
        }

        updateAxes(ranges)

        hasData = (count > 0)
        // a lone record is always shown, the others as long as they can be told apart
        showDots = (count === 1) || (settingsManager.graphShowDots && count * 4 <= chart.plotArea.width)

        // realtime: the curves are drawn as they are, otherwise by segments
        var slotMs = ((d <= 1) ? currentDevice.chartResolution : 3600) * 1000
        updateSegments(rt <= 0, slotMs)

        // the curves under the indicator may have changed
        indicator.refresh()
    }

    // drawn curves, created by updateSegments()
    property var segments: []

    function clearSegments() {
        for (var i = 0; i < segments.length; i++) chart.removeSeries(segments[i])
        segments = []
    }

    // Draw each curve as segments, broken where slots are missing, with their min/max band behind
    function updateSegments(enabled, slotMs) {
        clearSegments()

        for (var i = 0; i < series.length; i++) {
            pool[i].color = enabled ? "transparent" : series[i].color
        }
        if (!enabled) return

        var created = []
        var lines = []
        for (i = 0; i < series.length; i++) {
            var s = pool[i]
            if (!s.visible || s.count <= 0) continue
            var spec = series[i]

            // runs of points without a gap: more than 6 slots apart (30 minutes over a day, 6 hours
            // over longer periods, a phone can miss a few slots), and 4 times the usual spacing
            // (the history saved before the slots is sparse but regular)
            var steps = []
            for (var j = 1; j < s.count; j++) steps.push(s.at(j).x - s.at(j-1).x)
            steps.sort(function(a, b) { return a - b })
            var usual = steps.length ? steps[Math.floor(steps.length / 2)] : 0
            var gap = Math.max(slotMs * 6, usual * 4)

            var runs = []
            var start = 0
            for (j = 1; j <= s.count; j++) {
                if (j === s.count || (!spec.events && s.at(j).x - s.at(j-1).x > gap)) {
                    runs.push([start, j])
                    start = j
                }
            }

            for (var k = 0; k < runs.length; k++) {
                var first = s.at(runs[k][0]).x
                var last = s.at(runs[k][1] - 1).x

                // band first, so that it stays under the curves
                if (!spec.events && lows[i].count > 0) {
                    var area = chart.createSeries(ChartView.SeriesTypeArea, "", axisTime, axes[i])
                    var lower = Qt.createQmlObject("import QtCharts; LineSeries {}", area)
                    for (j = 0; j < highs[i].count; j++) {
                        var h = highs[i].at(j)
                        if (h.x >= first && h.x <= last) area.upperSeries.append(h.x, h.y)
                    }
                    for (j = 0; j < lows[i].count; j++) {
                        var l = lows[i].at(j)
                        if (l.x >= first && l.x <= last) lower.append(l.x, l.y)
                    }
                    area.lowerSeries = lower
                    area.color = Qt.alpha(spec.color, (spec.axis === "right" && spec.key !== rightKey) ? 0.07 : 0.2)
                    area.borderWidth = 0
                    area.borderColor = "transparent"
                    created.push(area)
                }

                lines.push({ index: i, from: runs[k][0], to: runs[k][1] })
            }
        }

        // the curve whose scale is shown on the right goes on top
        lines.sort((x, y) => (series[x.index].key === rightKey) - (series[y.index].key === rightKey))
        for (k = 0; k < lines.length; k++) {
            var src = pool[lines[k].index]
            var line = chart.createSeries(ChartView.SeriesTypeLine, "", axisTime, axes[lines[k].index])
            for (j = lines[k].from; j < lines[k].to; j++) line.append(src.at(j).x, src.at(j).y)
            var faded = (series[lines[k].index].axis === "right" && series[lines[k].index].key !== rightKey)
            line.color = faded ? Qt.alpha(series[lines[k].index].color, 0.35) : series[lines[k].index].color
            line.width = 2
            // a lone point would not show without its dot
            line.pointsVisible = showDots || (lines[k].to - lines[k].from === 1)
            created.push(line)
        }

        segments = created
    }

    // Values in the unit shown: fahrenheit for a temperature and pounds for a weight, if set
    function toShown(spec, v) {
        if (spec.temperature === true && isFahrenheit) return UtilsNumber.tempCelsiusToFahrenheit(v)
        if (spec.weight === true && isFahrenheit) return v * 2.20462
        return v
    }
    function fromShown(spec, v) {
        if (spec.temperature === true && isFahrenheit) return (v - 32) * 5 / 9
        if (spec.weight === true && isFahrenheit) return v / 2.20462
        return v
    }

    // Round range in the unit shown: {min, max, ticks, step}
    function niceRange(lo, hi, spec) {
        var a = toShown(spec, lo)
        var b = toShown(spec, hi)
        if (!(b > a)) b = a + 1
        var rough = (b - a) / 4
        var mag = Math.pow(10, Math.floor(Math.log10(rough)))
        var step = mag * 10
        for (const m of [1, 2, 2.5, 5, 10]) { if (m * mag >= rough) { step = m * mag; break } }
        var nmin = Math.floor(a / step + 1e-9) * step
        var nmax = Math.ceil(b / step - 1e-9) * step
        return { min: nmin, max: nmax, ticks: Math.round((nmax - nmin) / step) + 1, step: step }
    }

    // the curve whose scale is shown on the right (chosen with the chips)
    property string rightKey: ""
    readonly property var rightKeys: {
        var keys = []
        for (var i = 0; i < series.length; i++) if (series[i].axis === "right") keys.push(series[i].key)
        return keys
    }
    onRightKeysChanged: if (rightKeys.indexOf(rightKey) < 0) rightKey = (rightKeys.length > 0) ? rightKeys[0] : ""
    onRightKeyChanged: update()

    function updateAxes(ranges) {
        // ranges of the groups of curves sharing a scale
        var groups = {}
        for (var i = 0; i < series.length; i++) {
            var r = ranges[series[i].key]
            if (r === undefined) continue
            var g = series[i].group ?? series[i].key
            if (groups[g] === undefined) groups[g] = [r[0], r[1]]
            else groups[g] = [Math.min(groups[g][0], r[0]), Math.max(groups[g][1], r[1])]
        }

        var nice = []
        for (i = 0; i < series.length; i++) {
            var spec = series[i]
            var bounds = spec.bounds ?? [-999999, 999999]
            var gr = groups[spec.group ?? spec.key]
            if (gr !== undefined && spec.withBands) {
                for (const band of bands) {
                    if (band.max > band.min) gr = [Math.min(gr[0], band.min), Math.max(gr[1], band.max)]
                }
            }

            var lo, hi
            if (spec.fixed || (gr === undefined && !spec.range)) {
                lo = bounds[0]
                hi = bounds[1]
            } else if (spec.range) {
                // the values beyond the range get a margin
                lo = spec.range[0]
                hi = spec.range[1]
                if (gr !== undefined) {
                    var m = (hi - lo) * 0.05
                    if (gr[0] < lo) lo = gr[0] - m
                    if (gr[1] > hi) hi = gr[1] + m
                }
            } else {
                var span = Math.max(gr[1] - gr[0], Math.abs(gr[1]) * 0.05, Math.pow(10, -(spec.decimals ?? 1)))
                lo = gr[0] - span * 0.1
                hi = gr[1] + span * (0.1 + (spec.headroom ?? 0))
            }
            lo = Math.max(lo, bounds[0])
            hi = Math.min(hi, bounds[1])

            // round values, in the unit shown, then back to the unit of the data
            var n = niceRange(lo, hi, spec)
            axes[i].min = fromShown(spec, n.min)
            axes[i].max = fromShown(spec, n.max)
            nice.push(n)
        }

        // the scales shown: the first curve with data on the left, the chosen one on the right
        var left = -1
        var right = -1
        for (i = 0; i < series.length; i++) {
            if (pool[i].count <= 0 || !pool[i].visible) continue
            if (series[i].axis === "right") { if (series[i].key === rightKey || right < 0) right = i }
            else if (left < 0) left = i
        }
        showLabels(axisLeft, left, nice)
        showLabels(axisRight, right, nice)
    }

    // unit shown on an axis
    function unitShown(spec) {
        if (spec.temperature === true) return isFahrenheit ? qsTr("°F") : qsTr("°C")
        if (spec.weight === true) return isFahrenheit ? qsTr("lb") : qsTr("kg")
        return (spec.unit ?? "").trim()
    }
    property string leftUnit: ""
    property string rightUnit: ""

    function showLabels(labelAxis, i, nice) {
        labelAxis.visible = (i >= 0)
        if (labelAxis === axisLeft) leftUnit = (i >= 0) ? unitShown(series[i]) : ""
        else rightUnit = (i >= 0) ? unitShown(series[i]) : ""
        if (i < 0) return
        var n = nice[i]
        labelAxis.min = n.min
        labelAxis.max = n.max
        labelAxis.tickCount = n.ticks
        labelAxis.labelFormat = (n.step >= 1) ? "%.0f" : ((n.step >= 0.1) ? "%.1f" : "%.2f")
        labelAxis.labelsColor = series[i].color
    }

    // text of a value, in the unit set by the user
    function formatValue(spec, value) {
        var decimals = spec.decimals ?? 1
        if (spec.temperature) {
            if (settingsManager.tempUnit === "F") return UtilsNumber.tempCelsiusToFahrenheit(value).toFixed(decimals) + qsTr("°F")
            return value.toFixed(decimals) + qsTr("°C")
        }
        if (spec.weight) {
            if (settingsManager.tempUnit === "F") return (value * 2.20462).toFixed(decimals) + " lb"
            return value.toFixed(decimals) + " kg"
        }
        return value.toFixed(decimals) + (spec.unit ?? "")
    }

    function isIndicator() { return indicator.active }
    function resetIndicator() { indicator.reset() }

    onCurrentIntervalChanged: {
        indicator.reset()
        update()
    }
    onIsMinMaxChanged: {
        indicator.reset()
        update()
    }

    ////////////////////////////////////////////////////////////////////////////

    Connections {
        target: currentDevice

        function onRtGraphUpdated() {
            // realtime: new samples can arrive every second, history: the records are minutes apart
            if (deviceChart.isMinMax || !deviceChart.visible) return
            if (!refreshTimer.running) {
                refreshTimer.interval = deviceChart.isRealtime ? 1000 : 10000
                refreshTimer.start()
            }
        }
        function onRtGraphCleaned() {
            if (deviceChart.isRealtime) deviceChart.update()
        }
    }

    Timer {
        id: refreshTimer
        onTriggered: deviceChart.update()
    }

    ////////////////////////////////////////////////////////////////////////////

    property bool isFahrenheit: (settingsManager.tempUnit === "F")
    onIsFahrenheitChanged: update()
    property bool hasData: true
    property bool showDots: false
    property color legendColor: Qt.rgba(Theme.colorSubText.r, Theme.colorSubText.g, Theme.colorSubText.b, 0.8)

    component ChartAxis: ValueAxis {
        visible: false; gridVisible: false;
        labelsFont.pixelSize: Theme.fontSizeContentSmall-1; labelsColor: deviceChart.legendColor;
        color: deviceChart.legendColor;
    }
    component ChartLine: LineSeries {
        visible: false
        pointsVisible: deviceChart.showDots
        width: 2
        axisX: axisTime
    }

    property var pool: [s0, s1, s2, s3, s4, s5]
    property var axes: [a0, a1, a2, a3, a4, a5]

    // min/max of each slot (not drawn, see updateSegments())
    property var lows: [l0, l1, l2, l3, l4, l5]
    property var highs: [h0, h1, h2, h3, h4, h5]
    LineSeries { id: l0 }
    LineSeries { id: l1 }
    LineSeries { id: l2 }
    LineSeries { id: l3 }
    LineSeries { id: l4 }
    LineSeries { id: l5 }
    LineSeries { id: h0 }
    LineSeries { id: h1 }
    LineSeries { id: h2 }
    LineSeries { id: h3 }
    LineSeries { id: h4 }
    LineSeries { id: h5 }

    // the curves whose scale can be shown on the right, when there are several
    Flow {
        id: chips
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 8
        spacing: 8
        z: 1

        visible: (deviceChart.rightKeys.length > 1 && !deviceChart.isMinMax)
        height: visible ? implicitHeight : 0

        Repeater {
            model: deviceChart.series

            Rectangle {
                required property var modelData
                visible: (modelData.axis === "right")
                width: chipRow.width + 20
                height: 28
                radius: 14

                property bool chosen: (modelData.key === deviceChart.rightKey)
                color: chosen ? Qt.alpha(modelData.color, 0.18) : "transparent"
                border.width: 1
                border.color: chosen ? modelData.color : Theme.colorSeparator

                Row {
                    id: chipRow
                    anchors.centerIn: parent
                    spacing: 6

                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 10; height: 10; radius: 5
                        color: modelData.color
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.name ?? modelData.key
                        color: Theme.colorText
                        font.pixelSize: Theme.fontSizeContentSmall
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: deviceChart.rightKey = modelData.key
                }
            }
        }
    }

    ChartView {
        id: chart
        anchors.fill: parent
        // with chips, the top of the plot is put under them, leaving room for the units
        // (the space ChartView keeps above the plot, plotArea.y, depends on the screen density)
        anchors.topMargin: chips.visible ? (chips.y + chips.height + unitMetrics.height + 12 - plotArea.y) : -28
        anchors.leftMargin: axisLeft.visible ? -12 : -24
        anchors.rightMargin: axisRight.visible ? -12 : -24
        anchors.bottomMargin: -24

        visible: (!deviceChart.isMinMax && deviceChart.hasData)
        antialiasing: true
        legend.visible: false
        backgroundRoundness: 0
        backgroundColor: "transparent" // the bands are drawn under the curves
        dropShadowEnabled: false
        animationOptions: ChartView.NoAnimation

        DateTimeAxis { id: axisTime; visible: true; gridVisible: true;
                       labelsFont.pixelSize: Theme.fontSizeContentSmall-1; labelsColor: legendColor;
                       color: legendColor;
                       gridLineColor: Theme.colorSeparator; }

        // one axis per curve, the curves are set up by load()
        ChartAxis { id: a0 }
        ChartAxis { id: a1 }
        ChartAxis { id: a2 }
        ChartAxis { id: a3 }
        ChartAxis { id: a4 }
        ChartAxis { id: a5 }

        ChartLine { id: s0; axisY: a0 }
        ChartLine { id: s1; axisY: a1 }
        ChartLine { id: s2; axisY: a2 }
        ChartLine { id: s3; axisY: a3 }
        ChartLine { id: s4; axisY: a4 }
        ChartLine { id: s5; axisY: a5 }

        // the scales shown (the axes of the curves aren't): they carry no values, their range
        // is the one of the curve they stand for, in the unit shown (see updateAxes())
        ValueAxis { id: axisLeft; visible: false; gridVisible: true; gridLineColor: Theme.colorSeparator;
                    labelsFont.pixelSize: Theme.fontSizeContentSmall-1; color: deviceChart.legendColor; }
        ValueAxis { id: axisRight; visible: false; gridVisible: false;
                    labelsFont.pixelSize: Theme.fontSizeContentSmall-1; color: deviceChart.legendColor; }
        LineSeries { id: sLeft; axisY: axisLeft; axisX: axisTime; visible: false }
        LineSeries { id: sRight; axisYRight: axisRight; axisX: axisTime; visible: false }
    }

    ////////////////////////////////////////////////////////////////////////////

    // units, above the top of the axes
    TextMetrics {
        id: unitMetrics
        font.pixelSize: Theme.fontSizeContentSmall - 1
        font.bold: true
        text: "°F"
    }
    Text {
        visible: (chart.visible && axisLeft.visible && deviceChart.leftUnit !== "")
        x: chart.x + chart.plotArea.x - width / 2
        y: chart.y + chart.plotArea.y - height - 6
        text: deviceChart.leftUnit
        color: axisLeft.labelsColor
        font.pixelSize: Theme.fontSizeContentSmall - 1
        font.bold: true
    }
    Text {
        visible: (chart.visible && axisRight.visible && deviceChart.rightUnit !== "")
        x: chart.x + chart.plotArea.x + chart.plotArea.width - width / 2
        y: chart.y + chart.plotArea.y - height - 6
        text: deviceChart.rightUnit
        color: axisRight.labelsColor
        font.pixelSize: Theme.fontSizeContentSmall - 1
        font.bold: true
    }

    Rectangle { // background, under the bands
        anchors.fill: parent
        z: -2
        color: Theme.colorBackground
    }

    Item { // bands, on the scale of the first curve
        width: chart.plotArea.width
        height: chart.plotArea.height
        x: chart.plotArea.x + chart.anchors.leftMargin
        y: chart.plotArea.y + chart.anchors.topMargin
        z: -1

        visible: chart.visible
        clip: true

        Repeater {
            model: deviceChart.bands

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right

                property real bmax: Math.min(modelData.max, a0.max)
                property bool isLine: (modelData.min === modelData.max)

                y: UtilsNumber.mapNumber(bmax, a0.min, a0.max, chart.plotArea.height, 0)
                height: isLine ? 2 : ((bmax - modelData.min) / (a0.max - a0.min)) * chart.plotArea.height

                color: modelData.color ?? Theme.colorGreen
                opacity: modelData.opacity ?? 0.2
            }
        }
    }

    ////////////////////////////////////////////////////////////////////////////

    ChartIndicator {
        id: indicator
        chart: chart
        series: {
            // positions are mapped with the curve that has the most values
            var best = null
            for (var i = 0; i < deviceChart.series.length; i++) {
                var s = deviceChart.pool[i]
                if (s.visible && (!best || s.count > best.count)) best = s
            }
            return best
        }

        onUpdated: {
            var values = {}
            var texts = []
            for (var i = 0; i < deviceChart.series.length; i++) {
                var s = deviceChart.pool[i]
                if (!s.visible || s.count <= 0) continue
                var v = valueAt(s)
                values[deviceChart.series[i].key] = v
                texts.push(deviceChart.formatValue(deviceChart.series[i], v))
            }
            valueText = deviceChart.indicatorText ? texts.join("  ") : ""
            deviceChart.indicatorMoved(values)
        }
        onCleared: deviceChart.indicatorCleared()
    }

    ////////////////////////////////////////////////////////////////////////////

    Loader {
        id: minmaxLoader
        anchors.fill: parent

        active: deviceChart.isMinMax
        asynchronous: false

        sourceComponent: ChartMinMax {
            spec: {
                for (var i = 0; i < deviceChart.series.length; i++)
                    if (deviceChart.series[i].key === deviceChart.minmaxKey) return deviceChart.series[i]
                return null
            }
            spec2: {
                for (var i = 0; i < deviceChart.series.length; i++)
                    if (deviceChart.series[i].key === deviceChart.minmaxKey2) return deviceChart.series[i]
                return null
            }
            fallback: {
                for (var i = 0; i < deviceChart.series.length; i++)
                    if (deviceChart.series[i].fallbackFor === deviceChart.minmaxKey) return deviceChart.series[i]
                return null
            }
        }

        onLoaded: {
            item.loadGraph()
            item.updateMaxDays(deviceChart.days)
            item.updateGraph()
        }
    }

    ////////////////////////////////////////////////////////////////////////////

    ItemNoData {
        anchors.centerIn: parent
        visible: (!deviceChart.isMinMax && !deviceChart.hasData)
    }

    ////////////////////////////////////////////////////////////////////////////
}
