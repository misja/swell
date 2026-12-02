// SPDX-License-Identifier: MIT
#include "queuemodel.h"

#include "client.h"

#include <QTimer>

namespace BluOS {

QueueModel::QueueModel(Client *client)
    : QAbstractListModel(client)
    , m_client(client)
{
}

int QueueModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant QueueModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size()) {
        return QVariant();
    }
    const int row = index.row();
    const Row &r = m_rows.at(row);
    if (!r.loaded) {
        want(row / WindowSize);
    }
    switch (role) {
    case PositionRole:
        return row;
    case TitleRole:
        return r.entry.title;
    case ArtistRole:
        return r.entry.artist;
    case AlbumRole:
        return r.entry.album;
    case DurationRole:
        return r.entry.duration;
    case ImageRole:
        return r.image;
    case CurrentRole:
        return row == m_current;
    case LoadedRole:
        return r.loaded;
    case IdentityRole:
        return r.loaded ? r.entry.identity() : QString();
    }
    return QVariant();
}

QHash<int, QByteArray> QueueModel::roleNames() const
{
    return {
        { PositionRole, "position" },
        { TitleRole, "title" },
        { ArtistRole, "artist" },
        { AlbumRole, "album" },
        { DurationRole, "duration" },
        { ImageRole, "image" },
        { CurrentRole, "current" },
        { LoadedRole, "loaded" },
        { IdentityRole, "identity" },
    };
}

void QueueModel::setActive(bool active)
{
    if (m_active == active) {
        return;
    }
    // The queue id changes on every modification (section 5.1), so rows kept
    // while inactive stay valid until the status poll reports another id.
    m_active = active;
    emit activeChanged();
    // Also when the first read failed or was cut off while off screen.
    if (m_active && (m_stale || !m_known)) {
        reload();
    }
}

QString QueueModel::identityAt(int position) const
{
    if (position < 0 || position >= m_rows.size() || !m_rows.at(position).loaded) {
        return QString();
    }
    return m_rows.at(position).entry.identity();
}

void QueueModel::removeEntry(int position)
{
    if (position < 0 || position >= m_rows.size()) {
        return;
    }
    beginRemoveRows(QModelIndex(), position, position);
    m_rows.remove(position);
    endRemoveRows();
    // A window read sent before the delete has old positions: ignore it, and
    // ask again for what was on its way.
    const int again = m_inFlight >= 0 ? m_inFlight : m_wanted;
    ++m_generation;
    m_inFlight = -1;
    m_wanted = -1;
    m_failed.clear();
    emit loadingChanged();
    if (again >= 0 && again * WindowSize < m_rows.size()) {
        want(again);
    }
    if (m_current > position) {
        --m_current;
        emit currentChanged();
    }
    emit lengthChanged();
}

void QueueModel::moveEntry(int from, int to)
{
    if (from < 0 || to < 0 || from >= m_rows.size() || to >= m_rows.size() || from == to) {
        return;
    }
    beginMoveRows(QModelIndex(), from, from, QModelIndex(), to > from ? to + 1 : to);
    m_rows.move(from, to);
    endMoveRows();
    // As for a delete: a window read sent before has old positions.
    const int again = m_inFlight >= 0 ? m_inFlight : m_wanted;
    ++m_generation;
    m_inFlight = -1;
    m_wanted = -1;
    m_failed.clear();
    emit loadingChanged();
    if (again >= 0 && again * WindowSize < m_rows.size()) {
        want(again);
    }
    // The playing entry keeps playing; song follows it (measured, spec 009).
    int current = m_current;
    if (m_current == from) {
        current = to;
    } else if (from < m_current && to >= m_current) {
        current = m_current - 1;
    } else if (from > m_current && to <= m_current) {
        current = m_current + 1;
    }
    if (current != m_current) {
        m_current = current;
        emit currentChanged();
    }
}

void QueueModel::onStatus(const QString &pid, int song, bool streaming)
{
    if (m_holdPid) {
        // This client's own edit settles: a change is judged once it has
        // (setHoldPid). Only a song of the rows' own id fits them meanwhile.
        if (pid.isEmpty() || pid == m_pid) {
            setCurrent(song, streaming);
        }
        return;
    }
    const bool changed = isChange(pid);
    if (!pid.isEmpty()) {
        m_statusPid = pid;
    }
    if (changed) {
        setCurrent(song, streaming);
        if (m_active) {
            reload();
        } else {
            m_stale = true;
        }
        return;
    }
    // song counts in the numbering of the status pid. It fits the rows when
    // that is their id, or when it has not changed since they were read (a
    // save raises the queue id without changing it, measured, #96) and this
    // client has not edited them since.
    if (pid.isEmpty() || pid == m_pid || m_lineage.isEmpty()) {
        setCurrent(song, streaming);
    }
}

bool QueueModel::isChange(const QString &pid) const
{
    // A change of the status pid, not a difference from the rows' id: after a
    // save /Status keeps the old pid until the next play or pause (#96).
    return !pid.isEmpty() && pid != m_statusPid && !knowsPid(pid);
}

void QueueModel::setCurrent(int song, bool streaming)
{
    if (song == m_current && streaming == m_streaming) {
        return;
    }
    const int old = m_current;
    m_current = song;
    m_streaming = streaming;
    for (int row : { old, song }) {
        if (row >= 0 && row < m_rows.size()) {
            emit dataChanged(index(row), index(row), { CurrentRole });
        }
    }
    emit currentChanged();
}

void QueueModel::applyStatus()
{
    const Status &status = m_client->status();
    onStatus(status.pid, status.song, status.hasStreamUrl);
}

void QueueModel::reload()
{
    if (!m_active) {
        m_stale = true;
        return;
    }
    m_stale = false;
    m_lineage.clear();
    ++m_generation;  // replies of earlier requests are ignored
    // Taken from the first reply: the status poll may not have caught up.
    m_pid.clear();
    // The rows are read anew: a status change up to now is in them.
    if (!m_client->status().pid.isEmpty()) {
        m_statusPid = m_client->status().pid;
    }
    m_failed.clear();
    m_wanted = -1;
    m_inFlight = -1;
    m_heldWindow = -1;
    m_awaitingFirst = true;
    // The rows stay, as placeholders: the view keeps its place and its rows,
    // including a running remorse, and a placeholder cannot be removed or
    // moved (no identity). The replies fill them in.
    // Asked first: the rows on screen then ask for their window as the next
    // wish (want()), not in its place.
    request(m_current > 0 ? m_current / WindowSize : 0);
    unloadRows();
}

void QueueModel::unloadRows()
{
    if (m_rows.isEmpty()) {
        return;
    }
    for (Row &r : m_rows) {
        r = Row();
    }
    emit dataChanged(index(0), index(m_rows.size() - 1));
}

void QueueModel::resetTo(const QString &pid, int length)
{
    ++m_generation;
    m_pid = pid;
    m_lineage.clear();
    m_failed.clear();
    m_wanted = -1;
    m_inFlight = -1;
    m_stale = false;
    m_known = true;
    setLength(length);
    unloadRows();
    if (m_current >= m_rows.size()) {
        m_current = -1;
        emit currentChanged();
    }
    emit lengthChanged();
    emit loadingChanged();
    if (m_awaitingFirst) {
        m_awaitingFirst = false;
        emit reloaded();
    }
}

void QueueModel::setHoldPid(bool hold)
{
    m_holdPid = hold;
    if (hold) {
        return;
    }
    // A change the status poll reported meanwhile, if it was not ours.
    applyStatus();
    // A window read that answered with the edit's new id before it was adopted.
    if (m_heldWindow >= 0) {
        const int window = m_heldWindow;
        m_heldWindow = -1;
        want(window);
    }
}

void QueueModel::adopt(const QString &pid)
{
    if (pid.isEmpty() || pid == m_pid) {
        return;
    }
    m_lineage.append(m_pid);
    m_pid = pid;
    emit lengthChanged();
    applyStatus();
}

void QueueModel::setLength(int length)
{
    // Rows are added or removed at the end, never reset (Qt: a reset makes
    // the view drop its position and every delegate).
    const int size = qBound(0, length, MaxListLength);
    const int old = m_rows.size();
    if (size > old) {
        beginInsertRows(QModelIndex(), old, size - 1);
        m_rows.resize(size);
        endInsertRows();
    } else if (size < old) {
        beginRemoveRows(QModelIndex(), size, old - 1);
        m_rows.resize(size);
        endRemoveRows();
    } else {
        return;
    }
    emit lengthChanged();
}

bool QueueModel::windowLoaded(int window) const
{
    const int first = window * WindowSize;
    const int last = qMin(m_rows.size(), first + WindowSize);
    for (int i = first; i < last; ++i) {
        if (!m_rows.at(i).loaded) {
            return false;
        }
    }
    return true;
}

void QueueModel::want(int window) const
{
    if (!m_active || window == m_inFlight || windowLoaded(window)) {
        return;
    }
    if (m_failed.contains(window)
            && m_failed.value(window).elapsed() < m_client->timing().queueRetryMs) {
        return;
    }
    if (m_inFlight >= 0) {
        m_wanted = window;  // only the latest wish is kept
        return;
    }
    // Called from data() while the view builds delegates: send it later.
    m_inFlight = window;
    QueueModel *self = const_cast<QueueModel *>(this);
    const int generation = m_generation;
    QTimer::singleShot(0, self, [self, generation, window]() {
        if (generation == self->m_generation && self->m_inFlight == window) {
            self->request(window);
        }
    });
}

void QueueModel::request(int window)
{
    if (!m_active) {
        m_inFlight = -1;
        emit loadingChanged();
        return;
    }
    m_inFlight = window;
    emit loadingChanged();
    const int generation = m_generation;
    m_client->fetchQueueWindow(window * WindowSize, window * WindowSize + WindowSize - 1, this,
                               [this, generation, window](const Playlist &playlist) {
        onWindow(generation, window, playlist);
    });
}

void QueueModel::onWindow(int generation, int window, const Playlist &playlist)
{
    if (generation != m_generation) {
        return;  // a reply from before a reload or an edit
    }
    m_inFlight = -1;
    if (!playlist.ok) {
        m_failed[window].start();
        if (m_awaitingFirst) {
            // The first read of a (re)load is retried until it succeeds: the
            // rows on screen do not ask again. Off screen, it is read again
            // when the page shows.
            QTimer::singleShot(m_client->timing().queueRetryMs, this, [this, generation, window]() {
                if (generation != m_generation || !m_awaitingFirst || m_inFlight >= 0) {
                    return;
                }
                if (m_active) {
                    request(window);
                } else {
                    m_stale = true;
                }
            });
        }
    } else if (!m_pid.isEmpty() && !playlist.id.isEmpty() && playlist.id != m_pid) {
        // Not the rows' version of the queue. While this client's own edit
        // settles it is the edit's new id: ask again once adopted. Otherwise
        // read the queue again; a save changes the id without a status pid
        // change (#96), so no status reply would.
        if (m_holdPid) {
            m_heldWindow = window;
        } else {
            reload();
            return;
        }
    } else {
        if (m_pid.isEmpty()) {
            m_pid = playlist.id;
        }
        m_failed.remove(window);
        const bool wasKnown = m_known;
        m_known = true;
        if (qBound(0, playlist.length, MaxListLength) != m_rows.size()) {
            setLength(playlist.length);
        } else if (!wasKnown) {
            emit lengthChanged();
        }
        int first = -1;
        int last = -1;
        for (const QueueEntry &e : playlist.songs) {
            if (e.position < 0 || e.position >= m_rows.size()) {
                continue;
            }
            Row &r = m_rows[e.position];
            r.loaded = true;
            r.entry = e;
            r.image = m_client->resolveImage(e.image);
            first = first < 0 ? e.position : qMin(first, e.position);
            last = qMax(last, e.position);
        }
        if (first >= 0) {
            emit dataChanged(index(first), index(last));
        }
        if (!windowLoaded(window)) {
            m_failed[window].start();  // rows missing from the reply: not again at once
        }
    }
    emit loadingChanged();
    if (m_awaitingFirst && playlist.ok) {
        m_awaitingFirst = false;
        emit reloaded();
    }
    if (m_wanted >= 0) {
        const int next = m_wanted;
        m_wanted = -1;
        want(next);
    }
}

} // namespace BluOS
