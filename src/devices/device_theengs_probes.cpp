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

#include "device_theengs_probes.h"
#include "NotificationManager.h"
#include "SettingsManager.h"
#include "TempPresetManager.h"
#include "TempPreset.h"

#include <QBluetoothUuid>
#include <QBluetoothServiceInfo>
#include <QLowEnergyService>

#include <QSqlQuery>
#include <QSqlError>

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include <QListIterator>
#include <QDebug>

/* ************************************************************************** */

DeviceTheengsProbes::DeviceTheengsProbes(const QString &deviceAddr, const QString &deviceName,
                                         const QString &deviceModel, const QString &devicePropsJson,
                                         QObject *parent):
    DeviceTheengs(deviceAddr, deviceName, deviceModel, parent)
{
    m_deviceModel = deviceModel;
    m_deviceType = DeviceUtils::DEVICE_THEENGS_PROBE;
    m_deviceBluetoothMode = DeviceUtils::DEVICE_BLE_ADVERTISEMENT;

    parseTheengsProps(devicePropsJson);

    if (m_deviceModel != "TPMS")
    {
        if (hasSetting("preset")) m_preset = getSetting("preset").toString();
    }

    // Load initial data into the GUI (if they are no more than 12h old)
    getSqlLastValues(12*60);
}

DeviceTheengsProbes::DeviceTheengsProbes(const QBluetoothDeviceInfo &d,
                                         const QString &deviceModel, const QString &devicePropsJson,
                                         QObject *parent):
    DeviceTheengs(d, deviceModel, parent)
{
    m_deviceModel = deviceModel;
    m_deviceType = DeviceUtils::DEVICE_THEENGS_PROBE;
    m_deviceBluetoothMode = DeviceUtils::DEVICE_BLE_ADVERTISEMENT;

    parseTheengsProps(devicePropsJson);

    if (m_deviceModel != "TPMS")
    {
        if (hasSetting("preset")) m_preset = getSetting("preset").toString();
    }

    // Load initial data into the GUI (if they are no more than 12h old)
    getSqlLastValues(12*60);
}

DeviceTheengsProbes::~DeviceTheengsProbes()
{
    //
}

/* ************************************************************************** */

void DeviceTheengsProbes::setPreset(const QString &p)
{
    if (m_preset != p)
    {
        m_preset = p;
        setSetting("preset", p);
        Q_EMIT presetUpdated();
    }
}

/* ************************************************************************** */
/* ************************************************************************** */

void DeviceTheengsProbes::parseTheengsProps(const QString &json)
{
    //qDebug() << "DeviceTheengsProbes::parseTheengsProps()";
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
    if (prop.contains("alarm") && prop.contains("count") && prop.contains("pres"))
    {
        if (prop.contains("pressure1")) m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_PRESSURE_1;
        if (prop.contains("pressure2")) m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_PRESSURE_2;
        if (prop.contains("pressure3")) m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_PRESSURE_3;
        if (prop.contains("pressure4")) m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_PRESSURE_4;

        if (m_deviceName.contains("TPMS") || m_deviceModel.contains("TPMS"))
        {
            m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_PRESSURE_1;
            m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_PRESSURE_2;
            m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_PRESSURE_3;
            m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_PRESSURE_4;
        }
    }
    else
    {
        if (prop.contains("tempc")) m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_TEMPERATURE_1;
        if (prop.contains("tempc1")) m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_TEMPERATURE_1;
        if (prop.contains("tempc2")) m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_TEMPERATURE_2;
        if (prop.contains("tempc3")) m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_TEMPERATURE_3;
        if (prop.contains("tempc4")) m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_TEMPERATURE_4;
        if (prop.contains("tempc5")) m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_TEMPERATURE_5;
        if (prop.contains("tempc6")) m_deviceSensorsTheengs |= DeviceUtilsTheengs::SENSOR_TEMPERATURE_6;
    }
    Q_EMIT sensorsUpdated();
}

/* ************************************************************************** */

void DeviceTheengsProbes::parseTheengsAdvertisement(const QString &json)
{
    //qDebug() << "DeviceTheengsProbes::parseTheengsAdvertisement()";
    //qDebug() << "JSON:" << json;

    QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    QJsonObject obj = doc.object();

    if (obj.contains("batt")) setBattery(obj["batt"].toInt());
    if (obj.contains("mac")) setAddressMAC(obj["mac"].toString());

    int tmps_idx = -1;

    if (obj["model"].toString() == "TPMS")
    {
        tmps_idx = obj["count"].toInt();
        float pres = obj["pres"].toDouble() * 1000.f;
        float temp = obj["tempc"].toDouble();
        int batt = obj["batt"].toInt();
        bool alarm = obj["alarm"].toBool();

        if (tmps_idx == 1)
        {
            m_pressure1 = pres;
            m_temperature1 = temp;
            m_battery1 = batt;
            m_alarm1 = alarm;
        }
        else if (tmps_idx == 2)
        {
            m_pressure2 = pres;
            m_temperature2 = temp;
            m_battery2 = batt;
            m_alarm2 = alarm;
        }
        else if (tmps_idx == 3)
        {
            m_pressure3 = pres;
            m_temperature3 = temp;
            m_battery3 = batt;
            m_alarm3 = alarm;
        }
        else if (tmps_idx == 4)
        {
            m_pressure4 = pres;
            m_temperature4 = temp;
            m_battery4 = batt;
            m_alarm4 = alarm;
        }
    }
    else // temperature probes
    {
        // The H5055 is the only currently-supported probe that broadcasts
        // one probe pair at a time (1&2, 3&4, or 5&6, gated by bits 2-3 of
        // manufacturerdata[10] in H5055_json.h). Wiping all six slots on
        // every advertisement would erase the previous pair's values before
        // they can be merged with the new pair's, leaving only the most
        // recent pair "live" — every probe outside that pair appears as
        // disconnected ("-") even though it was just reported. See
        // theengs/decoder#92 (AJolly's "App still thinks the thermometer is
        // offline" report). Other probe devices (Inkbird IBT-2X/4XS/6XS,
        // Xiaomi pressure monitors) include every probe in every broadcast
        // and rely on the wipe-then-set pattern to surface disconnected
        // probes — keep their behavior untouched.
        //
        // Match m_deviceModel exactly against the Theengs Decoder model_id
        // ("H5055" — see thirdparty/TheengsDecoder/src/devices/H5055_json.h),
        // mirroring how DeviceManager_theengs.cpp branches on deviceModelID
        // (== "BM2", == "X1", == "W270160X", …). Substring would loose-match
        // hypothetical variants ("H5055X") that may not share the quirk.
        if (m_deviceModel != "H5055")
        {
            m_temperature1 = -99.f;
            m_temperature2 = -99.f;
            m_temperature3 = -99.f;
            m_temperature4 = -99.f;
            m_temperature5 = -99.f;
            m_temperature6 = -99.f;
        }

        QDateTime ts = QDateTime::currentDateTime();

        if (obj.contains("tempc") || obj.contains("tempc1")) {
            if (obj.contains("tempc")) m_temperature1 = obj["tempc"].toDouble();
            if (obj.contains("tempc1")) m_temperature1 = obj["tempc1"].toDouble();

            addRealtimeValue("temperature1", ts, m_temperature1);
            if (m_capture_started) Q_EMIT rtProbe1Updated();
        }
        if (obj.contains("tempc2")) {
            m_temperature2 = obj["tempc2"].toDouble();
            addRealtimeValue("temperature2", ts, m_temperature2);
            if (m_capture_started) Q_EMIT rtProbe2Updated();
        }
        if (obj.contains("tempc3")) {
            m_temperature3 = obj["tempc3"].toDouble();
            addRealtimeValue("temperature3", ts, m_temperature3);
            if (m_capture_started) Q_EMIT rtProbe3Updated();
        }
        if (obj.contains("tempc4")) {
            m_temperature4 = obj["tempc4"].toDouble();
            addRealtimeValue("temperature4", ts, m_temperature4);
            if (m_capture_started) Q_EMIT rtProbe4Updated();
        }
        if (obj.contains("tempc5")) {
            m_temperature5 = obj["tempc5"].toDouble();
            addRealtimeValue("temperature5", ts, m_temperature5);
            if (m_capture_started) Q_EMIT rtProbe5Updated();
        }
        if (obj.contains("tempc6")) {
            m_temperature6 = obj["tempc6"].toDouble();
            addRealtimeValue("temperature6", ts, m_temperature6);
            if (m_capture_started) Q_EMIT rtProbe6Updated();
        }

        // Update RT graph
        Q_EMIT rtGraphUpdated();

        // Notification?
        if (m_capture_started)
        {
            NotificationManager *nm = NotificationManager::getInstance();
            TempPresetManager *tpm = TempPresetManager::getInstance();

            TempPreset *tp = nullptr;
            if (nm && tpm)
            {
                tp = tpm->getPreset(m_preset);
            }

            if (tp)
            {
                for (int i = 0; i < 6; i++)
                {
                    float temp = -99.f;
                    if (i == 0) temp = m_temperature1;
                    else if (i == 1) temp = m_temperature2;
                    else if (i == 2) temp = m_temperature3;
                    else if (i == 3) temp = m_temperature4;
                    else if (i == 4) temp = m_temperature5;
                    else if (i == 5) temp = m_temperature6;

                    if (temp > -80)
                    {
                        int capture_range_is = tp->getPresetRangeFromTemp(temp);

                        if (capture_range_is != m_capture_range_was[i])
                        {
                            QString title;
                            QString notif;

                            if (m_capture_range_was[i] == -3)
                            {
                                // init
                            }
                            else
                            {
                                QString namestr = m_deviceName;
                                if (!m_locationName.isEmpty()) namestr = m_locationName;

                                float min = tp->getPresetRangeTempMin_fromRangeIndex(capture_range_is);
                                float max = tp->getPresetRangeTempMax_fromRangeIndex(capture_range_is);
                                QString unitstr = "°C";
                                if (SettingsManager::getInstance()->getAppUnits() != 0)
                                {
                                    min = (1.8f * min) + 32.f;
                                    max = (1.8f * max) + 32.f;
                                    unitstr = "°F";
                                }

                                QString rangestr;
                                if (min > -80 && max > -80) rangestr =  QString::number(min) + unitstr + " - " + QString::number(max) + unitstr;
                                else if (min > -80 && max < -80) rangestr =  QString::number(min) + unitstr + " and up";

                                title = namestr + " probe #" + QString::number(i+1) + " alert";

                                if (capture_range_is == -2) // above last range
                                {
                                    notif = "Above " + tp->getName() + " last range " + rangestr +
                                            " (" + tp->getPresetRangeName_fromRangeIndex(capture_range_is) + ")";
                                }
                                else if (capture_range_is == -1) // below first range
                                {
                                    notif = "Below " + tp->getName() + " first range " + rangestr +
                                            " (" + tp->getPresetRangeName_fromRangeIndex(capture_range_is) + ")";
                                }
                                else // inside range #i
                                {
                                    notif = "Inside " + tp->getName() + " range " + rangestr +
                                            " (" + tp->getPresetRangeName_fromRangeIndex(capture_range_is) + ")";
                                }
                            }

                            if (!title.isEmpty() && !notif.isEmpty())
                            {
                                nm->setNotification(title, notif, 16);
                            }

                            m_capture_range_was[i] = capture_range_is;
                        }
                    }
                }
            }
        }
    }

    {
        m_lastUpdate = QDateTime::currentDateTime();

        // chart data, the probes go through addRealtimeValue(), the tires one at a time
        if (obj["model"].toString() == "TPMS" && tmps_idx >= 1 && tmps_idx <= 4)
        {
            const float t[4] = { m_temperature1, m_temperature2, m_temperature3, m_temperature4 };
            const int p[4] = { m_pressure1, m_pressure2, m_pressure3, m_pressure4 };
            const int b[4] = { m_battery1, m_battery2, m_battery3, m_battery4 };
            const bool a[4] = { m_alarm1, m_alarm2, m_alarm3, m_alarm4 };
            const QString i = QString::number(tmps_idx);
            addChartValue("temperature" + i, m_lastUpdate, t[tmps_idx-1]);
            addChartValue("pressure" + i, m_lastUpdate, p[tmps_idx-1]);
            addChartValue("battery" + i, m_lastUpdate, b[tmps_idx-1]);
            addChartValue("alarm" + i, m_lastUpdate, a[tmps_idx-1] ? 1.f : 0.f);
        }

        refreshDataFinished(true);
    }
}

/* ************************************************************************** */

void DeviceTheengsProbes::startRtCapture(bool start)
{
    if (m_capture_started != start)
    {
        m_capture_started = start;

        if (m_capture_started) qDebug() << "DeviceTheengsProbes::startRtCapture()" << getAddress() << getName();
        else qDebug() << "DeviceTheengsProbes::stopRtCapture()" << getAddress() << getName();

        // init ranges
        for (int i = 0; i < 6; i++)
        {
            m_capture_range_was.push_back(-3);
        }
    }
}

/* ************************************************************************** */

/* ************************************************************************** */
