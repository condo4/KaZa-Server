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
#ifndef KZOBJECT_H
#define KZOBJECT_H

#include <QObject>
#include <QVariant>

class KaZaObject;

class KzObject : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString object READ object WRITE setObject NOTIFY objectChanged FINAL)
    Q_PROPERTY(QVariant value READ value NOTIFY valueChanged)
    Q_PROPERTY(QString unit READ unit NOTIFY unitChanged)

public:
    explicit KzObject(QObject *parent = nullptr);

    QString object() const;
    QVariant value() const;
    QString unit() const;

public slots:
    void setObject(const QString &newObject);
    void set(const QVariant &newValue, bool confirm=false);
    void refresh();
    void connectObject();
    QVariant rawid() const;

signals:
    void objectChanged();
    void valueChanged();
    void unitChanged();
    void changeRequested(QVariant newData, bool confirm);

private:
    QString m_object;
    QString m_unit;
    QVariant m_value;
    KaZaObject *m_kazaobj {nullptr};
};

#endif // KZOBJECT_H
