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
#ifndef KAZAREMOTECONNECTION_H
#define KAZAREMOTECONNECTION_H

#include <QObject>
class QTcpSocket;

class KaZaRemoteConnection : public QObject
{
    Q_OBJECT
    QTcpSocket *m_socket;
    QByteArray m_pending;

public:
    explicit KaZaRemoteConnection(QTcpSocket *socket, QObject *parent = nullptr);
    quint16 id();

signals:
    void disconnectFromHost();

private slots:
    void _dataReady();
    void _processPacket(const QByteArray &packet);

private:
    void __clientconf(const QString &adminPassword, const QString &username, const QString &userPassword);

    void _disconnectFromHost();
};

#endif // KAZAREMOTECONNECTION_H
