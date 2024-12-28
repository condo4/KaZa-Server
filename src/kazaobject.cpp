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
#include "kazaobject.h"
#include <QVariant>

KaZaObject::KaZaObject(QObject *parent)
    : QObject{parent}
{
    _trackLastChange();
}


KaZaObject::KaZaObject(const QString &name, QObject *parent)
    : QObject{parent}
    , m_name(name)
{
    _trackLastChange();
    kaZaRegisterObject(this);
}

// Subclasses (e.g. KnxObject) keep their own value and never call KaZaObject::setValue(),
// but they all emit valueChanged(): track the timestamp there. This connection is made
// first, so it runs before any slot connected later (e.g. the connection's sender).
void KaZaObject::_trackLastChange()
{
    QObject::connect(this, &KaZaObject::valueChanged, this, [this]() {
        m_lastChange = QDateTime::currentDateTime();
    });
}

KaZaObject::~KaZaObject()
{
    // Never leave a dangling pointer in the manager's list
    kaZaUnregisterObject(this);
}

QString KaZaObject::name() const {
    return m_name;
}

void KaZaObject::setName(const QString &newName) {
    if(m_name != newName) {
        m_name = newName;
        emit nameChanged();
    }
    kaZaRegisterObject(this);
}

QString KaZaObject::unit() const {
    return m_unit;
}

void KaZaObject::setUnit(const QString &newUnit) {
    if(m_unit != newUnit) {
        m_unit = newUnit;
        emit unitChanged();
    }
}

QVariant KaZaObject::rawid() const
{
    // By default, no data
    return QVariant();
}

QDateTime KaZaObject::lastChange() const
{
    return m_lastChange;
}

QVariant KaZaObject::value() const
{
    return m_value;
}

void KaZaObject::setValue(QVariant newValue)
{
    if(m_value != newValue)
    {
        m_value = newValue;
        emit valueChanged();
    }
}

void KaZaObject::changeValue(QVariant newValue, bool confirm)
{
    KaZaObject::setValue(newValue);
}
