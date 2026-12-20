import QtQuick
import QtQuick.Controls

import ComponentLibrary
import DeviceUtils

Loader {
    id: deviceScale

    property var currentDevice: null

    ////////

    function loadDevice(clickedDevice) {
        // set device
        if (typeof clickedDevice === "undefined" || !clickedDevice) return
        if (!clickedDevice.isScale) return

        // set device
        if (currentDevice !== clickedDevice) currentDevice = clickedDevice

        // load screen
        if (!deviceScale.active)  deviceScale.active = true
        deviceScale.item.loadDevice()

        // change screen
        appContent.state = "DeviceScale"
    }

    ////////

    function backAction() {
        if (deviceScale.status === Loader.Ready)
            deviceScale.item.backAction()
    }

    ////////////////////////////////////////////////////////////////////////////

    active: false
    asynchronous: false

    sourceComponent: Item {
        id: itemDeviceScale
        implicitWidth: 480
        implicitHeight: 720

        focus: parent.focus

        property alias weightChart: weightChart

        property string cccc: headerUnicolor ? Theme.colorHeaderContent : "white"

        ////////

        Connections {
            target: currentDevice
            function onSensorUpdated() { updateHeader() }
            function onSensorsUpdated() { updateHeader() }
            function onCapabilitiesUpdated() { updateHeader() }
            function onStatusUpdated() { updateHeader() }
            function onDataUpdated() {
                updateData()
                updateGraph() // a new weigh-in
            }
            function onRefreshUpdated() {
                updateData()
                updateGraph()
            }
            function onHistoryUpdated() {
                updateGraph()
            }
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
            //console.log("DeviceScale // loadDevice() >> " + currentDevice)

            loadGraph()
            updateHeader()
            updateData()
        }

        function updateHeader() {
            if (typeof currentDevice === "undefined" || !currentDevice) return
            if (!currentDevice.isScale) return
            //console.log("DeviceScale // updateHeader() >> " + currentDevice)

            // Status
            updateStatusText()
        }

        function updateData() {
            if (typeof currentDevice === "undefined" || !currentDevice) return
            if (!currentDevice.isScale) return
            //console.log("DeviceScale // updateData() >> " + currentDevice)
        }

        function updateStatusText() {
            if (typeof currentDevice === "undefined" || !currentDevice) return
            if (!currentDevice.isScale) return
            //console.log("DeviceScale // updateStatusText() >> " + currentDevice)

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

        function loadGraph() {
            var series = []
            if (currentDevice.hasWeight) series.push({ key: "weight", color: Theme.colorGreen, weight: true, decimals: 1, events: true })
            if (currentDevice.hasImpedance) series.push({ key: "impedance", color: Theme.colorYellow, unit: " Ω", decimals: 0, events: true, axis: "right" })

            weightChart.series = series
            weightChart.currentInterval = 2 // month
            weightChart.load()
        }
        function updateGraph() {
            weightChart.update()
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
        }
        function isHistoryMode() {
            return weightChart.isIndicator()
        }
        function resetHistoryMode() {
            weightChart.resetIndicator()
        }

        ////////////////////////////////////////////////////////////////////////////

        Flow {
            anchors.fill: parent

            Rectangle {
                id: scaleBox

                property int dimboxw: Math.min(deviceScale.width * 0.4, isPhone ? 300 : 600)
                property int dimboxh: Math.max(deviceScale.height * 0.333, isPhone ? 180 : 256)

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

                MouseArea { anchors.fill: parent } // prevent clicks below this area

                IconSvg { // sensorDisconnected
                    width: isMobile ? 96 : 128
                    height: isMobile ? 96 : 128
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.verticalCenterOffset: -(appHeader.height / 3)

                    visible: !currentDevice.hasData
                    source: "qrc:/IconLibrary/material-symbols/bluetooth_disabled.svg"
                    color: cccc
                }

                Column {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.verticalCenterOffset: -(appHeader.height / 3)
                    spacing: 0

                    Rectangle { // scale
                        id: scalePic
                        width: singleColumn ? scaleBox.height * 0.75 : scaleBox.width * 0.66
                        height: width
                        radius: 16
                        color: Qt.alpha(cccc, 0.1)
                        border.width: 2
                        border.color: Qt.alpha(cccc, 0.33)

                        property int foot: isPhone ? 24 : 28

                        Rectangle {
                            anchors.top: parent.top
                            anchors.left: parent.left
                            anchors.margins: 12
                            width: scalePic.foot; height: scalePic.foot; radius: scalePic.foot;
                            color: Qt.alpha(cccc, 0.33)
                        }
                        Rectangle {
                            anchors.top: parent.top
                            anchors.right: parent.right
                            anchors.margins: 12
                            width: scalePic.foot; height: scalePic.foot; radius: scalePic.foot;
                            color: Qt.alpha(cccc, 0.33)
                        }
                        Rectangle {
                            anchors.bottom: parent.bottom
                            anchors.left: parent.left
                            anchors.margins: 12
                            width: scalePic.foot; height: scalePic.foot; radius: scalePic.foot;
                            color: Qt.alpha(cccc, 0.33)
                        }
                        Rectangle {
                            anchors.bottom: parent.bottom
                            anchors.right: parent.right
                            anchors.margins: 12
                            width: scalePic.foot; height: scalePic.foot; radius: scalePic.foot;
                            color: Qt.alpha(cccc, 0.33)
                        }

                        Rectangle {
                            anchors.top: parent.top
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.margins: 12
                            width: 64; height: scalePic.foot; radius: scalePic.foot/2;
                            color: Qt.alpha(cccc, 0.1)
                            border.width: 2
                            border.color: Qt.alpha(cccc, 0.33)
                        }

                        Column {
                            id: stuff
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.verticalCenterOffset: 4

                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: (settingsManager.tempUnit === 'C') ? currentDevice.weight.toFixed(2) : (currentDevice.weight * 2.20462).toFixed(2)
                                font.pixelSize: isPhone ? 30 : 32
                                color: cccc

                                Text {
                                    anchors.left: parent.right
                                    anchors.leftMargin: 2
                                    anchors.bottom: parent.bottom
                                    anchors.bottomMargin: 2

                                    text: (settingsManager.tempUnit === 'C') ? "kg" : "lb"
                                    opacity: 0.66
                                    font.pixelSize: isPhone ? 20 : 22
                                    font.bold: false
                                    color: cccc
                                }
                            }

                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: currentDevice.impedance
                                color: cccc
                                font.pixelSize: isPhone ? 26 : 28

                                visible: (currentDevice.hasImpedance && currentDevice.impedance > 0)

                                Text {
                                    anchors.left: parent.right
                                    anchors.leftMargin: 2
                                    anchors.verticalCenter: parent.verticalCenter

                                    text: "Ω"
                                    font.pixelSize: isPhone ? 20 : 22
                                    font.bold: false
                                    color: cccc
                                    opacity: 0.66
                                }
                            }
                        }

                        IconSvg {
                            id: imageBattery
                            width: isPhone ? 20 : 24
                            height: isPhone ? 32 : 36
                            rotation: 90
                            anchors.top: stuff.bottom
                            anchors.topMargin: 4
                            anchors.horizontalCenter: parent.horizontalCenter

                            visible: (currentDevice.hasBattery && currentDevice.deviceBattery >= 0)
                            source: UtilsDeviceSensors.getDeviceBatteryIcon(currentDevice.deviceBattery)
                            fillMode: Image.PreserveAspectCrop
                            color: cccc
                        }

                        Text {
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 12
                            anchors.horizontalCenter: parent.horizontalCenter

                            visible: (currentDevice.weightMode)

                            text: currentDevice.weightMode
                            font.pixelSize: isPhone ? 20 : 22
                            color: cccc
                            opacity: 0.66
                        }
                    }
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

                        text: qsTr("Loading...")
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

            ////////////////

            Item {
                width: {
                    if (isTablet && screenOrientation == Qt.PortraitOrientation) return parent.width
                    return singleColumn ? parent.width : (parent.width - scaleBox.width)
                }
                height: {
                    if (isTablet && screenOrientation == Qt.PortraitOrientation) return (parent.height - scaleBox.height)
                    return singleColumn ? (parent.height - scaleBox.height) : parent.height
                }

                ChartIntervalSelector {
                    id: intervalSelector
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    chart: weightChart
                }

                DeviceChart {
                    id: weightChart
                    anchors.top: intervalSelector.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom

                    graphFamily: "scale"
                    minmaxKey: "weight"

                    // weigh-ins are rare and far apart, there is no realtime view
                    intervals: [
                        { txt: qsTr("day"), days: 1 },
                        { txt: qsTr("week"), days: 7 },
                        { txt: qsTr("month"), days: 30 },
                    ]
                }
            }
        }
    }
}
