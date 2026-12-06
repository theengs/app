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

#ifndef CHART_DATA_H
#define CHART_DATA_H
/* ************************************************************************** */

#include <QString>
#include <QStringList>
#include <QHash>
#include <QList>

/* ************************************************************************** */

/*!
 * \brief Identifies one row of the 'chartData' table (see DatabaseManager::createChartTable()).
 */
struct ChartSlotKey
{
    QString deviceAddr;
    QString dataKey;
    int resolution = 0;     //!< seconds, 0 for an event
    qint64 slotStart = 0;   //!< UTC epoch seconds

    bool operator==(const ChartSlotKey &o) const
    {
        return slotStart == o.slotStart && resolution == o.resolution &&
               dataKey == o.dataKey && deviceAddr == o.deviceAddr;
    }
};

inline size_t qHash(const ChartSlotKey &k, size_t seed = 0)
{
    return qHashMulti(seed, k.deviceAddr, k.dataKey, k.resolution, k.slotStart);
}

/*!
 * \brief The readings of one data key during one time slot: count, min, mean, max and last value.
 */
struct ChartSlot
{
    int count = 0;
    float min = 0.f;
    float max = 0.f;
    double sum = 0.0;
    float last = 0.f;
    qint64 lastTime = 0;    //!< time of 'last' (UTC epoch seconds)

    void add(const float value, const qint64 time);
    void merge(const ChartSlot &other);
    float mean() const { return (count > 0) ? static_cast<float>(sum / count) : 0.f; }

    static ChartSlot fromRow(int count, float min, float mean, float max, float last, qint64 lastTime);

    //! Readings that mean 'no value' (-99, or 0 for what can't be 0) are not saved
    static bool isValid(const QString &dataKey, const float value);

    //! Write (replace) slots in the 'chartData' table, in one transaction
    static bool write(const QHash<ChartSlotKey, ChartSlot> &rows);
};

/*!
 * \brief A row read from the 'chartData' table.
 */
struct ChartRow
{
    QString dataKey;
    int resolution = 0;
    qint64 slotStart = 0;
    ChartSlot slot;

    //! Middle of the slot (UTC epoch ms), where its value is drawn
    qint64 center() const { return (slotStart + resolution / 2) * 1000; }
};

/*!
 * \brief Read the slots of some data keys of a device, oldest first.
 *
 * Hourly slots are used for the completed hours when 'hourly' is set, the short term
 * slots otherwise (and for the current hour, not rolled up yet). Events are always read.
 */
QList<ChartRow> readChartRows(const QString &deviceAddr, const QStringList &dataKeys,
                              qint64 from, int shortResolution, bool hourly);

/* ************************************************************************** */
#endif // CHART_DATA_H
