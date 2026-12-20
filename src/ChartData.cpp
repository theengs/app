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

#include "ChartData.h"

#include <QDateTime>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

#include <algorithm>

/* ************************************************************************** */

void ChartSlot::add(const float value, const qint64 time)
{
    if (count == 0) { min = value; max = value; }
    else { min = std::min(min, value); max = std::max(max, value); }
    sum += value;
    count++;
    if (time >= lastTime) { last = value; lastTime = time; }
}

void ChartSlot::merge(const ChartSlot &other)
{
    if (other.count <= 0) return;
    if (count == 0) { min = other.min; max = other.max; }
    else { min = std::min(min, other.min); max = std::max(max, other.max); }
    sum += other.sum;
    count += other.count;
    if (other.lastTime >= lastTime) { last = other.last; lastTime = other.lastTime; }
}

ChartSlot ChartSlot::fromRow(int count, float min, float mean, float max, float last, qint64 lastTime)
{
    ChartSlot s;
    s.count = count;
    s.min = min;
    s.max = max;
    s.sum = static_cast<double>(mean) * count;
    s.last = last;
    s.lastTime = lastTime;
    return s;
}

bool ChartSlot::isValid(const QString &dataKey, const float value)
{
    if (value <= -40.f) return false; // -99 is used for 'no value'

    // battery monitors and scales save 0 when they don't report a value
    if (dataKey == "battery" || dataKey == "voltage" ||
        dataKey == "weight" || dataKey == "impedance") return (value > 0.f);

    return true;
}

bool ChartSlot::write(const QHash<ChartSlotKey, ChartSlot> &rows)
{
    if (rows.isEmpty()) return true;

    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();

    QSqlQuery write;
    write.prepare("REPLACE INTO chartData (deviceAddr, dataKey, resolution, slotStart, count, valueMin, valueMean, valueMax, valueLast) " \
                  "VALUES (:deviceAddr, :dataKey, :resolution, :slotStart, :count, :valueMin, :valueMean, :valueMax, :valueLast)");

    for (auto it = rows.constBegin(); it != rows.constEnd(); ++it)
    {
        if (it.value().count <= 0) continue;

        write.bindValue(":deviceAddr", it.key().deviceAddr);
        write.bindValue(":dataKey", it.key().dataKey);
        write.bindValue(":resolution", it.key().resolution);
        write.bindValue(":slotStart", it.key().slotStart);
        write.bindValue(":count", it.value().count);
        write.bindValue(":valueMin", it.value().min);
        write.bindValue(":valueMean", it.value().mean());
        write.bindValue(":valueMax", it.value().max);
        write.bindValue(":valueLast", it.value().last);

        if (write.exec() == false)
        {
            qWarning() << "> ChartSlot::write() ERROR" << write.lastError().type() << ":" << write.lastError().text();
            db.rollback();
            return false;
        }
    }

    return db.commit();
}

/* ************************************************************************** */

QList<ChartRow> readChartRows(const QString &deviceAddr, const QStringList &dataKeys,
                              qint64 from, int shortResolution, bool hourly)
{
    QList<ChartRow> rows;
    if (dataKeys.isEmpty()) return rows;

    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const qint64 currentHour = now - (now % 3600);

    QStringList placeholders;
    for (int i = 0; i < dataKeys.size(); i++) placeholders << ":k" + QString::number(i);

    // hourly: the rolled up hours, then the short term rows of the current hour
    const QString slotFilter = hourly ?
        "((resolution = 3600 AND slotStart < :currentHour) OR (resolution = :short AND slotStart >= :currentHour) OR resolution = 0)" :
        "(resolution = :short OR resolution = 0)";

    QSqlQuery read;
    read.prepare("SELECT dataKey, resolution, slotStart, count, valueMin, valueMean, valueMax, valueLast " \
                 "FROM chartData " \
                 "WHERE deviceAddr = :deviceAddr AND dataKey IN (" + placeholders.join(", ") + ") " \
                   "AND slotStart >= :from AND " + slotFilter + " " \
                 "ORDER BY slotStart ASC;");
    read.bindValue(":deviceAddr", deviceAddr);
    for (int i = 0; i < dataKeys.size(); i++) read.bindValue(placeholders.at(i), dataKeys.at(i));
    read.bindValue(":from", from);
    read.bindValue(":short", shortResolution);
    if (hourly) read.bindValue(":currentHour", currentHour);

    if (read.exec() == false)
    {
        qWarning() << "> readChartRows() ERROR" << read.lastError().type() << ":" << read.lastError().text();
        return rows;
    }

    while (read.next())
    {
        ChartRow r;
        r.dataKey = read.value(0).toString();
        r.resolution = read.value(1).toInt();
        r.slotStart = read.value(2).toLongLong();
        r.slot = ChartSlot::fromRow(read.value(3).toInt(), read.value(4).toFloat(), read.value(5).toFloat(),
                                    read.value(6).toFloat(), read.value(7).toFloat(), r.slotStart);
        rows.push_back(r);
    }

    return rows;
}

/* ************************************************************************** */
