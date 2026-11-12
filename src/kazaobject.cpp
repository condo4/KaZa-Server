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
