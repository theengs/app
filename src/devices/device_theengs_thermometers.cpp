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

#include "device_theengs_thermometers.h"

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

DeviceTheengsThermometers::DeviceTheengsThermometers(const QString &deviceAddr, const QString &deviceName,
                                                     const QString &deviceModel, const QString &devicePropsJson,
                                                     QObject *parent):
    DeviceTheengs(deviceAddr, deviceName, deviceModel, parent)
{
    m_deviceModel = deviceModel;
    m_deviceType = DeviceUtils::DEVICE_THEENGS_THERMOMETER;
    m_deviceBluetoothMode = DeviceUtils::DEVICE_BLE_ADVERTISEMENT;

    parseTheengsProps(devicePropsJson);
    getSqlLastValues(12*60);
}

DeviceTheengsThermometers::DeviceTheengsThermometers(const QBluetoothDeviceInfo &d,
                                                     const QString &deviceModel, const QString &devicePropsJson,
                                                     QObject *parent):
    DeviceTheengs(d, deviceModel, parent)
{
    m_deviceModel = deviceModel;
    m_deviceType = DeviceUtils::DEVICE_THEENGS_THERMOMETER;
    m_deviceBluetoothMode = DeviceUtils::DEVICE_BLE_ADVERTISEMENT;

    parseTheengsProps(devicePropsJson);
    getSqlLastValues(12*60);
}

DeviceTheengsThermometers::~DeviceTheengsThermometers()
{
    //
}

/* ************************************************************************** */
/* ************************************************************************** */

void DeviceTheengsThermometers::parseTheengsProps(const QString &json)
{
    //qDebug() << "DeviceTheengsThermometers::parseTheengsProps()";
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
    if (prop.contains("temp")) m_deviceSensors |= DeviceUtils::SENSOR_TEMPERATURE;
    if (prop.contains("tempc")) m_deviceSensors |= DeviceUtils::SENSOR_TEMPERATURE;
    if (prop.contains("tempf")) m_deviceSensors |= DeviceUtils::SENSOR_TEMPERATURE;
    if (prop.contains("hum")) m_deviceSensors |= DeviceUtils::SENSOR_HUMIDITY;
    if (prop.contains("lux")) m_deviceSensors |= DeviceUtils::SENSOR_LUMINOSITY;
    if (prop.contains("pres")) m_deviceSensors |= DeviceUtils::SENSOR_PRESSURE;
    Q_EMIT sensorsUpdated();
}

/* ************************************************************************** */

void DeviceTheengsThermometers::parseTheengsAdvertisement(const QString &json)
{
    //qDebug() << "DeviceTheengsThermometers::parseTheengsAdvertisement()";
    //qDebug() << "JSON:" << json;

    ///
    QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    QJsonObject obj = doc.object();

    if (obj.contains("batt")) setBattery(obj["batt"].toInt());
    if (obj.contains("mac")) setAddressMAC(obj["mac"].toString());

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

    // live samples, for the realtime graph
    {
        const QDateTime now = QDateTime::currentDateTime();
        if (obj.contains("temp") || obj.contains("tempc")) addRealtimeValue("temperature", now, m_temperature);
        if (obj.contains("hum")) addRealtimeValue("humidity", now, m_humidity);
        Q_EMIT rtGraphUpdated();
    }

    ///
    m_lastUpdate = QDateTime::currentDateTime();

    refreshDataFinished(true);
}

/* ************************************************************************** */
/* ************************************************************************** */

/* ************************************************************************** */
/* ************************************************************************** */

/* ************************************************************************** */
/* ************************************************************************** */

