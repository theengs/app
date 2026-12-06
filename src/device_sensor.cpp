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

#include "device_sensor.h"
#include "device_firmwares.h"
#include "utils_versionchecker.h"

#include "DeviceManager.h"
#include "SettingsManager.h"
#include "NotificationManager.h"

#include <QSqlQuery>
#include <QSqlError>

#include <QDateTime>
#include <QGuiApplication>
#include <QSet>
#include <QPointF>

#include <algorithm>
#include <type_traits>
#include <QTimer>
#include <QDebug>

/* ************************************************************************** */

DeviceSensor::DeviceSensor(const QString &deviceAddr, const QString &deviceName, QObject *parent) :
    Device(deviceAddr, deviceName, parent)
{
    // Configure timeout timer
    m_timeoutTimer.setSingleShot(true);
    connect(&m_timeoutTimer, &QTimer::timeout, this, &DeviceSensor::actionTimedOut);

    // Configure update timer (only started on desktop)
    connect(&m_updateTimer, &QTimer::timeout, this, &DeviceSensor::refreshStart);

    initChartData();
}

DeviceSensor::DeviceSensor(const QBluetoothDeviceInfo &d, QObject *parent) :
    Device(d, parent)
{
    // Configure timeout timer
    m_timeoutTimer.setSingleShot(true);
    connect(&m_timeoutTimer, &QTimer::timeout, this, &DeviceSensor::actionTimedOut);

    // Configure update timer (only started on desktop)
    connect(&m_updateTimer, &QTimer::timeout, this, &DeviceSensor::refreshStart);

    initChartData();
}

DeviceSensor::~DeviceSensor()
{
    if (m_deviceInfos) delete m_deviceInfos;

    qDeleteAll(m_chartData_history_month);
    m_chartData_history_month.clear();
    qDeleteAll(m_chartData_history_week);
    m_chartData_history_week.clear();
    qDeleteAll(m_chartData_history_day);
    m_chartData_history_day.clear();

    qDeleteAll(m_chartData_minmax);
    m_chartData_minmax.clear();

    qDeleteAll(m_chartData_env);
    m_chartData_env.clear();
}

/* ************************************************************************** */
/* ************************************************************************** */

void DeviceSensor::refreshDataFinished(bool status, bool cached)
{
    //qDebug() << "DeviceSensor::refreshDataFinished()" << getAddress() << getName();

    Device::refreshDataFinished(status, cached);

    if (status == true)
    {
        // Plant sensor?
        if (isPlantSensor())
        {
            SettingsManager *sm = SettingsManager::getInstance();
            NotificationManager *nm = NotificationManager::getInstance();
            if (!sm || !nm) return;

            // Reorder the device list by water level, if needed
            if (sm->getOrderBy() == "waterlevel")
            {
                // FIXME
                //if (parent()) static_cast<DeviceManager *>(parent())->invalidate();
            }
        }
    }
}

/* ************************************************************************** */

void DeviceSensor::refreshHistoryFinished(bool status)
{
    //qDebug() << "DeviceSensor::refreshHistoryFinished()" << getAddress() << getName();

    Device::refreshHistoryFinished(status);

    m_history_entryCount = -1;
    m_history_entryIndex = -1;
    m_history_sessionCount = -1;
    m_history_sessionRead = -1;

    if (m_lastHistorySync.isValid())
    {
        // Write last sync
        QSqlQuery updateDeviceLastSync;
        updateDeviceLastSync.prepare("UPDATE devices SET lastSync = :sync WHERE deviceAddr = :deviceAddr");
        updateDeviceLastSync.bindValue(":sync", m_lastHistorySync.toString("yyyy-MM-dd hh:mm:ss"));
        updateDeviceLastSync.bindValue(":deviceAddr", getAddress());
        if (updateDeviceLastSync.exec() == false)
        {
            qWarning() << "> updateDeviceLastSync.exec() ERROR"
                       << updateDeviceLastSync.lastError().type() << ":" << updateDeviceLastSync.lastError().text();
        }
    }
}

/* ************************************************************************** */
/* ************************************************************************** */

bool DeviceSensor::getSqlDeviceInfos()
{
    //qDebug() << "DeviceSensor::getSqlDeviceInfos(" << m_deviceAddress << ")";
    bool status = Device::getSqlDeviceInfos();

    if ((m_deviceName == "Flower care" || m_deviceName == "Flower mate") && (m_deviceFirmware.size() == 5))
    {
        if (VersionChecker(m_deviceFirmware) >= VersionChecker(LATEST_KNOWN_FIRMWARE_FLOWERCARE))
        {
            m_firmware_uptodate = true;
            Q_EMIT sensorUpdated();
        }
    }
    else if ((m_deviceName.startsWith("Flower power")) && (m_deviceFirmware.size() == 5))
    {
        if (VersionChecker(m_deviceFirmware) >= VersionChecker(LATEST_KNOWN_FIRMWARE_FLOWERPOWER))
        {
            m_firmware_uptodate = true;
            Q_EMIT sensorUpdated();
        }
    }
    else if ((m_deviceName == "ropot") && (m_deviceFirmware.size() == 5))
    {
        if (VersionChecker(m_deviceFirmware) >= VersionChecker(LATEST_KNOWN_FIRMWARE_ROPOT))
        {
            m_firmware_uptodate = true;
            Q_EMIT sensorUpdated();
        }
    }
    else if ((m_deviceName.startsWith("Parrot pot")) && (m_deviceFirmware.size() == 6))
    {
        if (VersionChecker(m_deviceFirmware) >= VersionChecker(LATEST_KNOWN_FIRMWARE_PARROTPOT))
        {
            m_firmware_uptodate = true;
            Q_EMIT sensorUpdated();
        }
    }
    else if ((m_deviceName == "MJ_HT_V1") && (m_deviceFirmware.size() == 8))
    {
        if (VersionChecker(m_deviceFirmware) >= VersionChecker(LATEST_KNOWN_FIRMWARE_HYGROTEMP_LYWSDCGQ))
        {
            m_firmware_uptodate = true;
            Q_EMIT sensorUpdated();
        }
    }
    else if ((m_deviceName == "ClearGrass Temp & RH") && (m_deviceFirmware.size() == 10))
    {
        if (VersionChecker(m_deviceFirmware) >= VersionChecker(LATEST_KNOWN_FIRMWARE_HYGROTEMP_EINK))
        {
            m_firmware_uptodate = true;
            Q_EMIT sensorUpdated();
        }
    }
    else if ((m_deviceName.startsWith("Qingping Temp & RH")) && (m_deviceFirmware.size() == 10))
    {
        if (VersionChecker(m_deviceFirmware) >= VersionChecker(LATEST_KNOWN_FIRMWARE_HYGROTEMP_EINK))
        {
            m_firmware_uptodate = true;
            Q_EMIT sensorUpdated();
        }
    }
    else if ((m_deviceName == "LYWSD02") && (m_deviceFirmware.size() == 10))
    {
        if (VersionChecker(m_deviceFirmware) >= VersionChecker(LATEST_KNOWN_FIRMWARE_HYGROTEMP_CLOCK))
        {
            m_firmware_uptodate = true;
            Q_EMIT sensorUpdated();
        }
    }
    else if ((m_deviceName == "LYWSD03MMC") && (m_deviceFirmware.size() == 10))
    {
        if (VersionChecker(m_deviceFirmware) >= VersionChecker(LATEST_KNOWN_FIRMWARE_HYGROTEMP_LYWSD03MMC))
        {
            m_firmware_uptodate = true;
            Q_EMIT sensorUpdated();
        }
    }
    else if ((m_deviceName == "XMWSDJO4MMC") && (m_deviceFirmware.size() == 10))
    {
        if (VersionChecker(m_deviceFirmware) >= VersionChecker(LATEST_KNOWN_FIRMWARE_HYGROTEMP_XMWSDJO4MMC))
        {
            m_firmware_uptodate = true;
            Q_EMIT sensorUpdated();
        }
    }
    else if ((m_deviceName == "MHO-C401") && (m_deviceFirmware.size() == 10))
    {
        if (VersionChecker(m_deviceFirmware) >= VersionChecker(LATEST_KNOWN_FIRMWARE_HYGROTEMP_MHOC401))
        {
            m_firmware_uptodate = true;
            Q_EMIT sensorUpdated();
        }
    }

    return status;
}

/* ************************************************************************** */
/* ************************************************************************** */

bool DeviceSensor::getSqlPlantBias()
{
    //qDebug() << "DeviceSensor::getSqlPlantBias(" << m_deviceAddress << ")";
    bool status = false;

    if (m_dbInternal || m_dbExternal)
    {
        QSqlQuery getBias;
        getBias.prepare("SELECT soilMoisture_bias, soilConductivity_bias, soilTemperature_bias, soilPH_bias," \
                        " temperature_bias, humidity_bias, luminosity_bias " \
                        "FROM plantBias WHERE deviceAddr = :deviceAddr");
        getBias.bindValue(":deviceAddr", getAddress());

        if (getBias.exec())
        {
            while (getBias.next())
            {
                m_soilMoisture_bias = getBias.value(0).toFloat();
                m_soilConductivity_bias = getBias.value(1).toFloat();
                m_soilTemperature_bias = getBias.value(2).toFloat();
                m_soilPH_bias = getBias.value(3).toFloat();
                m_temperature_bias = getBias.value(4).toFloat();
                m_humidity_bias = getBias.value(5).toFloat();
                m_luminosity_bias = getBias.value(6).toFloat();

                status = true;
                Q_EMIT biasUpdated();
            }
        }
        else
        {
            qWarning() << "> getBias.exec(plant) ERROR"
                       << getBias.lastError().type() << ":" << getBias.lastError().text();
        }
    }

    return status;
}

bool DeviceSensor::setSqlPlantBias()
{
    //qDebug() << "DeviceSensor::setSqlPlantBias(" << m_deviceAddress << ")";
    bool status = false;

    if (m_dbInternal || m_dbExternal)
    {
        QSqlQuery updateBias;
        updateBias.prepare("REPLACE INTO plantBias (deviceAddr," \
                             "soilMoisture_bias, soilConductivity_bias, soilTemperature_bias, soilPH_bias," \
                             "temperature_bias, humidity_bias, luminosity_bias) " \
                           "VALUES (:deviceAddr," \
                                   ":soilMoist, :soilCondu, :soilTemp, :soilPH," \
                                   ":temp, :humi, :lumi)");
        updateBias.bindValue(":deviceAddr", getAddress());
        updateBias.bindValue(":soilMoist", m_soilMoisture_bias);
        updateBias.bindValue(":soilCondu", m_soilConductivity_bias);
        updateBias.bindValue(":soilTemp", m_soilTemperature_bias);
        updateBias.bindValue(":soilPH", m_soilPH_bias);
        updateBias.bindValue(":temp", m_temperature_bias);
        updateBias.bindValue(":humi", m_humidity_bias);
        updateBias.bindValue(":lumi", m_luminosity_bias);

        status = updateBias.exec();
        if (status == false)
        {
            qWarning() << "> updateBias.exec(plant) ERROR"
                       << updateBias.lastError().type() << ":" << updateBias.lastError().text();
        }
    }

    Q_EMIT biasUpdated();

    return status;
}

/* ************************************************************************** */

bool DeviceSensor::getSqlPlantLimits()
{
    //qDebug() << "DeviceSensor::getSqlPlantLimits(" << m_deviceAddress << ")";
    bool status = false;

    if (m_dbInternal || m_dbExternal)
    {
        QSqlQuery getLimits;
        getLimits.prepare("SELECT soilMoisture_min, soilMoisture_max," \
                            "soilConductivity_min, soilConductivity_max," \
                            "soilPH_min, soilPH_max," \
                            "temperature_min, temperature_max, humidity_min, humidity_max," \
                            "luminosityLux_min, luminosityLux_max, luminosityMmol_min, luminosityMmol_max " \
                          "FROM plantLimits WHERE deviceAddr = :deviceAddr");
        getLimits.bindValue(":deviceAddr", getAddress());

        if (getLimits.exec())
        {
            while (getLimits.next())
            {
                m_soilMoisture_limit_min = getLimits.value(0).toInt();
                m_soilMoisture_limit_max = getLimits.value(1).toInt();
                m_soilConductivity_limit_min = getLimits.value(2).toInt();
                m_soilConductivity_limit_max = getLimits.value(3).toInt();
                m_soilPH_limit_min = getLimits.value(4).toInt();
                m_soilPH_limit_max = getLimits.value(5).toInt();
                m_temperature_limit_min = getLimits.value(6).toInt();
                m_temperature_limit_max = getLimits.value(7).toInt();
                m_humidity_limit_min = getLimits.value(8).toInt();
                m_humidity_limit_max = getLimits.value(9).toInt();
                m_luminosityLux_limit_min = getLimits.value(10).toInt();
                m_luminosityLux_limit_max = getLimits.value(11).toInt();
                m_luminosityMmol_limit_min = getLimits.value(12).toInt();
                m_luminosityMmol_limit_max = getLimits.value(13).toInt();

                status = true;
                Q_EMIT limitsUpdated();
            }
        }
        else
        {
            qWarning() << "> getLimits.exec(plant) ERROR"
                       << getLimits.lastError().type() << ":" << getLimits.lastError().text();
        }
    }

    return status;
}

bool DeviceSensor::setSqlPlantLimits()
{
    //qDebug() << "DeviceSensor::setSqlPlantLimits(" << m_deviceAddress << ")";
    bool status = false;

    if (m_dbInternal || m_dbExternal)
    {
        QSqlQuery updateLimits;
        updateLimits.prepare("REPLACE INTO plantLimits (deviceAddr," \
                               "soilMoisture_min, soilMoisture_max," \
                               "soilConductivity_min, soilConductivity_max," \
                               "soilPH_min, soilPH_max,"
                               "temperature_min, temperature_max, humidity_min, humidity_max," \
                               "luminosityLux_min, luminosityLux_max, luminosityMmol_min, luminosityMmol_max) " \
                             "VALUES (:deviceAddr," \
                                     ":hygroMin, :hygroMax, :conduMin, :conduMax, :phMin, :phMax, :tempMin, :tempMax," \
                                     ":humiMin, :humiMax, :luxMin, :luxMax, :mmolMin, :mmolMax)");
        updateLimits.bindValue(":deviceAddr", getAddress());
        updateLimits.bindValue(":hygroMin", m_soilMoisture_limit_min);
        updateLimits.bindValue(":hygroMax", m_soilMoisture_limit_max);
        updateLimits.bindValue(":conduMin", m_soilConductivity_limit_min);
        updateLimits.bindValue(":conduMax", m_soilConductivity_limit_max);
        updateLimits.bindValue(":phMin", m_soilPH_limit_min);
        updateLimits.bindValue(":phMax", m_soilPH_limit_max);
        updateLimits.bindValue(":tempMin", m_temperature_limit_min);
        updateLimits.bindValue(":tempMax", m_temperature_limit_max);
        updateLimits.bindValue(":humiMin", m_humidity_limit_min);
        updateLimits.bindValue(":humiMax", m_humidity_limit_max);
        updateLimits.bindValue(":luxMin", m_luminosityLux_limit_min);
        updateLimits.bindValue(":luxMax", m_luminosityLux_limit_max);
        updateLimits.bindValue(":mmolMin", m_luminosityMmol_limit_min);
        updateLimits.bindValue(":mmolMax", m_luminosityMmol_limit_max);

        status = updateLimits.exec();
        if (status == false)
        {
            qWarning() << "> updateLimits.exec(plant) ERROR"
                       << updateLimits.lastError().type() << ":" << updateLimits.lastError().text();
        }
    }

    Q_EMIT limitsUpdated();

    return status;
}

/* ************************************************************************** */
/* ************************************************************************** */

bool DeviceSensor::getSqlThermoBias()
{
    //qDebug() << "DeviceSensor::getSqlThermoBias(" << m_deviceAddress << ")";
    bool status = false;

    if (m_dbInternal || m_dbExternal)
    {
        QSqlQuery getBias;
        getBias.prepare("SELECT temperature_bias, humidity_bias, pressure_bias " \
                        "FROM thermoBias WHERE deviceAddr = :deviceAddr");
        getBias.bindValue(":deviceAddr", getAddress());

        if (getBias.exec())
        {
            while (getBias.next())
            {
                m_temperature_bias = getBias.value(0).toFloat();
                m_humidity_bias = getBias.value(1).toFloat();
                m_pressure_bias = getBias.value(2).toFloat();

                status = true;
                Q_EMIT biasUpdated();
            }
        }
        else
        {
            qWarning() << "> getBias.exec(thermo) ERROR"
                       << getBias.lastError().type() << ":" << getBias.lastError().text();
        }
    }

    return status;
}

bool DeviceSensor::setSqlThermoBias()
{
    //qDebug() << "DeviceSensor::setSqlThermoBias(" << m_deviceAddress << ")";
    bool status = false;

    if (m_dbInternal || m_dbExternal)
    {
        QSqlQuery updateBias;
        updateBias.prepare("REPLACE INTO thermoBias (deviceAddr, temperature_bias, humidity_bias, luminosity_bias) " \
                           "VALUES (:deviceAddr, :temp, :humi, :pressure)");
        updateBias.bindValue(":deviceAddr", getAddress());
        updateBias.bindValue(":temp", m_temperature_bias);
        updateBias.bindValue(":humi", m_humidity_bias);
        updateBias.bindValue(":pressure", m_pressure_bias);

        status = updateBias.exec();
        if (status == false)
        {
            qWarning() << "> updateBias.exec(thermo) ERROR"
                       << updateBias.lastError().type() << ":" << updateBias.lastError().text();
        }
    }

    Q_EMIT biasUpdated();

    return status;
}

/* ************************************************************************** */

bool DeviceSensor::getSqlThermoLimits()
{
    //qDebug() << "DeviceSensor::getSqlThermoLimits(" << m_deviceAddress << ")";
    bool status = false;

    if (m_dbInternal || m_dbExternal)
    {
        QSqlQuery getLimits;
        getLimits.prepare("SELECT temperature_min, temperature_max, humidity_min, humidity_max " \
                          "FROM thermoLimits WHERE deviceAddr = :deviceAddr");
        getLimits.bindValue(":deviceAddr", getAddress());

        if (getLimits.exec())
        {
            while (getLimits.next())
            {
                m_temperature_limit_min = getLimits.value(6).toInt();
                m_temperature_limit_max = getLimits.value(7).toInt();
                m_humidity_limit_min = getLimits.value(8).toInt();
                m_humidity_limit_max = getLimits.value(9).toInt();

                status = true;
                Q_EMIT limitsUpdated();
            }
        }
        else
        {
            qWarning() << "> getLimits.exec(thermo) ERROR"
                       << getLimits.lastError().type() << ":" << getLimits.lastError().text();
        }
    }

    return status;
}

bool DeviceSensor::setSqlThermoLimits()
{
    //qDebug() << "DeviceSensor::setSqlThermoLimits(" << m_deviceAddress << ")";
    bool status = false;

    if (m_dbInternal || m_dbExternal)
    {
        QSqlQuery updateLimits;
        updateLimits.prepare("REPLACE INTO thermoLimits (deviceAddr, temperature_min, temperature_max, humidity_min, humidity_max) " \
                             "VALUES (:deviceAddr, :tempMin, :tempMax, :humiMin, :humiMax)");
        updateLimits.bindValue(":deviceAddr", getAddress());
        updateLimits.bindValue(":tempMin", m_temperature_limit_min);
        updateLimits.bindValue(":tempMax", m_temperature_limit_max);
        updateLimits.bindValue(":humiMin", m_humidity_limit_min);
        updateLimits.bindValue(":humiMax", m_humidity_limit_max);

        status = updateLimits.exec();
        if (status == false)
        {
            qWarning() << "> updateLimits.exec(thermo) ERROR"
                       << updateLimits.lastError().type() << ":" << updateLimits.lastError().text();
        }
    }

    Q_EMIT limitsUpdated();

    return status;
}

/* ************************************************************************** */
/* ************************************************************************** */

bool DeviceSensor::getSqlSensorBias()
{
    //qDebug() << "DeviceSensor::getSqlSensorBias(" << m_deviceAddress << ")";
    bool status = false;

    if (m_dbInternal || m_dbExternal)
    {
        // TODO
    }

    return status;
}

bool DeviceSensor::setSqlSensorBias()
{
    //qDebug() << "DeviceSensor::setSqlSensorBias(" << m_deviceAddress << ")";
    bool status = false;

    if (m_dbInternal || m_dbExternal)
    {
        // TODO
    }

    return status;
}

/* ************************************************************************** */

bool DeviceSensor::getSqlSensorLimits()
{
    //qDebug() << "DeviceSensor::getSqlSensorLimits(" << m_deviceAddress << ")";
    bool status = false;

    if (m_dbInternal || m_dbExternal)
    {
        // TODO
    }

    return status;
}

bool DeviceSensor::setSqlSensorLimits()
{
    //qDebug() << "DeviceSensor::setSqlSensorLimits(" << m_deviceAddress << ")";
    bool status = false;

    if (m_dbInternal || m_dbExternal)
    {
        // TODO
    }

    return status;
}

/* ************************************************************************** */
/* ************************************************************************** */

void DeviceSensor::checkDataAvailability()
{
    bool somethingchanged = false;

    // fresh
    {
        SettingsManager *sm = SettingsManager::getInstance();
        int maxMin = isPlantSensor() ? sm->getUpdateIntervalPlant() : sm->getUpdateIntervalThermo();

        bool status = (getLastUpdateInt() >= 0 && getLastUpdateInt() < maxMin);

        if (status != m_hasDataFresh)
        {
            m_hasDataFresh = status;
            somethingchanged = true;
        }
    }

    // today
    {
        bool status = (getLastUpdateInt() >= 0 && getLastUpdateInt() <= 12*60);

        if (status != m_hasDataToday)
        {
            m_hasDataToday = status;
            somethingchanged = true;
        }
    }

    if (somethingchanged) Q_EMIT dataAvailableUpdated();
}

/* ************************************************************************** */
/* ************************************************************************** */

void DeviceSensor::setRtWindow(const int w)
{
    if (m_realtime_window != w && w > 0)
    {
        m_realtime_window = w;
        Q_EMIT rtWindowUpdated();
    }
}

void DeviceSensor::addRealtimeValue(const QString &key, const QDateTime &timestamp, const float value)
{
    QList <std::pair<QDateTime, float>> &samples = m_rt[key];

    // The buffer must cover the longest realtime window (60 minutes), whatever the
    // sample rate (some devices advertise every second), so it is bounded by age
    const QDateTime oldest = timestamp.addSecs(-60 * 60);
    while (samples.size() > 1 && samples.at(1).first <= oldest) { samples.pop_front(); }

    // A steady value only needs the two ends of its segment
    const int n = samples.size();
    if (n >= 2 && samples.at(n-1).second == value && samples.at(n-2).second == value)
    {
        samples[n-1].first = timestamp;
    }
    else
    {
        samples.push_back(std::make_pair(timestamp, value));
    }

    while (samples.size() > 7200) { samples.pop_front(); } // sanetize

    // and the chart data saved in the database
    addChartValue(key, timestamp, value);
}

void DeviceSensor::clearRealtimeValues()
{
    m_rt.clear();
    Q_EMIT rtGraphCleaned();
}

/* ************************************************************************** */

/* ************************************************************************** */

void DeviceSensor::initChartData()
{
    // a device that stops sending would keep its last slot in memory, write it when it ends
    m_chartFlushTimer.setSingleShot(true);
    connect(&m_chartFlushTimer, &QTimer::timeout, this, [this]() { flushChartSlots(); });

    // the app can be stopped while in the background, write the slots being filled
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive) flushChartSlots(true);
    });
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this]() { flushChartSlots(true); });
}

/*!
 * \brief Write one slot. With 'merge', the readings already saved for that slot are kept.
 */
void DeviceSensor::writeChartSlot(const QString &key, const int resolution, const qint64 start,
                                  const ChartSlot &slot, const bool merge)
{
    if (!(m_dbInternal || m_dbExternal) || slot.count <= 0) return;

    ChartSlot s = slot;
    if (merge)
    {
        const QList<ChartRow> saved = readChartRows(getAddress(), {key}, start, resolution, false);
        for (const ChartRow &r: saved)
        {
            if (r.resolution == resolution && r.slotStart == start) s.merge(r.slot);
        }
    }

    QHash<ChartSlotKey, ChartSlot> rows;
    rows.insert(ChartSlotKey { getAddress(), key, resolution, start }, s);
    ChartSlot::write(rows);
}

void DeviceSensor::addChartValue(const QString &key, const QDateTime &timestamp, const float value)
{
    if (!ChartSlot::isValid(key, value) || !timestamp.isValid()) return;

    // the last time data was saved, connected sensors are read again after an interval
    if (!m_lastUpdateDatabase.isValid() || timestamp > m_lastUpdateDatabase) m_lastUpdateDatabase = timestamp;

    const int resolution = getChartResolution();
    const qint64 t = timestamp.toSecsSinceEpoch();
    const qint64 start = t - (t % resolution);

    auto it = m_chartSlots.find(key);
    if (it != m_chartSlots.end() && it->slot.count > 0)
    {
        if (start < it->start)
        {
            // an older reading (history sync): merged in the slot already saved
            ChartSlot s;
            s.add(value, t);
            writeChartSlot(key, resolution, start, s, true);
            return;
        }
        if (start > it->start)
        {
            // the slot being filled has ended
            writeChartSlot(key, resolution, it->start, it->slot, false);
            m_chartSlots.erase(it);
            it = m_chartSlots.end();
        }
    }

    if (it == m_chartSlots.end())
    {
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        if (start + resolution <= now)
        {
            // an older reading, and no slot being filled
            ChartSlot s;
            s.add(value, t);
            writeChartSlot(key, resolution, start, s, true);
            return;
        }

        // a new slot, it may have been saved already (the app was stopped during this slot)
        OpenSlot o;
        o.start = start;
        const QList<ChartRow> saved = readChartRows(getAddress(), {key}, start, resolution, false);
        for (const ChartRow &r: saved)
        {
            if (r.resolution == resolution && r.slotStart == start) o.slot.merge(r.slot);
        }
        it = m_chartSlots.insert(key, o);

        // written a few seconds after its end, if no reading comes to end it before
        const qint64 msecs = (start + resolution - now + 5) * 1000;
        if (!m_chartFlushTimer.isActive() || m_chartFlushTimer.remainingTime() > msecs)
            m_chartFlushTimer.start(static_cast<int>(msecs));
    }

    it->slot.add(value, t);
}

void DeviceSensor::addChartEvent(const QString &key, const QDateTime &timestamp, const float value)
{
    if (!ChartSlot::isValid(key, value) || !timestamp.isValid()) return;
    if (!m_lastUpdateDatabase.isValid() || timestamp > m_lastUpdateDatabase) m_lastUpdateDatabase = timestamp;

    // the same event (same value) is sent repeatedly for a while, it is only saved once
    const qint64 t = timestamp.toSecsSinceEpoch();
    const auto last = m_chartLastEvents.constFind(key);
    if (last != m_chartLastEvents.constEnd() && last->second == value && t - last->first < 60) return;
    m_chartLastEvents.insert(key, std::make_pair(t, value));

    ChartSlot s;
    s.add(value, t);
    writeChartSlot(key, 0, t, s, false);
}

void DeviceSensor::flushChartSlots(const bool all)
{
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const int resolution = getChartResolution();
    qint64 next = -1;

    for (auto it = m_chartSlots.begin(); it != m_chartSlots.end(); )
    {
        const bool ended = (it->start + resolution <= now);
        if (ended || all) writeChartSlot(it.key(), resolution, it->start, it->slot, false);

        if (ended)
        {
            it = m_chartSlots.erase(it);
        }
        else
        {
            if (next < 0 || it->start + resolution < next) next = it->start + resolution;
            ++it;
        }
    }

    if (next > 0) m_chartFlushTimer.start(static_cast<int>((next - now + 5) * 1000));
}

/* ************************************************************************** */

/* ************************************************************************** */

/*!
 * \brief Load the last saved value of each data key, if not older than 'minutes'.
 */
bool DeviceSensor::getSqlLastValues(int minutes)
{
    if (!(m_dbInternal || m_dbExternal)) return false;

    const qint64 now = QDateTime::currentSecsSinceEpoch();

    QSqlQuery cachedData;
    cachedData.prepare("SELECT dataKey, valueLast, slotStart, resolution " \
                       "FROM chartData " \
                       "WHERE deviceAddr = :deviceAddr AND slotStart >= :from " \
                       "ORDER BY slotStart DESC;");
    cachedData.bindValue(":deviceAddr", getAddress());
    cachedData.bindValue(":from", now - minutes * 60LL - 3600);

    if (cachedData.exec() == false)
    {
        qWarning() << "> cachedData.exec() ERROR"
                   << cachedData.lastError().type() << ":" << cachedData.lastError().text();
        return false;
    }

    QSet <QString> done;
    QDateTime last;
    while (cachedData.next())
    {
        const QString key = cachedData.value(0).toString();
        if (done.contains(key)) continue;
        done.insert(key);

        // a slot ends after its last reading, the time of the reading isn't saved
        const qint64 end = std::min(cachedData.value(2).toLongLong() + cachedData.value(3).toInt(), now);
        if (end < now - minutes * 60LL) continue;

        setLastValue(key, cachedData.value(1).toFloat());

        const QDateTime t = QDateTime::fromSecsSinceEpoch(end);
        if (!last.isValid() || t > last) last = t;
    }

    const bool status = last.isValid();
    if (status) m_lastUpdateDatabase = m_lastUpdate = last;

    refreshDataFinished(status, true);
    return status;
}

/*!
 * \brief The member holding the current value of a data key.
 */
void DeviceSensor::setLastValue(const QString &key, const float v)
{
    if (key == "moisture") m_soilMoisture = static_cast<int>(v);
    else if (key == "conductivity") m_soilConductivity = static_cast<int>(v);
    else if (key == "soil_temperature") m_soilTemperature = v;
    else if (key == "ph") m_soilPH = v;
    else if (key == "water_tank") m_watertank_level = v;
    else if (key == "temperature") m_temperature = v;
    else if (key == "humidity") m_humidity = v;
    else if (key == "pressure") m_pressure = v;
    else if (key == "illuminance") m_luminosityLux = static_cast<int>(v);
    else if (key == "uv_index") m_uv = v;
    else if (key == "sound_pressure") m_sound_level = v;
    else if (key == "water_level") m_water_level = v;
    else if (key == "wind_direction") m_windDirection = v;
    else if (key == "wind_speed") m_windSpeed = v;
    else if (key == "pm1") m_pm_1 = v;
    else if (key == "pm25") m_pm_25 = v;
    else if (key == "pm10") m_pm_10 = v;
    else if (key == "oxygen") m_o2 = v;
    else if (key == "ozone") m_o3 = v;
    else if (key == "carbon_monoxide") m_co = v;
    else if (key == "carbon_dioxide") m_co2 = v;
    else if (key == "nitrogen_dioxide") m_no2 = v;
    else if (key == "sulphur_dioxide") m_so2 = v;
    else if (key == "volatile_organic_compounds") m_voc = v;
    else if (key == "formaldehyde") m_hcho = v;
    else if (key == "radioactivity") m_radioactivity = m_rh = m_rm = m_rs = v;
}

/*!
 * \brief Number of slots of a data key (any key if empty), saved or being filled, during the last 'days' days (all if <= 0).
 */
int DeviceSensor::countChartData(const QString &key, int days) const
{
    // the slot being filled is not saved yet
    int count = 0;
    for (auto it = m_chartSlots.constBegin(); it != m_chartSlots.constEnd(); ++it)
    {
        if (key.isEmpty() || it.key() == key) count++;
    }

    if (!(m_dbInternal || m_dbExternal)) return count;

    // (the short term slots and their hourly rollup are both counted)
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM chartData " \
                  "WHERE deviceAddr = :deviceAddr " + QString(key.isEmpty() ? "" : "AND dataKey = :dataKey ") +
                  "AND slotStart >= :from;");
    query.bindValue(":deviceAddr", getAddress());
    if (!key.isEmpty()) query.bindValue(":dataKey", key);
    query.bindValue(":from", (days > 0) ? QDateTime::currentSecsSinceEpoch() - days * 86400LL : 0);

    if (query.exec() && query.next()) count += query.value(0).toInt();
    return count;
}

bool DeviceSensor::hasData() const
{
    // immediate data (<12h old)
    if (isPlantSensor())
    {
        if (m_soilMoisture > 0 || m_soilConductivity > 0 || m_soilTemperature > 0 ||
            m_temperature > -20.f || m_humidity > 0 || m_luminosityLux > 0)
            return true;
    }
    else if (isThermometer())
    {
        if (m_temperature > -20.f || m_humidity > 0 || m_pressure > 0)
            return true;
    }
    else if (isEnvironmentalSensor())
    {
        if (m_temperature > -20.f || m_humidity > 0 || m_luminosityLux > 0 ||
            m_pm_10 > 0 || m_co2 > 0 || m_voc > 0 || m_hcho > 0 || m_rm > 0)
            return true;
    }
    else
    {
        return false;
    }

    // saved data
    return (countChartData(QString(), 0) > 0);
}

bool DeviceSensor::hasDataNamed(const QString &key, int days) const
{
    if (key.isEmpty()) return false;
    return (countChartData(key, days) > 0);
}

int DeviceSensor::countDataNamed(const QString &key, int days) const
{
    if (key.isEmpty()) return 0;
    return countChartData(key, days);
}

/* ************************************************************************** */

/*!
 * \brief Hourly means of the plant sensor data, for the last 24 hours (the current hour included).
 */
void DeviceSensor::updateChartData_history_day()
{
    const int maxHours = 24;
    const QStringList keys = {"moisture", "conductivity", "soil_temperature", "temperature", "humidity", "illuminance"};

    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const qint64 currentHour = now - (now % 3600);
    const qint64 from = currentHour - (maxHours - 1) * 3600LL;

    QHash <qint64, QHash<QString, ChartSlot>> hours;
    if (m_dbInternal || m_dbExternal)
    {
        for (const ChartRow &r: readChartRows(getAddress(), keys, from, getChartResolution(), true))
        {
            hours[r.slotStart - (r.slotStart % 3600)][r.dataKey].merge(r.slot);
        }
    }
    for (auto it = m_chartSlots.constBegin(); it != m_chartSlots.constEnd(); ++it)
    {
        if (keys.contains(it.key())) hours[currentHour][it.key()].merge(it->slot);
    }

    qDeleteAll(m_chartData_history_day);
    m_chartData_history_day.clear();

    for (int i = 0; i < maxHours; i++)
    {
        const qint64 h = from + i * 3600LL;
        const QHash<QString, ChartSlot> d = hours.value(h);
        auto mean = [&d](const QString &k) { return d.contains(k) ? d.value(k).mean() : -99.f; };

        m_chartData_history_day.push_back(new ChartDataHistory(QDateTime::fromSecsSinceEpoch(h),
                                                               mean("moisture"), mean("conductivity"), mean("soil_temperature"),
                                                               mean("temperature"), mean("humidity"), mean("illuminance"),
                                                               this));
    }

    Q_EMIT chartDataHistoryDaysUpdated();
}

/*!
 * \brief Daily means (and maximum temperature and light) of the plant sensor data, for the last maxDays days.
 */
void DeviceSensor::updateChartData_history_month(int maxDays)
{
    if (maxDays <= 0) return;
    const QStringList keys = {"moisture", "conductivity", "soil_temperature", "temperature", "humidity", "illuminance"};

    const QDate today = QDate::currentDate();
    const QDateTime from(today.addDays(-(maxDays - 1)), QTime(0, 0));

    QHash <QDate, QHash<QString, ChartSlot>> days;
    if (m_dbInternal || m_dbExternal)
    {
        for (const ChartRow &r: readChartRows(getAddress(), keys, from.toSecsSinceEpoch(), getChartResolution(), true))
        {
            days[QDateTime::fromSecsSinceEpoch(r.slotStart).date()][r.dataKey].merge(r.slot);
        }
    }
    for (auto it = m_chartSlots.constBegin(); it != m_chartSlots.constEnd(); ++it)
    {
        if (keys.contains(it.key())) days[today][it.key()].merge(it->slot);
    }

    qDeleteAll(m_chartData_history_month);
    m_chartData_history_month.clear();

    for (int i = maxDays - 1; i >= 0; i--)
    {
        const QDate date = today.addDays(-i);
        const QHash<QString, ChartSlot> d = days.value(date);
        auto mean = [&d](const QString &k) { return d.contains(k) ? d.value(k).mean() : -99.f; };
        auto max = [&d](const QString &k) { return d.contains(k) ? d.value(k).max : -99.f; };

        m_chartData_history_month.push_back(new ChartDataHistory(QDateTime(date, QTime(12, 0)),
                                                                 mean("moisture"), mean("conductivity"), mean("soil_temperature"),
                                                                 mean("temperature"), mean("humidity"), mean("illuminance"),
                                                                 max("temperature"), max("illuminance"),
                                                                 this));
    }

    Q_EMIT chartDataHistoryMonthsUpdated();
}

/*!
 * \brief Daily min/mean/max of the VOC, formaldehyde and CO2, for the last maxDays days.
 */
void DeviceSensor::updateChartData_environmentalVoc(int maxDays)
{
    if (maxDays <= 0) return;
    const QStringList keys = {"volatile_organic_compounds", "formaldehyde", "carbon_dioxide"};

    const QDate today = QDate::currentDate();
    const QDateTime from(today.addDays(-(maxDays - 1)), QTime(0, 0));

    QHash <QDate, QHash<QString, ChartSlot>> days;
    if (m_dbInternal || m_dbExternal)
    {
        for (const ChartRow &r: readChartRows(getAddress(), keys, from.toSecsSinceEpoch(), getChartResolution(), true))
        {
            days[QDateTime::fromSecsSinceEpoch(r.slotStart).date()][r.dataKey].merge(r.slot);
        }
    }
    for (auto it = m_chartSlots.constBegin(); it != m_chartSlots.constEnd(); ++it)
    {
        if (keys.contains(it.key())) days[today][it.key()].merge(it->slot);
    }

    qDeleteAll(m_chartData_env);
    m_chartData_env.clear();

    for (int i = maxDays - 1; i >= 0; i--)
    {
        const QDate date = today.addDays(-i);
        const QHash<QString, ChartSlot> d = days.value(date);
        auto get = [&d](const QString &k, int what) {
            if (!d.contains(k)) return -99.f;
            const ChartSlot s = d.value(k);
            return (what == 0) ? s.min : ((what == 1) ? s.mean() : s.max);
        };

        m_chartData_env.push_back(new ChartDataVoc(QDateTime(date, QTime(12, 0)),
                                                   get("volatile_organic_compounds", 0), get("volatile_organic_compounds", 1), get("volatile_organic_compounds", 2),
                                                   get("formaldehyde", 0), get("formaldehyde", 1), get("formaldehyde", 2),
                                                   get("carbon_dioxide", 0), get("carbon_dioxide", 1), get("carbon_dioxide", 2),
                                                   this));
    }

    Q_EMIT chartDataEnvUpdated();
}

/* ************************************************************************** */

static QList <QLineSeries *> chartSeries(const QVariantList &series)
{
    QList <QLineSeries *> lines;
    for (const QVariant &v: series)
    {
        QLineSeries *s = qobject_cast<QLineSeries *>(v.value<QObject *>());
        if (s) lines.push_back(s);
    }
    return lines;
}

/*!
 * \brief Widen the data min/max (hygroMin, tempMax...) with the ranges of a chart.
 *
 * The plant sensor history bars are scaled with them.
 */
void DeviceSensor::updateMinMax(const QVariantMap &ranges)
{
    bool changed = false;
    auto widen = [&changed](auto &min, auto &max, const QVariant &range) {
        const QVariantList r = range.toList();
        if (r.size() != 2) return;
        using T = std::remove_reference_t<decltype(min)>;
        const T lo = static_cast<T>(r.at(0).toFloat());
        const T hi = static_cast<T>(r.at(1).toFloat());
        if (lo < min) { min = lo; changed = true; }
        if (hi > max) { max = hi; changed = true; }
    };

    for (auto it = ranges.constBegin(); it != ranges.constEnd(); ++it)
    {
        if (it.key() == "moisture") widen(m_soilMoistureMin, m_soilMoistureMax, it.value());
        else if (it.key() == "conductivity") widen(m_soilConduMin, m_soilConduMax, it.value());
        else if (it.key() == "temperature") widen(m_tempMin, m_tempMax, it.value());
        else if (it.key() == "humidity") widen(m_humiMin, m_humiMax, it.value());
        else if (it.key() == "illuminance") widen(m_luxMin, m_luxMax, it.value());
    }

    if (changed) Q_EMIT minmaxUpdated();
}

/*!
 * \brief Fill the series with the live samples of the realtime window.
 * \return The [min, max] of each series that has samples, by data key.
 *
 * Until the buffer covers the window, the axis only spans the time it covers (5 minutes at least).
 */
QVariantMap DeviceSensor::getChartData_realtime(QDateTimeAxis *axis, const QVariantList &series)
{
    //qDebug() << "DeviceSensor::getChartData_realtime()" << getAddress() << getName();
    QVariantMap ranges;
    if (!axis) return ranges;

    const QList <QLineSeries *> lines = chartSeries(series);
    const QDateTime max = QDateTime::currentDateTime();

    // the oldest sample shown
    QDateTime first = max;
    for (QLineSeries *s: lines)
    {
        const auto rt = m_rt.constFind(s->name());
        if (rt != m_rt.constEnd() && !rt->isEmpty() && rt->first().first < first) first = rt->first().first;
    }
    int window = first.secsTo(max) / 60;
    if (window < 5) window = 5;
    if (window > m_realtime_window) window = m_realtime_window;
    const QDateTime min = max.addSecs(window * -60);

    axis->setFormat("hh:mm");
    axis->setTickCount(5);
    axis->setMin(min);
    axis->setMax(max);

    for (QLineSeries *s: lines)
    {
        const QString key = s->name();
        QList <QPointF> points;
        float vmin = 999999.f;
        float vmax = -999999.f;

        const auto rt = m_rt.constFind(key);
        if (rt != m_rt.constEnd())
        {
            const QList <std::pair<QDateTime, float>> &samples = *rt;
            for (int i = 0; i < samples.size(); i++)
            {
                const auto &p = samples.at(i);
                if (!ChartSlot::isValid(key, p.second)) continue;

                qint64 timecode = p.first.toMSecsSinceEpoch();
                if (p.first < min)
                {
                    // a segment that started before the window is drawn from the window edge
                    if (i+1 >= samples.size() || samples.at(i+1).first <= min) continue;
                    timecode = min.toMSecsSinceEpoch();
                }

                points.push_back(QPointF(timecode, p.second));
                vmin = std::min(vmin, p.second);
                vmax = std::max(vmax, p.second);
            }
        }

        s->replace(points);
        if (!points.isEmpty()) ranges.insert(key, QVariantList{vmin, vmax});
    }

    return ranges;
}

/*!
 * \brief Fill the series with the saved data of the last maxDays days.
 * \return The [min, max] of each series that has data, by data key.
 *
 * A day shows the short term slots (1 or 5 minutes), longer periods the hourly slots.
 * Each slot is drawn at its middle with its mean value, events (weigh-ins) at their time.
 * The axis shows the requested period (not only the part of it that has data),
 * aligned so that its evenly spaced ticks fall on whole hours or days.
 */
QVariantMap DeviceSensor::getChartData_history(QDateTimeAxis *axis, const QVariantList &series, int maxDays)
{
    //qDebug() << "DeviceSensor::getChartData_history()" << getAddress() << getName() << maxDays;
    QVariantMap ranges;
    if (!axis || maxDays <= 0) return ranges;

    const bool hourly = (maxDays > 1);
    const QDateTime now = QDateTime::currentDateTime();
    QDateTime axisMax;
    if (maxDays <= 1)
    {
        axisMax = QDateTime(now.date(), QTime(now.time().hour(), 0)).addSecs(3600);
        axis->setFormat("hh:mm");
        axis->setTickCount(5); // every 6 hours
    }
    else
    {
        axisMax = QDateTime(now.date().addDays(1), QTime(0, 0));
        const int maxIntervals = (maxDays <= 7) ? 7 : 6; // more labels would not fit
        const int daysPerTick = (maxDays + maxIntervals - 1) / maxIntervals;
        while (maxDays % daysPerTick) maxDays++;
        // one label per day leaves no room for the month, show the weekday instead
        axis->setFormat((daysPerTick == 1) ? "ddd" : "dd MMM");
        axis->setTickCount(maxDays / daysPerTick + 1);
    }
    const QDateTime axisMin = axisMax.addDays(-maxDays);
    axis->setMin(axisMin);
    axis->setMax(axisMax);

    // the series named "key|min" and "key|max" get the minimum and maximum of each slot
    const QList <QLineSeries *> lines = chartSeries(series);
    QStringList keys;
    for (QLineSeries *s: lines)
    {
        s->clear();
        const QString key = s->name().section('|', 0, 0);
        if (!key.isEmpty() && !keys.contains(key)) keys << key;
    }
    if (keys.isEmpty() || !(m_dbInternal || m_dbExternal)) return ranges;

    const QList<ChartRow> rows = readChartRows(getAddress(), keys, axisMin.toSecsSinceEpoch(),
                                               getChartResolution(), hourly);

    QHash <QString, QList<QPointF>> points;
    for (const ChartRow &r: rows)
    {
        points[r.dataKey].push_back(QPointF(r.center(), r.slot.mean()));
        points[r.dataKey + "|min"].push_back(QPointF(r.center(), r.slot.min));
        points[r.dataKey + "|max"].push_back(QPointF(r.center(), r.slot.max));
    }

    for (QLineSeries *s: lines)
    {
        const QString name = s->name();
        if (name.contains('|'))
        {
            QList<QPointF> &p = points[name];
            const auto open = m_chartSlots.constFind(name.section('|', 0, 0));
            if (open != m_chartSlots.constEnd() && open->slot.count > 0)
            {
                const qint64 x = (open->start + getChartResolution() / 2) * 1000;
                if (p.isEmpty() || x > p.last().x()) p.push_back(QPointF(x, name.endsWith("|max") ? open->slot.max : open->slot.min));
            }
            s->replace(p);
            continue;
        }

        const QString key = name;
        QList<QPointF> &p = points[key];

        // the slot being filled is not saved yet
        const auto open = m_chartSlots.constFind(key);
        if (open != m_chartSlots.constEnd() && open->slot.count > 0)
        {
            const qint64 x = (open->start + getChartResolution() / 2) * 1000;
            if (p.isEmpty() || x > p.last().x()) p.push_back(QPointF(x, open->slot.mean()));
        }

        // finish the curve with the live value
        const auto rt = m_rt.constFind(key);
        if (rt != m_rt.constEnd() && !rt->isEmpty())
        {
            const auto &last = rt->last();
            if (last.first.secsTo(now) < 5*60 && ChartSlot::isValid(key, last.second) &&
                (p.isEmpty() || last.first.toMSecsSinceEpoch() > p.last().x()))
            {
                p.push_back(QPointF(last.first.toMSecsSinceEpoch(), last.second));
            }
        }

        s->replace(p);
        if (p.isEmpty()) continue;

        float vmin = p.first().y();
        float vmax = vmin;
        for (const QPointF &pt: p) { vmin = std::min(vmin, float(pt.y())); vmax = std::max(vmax, float(pt.y())); }
        ranges.insert(key, QVariantList{vmin, vmax});
    }

    updateMinMax(ranges);

    return ranges;
}

/* ************************************************************************** */

/*!
 * \brief Daily min/mean/max of a data key (and min/max of a second one), for the last maxDays days.
 * \return false if there is no data for that key.
 *
 * There is one entry per (local) day, days without data included.
 */
bool DeviceSensor::updateChartData_minmax(const QString &key, const QString &key2, int maxDays)
{
    //qDebug() << "DeviceSensor::updateChartData_minmax()" << getAddress() << getName() << key << key2 << maxDays;
    if (maxDays <= 0) return false;

    const QDate today = QDate::currentDate();
    const QDateTime from(today.addDays(-(maxDays - 1)), QTime(0, 0));

    QHash <QDate, ChartSlot> days;
    QHash <QDate, ChartSlot> days2;

    if (m_dbInternal || m_dbExternal)
    {
        QStringList keys = {key};
        if (!key2.isEmpty()) keys << key2;

        const QList<ChartRow> rows = readChartRows(getAddress(), keys, from.toSecsSinceEpoch(), getChartResolution(), true);
        for (const ChartRow &r: rows)
        {
            const QDate day = QDateTime::fromSecsSinceEpoch(r.slotStart).date();
            if (r.dataKey == key) days[day].merge(r.slot);
            else days2[day].merge(r.slot);
        }
    }

    // and the slots being filled
    for (const QString &k: {key, key2})
    {
        const auto open = m_chartSlots.constFind(k);
        if (k.isEmpty() || open == m_chartSlots.constEnd()) continue;
        if (k == key) days[today].merge(open->slot);
        else days2[today].merge(open->slot);
    }

    const QList <QObject *> previous = m_chartData_minmax;
    m_chartData_minmax.clear();

    for (int i = maxDays - 1; i >= 0; i--)
    {
        const QDate date = today.addDays(-i);
        const QDateTime datetime(date, QTime(12, 0));

        const ChartSlot d = days.value(date);
        const ChartSlot d2 = days2.value(date);
        m_chartData_minmax.push_back(new ChartDataMinMax(datetime,
                                                         d.count ? d.min : -99, d.count ? d.mean() : -99, d.count ? d.max : -99,
                                                         d2.count ? d2.min : -99, d2.count ? d2.max : -99, this));
    }

    Q_EMIT chartDataMinMaxUpdated();

    // the chart may still be using the previous entries
    for (auto d: previous) d->deleteLater();

    return !days.isEmpty();
}

/* ************************************************************************** */

/* ************************************************************************** */

bool DeviceSensor::isDataFresh_rt() const
{
    int maxMin = 120;

    SettingsManager *sm = SettingsManager::getInstance();
    if (isPlantSensor()) maxMin = sm->getUpdateIntervalPlant();
    else if (isThermometer()) maxMin = sm->getUpdateIntervalThermo();
    else if (isEnvironmentalSensor()) maxMin = sm->getUpdateIntervalEnv();

    return (getLastUpdateInt() >= 0 && getLastUpdateInt() < maxMin);
}

bool DeviceSensor::isDataFresh_db() const
{
    int maxMin = 120;

    SettingsManager *sm = SettingsManager::getInstance();
    if (isPlantSensor()) maxMin = sm->getUpdateIntervalPlant();
    else if (isThermometer()) maxMin = sm->getUpdateIntervalThermo();
    else if (isEnvironmentalSensor()) maxMin = sm->getUpdateIntervalEnv();

    return (getLastUpdateDbInt() >= 0 && getLastUpdateDbInt() < maxMin);
}

bool DeviceSensor::isDataToday() const
{
    return (getLastUpdateInt() >= 0 && getLastUpdateInt() <= 12*60);
}

bool DeviceSensor::isDataAvailable() const
{
    return hasData();
}

bool DeviceSensor::needsUpdateRt() const
{
    return !isDataFresh_rt();
}

bool DeviceSensor::needsUpdateDb() const
{
    return !isDataFresh_db();
}

/* ************************************************************************** */
/* ************************************************************************** */

float DeviceSensor::getTemp() const
{
    SettingsManager *s = SettingsManager::getInstance();

    if (s->getTempUnit() == "F") return getTempF();
    return getTempC();
}

QString DeviceSensor::getTempString() const
{
    QString tempString;

    SettingsManager *s = SettingsManager::getInstance();
    if (s->getTempUnit() == "F")
        tempString = QString::number(getTempF(), 'f', 1) + "°F";
    else
        tempString = QString::number(getTempC(), 'f', 1) + "°C";

    return tempString;
}

/* ************************************************************************** */

float DeviceSensor::getHeatIndex() const
{
    float hi = getTemp();

    if (getTempC() >= 27.f && getHumidity() >= 40.0)
    {
        float T = getTemp();
        float R = getHumidity();

        float c1, c2, c3, c4, c5, c6, c7, c8, c9;
        SettingsManager *s = SettingsManager::getInstance();
        if (s->getTempUnit() == "F")
        {
            c1 = -42.379;
            c2 = 2.04901523;
            c3 = 10.14333127;
            c4 = -0.22475541;
            c5 = -6.83783e-03;
            c6 = -5.481717e-02;
            c7 = 1.22874e-03;
            c8 = 8.5282e-04;
            c9 = -1.99e-06;
        }
        else
        {
            c1 = -8.78469475556;
            c2 = 1.61139411;
            c3 = 2.33854883889;
            c4 = -0.14611605;
            c5 = -0.012308094;
            c6 = -0.0164248277778;
            c7 = 0.002211732;
            c8 = 0.00072546;
            c9 = -0.000003582;
        }

        // Compute heat index (https://en.wikipedia.org/wiki/Heat_index)
        hi = c1 + c2*T + c3*R + c4*T*R + c5*(T*T) + c6*(R*R) +c7*(T*T)*R + c8*T*(R*R) + c9*(T*T)*(R*R);
    }

    return hi;
}

QString DeviceSensor::getHeatIndexString() const
{
    QString hiString;

    SettingsManager *s = SettingsManager::getInstance();
    if (s->getTempUnit() == "F")
        hiString = QString::number(getHeatIndex(), 'f', 1) + "°F";
    else
        hiString = QString::number(getHeatIndex(), 'f', 1) + "°C";

    return hiString;
}

/* ************************************************************************** */

float DeviceSensor::getDewPoint() const
{
    float dew = (m_temperature - ((14.55 + 0.114 * m_temperature) * (1 - (0.01 * m_humidity)))
                               - (pow(((2.5 + 0.007 * m_temperature) * (1 - (0.01 * m_humidity))), 3))
                               - ((15.9 + 0.117 * m_temperature) * pow((1 - (0.01 * m_humidity)), 14)));

    SettingsManager *s = SettingsManager::getInstance();
    if (s->getTempUnit() == "F") return ((dew - 32) / 1.8f);
    return dew;
}

QString DeviceSensor::getDewPointString() const
{
    QString dewString;

    SettingsManager *s = SettingsManager::getInstance();
    if (s->getTempUnit() == "F")
        dewString = QString::number(getDewPoint(), 'f', 1) + "°F";
    else
        dewString = QString::number(getDewPoint(), 'f', 1) + "°C";

    return dewString;
}

/* ************************************************************************** */
/* ************************************************************************** */

int DeviceSensor::getHistoryUpdatePercent() const
{
    int p = 0;

    if (m_ble_status == DeviceUtils::DEVICE_UPDATING_HISTORY)
    {
        if (m_history_sessionCount > 0)
        {
            p = static_cast<int>((m_history_sessionRead / static_cast<float>(m_history_sessionCount)) * 100.f);
        }
    }

    //qDebug() << "DeviceSensor::getHistoryUpdatePercent(" << m_history_session_read << "/" <<  m_history_session_count << ")";

    return p;
}

QDateTime DeviceSensor::getLastMove() const
{
    if (m_device_lastmove > 0)
    {
        return QDateTime::fromSecsSinceEpoch(QDateTime::currentSecsSinceEpoch() - m_device_lastmove);
    }

    return QDateTime();
}

float DeviceSensor::getLastMove_days() const
{
    float days = (m_device_lastmove / 3600.f / 24.f);
    if (days < 0.f) days = 0.f;

    return days;
}

/* ************************************************************************** */
/* ************************************************************************** */
