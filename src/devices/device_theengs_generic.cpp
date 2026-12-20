/*
    Theengs - Decode things and devices
    Copyright: (c) Florian ROBERT

    This file is part of Theengs.

    Theengs is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.
    Theengs is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.
    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "device_theengs_generic.h"

#include <cstdint>
#include <cmath>

#include <QBluetoothUuid>
#include <QBluetoothServiceInfo>
#include <QLowEnergyService>

#include <QSqlQuery>
#include <QSqlError>

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include <QDateTime>
#include <QDebug>

/* ************************************************************************** */

DeviceTheengsGeneric::DeviceTheengsGeneric(const QString &deviceAddr, const QString &deviceName,
                                           const QString &deviceModel, const QString &devicePropsJson,
                                           QObject *parent):
    DeviceTheengs(deviceAddr, deviceName, deviceModel, parent)
{
    m_deviceModel = deviceModel;

    parseTheengsProps(devicePropsJson);

    // Load initial data into the GUI (if they are no more than 12h old)
    if (m_deviceType != DeviceUtils::DEVICE_THEENGS_GENERIC) getSqlLastValues(12*60);
}

DeviceTheengsGeneric::DeviceTheengsGeneric(const QBluetoothDeviceInfo &d,
                                           const QString &deviceModel, const QString &devicePropsJson,
                                           QObject *parent):
    DeviceTheengs(d, deviceModel, parent)
{
    m_deviceModel = deviceModel;

    parseTheengsProps(devicePropsJson);

    if (m_deviceType == DeviceUtils::DEVICE_PLANTSENSOR) getSqlDeviceInfos();
    // Load initial data into the GUI (if they are no more than 12h old)
    if (m_deviceType != DeviceUtils::DEVICE_THEENGS_GENERIC) getSqlLastValues(12*60);
}

DeviceTheengsGeneric::~DeviceTheengsGeneric()
{
    //
}

/* ************************************************************************** */
/* ************************************************************************** */

void DeviceTheengsGeneric::parseTheengsProps(const QString &json)
{
    //qDebug() << "DeviceTheengsGeneric::parseTheengsProps()";
    //qDebug() << "JSON:" << json;

    QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    QJsonObject prop = doc.object()["properties"].toObject();

    // MAC address
    if (prop.contains("mac")) m_deviceAddressMAC = prop["mac"].toString();

    // Capabilities
    if (prop.contains("batt")) m_deviceCapabilities |= DeviceUtils::DEVICE_BATTERY;
    if (prop.contains("volt")) m_deviceCapabilities |= DeviceUtils::DEVICE_BATTERY;
    Q_EMIT capabilitiesUpdated();

    // Sensors
    if (prop.contains("moi")) m_deviceSensors |= DeviceUtils::SENSOR_SOIL_MOISTURE;
    if (prop.contains("fer")) m_deviceSensors |= DeviceUtils::SENSOR_SOIL_CONDUCTIVITY;
    if (prop.contains("temp")) m_deviceSensors |= DeviceUtils::SENSOR_TEMPERATURE;
    if (prop.contains("tempc")) m_deviceSensors |= DeviceUtils::SENSOR_TEMPERATURE;
    if (prop.contains("tempf")) m_deviceSensors |= DeviceUtils::SENSOR_TEMPERATURE;
    if (prop.contains("hum")) m_deviceSensors |= DeviceUtils::SENSOR_HUMIDITY;
    if (prop.contains("lux")) m_deviceSensors |= DeviceUtils::SENSOR_LUMINOSITY;
    if (prop.contains("pres")) m_deviceSensors |= DeviceUtils::SENSOR_PRESSURE;
    if (prop.contains("for")) m_deviceSensors |= DeviceUtils::SENSOR_HCHO;
    if (prop.contains("pm25")) m_deviceSensors |= DeviceUtils::SENSOR_PM25;
    if (prop.contains("pm10")) m_deviceSensors |= DeviceUtils::SENSOR_PM10;
    if (prop.contains("co2")) m_deviceSensors |= DeviceUtils::SENSOR_CO2;
    Q_EMIT sensorsUpdated();

    // Sensors (generic)
    for (auto it = prop.begin(), end = prop.end(); it != end; ++it)
    {
        QString prop_key = it.key();
        QJsonObject prop_value = it.value().toObject();

        // Don't include MAC address
        if (prop_key == "mac") continue;

        QString value_name, value_unit;
        if (prop_value.contains("name")) value_name = prop_value["name"].toString();
        if (prop_value.contains("unit")) value_unit = prop_value["unit"].toString();

        TheengsGenericData *dat = new TheengsGenericData(prop_key, value_name, value_unit, this);
        m_genericData.push_back(dat);
    }
    Q_EMIT genericDataUpdated();

    // Device mode
    m_deviceBluetoothMode = DeviceUtils::DEVICE_BLE_ADVERTISEMENT;

    // Device type
    if (hasSoilMoistureSensor() && hasSoilConductivitySensor()) m_deviceType = DeviceUtils::DEVICE_PLANTSENSOR;
    else if (hasWeight()) m_deviceType = DeviceUtils::DEVICE_THEENGS_SCALE;
    else if (hasHchoSensor() || hasCo2Sensor() || hasPM25Sensor() || hasPM10Sensor()) m_deviceType = DeviceUtils::DEVICE_ENVIRONMENTAL;
    else
    {
        // full generic?
        m_deviceType = DeviceUtils::DEVICE_THEENGS_GENERIC;

        // maybe not
        if (m_genericData.size() == 2 && hasTemperatureSensor() && hasHumiditySensor()) m_deviceType = DeviceUtils::DEVICE_THERMOMETER;
        if (m_genericData.size() == 3 && hasBatteryLevel() && hasTemperatureSensor() && hasHumiditySensor()) m_deviceType = DeviceUtils::DEVICE_THERMOMETER;
        if (m_genericData.size() == 3 && hasTemperatureSensor() && hasHumiditySensor() && hasLuminositySensor()) m_deviceType = DeviceUtils::DEVICE_ENVIRONMENTAL;
        if (m_genericData.size() == 3 && hasTemperatureSensor() && hasHumiditySensor() && hasPressureSensor()) m_deviceType = DeviceUtils::DEVICE_ENVIRONMENTAL;
        if (m_genericData.size() == 4 && hasBatteryLevel() && hasTemperatureSensor() && hasHumiditySensor() && hasLuminositySensor()) m_deviceType = DeviceUtils::DEVICE_ENVIRONMENTAL;
    }
}

/* ************************************************************************** */

void DeviceTheengsGeneric::parseTheengsAdvertisement(const QString &json)
{
    //qDebug() << "DeviceTheengsGeneric::parseTheengsAdvertisement(" << m_deviceModel << ")";
    //qDebug() << "JSON:" << json;

    QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    QJsonObject obj = doc.object();

    if (obj.contains("batt")) setBattery(obj["batt"].toInt());
    if (obj.contains("mac")) setAddressMAC(obj["mac"].toString());

    /// full generic ///
    for (auto it = obj.begin(), end = obj.end(); it != end; ++it)
    {
        QString prop_key = it.key();
        //QJsonValue prop_value = it.value();
        //QJsonObject prop_value = it.value().toObject();

        for (auto gd: m_genericData)
        {
            if (static_cast<TheengsGenericData *>(gd)->getKey() == prop_key)
            {
                static_cast<TheengsGenericData *>(gd)->setData(it.value());
                break;
            }
        }
    }
    Q_EMIT genericDataUpdated();

    /// not generic ///
    if (obj.contains("moi")) {
        if (m_soilMoisture != obj["moi"].toDouble()) {
            m_soilMoisture = obj["moi"].toDouble();
            Q_EMIT dataUpdated();
        }
    }
    if (obj.contains("fer")) {
        if (m_soilConductivity != obj["fer"].toDouble()) {
            m_soilConductivity = obj["fer"].toDouble();
            Q_EMIT dataUpdated();
        }
    }

    if (obj.contains("temp")) {
        if (m_temperature != obj["temp"].toDouble()) {
            m_temperature = obj["temp"].toDouble();
            Q_EMIT dataUpdated();
        }
    }
    if (obj.contains("tempc")) {
        if (m_temperature != obj["tempc"].toDouble()) {
            m_temperature = obj["tempc"].toDouble();
            Q_EMIT dataUpdated();
        }
    }
    if (obj.contains("hum")) {
        if (m_humidity != obj["hum"].toDouble()) {
            m_humidity = obj["hum"].toDouble();
            Q_EMIT dataUpdated();
        }
    }

    if (obj.contains("lux")) {
        if (m_luminosityLux != obj["lux"].toDouble()) {
            m_luminosityLux = obj["lux"].toDouble();
            Q_EMIT dataUpdated();
        }
    }
    if (obj.contains("pres")) {
        if (m_pressure != obj["pres"].toDouble()) {
            m_pressure = obj["pres"].toDouble();
            Q_EMIT dataUpdated();
        }
    }

    if (obj.contains("for")) {
        if (m_hcho != obj["for"].toDouble()) {
            m_hcho = obj["for"].toDouble() * 1000.0;
            Q_EMIT dataUpdated();
        }
    }
    if (obj.contains("pm25")) {
        if (m_pm_25 != obj["pm25"].toDouble()) {
            m_pm_25 = obj["pm25"].toDouble();
            Q_EMIT dataUpdated();
        }
    }
    if (obj.contains("pm10")) {
        if (m_pm_10 != obj["pm10"].toDouble()) {
            m_pm_10 = obj["pm10"].toDouble();
            Q_EMIT dataUpdated();
        }
    }
    if (obj.contains("co2")) {
        if (m_co2 != obj["co2"].toDouble()) {
            m_co2 = obj["co2"].toDouble();
            Q_EMIT dataUpdated();
        }
    }

    // live samples, for the realtime graph and the chart data
    if (m_deviceType != DeviceUtils::DEVICE_THEENGS_GENERIC)
    {
        const QDateTime now = QDateTime::currentDateTime();
        if (obj.contains("moi")) addRealtimeValue("moisture", now, m_soilMoisture);
        if (obj.contains("fer")) addRealtimeValue("conductivity", now, m_soilConductivity);
        if (obj.contains("temp") || obj.contains("tempc")) addRealtimeValue("temperature", now, m_temperature);
        if (obj.contains("hum")) addRealtimeValue("humidity", now, m_humidity);
        if (obj.contains("lux")) addRealtimeValue("illuminance", now, m_luminosityLux);
        if (obj.contains("pres")) addRealtimeValue("pressure", now, m_pressure);
        if (obj.contains("for")) addRealtimeValue("formaldehyde", now, m_hcho);
        if (obj.contains("pm25")) addRealtimeValue("pm25", now, m_pm_25);
        if (obj.contains("pm10")) addRealtimeValue("pm10", now, m_pm_10);
        if (obj.contains("co2")) addRealtimeValue("carbon_dioxide", now, m_co2);
        Q_EMIT rtGraphUpdated();
    }

    {
        m_lastUpdate = QDateTime::currentDateTime();

        refreshDataFinished(true);
    }
}

/* ************************************************************************** */
/* ************************************************************************** */

/* ************************************************************************** */

/* ************************************************************************** */

/* ************************************************************************** */

/* ************************************************************************** */
/* ************************************************************************** */

