import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

import ComponentLibrary

import DeviceUtils
import BatteryPresetUtils

Loader {
    id: deviceBM

    property var currentDevice: null
    property var currentPreset: null

    ////////

    function loadDevice(clickedDevice) {
        if (typeof clickedDevice === "undefined" || !clickedDevice) return
        if (!clickedDevice.isBatteryMonitor) return

        // set device
        if (currentDevice !== clickedDevice) currentDevice = clickedDevice

        // connect device
        currentDevice.actionConnect(true)

        // load screen
        if (!deviceBM.active) deviceBM.active = true
        deviceBM.item.loadDevice()

        // change screen
        appContent.state = "DeviceBatteryMonitor"
    }

    ////////

    function backAction() {
        if (deviceBM.status === Loader.Ready)
            deviceBM.item.backAction()

        // disconnect device
        //if (currentDevice) currentDevice.actionDisconnect()
    }

    ////////////////////////////////////////////////////////////////////////////

    active: false
    asynchronous: false

    sourceComponent: Item {
        id: itemDeviceBatteryMonitor
        implicitWidth: 480
        implicitHeight: 720

        focus: parent.focus

        property alias batteryChart: batteryChart

        property string cccc: headerUnicolor ? Qt.lighter(Theme.colorHeaderContent, 1.33) : "white"

        ////////

        Connections {
            target: currentDevice
            function onSensorUpdated() { updateHeader() }
            function onSensorsUpdated() { updateHeader() }
            function onCapabilitiesUpdated() { updateHeader() }
            function onStatusUpdated() { updateHeader() }

            function onPresetUpdated() { updatePreset() }
            function onDataUpdated() { updateData() }
            function onRefreshUpdated() { updateData() }
            function onHistoryUpdated() { }
        }

        Connections {
            target: settingsManager
            function onTempUnitChanged() {
                updateData()
            }
            function onAppLanguageChanged() {
                updateData()
                updateStatusText()
            }
            function onGraphModesChanged() {
                // daily min/max needs more than a day
                if (settingsManager.graphModes["batterymonitor"] === "minmax" && batteryChart.days < 7) batteryChart.currentInterval = 2
            }
        }

        Connections {
            target: appHeader
            // desktop only
            function onDeviceDataButtonClicked() {
                appHeader.setActiveDeviceData()
            }
            function onDeviceSettingsButtonClicked() {
                appHeader.setActiveDeviceSettings()
            }
            // mobile only
            function onRightMenuClicked() {
                //
            }
        }

        Timer {
            interval: 60000; running: true; repeat: true;
            onTriggered: updateStatusText()
        }

        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_F5) {
                event.accepted = true
                deviceManager.updateDevice(currentDevice.deviceAddress)
            } else if (event.key === Qt.Key_Backspace) {
                event.accepted = true
                appWindow.backAction()
            }
        }

        ////////

        function loadDevice() {
            console.log("DeviceBatteryMonitor // loadDevice() >> " + currentDevice)

            currentPreset = batteryPresetsManager.getPreset(currentDevice.preset)

            // live values are only shown for monitors reporting a voltage
            batteryChart.currentInterval = (currentDevice.batteryVoltage > 0) ? 0 : 3
            batteryChart.load()

            updateHeader()
            updateData()
        }

        function updateHeader() {
            if (typeof currentDevice === "undefined" || !currentDevice) return
            if (!currentDevice.isBatteryMonitor) return
            //console.log("DeviceBatteryMonitor // updateHeader() >> " + currentDevice)

            // Status
            updateStatusText()
        }

        function updateData() {
            if (typeof currentDevice === "undefined" || !currentDevice) return
            if (!currentDevice.isBatteryMonitor) return
            //console.log("DeviceBatteryMonitor // updateData() >> " + currentDevice)
        }

        function updatePreset() {
            if (typeof currentDevice === "undefined" || !currentDevice) return
            if (!currentDevice.isBatteryMonitor) return
            //console.log("DeviceBatteryMonitor // updatePreset() >> " + currentDevice)

            currentPreset = batteryPresetsManager.getPreset(currentDevice.preset)
        }

        function updateStatusText() {
            if (typeof currentDevice === "undefined" || !currentDevice) return
            if (!currentDevice.isBatteryMonitor) return
            //console.log("DeviceBatteryMonitor // updateStatusText() >> " + currentDevice)

            // Status
            textStatus.text = UtilsDeviceSensors.getDeviceStatusText(currentDevice.status)

            if (currentDevice.status <= DeviceUtils.DEVICE_AVAILABLE &&
                (currentDevice.isDataFresh_rt() || currentDevice.isDataToday())) {
                if (currentDevice.lastUpdateMin <= 1)
                    textStatus.text = qsTr("Synced")
                else
                    textStatus.text = qsTr("Synced %1 ago").arg(currentDevice.lastUpdateStr)
            }
        }

        function updateGraph() {
            // handled internaly
        }

        ////////

        function backAction() {
            if (textInputLocation.focus) {
                textInputLocation.focus = false
                return
            }
            if (isHistoryMode()) {
                resetHistoryMode()
                return
            }

            appContent.state = "DeviceList"
            if (isMobile) mobileUI.setScreenAlwaysOn(false)
        }
        function isHistoryMode() {
            return batteryChart.isIndicator()
        }
        function resetHistoryMode() {
            batteryChart.resetIndicator()
        }

        ////////////////////////////////////////////////////////////////////////

        Flow {
            anchors.fill: parent

            Rectangle {
                id: batteryBox
                property int dimboxw: Math.min(deviceBM.width * 0.4, isPhone ? 300 : 600)
                property int dimboxh: Math.max(deviceBM.height * 0.333, isPhone ? 180 : 256)

                width: {
                    if (isTablet && screenOrientation == Qt.PortraitOrientation) return parent.width
                    return singleColumn ? parent.width : dimboxw
                }
                height: {
                    if (isTablet && screenOrientation == Qt.PortraitOrientation) return dimboxh
                    return singleColumn ? dimboxh : parent.height
                }

                color: Theme.colorHeader
                z: 5

                //MouseArea { anchors.fill: parent } // prevent clicks below this area

                ////////

                Item { // indicators
                    width: singleColumn ? batteryBox.height * 0.8 : batteryBox.width * 0.7
                    height: width

                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.verticalCenterOffset: -(appHeader.height * 0.24)

                    ////

                    IconSvg { // sensorDisconnected
                        width: isMobile ? 96 : 128
                        height: isMobile ? 96 : 128
                        anchors.centerIn: parent

                        visible: !currentDevice.hasData
                        source: "qrc:/IconLibrary/material-symbols/bluetooth_disabled.svg"
                        color: cccc
                    }

                    ////

                    Item { // battery indicator (percent)
                        id: indicatorP
                        anchors.fill: parent
                        anchors.margins: 16

                        // the gauge only means something against a preset
                        visible: currentDevice.hasData && (currentPreset !== null)

                        ProgressArc {
                            id: batteryIndicator
                            anchors.fill: parent

                            backgroundColor: cccc

                            arcColor: {
                                if (value < 25) return Theme.colorRed
                                else if (value < 50) return Theme.colorOrange
                                return Theme.colorBlue
                            }
                            arcWidth: isPhone ? 8 : 16
                            arcSpan: 270

                            valueMin: 0
                            valueMax: 100
                            value: currentDevice.batteryPercent

                            background: true
                            backgroundOpacity: 0.33
                        }

                        IconSvg {
                            id: batteryIcon
                            anchors.horizontalCenter: indicatorP.horizontalCenter
                            anchors.verticalCenter: indicatorP.verticalCenter
                            //anchors.verticalCenterOffset: indicatorP.height * 0.02

                            width: indicatorP.width * 0.50
                            height: indicatorP.height * 0.50

                            color: cccc
                            smooth: true
                            opacity: 0.6
                            source: "qrc:/assets/icons_custom/battery_car.svg"
                        }

                        Column {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 8
                            spacing: -4

                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                visible: !isMobile

                                text: currentDevice.deviceName
                                color: cccc
                                font.pixelSize: isMobile ? 20 : 24
                                font.bold: true
                            }
                            Row {
                                anchors.horizontalCenter: parent.horizontalCenter
                                spacing: 24

                                Text {
                                    visible: (currentDevice.batteryPercent > 0)
                                    text: currentDevice.batteryPercent + "%"
                                    color: cccc
                                    font.pixelSize: isMobile ? 20 : 24
                                    font.bold: false
                                }
                                Text {
                                    visible: (currentDevice.batteryVoltage > 0)
                                    text: currentDevice.batteryVoltage.toFixed(1) + "V"
                                    color: cccc
                                    font.pixelSize: isMobile ? 20 : 24
                                    font.bold: false
                                }
                            }
                        }
                    }

                    ////

                    Text { // voltage only (no preset selected)
                        anchors.centerIn: indicatorP

                        visible: currentDevice.hasData && (currentPreset === null) && (currentDevice.batteryVoltage > 0)
                        text: currentDevice.batteryVoltage.toFixed(2) + "V"
                        textFormat: Text.PlainText
                        color: cccc
                        font.pixelSize: isMobile ? 56 : 72
                        font.bold: false

                        Accessible.role: Accessible.StaticText
                        Accessible.name: text
                    }

                    ////

                    Item { // battery indicator (voltage)
                        id: indicatorV
                        anchors.top: indicatorP.bottom
                        anchors.left: indicatorP.left
                        anchors.right: indicatorP.right
                        anchors.margins: 0

                        visible: currentDevice.hasData && (currentPreset !== null) && (currentDevice.batteryVoltage > 0)

                        property real minV: 4
                        property real maxV: 16
                        property real minL: (currentPreset) ? currentPreset.voltageMin : 10
                        property real maxL: (currentPreset) ? currentPreset.voltageMax : 12

                        ProgressBarThemed {
                            anchors.left: parent.left
                            anchors.right: parent.right

                            opacity: 0.33
                            colorBackground: cccc

                            from: indicatorV.minV
                            to: indicatorV.maxV
                            value: 0

                            Rectangle { //
                                anchors.top: parent.top
                                anchors.bottom: parent.bottom
                                radius: 0 // height

                                x: (parent.width / (indicatorV.maxV - indicatorV.minV)) * (indicatorV.minL - indicatorV.minV)
                                width: (parent.width / (indicatorV.maxV - indicatorV.minV)) * (indicatorV.maxL - indicatorV.minL)

                                Canvas {
                                    anchors.top: parent.bottom
                                    anchors.left: parent.left
                                    anchors.leftMargin: -(width/2)
                                    width: 12
                                    height: 8
                                    opacity: 1
                                    rotation: 180

                                    Connections {
                                        target: Theme
                                        function onCurrentThemeChanged() { indicator.requestPaint() }
                                    }
                                    onPaint: {
                                        var ctx = getContext("2d")
                                        ctx.reset()
                                        ctx.moveTo(0, 0)
                                        ctx.lineTo(width, 0)
                                        ctx.lineTo(width / 2, height)
                                        ctx.closePath()
                                        ctx.fillStyle = cccc
                                        ctx.fill()
                                    }
                                }
                                Canvas {
                                    anchors.top: parent.bottom
                                    anchors.right: parent.right
                                    anchors.rightMargin: -(width/2)
                                    width: 12
                                    height: 8
                                    opacity: 1
                                    rotation: 180

                                    Connections {
                                        target: Theme
                                        function onCurrentThemeChanged() { indicator.requestPaint() }
                                    }
                                    onPaint: {
                                        var ctx = getContext("2d")
                                        ctx.reset()
                                        ctx.moveTo(0, 0)
                                        ctx.lineTo(width, 0)
                                        ctx.lineTo(width / 2, height)
                                        ctx.closePath()
                                        ctx.fillStyle = cccc
                                        ctx.fill()
                                    }
                                }
                            }
                        }
                        ProgressBarThemed {
                            anchors.left: parent.left
                            anchors.right: parent.right

                            opacity: 0.66
                            colorBackground: "transparent"
                            colorForeground: Theme.colorPrimary

                            from: indicatorV.minV
                            to: indicatorV.maxV
                            value: currentDevice.batteryVoltage
                        }
                    }

                    ////
                }

                ////////

                Row {
                    id: status
                    anchors.left: parent.left
                    anchors.leftMargin: 8
                    anchors.right: itemLocation.left
                    anchors.rightMargin: 8
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 8

                    height: 24
                    spacing: 8

                    IconSvg {
                        id: imageStatus
                        width: 24
                        height: 24
                        anchors.verticalCenter: parent.verticalCenter

                        source: "qrc:/IconLibrary/material-icons/duotone/schedule.svg"
                        color: cccc
                    }
                    Text {
                        id: textStatus
                        width: status.width - status.spacing - imageStatus.width
                        anchors.verticalCenter: parent.verticalCenter

                        text: qsTr("Loading…")
                        color: cccc
                        font.bold: false
                        font.pixelSize: 17
                        elide: Text.ElideRight
                    }
                }

                ////////

                Row {
                    id: itemLocation
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 8
                    anchors.right: parent.right
                    anchors.rightMargin: 8

                    height: 24
                    spacing: 4

                    IconSvg {
                        id: imageEditLocation
                        width: 20
                        height: 20
                        anchors.verticalCenter: parent.verticalCenter

                        source: "qrc:/IconLibrary/material-icons/duotone/edit.svg"
                        color: cccc

                        opacity: (isMobile || !textInputLocation.text || textInputLocation.focus || textInputLocationArea.containsMouse) ? 0.9 : 0
                        Behavior on opacity { OpacityAnimator { duration: 133 } }
                    }
                    TextInput {
                        id: textInputLocation
                        anchors.verticalCenter: parent.verticalCenter

                        padding: 4
                        font.pixelSize: 17
                        font.bold: false
                        color: cccc

                        text: currentDevice ? currentDevice.deviceLocationName : ""
                        onEditingFinished: {
                            currentDevice.deviceLocationName = text
                            focus = false
                        }

                        MouseArea {
                            id: textInputLocationArea
                            anchors.fill: parent
                            anchors.topMargin: -4
                            anchors.leftMargin: -24
                            anchors.rightMargin: -4
                            anchors.bottomMargin: -4

                            hoverEnabled: true
                            propagateComposedEvents: true

                            onPressed: (mouse) => {
                                textInputLocation.forceActiveFocus()
                                mouse.accepted = false
                            }
                        }
                    }
                    IconSvg {
                        id: imageLocation
                        width: 24
                        height: 24
                        anchors.verticalCenter: parent.verticalCenter

                        source: "qrc:/IconLibrary/material-icons/duotone/pin_drop.svg"
                        color: cccc
                    }
                }

                ////////

                Rectangle {
                    anchors.top: parent.top
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom

                    visible: ((isDesktop || headerUnicolor) && !singleColumn)
                    width: 2
                    opacity: 0.33
                    color: Theme.colorHeaderHighlight
                }
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom

                    visible: ((isDesktop || headerUnicolor) && singleColumn)
                    height: 2
                    opacity: 0.33
                    color: Theme.colorHeaderHighlight
                }
            }

            ////////////////////////////////////////////////////////////////////

            Item {
                width: {
                    if (isTablet && screenOrientation == Qt.PortraitOrientation) return parent.width
                    return singleColumn ? parent.width : (parent.width - batteryBox.width)
                }
                height: {
                    if (isTablet && screenOrientation == Qt.PortraitOrientation) return (parent.height - batteryBox.height)
                    return singleColumn ? (parent.height - batteryBox.height) : parent.height
                }

                ////////

                Rectangle {
                    id: presetStuff
                    anchors.left: parent.left
                    anchors.right: parent.right

                    visible: true
                    height: isMobile ? 40 : 48
                    color: Theme.colorForeground
                    z: 2

                    RowLayout {
                        id: presetRow
                        anchors.left: parent.left
                        anchors.leftMargin: 0
                        anchors.right: parent.right
                        anchors.rightMargin: 0

                        height: parent.height
                        spacing: 0

                        property int mmm: Theme.componentMargin * (isPhone ? 0.66 : 2.0)
                        // width of the preset button with its name
                        property real presetWidth: presetMetrics.advanceWidth + 20 + 4 + Theme.componentMargin * 2
                        TextMetrics { id: presetMetrics; font: presetButton.font; text: currentPreset ? currentPreset.name : qsTr("preset") }

                        // the PRESET and INTERVAL captions only when everything fits on one line, and the
                        // preset name only when the interval selector still fits next to it
                        property bool showLegends: !singleColumn &&
                                                   (legendPreset.contentWidth + legendInterval.contentWidth + presetWidth +
                                                    selectorInterval.width + mmm * 7) <= width
                        property bool showPresetName: (presetWidth + selectorInterval.width + mmm * 3) <= width

                        Item { // spacer
                            Layout.preferredWidth: presetRow.mmm
                            Layout.preferredHeight: 32
                        }

                        Rectangle {
                            Layout.preferredHeight: parent.height
                            Layout.preferredWidth: legendPreset.contentWidth + presetRow.mmm

                            visible: presetRow.showLegends
                            color: Qt.darker(Theme.colorForeground, 1.03)

                            Text {
                                id: legendPreset
                                anchors.centerIn: parent
                                text: qsTr("PRESET")
                                textFormat: Text.PlainText
                                color: Theme.colorText
                            }
                        }

                        Item { // spacer
                            visible: presetRow.showLegends
                            Layout.preferredWidth: presetRow.mmm
                            Layout.preferredHeight: 32
                        }

                        SelectorMenuItem {
                            id: presetButton
                            Layout.preferredHeight: 32
                            Layout.alignment: Qt.AlignVCenter | Qt.AlignLeft

                            highlighted: true

                            text: presetRow.showPresetName ? presetMetrics.text : ""
                            source: {
                                if (currentPreset) return UtilsPresets.getBatteryPresetIcon(currentPreset.type)
                                return "qrc:/IconLibrary/material-icons/duotone/tune.svg"
                            }
                            sourceSize: 20

                            PopupBatteryPresetSelection {
                                id: popupPresetSelection
                                onSelected: (name) => {
                                    currentDevice.preset = name
                                }
                            }

                            onClicked: {
                                popupPresetSelection.open()
                            }
                        }

                        Item { // spacer
                            Layout.fillWidth: singleColumn
                            Layout.preferredWidth: presetRow.mmm
                            Layout.preferredHeight: 32
                        }

                        Rectangle {
                            Layout.preferredWidth: legendInterval.contentWidth + presetRow.mmm
                            Layout.preferredHeight: parent.height

                            visible: presetRow.showLegends
                            color: Qt.darker(Theme.colorForeground, 1.03)

                            Text {
                                id: legendInterval
                                anchors.centerIn: parent
                                text: qsTr("INTERVAL")
                                textFormat: Text.PlainText
                                color: Theme.colorText
                            }
                        }

                        Item { // spacer
                            visible: presetRow.showLegends
                            Layout.preferredWidth: presetRow.mmm
                            Layout.preferredHeight: 32
                        }

                        SelectorMenu {
                            id: selectorInterval
                            Layout.preferredWidth: width
                            Layout.preferredHeight: 32

                            model: batteryChart.intervalModel
                            currentSelection: batteryChart.currentInterval
                            onMenuSelected: (index) => batteryChart.currentInterval = index
                        }

                        Item { // spacer
                            Layout.fillWidth: !singleColumn
                            Layout.preferredWidth: presetRow.mmm
                            Layout.preferredHeight: 32
                        }
                    }
                }

                ////////

                DeviceChart {
                    id: batteryChart
                    anchors.top: parent.top
                    anchors.topMargin: presetStuff.height + 12
                    anchors.left: parent.left
                    anchors.leftMargin: 12
                    anchors.right: parent.right
                    anchors.rightMargin: 12
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 12

                    graphFamily: "batterymonitor"
                    minmaxKey: "voltage"
                    bands: currentPreset ? [ { min: currentPreset.voltageMin, max: currentPreset.voltageMax,
                                               color: Theme.colorGreen, opacity: 0.2 } ] : []

                    series: [
                        { key: "voltage", color: Theme.colorGreen, unit: " V", decimals: 2,
                          bounds: [0, 20], withBands: true },
                        // for the monitors that don't report a voltage
                        { key: "battery", color: Theme.colorBlue, unit: " %", decimals: 0,
                          bounds: [0, 100], fixed: true,
                          fallbackFor: "voltage" },
                    ]
                    intervals: [
                        { txt: qsTr("realtime"), rt: 60 },
                        { txt: qsTr("day"), days: 1 },
                        { txt: qsTr("week"), days: 7 },
                        { txt: qsTr("month"), days: 30 },
                    ]
                }

                ////////
            }

            ////////////////
        }

        ////////////////////////////////////////////////////////////////////////
    }
}
