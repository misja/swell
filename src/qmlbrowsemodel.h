// SPDX-License-Identifier: MIT
// The browse model as the QML pages see it: letters, the other links of an
// expanded menu and each row's actions as lists of maps, which JavaScript
// reads as arrays of objects (spec 007). Registered as BrowseModel.
#ifndef SWELL_QMLBROWSEMODEL_H
#define SWELL_QMLBROWSEMODEL_H

#include <QVariantList>

#include "browsemodel.h"

namespace Swell {

class QmlBrowseModel : public BluOS::BrowseModel
{
    Q_OBJECT
    // For a letter index: [{ "text": "A", "row": 17 }, ...].
    Q_PROPERTY(QVariantList letters READ qmlLetters NOTIFY qmlLettersChanged)
    // [{ "text", "browseKey" }, ...]
    Q_PROPERTY(QVariantList moreLinks READ qmlMoreLinks NOTIFY qmlMoreLinksChanged)

public:
    // {url, name, image} to add as a preset, for a station whose menu has no
    // preset action but whose key carries preset_url (spec 008 H), or empty.
    enum QmlRoles { PresetRole = ImagePathRole + 1 };

    explicit QmlBrowseModel(QObject *parent = nullptr);
    QHash<int, QByteArray> roleNames() const override;
    // An action that starts playback (add-now, addAll-now, add-shuffle)
    // rather than adding to the queue or changing a favourite.
    Q_INVOKABLE bool startsPlayback(const QString &type) const;
    // The action types that add or remove a favourite (API v1.7 §7.1).
    Q_INVOKABLE bool changesFavourites(const QString &type) const;

    // ActionsRole as [{ "type", "text", "url" }, ...]; other roles as given.
    QVariant data(const QModelIndex &index, int role) const override;

    QVariantList qmlLetters() const;
    QVariantList qmlMoreLinks() const;

private:
    // The context-menu types the pages offer (API v1.7 §7.1, plus the
    // observed add-shuffle and preset); the library passes on all of them.
    static bool offered(const QString &type);
    QVariant preset(const QModelIndex &index) const;

signals:
    // moc in Qt 5.6 needs a NOTIFY signal of this class (evidence.md).
    void qmlLettersChanged();
    void qmlMoreLinksChanged();
};

} // namespace Swell

#endif
