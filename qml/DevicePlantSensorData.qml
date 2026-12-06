import QtQuick
import QtQuick.Controls

import ComponentLibrary
import DeviceUtils

Item {
    id: devicePlantSensorData

    // 1: single column
    // 2: wide mode (two main rows)
    // 3: wide mode for phones (two main columns)
    property int uiMode: (singleColumn || (isTablet && screenOrientation === Qt.PortraitOrientation)) ? 1 : (isPhone ? 3 : 2)

    property var dataIndicators: indicatorsLoader.item
    property alias dataChart: plantChart

    ////////////////////////////////////////////////////////////////////////////

    function loadData() {
        if (typeof currentDevice === "undefined" || !currentDevice) return
        if (!currentDevice.isPlantSensor) return
        //console.log("DevicePlantSensorData // loadData() >> " + currentDevice)

        loadIndicators()
        loadGraph()

        updateHeader()
        updateData()
    }

    function loadGraph() {
        var intervals = [
            { txt: qsTr("day"), days: 1 },
            { txt: qsTr("week"), days: 7 },
            { txt: qsTr("month"), days: 30 },
        ]
        if (currentDevice.hasRealtime) intervals.unshift({ txt: qsTr("realtime"), rt: 60 })

        // not planted? no soil data
        var series = []
        if (currentDevice.hasSoilMoistureSensor && currentDevice.hasDataNamed("moisture"))
            series.push({ key: "moisture", name: qsTr("Moisture"), color: Theme.colorBlue, unit: "%", decimals: 0, bounds: [0, 100], axis: "right" })
        if (currentDevice.hasSoilConductivitySensor && currentDevice.hasDataNamed("conductivity"))
            series.push({ key: "conductivity", name: qsTr("Fertility"), color: Theme.colorRed, unit: " µS/cm", decimals: 0, bounds: [0, 999999], axis: "right" })
        if (currentDevice.hasTemperatureSensor)
            series.push({ key: "temperature", color: Theme.colorGreen, temperature: true, decimals: 1 })
        if (currentDevice.hasHumiditySensor && currentDevice.hasDataNamed("humidity"))
            series.push({ key: "humidity", name: qsTr("Humidity"), color: Theme.colorBlue, unit: "%", decimals: 0, bounds: [0, 100], axis: "right" })
        if (currentDevice.hasLuminositySensor)
            series.push({ key: "illuminance", name: qsTr("Luminosity"), color: Theme.colorYellow, unit: " lux", decimals: 0, bounds: [0, 999999], axis: "right" })

        plantChart.intervals = intervals
        plantChart.series = series
        plantChart.minmaxKey = currentDevice.hasSoilMoistureSensor ? "moisture" : "temperature"
        plantChart.currentInterval = intervals.length - 2 // week
        plantChart.load()
    }

    function loadIndicators() {
        if (indicatorsLoader.status !== Loader.Ready) {
            if (settingsManager.bigIndicator)
                indicatorsLoader.source = "charts/IndicatorsSolid.qml"
            else
                indicatorsLoader.source = "charts/IndicatorsCompact.qml"
        } else {
            dataIndicators.updateLegendSize()
            dataIndicators.updateData()
        }
    }
    function reloadIndicators() {
        if (settingsManager.bigIndicator)
            indicatorsLoader.source = "charts/IndicatorsSolid.qml"
        else
            indicatorsLoader.source = "charts/IndicatorsCompact.qml"

        if (indicatorsLoader.status === Loader.Ready) {
            dataIndicators.updateLegendSize()
            dataIndicators.updateData()
        }
    }

    ////////////////////////////////////////////////////////////////////////////

    function updateHeader() {
        if (typeof currentDevice === "undefined" || !currentDevice) return
        if (!currentDevice.isPlantSensor) return
        //console.log("DevicePlantSensorData // updateHeader() >> " + currentDevice)

        // Status
        updateStatusText()
    }

    Timer {
        interval: 60000; running: true; repeat: true;
        onTriggered: updateStatusText()
    }

    function updateStatusText() {
        if (typeof currentDevice === "undefined" || !currentDevice) return
        if (!currentDevice.isPlantSensor) return
        //console.log("DevicePlantSensorData // updateStatusText() >> " + currentDevice)

        textStatus.text = UtilsDeviceSensors.getDeviceStatusText(currentDevice.status)
        textStatus.color = Theme.colorHighContrast
        textStatus.font.bold = false

        if (currentDevice.status <= DeviceUtils.DEVICE_AVAILABLE) {
            if (currentDevice.isDataFresh_rt() || currentDevice.isDataToday()) {
                if (currentDevice.lastUpdateMin <= 1)
                    textStatus.text = qsTr("Synced")
                else
                    textStatus.text = qsTr("Synced %1 ago").arg(currentDevice.lastUpdateStr)
            } else {
                textStatus.color = Theme.colorRed
            }
        }
    }

    function updateData() {
        if (typeof currentDevice === "undefined" || !currentDevice) return
        if (!currentDevice.hasSoilMoistureSensor) return
        //console.log("DevicePlantSensorData // updateData() >> " + currentDevice)
    }

    function updateLegendSizes() {
        if (indicatorsLoader.status === Loader.Ready) dataIndicators.updateLegendSize()
    }

    function updateGraph() {
        plantChart.update()
    }

    function backAction() {
        if (textInputPlant.focus) {
            textInputPlant.focus = false
            return
        }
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
        return plantChart.isIndicator()
    }
    function resetHistoryMode() {
        plantChart.resetIndicator()
    }

    ////////////////////////////////////////////////////////////////////////////

    Rectangle {
        id: subHeaderBackground
        color: headerUnicolor ? Theme.colorBackground : Theme.colorForeground
        width: parent.width
        height: (uiMode === 1) ? itemHeader.height : contentGrid_lvl2.height
        visible: (uiMode !== 3)

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom

            visible: (isDesktop && !headerUnicolor)
            height: 2
            opacity: 0.5
            color: Theme.colorSeparator
        }
    }

    ////////

    Grid {
        id: contentGrid_lvl1
        anchors.fill: parent
        columns: (uiMode === 3) ? 2 : 1
        rows: (uiMode === 3) ? 1 : 2
        spacing: 0

        Grid {
            id: contentGrid_lvl2
            width: (contentGrid_lvl1.width / contentGrid_lvl1.columns)
            columns: (uiMode === 2) ? 3 : 1
            rows: (uiMode === 2) ? 1 : 3
            spacing: 0

            ////////

            Item {
                id: itemHeader
                width: parent.columns === 1 ? parent.width : (parent.width * 0.36)
                height: columnHeader.height + 12

                Column {
                    id: columnHeader
                    anchors.left: parent.left
                    anchors.leftMargin: 12
                    anchors.right: parent.right
                    anchors.rightMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.verticalCenterOffset: 2
                    spacing: 2

                    Text {
                        id: textDeviceName
                        height: 32
                        anchors.left: parent.left

                        visible: isDesktop

                        text: currentDevice ? currentDevice.deviceName : ""
                        color: Theme.colorText
                        font.pixelSize: Theme.fontSizeTitle
                        font.capitalization: Font.AllUppercase
                        verticalAlignment: Text.AlignVCenter

                        IconSvg {
                            id: imageBattery
                            width: 32
                            height: 32
                            rotation: 90
                            anchors.verticalCenter: textDeviceName.verticalCenter
                            anchors.left: textDeviceName.right
                            anchors.leftMargin: 16

                            visible: (currentDevice.hasBattery && currentDevice.deviceBattery >= 0)
                            source: UtilsDeviceSensors.getDeviceBatteryIcon(currentDevice.deviceBattery)
                            color: UtilsDeviceSensors.getDeviceBatteryColor(currentDevice.deviceBattery)
                        }
                    }

                    Item {
                        id: itemPlant
                        height: 28
                        width: parent.width

                        Text {
                            id: labelPlant
                            width: (dataIndicators) ? dataIndicators.legendWidth : 128
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter

                            text: qsTr("Plant")
                            font.bold: true
                            font.pixelSize: Theme.fontSizeContentVerySmall
                            font.capitalization: Font.AllUppercase
                            color: Theme.colorSubText
                            horizontalAlignment: Text.AlignRight
                        }

                        TextInput {
                            id: textInputPlant
                            anchors.left: labelPlant.right
                            anchors.leftMargin: 8
                            anchors.baseline: labelPlant.baseline
                            padding: 4

                            font.pixelSize: Theme.fontSizeContentBig
                            font.bold: false
                            color: Theme.colorHighContrast

                            text: currentDevice ? currentDevice.deviceAssociatedName : ""
                            onEditingFinished: {
                                currentDevice.deviceAssociatedName = text
                                focus = false
                            }

                            MouseArea {
                                id: textInputPlantArea
                                anchors.fill: parent
                                anchors.topMargin: -4
                                anchors.leftMargin: -4
                                anchors.rightMargin: -24
                                anchors.bottomMargin: -4

                                hoverEnabled: true
                                propagateComposedEvents: true

                                onPressed: (mouse) => {
                                    textInputPlant.forceActiveFocus()
                                    mouse.accepted = false
                                }
                            }
                        }

                        IconSvg {
                            id: imageEditPlant
                            width: 20
                            height: 20
                            anchors.left: textInputPlant.right
                            anchors.leftMargin: 8
                            anchors.verticalCenter: textInputPlant.verticalCenter

                            source: "qrc:/IconLibrary/material-icons/duotone/edit.svg"
                            color: Theme.colorSubText

                            opacity: (isMobile || !textInputPlant.text || textInputPlant.focus || textInputPlantArea.containsMouse) ? 0.9 : 0
                            Behavior on opacity { OpacityAnimator { duration: 133 } }
                        }
                    }

                    Item {
                        id: itemLocation
                        height: 28
                        width: parent.width

                        Text {
                            id: labelLocation
                            width: (dataIndicators) ? dataIndicators.legendWidth : 128
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter

                            text: qsTr("Location")
                            font.bold: true
                            font.pixelSize: Theme.fontSizeContentVerySmall
                            font.capitalization: Font.AllUppercase
                            color: Theme.colorSubText
                            horizontalAlignment: Text.AlignRight
                        }

                        TextInput {
                            id: textInputLocation
                            anchors.left: labelLocation.right
                            anchors.leftMargin: 8
                            anchors.baseline: labelLocation.baseline
                            padding: 4

                            font.pixelSize: Theme.fontSizeContentBig
                            font.bold: false
                            color: Theme.colorHighContrast

                            text: currentDevice ? currentDevice.deviceLocationName : ""
                            onEditingFinished: {
                                currentDevice.deviceLocationName = text
                                focus = false
                            }

                            MouseArea {
                                id: textInputLocationArea
                                anchors.fill: parent
                                anchors.topMargin: -4
                                anchors.leftMargin: -4
                                anchors.rightMargin: -24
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
                            id: imageEditLocation
                            width: 20
                            height: 20
                            anchors.left: textInputLocation.right
                            anchors.leftMargin: 8
                            anchors.verticalCenter: textInputLocation.verticalCenter

                            source: "qrc:/IconLibrary/material-icons/duotone/edit.svg"
                            color: Theme.colorSubText

                            opacity: (isMobile || !textInputLocation.text || textInputLocation.focus || textInputLocationArea.containsMouse) ? 0.9 : 0
                            Behavior on opacity { OpacityAnimator { duration: 133 } }
                        }
                    }

                    Item {
                        id: status
                        height: 28
                        width: parent.width

                        Text {
                            id: labelStatus
                            width: (dataIndicators) ? dataIndicators.legendWidth : 128
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter

                            text: qsTr("Status")
                            font.bold: true
                            font.pixelSize: Theme.fontSizeContentVerySmall
                            font.capitalization: Font.AllUppercase
                            color: Theme.colorSubText
                            horizontalAlignment: Text.AlignRight
                        }

                        Text {
                            id: textStatus
                            anchors.left: labelStatus.right
                            anchors.leftMargin: 8
                            anchors.right: parent.right
                            anchors.rightMargin: -4
                            anchors.baseline: labelStatus.baseline
                            padding: 4

                            text: qsTr("Loading…")
                            color: Theme.colorHighContrast
                            font.pixelSize: Theme.fontSizeContentBig
                            font.bold: false
                            elide: Text.ElideRight
                        }
                    }
                }
            }

            ////////

            Item {
                id: itemIndicators
                height: Math.max(itemHeader.height, indicatorsLoader.height)
                width: (parent.columns === 1) ? parent.width : (parent.width * 0.64)

                Loader {
                    id: indicatorsLoader
                    width: parent.width
                    anchors.verticalCenter: parent.verticalCenter
                    onLoaded: {
                        dataIndicators.updateLegendSize()
                        dataIndicators.updateData()
                    }
                }
            }
        }

        ////////////////////////////////////////////////////////////////////////

        Item {
            width: (contentGrid_lvl1.width / contentGrid_lvl1.columns)
            height: (contentGrid_lvl1.columns === 1) ? (contentGrid_lvl1.height - contentGrid_lvl1.spacing - contentGrid_lvl2.height) : contentGrid_lvl1.height
            clip: true

            ChartIntervalSelector {
                id: intervalSelector
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                chart: plantChart
            }

            DeviceChart {
                id: plantChart
                anchors.top: intervalSelector.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom

                graphFamily: "plantsensor"

                // the values under the indicator are shown by the data bars
                indicatorText: false
                onIndicatorMoved: (values) => {
                    if (indicatorsLoader.status !== Loader.Ready) return
                    dataIndicators.updateDataBars(values["moisture"] ?? -99, values["conductivity"] ?? -99, -99,
                                                  values["temperature"] ?? -99, values["humidity"] ?? -99,
                                                  values["illuminance"] ?? -99)
                }
                onIndicatorCleared: {
                    if (indicatorsLoader.status === Loader.Ready) dataIndicators.resetDataBars()
                }
            }

        }
    }
}
