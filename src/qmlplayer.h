// SPDX-License-Identifier: MIT
// The player and player model as the QML pages see them: presets, inputs
// and shares as lists of maps, which JavaScript reads as arrays of objects.
// Qt 5.6 does not hand typed lists to JavaScript (spec 007).
#ifndef SWELL_QMLPLAYER_H
#define SWELL_QMLPLAYER_H

#include <QVariantList>

#include "client.h"
#include "playermodel.h"

namespace Swell {

class QmlPlayer : public BluOS::Client
{
    Q_OBJECT
    // Each: id (int), name, image (resolved URL), inputId (the capture input
    // it selects, or empty).
    Q_PROPERTY(QVariantList presets READ qmlPresets NOTIFY qmlPresetsChanged)
    // Each: id, text, inputType, image (resolved URL), url (encoded, as given).
    Q_PROPERTY(QVariantList inputs READ qmlInputs NOTIFY qmlInputsChanged)
    // The network shares (spec 011), each: name, userName.
    Q_PROPERTY(QVariantList shares READ qmlShares NOTIFY qmlSharesChanged)

public:
    QmlPlayer(QNetworkAccessManager *nam, const QString &host, int port, QObject *parent);

    // Built once per change, not on every read (Home reads inputs per tile).
    QVariantList qmlPresets() const { return m_qmlPresets; }
    QVariantList qmlInputs() const { return m_qmlInputs; }
    QVariantList qmlShares() const { return m_qmlShares; }

signals:
    // moc in Qt 5.6 needs a NOTIFY signal of this class (evidence.md).
    void qmlPresetsChanged();
    void qmlInputsChanged();
    void qmlSharesChanged();

private:
    void updatePresets();
    void updateInputs();
    void updateShares();

    QVariantList m_qmlPresets;
    QVariantList m_qmlInputs;
    QVariantList m_qmlShares;
};

class QmlPlayerModel : public BluOS::PlayerModel
{
    Q_OBJECT

public:
    using BluOS::PlayerModel::PlayerModel;

protected:
    BluOS::Client *newClient(QNetworkAccessManager *nam, const QString &host, int port,
                             QObject *parent) override;
};

} // namespace Swell

#endif
