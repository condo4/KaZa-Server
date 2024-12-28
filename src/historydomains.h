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
#ifndef HISTORYDOMAINS_H
#define HISTORYDOMAINS_H

#include <QSet>
#include <QString>

// Whitelist of history table families: <domain>_raw / <domain>_hourly / <domain>_daily
// must exist with the schema defined in sql/temperature.sql (or sql/tanklevel.sql, ...).
// Domain names end up interpolated into SQL table identifiers on both the read side
// (KaZaConnection::_processFrameHistory) and the write side (KaZaManager::logMeasurement),
// so only whitelisted values are ever accepted.
inline const QSet<QString> &kaZaHistoryDomains()
{
    static const QSet<QString> domains = {
        QStringLiteral("temperature"),
        QStringLiteral("tanklevel"),
    };
    return domains;
}

#endif // HISTORYDOMAINS_H
