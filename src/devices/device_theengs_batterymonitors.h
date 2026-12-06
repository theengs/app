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

#ifndef DEVICE_THEENGS_BATTERYMONITORS_H
#define DEVICE_THEENGS_BATTERYMONITORS_H
/* ************************************************************************** */

#include "device_theengs.h"

#include <QObject>
#include <QList>
#include <QDateTime>
#include <QElapsedTimer>

#include <QBluetoothDeviceInfo>
#include <QLowEnergyController>

/* ************************************************************************** */

/*!
 * Theengs generic battery monitors
 */
class DeviceTheengsBatteryMonitors: public DeviceTheengs
{
    Q_OBJECT

    Q_PROPERTY(QString preset READ getPreset WRITE setPreset NOTIFY presetUpdated)

    // battery monitor settings
    QString m_preset;

    QString getPreset() const { return m_preset; }
    void setPreset(const QString &p);

protected:
    bool areValuesValid_voltagepercent(const float v, const int p) const;
    bool areValuesValid_voltage(const float v) const;
    bool areValuesValid_percent(const int p) const;

    bool addRealtimeRecord_voltagepercent(const QDateTime &timestamp, const float v, const int p);
    bool addRealtimeRecord_voltage(const QDateTime &timestamp, const float v);
    bool addRealtimeRecord_percent(const QDateTime &timestamp, const int p);

signals:
    void presetUpdated();

public:
    DeviceTheengsBatteryMonitors(const QString &deviceAddr, const QString &deviceName,
                                 const QString &deviceModel, const QString &devicePropsJson,
                                 QObject *parent = nullptr);
    DeviceTheengsBatteryMonitors(const QBluetoothDeviceInfo &d,
                                 const QString &deviceModel, const QString &devicePropsJson,
                                 QObject *parent = nullptr);
    ~DeviceTheengsBatteryMonitors();

    // theengs decoder
    void parseTheengsProps(const QString &json);
    void parseTheengsAdvertisement(const QString &json);

    bool hasRealtime() const { return true; }
};

/* ************************************************************************** */
#endif // DEVICE_THEENGS_BATTERYMONITORS_H
