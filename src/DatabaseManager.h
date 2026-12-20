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

#ifndef DATABASE_MANAGER_H
#define DATABASE_MANAGER_H
/* ************************************************************************** */

#include <QObject>
#include <QString>
#include <QTimer>

/* ************************************************************************** */

/*!
 * \brief The DatabaseManager class
 */
class DatabaseManager: public QObject
{
    Q_OBJECT

    const static int s_dbCurrentVersion = 5;

    bool m_dbInternalAvailable = false;
    bool m_dbInternalOpen = false;
    bool m_dbExternalAvailable = false;
    bool m_dbExternalOpen = false;

    bool openDatabase_sqlite();
    bool openDatabase_mysql();
    void closeDatabase();

    void createDatabase();
    void resetDatabase();
    void deleteDatabase();

    bool tableExists(const QString &tableName);
    void migrateDatabase();
    bool migrate_v1v2();
    bool migrate_v2v3();
    bool migrate_v3v4();
    bool migrate_v4v5();

    // chart data (see createChartTable())
    QTimer m_chartMaintenanceTimer;
    bool m_chartBackfilled = false; //!< history was just copied from the previous tables
    bool createChartTable();
    void maintainChartData(qint64 rollupSince = -1);
    bool rollupChartData(qint64 since);
    void purgeChartData();

    // Singleton
    static DatabaseManager *instance;
    DatabaseManager();
    ~DatabaseManager();

public:
    static DatabaseManager *getInstance();

    Q_INVOKABLE bool hasDatabaseInternal() const { return m_dbInternalOpen; }
    Q_INVOKABLE bool hasDatabaseExternal() const { return m_dbExternalOpen; }

    // chart data retention
    static const int s_chartShortTermDays = 30;     //!< 1 and 5 minute slots
    static const int s_chartLongTermDays = 2 * 365; //!< hourly slots and events
};

/* ************************************************************************** */
#endif // DATABASE_MANAGER_H
