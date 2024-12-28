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
#ifndef KAZAOBJECT_H
#define KAZAOBJECT_H

#include <QObject>
#include <QVariant>
#include <QDateTime>

class KaZaObject : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariant value READ value WRITE setValue NOTIFY valueChanged)
    Q_PROPERTY(QDateTime lastChange READ lastChange NOTIFY valueChanged FINAL)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged FINAL)
    Q_PROPERTY(QString unit READ unit WRITE setUnit NOTIFY unitChanged FINAL)

public:
    explicit KaZaObject(QObject *parent = nullptr);
    explicit KaZaObject(const QString &name, QObject *parent = nullptr);
    ~KaZaObject() override;

    virtual QVariant value() const;
    virtual void setValue(QVariant);
    virtual void changeValue(QVariant, bool confirm = false);

    QDateTime lastChange() const;

    QString name() const;
    void setName(const QString &newName);

    QString unit() const;
    void setUnit(const QString &newName);

    virtual QVariant rawid() const;

signals:
    void valueChanged();
    void nameChanged();
    void unitChanged();

private:
    void _trackLastChange();

    QVariant m_value;
    QString m_name;
    QString m_unit;
    QDateTime m_lastChange;
};

extern void kaZaRegisterObject(KaZaObject *obj);
extern void kaZaUnregisterObject(KaZaObject *obj);

#endif // KAZAOBJECT_H
