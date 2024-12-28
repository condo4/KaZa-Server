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
#ifndef KAZACONNECTION_H
#define KAZACONNECTION_H

#include <QObject>
#include <QMap>
#include <QDateTime>
#include <QVariant>
#include <QAbstractSocket>
#include <QGeoCoordinate>
#include <kazaprotocol.h>


class QTcpSocket;
class KaZaObject;

class KaZaConnection : public QObject
{
    Q_OBJECT
    KaZaProtocol m_protocol;
    QString m_user;
    QString m_devicename;
    int m_channel;
    QString m_idlog;
    QMap<QString, KaZaObject*>  m_obj;
    QMap<QString, quint16>      m_ids;
    QMap<uint16_t, QTcpSocket*> m_sockets;
    bool m_dmzEnabled {false};
    bool m_lastChangeEnabled {false};   // opt-in: FEATURES:LASTCHANGE
    bool m_valid {false};
    QGeoCoordinate m_gpsPosition;
    QString m_gpsProvider;

public:
    explicit KaZaConnection(QTcpSocket *socket, QObject *parent = nullptr);
    quint16 id() const;
    void sendNotify(QString text, QString category = QString());
    void askPosition();
    void sendObjectsList();
    void sendObjectTimes();
    void sendObjectValue(KaZaObject *obj, quint16 index);
    void enableDMZ();
    void subscribeToObject(KaZaObject *obj, quint16 index, bool sendDesc = true);
    bool isDmzEnabled() const { return m_dmzEnabled; }
    QGeoCoordinate gpsPosition() const { return m_gpsPosition; }
    QString gpsProvider() const { return m_gpsProvider; }

    QString user() const;

signals:
    void disconnectFromHost();
    void userAuthenticated();

private slots:
    // Version negotiation
    void _processVersionNegotiated(QString &username, QString &devicename, int channel);
    void _processVersionIncompatible(QString reason);

    // Regular protocol frames
    void _processFrameSystem(const QString &command);
    void _processFrameObject(quint16 objectId, QVariant value, bool confirm);
    void _processFrameDbQuery(uint32_t queryId, QString query);
    void _processFrameHistory(uint32_t queryId, QString domain, QString object,
                               QDateTime start, QDateTime end, quint8 step);
    void _processFrameServiceRequest(quint32 id, QString service, QVariantMap params);
    void _processFrameServiceCancel(quint32 id);
    void _processFrameSocketConnect(uint16_t socketId, const QString hostname, uint16_t port);
    void _processFrameSocketData(uint16_t socketId, QByteArray data);
    void _processFrameSocketState(uint16_t socketId, uint16_t state);
    void _sockReadyRead();
    void _sockStateChange(QAbstractSocket::SocketState state);

    void _objectChanged();
    void _disconnectFromHost();

private:
    QString idlog() const;
    void _releaseSocket(uint16_t socketId);
};

#endif // KAZACONNECTION_H
