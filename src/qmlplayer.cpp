// SPDX-License-Identifier: MIT
#include "qmlplayer.h"

#include <QVariantMap>

namespace Swell {

QmlPlayer::QmlPlayer(QNetworkAccessManager *nam, const QString &host, int port, QObject *parent)
    : BluOS::Client(nam, host, port, parent)
{
    connect(this, &BluOS::Client::presetsChanged, this, &QmlPlayer::updatePresets);
    connect(this, &BluOS::Client::inputsChanged, this, &QmlPlayer::updateInputs);
    connect(this, &BluOS::Client::sharesChanged, this, &QmlPlayer::updateShares);
    connect(this, &BluOS::Client::sourcesChanged, this, &QmlPlayer::updateSources);
    connect(this, &BluOS::Client::bluetoothModesChanged, this, &QmlPlayer::updateBluetoothModes);
    connect(this, &BluOS::Client::sourceSettingsChanged, this, &QmlPlayer::updateSourceSettings);
    connect(this, &BluOS::Client::audioSettingsChanged, this, &QmlPlayer::updateAudioSettings);
    connect(this, &BluOS::Client::playerSettingsChanged, this, &QmlPlayer::updatePlayerSettings);
    connect(this, &BluOS::Client::librarySettingsChanged, this, &QmlPlayer::updateLibrarySettings);
}

void QmlPlayer::updatePresets()
{
    QVariantList list;
    for (const BluOS::Preset &p : presets()) {
        QVariantMap item;
        item.insert(QStringLiteral("id"), p.id);
        item.insert(QStringLiteral("name"), p.name);
        item.insert(QStringLiteral("image"), resolveImage(p.image));
        // A preset that selects an input; Home shows that input's own icon.
        item.insert(QStringLiteral("inputId"), p.inputId());
        list.append(item);
    }
    m_qmlPresets = list;
    emit qmlPresetsChanged();
}

void QmlPlayer::updateInputs()
{
    QVariantList list;
    for (const BluOS::Input &in : inputs()) {
        QVariantMap item;
        item.insert(QStringLiteral("id"), in.id);
        item.insert(QStringLiteral("text"), in.text);
        item.insert(QStringLiteral("inputType"), in.inputType);
        item.insert(QStringLiteral("image"), resolveImage(in.image));
        item.insert(QStringLiteral("url"), in.url);
        list.append(item);
    }
    m_qmlInputs = list;
    emit qmlInputsChanged();
}

void QmlPlayer::updateShares()
{
    QVariantList list;
    for (const BluOS::Share &s : shares()) {
        QVariantMap item;
        item.insert(QStringLiteral("name"), s.name);
        item.insert(QStringLiteral("userName"), s.userName);
        list.append(item);
    }
    m_qmlShares = list;
    emit qmlSharesChanged();
}

void QmlPlayer::updateSources()
{
    QVariantList list;
    for (const BluOS::Source &s : sources()) {
        QVariantMap item;
        item.insert(QStringLiteral("id"), s.id);
        item.insert(QStringLiteral("name"), s.name);
        item.insert(QStringLiteral("image"), resolveImage(s.image));
        item.insert(QStringLiteral("hidden"), s.hidden);
        list.append(item);
    }
    m_qmlSources = list;
    emit qmlSourcesChanged();
}

void QmlPlayer::updateBluetoothModes()
{
    QVariantList list;
    for (const BluOS::BluetoothMode &m : bluetoothModes()) {
        QVariantMap item;
        item.insert(QStringLiteral("value"), m.value);
        item.insert(QStringLiteral("name"), m.name);
        list.append(item);
    }
    m_qmlBluetoothModes = list;
    emit qmlBluetoothModesChanged();
}

QVariantMap QmlPlayer::settingsMap(const QList<BluOS::Setting> &settings) const
{
    QVariantMap map;
    for (const BluOS::Setting &s : settings) {
        QVariantList choices;
        for (const BluOS::SettingChoice &c : s.choices) {
            QVariantMap choice;
            choice.insert(QStringLiteral("value"), c.value);
            choice.insert(QStringLiteral("name"), c.name);
            choice.insert(QStringLiteral("image"), resolveImage(c.image));
            choices.append(choice);
        }
        QVariantMap item;
        item.insert(QStringLiteral("label"), s.label);
        if (s.type == QLatin1String("dual-range")) {
            const QStringList ends = s.value.split(QLatin1Char(','));
            bool low = false;
            bool high = false;
            const int lowest = ends.value(0).toInt(&low);
            const int highest = ends.value(1).toInt(&high);
            if (!s.ranged || ends.size() != 2 || !low || !high || lowest >= highest)
                continue;
            item.insert(QStringLiteral("lowest"), lowest);
            item.insert(QStringLiteral("highest"), highest);
            item.insert(QStringLiteral("minimumDistance"), s.minimumDistance);
        } else if (s.type == QLatin1String("boolean")) {
            item.insert(QStringLiteral("value"), s.value == QLatin1String("ON"));
        } else if (s.ranged) {
            item.insert(QStringLiteral("value"), s.value.toInt());
        } else {
            item.insert(QStringLiteral("value"), s.value);
        }
        item.insert(QStringLiteral("explanation"), s.explanation);
        item.insert(QStringLiteral("pattern"), s.pattern);
        item.insert(QStringLiteral("patternError"), s.patternError);
        item.insert(QStringLiteral("available"), s.available);
        item.insert(QStringLiteral("hidden"), !s.available && s.hideUnavailable);
        item.insert(QStringLiteral("choices"), choices);
        if (s.ranged) {
            item.insert(QStringLiteral("minimum"), s.minimum);
            item.insert(QStringLiteral("maximum"), s.maximum);
            item.insert(QStringLiteral("step"), s.step);
            item.insert(QStringLiteral("unit"), s.unit);
        }
        map.insert(s.key, item);
    }
    return map;
}

void QmlPlayer::updateSourceSettings()
{
    m_qmlSourceSettings = settingsMap(sourceSettings());
    emit qmlSourceSettingsChanged();
}

// A choice shows at once: a value under way goes before the player's.
static QList<BluOS::Setting> withPending(QList<BluOS::Setting> settings,
                                         const QHash<QString, QString> &pending)
{
    for (BluOS::Setting &s : settings)
        s.value = pending.value(s.key, s.value);
    return settings;
}

void QmlPlayer::updateAudioSettings()
{
    m_qmlAudioSettings = settingsMap(withPending(audioSettings(), audioPending()));
    emit qmlAudioSettingsChanged();
}

void QmlPlayer::updatePlayerSettings()
{
    m_qmlPlayerSettings = settingsMap(withPending(playerSettings(), playerPending()));
    emit qmlPlayerSettingsChanged();
}

void QmlPlayer::updateLibrarySettings()
{
    m_qmlLibrarySettings = settingsMap(withPending(librarySettings(), libraryPending()));
    emit qmlLibrarySettingsChanged();
}

void QmlPlayer::switchSourceSetting(const QString &id, const QString &key, bool on)
{
    setSourceSetting(id, key, on ? QStringLiteral("ON") : QStringLiteral("OFF"));
}

void QmlPlayer::switchAudioSetting(const QString &key, bool on)
{
    setAudioSetting(key, on ? QStringLiteral("ON") : QStringLiteral("OFF"));
}

void QmlPlayer::switchPlayerSetting(const QString &key, bool on)
{
    setPlayerSetting(key, on ? QStringLiteral("ON") : QStringLiteral("OFF"));
}

void QmlPlayer::switchLibrarySetting(const QString &key, bool on)
{
    setLibrarySetting(key, on ? QStringLiteral("ON") : QStringLiteral("OFF"));
}

void QmlPlayer::setAudioRange(const QString &key, int lowest, int highest)
{
    setAudioSetting(key, QStringLiteral("%1,%2").arg(lowest).arg(highest));
}

void QmlPlayer::pressAudioButton(const QString &key)
{
    setAudioSetting(key, QStringLiteral("1"));
}

BluOS::Client *QmlPlayerModel::newClient(QNetworkAccessManager *nam, const QString &host, int port,
                                         QObject *parent)
{
    return new QmlPlayer(nam, host, port, parent);
}

} // namespace Swell
