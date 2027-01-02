// SPDX-License-Identifier: MIT
// The player and player model as the QML pages see them: presets, inputs,
// sources and shares as lists of maps, which JavaScript reads as arrays of
// objects, and the settings of an input, the sound or the player as a map of maps.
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
    // explanation, pattern and patternError (for a text), available, hidden,
    // choices (value, name, image), and for a range minimum, maximum, step,
    // unit. One with two ends has lowest, highest and minimumDistance too, and
    // is left out when they make no range.
    Q_PROPERTY(QVariantMap sourceSettings READ qmlSourceSettings NOTIFY qmlSourceSettingsChanged)
    // The settings of the sound (spec 013), in the same form.
    Q_PROPERTY(QVariantMap audioSettings READ qmlAudioSettings NOTIFY qmlAudioSettingsChanged)
    // Those of the player itself (spec 014), in the same form.
    Q_PROPERTY(QVariantMap playerSettings READ qmlPlayerSettings NOTIFY qmlPlayerSettingsChanged)
    // Those of its music library (spec 015), in the same form.
    Q_PROPERTY(QVariantMap librarySettings READ qmlLibrarySettings
               NOTIFY qmlLibrarySettingsChanged)

public:
    QmlPlayer(QNetworkAccessManager *nam, const QString &host, int port, QObject *parent);

    // Built once per change, not on every read (Home reads inputs per tile).
    QVariantList qmlPresets() const { return m_qmlPresets; }
    QVariantList qmlInputs() const { return m_qmlInputs; }
    QVariantList qmlShares() const { return m_qmlShares; }
    QVariantList qmlSources() const { return m_qmlSources; }
    QVariantList qmlBluetoothModes() const { return m_qmlBluetoothModes; }
    QVariantMap qmlSourceSettings() const { return m_qmlSourceSettings; }
    QVariantMap qmlAudioSettings() const { return m_qmlAudioSettings; }
    QVariantMap qmlPlayerSettings() const { return m_qmlPlayerSettings; }
    QVariantMap qmlLibrarySettings() const { return m_qmlLibrarySettings; }

    // setSourceSetting for a setting that is on or off.
    Q_INVOKABLE void switchSourceSetting(const QString &id, const QString &key, bool on);
    // setAudioSetting for one that is on or off, for one with two ends, and for
    // a button.
    Q_INVOKABLE void switchAudioSetting(const QString &key, bool on);
    Q_INVOKABLE void setAudioRange(const QString &key, int lowest, int highest);
    Q_INVOKABLE void pressAudioButton(const QString &key);
    // setPlayerSetting for one that is on or off.
    Q_INVOKABLE void switchPlayerSetting(const QString &key, bool on);
    // setLibrarySetting for one that is on or off.
    Q_INVOKABLE void switchLibrarySetting(const QString &key, bool on);

signals:
    // moc in Qt 5.6 needs a NOTIFY signal of this class (evidence.md).
    void qmlPresetsChanged();
    void qmlInputsChanged();
    void qmlSharesChanged();
    void qmlSourcesChanged();
    void qmlBluetoothModesChanged();
    void qmlSourceSettingsChanged();
    void qmlAudioSettingsChanged();
    void qmlPlayerSettingsChanged();
    void qmlLibrarySettingsChanged();

private:
    void updatePresets();
    void updateInputs();
    void updateShares();
    void updateSources();
    void updateBluetoothModes();
    void updateSourceSettings();
    void updateAudioSettings();
    void updatePlayerSettings();
    void updateLibrarySettings();
    QVariantMap settingsMap(const QList<BluOS::Setting> &settings) const;

    QVariantList m_qmlPresets;
    QVariantList m_qmlInputs;
    QVariantList m_qmlShares;
    QVariantList m_qmlSources;
    QVariantList m_qmlBluetoothModes;
    QVariantMap m_qmlSourceSettings;
    QVariantMap m_qmlAudioSettings;
    QVariantMap m_qmlPlayerSettings;
    QVariantMap m_qmlLibrarySettings;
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
