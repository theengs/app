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

#include "device_theengs_batterymonitors.h"

#include <QBluetoothUuid>
#include <QBluetoothServiceInfo>
#include <QLowEnergyService>

#include <QSqlQuery>
#include <QSqlError>

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include <QDateTime>
#include <QHash>
#include <QListIterator>
#include <QDebug>

/* ************************************************************************** */

DeviceTheengsBatteryMonitors::DeviceTheengsBatteryMonitors(const QString &deviceAddr,
                                                           const QString &deviceName,
                                                           const QString &deviceModel,
                                                           const QString &devicePropsJson,
                                                           QObject *parent):
    DeviceTheengs(deviceAddr, deviceName, deviceModel, parent)
{
    m_deviceModel = deviceModel;
    m_deviceType = DeviceUtils::DEVICE_THEENGS_BATTERYMONITOR;
    m_deviceBluetoothMode = DeviceUtils::DEVICE_BLE_ADVERTISEMENT;

    parseTheengsProps(devicePropsJson);

    if (m_deviceModel == "BM2" || m_deviceModel == "BM6")
    {
        if (hasSetting("preset")) m_preset = getSetting("preset").toString();
    }
}

DeviceTheengsBatteryMonitors::DeviceTheengsBatteryMonitors(const QBluetoothDeviceInfo &d,
                                                           const QString &deviceModel,
                                                           const QString &devicePropsJson,
                                                           QObject *parent):
    DeviceTheengs(d, deviceModel, parent)
{
    m_deviceModel = deviceModel;
    m_deviceType = DeviceUtils::DEVICE_THEENGS_BATTERYMONITOR;
    m_deviceBluetoothMode = DeviceUtils::DEVICE_BLE_ADVERTISEMENT;

    parseTheengsProps(devicePropsJson);

    if (m_deviceModel == "BM2" || m_deviceModel == "BM6")
    {
        if (hasSetting("preset")) m_preset = getSetting("preset").toString();
    }
}

DeviceTheengsBatteryMonitors::~DeviceTheengsBatteryMonitors()
{
    //
}

/* ************************************************************************** */
/* ************************************************************************** */

void DeviceTheengsBatteryMonitors::setPreset(const QString &p)
{
    if (m_preset != p)
    {
        m_preset = p;
        setSetting("preset", p);
        Q_EMIT presetUpdated();
    }
}

/* ************************************************************************** */

bool DeviceTheengsBatteryMonitors::areValuesValid_voltagepercent(const float v, const int p) const
{
    return areValuesValid_voltage(v) && areValuesValid_percent(p);
}

bool DeviceTheengsBatteryMonitors::areValuesValid_voltage(const float v) const
{
    return (v > -20.f && v < 20.f);
}

bool DeviceTheengsBatteryMonitors::areValuesValid_percent(const int p) const
{
    return (p >= 0 && p <= 100);
}

/* ************************************************************************** */

/* ************************************************************************** */

bool DeviceTheengsBatteryMonitors::addRealtimeRecord_voltagepercent(const QDateTime &timestamp, const float v, const int p)
{
    //qDebug() << "DeviceTheengsBatteryMonitors::addRealtimeRecord_voltagepercent()" << v << p;
    return addRealtimeRecord_voltage(timestamp, v) && addRealtimeRecord_percent(timestamp, p);
}

bool DeviceTheengsBatteryMonitors::addRealtimeRecord_voltage(const QDateTime &timestamp, const float v)
{
    //qDebug() << "DeviceTheengsBatteryMonitors::addRealtimeRecord_voltage()" << v;
    bool status = true;

    if (areValuesValid_voltage(v))
    {
        // rt data
        addRealtimeValue("voltage", timestamp, v);
        Q_EMIT rtGraphUpdated();
    }
    else
    {
        qWarning() << "areValuesValid_voltage(" << m_deviceName << v << ") values are INVALID";
        status = false;
    }

    return status;
}

bool DeviceTheengsBatteryMonitors::addRealtimeRecord_percent(const QDateTime &timestamp, const int p)
{
    //qDebug() << "DeviceTheengsBatteryMonitors::addRealtimeRecord_percent()" << p;
    bool status = true;

    if (areValuesValid_percent(p))
    {
        // rt data
        addRealtimeValue("battery", timestamp, p);
        Q_EMIT rtGraphUpdated();
    }
    else
    {
        qWarning() << "areValuesValid_percent(" << m_deviceName << p << ") values are INVALID";
        status = false;
    }

    return status;
}

/* ************************************************************************** */
/* ************************************************************************** */

void DeviceTheengsBatteryMonitors::parseTheengsProps(const QString &json)
{
    //qDebug() << "DeviceTheengsBatteryMonitors::parseTheengsProps()";
    //qDebug() << "JSON:" << json;

    QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    QJsonObject prop = doc.object()["properties"].toObject();

    // JSON: "{\"properties\":{\"batt\":{\"unit\":\"%\",\"name\":\"battery\"},\"device\":{\"unit\":\"string\",\"name\":\"tracker device\"}}}"

    // MAC address
    if (prop.contains("mac")) m_deviceAddressMAC = prop["mac"].toString();

    // Capabilities
    //if (prop.contains("batt")) m_deviceCapabilities |= DeviceUtils::DEVICE_BATTERY;
    //if (prop.contains("volt")) m_deviceCapabilities |= DeviceUtils::DEVICE_BATTERY;
    //Q_EMIT capabilitiesUpdated();

    // Sensors
    //if (prop.contains("batt")) m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_BATTERY_PERCENT;
    Q_EMIT sensorsUpdated();
}

/* ************************************************************************** */
/* ************************************************************************** */

void DeviceTheengsBatteryMonitors::parseTheengsAdvertisement(const QString &json)
{
    //qDebug() << "DeviceTheengsBatteryMonitors::parseTheengsAdvertisement()";
    //qDebug() << "JSON:" << json;

    QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    QJsonObject obj = doc.object();

    //if (obj.contains("batt")) setBattery(obj["batt"].toInt());
    if (obj.contains("mac")) setAddressMAC(obj["mac"].toString());

    // JSON: "{\"id\":\"61:57:43:01:5C:3D\",\"name\":\"BM2\",\"rssi\":0,\"brand\":\"GENERIC\",\"model\":\"BM2 Battery Monitor\",\"model_id\":\"BM2\",\"type\":\"BATT\",\"track\":true,\"batt\":68,\"device\":\"BM2 Tracker\"}"

    if (obj["model_id"].toString() == "BM2" || obj["model_id"].toString() == "BM6")
    {
        int battery = obj["batt"].toInt();
        //bool track = obj["track"].toBool(); // unused
        //QString device = obj["device"].toString(); // unused

        // valid data?
        if (areValuesValid_percent(battery))
        {
            m_lastUpdate = QDateTime::currentDateTime();

            // changes?
            if (m_batteryPercent != battery)
            {
                m_batteryPercent = battery;
                Q_EMIT dataUpdated();
            }

            // realtime graph and chart data
            addRealtimeRecord_percent(m_lastUpdate, battery);

            refreshDataFinished(true);
        }
    }
}

/* ************************************************************************** */
/* ************************************************************************** */

