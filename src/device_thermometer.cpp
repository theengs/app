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

#include "device_thermometer.h"

#include <QObject>
#include <QString>
#include <QByteArray>

#include <QSqlQuery>
#include <QSqlError>

/* ************************************************************************** */

DeviceThermometer::DeviceThermometer(const QString &deviceAddr, const QString &deviceName, QObject *parent):
    DeviceSensor(deviceAddr, deviceName, parent)
{
    // Load device infos, bias, limits and initial data
    if (m_dbInternal || m_dbExternal)
    {
        getSqlDeviceInfos();

        //getSqlThermoBias(); // not for Theengs
        //getSqlThermoLimits();

        // Load initial data into the GUI (if they are no more than 12h old)
        getSqlLastValues(12*60);
    }
}

DeviceThermometer::DeviceThermometer(const QBluetoothDeviceInfo &d, QObject *parent):
    DeviceSensor(d, parent)
{
    // Load device infos, bias, limits and initial data
    if (m_dbInternal || m_dbExternal)
    {
        getSqlDeviceInfos();

        //getSqlThermoBias(); // not for Theengs
        //getSqlThermoLimits();

        // Load initial data into the GUI (if they are no more than 12h old)
        getSqlLastValues(12*60);
    }
}

DeviceThermometer::~DeviceThermometer()
{
    //
}

/* ************************************************************************** */
/* ************************************************************************** */

bool DeviceThermometer::areValuesValid_thermometer(const float t) const
{
    if (t < -30.f || t > 100.f) return false;

    return true;
}

bool DeviceThermometer::addDatabaseRecord_thermometer(const int64_t timestamp, const float t)
{
    if (areValuesValid_thermometer(t))
    {
        addChartValue("temperature", QDateTime::fromSecsSinceEpoch(timestamp), t);
        return true;
    }

    qWarning() << "addDatabaseRecord_thermometer(" << m_deviceName << ") values are INVALID";
    return false;
}

/* ************************************************************************** */

bool DeviceThermometer::areValuesValid_hygrometer(const float t, const float h) const
{
    if (t <= 0.f && h <= 0.f) return false;
    if (t < -30.f || t > 100.f) return false;
    if (h < 0.f || h > 100.f) return false;

    return true;
}

bool DeviceThermometer::addDatabaseRecord_hygrometer(const int64_t timestamp,
                                                     const float t, const float h)
{
    if (areValuesValid_hygrometer(t, h))
    {
        addChartValue("temperature", QDateTime::fromSecsSinceEpoch(timestamp), t);
        addChartValue("humidity", QDateTime::fromSecsSinceEpoch(timestamp), h);
        return true;
    }

    qWarning() << "addDatabaseRecord_hygrometer(" << m_deviceName << ") values are INVALID";
    return false;
}

/* ************************************************************************** */

bool DeviceThermometer::areValuesValid_weatherstation(const float t, const float h, const float p) const
{
    if (t < -30.f || t > 100.f) return false;
    if (h < 0.f || h > 100.f) return false;
    if (p < 800.f || p > 1500.f) return false;

    return true;
}

bool DeviceThermometer::addDatabaseRecord_weatherstation(const int64_t timestamp,
                                                         const float t, const float h, const float p)
{
    if (areValuesValid_weatherstation(t, h, p))
    {
        addChartValue("temperature", QDateTime::fromSecsSinceEpoch(timestamp), t);
        addChartValue("humidity", QDateTime::fromSecsSinceEpoch(timestamp), h);
        addChartValue("pressure", QDateTime::fromSecsSinceEpoch(timestamp), p);
        return true;
    }

    qWarning() << "addDatabaseRecord_weatherstation(" << m_deviceName << ") values are INVALID";
    return false;
}

/* ************************************************************************** */
/* ************************************************************************** */

/* ************************************************************************** */

/* ************************************************************************** */
/* ************************************************************************** */
