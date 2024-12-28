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
#include "internalobject.h"
#include <QSettings>

InternalObject::InternalObject(QObject *parent)
    : KaZaObject{parent}
{
    QObject::connect(this, &KaZaObject::nameChanged, this, &InternalObject::_initialize);
    QObject::connect(this, &InternalObject::initialValueChanged, this, &InternalObject::_initialize);
    QObject::connect(this, &KaZaObject::valueChanged, this, &InternalObject::_save);
}

void InternalObject::_initialize()
{
    if(!m_initialized && m_initialValue.isValid() && name().size() > 1)
    {
        QSettings settings;
        QVariant previous = settings.value(name());
        if(previous.isValid())
        {
            bool ok = false;
            if(previous.metaType().id() == QMetaType::QString)
            {
                int t = previous.toString().toInt(&ok);
                if(ok)
                {
                    setValue(t);
                }
            }
            if(!ok)
            {
                setValue(previous);
            }
            m_initialized = true;
            return;
        }
        if(m_initialValue.isValid())
        {
            setValue(m_initialValue);
            m_initialized = true;
            return;
        }
    }
}

void InternalObject::_save()
{
    if(m_initialized)
    {
        QSettings settings;
        settings.setValue(name(), value());
    }
}

QVariant InternalObject::initialValue() const
{
    return m_initialValue;
}

void InternalObject::setInitialValue(const QVariant &newInitialValue)
{
    if (m_initialValue == newInitialValue)
        return;
    m_initialValue = newInitialValue;
    emit initialValueChanged();
}
