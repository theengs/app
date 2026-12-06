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

#include "device_plantsensor.h"

#include <QSqlQuery>
#include <QSqlError>

#include <QString>
#include <QByteArray>

/* ************************************************************************** */

DevicePlantSensor::DevicePlantSensor(const QString &deviceAddr, const QString &deviceName, QObject *parent):
    DeviceSensor(deviceAddr, deviceName, parent)
{
    // Load device infos, bias, limits and initial data
    if (m_dbInternal || m_dbExternal)
    {
        getSqlDeviceInfos();

        //getSqlPlantBias(); // not for Theengs
        //getSqlPlantLimits();

        // Load initial data into the GUI (if they are no more than 12h old)
        getSqlLastValues(12*60);

        // Load plant & journal entries
        //loadPlant(); // not for Theengs
    }

    // Device infos
    m_deviceInfos = new DeviceInfos(this);
    m_deviceInfos->loadSlow(m_deviceName, m_deviceModel, m_deviceModelID);
}

DevicePlantSensor::DevicePlantSensor(const QBluetoothDeviceInfo &d, QObject *parent):
    DeviceSensor(d, parent)
{
    // Load device infos, bias, limits and initial data
    if (m_dbInternal || m_dbExternal)
    {
        getSqlDeviceInfos();

        //getSqlPlantBias(); // not for Theengs
        //getSqlPlantLimits();

        // Load initial data into the GUI (if they are no more than 12h old)
        getSqlLastValues(12*60);

        // Load plant & journal entries
        //loadPlant(); // not for Theengs
    }

    // Device infos
    m_deviceInfos = new DeviceInfos(this);
    m_deviceInfos->loadSlow(m_deviceName, m_deviceModel, m_deviceModelID);
}

DevicePlantSensor::~DevicePlantSensor()
{
    qDeleteAll(m_journal_entries);
    m_journal_entries.clear();
}

/* ************************************************************************** */
/* ************************************************************************** */

bool DevicePlantSensor::areValuesValid(const int sm, const int sc, const float st, const float w,
                                       const float t, const float h, const int l) const
{
    if (sm < 0 || sm > 100) return false;
    if (sc < 0 || sc > 10000) return false;
    if (t < -30.f || t > 100.f) return false;

    if (hasSoilTemperatureSensor())
    {
        if (st < -10.f || t > 100.f) return false;
    }

    if (hasHumiditySensor())
    {
        if (h < 0.f || h > 100.f) return false;
    }

    if (hasLuminositySensor())
    {
        if (l < 0 || l > 200000) return false;
    }

    if (hasWaterTank())
    {
        if (w < 0.f || w > 10.f) return false;
    }

    return true;
}

bool DevicePlantSensor::addDatabaseRecord(const int64_t timestamp,
                                          const int sm, const int sc, const float st, const float w,
                                          const float t, const float h, const int l)
{
    if (areValuesValid(sm, sc, st, w, t, h, l))
    {
        addChartValue("moisture", QDateTime::fromSecsSinceEpoch(timestamp), sm);
        addChartValue("conductivity", QDateTime::fromSecsSinceEpoch(timestamp), sc);
        addChartValue("soil_temperature", QDateTime::fromSecsSinceEpoch(timestamp), st);
        addChartValue("water_tank", QDateTime::fromSecsSinceEpoch(timestamp), w);
        addChartValue("temperature", QDateTime::fromSecsSinceEpoch(timestamp), t);
        addChartValue("humidity", QDateTime::fromSecsSinceEpoch(timestamp), h);
        addChartValue("illuminance", QDateTime::fromSecsSinceEpoch(timestamp), l);
        return true;
    }

    qWarning() << "addDatabaseRecord_plants(" << m_deviceName << ") values are INVALID";
    return false;
}

/* ************************************************************************** */
/* ************************************************************************** */

bool DevicePlantSensor::loadPlant()
{
    //qDebug() << "DevicePlantSensor::loadPlant()";
    bool status = false;

    // not for Theengs

    return status;
}

bool DevicePlantSensor::loadJournalEntries()
{
    //qDebug() << "DevicePlantSensor::loadJournalEntries()";
    bool status = false;

    // not for Theengs

    return status;
}

bool DevicePlantSensor::addJournalEntry(const int type, const QDateTime &date, const QString &comment)
{
    //qDebug() << "DevicePlantSensor::addJournalEntry()" << m_deviceAddress << type << date << comment;

    // not for Theengs
    Q_UNUSED(type)
    Q_UNUSED(date)
    Q_UNUSED(comment)

    return false;
}

bool DevicePlantSensor::removeJournalEntry(const int id)
{
    //qDebug() << "DevicePlantSensor::removeJournalEntry() id #" << id;

    // not for Theengs
    Q_UNUSED(id)

    return false;
}

/* ************************************************************************** */

void DevicePlantSensor::setPlantName(const QString &plant)
{
    //qDebug() << "DevicePlantSensor::setPlantName()" << plant;

    // not for Theengs
    Q_UNUSED(plant)
}

void DevicePlantSensor::resetPlant()
{
    //qDebug() << "DevicePlantSensor::resetPlant()" << plant;

    // not for Theengs
}

void DevicePlantSensor::resetLimits()
{
    // not for Theengs
}

/* ************************************************************************** */
/* ************************************************************************** */

/* ************************************************************************** */

/* ************************************************************************** */
