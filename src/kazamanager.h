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
#ifndef KAZAMANAGER_H
#define KAZAMANAGER_H

#include <QObject>
#include <QPointer>
#include <QSettings>
#include <QQmlApplicationEngine>
#include <QSslServer>
#include <QSqlDatabase>
#include <QHash>
#include <QJSValue>
#include "kazaservicemanager.h"

// #define DEBUG_KNX
// #define DEBUG_CONNECTION

class KaZaObject;
class KaZaConnection;
class KzAlarm;
class KaZaRemoteConnection;
class KaZaUser;


class KaZaManager : public QObject
{
    Q_OBJECT
    // TLS material of the server, for plugins that open their own TLS port (e.g. a video server): PEM text,
    // read from /var/lib/kazad at each access. Server QML only; the key is encrypted with sslPassKey.
    Q_PROPERTY(QString sslCertificate READ sslCertificate CONSTANT FINAL)
    Q_PROPERTY(QString sslKey READ sslKey CONSTANT FINAL)
    Q_PROPERTY(QString sslCa READ sslCa CONSTANT FINAL)
    Q_PROPERTY(QString sslPassKey READ sslPassKey CONSTANT FINAL)
    QSettings m_settings;
    QQmlApplicationEngine engine;
    QList<KaZaObject*> m_objects;
    QSslServer m_server;
    QList<KaZaConnection*> m_clients;
    QList<KzAlarm*> m_alarms;
    QSslServer m_remotecontrol;
    QList<KaZaRemoteConnection*> m_remoteclients;
    QString m_appFilename;
    bool m_databaseReady {false};
    bool m_initialized {false};
    QSqlDatabase m_database;
    QHash<QString, KaZaUser*> m_users;
    KaZaServiceManager m_services;

    static KaZaManager *m_instance;

public:
    explicit KaZaManager(QObject *parent = nullptr);
    ~KaZaManager() override;

    bool isInitialized() const { return m_initialized; }
    QString sslCertificate() const;
    QString sslKey() const;
    QString sslCa() const;
    QString sslPassKey() const;
    static KaZaManager *getInstance();
    static void registerObject(KaZaObject* obj);
    static void unregisterObject(KaZaObject* obj);
    static void registerAlarm(KzAlarm* obj);
    static const QList<KzAlarm*>& alarms();
    static KaZaObject* getObject(const QString &name);
    static QStringList getObjectKeys();
    static const QList<KaZaObject*>& objects();
    static QVariant setting(QString id);
    static QString appChecksum();
    static QString appFilename();
    static void sendNotify(QString text, QString category = QString());
    static void askPosition(QString param);
    static void sendObjectsList();
    static QPointer<KaZaUser> findUser(const QString &username);

public slots:
    bool runDbQuery(const QString &query);
    // Read-only query (see KaZaServiceManager::runQuery). `callback(result)` is called later with
    // { ok, status, errorCode, columns, rows, truncated }, rows being arrays of values.
    void query(const QString &sql, const QVariantMap &bindings, const QJSValue &callback);
    void notify(QString message, QString category = QString());
    // Credentials constants of the [Passwords] section of kazad.conf (server QML only).
    // "Name = secret" gives only a password; "Name = login:secret" gives both (split at the first ':').
    QString getLogin(const QString &name) const;
    QString getPassword(const QString &name) const;
    void logTemperature(const QVariant &rawid, const QString &name, const QVariant &value);
    void logMeasurement(const QString &domain, const QVariant &rawid, const QString &name, const QVariant &value);

private:
    bool ensureCertificatesExist();
    QString credential(const QString &name) const;

private slots:
    void _pendingConnectionAvailable();
    void _userAuthenticated();
    void _disconnection();
    void _pendingRemoteConnectionAvailable();
    void _remoteDisconnection();

signals:
    void objectAdded();
    void alarmAdded();

};

#endif // KAZAMANAGER_H
