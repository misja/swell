// SPDX-License-Identifier: MIT
// The player and player model as the QML pages see them: presets, inputs,
// sources and shares as lists of maps, which JavaScript reads as arrays of
// objects, and the settings of an input as a map of maps.
// Qt 5.6 does not hand typed lists to JavaScript (spec 007).
#ifndef SWELL_QMLPLAYER_H
#define SWELL_QMLPLAYER_H

#include <QVariantList>
#include <QVariantMap>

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
    // Every input, also a hidden one (spec 012), each: id, name, image, hidden.
    Q_PROPERTY(QVariantList sources READ qmlSources NOTIFY qmlSourcesChanged)
    // Each: value, name.
    Q_PROPERTY(QVariantList bluetoothModes READ qmlBluetoothModes NOTIFY qmlBluetoothModesChanged)
    // The settings of the input sourceSettingsId by key, each: label, value
    // (true or false for one that is on or off, a number for a range),
    // explanation, available, hidden, choices (value, image), and for a range
    // minimum, maximum, step, unit.
    Q_PROPERTY(QVariantMap sourceSettings READ qmlSourceSettings NOTIFY qmlSourceSettingsChanged)

public:
    QmlPlayer(QNetworkAccessManager *nam, const QString &host, int port, QObject *parent);

    // Built once per change, not on every read (Home reads inputs per tile).
    QVariantList qmlPresets() const { return m_qmlPresets; }
    QVariantList qmlInputs() const { return m_qmlInputs; }
    QVariantList qmlShares() const { return m_qmlShares; }
    QVariantList qmlSources() const { return m_qmlSources; }
    QVariantList qmlBluetoothModes() const { return m_qmlBluetoothModes; }
    QVariantMap qmlSourceSettings() const { return m_qmlSourceSettings; }

    // setSourceSetting for a setting that is on or off.
    Q_INVOKABLE void switchSourceSetting(const QString &id, const QString &key, bool on);

signals:
    // moc in Qt 5.6 needs a NOTIFY signal of this class (evidence.md).
    void qmlPresetsChanged();
    void qmlInputsChanged();
    void qmlSharesChanged();
    void qmlSourcesChanged();
    void qmlBluetoothModesChanged();
    void qmlSourceSettingsChanged();

private:
    void updatePresets();
    void updateInputs();
    void updateShares();
    void updateSources();
    void updateBluetoothModes();
    void updateSourceSettings();

    QVariantList m_qmlPresets;
    QVariantList m_qmlInputs;
    QVariantList m_qmlShares;
    QVariantList m_qmlSources;
    QVariantList m_qmlBluetoothModes;
    QVariantMap m_qmlSourceSettings;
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
