// SPDX-License-Identifier: MIT
// One BluOS player over the control API (BluOS Custom Integration API v1.7):
// a /Status long poll, /SyncStatus refreshed when its syncStat changes, and
// transport and volume commands.
#ifndef BLUOS_CLIENT_H
#define BLUOS_CLIENT_H

#include <functional>

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

#include "xml.h"
#include "queuemodel.h"

class QNetworkAccessManager;
class QNetworkReply;

namespace BluOS {

class Client : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString host READ host CONSTANT)
    Q_PROPERTY(int port READ port CONSTANT)
    Q_PROPERTY(Availability availability READ availability NOTIFY availabilityChanged)
    Q_PROPERTY(bool online READ online NOTIFY availabilityChanged)
    Q_PROPERTY(QString name READ name NOTIFY syncStatusChanged)
    Q_PROPERTY(QString modelName READ modelName NOTIFY syncStatusChanged)
    Q_PROPERTY(int volume READ volume NOTIFY syncStatusChanged)
    Q_PROPERTY(bool muted READ muted NOTIFY syncStatusChanged)
    Q_PROPERTY(bool fixedVolume READ fixedVolume NOTIFY syncStatusChanged)
    Q_PROPERTY(QString state READ state NOTIFY statusChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY statusChanged)
    // state "pause" (section 2.1): /Play resumes; not in stop.
    Q_PROPERTY(bool paused READ paused NOTIFY statusChanged)
    Q_PROPERTY(bool hasContent READ hasContent NOTIFY statusChanged)
    Q_PROPERTY(QString title1 READ title1 NOTIFY statusChanged)
    Q_PROPERTY(QString title2 READ title2 NOTIFY statusChanged)
    Q_PROPERTY(QString title3 READ title3 NOTIFY statusChanged)
    Q_PROPERTY(QUrl artworkUrl READ artworkUrl NOTIFY statusChanged)
    Q_PROPERTY(bool canSkip READ canSkip NOTIFY statusChanged)
    Q_PROPERTY(bool canBack READ canBack NOTIFY statusChanged)
    Q_PROPERTY(int duration READ duration NOTIFY statusChanged)
    // The current track can be moved within: canSeek and a length (API v1.7
    // §4.1 requires totlen; a live stream reports neither, measured).
    Q_PROPERTY(bool seekable READ seekable NOTIFY statusChanged)
    // While an input or stream plays the queue is not the source, and shuffle
    // and repeat should not be offered (section 2.1, streamUrl).
    Q_PROPERTY(bool streaming READ streaming NOTIFY statusChanged)
    Q_PROPERTY(bool shuffle READ shuffle NOTIFY statusChanged)
    Q_PROPERTY(Repeat repeat READ repeat NOTIFY statusChanged)
    Q_PROPERTY(int position READ position NOTIFY positionChanged)
    // The version (prid) of the presets list as read, and whether /Status
    // still reports that version; prid changes with every edit (spec 008).
    Q_PROPERTY(QString presetsPrid READ presetsPrid NOTIFY presetsVersionChanged)
    Q_PROPERTY(bool presetsCurrent READ presetsCurrent NOTIFY presetsVersionChanged)
    Q_PROPERTY(bool presetMoving READ presetMoving NOTIFY presetMovingChanged)
    // A queue remove or move is in flight or waiting; no move starts then.
    Q_PROPERTY(bool queueEditing READ queueEditing NOTIFY queueEditingChanged)
    Q_PROPERTY(BluOS::QueueModel *queue READ queue CONSTANT)
    // The player's playlists by name, as /Playlists last gave them (spec 010).
    Q_PROPERTY(QStringList playlistNames READ playlistNames NOTIFY playlistNamesChanged)
    // Songs indexed so far while the player indexes its library, 0 when idle
    // (spec 011).
    Q_PROPERTY(int indexing READ indexing NOTIFY statusChanged)
    // The list of shares was read at least once.
    Q_PROPERTY(bool sharesRead READ sharesRead NOTIFY sharesChanged)
    // An add, a remove or a reindex request is in flight; no other starts then.
    Q_PROPERTY(bool sharesBusy READ sharesBusy NOTIFY sharesBusyChanged)
    // Whether sources and the Bluetooth modes were read (spec 012).
    Q_PROPERTY(SourcesState sourcesState READ sourcesState NOTIFY sourcesChanged)
    // A change to them runs, for a source until its result was read; no other
    // starts then.
    Q_PROPERTY(bool sourcesBusy READ sourcesBusy NOTIFY sourcesBusyChanged)
    // The value of the current mode, and the player's text on all of them.
    Q_PROPERTY(QString bluetoothMode READ bluetoothMode NOTIFY bluetoothModeChanged)
    Q_PROPERTY(QString bluetoothExplanation READ bluetoothExplanation NOTIFY bluetoothModesChanged)
    // The input whose settings were last asked for, and whether they were read.
    Q_PROPERTY(QString sourceSettingsId READ sourceSettingsId NOTIFY sourceSettingsChanged)
    Q_PROPERTY(SourcesState sourceSettingsState READ sourceSettingsState
               NOTIFY sourceSettingsChanged)
    // Whether audioSettings were read (spec 013).
    Q_PROPERTY(SourcesState audioState READ audioState NOTIFY audioSettingsChanged)
    // A change to them runs, until its result was read; others wait for it.
    Q_PROPERTY(bool audioBusy READ audioBusy NOTIFY audioBusyChanged)
    // The same for playerSettings (spec 014).
    Q_PROPERTY(SourcesState playerState READ playerState NOTIFY playerSettingsChanged)
    Q_PROPERTY(bool playerBusy READ playerBusy NOTIFY playerBusyChanged)
    // The same for librarySettings (spec 015).
    Q_PROPERTY(SourcesState libraryState READ libraryState NOTIFY librarySettingsChanged)
    Q_PROPERTY(bool libraryBusy READ libraryBusy NOTIFY libraryBusyChanged)
    Q_PROPERTY(bool canRestart READ canRestart NOTIFY canRestartChanged)
    Q_PROPERTY(GroupRole groupRole READ groupRole NOTIFY syncStatusChanged)
    Q_PROPERTY(QString groupName READ groupName NOTIFY syncStatusChanged)
    Q_PROPERTY(bool primaryReconnecting READ primaryReconnecting NOTIFY syncStatusChanged)
    Q_PROPERTY(QStringList secondaryIds READ secondaryIds NOTIFY syncStatusChanged)
    Q_PROPERTY(QString primaryId READ primaryId NOTIFY syncStatusChanged)
    Q_PROPERTY(int groupVolume READ groupVolume NOTIFY statusChanged)
    Q_PROPERTY(bool groupBusy READ groupBusy NOTIFY groupBusyChanged)
    Q_PROPERTY(QString firmwareVersion READ firmwareVersion NOTIFY syncStatusChanged)
    Q_PROPERTY(bool upgradeAvailable READ upgradeAvailable NOTIFY upgradeChanged)
    Q_PROPERTY(QString upgradeVersion READ upgradeVersion NOTIFY upgradeChanged)
    Q_PROPERTY(bool upgradeChecked READ upgradeChecked NOTIFY upgradeChanged)
    Q_PROPERTY(UpgradePhase upgradePhase READ upgradePhase NOTIFY upgradeStartChanged)
    Q_PROPERTY(bool upgradeStarted READ upgradeStarted NOTIFY upgradeStartChanged)
    Q_PROPERTY(bool canStartUpgrade READ canStartUpgrade NOTIFY canStartUpgradeChanged)

public:
    enum Availability {
        Connecting,   // no answer yet
        Online,
        Offline,      // was reachable, or could not be reached; retrying
        NotAPlayer,   // answered, but not with BluOS documents; retrying slowly
        Updating,     // a firmware update runs; /SyncStatus is read until it is back
        Restarting    // restart() was sent and the player has not answered since
    };
    Q_ENUM(Availability)

    // A player's place in a group (API section 8).
    enum GroupRole {
        Alone,
        Primary,      // leads: other players follow its source
        Secondary     // follows a primary; keeps its own volume
    };
    Q_ENUM(GroupRole)

    // The API's values (section 4.7).
    enum Repeat {
        RepeatQueue = 0,
        RepeatTrack = 1,
        RepeatOff = 2
    };
    Q_ENUM(Repeat)

    // An update this client started (startUpgrade), as the player shows it.
    enum UpgradePhase {
        NoUpgrade,
        UpgradeChecking,     // asking the player before sending the start
        UpgradeStarting,     // sent; nothing seen of an update yet
        UpgradeInstalling,   // inProgress, or an UpgradeStatusStage root
        UpgradeRestarting,   // no answer after the update showed itself
        UpgradeDone,         // back on another firmware version
        UpgradeNotStarted,   // nothing of an update within the bound
        UpgradeUnfinished    // back on the same version after it showed itself
    };
    Q_ENUM(UpgradePhase)

    // Why a share is not known to be added.
    enum ShareError {
        ShareRefused,    // the player gives no reason: computer, folder or account
        ShareExists,
        ShareNoAnswer    // or offline, then not sent; otherwise it may have been added
    };
    Q_ENUM(ShareError)

    enum SourcesState {
        SourcesUnread,
        SourcesRead,     // also when a later read failed: the last ones stay
        SourcesFailed    // never read, and the last read failed
    };
    Q_ENUM(SourcesState)

    struct Timing {
        int pollTimeoutSecs = 100;   // API 2.1: recommended 100 s, never below 10 s
        int deadlineGraceMs = 15000; // added to the poll timeout before aborting
        int commandTimeoutMs = 10000;
        int readTimeoutMs = 30000;  // queue and browse reads; azzurro saw the player answer after serving covers (not measured here)
        int queueRetryMs = 3000;         // pause before a failed window is read again
        int minIntervalMs = 1000;    // API 2: same resource at most once per second
        int backoffInitialMs = 1000;
        int backoffMaxMs = 30000;
        int syncPollTimeoutSecs = 180;   // API 2.2: recommended 180 s
        int upgradeCheckIntervalMs = 3600000;  // how often a polled player is asked
        int upgradeTimeoutMs = 60000;    // the official app's deadline (azzurro)
        // After a start without any sign of an update, an ordinary answer
        // ends Updating once this has passed (as azzurro allows an
        // unanswered start).
        int upgradeStartBoundMs = 300000;
        // After a restart was sent the player still answers for a moment: the
        // first poll waits this long. Measured: refused from 2 s, back at 20 s.
        int restartQuietMs = 10000;
        // No longer Restarting when it stays away for this long (invented).
        int restartBoundMs = 120000;
    };

    Client(QNetworkAccessManager *nam, const QString &host, int port = 11000,
           QObject *parent = nullptr);
    ~Client() override;

    void setTiming(const Timing &timing);  // before start(); tests use short values
    Timing timing() const { return m_timing; }

    QString host() const { return m_host; }
    int port() const { return m_port; }
    QString id() const;                    // "host:port"

    bool running() const { return m_running; }
    Availability availability() const { return m_availability; }
    bool online() const { return m_availability == Online; }
    const Status &status() const { return m_status; }
    const SyncStatus &syncStatus() const { return m_sync; }

    QString name() const { return m_sync.name; }
    QString modelName() const { return m_sync.modelName; }
    int volume() const { return m_sync.volume; }
    bool muted() const { return m_sync.mute; }
    bool fixedVolume() const { return m_sync.ok && m_sync.volume < 0; }
    QString state() const { return m_status.state; }
    bool playing() const { return m_status.isPlaying(); }
    bool paused() const { return m_status.ok && m_status.state == QLatin1String("pause"); }
    QString title1() const { return m_status.title1; }
    QString title2() const { return m_status.title2; }
    QString title3() const { return m_status.title3; }
    QUrl artworkUrl() const { return resolveImage(m_status.image); }
    GroupRole groupRole() const;
    QString groupName() const { return m_sync.group; }
    // The primary's "host:port" while this player is a secondary.
    QString primaryId() const;
    // The secondaries' "host:port" while this player is a primary.
    QStringList secondaryIds() const { return groupRole() == Primary ? m_sync.secondaries : QStringList(); }
    bool primaryReconnecting() const { return groupRole() == Secondary && m_sync.primaryReconnecting; }
    // The group's volume on a primary (from /Status), -1 if unknown.
    int groupVolume() const { return m_status.groupVolume; }
    // A group command is being sent; controls for it wait.
    bool groupBusy() const { return m_groupBusy; }
    // Keeps /SyncStatus current with its own long poll, for a player whose
    // /Status is a copy of its primary's (API 2: a secondary's volume is only
    // in its own /SyncStatus).
    void setSyncWatch(bool watch);
    // Off: a running client polls only /SyncStatus (with the watch), and its
    // availability comes from that; for players shown beside the current one.
    void setStatusPolling(bool polling);

    // Firmware updates are not in the API. What follows is how the official
    // app does it, as observed by azzurro: /upgrade?upgrade=check asks, and
    // /upgrade?upgrade=this starts the update. This client asks on its own;
    // it starts an update only through startUpgrade(), at most once.
    // The firmware version from /SyncStatus; empty when the player sends none.
    QString firmwareVersion() const { return m_sync.version; }
    // Not for a secondary of a fixed group, which its primary updates.
    bool upgradeAvailable() const { return m_upgrade.available && !m_sync.fixedSecondary; }
    QString upgradeVersion() const { return upgradeAvailable() ? m_upgrade.version : QString(); }
    // The player has answered a check at least once.
    bool upgradeChecked() const { return m_upgrade.ok; }
    // On by default; PlayerModel keeps it on for the current player only.
    void setUpgradeChecks(bool checks);

    // Starts the offered update, which the user confirmed as version. Only
    // when the player is online, its checks are on, it is not updating and
    // this client has not sent a start before; and only after a new check
    // says that version is available and not in progress. Otherwise
    // upgradeStartRefused() and nothing is sent. The start is sent once,
    // never retried, on its own connection (OneShotRequest).
    Q_INVOKABLE void startUpgrade(const QString &version);
    UpgradePhase upgradePhase() const { return m_upgradePhase; }
    // A start was sent and the player has not yet run another version.
    bool upgradeStarted() const { return m_upgradeStarted; }
    // Whether startUpgrade() would ask the player now: an offer, a start
    // allowed (see startUpgrade) and no check for a start running. The one
    // condition an app uses for every way of starting. Every
    // input of upgradeStartAllowed() and upgradeAvailable() must change with
    // one of the signals connected in the constructor, or call
    // updateCanFlags().
    bool canStartUpgrade() const { return m_canStartUpgrade; }
    // The firmware version when the start was sent.
    QString upgradeStartFirmware() const { return m_upgradeStartFirmware; }
    // For a new Client of a player whose start was sent in this session.
    void restoreUpgradeStart(const QString &firmwareAtStart);

    bool hasContent() const { return m_status.ok && m_status.hasContent(); }
    // The queue can always skip; a stream only when it offers the action (4.8).
    bool canSkip() const { return m_status.ok && (!m_status.hasStreamUrl || !m_status.skipActionUrl.isEmpty()); }
    bool canBack() const { return m_status.ok && (!m_status.hasStreamUrl || !m_status.backActionUrl.isEmpty()); }
    int duration() const { return m_status.totlen; }
    bool seekable() const { return m_status.ok && m_status.canSeek && m_status.totlen > 0; }
    bool streaming() const { return m_status.ok && m_status.hasStreamUrl; }
    bool shuffle() const { return m_status.ok && m_status.shuffle; }
    Repeat repeat() const { return m_status.ok ? Repeat(m_status.repeat) : RepeatOff; }
    int position() const;
    // As the player lists them; images as given, see resolveImage. Cached per
    // player.
    QList<Preset> presets() const { return m_presets; }
    QString presetsPrid() const { return m_presetsPrid; }
    bool presetsCurrent() const { return m_presetsCurrent; }
    bool presetMoving() const { return m_presetMoving; }
    bool queueEditing() const { return m_editing || !m_removals.isEmpty(); }

    struct PresetMove {
        int from;
        int to;
    };
    // The moves that put the preset in slot fromId into slot toId, the
    // occupied slots between shifting one occupied slot towards fromId:
    // a cycle, listed by ascending to (as the official app sends it,
    // spec 008). Empty if either id is not in ids or they are equal.
    static QList<PresetMove> presetCycle(const QList<int> &ids, int fromId, int toId);
    // Whether the moves only permute occupied slots: sources distinct,
    // destinations distinct, the same set, all in ids. An occupied slot that
    // is a destination but not a source would be deleted (measured).
    static bool isPermutation(const QList<PresetMove> &moves, const QList<int> &ids);
    QList<Input> inputs() const { return m_inputs; }
    QueueModel *queue() const { return m_queue; }
    QStringList playlistNames() const { return m_playlistNames; }
    int indexing() const { return m_status.indexing; }
    // The network shares as /cp/Shares last gave them.
    QList<Share> shares() const { return m_shares; }
    bool sharesRead() const { return m_sharesRead; }
    bool sharesBusy() const { return m_sharesBusy; }
    // Every input, also the hidden ones, as the player's settings list them;
    // hidden is whether inputs() lacks it. Images as given, see resolveImage.
    QList<Source> sources() const { return m_sources; }
    SourcesState sourcesState() const { return m_sourcesState; }
    bool sourcesBusy() const { return m_sourcesBusy; }
    // Empty for a player without the setting.
    QList<BluetoothMode> bluetoothModes() const { return m_capture.bluetoothModes; }
    QString bluetoothMode() const { return m_capture.bluetoothMode; }
    QString bluetoothExplanation() const { return m_capture.bluetoothExplanation; }
    // What the player lets set for the input sourceSettingsId(), see readSource.
    QList<Setting> sourceSettings() const { return m_sourceSettings; }
    QString sourceSettingsId() const { return m_sourceSettingsId; }
    SourcesState sourceSettingsState() const { return m_sourceSettingsState; }
    // What the player lets set for its sound, see refreshAudio.
    QList<Setting> audioSettings() const { return m_audio.items; }
    SourcesState audioState() const { return m_audio.state; }
    bool audioBusy() const { return m_audio.busy; }
    // The values under way to the player or waiting for that, by key. They are not
    // in audioSettings until the player has them; audioSettingsChanged is for both.
    QHash<QString, QString> audioPending() const { return pendingOf(m_audio); }
    // The same for the player itself: its name, indicator and display, as far
    // as it lists them, see refreshPlayerSettings.
    QList<Setting> playerSettings() const { return m_playerPage.items; }
    SourcesState playerState() const { return m_playerPage.state; }
    bool playerBusy() const { return m_playerPage.busy; }
    QHash<QString, QString> playerPending() const { return pendingOf(m_playerPage); }
    // The same for its music library, see refreshLibrarySettings.
    QList<Setting> librarySettings() const { return m_libraryPage.items; }
    SourcesState libraryState() const { return m_libraryPage.state; }
    bool libraryBusy() const { return m_libraryPage.busy; }
    QHash<QString, QString> libraryPending() const { return pendingOf(m_libraryPage); }
    // Whether restart() would send now.
    bool canRestart() const { return m_canRestart; }
    // For a double, which cannot listen on port 80.
    void setWebPort(int port) { m_webPort = port; }

    // The handlers of these reads run only while context exists, as with
    // QTimer::singleShot(msec, context, functor), and never before the call
    // returns. With a null context the answer is dropped.
    // One /Playlist window (section 5.1); the handler gets ok == false on failure.
    void fetchQueueWindow(int start, int end, QObject *context,
                          const std::function<void(const Playlist &)> &handler);
    // One /Browse read (sections 7.1, 7.2): the top level for an empty key, a
    // search when q is set. Keys are sent byte for byte (encoded once). Not
    // paced by the one-second rule, which the API sets for status polling.
    void fetchBrowse(const QString &key, const QString &q, QObject *context,
                     const std::function<void(const Browse &)> &handler);
    // Splits a player path from a /Browse reply into path and encoded query.
    // False unless it starts with a single '/', has no fragment and survives
    // Qt's URL handling unchanged; the host is always this player.
    bool splitPlayerPath(const QString &playerPath, QString *path, QString *query) const;

    // Resolves an image path from a player document against this player and
    // adds followRedirects=1 to player-served images (API v1.7, image attributes).
    QUrl resolveImage(const QString &image) const;

public slots:
    void start();
    void stop();

    void play();
    void pause();
    void skip();
    void back();
    void setVolume(int level);
    void setMuted(bool muted);
    // /Shuffle?state= and /Repeat?state= (sections 4.6, 4.7). The state shown
    // follows /Status; the new queue id reaches the queue as a pid change.
    void setShuffle(bool shuffle);
    // /Play?seek=secs (section 4.1), kept within the track: a seek past its
    // end plays the next track (measured). A seek while paused starts
    // playback, as the player does (spec 001). Only while seekable.
    void seek(int secs);
    void setRepeat(BluOS::Client::Repeat repeat);
    void playPreset(int id);
    // Deletes preset id with /SetPreset?id=N, the official app's request
    // (not in the API; spec 008). Only while online and while the presets
    // are still the version prid the user saw (presetsPrid when it was
    // chosen) and /Status reports no newer one; otherwise
    // presetDeleteRefused() and nothing is sent. The list follows from the
    // prid change; a reply that is not the list without id is commandFailed.
    void deletePreset(int id, const QString &prid);
    // Plays a capture input by the URL attribute from /RadioBrowse?service=Capture,
    // sent byte for byte. A URL that would not form a valid query is refused.
    void playInput(const QString &encodedUrl);
    // Adds the input with this id (from inputs()) as a preset: /SetPreset
    // with its URL as given, its name and its image, and no id, so the player
    // takes the first free slot (measured, spec 008; the player offers no
    // action for inputs). actionDone("preset") when the reply is the list
    // with a new prid, otherwise commandFailed; nothing is sent (commandFailed)
    // while the list is not read or /Status reports a newer one.
    void addInputPreset(const QString &inputId);
    // Adds a preset from a URL already percent-encoded (sent as given), a
    // name and an image: the same request, checks and outcome as for an
    // input. Used for stations whose menu offers no preset action (spec 008,
    // H: Radio/Airable, measured).
    void addPreset(const QString &encodedUrl, const QString &name, const QString &image);
    // Renames preset id with /SetPreset?id=N, sending its own url, image and
    // volume again (the slot is overwritten; without volume a preset's own
    // volume is lost: measured, spec 008 I). Only while online, no move is in
    // flight, and the list is current at prid and holds id; otherwise
    // presetRenameRefused() and nothing is sent. Success is a list with a new
    // prid holding id with the new name and the same url; anything else is
    // commandFailed. The list is then read again (prid).
    void renamePreset(int id, const QString &name, const QString &prid);
    // Moves the preset in slot fromId to slot toId with POST /Presets/edit
    // (the official app's request, not in the API; spec 008). Only while
    // online, the list is current and still the version prid, and no move
    // is in flight; otherwise presetMoveRefused() and nothing is sent. A
    // 412 (the list changed) is presetMoveRefused(true); a reply that is not
    // the list with that preset at toId and as many presets is
    // commandFailed. The list follows from the prid change.
    void movePreset(int fromId, int toId, const QString &prid);
    // Sends nothing while a read is under way, or during a change to a source
    // or the Bluetooth mode, after which the inputs are read again.
    void refreshInputs();
    // The settings of inputs and the Bluetooth mode are not in the API; the
    // requests are the ones the player's own settings describe, as measured
    // (spec 012).
    // Reads /Settings?id=capture and the inputs; a failed read keeps the last
    // values. Sends nothing while offline or during a change.
    void refreshSources();
    // Hides or shows the source id, one of sources, with POST /setting, and
    // reads the inputs again: commandFailed when they do not show the change.
    // This and setBluetoothMode run one at a time, only while online and once
    // the sources are read; otherwise nothing is sent and commandFailed follows.
    void setSourceHidden(const QString &id, bool hidden);
    // Reads /Settings?id=capture-<id> of one of sources into sourceSettings,
    // which are empty until then, or keep the last values of the same input.
    // Fails at once for an id that is not there. Sends nothing while offline,
    // during a change or before the sources are read.
    void readSource(const QString &id);
    // Sets one of sourceSettings, under the rules of setSourceHidden, to one of
    // its choices, to a step in its range, to ON or OFF, or to any text. Reads
    // them again: commandFailed when they do not show the value. Then the
    // inputs are read, which have the name and the icon too. For a name they
    // tell that the player took it, not that it keeps it: about a second later
    // it changes some characters (measured), which are the caller's to avoid.
    void setSourceSetting(const QString &id, const QString &key, const QString &value);
    // Reads /Settings?id=audio into audioSettings; a failed read keeps the last
    // values. Sends nothing while offline or during a change.
    void refreshAudio() { refresh(m_audio); }
    // Sets one of audioSettings with a POST to the path it has: one of its
    // choices, a step in its range, "<lowest>,<highest>" for a dual-range, ON or
    // OFF, or 1 for a button. Nothing is sent for the value it has or that is
    // under way, also when a button that waits would change it. Nor for one it
    // does not take, when not read or offline, and then commandFailed follows.
    // One runs at a time; others wait, the last value of each setting, and those
    // that are no longer possible by then are dropped. After each they are read
    // again, and once more when the value is not there yet, which was measured:
    // then commandFailed when it still is not. A button has no value to check.
    // Without an answer, or a result that cannot be read, those that wait are
    // dropped too.
    void setAudioSetting(const QString &key, const QString &value)
    {
        setSetting(m_audio, key, value);
    }
    // The same for /Settings?id=player. A text, as its name, is sent as given:
    // what it may be is in the setting's pattern, and the player can still
    // refuse it. Spaces at its ends are the caller's to take off: the player
    // does (measured), and commandFailed would follow as for another name.
    void refreshPlayerSettings() { refresh(m_playerPage); }
    void setPlayerSetting(const QString &key, const QString &value)
    {
        setSetting(m_playerPage, key, value);
    }
    // The same for /Settings?id=library, without the shares (refreshShares).
    void refreshLibrarySettings() { refresh(m_libraryPage); }
    void setLibrarySetting(const QString &key, const QString &value)
    {
        setSetting(m_libraryPage, key, value);
    }
    // Restarts the player (API 9.1): POST /reboot on port 80, sent once and never
    // again. Not while it updates: the player is asked first. availability is then
    // Restarting until it answers again, or restartBoundMs have passed.
    // commandFailed when it cannot be sent, or the player refuses.
    Q_INVOKABLE void restart();
    // Sets the mode with this value, one of bluetoothModes, with POST
    // /audiomodes. The value sent is then the current one: a read right after
    // can still give the old one (measured). The inputs are read again. Nothing
    // is sent for the current one.
    void setBluetoothMode(const QString &value);
    void playQueueEntry(int position);
    // Removes the entry at position, but only if the player confirms that the
    // queue is still pid and the entry there is still identity. Removals run
    // one at a time; later ones move up as earlier ones succeed (section 5.2).
    void removeQueueEntry(int position, const QString &pid, const QString &identity);
    // Moves the entry at from to to with /Move (section 5.3), but only if the
    // player confirms that the queue is still pid and the entry at from is
    // still identity, as for a remove. One edit at a time: refused while a
    // remove or move is in flight or waiting. A refusal sends nothing and
    // emits moveRefused(); a failed /Move is commandFailed.
    void moveQueueEntry(int from, int to, const QString &pid, const QString &identity);
    void clearQueue();
    // Saves the queue as playlist name with /Save (API v1.7 section 5), the
    // name sent as given, every reserved character percent-encoded. A
    // playlist of that name is replaced (measured, spec 010). queueSaved(name)
    // on <saved>; an <error>, an HTTP error or no answer is commandFailed
    // (an empty name gives <error>No name</error>, measured; parseError
    // reports it as "error", having no <message>).
    // The save raises the queue id while /Status keeps its pid (#96): the
    // new id is then adopted as after an own delete, so a remove or move
    // after the save is checked against it. Not while a queue edit runs:
    // nothing is sent, commandFailed.
    void saveQueue(const QString &name);
    // Reads /Playlists into playlistNames; a failed read empties it.
    void refreshPlaylistNames();
    // Network shares and reindexing are not in the API; the requests are the
    // ones the player's own settings describe, as measured (spec 011).
    // Reads /cp/Shares into shares; a failed read keeps the last list. Sends
    // nothing while offline, or during a change, which reads the list itself.
    // A read still in flight is replaced.
    void refreshShares();
    // Adds the share name (\\computer\share) with POST /cp/AddShare. The
    // player then indexes its library by itself. shareAdded(name) on
    // <addshare>, shareAddFailed on <error> or no answer, commandFailed on
    // anything else; without the player's own text, which could repeat the
    // password. The password is only in the request, which follows no
    // redirect; it is not encrypted.
    // addShare, removeShare and reindex run one at a time and only while
    // online; otherwise nothing is sent and commandFailed follows, for an add
    // while offline shareAddFailed.
    void addShare(const QString &name, const QString &userName, const QString &password);
    // Removes the share name, as shares gives it, with POST /cp/RemoveShare;
    // the player then indexes too. shareRemoved(name) on <removeshare>.
    void removeShare(const QString &name);
    // Asks the player to index its library again (/Reindex). While it
    // already indexes, another full round follows (measured).
    void reindex();
    // Plays a playURL or autoplayURL from /Browse; the last tap wins.
    void playPath(const QString &playerPath);
    // Runs a context-menu actionURL (add, add all, favourite). Never merged
    // with another request; actionDone or commandFailed follows.
    void runAction(const QString &playerPath, const QString &type);
    // On a primary (or a lone player): adds players ("host:port", host an IP
    // address) to its group, one at a time: concurrent calls race over the
    // membership (as observed by azzurro). A player missing from the answer
    // is reported through commandFailed.
    void addSecondaries(const QStringList &ids);
    // On a primary: takes players out of its group (/RemoveSlave).
    void removeSecondaries(const QStringList &ids);
    // On a primary: sets every player in the group (tell_slaves=1).
    void setGroupVolume(int level);
    void setGroupMuted(bool muted);
    // Asks the player whether it has a firmware update, while its status is
    // polled and it is online. Also done on coming online and hourly, and
    // when the player's settings open.
    void checkUpgrade();

signals:
    void availabilityChanged();
    void statusChanged();
    void syncStatusChanged();
    void positionChanged();
    void groupBusyChanged();
    void upgradeChanged();
    void upgradeStartChanged();
    void canStartUpgradeChanged();
    // startUpgrade() sent nothing.
    void upgradeStartRefused();
    void presetsChanged();
    void presetsVersionChanged();
    void inputsChanged();
    void sourcesChanged();
    void sourcesBusyChanged();
    void bluetoothModesChanged();
    void bluetoothModeChanged();
    void sourceSettingsChanged();
    void audioSettingsChanged();
    void audioBusyChanged();
    void playerSettingsChanged();
    void playerBusyChanged();
    void librarySettingsChanged();
    void libraryBusyChanged();
    void canRestartChanged();
    // restart() sent nothing: the player updates.
    void restartRefused();
    // A command request failed; the poll keeps running.
    void commandFailed(const QString &path, const QString &error);
    // A removal was not sent because the queue no longer matched.
    void removeRefused();
    // A move was not sent: the queue changed (queueChanged), or the player is
    // offline, or another edit is running.
    void moveRefused(bool queueChanged);
    // A /Move was sent and failed (also reported as commandFailed): the view
    // that anticipated it goes back.
    void moveFailed();
    void queueEditingChanged();
    // saveQueue() saved the queue as name.
    void queueSaved(const QString &name);
    void playlistNamesChanged();
    void sharesChanged();
    void sharesBusyChanged();
    void shareAdded(const QString &name);
    void shareAddFailed(BluOS::Client::ShareError error);
    void shareRemoved(const QString &name);
    // deletePreset() sent nothing: the presets changed (presetsChanged), or
    // the player is not online.
    void presetDeleteRefused(bool presetsChanged);
    // movePreset() was not carried out: the presets changed (also a 412), or
    // the player is not online.
    void presetMoveRefused(bool presetsChanged);
    // A preset move failed after the checks (also reported as commandFailed).
    void presetMoveFailed();
    // renamePreset() sent nothing: the presets changed (presetsChanged), or
    // the player is offline or a move is in flight.
    void presetRenameRefused(bool presetsChanged);
    void presetMovingChanged();
    // A context-menu action succeeded (type as in the menu, e.g. addAll-last).
    void actionDone(const QString &type);

private:
    struct Gate {
        QString path;
        QTimer *timer = nullptr;
        QString pending;   // the query, already percent-encoded
        bool hasPending = false;
    };

    static QString encoded(const QUrlQuery &query);
    QUrl url(const QString &path, const QString &encodedQuery = QString()) const;
    // Whether an input's URL attribute, sent as given, stays one valid url= parameter.
    bool validInputUrl(const QString &path, const QString &encodedUrl) const;
    // gateName names the gate within the path; by default the first parameter's
    // name, so a burst of the same setting collapses to its last value.
    void send(const QString &path, const QString &encodedQuery,
              const QString &gateName = QString());
    void dispatch(const QString &path);
    int msUntilAllowed(const QString &path) const;
    QNetworkReply *get(const QString &path, const QString &encodedQuery, int deadlineMs);
    // A GET, or a POST of jsonBody when it is not null.
    QNetworkReply *request(const QString &path, const QString &encodedQuery, int deadlineMs,
                           const QByteArray &jsonBody);
    // Common to every request: owned by this client, aborted at the deadline.
    void own(QNetworkReply *reply, int deadlineMs);
    // One POST of a urlencoded form that does not follow redirects; the
    // handler gets the HTTP status (0 without an answer) and the body. Not
    // paced by the one-second rule, which the API sets for status polling.
    void postForm(const QString &path, const QByteArray &form,
                  const std::function<void(int, const QByteArray &)> &handler);
    // Whether a share change may be sent; commandFailed when not.
    bool canChangeShares(const QString &path);
    void setSharesBusy(bool busy);
    void readInputs();
    void onInputsReply(QNetworkReply *reply);
    void readCaptureSettings();
    void onCaptureSettingsReply(QNetworkReply *reply);
    // Ends the reads of the inputs and sources, also one that waits.
    void updateSources(bool readFailed);
    void readSourceSettings();
    void onSourceSettingsReply(QNetworkReply *reply);
    struct SourceChange {
        enum Kind { None, Hide, Set };
        Kind kind = None;
        QString id;
        bool hidden = false;   // Hide
        QString key;           // Set
        QString value;         // Set
        QString path = QStringLiteral("/setting");
        QString error;         // empty when the player accepted it
        // Answered; the read that shows the result is due or runs: of the
        // inputs for Hide, of the input's settings for Set.
        bool reading = false;
    };
    void sendSourceChange(const SourceChange &change);
    bool readsResultOf(SourceChange::Kind kind) const
    {
        return m_sourceChange.reading && m_sourceChange.kind == kind;
    }
    void finishSourceChange(bool resultRead);
    // Whether a source change may be sent; commandFailed when not.
    bool canChangeSources(const QString &path);
    void setSourcesBusy(bool busy);
    void onRestartAnswer(bool written, int status);
    void setRestartAsked(bool asked);
    struct SettingChange {
        QString key;
        QString value;
        QString path;
        QString error;          // empty when the player accepted it
        bool reading = false;   // answered; the read of the result is due or runs
        bool readAgain = false; // that is the second one
    };
    // A page of the player's settings, with the changes to it.
    struct EditedPage {
        using Signal = void (Client::*)();
        EditedPage(const QString &pageId, Signal settingsSignal, Signal busySignal)
            : id(pageId), changed(settingsSignal), busyChanged(busySignal) { }

        const QString id;
        const Signal changed;   // items, state or what is pending
        const Signal busyChanged;
        QTimer timer;
        QPointer<QNetworkReply> reply;
        QList<Setting> items;
        SourcesState state = SourcesUnread;
        bool busy = false;
        SettingChange change;           // the one that runs, without a key for none
        QList<SettingChange> waiting;   // at most one for each setting
    };
    void refresh(EditedPage &page);
    void readPage(EditedPage &page);    // within the limit of one a second
    void readPageNow(EditedPage &page);
    void onPageReply(EditedPage &page, QNetworkReply *reply);
    static QHash<QString, QString> pendingOf(const EditedPage &page);
    void setSetting(EditedPage &page, const QString &key, const QString &value);
    void sendNextChange(EditedPage &page);
    void onChangeAnswer(EditedPage &page, int http, const QByteArray &body);
    void finishChange(EditedPage &page, bool resultRead);
    void setBusy(EditedPage &page, bool busy);
    // Sends a player-given action URL ("/Action?service=…&skip=…") as given.
    void sendAction(const QString &actionUrl);
    // One GET under the per-path interval; the handler gets the body on success.
    void fetch(const QString &path, const QString &encodedQuery,
               const std::function<void(const QByteArray &)> &handler, int deadlineMs = -1,
               bool paced = true);
    // As fetch(), with the HTTP status (0 without an answer) and a JSON body
    // to POST; the body is passed whatever the status.
    void fetchStatus(const QString &path, const QString &encodedQuery, const QByteArray &jsonBody,
                     const std::function<void(int, const QByteArray &)> &handler);
    void setPresetMoving(bool moving);
    void processRemovals();
    void adoptQueueId(int position);
    void finishEdit();
    void setEditing(bool editing);
    void fetchPresets();
    void updatePresetsVersion();

    void pollStatus();
    void onStatusReply(QNetworkReply *reply);
    void fetchSyncStatus();
    void onSyncStatusReply(QNetworkReply *reply);
    void watchSyncStatus();
    void onSyncWatchReply(QNetworkReply *reply);
    void takeSyncStatus(const SyncStatus &sync);
    void probeSyncStatus(Availability otherwise);
    void leaveUpdating(const SyncStatus &sync);
    // evidence: the player itself shows an update (not just a start sent).
    void enterUpdating(bool evidence = true);
    bool upgradeStartAllowed() const;
    void updateCanFlags();
    void cancelUpgradeStart();
    void sendUpgradeStart();
    void noteUpgradeEvidence(UpgradePhase phase);
    void setUpgradePhase(UpgradePhase phase);
    // Without timeoutMs it waits upgradeTimeoutMs.
    void fetchUpgradeCheck(const std::function<void(const UpgradeCheck &)> &done,
                           int timeoutMs = 0);
    void takeUpgradeCheck(const UpgradeCheck &check);
    void nextGroupCommand();
    void setGroupBusy(bool busy);
    void onCommandReply(QNetworkReply *reply, const QString &path);

    void succeeded();
    void failed(Availability availability);
    void setAvailability(Availability availability);
    void schedulePoll(int delayMs);

    QNetworkAccessManager *m_nam;
    QString m_host;
    int m_port;
    Timing m_timing;
    bool m_running = false;

    Availability m_availability = Connecting;
    Status m_status;
    SyncStatus m_sync;
    QElapsedTimer m_statusAge;

    QPointer<QNetworkReply> m_statusReply;
    QPointer<QNetworkReply> m_syncReply;
    QPointer<QNetworkReply> m_syncWatchReply;
    QPointer<QNetworkReply> m_sharesReply;
    QPointer<QNetworkReply> m_inputsReply;
    QPointer<QNetworkReply> m_captureReply;
    QPointer<QNetworkReply> m_sourceSettingsReply;
    bool m_syncWatch = false;
    bool m_statusPolling = true;
    int m_syncBackoffMs = 0;
    QStringList m_pendingAdds;
    bool m_groupCommandRunning = false;
    bool m_groupBusy = false;
    QTimer m_pollTimer;
    QTimer m_sharesTimer;
    QTimer m_inputsTimer;
    QTimer m_captureTimer;
    QTimer m_sourceSettingsTimer;
    QTimer m_positionTimer;
    int m_backoffMs = 0;
    QHash<QString, Gate> m_gates;       // keyed by path and parameter name
    QHash<QString, QElapsedTimer> m_lastSent;  // keyed by path
    QString m_syncRequestedFor;
    QList<Preset> m_presets;
    QList<Input> m_inputs;
    QStringList m_playlistNames;
    QList<Share> m_shares;
    bool m_sharesRead = false;
    bool m_sharesBusy = false;
    CaptureSettings m_capture;
    QList<Source> m_sources;
    SourcesState m_sourcesState = SourcesUnread;
    bool m_sourcesBusy = false;
    QString m_sourceSettingsId;
    QList<Setting> m_sourceSettings;
    SourcesState m_sourceSettingsState = SourcesUnread;
    SourceChange m_sourceChange;   // the one that runs
    EditedPage m_audio { QStringLiteral("audio"), &Client::audioSettingsChanged,
                         &Client::audioBusyChanged };
    EditedPage m_playerPage { QStringLiteral("player"), &Client::playerSettingsChanged,
                              &Client::playerBusyChanged };
    EditedPage m_libraryPage { QStringLiteral("library"), &Client::librarySettingsChanged,
                               &Client::libraryBusyChanged };
    int m_webPort = 80;
    bool m_restartAsked = false;    // from restart() to the player's answer
    int m_restartGeneration = 0;
    bool m_canRestart = false;
    QTimer m_restartTimer;          // runs while the player restarts
    QElapsedTimer m_restartSentAt;
    QString m_presetsPrid;
    bool m_presetsCurrent = false;
    bool m_presetMoving = false;
    QString m_notifiedPresetsPrid;
    bool m_presetsLoading = false;
    QueueModel *m_queue;
    struct Removal {
        int position;
        QString pid;
        QString identity;
    };
    QList<Removal> m_removals;
    bool m_editing = false;   // a remove or a move is in flight
    bool m_presetsFetched = false;
    bool m_inputsFetched = false;
    UpgradeCheck m_upgrade;
    // The firmware the player ran when it last answered a check: the offer
    // holds only while it still runs it.
    QString m_upgradeCheckedOn;
    QTimer m_upgradeTimer;
    bool m_upgradeChecking = false;
    bool m_upgradeChecks = true;
    UpgradePhase m_upgradePhase = NoUpgrade;
    bool m_upgradeStarted = false;
    bool m_canStartUpgrade = false;
    bool m_upgradeEvidence = false;
    QString m_upgradeStartFirmware;
    QElapsedTimer m_upgradeSentAt;
    int m_upgradeStartGeneration = 0;
    bool m_probing = false;
};

} // namespace BluOS

#endif
