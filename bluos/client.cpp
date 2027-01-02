// SPDX-License-Identifier: MIT
#include "client.h"
#include "oneshot.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSet>
#include <algorithm>

namespace BluOS {

namespace {

// "host:port" for /AddSlave and /RemoveSlave; the API's port when none is given.
void splitId(const QString &id, QString *host, QString *port)
{
    const int colon = id.lastIndexOf(QLatin1Char(':'));
    *host = colon > 0 ? id.left(colon) : id;
    *port = colon > 0 ? id.mid(colon + 1) : QStringLiteral("11000");
}

QString describe(QNetworkReply *reply)
{
    const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() == QNetworkReply::OperationCanceledError)
        return QStringLiteral("timed out");
    if (http && http != 200)
        return QStringLiteral("HTTP %1").arg(http);
    return reply->errorString();
}

// Why a request with this HTTP status (0 without an answer) failed when the
// player gave no error text; notDone when the answer was another one.
QString failure(int http, const QString &notDone)
{
    if (http == 0)
        return QStringLiteral("no answer");
    return http == 200 ? notDone : QStringLiteral("HTTP %1").arg(http);
}

} // namespace

Client::Client(QNetworkAccessManager *nam, const QString &host, int port, QObject *parent)
    : QObject(parent)
    , m_nam(nam)
    , m_host(host)
    , m_port(port > 0 ? port : 11000)
    , m_queue(new QueueModel(this))
{
    // The one-second rule is a "must" (API 2); coarse timers may fire up to 5%
    // early, so every rate-limiting timer is precise and rechecks before sending.
    m_pollTimer.setSingleShot(true);
    m_pollTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_pollTimer, &QTimer::timeout, this, &Client::pollStatus);
    m_sharesTimer.setSingleShot(true);
    m_sharesTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_sharesTimer, &QTimer::timeout, this, &Client::refreshShares);
    m_inputsTimer.setSingleShot(true);
    m_inputsTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_inputsTimer, &QTimer::timeout, this, &Client::readInputs);
    m_captureTimer.setSingleShot(true);
    m_captureTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_captureTimer, &QTimer::timeout, this, &Client::readCaptureSettings);
    m_sourceSettingsTimer.setSingleShot(true);
    m_sourceSettingsTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_sourceSettingsTimer, &QTimer::timeout, this, &Client::readSourceSettings);
    for (EditedPage *page : { &m_audio, &m_playerPage, &m_libraryPage }) {
        page->timer.setSingleShot(true);
        page->timer.setTimerType(Qt::PreciseTimer);
        connect(&page->timer, &QTimer::timeout, this, [this, page]() { readPage(*page); });
    }
    m_positionTimer.setInterval(1000);
    connect(&m_positionTimer, &QTimer::timeout, this, &Client::positionChanged);
    connect(&m_upgradeTimer, &QTimer::timeout, this, &Client::checkUpgrade);
    // canStartUpgrade follows everything it is made of; start, stop and the
    // polling switches call updateCanFlags themselves.
    connect(this, &Client::availabilityChanged, this, &Client::updateCanFlags);
    connect(this, &Client::syncStatusChanged, this, &Client::updateCanFlags);
    connect(this, &Client::upgradeChanged, this, &Client::updateCanFlags);
    connect(this, &Client::upgradeStartChanged, this, &Client::updateCanFlags);
    m_restartTimer.setSingleShot(true);
    connect(&m_restartTimer, &QTimer::timeout, this, [this]() {
        if (m_availability == Restarting)
            setAvailability(Offline);
    });
}

// Without stop(): its signals would reach slots of a subclass that is gone.
// Replies and timers are children or members, and go along.
Client::~Client() = default;

void Client::setTiming(const Timing &timing)
{
    m_timing = timing;
}

QString Client::id() const
{
    return QStringLiteral("%1:%2").arg(m_host).arg(m_port);
}

int Client::position() const
{
    if (!m_status.ok || m_status.secs < 0)
        return -1;
    // The API requires clients to advance the position themselves while playing.
    int secs = m_status.secs;
    if (m_status.isPlaying() && m_statusAge.isValid())
        secs += int(m_statusAge.elapsed() / 1000);
    if (m_status.totlen > 0 && secs > m_status.totlen)
        secs = m_status.totlen;
    return secs;
}

QUrl Client::resolveImage(const QString &image) const
{
    if (image.isEmpty())
        return QUrl();
    const QUrl base = url(QStringLiteral("/"));
    QUrl resolved = base.resolved(QUrl(image));
    if (resolved.scheme() != QLatin1String("http") && resolved.scheme() != QLatin1String("https"))
        return QUrl();
    if (resolved.host() == base.host() && resolved.port() == base.port()) {
        QUrlQuery query(resolved);
        if (!query.hasQueryItem(QStringLiteral("followRedirects")))
            query.addQueryItem(QStringLiteral("followRedirects"), QStringLiteral("1"));
        resolved.setQuery(query);
    }
    return resolved;
}

void Client::start()
{
    if (m_running)
        return;
    m_running = true;
    m_backoffMs = 0;
    m_syncBackoffMs = 0;
    if (m_statusPolling) {
        fetchSyncStatus();
        schedulePoll(0);
        m_upgradeTimer.start(m_timing.upgradeCheckIntervalMs);
    }
    watchSyncStatus();
    updateCanFlags();
}

void Client::setStatusPolling(bool polling)
{
    if (m_statusPolling == polling)
        return;
    m_statusPolling = polling;
    updateCanFlags();
    if (!m_running)
        return;
    if (polling) {
        schedulePoll(0);
        m_upgradeTimer.start(m_timing.upgradeCheckIntervalMs);
        checkUpgrade();
    } else {
        cancelUpgradeStart();
        m_pollTimer.stop();
        m_upgradeTimer.stop();
        if (m_statusReply)
            m_statusReply->abort();
    }
}

// Ends a read that waits or runs, without handling a reply.
static void cancelRead(QTimer &timer, QPointer<QNetworkReply> &current)
{
    timer.stop();
    // Cleared first: abort() finishes the reply at once.
    QNetworkReply *reply = current;
    current = nullptr;
    if (reply)
        reply->abort();
}

void Client::stop()
{
    cancelUpgradeStart();
    m_running = false;
    updateCanFlags();
    ++m_restartGeneration;
    setRestartAsked(false);
    m_restartTimer.stop();
    if (m_availability == Restarting)
        setAvailability(Offline);
    m_pollTimer.stop();
    m_positionTimer.stop();
    m_upgradeTimer.stop();
    if (m_statusReply)
        m_statusReply->abort();
    if (m_syncReply)
        m_syncReply->abort();
    if (m_syncWatchReply)
        m_syncWatchReply->abort();
    m_sharesTimer.stop();
    if (m_sharesReply)
        m_sharesReply->abort();
    // A change whose result is being read ends here; one still at the player
    // ends with its answer.
    cancelRead(m_inputsTimer, m_inputsReply);
    cancelRead(m_captureTimer, m_captureReply);
    cancelRead(m_sourceSettingsTimer, m_sourceSettingsReply);
    if (m_sourceChange.reading) {
        m_sourceChange = SourceChange();
        setSourcesBusy(false);
    }
    for (EditedPage *page : { &m_audio, &m_playerPage, &m_libraryPage }) {
        cancelRead(page->timer, page->reply);
        const bool dropped = page->change.reading || !page->waiting.isEmpty();
        page->waiting.clear();
        if (page->change.reading) {
            page->change = SettingChange();
            setBusy(*page, false);
        }
        if (dropped)
            emit (this->*page->changed)();   // what is pending has changed
    }
    m_pendingAdds.clear();
    for (Gate &gate : m_gates) {
        if (gate.timer)
            gate.timer->stop();
        gate.hasPending = false;
    }
}

void Client::play() { send(QStringLiteral("/Play"), QString()); }
void Client::pause() { send(QStringLiteral("/Pause"), QString()); }
void Client::skip()
{
    if (!m_status.hasStreamUrl)
        send(QStringLiteral("/Skip"), QString());
    else if (!m_status.skipActionUrl.isEmpty())
        sendAction(m_status.skipActionUrl);
}

void Client::back()
{
    if (!m_status.hasStreamUrl)
        send(QStringLiteral("/Back"), QString());
    else if (!m_status.backActionUrl.isEmpty())
        sendAction(m_status.backActionUrl);
}

void Client::sendAction(const QString &actionUrl)
{
    // A path with its query, from the player itself; only player-relative paths are used.
    QString path;
    QString query;
    if (!splitPlayerPath(actionUrl, &path, &query)) {
        emit commandFailed(actionUrl, QStringLiteral("unsupported action URL"));
        return;
    }
    send(path, query);
}

bool Client::splitPlayerPath(const QString &playerPath, QString *path, QString *query) const
{
    if (!playerPath.startsWith(QLatin1Char('/')) || playerPath.startsWith(QLatin1String("//"))
            || playerPath.contains(QLatin1Char('#'))) {
        return false;
    }
    const int q = playerPath.indexOf(QLatin1Char('?'));
    *path = q < 0 ? playerPath : playerPath.left(q);
    *query = q < 0 ? QString() : playerPath.mid(q + 1);
    const QUrl check = url(*path, *query);
    // Sent byte for byte: anything Qt would rewrite is refused, not guessed.
    return check.isValid() && check.path(QUrl::FullyEncoded) == *path
            && check.query(QUrl::FullyEncoded) == *query;
}

void Client::playPath(const QString &playerPath)
{
    QString path;
    QString query;
    if (!splitPlayerPath(playerPath, &path, &query)) {
        emit commandFailed(playerPath, QStringLiteral("unsupported play URL"));
        return;
    }
    send(path, query);
}

void Client::runAction(const QString &playerPath, const QString &type)
{
    QString path;
    QString query;
    if (!splitPlayerPath(playerPath, &path, &query)) {
        emit commandFailed(playerPath, QStringLiteral("unsupported action URL"));
        return;
    }
    // Not through the merging gate: two adds are two adds.
    fetch(path, query, [this, path, type](const QByteArray &body) {
        const QString error = body.isEmpty() ? QStringLiteral("no answer") : parseError(body);
        if (error.isEmpty()) {
            emit actionDone(type);
        } else {
            emit commandFailed(path, error);
        }
    });
}

void Client::fetchBrowse(const QString &key, const QString &q, QObject *context,
                         const std::function<void(const Browse &)> &handler)
{
    // Encoded once with every reserved character, as in the section 7.1
    // examples (Tidal%3A, %2FAlbums%3F...); QUrlQuery would leave some alone.
    QStringList items;
    if (!key.isEmpty())
        items << QStringLiteral("key=") + QString::fromLatin1(QUrl::toPercentEncoding(key));
    if (!q.isEmpty())
        items << QStringLiteral("q=") + QString::fromLatin1(QUrl::toPercentEncoding(q));
    items << QStringLiteral("withContextMenuItems=1");
    const QPointer<QObject> guard(context);
    fetch(QStringLiteral("/Browse"), items.join(QLatin1Char('&')), [guard, handler](const QByteArray &body) {
        if (!guard)
            return;
        Browse b = parseBrowse(body);
        if (body.isEmpty()) {
            b.error = QStringLiteral("no answer");
        }
        handler(b);
    }, m_timing.readTimeoutMs, false);
}

void Client::setVolume(int level)
{
    if (fixedVolume())
        return;
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("level"), QString::number(qBound(0, level, 100)));
    send(QStringLiteral("/Volume"), encoded(query));
}

// The group's volume and mute have gates of their own, so they never replace
// (or are replaced by) the player's own volume and mute.
void Client::setGroupVolume(int level)
{
    send(QStringLiteral("/Volume"),
         QStringLiteral("level=%1&tell_slaves=1").arg(qBound(0, level, 100)),
         QStringLiteral("group-level"));
}

void Client::setGroupMuted(bool muted)
{
    send(QStringLiteral("/Volume"),
         muted ? QStringLiteral("mute=1&tell_slaves=1") : QStringLiteral("mute=0&tell_slaves=1"),
         QStringLiteral("group-mute"));
}

Client::GroupRole Client::groupRole() const
{
    if (!m_sync.ok)
        return Alone;
    if (!m_sync.primaryHost.isEmpty()) {
        const QString primary = QStringLiteral("%1:%2").arg(m_sync.primaryHost).arg(m_sync.primaryPort);
        if (primary != id() && primary != m_sync.id)
            return Secondary;
    }
    return m_sync.secondaries.isEmpty() ? Alone : Primary;
}

QString Client::primaryId() const
{
    if (groupRole() != Secondary)
        return QString();
    return QStringLiteral("%1:%2").arg(m_sync.primaryHost).arg(m_sync.primaryPort);
}

void Client::addSecondaries(const QStringList &ids)
{
    m_pendingAdds += ids;
    nextGroupCommand();
}

void Client::nextGroupCommand()
{
    if (m_groupCommandRunning)
        return;
    if (m_pendingAdds.isEmpty()) {
        setGroupBusy(false);
        return;
    }
    const QString target = m_pendingAdds.takeFirst();
    QString host;
    QString port;
    splitId(target, &host, &port);
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("slave"), host);
    query.addQueryItem(QStringLiteral("port"), port);
    m_groupCommandRunning = true;
    setGroupBusy(true);
    fetch(QStringLiteral("/AddSlave"), encoded(query), [this, target](const QByteArray &body) {
        m_groupCommandRunning = false;
        const GroupAdd answer = parseGroupAdd(body);
        if (body.isEmpty())
            emit commandFailed(QStringLiteral("/AddSlave"), QStringLiteral("no answer"));
        else if (!answer.ok) {
            const QString playerError = parseError(body);
            emit commandFailed(QStringLiteral("/AddSlave"), playerError.isEmpty() ? answer.error : playerError);
        }
        else if (!answer.added.contains(target))
            emit commandFailed(QStringLiteral("/AddSlave"), QStringLiteral("%1 was not added").arg(target));
        fetchSyncStatus();
        nextGroupCommand();
    });
}

void Client::removeSecondaries(const QStringList &ids)
{
    if (ids.isEmpty())
        return;
    QStringList hosts;
    QStringList ports;
    for (const QString &target : ids) {
        QString host;
        QString port;
        splitId(target, &host, &port);
        hosts << host;
        ports << port;
    }
    QUrlQuery query;
    const bool one = ids.size() == 1;
    const QLatin1Char comma(',');
    query.addQueryItem(one ? QStringLiteral("slave") : QStringLiteral("slaves"), hosts.join(comma));
    query.addQueryItem(one ? QStringLiteral("port") : QStringLiteral("ports"), ports.join(comma));
    setGroupBusy(true);
    fetch(QStringLiteral("/RemoveSlave"), encoded(query), [this](const QByteArray &body) {
        // The answer is the primary's /SyncStatus (section 8.3).
        const SyncStatus sync = parseSyncStatus(body);
        if (sync.ok)
            takeSyncStatus(sync);
        else
            emit commandFailed(QStringLiteral("/RemoveSlave"),
                               body.isEmpty() ? QStringLiteral("no answer") : parseError(body));
        setGroupBusy(m_groupCommandRunning || !m_pendingAdds.isEmpty());
    });
}

void Client::setGroupBusy(bool busy)
{
    if (m_groupBusy == busy)
        return;
    m_groupBusy = busy;
    emit groupBusyChanged();
}

void Client::setSyncWatch(bool watch)
{
    if (m_syncWatch == watch)
        return;
    m_syncWatch = watch;
    if (watch)
        watchSyncStatus();
    else if (m_syncWatchReply)
        m_syncWatchReply->abort();
}

void Client::setMuted(bool muted)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("mute"), muted ? QStringLiteral("1") : QStringLiteral("0"));
    send(QStringLiteral("/Volume"), encoded(query));
}

void Client::seek(int secs)
{
    if (!seekable())
        return;
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("seek"), QString::number(qBound(0, secs, m_status.totlen - 1)));
    send(QStringLiteral("/Play"), encoded(query));
}

void Client::setShuffle(bool shuffle)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("state"), shuffle ? QStringLiteral("1") : QStringLiteral("0"));
    send(QStringLiteral("/Shuffle"), encoded(query));
}

void Client::setRepeat(Repeat repeat)
{
    if (repeat != RepeatQueue && repeat != RepeatTrack && repeat != RepeatOff)
        return;
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("state"), QString::number(int(repeat)));
    send(QStringLiteral("/Repeat"), encoded(query));
}

void Client::playPreset(int id)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("id"), QString::number(id));
    send(QStringLiteral("/Preset"), encoded(query));
}

void Client::updatePresetsVersion()
{
    // A player without prid in /Status: the list as read is all there is.
    const bool current = m_presetsFetched && (m_status.prid.isEmpty() || m_status.prid == m_presetsPrid);
    if (current == m_presetsCurrent && m_presetsPrid == m_notifiedPresetsPrid)
        return;
    m_presetsCurrent = current;
    m_notifiedPresetsPrid = m_presetsPrid;
    emit presetsVersionChanged();
}

void Client::deletePreset(int id, const QString &prid)
{
    if (!online()) {
        emit presetDeleteRefused(false);
        return;
    }
    if (prid != m_presetsPrid || !m_presetsCurrent) {
        emit presetDeleteRefused(true);
        return;
    }
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("id"), QString::number(id));
    // Not through the merging gate: two deletes are two deletes.
    fetch(QStringLiteral("/SetPreset"), encoded(query), [this, id](const QByteArray &body) {
        // The player answers with the whole list (measured, spec 008).
        const Presets after = parsePresets(body);
        bool gone = after.ok;
        for (const Preset &p : after.items)
            gone = gone && p.id != id;
        if (gone)
            return;
        QString error = parseError(body);
        if (error.isEmpty())
            error = body.isEmpty() ? QStringLiteral("no answer") : QStringLiteral("not deleted");
        emit commandFailed(QStringLiteral("/SetPreset"), error);
    });
}

bool Client::validInputUrl(const QString &path, const QString &encodedUrl) const
{
    // The attribute is already percent-encoded (API 11.1); passing it through
    // QUrlQuery would decode %3A, %2F and friends, so it is sent as given,
    // and only if it stays one parameter, byte for byte.
    const QString query = QStringLiteral("url=") + encodedUrl;
    const QUrl check = url(path, query);
    return !encodedUrl.isEmpty() && check.isValid() && !encodedUrl.contains(QLatin1Char('&'))
            && !encodedUrl.contains(QLatin1Char('#')) && check.query(QUrl::FullyEncoded) == query;
}

void Client::playInput(const QString &encodedUrl)
{
    if (!validInputUrl(QStringLiteral("/Play"), encodedUrl)) {
        emit commandFailed(QStringLiteral("/Play"), QStringLiteral("invalid input URL"));
        return;
    }
    send(QStringLiteral("/Play"), QStringLiteral("url=") + encodedUrl);
}

void Client::addInputPreset(const QString &inputId)
{
    const QString path = QStringLiteral("/SetPreset");
    const Input *input = nullptr;
    for (const Input &in : m_inputs)
        if (in.id == inputId)
            input = &in;
    if (!input) {
        emit commandFailed(path, QStringLiteral("unknown input"));
        return;
    }
    addPreset(input->url, input->text, input->image);
}

void Client::addPreset(const QString &encodedUrl, const QString &name, const QString &image)
{
    const QString path = QStringLiteral("/SetPreset");
    if (!validInputUrl(path, encodedUrl)) {
        emit commandFailed(path, QStringLiteral("invalid URL"));
        return;
    }
    // Success is judged by the reply's prid against the list this client has; that
    // needs the list read and still the one /Status reports.
    if (!m_presetsCurrent) {
        emit commandFailed(path, QStringLiteral("presets not current"));
        return;
    }
    // The parameters /Services declares for "Add preset"; no id, so the
    // player takes the first free slot (measured, spec 008).
    QStringList items;
    items << QStringLiteral("name=") + QString::fromLatin1(QUrl::toPercentEncoding(name))
          << QStringLiteral("url=") + encodedUrl;
    if (!image.isEmpty())
        items << QStringLiteral("image=") + QString::fromLatin1(QUrl::toPercentEncoding(image));
    const QString before = m_presetsPrid;
    // Not through the merging gate: two adds are two adds.
    fetch(path, items.join(QLatin1Char('&')), [this, path, before](const QByteArray &body) {
        // Every add raised prid by one (measured); a list with the old prid
        // added nothing.
        const Presets after = parsePresets(body);
        if (after.ok && after.prid != before) {
            emit actionDone(QStringLiteral("preset"));
            return;
        }
        QString error = parseError(body);
        if (error.isEmpty())
            error = body.isEmpty() ? QStringLiteral("no answer") : QStringLiteral("not added");
        emit commandFailed(path, error);
    });
}

void Client::refreshInputs()
{
    if (!m_running || m_sourcesBusy || m_inputsReply || m_inputsTimer.isActive())
        return;
    readInputs();
}

void Client::readInputs()
{
    const QString path = QStringLiteral("/RadioBrowse");
    const int wait = msUntilAllowed(path);
    if (wait > 0) {
        m_inputsTimer.start(wait);
        return;
    }
    QNetworkReply *reply = get(path, QStringLiteral("service=Capture"), m_timing.commandTimeoutMs);
    m_inputsReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { onInputsReply(reply); });
}

void Client::onInputsReply(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply != m_inputsReply)
        return;   // cancelled
    m_inputsReply = nullptr;
    Inputs inputs;
    if (reply->error() == QNetworkReply::NoError)
        inputs = parseCaptureInputs(reply->readAll());
    if (inputs.ok) {
        m_inputsFetched = true;
        if (inputs.items != m_inputs) {
            m_inputs = inputs.items;
            emit inputsChanged();
        }
    }
    updateSources(!inputs.ok);
    if (readsResultOf(SourceChange::Hide))
        finishSourceChange(inputs.ok);
}

void Client::refreshSources()
{
    if (!m_running || !online() || m_sourcesBusy)
        return;
    if (m_sourcesState == SourcesFailed) {
        m_sourcesState = SourcesUnread;
        emit sourcesChanged();
    }
    refreshInputs();
    if (!m_captureReply && !m_captureTimer.isActive())
        readCaptureSettings();
}

void Client::readCaptureSettings()
{
    const QString path = QStringLiteral("/Settings");
    const int wait = msUntilAllowed(path);
    if (wait > 0) {
        m_captureTimer.start(wait);
        return;
    }
    QNetworkReply *reply = get(path, QStringLiteral("id=capture"), m_timing.commandTimeoutMs);
    m_captureReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        onCaptureSettingsReply(reply);
    });
}

void Client::onCaptureSettingsReply(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply != m_captureReply)
        return;   // cancelled
    m_captureReply = nullptr;
    CaptureSettings capture;
    if (reply->error() == QNetworkReply::NoError)
        capture = parseCaptureSettings(reply->readAll());
    if (capture.ok) {
        const CaptureSettings last = m_capture;
        m_capture = capture;
        if (capture.bluetoothModes != last.bluetoothModes
                || capture.bluetoothExplanation != last.bluetoothExplanation)
            emit bluetoothModesChanged();
        if (capture.bluetoothMode != last.bluetoothMode)
            emit bluetoothModeChanged();
    }
    updateSources(!capture.ok);
}

void Client::updateSources(bool readFailed)
{
    QList<Source> sources = m_sources;
    SourcesState state = m_sourcesState;
    if (m_capture.ok && m_inputsFetched) {
        state = SourcesRead;
        sources = m_capture.sources;
        for (Source &source : sources) {
            source.hidden = std::none_of(m_inputs.cbegin(), m_inputs.cend(),
                                         [&source](const Input &in) { return in.id == source.id; });
        }
    } else if (readFailed) {
        state = SourcesFailed;
    }
    if (sources == m_sources && state == m_sourcesState)
        return;
    m_sources = sources;
    m_sourcesState = state;
    emit sourcesChanged();
}

void Client::setSourceHidden(const QString &id, bool hidden)
{
    SourceChange change;
    change.kind = SourceChange::Hide;
    change.id = id;
    change.hidden = hidden;
    sendSourceChange(change);
}

void Client::readSource(const QString &id)
{
    if (!m_running || !online() || m_sourcesBusy || m_sourcesState != SourcesRead)
        return;
    const bool known = std::any_of(m_sources.cbegin(), m_sources.cend(),
                                   [&id](const Source &s) { return s.id == id; });
    if (id != m_sourceSettingsId || m_sourceSettingsState == SourcesFailed || !known) {
        cancelRead(m_sourceSettingsTimer, m_sourceSettingsReply);
        m_sourceSettingsId = id;
        m_sourceSettings.clear();
        m_sourceSettingsState = known ? SourcesUnread : SourcesFailed;
        emit sourceSettingsChanged();
    }
    if (known && !m_sourceSettingsReply && !m_sourceSettingsTimer.isActive())
        readSourceSettings();
}

void Client::readSourceSettings()
{
    const QString path = QStringLiteral("/Settings");
    const int wait = msUntilAllowed(path);
    if (wait > 0) {
        m_sourceSettingsTimer.start(wait);
        return;
    }
    const QString query = QStringLiteral("id=capture-")
            + QString::fromLatin1(QUrl::toPercentEncoding(m_sourceSettingsId));
    QNetworkReply *reply = get(path, query, m_timing.commandTimeoutMs);
    m_sourceSettingsReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        onSourceSettingsReply(reply);
    });
}

void Client::onSourceSettingsReply(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply != m_sourceSettingsReply)
        return;   // cancelled
    m_sourceSettingsReply = nullptr;
    SettingsPage settings;
    if (reply->error() == QNetworkReply::NoError)
        settings = parseSettingsPage(reply->readAll(),
                                     QStringLiteral("capture-") + m_sourceSettingsId,
                                     QStringLiteral("capture-%1-").arg(m_sourceSettingsId));
    if (settings.ok && (m_sourceSettingsState != SourcesRead
                        || settings.items != m_sourceSettings)) {
        m_sourceSettings = settings.items;
        m_sourceSettingsState = SourcesRead;
        emit sourceSettingsChanged();
    } else if (!settings.ok && m_sourceSettingsState == SourcesUnread) {
        m_sourceSettingsState = SourcesFailed;
        emit sourceSettingsChanged();
    }
    if (readsResultOf(SourceChange::Set))
        finishSourceChange(settings.ok);
}

static QList<Setting>::const_iterator findSetting(const QList<Setting> &settings,
                                                  const QString &key)
{
    return std::find_if(settings.cbegin(), settings.cend(),
                        [&key](const Setting &s) { return s.key == key; });
}

// Whether the player offers this value for this setting now.
static bool accepts(const Setting &setting, const QString &value)
{
    if (!setting.available || setting.path.isEmpty())
        return false;
    if (setting.type == QLatin1String("text"))
        return true;
    if (setting.type == QLatin1String("button"))
        return value == QLatin1String("1");   // as the player's own web app sends it
    if (setting.type == QLatin1String("boolean"))
        return value == QLatin1String("ON") || value == QLatin1String("OFF");
    const auto inRange = [&setting](const QString &text) {
        bool ok = false;
        const int number = text.toInt(&ok);
        return ok && number >= setting.minimum && number <= setting.maximum
                && (number - setting.minimum) % setting.step == 0;
    };
    if (setting.type == QLatin1String("dual-range")) {
        const QStringList ends = value.split(QLatin1Char(','));
        return setting.ranged && ends.size() == 2 && inRange(ends.at(0)) && inRange(ends.at(1))
                && ends.at(1).toInt() - ends.at(0).toInt() >= setting.minimumDistance
                && ends.at(0).toInt() <= ends.at(1).toInt();
    }
    if (setting.ranged)
        return inRange(value);
    return std::any_of(setting.choices.cbegin(), setting.choices.cend(),
                       [&value](const SettingChoice &c) { return c.value == value; });
}

void Client::setSourceSetting(const QString &id, const QString &key, const QString &value)
{
    SourceChange change;
    if (!canChangeSources(change.path))
        return;
    const auto setting = findSetting(m_sourceSettings, key);
    if (id != m_sourceSettingsId || setting == m_sourceSettings.cend()
            || !accepts(*setting, value)) {
        emit commandFailed(change.path, QStringLiteral("unknown setting or value"));
        return;
    }
    change.path = setting->path;
    change.kind = SourceChange::Set;
    change.id = id;
    change.key = key;
    change.value = value;
    sendSourceChange(change);
}

void Client::sendSourceChange(const SourceChange &change)
{
    const QString path = change.path;
    if (!canChangeSources(path))
        return;
    if (std::none_of(m_sources.cbegin(), m_sources.cend(),
                     [&change](const Source &s) { return s.id == change.id; })) {
        emit commandFailed(path, QStringLiteral("unknown input"));
        return;
    }
    m_sourceChange = change;
    // A read of the same from before the change does not count.
    const bool hide = change.kind == SourceChange::Hide;
    if (hide)
        cancelRead(m_inputsTimer, m_inputsReply);
    else
        cancelRead(m_sourceSettingsTimer, m_sourceSettingsReply);
    setSourcesBusy(true);
    const QByteArray setting = hide ? QByteArray(change.hidden ? "hide=ON" : "hide=OFF")
                                    : QUrl::toPercentEncoding(change.key) + '='
                                      + QUrl::toPercentEncoding(change.value);
    postForm(path, "capture-" + QUrl::toPercentEncoding(change.id) + '-' + setting,
             [this, hide](int http, const QByteArray &body) {
        m_sourceChange.error = parseError(body);
        if (http != 200 && m_sourceChange.error.isEmpty())
            m_sourceChange.error = failure(http, QString());
        if (!m_running) {
            setSourcesBusy(false);
            return;
        }
        // Also after a failure: one without an answer may have been carried out.
        m_sourceChange.reading = true;
        if (hide)
            readInputs();
        else
            readSourceSettings();
    });
}

void Client::finishSourceChange(bool resultRead)
{
    const SourceChange change = m_sourceChange;
    m_sourceChange = SourceChange();
    QString error = change.error;
    if (error.isEmpty() && change.kind == SourceChange::Set) {
        const bool set = std::any_of(m_sourceSettings.cbegin(), m_sourceSettings.cend(),
                                     [&change](const Setting &s) {
            return s.key == change.key && s.value == change.value;
        });
        if (!resultRead)
            error = QStringLiteral("settings not read");
        else if (!set)
            error = QStringLiteral("not changed");
    } else if (error.isEmpty()) {
        const bool hidden = std::none_of(m_inputs.cbegin(), m_inputs.cend(),
                                         [&change](const Input &in) { return in.id == change.id; });
        if (!resultRead)
            error = QStringLiteral("inputs not read");
        else if (hidden != change.hidden)
            error = QStringLiteral("not changed");
    }
    // Both have the name and the icon too; a read from before does not count.
    if (change.kind == SourceChange::Set) {
        cancelRead(m_inputsTimer, m_inputsReply);
        cancelRead(m_captureTimer, m_captureReply);
    }
    setSourcesBusy(false);
    if (!error.isEmpty())
        emit commandFailed(change.path, error);
    if (change.kind == SourceChange::Set)
        refreshInputs();
}

void Client::setBluetoothMode(const QString &value)
{
    const QString path = QStringLiteral("/audiomodes");
    if (!canChangeSources(path) || value == m_capture.bluetoothMode)
        return;
    if (std::none_of(m_capture.bluetoothModes.cbegin(), m_capture.bluetoothModes.cend(),
                     [&value](const BluetoothMode &m) { return m.value == value; })) {
        emit commandFailed(path, QStringLiteral("unknown mode"));
        return;
    }
    // Values from before the change do not count.
    cancelRead(m_inputsTimer, m_inputsReply);
    cancelRead(m_captureTimer, m_captureReply);
    setSourcesBusy(true);
    postForm(path, "bluetoothAutoplay=" + QUrl::toPercentEncoding(value),
             [this, path, value](int http, const QByteArray &body) {
        QString error = parseError(body);
        if (http != 200 && error.isEmpty())
            error = failure(http, QString());
        // So that a read asked for by a handler waits until the mode is there.
        if (error.isEmpty())
            m_lastSent[QStringLiteral("/Settings")].start();
        setSourcesBusy(false);
        if (error.isEmpty()) {
            m_capture.bluetoothMode = value;
            emit bluetoothModeChanged();
            refreshInputs();   // two modes take Bluetooth out of the inputs
        } else {
            emit commandFailed(path, error);
            refreshSources();   // one without an answer may have been carried out
        }
    });
}

bool Client::canChangeSources(const QString &path)
{
    // A stopped client keeps its last availability.
    if (m_running && online() && m_sourcesState == SourcesRead && !m_sourcesBusy)
        return true;
    emit commandFailed(path, m_sourcesBusy ? QStringLiteral("another request runs")
                             : online() && m_running ? QStringLiteral("inputs not read")
                                                     : QStringLiteral("offline"));
    return false;
}

void Client::setSourcesBusy(bool busy)
{
    if (m_sourcesBusy == busy)
        return;
    m_sourcesBusy = busy;
    emit sourcesBusyChanged();
}

void Client::refresh(EditedPage &page)
{
    if (!m_running || !online() || page.busy)
        return;
    if (page.state == SourcesFailed) {
        page.state = SourcesUnread;
        emit (this->*page.changed)();
    }
    if (m_running && !page.reply && !page.timer.isActive())
        readPage(page);
}

void Client::readPage(EditedPage &page)
{
    const QString path = QStringLiteral("/Settings");
    const int wait = msUntilAllowed(path);
    if (wait > 0) {
        page.timer.start(wait);
        return;
    }
    readPageNow(page);
}

void Client::readPageNow(EditedPage &page)
{
    QNetworkReply *reply = get(QStringLiteral("/Settings"), QStringLiteral("id=") + page.id,
                               m_timing.commandTimeoutMs);
    page.reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, &page, reply]() {
        onPageReply(page, reply);
    });
}

void Client::onPageReply(EditedPage &page, QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply != page.reply)
        return;   // cancelled
    page.reply = nullptr;
    SettingsPage read;
    if (reply->error() == QNetworkReply::NoError)
        read = parseSettingsPage(reply->readAll(), page.id);
    if (read.ok && (page.state != SourcesRead || read.items != page.items)) {
        page.items = read.items;
        page.state = SourcesRead;
        emit (this->*page.changed)();
    } else if (!read.ok && page.state == SourcesUnread) {
        page.state = SourcesFailed;
        emit (this->*page.changed)();
    }
    if (page.change.reading)
        finishChange(page, read.ok);
}

QHash<QString, QString> Client::pendingOf(const EditedPage &page)
{
    QHash<QString, QString> pending;
    if (!page.change.key.isEmpty())
        pending.insert(page.change.key, page.change.value);
    for (const SettingChange &change : page.waiting)
        pending.insert(change.key, change.value);
    return pending;
}

void Client::setSetting(EditedPage &page, const QString &key, const QString &value)
{
    const auto setting = findSetting(page.items, key);
    const bool known = setting != page.items.cend();
    QString refusal;
    if (!m_running || !online())
        refusal = QStringLiteral("offline");   // a stopped client keeps its last availability
    else if (!known || !accepts(*setting, value))
        refusal = QStringLiteral("unknown setting or value");
    if (!refusal.isEmpty()) {
        const QString path = known ? setting->path : QString();
        emit (this->*page.changed)();   // for a control that already has the value
        emit commandFailed(path, refusal);
        return;
    }
    if (value == pendingOf(page).value(key, setting->value))
        return;
    // The last value of a setting counts, also when that is the one under way.
    page.waiting.erase(std::remove_if(page.waiting.begin(), page.waiting.end(),
                                      [&key](const SettingChange &c) { return c.key == key; }),
                       page.waiting.end());
    if (value != pendingOf(page).value(key, setting->value)) {
        SettingChange change;
        change.key = key;
        change.value = value;
        page.waiting.append(change);
    }
    if (page.change.key.isEmpty())
        sendNextChange(page);
    setBusy(page, !page.change.key.isEmpty());
    emit (this->*page.changed)();
}

void Client::sendNextChange(EditedPage &page)
{
    while (!page.waiting.isEmpty()) {
        SettingChange change = page.waiting.takeFirst();
        // The change before it can have made it impossible, or needless.
        const auto setting = findSetting(page.items, change.key);
        if (!online() || setting == page.items.cend() || !accepts(*setting, change.value)
                || change.value == setting->value) {
            continue;
        }
        change.path = setting->path;
        page.change = change;
        // A read from before the change does not count.
        cancelRead(page.timer, page.reply);
        postForm(change.path, QUrl::toPercentEncoding(change.key) + '='
                              + QUrl::toPercentEncoding(change.value),
                 [this, &page](int http, const QByteArray &body) {
            onChangeAnswer(page, http, body);
        });
        return;
    }
}

void Client::onChangeAnswer(EditedPage &page, int http, const QByteArray &body)
{
    if (!m_running) {
        page.change = SettingChange();
        setBusy(page, false);
        emit (this->*page.changed)();
        return;
    }
    page.change.error = parseError(body);
    // Measured: 200 for a value, 205 (Reset Content) for the reset.
    if (http / 100 != 2 && page.change.error.isEmpty())
        page.change.error = failure(http, QString());
    const bool dropped = !http && !page.waiting.isEmpty();
    if (dropped)
        page.waiting.clear();   // or each would wait for its own timeout
    // Also after a failure: one without an answer may have been carried out.
    // At once: the limit of one a second is for polling (API 2).
    page.change.reading = true;
    readPageNow(page);
    if (dropped)
        emit (this->*page.changed)();
}

void Client::finishChange(EditedPage &page, bool resultRead)
{
    const SettingChange change = page.change;
    const auto setting = findSetting(page.items, change.key);
    const bool known = setting != page.items.cend();
    const bool set = resultRead && known && setting->value == change.value;
    // The first read can still have the old value (measured, spec 013). A
    // button never shows one, so it is always read twice.
    if (change.error.isEmpty() && !set && !change.readAgain) {
        page.change.readAgain = true;
        readPage(page);
        return;
    }
    const bool button = known && setting->type == QLatin1String("button");
    QString error = change.error;
    if (error.isEmpty() && !resultRead)
        error = QStringLiteral("settings not read");
    else if (error.isEmpty() && !set && !button)
        error = QStringLiteral("not changed");
    page.change = SettingChange();
    if (!resultRead)
        page.waiting.clear();
    sendNextChange(page);
    setBusy(page, !page.change.key.isEmpty());
    emit (this->*page.changed)();
    if (!error.isEmpty())
        emit commandFailed(change.path, error);
}

void Client::setBusy(EditedPage &page, bool busy)
{
    if (page.busy == busy)
        return;
    page.busy = busy;
    emit (this->*page.busyChanged)();
}

void Client::refreshShares()
{
    if (!m_running || !online() || m_sharesBusy)
        return;
    const QString path = QStringLiteral("/cp/Shares");
    const int wait = msUntilAllowed(path);
    if (wait > 0) {
        m_sharesTimer.start(wait);
        return;
    }
    // The latest read counts; an older one may hang on a lost connection.
    if (m_sharesReply)
        m_sharesReply->abort();
    QNetworkReply *reply = get(path, QString(), m_timing.commandTimeoutMs);
    m_sharesReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_sharesReply = nullptr;
        if (reply->error() != QNetworkReply::NoError)
            return;
        const Shares shares = parseShares(reply->readAll());
        if (!shares.ok)
            return;
        if (m_sharesRead && shares.items == m_shares)
            return;
        m_sharesRead = true;
        m_shares = shares.items;
        emit sharesChanged();
    });
}

void Client::addShare(const QString &name, const QString &userName, const QString &password)
{
    const QString path = QStringLiteral("/cp/AddShare");
    if (!m_running || !online()) {
        emit shareAddFailed(ShareNoAnswer);
        return;
    }
    if (!canChangeShares(path))
        return;
    setSharesBusy(true);
    const QByteArray form = "sharename=" + QUrl::toPercentEncoding(name)
            + "&username=" + QUrl::toPercentEncoding(userName)
            + "&password=" + QUrl::toPercentEncoding(password);
    postForm(path, form, [this, path, name](int http, const QByteArray &body) {
        setSharesBusy(false);
        const QString error = http == 200 ? parseError(body) : QString();
        if (http == 200 && hasRoot(body, "addshare"))
            emit shareAdded(name);
        else if (http == 0)
            emit shareAddFailed(ShareNoAnswer);
        // Only the text tells it from a refusal (measured, spec 011).
        else if (error == QLatin1String("Share already mounted"))
            emit shareAddFailed(ShareExists);
        else if (!error.isEmpty())
            emit shareAddFailed(ShareRefused);
        else
            emit commandFailed(path, failure(http, QStringLiteral("not added")));
        // Also after a failure: one without an answer may have been carried out.
        refreshShares();
    });
}

void Client::removeShare(const QString &name)
{
    const QString path = QStringLiteral("/cp/RemoveShare");
    if (name.isEmpty()) {
        emit commandFailed(path, QStringLiteral("no name"));
        return;
    }
    if (!canChangeShares(path))
        return;
    setSharesBusy(true);
    postForm(path, "sharename=" + QUrl::toPercentEncoding(name),
             [this, path, name](int http, const QByteArray &body) {
        setSharesBusy(false);
        if (http == 200 && hasRoot(body, "removeshare")) {
            emit shareRemoved(name);
        } else {
            QString error = parseError(body);
            if (error.isEmpty())
                error = failure(http, QStringLiteral("not removed"));
            emit commandFailed(path, error);
        }
        refreshShares();
    });
}

void Client::reindex()
{
    const QString path = QStringLiteral("/Reindex");
    if (!canChangeShares(path))
        return;
    setSharesBusy(true);
    fetch(path, QString(), [this, path](const QByteArray &body) {
        setSharesBusy(false);
        if (!hasRoot(body, "indexing")) {
            QString error = parseError(body);
            if (error.isEmpty())
                error = body.isEmpty() ? QStringLiteral("no answer")
                                       : QStringLiteral("not started");
            emit commandFailed(path, error);
        }
        refreshShares();   // a read asked for meanwhile was not sent
    });
}

bool Client::canChangeShares(const QString &path)
{
    // A stopped client keeps its last availability.
    if (m_running && online() && !m_sharesBusy)
        return true;
    emit commandFailed(path, m_sharesBusy ? QStringLiteral("another request runs")
                                          : QStringLiteral("offline"));
    return false;
}

void Client::setSharesBusy(bool busy)
{
    if (m_sharesBusy == busy)
        return;
    m_sharesBusy = busy;
    // A list read before the change no longer counts.
    if (m_sharesReply)
        m_sharesReply->abort();
    emit sharesBusyChanged();
}

void Client::fetchPresets()
{
    if (!m_running || m_presetsLoading)
        return;
    m_presetsLoading = true;
    const QString requestedFor = m_status.prid;
    fetch(QStringLiteral("/Presets"), QString(), [this, requestedFor](const QByteArray &body) {
        m_presetsLoading = false;
        const Presets presets = parsePresets(body);
        if (!presets.ok)
            return;
        m_presetsFetched = true;
        if (presets.items != m_presets) {
            m_presets = presets.items;
            emit presetsChanged();
        }
        // Remember the status prid this answer belongs to, so a /Presets prid
        // that never matches cannot cause endless refetching.
        m_presetsPrid = requestedFor.isEmpty() ? presets.prid : requestedFor;
        updatePresetsVersion();
        // The status may have moved on while this was in flight.
        if (m_status.ok && m_status.prid != requestedFor)
            fetchPresets();
    });
}

void Client::fetch(const QString &path, const QString &encodedQuery,
                   const std::function<void(const QByteArray &)> &handler, int deadlineMs, bool paced)
{
    if (!m_running) {
        // On the next turn of the event loop, so a handler that sends again
        // does not re-enter this function.
        QTimer::singleShot(0, this, [handler]() { handler(QByteArray()); });
        return;
    }
    const int wait = paced ? msUntilAllowed(path) : 0;
    if (wait > 0) {
        QTimer::singleShot(wait, Qt::PreciseTimer, this, [this, path, encodedQuery, handler, deadlineMs, paced]() {
            fetch(path, encodedQuery, handler, deadlineMs, paced);
        });
        return;
    }
    QNetworkReply *reply = get(path, encodedQuery, deadlineMs > 0 ? deadlineMs : m_timing.commandTimeoutMs);
    connect(reply, &QNetworkReply::finished, this, [reply, handler]() {
        reply->deleteLater();
        handler(reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray());
    });
}

void Client::fetchStatus(const QString &path, const QString &encodedQuery, const QByteArray &jsonBody,
                         const std::function<void(int, const QByteArray &)> &handler)
{
    if (!m_running) {
        QTimer::singleShot(0, this, [handler]() { handler(0, QByteArray()); });
        return;
    }
    const int wait = msUntilAllowed(path);
    if (wait > 0) {
        QTimer::singleShot(wait, Qt::PreciseTimer, this, [this, path, encodedQuery, jsonBody, handler]() {
            fetchStatus(path, encodedQuery, jsonBody, handler);
        });
        return;
    }
    QNetworkReply *reply = request(path, encodedQuery, m_timing.commandTimeoutMs, jsonBody);
    connect(reply, &QNetworkReply::finished, this, [reply, handler]() {
        reply->deleteLater();
        // Qt reports a 412 as a content error; only the status tells it apart.
        handler(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), reply->readAll());
    });
}

QList<Client::PresetMove> Client::presetCycle(const QList<int> &ids, int fromId, int toId)
{
    QList<int> occupied = ids;
    std::sort(occupied.begin(), occupied.end());
    const int from = occupied.indexOf(fromId);
    const int to = occupied.indexOf(toId);
    QList<PresetMove> moves;
    if (from < 0 || to < 0 || from == to)
        return moves;
    // The moved preset takes toId; each occupied slot from toId to the old
    // place moves one occupied slot towards it.
    moves.append({ fromId, toId });
    if (to < from) {
        for (int k = to; k < from; ++k)
            moves.append({ occupied.at(k), occupied.at(k + 1) });
    } else {
        for (int k = from + 1; k <= to; ++k)
            moves.append({ occupied.at(k), occupied.at(k - 1) });
    }
    std::sort(moves.begin(), moves.end(), [](const PresetMove &a, const PresetMove &b) { return a.to < b.to; });
    return moves;
}

bool Client::isPermutation(const QList<PresetMove> &moves, const QList<int> &ids)
{
    QSet<int> sources;
    QSet<int> destinations;
    for (const PresetMove &m : moves) {
        if (!ids.contains(m.from) || sources.contains(m.from) || destinations.contains(m.to))
            return false;
        sources.insert(m.from);
        destinations.insert(m.to);
    }
    return !moves.isEmpty() && sources == destinations;
}

void Client::setPresetMoving(bool moving)
{
    if (m_presetMoving == moving)
        return;
    m_presetMoving = moving;
    emit presetMovingChanged();
}

void Client::movePreset(int fromId, int toId, const QString &prid)
{
    if (!online() || m_presetMoving) {
        emit presetMoveRefused(false);
        return;
    }
    if (prid != m_presetsPrid || !m_presetsCurrent) {
        emit presetMoveRefused(true);
        return;
    }
    if (fromId == toId)
        return;
    QList<int> ids;
    QString movedUrl;
    for (const Preset &p : m_presets) {
        ids << p.id;
        if (p.id == fromId)
            movedUrl = p.url;
    }
    const QList<PresetMove> moves = presetCycle(ids, fromId, toId);
    if (moves.isEmpty()) {
        emit presetMoveRefused(true);
        return;
    }
    const QString path = QStringLiteral("/Presets/edit");
    if (!isPermutation(moves, ids)) {
        emit commandFailed(path, QStringLiteral("not a permutation"));
        emit presetMoveFailed();
        return;
    }
    // Byte for byte as the official app sends it (spec 008).
    QStringList ordering;
    for (const PresetMove &m : moves)
        ordering << QStringLiteral("{\"from\":%1,\"to\":%2}").arg(m.from).arg(m.to);
    const QByteArray body = QStringLiteral("{\"ordering\":[%1]}").arg(ordering.join(QLatin1Char(','))).toUtf8();
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("prid"), prid);
    const int count = ids.size();
    setPresetMoving(true);
    fetchStatus(path, encoded(query), body, [this, path, toId, movedUrl, count](int http, const QByteArray &reply) {
        setPresetMoving(false);
        if (http == 412) {
            // The player's list is no longer the one sent for (measured).
            emit presetMoveRefused(true);
            return;
        }
        // The reply is the whole list (measured): as many presets as before,
        // the moved one at its new place. Anything else may have lost one.
        const Presets after = parsePresets(reply);
        bool moved = false;
        for (const Preset &p : after.items)
            moved = moved || (p.id == toId && p.url == movedUrl);
        if (http == 200 && after.ok && after.items.size() == count && moved) {
            // The list shown is old until /Presets answers for the new prid.
            if (m_presetsCurrent && after.prid != m_presetsPrid) {
                m_presetsCurrent = false;
                emit presetsVersionChanged();
            }
            return;
        }
        QString error = parseError(reply);
        if (error.isEmpty())
            error = failure(http, QStringLiteral("not moved"));
        emit commandFailed(path, error);
        emit presetMoveFailed();
    });
}

void Client::renamePreset(int id, const QString &name, const QString &prid)
{
    const QString path = QStringLiteral("/SetPreset");
    const QString newName = name.trimmed();
    if (!online() || m_presetMoving) {
        emit presetRenameRefused(false);
        return;
    }
    const Preset *preset = nullptr;
    for (const Preset &p : m_presets)
        if (p.id == id)
            preset = &p;
    if (!m_presetsCurrent || prid != m_presetsPrid || !preset) {
        emit presetRenameRefused(true);
        return;
    }
    if (newName.isEmpty() || newName == preset->name)
        return;
    // The slot is set again, as the official app renames (measured, spec 008 I).
    QStringList items;
    items << QStringLiteral("id=") + QString::number(id)
          << QStringLiteral("name=") + QString::fromLatin1(QUrl::toPercentEncoding(newName))
          << QStringLiteral("url=") + QString::fromLatin1(QUrl::toPercentEncoding(preset->url));
    if (!preset->image.isEmpty())
        items << QStringLiteral("image=") + QString::fromLatin1(QUrl::toPercentEncoding(preset->image));
    if (preset->volume >= 0)
        items << QStringLiteral("volume=") + QString::number(preset->volume);
    const QString before = m_presetsPrid;
    const QString url = preset->url;
    fetch(path, items.join(QLatin1Char('&')), [this, path, before, id, newName, url](const QByteArray &body) {
        const Presets after = parsePresets(body);
        bool renamed = false;
        for (const Preset &p : after.items)
            renamed = renamed || (p.id == id && p.name == newName && p.url == url);
        if (after.ok && after.prid != before && renamed) {
            // The list shown is old until /Presets answers for the new prid.
            if (m_presetsCurrent && after.prid != m_presetsPrid) {
                m_presetsCurrent = false;
                emit presetsVersionChanged();
            }
            return;
        }
        QString error = parseError(body);
        if (error.isEmpty())
            error = body.isEmpty() ? QStringLiteral("no answer") : QStringLiteral("not renamed");
        emit commandFailed(path, error);
    });
}

void Client::fetchQueueWindow(int start, int end, QObject *context,
                              const std::function<void(const Playlist &)> &handler)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("start"), QString::number(start));
    query.addQueryItem(QStringLiteral("end"), QString::number(end));
    const QPointer<QObject> guard(context);
    fetch(QStringLiteral("/Playlist"), encoded(query), [guard, handler](const QByteArray &body) {
        if (guard)
            handler(parsePlaylist(body));
    }, m_timing.readTimeoutMs);
}

void Client::playQueueEntry(int position)
{
    if (position < 0) {
        return;
    }
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("id"), QString::number(position));
    send(QStringLiteral("/Play"), encoded(query));
}

void Client::removeQueueEntry(int position, const QString &pid, const QString &identity)
{
    if (position < 0 || pid.isEmpty() || identity.isEmpty()) {
        emit removeRefused();
        return;
    }
    const bool was = queueEditing();
    m_removals.append({ position, pid, identity });
    if (!was)
        emit queueEditingChanged();
    processRemovals();
}

void Client::processRemovals()
{
    if (m_editing || m_removals.isEmpty()) {
        return;
    }
    setEditing(true);
    const Removal removal = m_removals.first();
    const int generation = m_queue->generation();
    // Positions shift on every delete, and another controller may have changed
    // the queue: ask the player what is at that position right now. The queue
    // must be the one the user saw, or that one changed only by this client's own
    // deletes (the id changes on every modification, API section 5.1).
    fetchQueueWindow(removal.position, removal.position, this, [this, removal, generation](const Playlist &now) {
        const bool same = now.ok && m_queue->knowsPid(removal.pid) && now.id == m_queue->pid()
                && now.songs.size() == 1 && now.songs.first().position == removal.position
                && now.songs.first().identity() == removal.identity;
        if (!same) {
            m_removals.removeFirst();
            setEditing(false);
            emit removeRefused();
            processRemovals();
            return;
        }
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("id"), QString::number(removal.position));
        m_queue->setHoldPid(true);
        // Not through the merging gate: removals are not idempotent.
        fetch(QStringLiteral("/Delete"), encoded(query), [this, removal, generation](const QByteArray &body) {
            const QString error = body.isEmpty() ? QStringLiteral("no answer") : parseError(body);
            m_removals.removeFirst();
            if (!error.isEmpty()) {
                emit commandFailed(QStringLiteral("/Delete"), error);
                finishEdit();
                return;
            }
            if (m_queue->generation() != generation) {
                m_queue->reload();  // read again meanwhile; it may or may not show this
                finishEdit();
                return;
            }
            m_queue->removeEntry(removal.position);
            for (Removal &later : m_removals) {
                if (later.position > removal.position) {
                    --later.position;
                }
            }
            adoptQueueId(removal.position);
        });
    });
}

void Client::adoptQueueId(int position)
{
    // /Delete answers only <deleted>; read the new id. Take it only if the
    // player's queue is exactly ours minus the deleted row.
    const int length = m_queue->length();
    const int at = qMax(0, qMin(position, length - 1));
    const int generation = m_queue->generation();
    fetchQueueWindow(at, at, this, [this, at, length, generation](const Playlist &now) {
        bool matches = now.ok && !now.id.isEmpty() && now.length == length
                && m_queue->generation() == generation;
        if (matches && length > 0) {
            const QString identity = m_queue->identityAt(at);
            matches = now.songs.size() == 1 && now.songs.first().position == at
                    && !identity.isEmpty() && now.songs.first().identity() == identity;
        }
        if (matches) {
            m_queue->adopt(now.id);
        } else {
            m_queue->reload();
        }
        finishEdit();
    });
}

void Client::finishEdit()
{
    m_queue->setHoldPid(false);
    setEditing(false);
    processRemovals();
}

void Client::setEditing(bool editing)
{
    const bool was = queueEditing();
    m_editing = editing;
    if (queueEditing() != was)
        emit queueEditingChanged();
}

void Client::moveQueueEntry(int from, int to, const QString &pid, const QString &identity)
{
    const int length = m_queue->length();
    if (from == to) {
        return;
    }
    if (from < 0 || to < 0 || from >= length || to >= length || !online() || queueEditing()) {
        emit moveRefused(false);
        return;
    }
    if (pid.isEmpty() || identity.isEmpty() || pid != m_queue->pid()) {
        emit moveRefused(true);
        return;
    }
    setEditing(true);
    const int generation = m_queue->generation();
    // As for a remove: the player must still have this entry at from, in the
    // queue the user saw.
    fetchQueueWindow(from, from, this, [this, from, to, pid, identity, generation](const Playlist &now) {
        const bool same = now.ok && now.id == pid && m_queue->pid() == pid
                && m_queue->generation() == generation && now.length == m_queue->length()
                && now.songs.size() == 1 && now.songs.first().position == from
                && now.songs.first().identity() == identity;
        if (!same) {
            setEditing(false);
            emit moveRefused(true);
            processRemovals();
            return;
        }
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("new"), QString::number(to));
        query.addQueryItem(QStringLiteral("old"), QString::number(from));
        m_queue->setHoldPid(true);
        // Not through the merging gate: moves are not idempotent.
        fetch(QStringLiteral("/Move"), encoded(query), [this, from, to, generation](const QByteArray &body) {
            const QString error = body.isEmpty() ? QStringLiteral("no answer") : parseError(body);
            if (!error.isEmpty()) {
                emit commandFailed(QStringLiteral("/Move"), error);
                emit moveFailed();
                finishEdit();
                return;
            }
            if (m_queue->generation() != generation) {
                m_queue->reload();
                finishEdit();
                return;
            }
            // <moved> is also the answer when nothing moved (out of range,
            // measured): the read-back in adoptQueueId is the proof.
            m_queue->moveEntry(from, to);
            adoptQueueId(to);
        });
    });
}

void Client::clearQueue()
{
    fetch(QStringLiteral("/Clear"), QString(), [this](const QByteArray &body) {
        const Playlist cleared = parsePlaylist(body);
        if (cleared.ok) {
            m_queue->resetTo(cleared.id, cleared.length);
        } else {
            emit commandFailed(QStringLiteral("/Clear"), body.isEmpty() ? QStringLiteral("no answer") : parseError(body));
        }
    });
}

void Client::saveQueue(const QString &name)
{
    if (queueEditing()) {
        emit commandFailed(QStringLiteral("/Save"), QStringLiteral("a queue edit runs"));
        return;
    }
    // As an own delete: removes and moves wait, and a window read with the
    // new id meanwhile is asked for again once it is adopted.
    setEditing(true);
    m_queue->setHoldPid(true);
    const int generation = m_queue->generation();
    // Every reserved character encoded, as for preset names: QUrlQuery would
    // leave + alone, which the player may read as a space.
    const QString query = QStringLiteral("name=") + QString::fromLatin1(QUrl::toPercentEncoding(name));
    fetch(QStringLiteral("/Save"), query, [this, name, generation](const QByteArray &body) {
        const SaveReply saved = parseSaved(body);
        if (!saved.ok) {
            const QString error = parseError(body);
            emit commandFailed(QStringLiteral("/Save"), body.isEmpty() ? QStringLiteral("no answer")
                                                                       : error.isEmpty() ? saved.error : error);
            finishEdit();
            return;
        }
        emit queueSaved(name);
        if (m_queue->generation() != generation) {
            m_queue->reload();
            finishEdit();
            return;
        }
        adoptQueueId(qMax(0, m_queue->currentIndex()));
    });
}

void Client::refreshPlaylistNames()
{
    fetch(QStringLiteral("/Playlists"), QString(), [this](const QByteArray &body) {
        const Playlists playlists = parsePlaylists(body);
        const QStringList names = playlists.ok ? playlists.names : QStringList();
        if (names != m_playlistNames) {
            m_playlistNames = names;
            emit playlistNamesChanged();
        }
    });
}

QString Client::encoded(const QUrlQuery &query)
{
    return query.query(QUrl::FullyEncoded);
}

QUrl Client::url(const QString &path, const QString &encodedQuery) const
{
    QUrl u;
    u.setScheme(QStringLiteral("http"));
    u.setHost(m_host);
    u.setPort(m_port);
    u.setPath(path);
    if (!encodedQuery.isEmpty())
        u.setQuery(encodedQuery, QUrl::StrictMode);
    return u;
}

int Client::msUntilAllowed(const QString &path) const
{
    const QElapsedTimer sent = m_lastSent.value(path);
    if (!sent.isValid())
        return 0;
    const qint64 wait = m_timing.minIntervalMs - sent.elapsed();
    return wait > 0 ? int(wait) : 0;
}

// Commands go through a gate. The rate limit is per path (API 2: one request
// per resource per second). Collapsing is per path and parameter, so a burst of
// volume changes ends at the last level, but a mute in between is not lost.
void Client::send(const QString &path, const QString &encodedQuery, const QString &gateName)
{
    const QString name = gateName.isEmpty() ? encodedQuery.section(QLatin1Char('='), 0, 0)
                                            : gateName;
    const QString key = path + QLatin1Char('?') + name;
    Gate &gate = m_gates[key];
    gate.path = path;
    gate.pending = encodedQuery;
    gate.hasPending = true;
    dispatch(key);
}

void Client::dispatch(const QString &key)
{
    Gate &gate = m_gates[key];
    if (!gate.hasPending)
        return;
    const int wait = msUntilAllowed(gate.path);
    if (wait > 0) {
        if (!gate.timer) {
            gate.timer = new QTimer(this);
            gate.timer->setSingleShot(true);
            gate.timer->setTimerType(Qt::PreciseTimer);
            connect(gate.timer, &QTimer::timeout, this, [this, key]() { dispatch(key); });
        }
        if (!gate.timer->isActive())
            gate.timer->start(wait);
        return;
    }
    const QString path = gate.path;
    const QString query = gate.pending;
    gate.hasPending = false;
    QNetworkReply *reply = get(path, query, m_timing.commandTimeoutMs);
    connect(reply, &QNetworkReply::finished, this, [this, reply, path]() { onCommandReply(reply, path); });
}

QNetworkReply *Client::get(const QString &path, const QString &encodedQuery, int deadlineMs)
{
    return request(path, encodedQuery, deadlineMs, QByteArray());
}

QNetworkReply *Client::request(const QString &path, const QString &encodedQuery, int deadlineMs,
                               const QByteArray &jsonBody)
{
    m_lastSent[path].start();
    QNetworkRequest request(url(path, encodedQuery));
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    QNetworkReply *reply;
    if (jsonBody.isNull()) {
        reply = m_nam->get(request);
    } else {
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        reply = m_nam->post(request, jsonBody);
    }
    own(reply, deadlineMs);
    return reply;
}

void Client::own(QNetworkReply *reply, int deadlineMs)
{
    // Owned by this client, so replacing or deleting it aborts what is in flight.
    reply->setParent(this);
    // Qt 5.6 has no transfer timeout; abort() at the deadline instead.
    QTimer *deadline = new QTimer(reply);
    deadline->setSingleShot(true);
    connect(deadline, &QTimer::timeout, reply, &QNetworkReply::abort);
    deadline->start(deadlineMs);
}

void Client::postForm(const QString &path, const QByteArray &form,
                      const std::function<void(int, const QByteArray &)> &handler)
{
    // Without FollowRedirectsAttribute: a form, which can hold a password, is
    // for this player only. Qt reports a redirect as a finished reply without
    // an error, so the status is passed on.
    QNetworkRequest request(url(path));
    request.setHeader(QNetworkRequest::ContentTypeHeader,
                      QStringLiteral("application/x-www-form-urlencoded"));
    QNetworkReply *reply = m_nam->post(request, form);
    own(reply, m_timing.commandTimeoutMs);
    connect(reply, &QNetworkReply::finished, this, [reply, handler]() {
        reply->deleteLater();
        // A reply cut off after its status line is no answer either.
        const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool cut = reply->error() != QNetworkReply::NoError && http == 200;
        const bool answered = http && !cut;
        handler(answered ? http : 0, answered ? reply->readAll() : QByteArray());
    });
}

void Client::schedulePoll(int delayMs)
{
    if (!m_running)
        return;
    int wait = qMax(delayMs, msUntilAllowed(QStringLiteral("/Status")));
    // It still answers right after a restart was sent.
    if (m_restartTimer.isActive())
        wait = qMax(wait, m_timing.restartQuietMs - int(m_restartSentAt.elapsed()));
    m_pollTimer.start(wait);
}

void Client::pollStatus()
{
    if (!m_running || !m_statusPolling || m_statusReply || m_probing)
        return;
    if (m_availability == Updating) {
        probeSyncStatus(Updating);
        return;
    }
    const int wait = msUntilAllowed(QStringLiteral("/Status"));
    if (wait > 0) {
        m_pollTimer.start(wait);
        return;
    }
    QUrlQuery query;
    int deadline = m_timing.commandTimeoutMs;
    // Long-poll only once there is an etag to wait on.
    if (m_status.ok && !m_status.etag.isEmpty()) {
        query.addQueryItem(QStringLiteral("timeout"), QString::number(m_timing.pollTimeoutSecs));
        query.addQueryItem(QStringLiteral("etag"), m_status.etag);
        deadline = m_timing.pollTimeoutSecs * 1000 + m_timing.deadlineGraceMs;
    }
    QNetworkReply *reply = get(QStringLiteral("/Status"), encoded(query), deadline);
    m_statusReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { onStatusReply(reply); });
}

void Client::onStatusReply(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply != m_statusReply)
        return;   // cancelled
    m_statusReply = nullptr;
    // While the player updates, /SyncStatus decides (probeSyncStatus). A poll
    // aborted by setStatusPolling(false) says nothing about the player.
    if (!m_running || !m_statusPolling || m_availability == Updating)
        return;

    if (reply->error() != QNetworkReply::NoError) {
        // A 404 means no control API here; other HTTP errors (a proxy) and
        // network errors are transient.
        const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        probeSyncStatus(http == 404 ? NotAPlayer : Offline);
        return;
    }
    const Status status = parseStatus(reply->readAll());
    if (!status.ok) {
        probeSyncStatus(NotAPlayer);
        return;
    }
    succeeded();

    const bool syncChanged = status.syncStat != m_status.syncStat;
    const bool needPresets = !m_presetsFetched
            || (!status.prid.isEmpty() && status.prid != m_presetsPrid);
    const bool changed = !m_status.ok || status.etag != m_status.etag;
    // secs is outside the etag; keep the position fresh either way.
    m_status = status;
    updatePresetsVersion();
    m_statusAge.start();
    if (m_status.isPlaying())
        m_positionTimer.start();
    else
        m_positionTimer.stop();
    if (changed)
        emit statusChanged();
    emit positionChanged();
    if (syncChanged && !m_syncReply)
        fetchSyncStatus();
    if (needPresets)
        fetchPresets();
    m_queue->onStatus(m_status.pid, m_status.song, m_status.hasStreamUrl);
    if (!m_inputsFetched)
        refreshInputs();
    schedulePoll(0);
}

void Client::fetchSyncStatus()
{
    if (!m_running || m_syncReply)
        return;
    const int wait = msUntilAllowed(QStringLiteral("/SyncStatus"));
    if (wait > 0) {
        QTimer::singleShot(wait, Qt::PreciseTimer, this, &Client::fetchSyncStatus);
        return;
    }
    QNetworkReply *reply = get(QStringLiteral("/SyncStatus"), QString(), m_timing.commandTimeoutMs);
    m_syncRequestedFor = m_status.syncStat;
    m_syncReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { onSyncStatusReply(reply); });
}

void Client::onSyncStatusReply(QNetworkReply *reply)
{
    reply->deleteLater();
    if (m_syncReply == reply)
        m_syncReply = nullptr;
    if (!m_running || reply->error() != QNetworkReply::NoError)
        return;  // the status poll owns availability and retries
    const SyncStatus sync = parseSyncStatus(reply->readAll());
    if (!sync.ok) {
        if (sync.upgradeStage > 0)
            enterUpdating();
        return;
    }
    takeSyncStatus(sync);
    // The status may have moved on while this was in flight; compare with what
    // was asked for, not with the answer, which need not echo it.
    if (m_status.ok && m_status.syncStat != m_syncRequestedFor)
        fetchSyncStatus();
}

void Client::takeSyncStatus(const SyncStatus &sync)
{
    // upgradeAvailable() hides the offer on a fixed-group secondary.
    const bool secondaryChanged = sync.fixedSecondary != m_sync.fixedSecondary;
    m_sync = sync;
    // Another firmware version: the update that was started has run.
    if (m_upgradeStarted && !sync.version.isEmpty() && !m_upgradeStartFirmware.isEmpty()
            && sync.version != m_upgradeStartFirmware) {
        m_upgradeStarted = false;
        m_upgradeEvidence = false;
        setUpgradePhase(UpgradeDone);
    }
    // An offer checked on other firmware is gone, whoever updated the player,
    // until a check says otherwise. Just back, a NAD does not answer the
    // check for some 20 s (spec 006, evidence.md).
    const bool otherFirmware = !sync.version.isEmpty() && !m_upgradeCheckedOn.isEmpty()
            && sync.version != m_upgradeCheckedOn;
    if (m_upgrade.available && otherFirmware) {
        m_upgrade.available = false;
        m_upgrade.version.clear();
        emit upgradeChanged();
    } else if (secondaryChanged && m_upgrade.available) {
        emit upgradeChanged();
    }
    emit syncStatusChanged();
}

void Client::watchSyncStatus()
{
    if (!m_running || !m_syncWatch || m_syncWatchReply)
        return;
    const int wait = msUntilAllowed(QStringLiteral("/SyncStatus"));
    if (wait > 0) {
        QTimer::singleShot(wait, Qt::PreciseTimer, this, &Client::watchSyncStatus);
        return;
    }
    QUrlQuery query;
    int deadline = m_timing.commandTimeoutMs;
    // No long poll across a restart.
    if (m_sync.ok && !m_sync.etag.isEmpty() && m_availability != Updating
            && m_availability != Restarting) {
        query.addQueryItem(QStringLiteral("timeout"), QString::number(m_timing.syncPollTimeoutSecs));
        query.addQueryItem(QStringLiteral("etag"), m_sync.etag);
        deadline = m_timing.syncPollTimeoutSecs * 1000 + m_timing.deadlineGraceMs;
    }
    QNetworkReply *reply = get(QStringLiteral("/SyncStatus"), encoded(query), deadline);
    m_syncWatchReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { onSyncWatchReply(reply); });
}

void Client::onSyncWatchReply(QNetworkReply *reply)
{
    reply->deleteLater();
    if (m_syncWatchReply == reply)
        m_syncWatchReply = nullptr;
    if (!m_running || !m_syncWatch)
        return;
    const SyncStatus sync = reply->error() == QNetworkReply::NoError ? parseSyncStatus(reply->readAll())
                                                                     : SyncStatus();
    if (!sync.ok) {
        // Without a status poll, this read decides availability.
        if (!m_statusPolling)
            setAvailability(sync.upgradeStage > 0 ? Updating : Offline);
        else if (sync.upgradeStage > 0)
            enterUpdating();
        m_syncBackoffMs = m_syncBackoffMs ? qMin(m_syncBackoffMs * 2, m_timing.backoffMaxMs)
                                          : m_timing.backoffInitialMs;
        QTimer::singleShot(m_syncBackoffMs, this, &Client::watchSyncStatus);
        return;
    }
    m_syncBackoffMs = 0;
    if (!m_statusPolling)
        setAvailability(Online);
    if (!m_sync.ok || sync.etag != m_sync.etag)
        takeSyncStatus(sync);
    watchSyncStatus();
}

void Client::onCommandReply(QNetworkReply *reply, const QString &path)
{
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) {
        emit commandFailed(path, describe(reply));
        return;
    }
    const QByteArray body = reply->readAll();
    // A command can also fail with an <error> document (API 7.1).
    const QString error = parseError(body);
    if (!error.isEmpty()) {
        emit commandFailed(path, error);
        return;
    }
    // /Volume answers with the new level: show it before /SyncStatus does.
    if (path == QLatin1String("/Volume") && m_sync.ok) {
        const VolumeReply volume = parseVolume(body);
        if (volume.ok && (volume.level != m_sync.volume || volume.mute != m_sync.mute)) {
            m_sync.volume = volume.level;
            m_sync.mute = volume.mute;
            emit syncStatusChanged();
        }
    }
}

// Not in the API: an updating player answers /SyncStatus with an
// UpgradeStatusStage root, and is silent while it restarts (observed by
// azzurro; /Status is not observed then). So a plain /SyncStatus read decides
// before a failed /Status counts as `otherwise`, and while the player updates;
// no long poll is held across the restart, as in the official app.
void Client::probeSyncStatus(Availability otherwise)
{
    m_probing = true;
    fetch(QStringLiteral("/SyncStatus"), QString(), [this, otherwise](const QByteArray &body) {
        m_probing = false;
        // Without status polling, the sync watch decides availability.
        if (!m_running || !m_statusPolling)
            return;
        const SyncStatus sync = parseSyncStatus(body);
        const bool newFirmware = m_upgradeStarted && sync.ok && !sync.version.isEmpty()
                && !m_upgradeStartFirmware.isEmpty() && sync.version != m_upgradeStartFirmware;
        if (sync.upgradeStage > 0) {
            noteUpgradeEvidence(UpgradeInstalling);
            failed(Updating);
        } else if (m_availability == Updating && !sync.ok) {
            // Silent while it restarts; before any sign of an update, still
            // only a start that was sent.
            if (m_upgradeEvidence)
                noteUpgradeEvidence(UpgradeRestarting);
            failed(Updating);
        } else if (m_availability != Updating) {
            failed(otherwise);
        } else if (m_upgradeStarted && !m_upgradeEvidence && !newFirmware) {
            // This client sent the start and the player answers as before:
            // not finished without a sign of an update (azzurro,
            // upgrade_ended). Asks the check; past the bound, it is back.
            m_probing = true;
            fetchUpgradeCheck([this, sync](const UpgradeCheck &check) {
                m_probing = false;
                if (!m_running || !m_statusPolling || m_availability != Updating)
                    return;
                if (check.ok && check.inProgress) {
                    noteUpgradeEvidence(UpgradeInstalling);
                    failed(Updating);
                } else if (m_upgradeSentAt.elapsed() >= m_timing.upgradeStartBoundMs) {
                    leaveUpdating(sync);
                } else {
                    failed(Updating);
                }
            });
        } else if (!m_upgrade.inProgress) {
            leaveUpdating(sync);
        } else {
            // While the update downloads, the player still answers as a
            // player: it is back only once the check no longer says so.
            m_probing = true;
            fetchUpgradeCheck([this, sync](const UpgradeCheck &check) {
                m_probing = false;
                if (!m_running || !m_statusPolling)
                    return;
                if (check.ok && check.inProgress) {
                    noteUpgradeEvidence(UpgradeInstalling);
                    failed(Updating);
                } else {
                    m_upgrade.inProgress = false;  // or no answer: the player is back
                    leaveUpdating(sync);
                }
            });
        }
    });
}

// Back as a player: with its new firmware, or, after a start this client
// sent, without (the record stays, see takeSyncStatus).
void Client::leaveUpdating(const SyncStatus &sync)
{
    takeSyncStatus(sync);
    if (m_upgradeStarted)
        setUpgradePhase(m_upgradeEvidence ? UpgradeUnfinished : UpgradeNotStarted);
    succeeded();
    schedulePoll(0);
}

void Client::enterUpdating(bool evidence)
{
    if (evidence)
        noteUpgradeEvidence(UpgradeInstalling);
    if (m_availability == Updating)
        return;
    failed(Updating);
    if (m_statusReply)
        m_statusReply->abort();
    if (m_syncWatchReply)
        m_syncWatchReply->abort();
}

void Client::setUpgradeChecks(bool checks)
{
    if (m_upgradeChecks == checks)
        return;
    m_upgradeChecks = checks;
    updateCanFlags();
    if (!checks)
        cancelUpgradeStart();
    checkUpgrade();
}

void Client::checkUpgrade()
{
    if (!m_running || !m_statusPolling || !m_upgradeChecks || !online() || m_upgradeChecking
            || m_sync.fixedSecondary)
        return;
    fetchUpgradeCheck([this](const UpgradeCheck &check) {
        if (check.ok && check.inProgress)
            enterUpdating();
    });
}

// Asks; never starts anything. No answer, or not one, keeps what was known.
// After stop() the handler still runs, with no answer.
void Client::fetchUpgradeCheck(const std::function<void(const UpgradeCheck &)> &done,
                               int timeoutMs)
{
    m_upgradeChecking = true;
    fetch(QStringLiteral("/upgrade"), QStringLiteral("upgrade=check"), [this, done](const QByteArray &body) {
        m_upgradeChecking = false;
        if (!m_running) {
            done(UpgradeCheck());
            return;
        }
        const UpgradeCheck check = parseUpgradeCheck(body);
        takeUpgradeCheck(check);
        done(check);
    }, timeoutMs > 0 ? timeoutMs : m_timing.upgradeTimeoutMs);
}

void Client::takeUpgradeCheck(const UpgradeCheck &check)
{
    if (!check.ok)
        return;
    const bool changed = !m_upgrade.ok || check.available != m_upgrade.available
            || check.version != m_upgrade.version;
    m_upgrade = check;
    m_upgradeCheckedOn = m_sync.version;
    // "Updated" gives way to a later offer.
    if (check.available && m_upgradePhase == UpgradeDone)
        setUpgradePhase(NoUpgrade);
    if (changed)
        emit upgradeChanged();
}

bool Client::upgradeStartAllowed() const
{
    return m_running && m_statusPolling && m_upgradeChecks && online() && !m_restartAsked
            && !m_sync.fixedSecondary
            && !m_upgradeStarted;
}

void Client::startUpgrade(const QString &version)
{
    if (m_upgradePhase == UpgradeChecking || !upgradeStartAllowed()) {
        emit upgradeStartRefused();
        return;
    }
    // A check of its own, asked after the user confirmed; a cancelled start
    // (cancelUpgradeStart) ignores its answer.
    const int generation = ++m_upgradeStartGeneration;
    setUpgradePhase(UpgradeChecking);
    fetchUpgradeCheck([this, generation, version](const UpgradeCheck &check) {
        if (generation != m_upgradeStartGeneration)
            return;
        // Equality only: the release the user confirmed, nothing else.
        if (!check.ok || !check.available || check.inProgress || check.version != version
                || !upgradeStartAllowed()) {
            setUpgradePhase(NoUpgrade);
            emit upgradeStartRefused();
            if (check.ok && check.inProgress && m_running && m_statusPolling)
                enterUpdating();
            return;
        }
        sendUpgradeStart();
    });
}

// In the same turn as the test above, unpaced.
void Client::sendUpgradeStart()
{
    // The record first: nothing after this point can send a second start.
    m_upgradeStarted = true;
    m_upgradeEvidence = false;
    m_upgradeStartFirmware = m_sync.version;
    m_upgradeSentAt.start();
    setUpgradePhase(UpgradeStarting);
    // Its answer is not used: the player is followed through /SyncStatus.
    new OneShotRequest(m_host, m_port, QByteArrayLiteral("/upgrade?upgrade=this"), QByteArray(),
                       m_timing.upgradeTimeoutMs, this);
    enterUpdating(false);
}

void Client::cancelUpgradeStart()
{
    if (m_upgradePhase != UpgradeChecking)
        return;
    ++m_upgradeStartGeneration;
    setUpgradePhase(NoUpgrade);
    emit upgradeStartRefused();
}

void Client::restoreUpgradeStart(const QString &firmwareAtStart)
{
    if (m_upgradeStarted)
        return;
    m_upgradeStarted = true;
    // What the player did meanwhile is not known: an ordinary answer counts.
    m_upgradeEvidence = true;
    m_upgradeStartFirmware = firmwareAtStart;
    setUpgradePhase(UpgradeUnfinished);
}

void Client::setRestartAsked(bool asked)
{
    if (m_restartAsked == asked)
        return;
    m_restartAsked = asked;
    updateCanFlags();
}

void Client::restart()
{
    const QString path = QStringLiteral("/reboot");
    if (!canRestart()) {
        emit commandFailed(path, QStringLiteral("offline, or another request runs"));
        return;
    }
    // stop() ends what runs here: an answer after it does not count.
    const int generation = ++m_restartGeneration;
    setRestartAsked(true);
    // An update started elsewhere can still be downloading, with the player online.
    // Without an answer the restart is sent.
    fetchUpgradeCheck([this, generation, path](const UpgradeCheck &check) {
        if (generation != m_restartGeneration)
            return;
        if (!m_statusPolling) {   // another player was chosen
            setRestartAsked(false);
            return;
        }
        if (!online() || (check.ok && check.inProgress)) {
            setRestartAsked(false);
            if (check.ok && check.inProgress) {
                enterUpdating();
                emit restartRefused();
            } else {
                emit commandFailed(path, QStringLiteral("offline"));
            }
            return;
        }
        auto *request = new OneShotRequest(m_host, m_webPort, path.toLatin1(),
                                           QByteArrayLiteral("yes=1"), m_timing.commandTimeoutMs,
                                           this);
        connect(request, &OneShotRequest::answered, this,
                [this, generation](bool written, int status) {
            if (generation == m_restartGeneration)
                onRestartAnswer(written, status);
        });
    }, m_timing.commandTimeoutMs);
}

void Client::onRestartAnswer(bool written, int status)
{
    // Without an answer it may well restart.
    if (!written || (status != 0 && status != 200)) {
        setRestartAsked(false);
        emit commandFailed(QStringLiteral("/reboot"), failure(status, QString()));
        return;
    }
    // What the player still answers, and a poll it holds while it goes away, say
    // nothing about its return.
    cancelRead(m_pollTimer, m_statusReply);
    if (m_syncWatchReply)
        m_syncWatchReply->abort();
    m_restartTimer.start(m_timing.restartBoundMs);
    m_restartSentAt.start();
    failed(Offline);
    setRestartAsked(false);
}

void Client::noteUpgradeEvidence(UpgradePhase phase)
{
    if (!m_upgradeStarted)
        return;
    m_upgradeEvidence = true;
    setUpgradePhase(phase);
}

void Client::updateCanFlags()
{
    const bool idle = m_upgradePhase != UpgradeChecking;
    const bool canStart = upgradeStartAllowed() && upgradeAvailable() && idle;
    const bool canRestart = m_running && m_statusPolling && online() && !m_restartAsked && idle;
    const bool startChanged = canStart != m_canStartUpgrade;
    const bool restartChanged = canRestart != m_canRestart;
    m_canStartUpgrade = canStart;
    m_canRestart = canRestart;
    if (startChanged)
        emit canStartUpgradeChanged();
    if (restartChanged)
        emit canRestartChanged();
}

void Client::setUpgradePhase(UpgradePhase phase)
{
    if (m_upgradePhase == phase)
        return;
    m_upgradePhase = phase;
    emit upgradeStartChanged();
}

void Client::succeeded()
{
    const bool wasOnline = online();
    m_backoffMs = 0;
    setAvailability(Online);
    if (!m_sync.ok)
        fetchSyncStatus();
    if (!wasOnline)
        checkUpgrade();
}

void Client::failed(Availability availability)
{
    setAvailability(availability);
    m_positionTimer.stop();
    m_backoffMs = m_backoffMs ? qMin(m_backoffMs * 2, m_timing.backoffMaxMs) : m_timing.backoffInitialMs;
    // The etag of a player that went away is meaningless after it returns.
    const bool hadStatus = m_status.ok;
    m_status = Status();
    if (hadStatus)
        emit statusChanged();
    schedulePoll(m_backoffMs);
}

void Client::setAvailability(Availability availability)
{
    // An answer from before it went away does not end a restart.
    if (availability == Online && m_restartTimer.isActive()
            && m_restartSentAt.hasExpired(m_timing.restartQuietMs - 1))
        m_restartTimer.stop();
    // A player that starts can answer before it is one again.
    if (m_restartTimer.isActive() && (availability == Offline || availability == NotAPlayer))
        availability = Restarting;
    if (m_availability == availability)
        return;
    m_availability = availability;
    emit availabilityChanged();
}

} // namespace BluOS
