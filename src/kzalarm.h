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
#ifndef KZALARM_H
#define KZALARM_H

#include <QObject>

class KzAlarm : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool enable READ enable WRITE setEnable NOTIFY enableChanged FINAL)
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged FINAL)
    Q_PROPERTY(QString message READ message WRITE setMessage NOTIFY messageChanged FINAL)
    Q_PROPERTY(bool admin READ admin WRITE setAdmin NOTIFY adminChanged FINAL)
    Q_PROPERTY(bool debuge READ debug WRITE setDebug NOTIFY debugChanged FINAL)

public:
    explicit KzAlarm(QObject *parent = nullptr);

    bool enable() const;
    void setEnable(bool newEnable);

    QString title() const;
    void setTitle(const QString &newTitle);

    QString message() const;
    void setMessage(const QString &newMessage);

    bool admin() const;
    void setAdmin(bool newAdmin);

    bool debug() const;
    void setDebug(bool newDebug);

signals:
    void enableChanged();
    void titleChanged();
    void messageChanged();
    void adminChanged();
    void debugChanged();

private:
    bool m_enable {false};
    QString m_title;
    QString m_message;
    bool m_admin {false};
    bool m_debug {false};
};

#endif // KZALARM_H
