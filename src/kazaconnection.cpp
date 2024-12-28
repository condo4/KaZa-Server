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
#include "kazaconnection.h"
#include "kazamanager.h"
#include "kazaobject.h"
#include "kzalarm.h"
#include "kazauser.h"
#include "historydomains.h"
#include "kazaservicemanager.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointer>
#include <QRegularExpression>
#include <QTcpSocket>
#include <QFile>
#include <QTimer>
#include <QBuffer>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QSqlError>


QString KaZaConnection::user() const
{
    return m_user;
}

KaZaConnection::KaZaConnection(QTcpSocket *socket, QObject *parent)
    : QObject{parent}
    , m_protocol(socket)
{
#ifdef DEBUG_CONNECTION
    qDebug().noquote().nospace() << "SSL " << id() << ": Connected";
#endif
    // Setup version negotiation signals (server waits for client version)
    QObject::connect(&m_protocol, &KaZaProtocol::versionNegotiated, this, &KaZaConnection::_processVersionNegotiated);
    QObject::connect(&m_protocol, &KaZaProtocol::versionIncompatible, this, &KaZaConnection::_processVersionIncompatible);

    // Setup regular protocol signals
    QObject::connect(&m_protocol, &KaZaProtocol::disconnectFromHost, this, &KaZaConnection::_disconnectFromHost);
    QObject::connect(&m_protocol, &KaZaProtocol::frameCommand, this, &KaZaConnection::_processFrameSystem);
    QObject::connect(&m_protocol, &KaZaProtocol::frameOject, this, &KaZaConnection::_processFrameObject);
    QObject::connect(&m_protocol, &KaZaProtocol::frameDbQuery, this, &KaZaConnection::_processFrameDbQuery);
    QObject::connect(&m_protocol, &KaZaProtocol::frameHistory, this, &KaZaConnection::_processFrameHistory);
    QObject::connect(&m_protocol, &KaZaProtocol::frameServiceRequest, this, &KaZaConnection::_processFrameServiceRequest);
    QObject::connect(&m_protocol, &KaZaProtocol::frameServiceCancel, this, &KaZaConnection::_processFrameServiceCancel);
    QObject::connect(&m_protocol, &KaZaProtocol::frameSocketConnect, this, &KaZaConnection::_processFrameSocketConnect);
    QObject::connect(&m_protocol, &KaZaProtocol::frameSocketData, this, &KaZaConnection::_processFrameSocketData);
    QObject::connect(&m_protocol, &KaZaProtocol::frameSocketState, this, &KaZaConnection::_processFrameSocketState);
}

quint16 KaZaConnection::id() const {
    return m_protocol.peerPort();
}

void KaZaConnection::sendNotify(QString text, QString category) {
    // Notification category (Android channel). NOTIFYC:<category>:<message> is only understood by
    // recent clients; without category the historical NOTIFY:<message> is sent.
    category.replace(QRegularExpression("[:\\r\\n]"), " ");
    category = category.simplified().left(40);
    qInfo() << "Notify " << m_user << ": " << text << (category.isEmpty() ? QString() : "[" + category + "]");
    if(category.isEmpty())
        m_protocol.sendCommand("NOTIFY:" + text);
    else
        m_protocol.sendCommand("NOTIFYC:" + category + ":" + text);
}

void KaZaConnection::askPosition()
{
    qInfo() << "Ask position " << m_user;
    m_protocol.sendCommand("POSITION?");
}

void KaZaConnection::sendObjectsList()
{
    QHash<QString, std::pair<QVariant, QString>> objects;
    for (KaZaObject *obj : KaZaManager::objects()) {
        if (obj)
            objects[obj->name()] = std::pair<QVariant, QString>(obj->value(), obj->unit());
    }
    m_protocol.sendFrameObjectsList(objects);
    if (m_lastChangeEnabled)
        sendObjectTimes();
}

void KaZaConnection::sendObjectTimes()
{
    QHash<QString, qint64> times;
    for (KaZaObject *obj : KaZaManager::objects()) {
        if (obj && obj->lastChange().isValid())
            times[obj->name()] = obj->lastChange().toMSecsSinceEpoch();
    }
    m_protocol.sendFrameObjectTimes(times);
}

// Sends an object value; the last-change timestamp is appended only for clients that opted in
void KaZaConnection::sendObjectValue(KaZaObject *obj, quint16 index)
{
    qint64 ts = -1;
    if (m_lastChangeEnabled && obj->lastChange().isValid())
        ts = obj->lastChange().toMSecsSinceEpoch();
    m_protocol.sendObject(index, obj->value(), false, ts);
}

void KaZaConnection::enableDMZ()
{
    if (m_dmzEnabled) {
        qInfo().noquote().nospace() << idlog() << ": DMZ already enabled";
        return;
    }

    qInfo().noquote().nospace() << idlog() << ": Enabling DMZ - subscribing to all objects";
    m_dmzEnabled = true;

    // Subscribe to all existing objects
    quint16 index = 0;
    for (KaZaObject *obj : KaZaManager::objects()) {
        if (obj && !m_obj.contains(obj->name()))
            subscribeToObject(obj, index++, false);
    }

    qInfo().noquote().nospace() << "SSL " << id() << ": DMZ enabled - subscribed to " << m_obj.size() << " objects";
}

void KaZaConnection::subscribeToObject(KaZaObject *obj, quint16 index, bool sendDesc)
{
    if (!obj) return;

    QString name = obj->name();
    if (m_obj.contains(name)) {
        return; // Already subscribed
    }

    m_obj[name] = obj;
    m_ids[name] = index;
    QObject::connect(obj, &KaZaObject::valueChanged, this, &KaZaConnection::_objectChanged);
    QObject::connect(obj, &QObject::destroyed, this, [this, name](QObject *) {
        m_obj.remove(name);
        m_ids.remove(name);
    });

    // Only send OBJDESC if client hasn't already received the objects list
    // (OBJLIST already contains name, value, and unit for all objects)
    if (sendDesc) {
        m_protocol.sendCommand("OBJDESC:" + name + ":" + obj->unit());
    }

    // Send initial value only if objects list wasn't sent
    // (OBJLIST already contains current values)
    if (sendDesc && obj->value().isValid()) {
        sendObjectValue(obj, index);
    }
}


void KaZaConnection::_processVersionNegotiated(QString &username, QString &devicename, int channel)
{
    m_channel = channel;
    m_devicename = devicename;
    m_user = username;
    QString channelName;
    switch(m_channel) {
    case 0:
        channelName = "service";
        break;
    case 1:
        channelName = "application";
        break;
    case 2:
        channelName = "cpanel";
        break;
    }

    m_idlog = m_user + "[" + channelName + "]@" + m_devicename + ":" + QString::number(m_protocol.peerPort());
    qInfo().noquote().nospace() << idlog() << ": " << "connected";
    m_valid = true;

    emit userAuthenticated();

    // Capabilities: lets clients know which optional frames this server understands
    m_protocol.sendCommand("CAPS:services=1");
    m_protocol.sendCommand("APP:" + KaZaManager::appChecksum());

    // Send all registered objects to client
    for (auto it = m_obj.constBegin(); it != m_obj.constEnd(); ++it)
    {
        sendObjectValue(it.value(), m_ids.value(it.key()));
    }
}

void KaZaConnection::_processVersionIncompatible(QString reason)
{
    qWarning().noquote().nospace() << "SSL " << id() << ": Version incompatible - " << reason;
    QTimer::singleShot(1000, this, [this]() {
        emit disconnectFromHost();
    });
}

void KaZaConnection::_processFrameSystem(const QString &command) {
    // Version negotiation is mandatory - reject if not negotiated
    if (!m_valid) {
        qWarning().noquote().nospace() << "SSL " << id() << ": Rejecting frame - version not negotiated";
        emit disconnectFromHost();
        return;
    }

    QStringList c = command.split(':');
    if(c[0] == "APP?")
    {
        // Register user and send app Checksum
#ifdef DEBUG_CONNECTION
        qDebug().noquote().nospace() << idlog() << ": System Asking application";
#endif
        m_protocol.sendFile("APP", KaZaManager::appFilename());
        return;
    }

    if(c[0] == "SERVICES?")
    {
        // Description of the services this user may call (for documentation / debug tools)
        const KaZaServiceManager *services = KaZaServiceManager::instance();
        const QJsonArray list = services ? services->describe(m_user) : QJsonArray();
        m_protocol.sendCommand("SERVICES:" + QJsonDocument(list).toJson(QJsonDocument::Compact).toBase64());
        return;
    }

    if(c[0] == "OBJLIST?")
    {
        // Client requests compressed objects list
#ifdef DEBUG_CONNECTION
        qDebug().noquote().nospace() << idlog() << ": Client requesting objects list";
#endif
        sendObjectsList();
        return;
    }

    if(c[0] == "FEATURES" && c.size() > 1 && c[1] == "LASTCHANGE")
    {
        // Opt-in: append last-change timestamps to FRAME_OBJVALUE and send FRAME_OBJTIMES.
        // Off by default so regular clients get unchanged frames.
        if (!m_lastChangeEnabled) {
            m_lastChangeEnabled = true;
            sendObjectTimes();
        }
        return;
    }

    if(c[0] == "DMZ")
    {
        // Enable DMZ mode - subscribe to all objects
        enableDMZ();
        m_protocol.sendCommand("DMZ:OK");
        return;
    }

    if(c[0] == "OBJ")
    {
        if(c.size() < 3) {
            qWarning().noquote() << idlog() << ": Malformed OBJ command:" << command;
            return;
        }
        // Register object for connection
        QString &name = c[1];
        quint16 index = c[2].toInt();
#ifdef DEBUG_CONNECTION
        qDebug().noquote().nospace() << idlog() << ": System Register object " << c[1];
#endif
        if(!m_obj.contains(c[1]))
        {
            KaZaObject *obj = KaZaManager::getObject(name);
            if(obj)
            {
                m_obj[name] = obj;
                m_ids[name] = index;
                QObject::connect(m_obj[name], &KaZaObject::valueChanged, this, &KaZaConnection::_objectChanged);
            }
            else
            {
                qWarning() << "Can't find OBJECT " << name;
                return;
            }
        }
        m_protocol.sendCommand("OBJDESC:" + name + ":" + m_obj.value(name)->unit());
        if(m_obj.value(name)->value().isValid())
        {
            sendObjectValue(m_obj.value(name), m_ids.value(name));
        }
        return;
    }

    if(c[0] == "ALARMS")
    {
        if(c.size() < 2) {
            qWarning().noquote() << idlog() << ": Malformed ALARMS command:" << command;
            return;
        }
        m_user = c[1];
        QString result;
        for(const KzAlarm *alarm: KaZaManager::alarms())
        {
            if(!alarm->enable())
                continue;
            result.append(alarm->title());
            result.append("\n");
            result.append(alarm->message());
            result.append("\n\n");
        }
        QByteArray inputData = result.toUtf8();
        QByteArray compressedData = qCompress(inputData);
        QByteArray base64Data = compressedData.toBase64();
        m_protocol.sendCommand("ALARM:" + QString::fromUtf8(base64Data));
        return;
    }

    if(c[0] == "LISTOBJECTS")
    {
        // Get list of all available objects
        QStringList objectNames = KaZaManager::getObjectKeys();
        QString objectList = objectNames.join(',');

        qInfo().noquote().nospace() << idlog() << ": Sending list of " << objectNames.size() << " objects";
        m_protocol.sendCommand("LISTOBJECTS:" + objectList);
        return;
    }

    if(c[0] == "PING")
    {
        m_protocol.sendCommand("PONG");
        return;
    }

    if(c[0] == "POSITION")
    {
        // Parse GPS position: POSITION:45,351013:3,992429:100:network
        // Format: POSITION:lat:lon:altitude:accuracy:provider
        if(c.size() == 6)
        {
            bool ok;
            double latitude = c[1].replace(",", ".").toDouble(&ok);
            if (!ok || latitude < -90.0 || latitude > 90.0) {
                qWarning().noquote() << idlog() << ": Invalid latitude in POSITION:" << c[1];
                return;
            }
            double longitude = c[2].replace(",", ".").toDouble(&ok);
            if (!ok || longitude < -180.0 || longitude > 180.0) {
                qWarning().noquote() << idlog() << ": Invalid longitude in POSITION:" << c[2];
                return;
            }
            double altitude = c[3].replace(",", ".").toDouble(&ok);
            if (!ok) {
                qWarning().noquote() << idlog() << ": Invalid altitude in POSITION:" << c[3];
                return;
            }
            double accuracy = c[4].replace(",", ".").toDouble(&ok);
            if (!ok || accuracy < 0.0) {
                qWarning().noquote() << idlog() << ": Invalid accuracy in POSITION:" << c[4];
                return;
            }
            m_gpsProvider = c[5];

            m_gpsPosition.setLatitude(latitude);
            m_gpsPosition.setLongitude(longitude);
            m_gpsPosition.setAltitude(altitude);

            // Update user position
            KaZaUser *user = KaZaManager::findUser(m_user);
            if (user) {
                user->setPosition(latitude, longitude, altitude, accuracy);
            } else {
                qWarning().noquote() << idlog() << ": POSITION drop — user not found:" << m_user;
            }
        }
        else
        {
            qWarning().noquote().nospace() << idlog() << ": Invalid POSITION command format " << command;
        }
        return;
    }

    qWarning().noquote().nospace() << idlog() << ": Unknown System Command " << command;
}

void KaZaConnection::_objectChanged() {
    KaZaObject *obj = qobject_cast<KaZaObject*>(QObject::sender());
    if (!obj) return;
#ifdef DEBUG_CONNECTION
    qDebug() << "_objectChanged " << obj->name() << obj->value();
#endif
    sendObjectValue(obj, m_ids.value(obj->name()));
}

void KaZaConnection::_disconnectFromHost()
{
    qInfo().noquote().nospace() << idlog() << ": Disconnected";
    emit disconnectFromHost();
}

QString KaZaConnection::idlog() const
{
    return m_idlog;
}

void KaZaConnection::_processFrameObject(quint16 objectId, QVariant value, bool confirm) {
    // Version negotiation is mandatory - reject if not negotiated
    if (!m_valid) {
        qWarning().noquote().nospace() << id() << ": Rejecting frame - version not negotiated";
        emit disconnectFromHost();
        return;
    }

    KaZaObject *obj = m_obj.value(m_ids.key(objectId), nullptr);
    if(obj == nullptr)
    {
        qWarning() << idlog() << ": Can't find object with id" << objectId;
        return;
    }
    obj->changeValue(value, confirm);
}


void KaZaConnection::_processFrameDbQuery(uint32_t queryId, QString query) {
    // Version negotiation is mandatory - reject if not negotiated
    if (!m_valid) {
        qWarning().noquote().nospace() << id() << ": Rejecting frame - version not negotiated";
        emit disconnectFromHost();
        return;
    }

    QSqlQuery q;
    if(q.exec(query))
    {
        QList<QList<QVariant>> result;
        bool first = true;
        QStringList columns;
        while(q.next())
        {
            QList<QVariant> data;
            for(int i = 0; i < q.record().count(); i++)
            {
                if(first)
                {
                    columns.append(q.record().fieldName(i));
                }
                data.append(q.value(i));
            }
            if(first)
            {
                first = false;
            }
            result.append(data);
        }
        m_protocol.sendDbQueryResult(queryId, columns, result);
    }
    else
    {
        qWarning() << "QUERY FAIL " + query;
    }
}

void KaZaConnection::_processFrameServiceRequest(quint32 queryId, QString service, QVariantMap params) {
    // Version negotiation is mandatory - reject if not negotiated
    if (!m_valid) {
        qWarning().noquote().nospace() << id() << ": Rejecting frame - version not negotiated";
        emit disconnectFromHost();
        return;
    }

    KaZaServiceManager *services = KaZaServiceManager::instance();
    if(!services)
    {
        KaZaProtocol::ServiceResponse r;
        r.id = queryId;
        r.status = KaZaProtocol::ServiceUnavailable;
        r.errorCode = QStringLiteral("database");
        r.errorMessage = QStringLiteral("services unavailable");
        m_protocol.sendServiceResponse(r);
        return;
    }
    QPointer<KaZaConnection> self(this);
    services->request(this, m_user, queryId, service, params, [self](const KaZaProtocol::ServiceResponse &r) {
        if(self)
            self->m_protocol.sendServiceResponse(r);
    });
}

void KaZaConnection::_processFrameServiceCancel(quint32 queryId) {
    if (!m_valid) {
        qWarning().noquote().nospace() << id() << ": Rejecting frame - version not negotiated";
        emit disconnectFromHost();
        return;
    }
    if(KaZaServiceManager *services = KaZaServiceManager::instance())
        services->cancel(this, queryId);
}

void KaZaConnection::_processFrameHistory(uint32_t queryId, QString domain, QString object,
                                           QDateTime start, QDateTime end, quint8 step)
{
    // Version negotiation is mandatory - reject if not negotiated
    if (!m_valid) {
        qWarning().noquote().nospace() << id() << ": Rejecting frame - version not negotiated";
        emit disconnectFromHost();
        return;
    }

    if (!kaZaHistoryDomains().contains(domain)) {
        qWarning().noquote() << idlog() << ": Unknown history domain:" << domain;
        m_protocol.sendHistoryResult(queryId, false, "Unknown domain: " + domain, {}, {}, {}, {});
        return;
    }

    QSqlQuery idQuery;
    idQuery.prepare("SELECT rowid FROM kaza_objects WHERE name = :name");
    idQuery.bindValue(":name", object);
    if (!idQuery.exec() || !idQuery.next()) {
        qWarning().noquote() << idlog() << ": Unknown history object:" << object;
        m_protocol.sendHistoryResult(queryId, false, "Unknown object: " + object, {}, {}, {}, {});
        return;
    }
    QVariant objectId = idQuery.value(0);

    // domain is whitelist-checked above, so it is safe to interpolate into table names here.
    QString sql;
    switch (step) {
    case KaZaProtocol::HistoryStepHour:
        sql = QStringLiteral(
            "SELECT ts, MIN(mn) AS mn, SUM(av * cnt) / SUM(cnt) AS av, MAX(mx) AS mx FROM ("
            "  SELECT date_trunc('hour', ts) AS ts, MIN(value) AS mn, AVG(value) AS av, MAX(value) AS mx, COUNT(*) AS cnt"
            "  FROM %1_raw WHERE object_id = :id AND ts >= :start AND ts < :end GROUP BY 1"
            "  UNION ALL"
            "  SELECT ts, min AS mn, avg AS av, max AS mx, count AS cnt"
            "  FROM %1_hourly WHERE object_id = :id AND ts >= :start AND ts < :end"
            ") u GROUP BY ts ORDER BY ts").arg(domain);
        break;
    case KaZaProtocol::HistoryStepDay:
        sql = QStringLiteral(
            "SELECT ts, MIN(mn) AS mn, SUM(av * cnt) / SUM(cnt) AS av, MAX(mx) AS mx FROM ("
            "  SELECT date_trunc('day', ts) AS ts, min AS mn, avg AS av, max AS mx, count AS cnt"
            "  FROM %1_hourly WHERE object_id = :id AND ts >= :start AND ts < :end"
            "  UNION ALL"
            "  SELECT ts::timestamp AS ts, min AS mn, avg AS av, max AS mx, count AS cnt"
            "  FROM %1_daily WHERE object_id = :id AND ts >= :start AND ts < :end"
            ") u GROUP BY ts ORDER BY ts").arg(domain);
        break;
    case KaZaProtocol::HistoryStepWeek:
        sql = QStringLiteral(
            "SELECT date_trunc('week', ts) AS ts, MIN(min) AS mn, SUM(avg * count) / SUM(count) AS av, MAX(max) AS mx"
            " FROM %1_daily WHERE object_id = :id AND ts >= :start AND ts < :end GROUP BY 1 ORDER BY 1").arg(domain);
        break;
    case KaZaProtocol::HistoryStepMonth:
        sql = QStringLiteral(
            "SELECT date_trunc('month', ts) AS ts, MIN(min) AS mn, SUM(avg * count) / SUM(count) AS av, MAX(max) AS mx"
            " FROM %1_daily WHERE object_id = :id AND ts >= :start AND ts < :end GROUP BY 1 ORDER BY 1").arg(domain);
        break;
    case KaZaProtocol::HistoryStepYear:
        sql = QStringLiteral(
            "SELECT date_trunc('year', ts) AS ts, MIN(min) AS mn, SUM(avg * count) / SUM(count) AS av, MAX(max) AS mx"
            " FROM %1_daily WHERE object_id = :id AND ts >= :start AND ts < :end GROUP BY 1 ORDER BY 1").arg(domain);
        break;
    default:
        qWarning().noquote() << idlog() << ": Unknown history step:" << step;
        m_protocol.sendHistoryResult(queryId, false, "Unknown step", {}, {}, {}, {});
        return;
    }

    QSqlQuery q;
    q.prepare(sql);
    q.bindValue(":id", objectId);
    q.bindValue(":start", start);
    q.bindValue(":end", end);

    if (!q.exec()) {
        qWarning().noquote() << idlog() << ": History query failed:" << q.lastError().text();
        m_protocol.sendHistoryResult(queryId, false, q.lastError().text(), {}, {}, {}, {});
        return;
    }

    QList<QDateTime> ts;
    QList<double> mn;
    QList<double> av;
    QList<double> mx;
    while (q.next()) {
        ts.append(q.value(0).toDateTime());
        mn.append(q.value(1).toDouble());
        av.append(q.value(2).toDouble());
        mx.append(q.value(3).toDouble());
    }

    m_protocol.sendHistoryResult(queryId, true, QString(), ts, mn, av, mx);
}

void KaZaConnection::_processFrameSocketConnect(uint16_t socketId, const QString hostname, uint16_t port)
{
    if(m_sockets.contains(socketId))
    {
        qWarning() << "Socket " << socketId << "allready used";
        return;
    }
    m_sockets[socketId] = new QTcpSocket(this);
    QObject::connect(m_sockets[socketId], &QTcpSocket::readyRead, this, &KaZaConnection::_sockReadyRead);
    QObject::connect(m_sockets[socketId], &QTcpSocket::stateChanged, this, &KaZaConnection::_sockStateChange);

    m_sockets[socketId]->connectToHost(hostname, port);
}

void KaZaConnection::_processFrameSocketData(uint16_t socketId, QByteArray data)
{
    if(m_sockets.contains(socketId))
    {
        m_sockets[socketId]->write(data);
    }
    else
    {
        qWarning() << "Can't find socket " << socketId;
    }
}

void KaZaConnection::_sockReadyRead()
{
    QTcpSocket *sock = qobject_cast<QTcpSocket *>(QObject::sender());
    if(sock)
    {
        uint16_t id = m_sockets.key(sock);
        QByteArray data = sock->readAll();
        m_protocol.sendSocketData(id, data);
    }
    else
    {
        qWarning() << "Can't find socket on _sockReadyRead";
    }
}

void KaZaConnection::_sockStateChange(QAbstractSocket::SocketState state)
{
    QTcpSocket *sock = qobject_cast<QTcpSocket *>(QObject::sender());
    if(sock)
    {
        uint16_t id = m_sockets.key(sock);
        m_protocol.sendSocketState(id, state);
        // The tunnelled socket is over (remote close or connection failure): forget it,
        // otherwise its id stays "allready used" and the socket lives as long as the session
        if(state == QAbstractSocket::UnconnectedState)
            _releaseSocket(id);
    }
    else
    {
        qWarning() << "Can't find socket on _sockStateChange";
    }
}

// The client closed its end of a tunnelled socket. Older clients also send every intermediate
// state (connecting, connected...): only UnconnectedState means something, the rest is ignored.
void KaZaConnection::_processFrameSocketState(uint16_t socketId, uint16_t state)
{
    if(state != QAbstractSocket::UnconnectedState)
        return;
    QTcpSocket *sock = m_sockets.value(socketId, nullptr);
    if(!sock)
        return;
    // Let pending data be flushed; _sockStateChange releases the socket once it is closed
    sock->disconnectFromHost();
    if(sock->state() == QAbstractSocket::UnconnectedState)
        _releaseSocket(socketId);
}

void KaZaConnection::_releaseSocket(uint16_t socketId)
{
    QTcpSocket *sock = m_sockets.take(socketId);
    if(!sock)
        return;
    sock->disconnect(this);
    sock->abort();
    sock->deleteLater();
}
