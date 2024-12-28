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
#include <QCoreApplication>
#include <QSslSocket>
#include <QSettings>
#include <QList>
#include <QString>
#include <QRegularExpression>
#include <QTextStream>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslCertificate>
#include <QFile>
#include <QTimer>
#include <QDataStream>
#include <QHostInfo>
#include <QDir>
#include <QElapsedTimer>
#include <QDateTime>
#include <QHash>
#include <QXmlStreamReader>
#include <QFileDevice>
#include <termios.h>
#include <unistd.h>
#include "../protocol/kazaprotocol.h"

struct FilterSegment {
    QString text;
    bool isExact;  // true for quoted strings, false for fuzzy
};

QList<FilterSegment> parseFilter(const QString &filter)
{
    QList<FilterSegment> segments;
    QString currentSegment;
    bool inQuotes = false;

    for (int i = 0; i < filter.length(); ++i) {
        QChar c = filter[i];
        if (c == '"') {
            if (!currentSegment.isEmpty()) {
                FilterSegment seg;
                seg.text = currentSegment;
                seg.isExact = inQuotes;
                segments.append(seg);
                currentSegment.clear();
            }
            inQuotes = !inQuotes;
        } else {
            currentSegment += c;
        }
    }

    if (!currentSegment.isEmpty()) {
        FilterSegment seg;
        seg.text = currentSegment;
        seg.isExact = inQuotes;
        segments.append(seg);
    }

    return segments;
}

bool matchesFuzzy(const QString &name, int &pos, const QString &pattern)
{
    QString lowerPattern = pattern.toLower();
    int patternPos = 0;

    while (patternPos < lowerPattern.length() && pos < name.length()) {
        if (name[pos] == lowerPattern[patternPos]) {
            patternPos++;
        }
        pos++;
    }

    return patternPos == lowerPattern.length();
}

bool matchesExact(const QString &name, int &pos, const QString &pattern)
{
    QString lowerPattern = pattern.toLower();
    int foundPos = name.indexOf(lowerPattern, pos, Qt::CaseInsensitive);

    if (foundPos == -1) {
        return false;
    }

    pos = foundPos + lowerPattern.length();
    return true;
}

bool matchesFilter(const QString &name, const QString &filter)
{
    if (filter.isEmpty()) {
        return true;
    }

    QString lowerName = name.toLower();
    QList<FilterSegment> segments = parseFilter(filter);

    int pos = 0;
    for (const FilterSegment &segment : segments) {
        if (segment.isExact) {
            if (!matchesExact(lowerName, pos, segment.text)) {
                return false;
            }
        } else {
            if (!matchesFuzzy(lowerName, pos, segment.text)) {
                return false;
            }
        }
    }

    return true;
}

void printObjects(const QHash<QString, std::pair<QVariant, QString>> &objects, const QString &filterPattern, const QString &specificObject)
{
    QTextStream out(stdout);

    if (!specificObject.isEmpty()) {
        if (objects.contains(specificObject)) {
            const auto &data = objects[specificObject];
            QString line = specificObject.leftJustified(80, ' ');
            line.append(data.first.toString());
            line.append(" ");
            line.append(data.second);
            out << line << Qt::endl;
        }
    } else {
        QStringList keys = objects.keys();
        std::sort(keys.begin(), keys.end());
        for (const QString &name : std::as_const(keys)) {
            if (!filterPattern.isEmpty() && !matchesFilter(name, filterPattern))
                continue;
            const auto &data = objects[name];
            QString line = name.leftJustified(80, ' ');
            line.append(data.first.toString());
            line.append(" ");
            line.append(data.second);
            out << line << Qt::endl;
        }
    }
}

// Read a line from stdin, optionally without echo (passwords)
static QString promptLine(const QString &label, const QString &defaultValue = QString(), bool secret = false)
{
    QTextStream out(stderr);
    QTextStream in(stdin);

    out << label;
    if (!defaultValue.isEmpty())
        out << " [" << defaultValue << "]";
    out << ": " << Qt::flush;

    termios oldt{};
    bool restore = false;
    if (secret && isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &oldt) == 0) {
        termios newt = oldt;
        newt.c_lflag &= ~ECHO;
        restore = tcsetattr(STDIN_FILENO, TCSANOW, &newt) == 0;
    }

    QString value = in.readLine().trimmed();

    if (restore) {
        tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
        out << Qt::endl;
    }
    return value.isEmpty() ? defaultValue : value;
}

static bool writePrivateFile(const QString &path, const QString &content, bool secret)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qDebug() << "Failed to write" << path << ":" << f.errorString();
        return false;
    }
    f.write(content.toUtf8());
    f.close();
    if (secret)
        f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return true;
}

// Interactive login: fetch client certificates from the control port and store them
// in ~/.config/KaZoe/kls.conf and ~/.config/KaZoe/kls/ (same exchange as KaZa-Control-Panel)
int loginMode()
{
    const QString host = promptLine("Server address");
    if (host.isEmpty()) {
        qDebug() << "Server address is required";
        return -1;
    }
    const int controlPort = promptLine("Control port", "43500").toInt();
    const QString adminPassword = promptLine("Admin password (control/password of kazad.conf)", QString(), true);
    const QString username = promptLine("User");
    const QString userPassword = promptLine("User password (encrypts your client key)", QString(), true);

    if (adminPassword.isEmpty() || username.isEmpty() || userPassword.isEmpty()) {
        qDebug() << "Admin password, user and user password are required";
        return -1;
    }
    if (adminPassword.contains(QRegularExpression("\\s")) || username.contains(QRegularExpression("\\s"))
        || userPassword.contains(QRegularExpression("\\s"))) {
        qDebug() << "Spaces are not allowed in passwords and user name";
        return -1;
    }

    QSslSocket socket;
    QSslConfiguration sslConfig = socket.sslConfiguration();
    sslConfig.setPeerVerifyMode(QSslSocket::VerifyNone);
    socket.setSslConfiguration(sslConfig);
    QObject::connect(&socket, QOverload<const QList<QSslError> &>::of(&QSslSocket::sslErrors),
                     [&socket](const QList<QSslError> &) { socket.ignoreSslErrors(); });

    socket.connectToHostEncrypted(host, controlPort);
    if (!socket.waitForEncrypted(5000)) {
        qDebug() << "Connection error:" << socket.errorString();
        return -1;
    }

    socket.write(QString("clientconf? %1 %2 %3\n").arg(adminPassword, username, userPassword).toUtf8());
    socket.flush();

    QByteArray data;
    while (!data.contains("</param>") && !data.contains("ERROR:")) {
        if (!socket.waitForReadyRead(10000)) {
            qDebug() << "No response from server:" << socket.errorString();
            return -1;
        }
        data += socket.readAll();
    }
    socket.disconnectFromHost();

    if (data.contains("ERROR:")) {
        const QString err = QString::fromUtf8(data).trimmed();
        if (err.contains("Authentication failed"))
            qDebug().noquote() << "Server error:" << err << "- the Admin Password is wrong";
        else
            qDebug().noquote() << "Server error:" << err;
        return -1;
    }

    QHash<QString, QString> fields;
    QXmlStreamReader xml(data);
    while (!xml.atEnd()) {
        if (xml.readNext() == QXmlStreamReader::StartElement && xml.name() != u"param") {
            const QString name = xml.name().toString();
            fields[name] = xml.readElementText().trimmed();
        }
    }
    if (xml.hasError()) {
        qDebug().noquote() << "Failed to parse server response:" << xml.errorString();
        return -1;
    }

    for (const char *k : {"sslhost", "sslport", "certificate", "key", "ca"}) {
        if (fields.value(k).isEmpty()) {
            qDebug() << "Server response is missing field" << k;
            return -1;
        }
    }

    // The server never checks the user password: it only encrypts the key (or is ignored if the
    // user already has a certificate). Verify here that it really decrypts the key we received.
    {
        QSslKey testKey(fields["key"].toUtf8(), QSsl::Rsa, QSsl::Pem, QSsl::PrivateKey, userPassword.toUtf8());
        if (testKey.isNull()) {
            qDebug() << "The User Password is wrong: it does not decrypt the client key of user" << username
                     << "(a certificate already exists on the server for this user with another password)";
            return -1;
        }
    }

    QDir dir(QDir::homePath() + "/.config/KaZoe/kls");
    if (!dir.mkpath(".")) {
        qDebug() << "Cannot create" << dir.path();
        return -1;
    }
    QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

    const QString caPath = dir.filePath("ca.cert.pem");
    const QString certPath = dir.filePath("client.cert");
    const QString keyPath = dir.filePath("client.key");
    if (!writePrivateFile(caPath, fields["ca"], false)
        || !writePrivateFile(certPath, fields["certificate"], false)
        || !writePrivateFile(keyPath, fields["key"], true))
        return -1;

    const QString confPath = QDir::homePath() + "/.config/KaZoe/kls.conf";
    {
        QSettings settings(confPath, QSettings::IniFormat);
        settings.setValue("control/host", host);
        settings.setValue("control/port", controlPort);
        settings.setValue("ssl/host", fields["sslhost"]);
        settings.setValue("ssl/port", fields["sslport"].toInt());
        settings.setValue("ssl/cacert", caPath);
        settings.setValue("ssl/client_cert", certPath);
        settings.setValue("ssl/client_key", keyPath);
        settings.setValue("ssl/client_pass", userPassword);
        settings.sync();
    }
    QFile::setPermissions(confPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);

    QTextStream(stdout) << "Login OK for " << username << " on " << fields["sslhost"] << ":" << fields["sslport"]
                        << "\nConfiguration written to " << confPath << " and " << dir.path() << Qt::endl;
    return 0;
}

// Control port mode (simple SSL, text-based protocol)
// Returned by controlPortMode() when the control port cannot be reached (caller may fall back to SSL mode)
static const int ControlUnavailable = -2;

int controlPortMode(const QString &filterPattern, const QString &specificObject, bool verbose, QString *connectError = nullptr)
{
    QSslSocket socket;
    QSettings settings("/etc/kazad.conf", QSettings::IniFormat);

    QString host = settings.value("control/server").toString();
    if(host.isNull()) host = "127.0.0.1";

    uint16_t port = settings.value("control/port").toInt();

    // Configure SSL to ignore certificate errors for self-signed certificates
    QSslConfiguration sslConfig = socket.sslConfiguration();
    sslConfig.setPeerVerifyMode(QSslSocket::VerifyNone);
    socket.setSslConfiguration(sslConfig);

    // Ignore SSL errors to allow self-signed certificates
    QObject::connect(&socket, QOverload<const QList<QSslError> &>::of(&QSslSocket::sslErrors),
                     [&socket](const QList<QSslError> &errors) {
                         socket.ignoreSslErrors();
                     });

    socket.connectToHostEncrypted(host, port);

    if (!socket.waitForConnected(5000)) {
        if (connectError)
            *connectError = "Connection error: " + socket.errorString();
        return ControlUnavailable;
    }

    // Wait for SSL handshake to complete
    if (!socket.waitForEncrypted(5000)) {
        if (connectError)
            *connectError = "SSL handshake error: " + socket.errorString();
        return ControlUnavailable;
    }

    // Send command based on mode
    if (!specificObject.isEmpty()) {
        socket.write(verbose ? "objv? " : "obj? ");
        socket.write(specificObject.toUtf8());
        socket.write("\n");
    } else {
        socket.write(verbose ? "objv?\n" : "obj?\n");
    }

    if (!socket.waitForBytesWritten(3000)) {
        qDebug() << "Send error:" << socket.errorString();
        socket.close();
        return -1;
    }

    // Read response
    QList<QString> lines;
    while (true) {
        if (!socket.waitForReadyRead(3000)) {
            if (socket.error() != QAbstractSocket::SocketTimeoutError) {
                qDebug() << "Read error:" << socket.errorString();
            }
            break;
        }

        while (socket.canReadLine()) {
            QByteArray line = socket.readLine();
            if (line == "\n" ) {
                // End of response
                socket.close();

                // Print results
                QTextStream out(stdout);
                if (!filterPattern.isEmpty()) {
                    for (const QString &l : lines) {
                        QStringList parts = l.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
                        // With -v, rawid is first column and name is second
                        QString objectName = (verbose && parts.size() > 1) ? parts[1] : parts[0];
                        if (matchesFilter(objectName, filterPattern)) {
                            out << l << Qt::endl;
                        }
                    }
                } else {
                    for (const QString &l : lines) {
                        out << l << Qt::endl;
                    }
                }

                return 0;
            }
            lines.append(QString::fromUtf8(line.trimmed()));
        }
    }

    socket.close();
    return -1;
}

// Convert the text given on the command line to the type of the object's current value
static bool parseValue(const QString &text, const QVariant &current, QVariant &result)
{
    const QString t = text.trimmed().toLower();
    const bool isTrue = (t == "true" || t == "1" || t == "on" || t == "yes");
    const bool isFalse = (t == "false" || t == "0" || t == "off" || t == "no");

    if (!current.isValid() || current.isNull()) {
        // Unknown type: guess
        if (isTrue || isFalse) { result = isTrue; return true; }
        bool ok = false;
        const qlonglong i = text.toLongLong(&ok);
        if (ok) { result = i; return true; }
        const double d = text.toDouble(&ok);
        if (ok) { result = d; return true; }
        result = text;
        return true;
    }

    if (current.metaType().id() == QMetaType::Bool) {
        if (!isTrue && !isFalse)
            return false;
        result = isTrue;
        return true;
    }

    result = text;
    return result.convert(current.metaType());
}

// Main SSL port mode (with client certificates and binary protocol)
int sslPortMode(const QString &filterPattern, const QString &specificObject, bool verbose, bool follow, bool doSet = false, const QString &setValue = QString())
{
    QSslSocket socket;

    // Read configuration from kls.conf (written by "kls --login"), falling back to KaZa-Control-Panel.conf
    QString configPath = QDir::homePath() + "/.config/KaZoe/kls.conf";
    if (!QFile::exists(configPath))
        configPath = QDir::homePath() + "/.config/KaZoe/KaZa-Control-Panel.conf";
    QSettings settings(configPath, QSettings::IniFormat);

    if (!settings.contains("ssl/host")) {
        qDebug() << "Error: SSL configuration not found";
        qDebug() << "Please run \"kls --login\" to configure the connection";
        return -1;
    }

    QString host = settings.value("ssl/host").toString();
    int port = settings.value("ssl/port", 1754).toInt();
    QString caCertPath = settings.value("ssl/cacert").toString();
    QString clientCertPath = settings.value("ssl/client_cert").toString();
    QString clientKeyPath = settings.value("ssl/client_key").toString();
    QString clientPass = settings.value("ssl/client_pass").toString();

    // Load CA certificate
    QFile caCertFile(caCertPath);
    if (!caCertFile.open(QIODevice::ReadOnly)) {
        qDebug() << "Failed to open CA certificate:" << caCertPath;
        return -1;
    }
    QList<QSslCertificate> caCerts = QSslCertificate::fromDevice(&caCertFile, QSsl::Pem);
    caCertFile.close();

    if (caCerts.isEmpty()) {
        qDebug() << "No CA certificates found in" << caCertPath;
        return -1;
    }

    // Load client certificate
    QFile clientCertFile(clientCertPath);
    if (!clientCertFile.open(QIODevice::ReadOnly)) {
        qDebug() << "Failed to open client certificate:" << clientCertPath;
        return -1;
    }
    QList<QSslCertificate> clientCerts = QSslCertificate::fromDevice(&clientCertFile, QSsl::Pem);
    clientCertFile.close();

    if (clientCerts.isEmpty()) {
        qDebug() << "No client certificates found in" << clientCertPath;
        return -1;
    }

    // Load client key
    QFile clientKeyFile(clientKeyPath);
    if (!clientKeyFile.open(QIODevice::ReadOnly)) {
        qDebug() << "Failed to open client key:" << clientKeyPath;
        return -1;
    }
    QSslKey privateKey(&clientKeyFile, QSsl::Rsa, QSsl::Pem, QSsl::PrivateKey, clientPass.toUtf8());
    clientKeyFile.close();

    if (privateKey.isNull()) {
        qDebug() << "Failed to load private key (check password)";
        return -1;
    }

    // Configure SSL
    QSslConfiguration sslConfig = socket.sslConfiguration();
    sslConfig.setCaCertificates(caCerts);
    sslConfig.setLocalCertificate(clientCerts.first());
    sslConfig.setPrivateKey(privateKey);
    sslConfig.setPeerVerifyMode(QSslSocket::VerifyNone);
    socket.setSslConfiguration(sslConfig);

    // Create protocol handler
    KaZaProtocol protocol(&socket);

    // State tracking
    bool versionNegotiated = false;
    bool objectsListReceived = false;
    QHash<QString, std::pair<QVariant, QString>> objectsList;
    int exitCode = -1;

    // Follow mode state: index -> name, name -> (last value, unit)
    QHash<quint16, QString> followNames;
    QHash<QString, std::pair<QVariant, QString>> followState;
    QVariant setCurrent, setLast;

    // Connect protocol signals
    QObject::connect(&protocol, &KaZaProtocol::versionIncompatible, [&](QString reason) {
        qDebug().noquote() << "Version incompatible:" << reason;
        socket.disconnectFromHost();
        exitCode = -1;
    });

    // Once the server answers CONNECTED, ask it for the full objects list
    QObject::connect(&protocol, &KaZaProtocol::frameCommand, [&](QString cmd) {
        if (cmd == "CONNECTED")
            protocol.sendCommand("OBJLIST?");
        else if (cmd.startsWith("ERROR"))
            qDebug().noquote() << "Server:" << cmd;
    });

    QObject::connect(&protocol, &KaZaProtocol::frameObjectsList,
                     [&](const QHash<QString, std::pair<QVariant, QString>> &objects) {
        objectsListReceived = true;
        objectsList = objects;

        // Print objects (not when writing a value)
        if (!doSet)
            printObjects(objectsList, filterPattern, specificObject);

        if (doSet) {
            // Write mode: subscribe to the object, send the new value, wait briefly for the echo
            if (!objectsList.contains(specificObject)) {
                qDebug().noquote() << "Object not found:" << specificObject;
                socket.disconnectFromHost();
                exitCode = 1;
                return;
            }
            const QVariant current = objectsList.value(specificObject).first;
            QVariant newValue;
            if (!parseValue(setValue, current, newValue)) {
                qDebug().noquote() << "Invalid value" << setValue << "for" << specificObject
                                   << "(type" << current.typeName() << ")";
                socket.disconnectFromHost();
                exitCode = 1;
                return;
            }
            setCurrent = current;
            setLast = current;
            protocol.sendCommand("OBJ:" + specificObject + ":0");
            protocol.sendObject(0, newValue, false);
            exitCode = 0;
            // The server echoes the change to subscribers; give it a moment, then report
            QTimer::singleShot(1000, [&, newValue]() {
                QTextStream out(stdout);
                out << specificObject << ": " << setCurrent.toString() << " -> " << setLast.toString();
                if (setLast != newValue)
                    out << "  (sent " << newValue.toString() << ", change not confirmed by the server)";
                out << Qt::endl;
                socket.disconnectFromHost();
            });
            return;
        }

        if (!follow) {
            // Disconnect
            socket.disconnectFromHost();
            exitCode = 0;
            return;
        }

        // Follow mode: subscribe to every matching object and keep the connection open
        QStringList keys = objectsList.keys();
        std::sort(keys.begin(), keys.end());
        quint16 index = 0;
        for (const QString &name : std::as_const(keys)) {
            if (!specificObject.isEmpty() ? name != specificObject
                                          : !matchesFilter(name, filterPattern))
                continue;
            followNames[index] = name;
            followState[name] = objectsList.value(name);
            protocol.sendCommand("OBJ:" + name + ":" + QString::number(index));
            index++;
        }
        if (followNames.isEmpty()) {
            socket.disconnectFromHost();
            exitCode = 1;
        }
    });

    // Follow mode: one log line per value change
    QObject::connect(&protocol, &KaZaProtocol::frameOject,
                     [&](quint16 id, QVariant value, bool, qint64) {
        if (doSet) {
            if (id == 0)
                setLast = value;
            return;
        }
        if (!follow || !followNames.contains(id))
            return;
        const QString &name = followNames[id];
        auto &state = followState[name];
        if (state.first == value && state.first.isValid() == value.isValid())
            return; // initial value echo or unchanged
        state.first = value;

        QTextStream out(stdout);
        out << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz") << "  "
            << name.leftJustified(60, ' ') << value.toString();
        if (!state.second.isEmpty())
            out << " " << state.second;
        out << Qt::endl;
    });

    // SSL connection signals
    QObject::connect(&socket, &QSslSocket::encrypted, [&]() {
        // Socket is connected
        QHostInfo info;
        protocol.sendVersion("kls", info.hostName(), 2);
    });

    QObject::connect(&socket, QOverload<const QList<QSslError>&>::of(&QSslSocket::sslErrors),
                     [&](const QList<QSslError> &errors) {
        socket.ignoreSslErrors();
    });

    QObject::connect(&socket, &QSslSocket::disconnected, [&]() {
        if (exitCode == -1 && !socket.errorString().isEmpty())
            qDebug().noquote() << (objectsListReceived ? "Connection lost:" : "Disconnected before objects list:")
                               << socket.errorString();
        QCoreApplication::quit();
    });

    // Setup timeout
    QTimer::singleShot(10000, [&]() {
        if (!objectsListReceived) {
            qDebug() << "Timeout waiting for the objects list";
            socket.disconnectFromHost();
            exitCode = -1;
        }
    });

    // Connect to server
    socket.connectToHostEncrypted(host, port);

    if (!socket.waitForConnected(5000)) {
        qDebug() << "Connection error:" << socket.errorString();
        return -1;
    }

    if (!socket.waitForEncrypted(5000)) {
        qDebug() << "SSL handshake error:" << socket.errorString();
        return -1;
    }

    // Run event loop to process protocol messages
    QCoreApplication::exec();

    return exitCode;
}

int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);

    // Parse arguments
    bool useSslPort = false;
    bool useFilter = false;
    bool verbose = false;
    QString filterPattern;
    QString specificObject;

    bool follow = false;
    bool doSet = false;
    QString setValueText;
    QStringList positional;

    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromUtf8(argv[i]);
        if (arg == "--ssl") {
            useSslPort = true;
        } else if (arg == "-v") {
            verbose = true;
        } else if (arg == "--login") {
            return loginMode();
        } else if (arg == "--set") {
            if (i + 2 >= argc) {
                qDebug() << "Usage: kls --set <object> <value>";
                return 1;
            }
            doSet = true;
            specificObject = QString::fromUtf8(argv[++i]);
            setValueText = QString::fromUtf8(argv[++i]);
        } else if (arg == "-f") {
            follow = true;
        } else {
            positional.append(arg);
        }
    }

    if (!positional.isEmpty()) {
        const QString arg = positional.first();
        if (arg.startsWith("/")) {
            useFilter = true;
            filterPattern = arg.mid(1);
        } else {
            specificObject = arg;
        }
    }

    // Follow mode needs server push, only available on the SSL port
    if (follow || doSet)
        useSslPort = true;

    // Choose mode
    if (useSslPort) {
        return sslPortMode(filterPattern, specificObject, verbose, follow, doSet, setValueText);
    } else {
        QString error;
        int rc = controlPortMode(filterPattern, specificObject, verbose, &error);
        if (rc != ControlUnavailable)
            return rc;
        // Silent fallback: report the control port error only if SSL mode fails too
        int sslRc = sslPortMode(filterPattern, specificObject, verbose, follow, doSet, setValueText);
        if (sslRc != 0)
            qDebug().noquote() << "(control port:" << error << ")";
        return sslRc;
    }
}
