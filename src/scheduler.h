/*
 * Copyright (C) 2026 Fabien Proriol <fabien.proriol@kazoe.org>
 *
 * This file is part of KaZa-Server.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * KaZa-Server is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * KaZa-Server is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <QObject>

class SchedulerPrivate;

class Scheduler : public QObject
{
    Q_OBJECT
    Q_DECLARE_PRIVATE(Scheduler)
    QScopedPointer<SchedulerPrivate> const d_ptr;

    Q_PROPERTY(QString year READ year WRITE setYear NOTIFY yearChanged)
    Q_PROPERTY(QString month READ month WRITE setMonth NOTIFY monthChanged)
    Q_PROPERTY(QString day READ day WRITE setDay NOTIFY dayChanged)
    Q_PROPERTY(QString wday READ wday WRITE setWday NOTIFY wdayChanged)
    Q_PROPERTY(QString hour READ hour WRITE setHour NOTIFY hourChanged)
    Q_PROPERTY(QString minute READ minute WRITE setMinute NOTIFY minuteChanged)
    Q_PROPERTY(QString patern READ patern WRITE setPatern NOTIFY paternChanged FINAL)
    Q_PROPERTY(bool enable READ enable WRITE setEnable NOTIFY enableChanged FINAL)

public:
    explicit Scheduler(QObject *parent = nullptr);
    virtual ~Scheduler();

    QString year() const;
    void setYear(const QString &newYear);

    QString month() const;
    void setMonth(const QString &newMonth);

    QString day() const;
    void setDay(const QString &newDay);

    QString wday() const;
    void setWday(const QString &newWday);

    QString hour() const;
    void setHour(const QString &newHour);

    QString minute() const;
    void setMinute(const QString &newMinute);

    QString patern() const;
    void setPatern(const QString &newPatern);

    bool enable() const;
    void setEnable(bool newEnable);

signals:
    void yearChanged();
    void monthChanged();
    void dayChanged();
    void wdayChanged();
    void hourChanged();
    void minuteChanged();
    void enableChanged();
    void timeout();

    void paternChanged();

private slots:
    void __tick();
};

#endif // SCHEDULER_H
