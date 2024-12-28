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
#include "kzalarm.h"
#include "kazamanager.h"

KzAlarm::KzAlarm(QObject *parent)
    : QObject{parent}
{
    KaZaManager::registerAlarm(this);
}

bool KzAlarm::enable() const
{
    return m_enable;
}

void KzAlarm::setEnable(bool newEnable)
{
    if (m_enable == newEnable)
        return;
    m_enable = newEnable;
    emit enableChanged();
}

QString KzAlarm::title() const
{
    return m_title;
}

void KzAlarm::setTitle(const QString &newTitle)
{
    if (m_title == newTitle)
        return;
    m_title = newTitle;
    emit titleChanged();
}

QString KzAlarm::message() const
{
    return m_message;
}

void KzAlarm::setMessage(const QString &newMessage)
{
    if (m_message == newMessage)
        return;
    m_message = newMessage;
    emit messageChanged();
}

bool KzAlarm::admin() const
{
    return m_admin;
}

void KzAlarm::setAdmin(bool newAdmin)
{
    if (m_admin == newAdmin)
        return;
    m_admin = newAdmin;
    emit adminChanged();
}

bool KzAlarm::debug() const
{
    return m_debug;
}

void KzAlarm::setDebug(bool newDebug)
{
    if (m_debug == newDebug)
        return;
    m_debug = newDebug;
    emit debugChanged();
}
