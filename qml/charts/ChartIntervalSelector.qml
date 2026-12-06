import QtQuick

import ComponentLibrary

// Interval selector of a DeviceChart, for the screens that have no other place for it

Item {
    id: chartIntervalSelector
    implicitHeight: 48

    property var chart: null // the DeviceChart

    z: 1 // above the chart, its view overflows on top of this

    visible: (chart && chart.intervals.length > 1)
    height: visible ? implicitHeight : 0

    SelectorMenu {
        anchors.centerIn: parent
        height: 32

        model: chartIntervalSelector.chart ? chartIntervalSelector.chart.intervalModel : null
        currentSelection: chartIntervalSelector.chart ? chartIntervalSelector.chart.currentInterval : 0
        onMenuSelected: (index) => chartIntervalSelector.chart.currentInterval = index
    }
}
