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
#include "kzobject.h"
#include "kazaobject.h"
#include "kazamanager.h"

KzObject::KzObject(QObject *parent)
    : QObject{parent}
{
    QObject::connect(KaZaManager::getInstance(), &KaZaManager::objectAdded, this, &KzObject::connectObject);
}

QString KzObject::object() const
{
    if(!m_kazaobj) return QString();
    return m_kazaobj->name();
}

void KzObject::setObject(const QString &newObject)
{
    if (m_object == newObject)
        return;
    m_object = newObject;
    connectObject();
}

QVariant KzObject::value() const
{
    if(!m_kazaobj) return QVariant();
    return m_kazaobj->value();
}

QString KzObject::unit() const
{
    if(!m_kazaobj) return QString();
    return m_kazaobj->unit();
}


void KzObject::set(const QVariant &newValue, bool confirm) {
    emit changeRequested(newValue, confirm);
}

void KzObject::refresh()
{
    if(!m_kazaobj) return;
    return m_kazaobj->changeValue(QVariant());
}

void KzObject::connectObject()
{
    if(!m_kazaobj)
    {
        m_kazaobj = KaZaManager::getObject(m_object);
        if(m_kazaobj)
        {
            QObject::connect(m_kazaobj, &KaZaObject::unitChanged, this, &KzObject::unitChanged);
            QObject::connect(m_kazaobj, &KaZaObject::valueChanged, this, &KzObject::valueChanged);
            QObject::connect(this, &KzObject::changeRequested, m_kazaobj, &KaZaObject::changeValue);
            emit valueChanged();
            QObject::disconnect(KaZaManager::getInstance(), &KaZaManager::objectAdded, this, &KzObject::connectObject);
        }
    }
}

QVariant KzObject::rawid() const
{
    if(!m_kazaobj) return QString();
    return m_kazaobj->rawid();
}
