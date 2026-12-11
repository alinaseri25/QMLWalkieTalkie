#pragma once
#include <QObject>
#include <QJsonObject>
#include <QStringList>
#include <QVariant>

class Translator : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString language READ language NOTIFY changed)
    Q_PROPERTY(QStringList languages READ languages CONSTANT)
    Q_PROPERTY(bool rtl READ rtl NOTIFY changed)
public:
    Translator();
    QString language() const { return activeCode; }
    QStringList languages() const { return {"US-En", "IR-Fa", "SA-Ar", "CN-Zh"}; }
    bool rtl() const { return activeCode == "IR-Fa" || activeCode == "SA-Ar"; }
    Q_INVOKABLE bool load(const QString &code);
    Q_INVOKABLE QVariant value(const QString &key) const;
    Q_INVOKABLE QString text(const QString &key, const QVariantList &args = {}, const QString &fallback = {}) const;
signals:
    void changed();
private:
    QString activeCode = "US-En";
    QJsonObject defaults, active;
};
