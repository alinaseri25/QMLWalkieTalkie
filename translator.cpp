#include "translator.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSettings>

namespace {
const QRegularExpression placeholder(QStringLiteral("\\{(\\d+)\\}"));

QJsonObject readLocale(const QString &code)
{
    QFile file(":/lang/" + code + ".lang");
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

QStringList placeholders(const QString &text)
{
    QStringList result;
    auto matches = placeholder.globalMatch(text);
    while (matches.hasNext()) result.append(matches.next().captured(1));
    result.sort();
    return result;
}

bool matchesSchema(const QJsonValue &base, const QJsonValue &candidate)
{
    if (base.type() != candidate.type()) return false;
    if (base.isObject()) {
        const auto ref = base.toObject(), obj = candidate.toObject();
        if (ref.keys() != obj.keys()) return false;
        for (auto it = ref.begin(); it != ref.end(); ++it)
            if (!matchesSchema(it.value(), obj.value(it.key()))) return false;
        return true;
    }
    if (base.isArray()) {
        const auto ref = base.toArray(), array = candidate.toArray();
        if (ref.size() != array.size()) return false;
        for (qsizetype index = 0; index < ref.size(); ++index)
            if (!matchesSchema(ref.at(index), array.at(index))) return false;
        return true;
    }
    return base.isString() && !candidate.toString().isEmpty()
        && placeholders(base.toString()) == placeholders(candidate.toString());
}

QJsonValue lookup(QJsonValue node, const QString &key)
{
    for (const auto &part : key.split('.')) node = node.toObject().value(part);
    return node;
}
}

Translator::Translator() : defaults(readLocale(activeCode)), active(defaults)
{
    if (defaults.isEmpty()) qFatal("Bundled default language is missing or invalid");
    const auto saved = QSettings("Verya", "QMLWalkieTalkie").value("ui/language").toString();
    if (!saved.isEmpty()) load(saved);
}

bool Translator::load(const QString &code)
{
    if (!languages().contains(code)) return false;
    const auto candidate = code == "US-En" ? defaults : readLocale(code);
    if (!matchesSchema(defaults, candidate)) return false;
    active = candidate;
    activeCode = code;
    QSettings("Verya", "QMLWalkieTalkie").setValue("ui/language", code);
    emit changed();
    return true;
}

QVariant Translator::value(const QString &key) const
{
    auto result = lookup(active, key);
    if (result.isUndefined()) result = lookup(defaults, key);
    return result.toVariant();
}

QString Translator::text(const QString &key, const QVariantList &args, const QString &fallback) const
{
    auto node = lookup(active, key);
    if (!node.isString()) node = lookup(defaults, key);
    const auto pattern = node.toString(fallback);
    QString result;
    qsizetype end = 0;
    auto matches = placeholder.globalMatch(pattern);
    while (matches.hasNext()) {
        const auto match = matches.next();
        const auto index = match.captured(1).toUInt();
        result += pattern.mid(end, match.capturedStart() - end);
        result += index < args.size() ? args.at(index).toString() : match.captured();
        end = match.capturedEnd();
    }
    return result + pattern.mid(end);
}
