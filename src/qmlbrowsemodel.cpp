// SPDX-License-Identifier: MIT
#include "qmlbrowsemodel.h"

#include <QVariantMap>

namespace Swell {

QmlBrowseModel::QmlBrowseModel(QObject *parent) : BluOS::BrowseModel(parent)
{
    connect(this, &BluOS::BrowseModel::lettersChanged, this, &QmlBrowseModel::qmlLettersChanged);
    connect(this, &BluOS::BrowseModel::readyChanged, this, &QmlBrowseModel::qmlMoreLinksChanged);
}

QVariant QmlBrowseModel::data(const QModelIndex &index, int role) const
{
    if (role == PresetRole)
        return preset(index);
    // The base also reads rows in view; keep its results, convert only the type.
    const QVariant value = BluOS::BrowseModel::data(index, role);
    if (role != ActionsRole || value.userType() != qMetaTypeId<QList<BluOS::BrowseAction>>())
        return value;
    QVariantList list;
    for (const BluOS::BrowseAction &a : value.value<QList<BluOS::BrowseAction>>()) {
        if (!offered(a.type))
            continue;
        QVariantMap m;
        m.insert(QStringLiteral("type"), a.type);
        m.insert(QStringLiteral("text"), a.text);
        m.insert(QStringLiteral("url"), a.actionUrl);
        list.append(m);
    }
    return list;
}

QHash<int, QByteArray> QmlBrowseModel::roleNames() const
{
    QHash<int, QByteArray> names = BluOS::BrowseModel::roleNames();
    names.insert(PresetRole, "preset");
    return names;
}

QVariant QmlBrowseModel::preset(const QModelIndex &index) const
{
    if (!BluOS::BrowseModel::data(index, LoadedRole).toBool())
        return QVariant();
    const auto actions = BluOS::BrowseModel::data(index, ActionsRole).value<QList<BluOS::BrowseAction>>();
    for (const BluOS::BrowseAction &a : actions) {
        if (a.type == QLatin1String("preset"))
            return QVariant();   // the player's own action is offered
    }
    const QString url = presetUrlOf(BluOS::BrowseModel::data(index, ContextMenuKeyRole).toString());
    if (url.isEmpty())
        return QVariant();
    return QVariantMap { { QStringLiteral("url"), url },
                         { QStringLiteral("name"), BluOS::BrowseModel::data(index, TextRole) },
                         { QStringLiteral("image"), BluOS::BrowseModel::data(index, ImagePathRole) } };
}

bool QmlBrowseModel::offered(const QString &type)
{
    static const QStringList types = {
        QStringLiteral("add-now"), QStringLiteral("add-next"), QStringLiteral("add-last"),
        QStringLiteral("addAll-now"), QStringLiteral("addAll-next"), QStringLiteral("addAll-last"),
        QStringLiteral("add-shuffle"), QStringLiteral("favourite-add"), QStringLiteral("favourite-delete"),
        // Not in the API's list; the NAD sends it on stations (spec 008).
        QStringLiteral("preset"),
        // A BluOS playlist's (measured, spec 010).
        QStringLiteral("delete"),
    };
    return types.contains(type);
}

bool QmlBrowseModel::startsPlayback(const QString &type) const
{
    return type == QLatin1String("add-now") || type == QLatin1String("addAll-now")
            || type == QLatin1String("add-shuffle");
}

bool QmlBrowseModel::changesFavourites(const QString &type) const
{
    return type == QLatin1String("favourite-add") || type == QLatin1String("favourite-delete");
}

QVariantList QmlBrowseModel::qmlLetters() const
{
    QVariantList list;
    for (const Letter &l : letters()) {
        QVariantMap m;
        m.insert(QStringLiteral("text"), l.text);
        m.insert(QStringLiteral("row"), l.row);
        list.append(m);
    }
    return list;
}

QVariantList QmlBrowseModel::qmlMoreLinks() const
{
    QVariantList list;
    for (const BluOS::BrowseItem &item : moreLinks()) {
        QVariantMap m;
        m.insert(QStringLiteral("text"), item.text);
        m.insert(QStringLiteral("browseKey"), item.browseKey);
        list.append(m);
    }
    return list;
}

} // namespace Swell
