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
// kazactl: send one command to the kazad control port and print the answer.
//
//   kazactl "notify #Piscine Pompe arrêtée"
//   kazactl notify /alice Porte ouverte        (arguments are joined with spaces)
//   kazactl "obj? meas.power.*"
//
// Host / port come from /etc/kazad.conf (control/server, default 127.0.0.1, and control/port).
// Exit status: 0 ok, 1 connection/transport error, 2 the server answered "ERROR...".
#include <QCoreApplication>
#include <QSslSocket>
#include <QSslConfiguration>
#include <QSettings>
#include <QTextStream>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);
    QTextStream err(stderr);

    const QStringList args = app.arguments().mid(1);
    if (args.isEmpty() || args.first() == "-h" || args.first() == "--help") {
        err << "Usage: kazactl <command> [arguments...]\n"
               "  kazactl \"notify #Piscine Pompe arretee\"   notification on category (channel) Piscine\n"
               "  kazactl notify /alice Porte ouverte          notification for user alice\n"
               "  kazactl \"obj? sensor.*\"                    any control port command\n";
        return args.isEmpty() ? 1 : 0;
    }
    const QString command = args.join(' ').trimmed();
    if (command.contains('\n') || command.contains('\r')) {
        err << "kazactl: the command must be a single line\n";
        return 1;
    }

    QSettings settings("/etc/kazad.conf", QSettings::IniFormat);
    if (!settings.value("control/enable", true).toBool()) {
        err << "kazactl: the control port is disabled in /etc/kazad.conf\n";
        return 1;
    }
    QString host = settings.value("control/server").toString();
    if (host.isEmpty()) host = "127.0.0.1";
    const quint16 port = settings.value("control/port", 43500).toInt();

    QSslSocket socket;
    QSslConfiguration sslConfig = socket.sslConfiguration();
    sslConfig.setPeerVerifyMode(QSslSocket::VerifyNone);   // self-signed server certificate
    socket.setSslConfiguration(sslConfig);
    QObject::connect(&socket, QOverload<const QList<QSslError> &>::of(&QSslSocket::sslErrors),
                     [&socket](const QList<QSslError> &) { socket.ignoreSslErrors(); });

    socket.connectToHostEncrypted(host, port);
    if (!socket.waitForConnected(5000)) {
        err << "kazactl: connection to " << host << ":" << port << " failed: " << socket.errorString() << "\n";
        return 1;
    }
    if (!socket.waitForEncrypted(5000)) {
        err << "kazactl: SSL handshake failed: " << socket.errorString() << "\n";
        return 1;
    }

    socket.write(command.toUtf8() + "\n");
    if (!socket.waitForBytesWritten(3000)) {
        err << "kazactl: send failed: " << socket.errorString() << "\n";
        return 1;
    }

    // Commands with a result end it with an empty line; others (notify...) answer nothing, so stop
    // after a short silence.
    int status = 0;
    bool done = false;
    while (!done && socket.waitForReadyRead(1000)) {
        while (socket.canReadLine()) {
            const QString line = QString::fromUtf8(socket.readLine()).trimmed();
            if (line.isEmpty()) { done = true; break; }
            out << line << "\n";
            if (line.startsWith("ERROR")) status = 2;
        }
    }
    out.flush();
    socket.disconnectFromHost();
    if (socket.state() != QAbstractSocket::UnconnectedState)
        socket.waitForDisconnected(1000);
    return status;
}
