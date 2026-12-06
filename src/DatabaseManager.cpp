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

#include "DatabaseManager.h"
#include "SettingsManager.h"
#include "ChartData.h"

#include <QDir>
#include <QFile>
#include <QString>
#include <QDateTime>
#include <QStandardPaths>
#include <QDebug>

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QHash>

#include <algorithm>

/* ************************************************************************** */

DatabaseManager *DatabaseManager::instance = nullptr;

DatabaseManager *DatabaseManager::getInstance()
{
    if (instance == nullptr)
    {
        instance = new DatabaseManager();
    }

    return instance;
}

DatabaseManager::DatabaseManager()
{
    bool status = false;

    if (!status)
    {
        status = openDatabase_mysql();
    }
    if (!status)
    {
        status = openDatabase_sqlite();
    }

    // hourly slots are rolled up from the short term ones, and old slots deleted
    m_chartMaintenanceTimer.setInterval(60 * 60 * 1000);
    connect(&m_chartMaintenanceTimer, &QTimer::timeout, this, [this]() { maintainChartData(); });
    if (m_dbInternalOpen || m_dbExternalOpen) m_chartMaintenanceTimer.start();
}

DatabaseManager::~DatabaseManager()
{
    //
}

/* ************************************************************************** */
/* ************************************************************************** */

bool DatabaseManager::openDatabase_sqlite()
{
    if (QSqlDatabase::isDriverAvailable("QSQLITE"))
    {
        m_dbInternalAvailable = true;

        if (m_dbInternalOpen)
        {
            closeDatabase();
        }

        QString dbPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

        if (dbPath.isEmpty() == false)
        {
            QDir dbDirectory(dbPath);
            if (dbDirectory.exists() == false)
            {
                if (dbDirectory.mkpath(dbPath) == false)
                {
                    qWarning() << "Cannot create dbDirectory...";
                }
            }

            if (dbDirectory.exists())
            {
                dbPath += "/data.db";

                QSqlDatabase dbFile(QSqlDatabase::addDatabase("QSQLITE"));
                dbFile.setDatabaseName(dbPath);

                if (dbFile.isOpen())
                {
                    m_dbInternalOpen = true;
                }
                else
                {
                    if (dbFile.open())
                    {
                        m_dbInternalOpen = true;

                        // Migrations //////////////////////////////////////////

                        // Must be done before the creation, so we migrate old data tables
                        // instead of creating new empty tables

                        migrateDatabase();

                        // Check if our tables exists //////////////////////////

                        createDatabase();
                        maintainChartData(m_chartBackfilled ? 0 : -1);
                    }
                    else
                    {
                        qWarning() << "Cannot open database... Error:" << dbFile.lastError();
                    }
                }
            }
            else
            {
                qWarning() << "Cannot create nor open dbDirectory...";
            }
        }
        else
        {
            qWarning() << "Cannot find QStandardPaths::AppDataLocation directory...";
        }
    }
    else
    {
        qWarning() << "> SQLite is NOT available";
        m_dbInternalAvailable = false;
    }

    return m_dbInternalOpen;
}

/* ************************************************************************** */

bool DatabaseManager::openDatabase_mysql()
{
    if (QSqlDatabase::isDriverAvailable("QMYSQL"))
    {
        m_dbExternalAvailable = true;

        if (m_dbExternalOpen)
        {
            closeDatabase();
        }

        SettingsManager *sm = SettingsManager::getInstance();

        if (sm && sm->getMySQL())
        {
            QSqlDatabase db = QSqlDatabase::addDatabase("QMYSQL");
            db.setHostName(sm->getMysqlHost());
            db.setPort(sm->getMysqlPort());
            db.setDatabaseName(sm->getMysqlName());
            db.setUserName(sm->getMysqlUser());
            db.setPassword(sm->getMysqlPassword());

            if (db.isOpen())
            {
                m_dbExternalOpen = true;
            }
            else
            {
                if (db.open())
                {
                    m_dbExternalOpen = true;

                    // Migrations ///////////////////////////////////////////////////

                    // Must be done before the creation, so we migrate old data tables
                    // instead of creating new empty tables

                    migrateDatabase();

                    // Check if our tables exists //////////////////////////////////

                    createDatabase();
                    maintainChartData(m_chartBackfilled ? 0 : -1);
                }
                else
                {
                    qWarning() << "Cannot open database... Error:" << db.lastError();
                }
            }
        }
    }
    else
    {
        qDebug() << "> MySQL is NOT available";
        m_dbExternalAvailable = false;
    }

    return m_dbExternalOpen;
}

/* ************************************************************************** */

void DatabaseManager::closeDatabase()
{
    QSqlDatabase db = QSqlDatabase::database();
    if (db.isValid())
    {
        QString conName = db.connectionName();

        // close db
        db.close();
        db = QSqlDatabase();
        QSqlDatabase::removeDatabase(conName);

        m_dbInternalOpen = false;
        m_dbExternalOpen = false;
    }
}

/* ************************************************************************** */

void DatabaseManager::resetDatabase()
{
    QSqlDatabase db = QSqlDatabase::database();
    if (db.isValid())
    {
        QString dbName = db.databaseName();
        QString conName = db.connectionName();

        // close db
        db.close();
        db = QSqlDatabase();
        QSqlDatabase::removeDatabase(conName);

        m_dbInternalOpen = false;
        m_dbExternalOpen = false;

        // remove db file
        QFile::remove(dbName);
    }
}

/* ************************************************************************** */
/* ************************************************************************** */

bool DatabaseManager::tableExists(const QString &tableName)
{
    bool result = false;

    if (tableName.isEmpty())
    {
        qWarning() << "tableExists() with empty table name!";
    }
    else
    {
        QSqlQuery checkTable;
        if (m_dbInternalOpen) // sqlite
        {
            checkTable.exec("PRAGMA table_info(" + tableName + ");");
        }
        else if (m_dbExternalOpen) // mysql
        {
            checkTable.exec("SELECT * FROM information_schema.tables WHERE table_schema = 'theengs' AND table_name = '" + tableName + "' LIMIT 1;");
            //checkTable.exec("SELECT * FROM information_schema.TABLES WHERE TABLE_NAME = '" + tableName + "' AND TABLE_SCHEMA in (SELECT DATABASE());");
        }
        if (checkTable.first())
        {
            result = true;
        }
    }

    return result;
}

void DatabaseManager::createDatabase()
{
    if (!tableExists("version"))
    {
        qDebug() << "+ Adding 'version' table to local database";

        QSqlQuery createDbVersion;
        createDbVersion.prepare("CREATE TABLE version (dbVersion INT);");
        if (createDbVersion.exec())
        {
            QSqlQuery writeDbVersion;
            writeDbVersion.prepare("INSERT INTO version (dbVersion) VALUES (:dbVersion)");
            writeDbVersion.bindValue(":dbVersion", s_dbCurrentVersion);
            writeDbVersion.exec();
        }
        else
        {
            qWarning() << "> createDbVersion.exec() ERROR"
                       << createDbVersion.lastError().type() << ":" << createDbVersion.lastError().text();
        }
    }

    if (!tableExists("lastRun"))
    {
        qDebug() << "+ Adding 'lastRun' table to local database";

        QSqlQuery createLastRun;
        createLastRun.prepare("CREATE TABLE lastRun (lastRun DATETIME);");
        if (createLastRun.exec())
        {
            QSqlQuery writeLastRun;
            writeLastRun.prepare("INSERT INTO lastRun (lastRun) VALUES (:lastRun)");
            writeLastRun.bindValue(":lastRun", QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"));
            writeLastRun.exec();
        }
        else
        {
            qWarning() << "> createLastRun.exec() ERROR"
                       << createLastRun.lastError().type() << ":" << createLastRun.lastError().text();
        }
    }

    if (!tableExists("gateways"))
    {
        qDebug() << "+ Adding 'gateways' table to local database";

        QSqlQuery createGateways;
        createGateways.prepare("CREATE TABLE gateways (" \
                               "deviceAddr VARCHAR(38) PRIMARY KEY," \
                               "deviceAddrMAC VARCHAR(17)," \
                               "deviceName VARCHAR(255)," \
                               "deviceModel VARCHAR(255)," \
                               "isOnboarded BOOLEAN DEFAULT FALSE," \
                               "password VARCHAR(64)," \
                               "settings VARCHAR(255)" \
                               ");");

        if (createGateways.exec() == false)
        {
            qWarning() << "> createGateways.exec() ERROR"
                       << createGateways.lastError().type() << ":" << createGateways.lastError().text();
        }
    }

    if (!tableExists("devices"))
    {
        qDebug() << "+ Adding 'devices' table to local database";

        QSqlQuery createDevices;
        createDevices.prepare("CREATE TABLE devices (" \
                              "deviceAddr VARCHAR(38) PRIMARY KEY," \
                              "deviceAddrMAC VARCHAR(17)," \
                              "deviceName VARCHAR(255)," \
                              "deviceModel VARCHAR(255)," \
                              "deviceFirmware VARCHAR(255)," \
                              "deviceBattery INT," \
                              "associatedName VARCHAR(255)," \
                              "locationName VARCHAR(255)," \
                              "lastSeen DATETIME," \
                              "lastSync DATETIME," \
                              "isEnabled BOOLEAN DEFAULT TRUE," \
                              "isOutside BOOLEAN DEFAULT FALSE," \
                              "manualOrderIndex INT," \
                              "settings VARCHAR(255)" \
                              ");");

        if (createDevices.exec() == false)
        {
            qWarning() << "> createDevices.exec() ERROR"
                       << createDevices.lastError().type() << ":" << createDevices.lastError().text();
        }
    }

    if (!tableExists("devicesBlacklist"))
    {
        qDebug() << "+ Adding 'devicesBlacklist' table to local database";

        QSqlQuery createDevicesBlacklist;
        createDevicesBlacklist.prepare("CREATE TABLE devicesBlacklist (" \
                                       "deviceAddr VARCHAR(38) PRIMARY KEY" \
                                       ");");

        if (createDevicesBlacklist.exec() == false)
        {
            qWarning() << "> createDevicesBlacklist.exec() ERROR"
                       << createDevicesBlacklist.lastError().type() << ":" << createDevicesBlacklist.lastError().text();
        }
    }

    if (!tableExists("chartData"))
    {
        createChartTable();
    }

    if (!tableExists("tempPresets"))
    {
        qDebug() << "+ Adding 'tempPresets' table to local database";
        QSqlQuery createTempPresets;
        createTempPresets.prepare("CREATE TABLE tempPresets (" \
                                  "id INTEGER PRIMARY KEY," \
                                    "type INTEGER," \
                                    "name VARCHAR(32)," \
                                    "ranges VARCHAR(1024)" \
                                  ");");

        if (createTempPresets.exec() == false)
        {
            qWarning() << "> createTempPresets.exec() ERROR"
                       << createTempPresets.lastError().type() << ":" << createTempPresets.lastError().text();
        }
    }
}

/* ************************************************************************** */
/* ************************************************************************** */

void DatabaseManager::migrateDatabase()
{
    int dbVersion = 0;

    QSqlQuery readVersion;
    readVersion.prepare("SELECT dbVersion FROM version");
    readVersion.exec();
    if (readVersion.first())
    {
        dbVersion = readVersion.value(0).toInt();
        //qDebug() << "dbVersion is #" << dbVersion;
    }
    readVersion.finish();

    if (dbVersion > 0 && dbVersion != s_dbCurrentVersion)
    {
        if (dbVersion == 1)
        {
            if (migrate_v1v2())
            {
                QSqlQuery updateDbVersion("UPDATE version SET dbVersion=2");
                dbVersion = 2;
            }
        }

        if (dbVersion == 2)
        {
            if (migrate_v2v3())
            {
                QSqlQuery updateDbVersion("UPDATE version SET dbVersion=3");
                dbVersion = 3;
            }
        }

        if (dbVersion == 3)
        {
            if (migrate_v3v4())
            {
                QSqlQuery updateDbVersion("UPDATE version SET dbVersion=4");
                dbVersion = 4;
            }
        }

        if (dbVersion == 4)
        {
            if (migrate_v4v5())
            {
                QSqlQuery updateDbVersion("UPDATE version SET dbVersion=5");
                dbVersion = 5;
            }
        }
    }
}

/* ************************************************************************** */
/* ************************************************************************** */

/*!
 * \brief The chart data of every sensor, one row per data key and time slot.
 *
 * - dataKey: the Home Assistant name of the data (temperature, humidity, voltage...)
 * - resolution: length of the slot in seconds (60 for probes, 300 for the others,
 *   3600 for the hourly rollup), or 0 for events like a weigh-in (one row each)
 * - slotStart: UTC epoch seconds, aligned on the resolution
 * - the min/mean/max/last of the 'count' readings received during the slot
 */
bool DatabaseManager::createChartTable()
{
    qDebug() << "+ Adding 'chartData' table to local database";

    QSqlQuery createChartData;
    createChartData.prepare("CREATE TABLE chartData (" \
                            "deviceAddr CHAR(38) NOT NULL," \
                            "dataKey VARCHAR(32) NOT NULL," \
                            "resolution INT NOT NULL," \
                            "slotStart BIGINT NOT NULL," \
                            "count INT NOT NULL," \
                              "valueMin FLOAT," \
                              "valueMean FLOAT," \
                              "valueMax FLOAT," \
                              "valueLast FLOAT," \
                            "PRIMARY KEY(deviceAddr, dataKey, resolution, slotStart)," \
                            "FOREIGN KEY(deviceAddr) REFERENCES devices(deviceAddr) ON DELETE NO ACTION ON UPDATE NO ACTION" \
                            ");");

    if (createChartData.exec() == false)
    {
        qWarning() << "> createChartData.exec() ERROR"
                   << createChartData.lastError().type() << ":" << createChartData.lastError().text();
        return false;
    }

    return true;
}

/* ************************************************************************** */

/*!
 * \brief Hourly slots, from the short term (1 and 5 minute) slots of the completed hours since 'since'.
 */
bool DatabaseManager::rollupChartData(qint64 since)
{
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const qint64 currentHour = now - (now % 3600);

    QSqlQuery read;
    read.prepare("SELECT deviceAddr, dataKey, slotStart, count, valueMin, valueMean, valueMax, valueLast " \
                 "FROM chartData " \
                 "WHERE resolution IN (60, 300) AND slotStart >= :since AND slotStart < :currentHour " \
                 "ORDER BY slotStart ASC;");
    read.bindValue(":since", since - (since % 3600));
    read.bindValue(":currentHour", currentHour);
    if (read.exec() == false)
    {
        qWarning() << "> rollupChartData() ERROR" << read.lastError().type() << ":" << read.lastError().text();
        return false;
    }

    QHash<ChartSlotKey, ChartSlot> hours;
    while (read.next())
    {
        const qint64 slot = read.value(2).toLongLong();
        ChartSlotKey key { read.value(0).toString(), read.value(1).toString(), 3600, slot - (slot % 3600) };
        hours[key].merge(ChartSlot::fromRow(read.value(3).toInt(), read.value(4).toFloat(), read.value(5).toFloat(),
                                            read.value(6).toFloat(), read.value(7).toFloat(), slot));
    }

    return ChartSlot::write(hours);
}

void DatabaseManager::purgeChartData()
{
    const qint64 now = QDateTime::currentSecsSinceEpoch();

    QSqlQuery purgeShort;
    purgeShort.prepare("DELETE FROM chartData WHERE resolution IN (60, 300) AND slotStart < :limit");
    purgeShort.bindValue(":limit", now - s_chartShortTermDays * 86400LL);
    purgeShort.exec();

    QSqlQuery purgeLong;
    purgeLong.prepare("DELETE FROM chartData WHERE resolution IN (0, 3600) AND slotStart < :limit");
    purgeLong.bindValue(":limit", now - s_chartLongTermDays * 86400LL);
    purgeLong.exec();

    // data in the future was saved while the clock of the device was wrong
    if (QDate::currentDate().year() >= 2026)
    {
        QSqlQuery purgeFuture;
        purgeFuture.prepare("DELETE FROM chartData WHERE slotStart > :limit");
        purgeFuture.bindValue(":limit", now + 86400LL);
        purgeFuture.exec();
    }
}

/*!
 * \param rollupSince: roll up the hours since this time (UTC epoch s), the last 3 days if negative
 */
void DatabaseManager::maintainChartData(qint64 rollupSince)
{
    if (!m_dbInternalOpen && !m_dbExternalOpen) return;

    if (rollupSince < 0) rollupSince = QDateTime::currentSecsSinceEpoch() - 3 * 86400;
    rollupChartData(rollupSince);
    purgeChartData();
    m_chartBackfilled = false;
}

/* ************************************************************************** */

/*!
 * \brief Version 4: the chart data of all sensors moves to the 'chartData' table.
 *
 * The records of the previous tables are copied as single reading slots (1 minute for the
 * probes, 5 minutes for the others, events for the weigh-ins), the hourly slots are rolled up
 * once the database is open. The previous tables are then dropped by migrate_v4v5().
 */
bool DatabaseManager::migrate_v3v4()
{
    qWarning() << "DatabaseManager::migrate_v3v4()";

    if (!tableExists("chartData") && !createChartTable()) return false;

    struct Column { QString name; QString key; int resolution; };
    const QList<std::pair<QString, QList<Column>>> tables = {
        { "plantData", { {"soilMoisture", "moisture", 300}, {"soilConductivity", "conductivity", 300},
                         {"soilTemperature", "soil_temperature", 300}, {"soilPH", "ph", 300},
                         {"temperature", "temperature", 300}, {"humidity", "humidity", 300},
                         {"luminosity", "illuminance", 300}, {"watertank", "water_tank", 300} } },
        { "thermoData", { {"temperature", "temperature", 300}, {"humidity", "humidity", 300},
                          {"pressure", "pressure", 300} } },
        { "sensorData", { {"temperature", "temperature", 300}, {"humidity", "humidity", 300},
                          {"pressure", "pressure", 300}, {"luminosity", "illuminance", 300},
                          {"uv", "uv_index", 300}, {"sound", "sound_pressure", 300},
                          {"water", "water_level", 300}, {"windDirection", "wind_direction", 300},
                          {"windSpeed", "wind_speed", 300}, {"pm1", "pm1", 300},
                          {"pm25", "pm25", 300}, {"pm10", "pm10", 300},
                          {"o2", "oxygen", 300}, {"o3", "ozone", 300},
                          {"co", "carbon_monoxide", 300}, {"co2", "carbon_dioxide", 300},
                          {"no2", "nitrogen_dioxide", 300}, {"so2", "sulphur_dioxide", 300},
                          {"voc", "volatile_organic_compounds", 300}, {"hcho", "formaldehyde", 300},
                          {"radioactivity", "radioactivity", 300} } },
        { "sensorTheengs", { {"temperature1", "temperature1", 60}, {"temperature2", "temperature2", 60},
                             {"temperature3", "temperature3", 60}, {"temperature4", "temperature4", 60},
                             {"temperature5", "temperature5", 60}, {"temperature6", "temperature6", 60},
                             {"pressure1", "pressure1", 300}, {"pressure2", "pressure2", 300},
                             {"pressure3", "pressure3", 300}, {"pressure4", "pressure4", 300},
                             {"battery1", "battery1", 300}, {"battery2", "battery2", 300},
                             {"battery3", "battery3", 300}, {"battery4", "battery4", 300},
                             {"weight", "weight", 0}, {"impedance", "impedance", 0},
                             {"steps", "steps", 300} } },
    };

    QHash<ChartSlotKey, ChartSlot> rows;

    for (const auto &table: tables)
    {
        if (!tableExists(table.first)) continue;

        QStringList names;
        for (const auto &c: table.second) names << c.name;

        QSqlQuery read;
        if (read.exec("SELECT deviceAddr, timestamp, " + names.join(", ") + " FROM " + table.first + ";") == false)
        {
            qWarning() << "> migrate_v3v4() read" << table.first << "ERROR" << read.lastError().text();
            continue;
        }

        while (read.next())
        {
            const QString addr = read.value(0).toString();
            // the timestamps were saved in local time (MySQL hands them over as UTC, SQLite as text)
            const QVariant ts = read.value(1);
            QDateTime date = QDateTime::fromString(ts.toString(), "yyyy-MM-dd hh:mm:ss");
            if (ts.typeId() == QMetaType::QDateTime) date = QDateTime(ts.toDateTime().date(), ts.toDateTime().time());
            if (!date.isValid()) continue;
            const qint64 t = date.toSecsSinceEpoch();

            // sensorTheengs is shared: battery1/battery2 are the percent and voltage (1/100 V)
            // of the battery monitors, and the battery of each tire for the TPMS (with pressures)
            bool isTpms = false;
            if (table.first == "sensorTheengs")
            {
                for (int i = 0; i < table.second.size(); i++)
                    if (table.second.at(i).name.startsWith("pressure") && !read.value(i + 2).isNull()) isTpms = true;
            }

            for (int i = 0; i < table.second.size(); i++)
            {
                const QVariant value = read.value(i + 2);
                if (value.isNull()) continue;

                QString key = table.second.at(i).key;
                const int resolution = table.second.at(i).resolution;
                float v = value.toFloat();
                if (table.first == "sensorTheengs" && !isTpms)
                {
                    if (key == "battery1") key = "battery";
                    else if (key == "battery2") { key = "voltage"; v /= 100.f; }
                }
                if (!ChartSlot::isValid(key, v)) continue;

                const qint64 slot = (resolution > 0) ? (t - (t % resolution)) : t;
                rows[ChartSlotKey { addr, key, resolution, slot }].add(v, t);
            }
        }
    }

    qDebug() << "> migrate_v3v4()" << rows.size() << "chart slots";
    if (!ChartSlot::write(rows)) return false;

    m_chartBackfilled = true;
    return true;
}

/* ************************************************************************** */

/*!
 * \brief Version 5: the previous data tables are dropped, 'chartData' has their history (see migrate_v3v4()).
 */
bool DatabaseManager::migrate_v4v5()
{
    qWarning() << "DatabaseManager::migrate_v4v5()";

    if (!tableExists("chartData")) return false;

    for (const QString &table: {QStringLiteral("plantData"), QStringLiteral("thermoData"),
                                QStringLiteral("sensorData"), QStringLiteral("sensorTheengs")})
    {
        if (!tableExists(table)) continue;

        QSqlQuery drop;
        if (drop.exec("DROP TABLE " + table + ";") == false)
        {
            qWarning() << "> migrate_v4v5() drop" << table << "ERROR" << drop.lastError().text();
            return false;
        }
    }

    return true;
}

/* ************************************************************************** */

bool DatabaseManager::migrate_v1v2()
{
    qWarning() << "DatabaseManager::migrate_v1v2()";

    return false;
}

/* ************************************************************************** */

bool DatabaseManager::migrate_v2v3()
{
    qWarning() << "DatabaseManager::migrate_v2v3()";

    return false;
}

/* ************************************************************************** */
