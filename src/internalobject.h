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
#ifndef INTERNALOBJECT_H
#define INTERNALOBJECT_H

#include <QObject>
#include "kazaobject.h"

class InternalObject : public KaZaObject
{
    Q_OBJECT
    Q_PROPERTY(QVariant initialValue READ initialValue WRITE setInitialValue NOTIFY initialValueChanged)

public:
    explicit InternalObject(QObject *parent = nullptr);

    QVariant initialValue() const;
    void setInitialValue(const QVariant &newInitialValue);

signals:
    void initialValueChanged();

private slots:
    void _initialize();
    void _save();

private:
    bool m_initialized {false};
    QVariant m_initialValue;
};

#endif // INTERNALOBJECT_H
