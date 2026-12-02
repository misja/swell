// SPDX-License-Identifier: MIT
// QueueModel and the client's queue commands against the in-process
// FakePlayer, with a synthetic queue that /Delete and /Clear really change.
#include <QtTest>
#include <QNetworkAccessManager>

#include "client.h"
#include "fakeplayer.h"
#include "queuemodel.h"

using namespace BluOS;

class TstQueue : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void loadsTheCurrentWindowFirst();
    void pidChangeReloads();
    void lengthChangeResizes();
    void inactiveLoadsNothingThenReloadsWhenStale();
    void reopeningAnUnchangedQueueKeepsTheRows();
    void firstReadFailedWhileOffScreenIsRetriedOnReopen();
    void failedReadIsRetried();
    void aReplyWithAnotherIdReloads();
    void aRefreshKeepsTheRows();
    void aRefreshAfterAnInsertAtTheTop();
    void aFailedFirstReadOfARefreshIsRetried();
    void clearDoesNotResetTheModel();
    void aRefreshReloadsTheRowsInView();
    void aFirstReadFailingTwiceIsRetriedAgain();
    void aRefreshFailingTwiceIsRetriedAgain();
    void clearReadsNothingAfterwards();
    void aSavedQueueWithAllRowsLoadedIsKept();
    void startedDuringASaveLagDoesNotReloadAgain();
    void ownSaveSendsTheNameEncoded();
    void removeAndMoveAfterAnOwnSaveAreSent();
    void ownSaveOfALongQueue();
    void ownSaveEncodesEveryReservedCharacter();
    void clearDuringAnOwnSave();
    void deleteUrlIsSentAsGiven();
    void aFailedSaveIsReported();
    void noSaveWhileAnEditRuns();
    void playlistNamesAreRead();
    void aWindowReadAfterASaveReloadsOnce();
    void aWindowDroppedDuringAnOwnEditLoadsAfterIt();
    void aChangeDuringAnOwnEditIsHandledAfterIt();
    void clearDuringASaveLag();
    void inactiveDuringASaveLag();
    void failedAdoptionDuringASaveLagReloadsOnce();
    void staleRemoveIsRefused();
    void removalByAnotherControllerIsRefused();
    void twoRemovesRunOneAfterTheOther();
    void removesStillRunAfterLeavingThePage();
    void secondRemoveUsesTheShiftedRow();
    void ownDeletesDoNotReloadTheList();
    void ownDeletesWithAnUnchangedId();
    void statusBeforeTheDeleteReply();
    void foreignChangeAfterOwnDeleteReloads();
    void aReportedLengthIsBounded();
    void removeAfterClearIsRefused();
    void currentMarkerAcrossOwnDelete();
    void noRepeatedReloadDuringTheFirstRead();
    void duplicateTrackRemovesTheChosenRow();
    void removingTheCurrentEntry();
    void failedDeleteIsReportedAndDoesNotBlock();
    void failedClearIsReported();
    void clearReplyEmptiesTheList();
    void playFromSendsId();
    void shuffleAndRepeatFollowTheStatus();
    void pausedFollowsTheState();
    void seekIsSentWithinTheTrack();
    void shuffleReordersAfterTheCurrentEntryAndReloads();
    void shuffleOffRestoresTheOrder();
    void repeatKeepsTheQueue();
    void twoTapsBeforeTheStatusSendTheSameValue();
    void failedShuffleIsReported();
    void moveSendsOneMoveAndAdoptsTheId();
    void moveOfTheCurrentEntryKeepsTheMarker();
    void moveWithAStaleIdIsRefused();
    void moveAfterAnotherControllerIsRefused();
    void moveWhileARemoveRunsIsRefused();
    void moveToTheSamePlaceSendsNothing();
    void failedMoveLeavesTheRows();
    void moveAdoptMismatchReloads();
    void moveEntryDiscardsAWindowInFlight();
    void moveWhileOfflineIsRefused();
    void secondMoveWhileOneRunsIsRefused();
    void removeDuringAMoveRunsAfterIt();

private:
    void startClient();
    void setStatus(int song);
    void saved();
    QByteArray playlistState() const;
    QString title(int row);
    void showRows(int first, int last);

    QNetworkAccessManager *m_nam = nullptr;
    FakePlayer *m_player = nullptr;
    Client *m_client = nullptr;
    QStringList m_queue;   // the player's queue: titles by position
    int m_pid = 7;
    qint64 m_reportedLength = -1;   // a length other than the queue's, when set
    int m_etag = 0;
    bool m_bumpOnDelete = true;
    int m_song = 0;
    bool m_shuffle = false;
    int m_repeat = 0;
    QStringList m_unshuffled;   // the order to restore when shuffle goes off
    bool m_failShuffle = false;
    bool m_failMove = false;
    bool m_moveAlsoDeletes = false;   // another controller removes entry 0 meanwhile
    QStringList m_playlists;   // the player's playlists by name
};

void TstQueue::init()
{
    m_nam = new QNetworkAccessManager(this);
    m_player = new FakePlayer(this);
    QVERIFY(m_player->listen());
    m_queue.clear();
    for (int i = 0; i < 300; ++i)
        m_queue << QStringLiteral("Track %1").arg(i);
    m_pid = 7;
    m_reportedLength = -1;
    m_bumpOnDelete = true;
    m_player->serve(QStringLiteral("/SyncStatus"), "<SyncStatus etag=\"s\" syncStat=\"s\" name=\"Den\" volume=\"20\"/>");
    m_player->handle(QStringLiteral("/Playlist"), [this](const QUrlQuery &q) {
        const int start = q.queryItemValue(QStringLiteral("start")).toInt();
        const int end = q.queryItemValue(QStringLiteral("end")).toInt();
        const QByteArray length = m_reportedLength >= 0 ? QByteArray::number(m_reportedLength)
                                                        : QByteArray::number(m_queue.size());
        QByteArray xml = "<playlist length=\"" + length + "\" id=\""
                + QByteArray::number(m_pid) + "\">";
        for (int i = start; i <= end && i < m_queue.size(); ++i) {
            xml += "<song id=\"" + QByteArray::number(i) + "\" songid=\"S:" + m_queue.at(i).toUtf8()
                    + "\"><title>" + m_queue.at(i).toUtf8() + "</title><art>Nobody</art><alb>Invented</alb>"
                      "<time>200</time></song>";
        }
        return xml + "</playlist>";
    });
    // /Delete as measured (spec 002): the id rises. The status pid follows
    // within 1-3 s on the NAD (#96); here only when a test calls setStatus().
    m_player->handle(QStringLiteral("/Delete"), [this](const QUrlQuery &q) {
        const int id = q.queryItemValue(QStringLiteral("id")).toInt();
        if (id >= 0 && id < m_queue.size())
            m_queue.removeAt(id);
        if (m_bumpOnDelete)
            ++m_pid;   // the queue id changes on every modification (section 5.1)
        return "<deleted>" + QByteArray::number(id) + "</deleted>";
    });
    // /Save and /Playlists as measured on the NAD C 379 (spec 010,
    // 2026-11-28 and 2026-11-30): a save raises the queue id and keeps the
    // status (saved(), #96); a name already stored is replaced; an empty
    // name is <error>No name</error>. Names are compared exactly. Not
    // modelled: leading and trailing spaces (not told apart on the player).
    m_playlists.clear();
    m_player->handle(QStringLiteral("/Save"), [this](const QUrlQuery &q) -> QByteArray {
        const QString name = q.queryItemValue(QStringLiteral("name"), QUrl::FullyDecoded);
        if (name.isEmpty())
            return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<error>No name</error>";
        if (!m_playlists.contains(name))
            m_playlists << name;
        saved();
        return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<saved><entries>"
                + QByteArray::number(m_queue.size()) + "</entries></saved>";
    });
    m_player->handle(QStringLiteral("/Playlists"), [this](const QUrlQuery &) -> QByteArray {
        QByteArray xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<playlists service=\"BluOS\">";
        for (const QString &name : m_playlists)
            xml += "<name image=\"/Artwork?service=LocalMusic&amp;fn=x\">" + name.toHtmlEscaped().toUtf8() + "</name>";
        return xml + "</playlists>";
    });
    m_player->handle(QStringLiteral("/Clear"), [this](const QUrlQuery &) {
        m_queue.clear();
        ++m_pid;
        return "<playlist modified=\"0\" length=\"0\" id=\"" + QByteArray::number(m_pid) + "\"/>";
    });
    m_player->serve(QStringLiteral("/Play"), "<state>play</state>");
    m_shuffle = false;
    m_repeat = 0;
    m_unshuffled.clear();
    m_failShuffle = false;
    m_failMove = false;
    m_moveAlsoDeletes = false;
    // /Move as measured on the NAD C 379 (spec 009, evidence.md): new is the
    // destination; the id rises by one, also for new == old; out of range
    // nothing changes and the id stays; the reply is <moved>moved</moved>
    // either way; song follows the playing entry. Invented: the failure.
    m_player->handle(QStringLiteral("/Move"), [this](const QUrlQuery &q) -> QByteArray {
        if (m_failMove)
            return "<error>invented failure</error>";
        const int to = q.queryItemValue(QStringLiteral("new")).toInt();
        const int from = q.queryItemValue(QStringLiteral("old")).toInt();
        if (from >= 0 && to >= 0 && from < m_queue.size() && to < m_queue.size()) {
            m_queue.move(from, to);
            int song = m_song;
            if (m_song == from)
                song = to;
            else if (from < m_song && to >= m_song)
                --song;
            else if (from > m_song && to <= m_song)
                ++song;
            ++m_pid;
            if (m_moveAlsoDeletes) {
                m_queue.removeFirst();
                ++m_pid;
            }
            setStatus(song);
        }
        return "<?xml version=\"1.0\" encoding=\"UTF-8\"?><moved>moved</moved>";
    });
    // /Shuffle and /Repeat as measured on the NAD C 379 (spec 009, evidence.md):
    // shuffle on reorders only the entries after the current one and gives a
    // new id; on again changes nothing; off restores the order from before the
    // shuffle (moves made meanwhile are dropped) with a new id. Repeat keeps
    // the id. The shuffled order itself is the double's own (the tail
    // reversed). Invented: shuffle off while not shuffled changes nothing.
    m_player->handle(QStringLiteral("/Shuffle"), [this](const QUrlQuery &q) -> QByteArray {
        if (m_failShuffle)
            return "<error>invented failure</error>";
        const bool on = q.queryItemValue(QStringLiteral("state")) == QLatin1String("1");
        if (on && !m_shuffle) {
            m_unshuffled = m_queue;
            const QStringList tail = m_queue.mid(m_song + 1);
            m_queue = m_queue.mid(0, m_song + 1);
            for (int i = tail.size() - 1; i >= 0; --i)
                m_queue << tail.at(i);
            m_shuffle = true;
            ++m_pid;
            setStatus(m_song);
        } else if (!on && m_shuffle) {
            m_queue = m_unshuffled;
            m_shuffle = false;
            ++m_pid;
            setStatus(m_song);
        }
        return "<playlist length=\"" + QByteArray::number(m_queue.size()) + "\" id=\""
                + QByteArray::number(m_pid) + "\"" + playlistState() + "/>";
    });
    m_player->handle(QStringLiteral("/Repeat"), [this](const QUrlQuery &q) -> QByteArray {
        m_repeat = q.queryItemValue(QStringLiteral("state")).toInt();
        setStatus(m_song);
        return "<playlist length=\"" + QByteArray::number(m_queue.size()) + "\" id=\""
                + QByteArray::number(m_pid) + "\"" + playlistState() + "/>";
    });
    setStatus(0);
}

QByteArray TstQueue::playlistState() const
{
    return " shuffle=\"" + QByteArray::number(m_shuffle ? 1 : 0) + "\" repeat=\""
            + QByteArray::number(m_repeat) + "\"";
}

void TstQueue::cleanup()
{
    delete m_client;
    m_client = nullptr;
    delete m_player;
    m_player = nullptr;
    delete m_nam;
    m_nam = nullptr;
}

void TstQueue::setStatus(int song)
{
    m_song = song;
    m_player->setStatus("<status etag=\"e" + QByteArray::number(++m_etag) + "\"><state>play</state><pid>"
                        + QByteArray::number(m_pid) + "</pid><song>" + QByteArray::number(song)
                        + "</song><shuffle>" + QByteArray::number(m_shuffle ? 1 : 0) + "</shuffle><repeat>"
                        + QByteArray::number(m_repeat) + "</repeat></status>");
}

// A save by any controller, as measured on the NAD C 379 (#96, 2026-11-30):
// the queue id rises; /Status keeps its pid and etag until the next play or
// pause (setStatus() here). Not measured: whether a skip or volume change
// brings it too.
void TstQueue::saved()
{
    ++m_pid;
}

void TstQueue::startClient()
{
    m_client = new Client(m_nam, QStringLiteral("127.0.0.1"), m_player->port());
    Client::Timing t;
    t.pollTimeoutSecs = 1;
    t.deadlineGraceMs = 2000;
    t.commandTimeoutMs = 3000;
    t.readTimeoutMs = 3000;
    t.queueRetryMs = 500;
    t.minIntervalMs = 200;
    t.backoffInitialMs = 200;
    t.backoffMaxMs = 400;
    m_client->setTiming(t);
    m_client->start();
    QTRY_VERIFY(m_client->online());
}

QString TstQueue::title(int row)
{
    QueueModel *q = m_client->queue();
    return q->data(q->index(row), QueueModel::TitleRole).toString();
}

void TstQueue::loadsTheCurrentWindowFirst()
{
    setStatus(170);
    startClient();
    QueueModel *q = m_client->queue();
    QTRY_COMPARE(q->currentIndex(), 170);
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    QTRY_COMPARE(title(170), QStringLiteral("Track 170"));
    const auto reads = m_player->requests(QStringLiteral("/Playlist"));
    QCOMPARE(reads.first().target, QByteArray("/Playlist?start=150&end=199"));
    QCOMPARE(q->data(q->index(170), QueueModel::CurrentRole).toBool(), true);
    // An unloaded row is a placeholder until its window arrives.
    QCOMPARE(q->data(q->index(10), QueueModel::LoadedRole).toBool(), false);
    QTRY_COMPARE(title(10), QStringLiteral("Track 10"));
}

void TstQueue::pidChangeReloads()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    m_queue = QStringList({ QStringLiteral("New A"), QStringLiteral("New B") });
    ++m_pid;
    setStatus(0);
    QTRY_COMPARE(q->length(), 2);
    QCOMPARE(q->pid(), QString::number(m_pid));
    QTRY_COMPARE(title(1), QStringLiteral("New B"));
}

void TstQueue::lengthChangeResizes()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    // The queue grows under the same id (another controller added tracks).
    m_queue << QStringLiteral("Extra");
    q->data(q->index(120), QueueModel::TitleRole);  // ask for another window
    QTRY_COMPARE(q->length(), 301);
}

void TstQueue::inactiveLoadsNothingThenReloadsWhenStale()
{
    startClient();
    QueueModel *q = m_client->queue();
    QTest::qWait(500);
    QCOMPARE(m_player->requests(QStringLiteral("/Playlist")).size(), 0);
    ++m_pid;
    setStatus(0);
    QTest::qWait(500);
    QCOMPARE(m_player->requests(QStringLiteral("/Playlist")).size(), 0);
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    QCOMPARE(q->pid(), QString::number(m_pid));
}

void TstQueue::reopeningAnUnchangedQueueKeepsTheRows()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    QTRY_VERIFY(!q->loading());
    const int reads = m_player->requests(QStringLiteral("/Playlist")).size();
    QSignalSpy refreshes(q, &QueueModel::reloaded);
    q->setActive(false);
    setStatus(1);   // the track changes, the queue does not
    QTRY_COMPARE(q->currentIndex(), 1);
    q->setActive(true);
    QTest::qWait(400);
    QCOMPARE(refreshes.size(), 0);
    QCOMPARE(title(3), QStringLiteral("Track 3"));
    QCOMPARE(m_player->requests(QStringLiteral("/Playlist")).size(), reads);
}

void TstQueue::firstReadFailedWhileOffScreenIsRetriedOnReopen()
{
    m_player->failWith(QStringLiteral("/Playlist"), 503);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    q->setActive(false);   // left during the first read (or a cancelled swipe)
    QTRY_VERIFY(m_player->requests(QStringLiteral("/Playlist")).size() >= 1);
    QTRY_VERIFY(!q->loading());
    QTest::qWait(800);     // past the retry interval, which skips while inactive
    m_player->stopFailing(QStringLiteral("/Playlist"));
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
}

void TstQueue::failedReadIsRetried()
{
    m_player->failWith(QStringLiteral("/Playlist"), 503);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_VERIFY(m_player->requests(QStringLiteral("/Playlist")).size() >= 1);
    QTRY_VERIFY(!q->loading());
    QCOMPARE(q->length(), 0);
    QVERIFY(!q->known());   // not shown as an empty queue
    m_player->stopFailing(QStringLiteral("/Playlist"));
    // The first window is retried by itself.
    QTRY_COMPARE(q->length(), 300);
    QVERIFY(q->known());
}

void TstQueue::aReplyWithAnotherIdReloads()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    QTRY_VERIFY(!q->loading());
    // The queue is replaced while a window read is under way; the reply
    // already carries the new id before the status poll tells.
    m_player->delay(QStringLiteral("/Playlist"), 300);
    q->data(q->index(120), QueueModel::TitleRole);
    m_queue = QStringList({ QStringLiteral("New A") });
    ++m_pid;
    QTRY_COMPARE(q->length(), 1);
    QCOMPARE(q->pid(), QString::number(m_pid));
    QSignalSpy reloads(q, &QueueModel::reloaded);
    setStatus(0);   // the poll reports the id the rows already have
    QTest::qWait(600);
    QCOMPARE(reloads.size(), 0);
}

void TstQueue::aRefreshKeepsTheRows()
{
    setStatus(3);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    QTRY_VERIFY(!q->loading());
    QSignalSpy resets(q, &QAbstractItemModel::modelReset);
    QSignalSpy removed(q, &QAbstractItemModel::rowsRemoved);
    // Another controller changes the queue; playback moves to entry 5.
    m_queue[4] = QStringLiteral("Changed");
    ++m_pid;
    m_player->delay(QStringLiteral("/Playlist"), 300);
    setStatus(5);
    // During the read: the same rows, as placeholders, the queue still known.
    QTRY_COMPARE(q->data(q->index(4), QueueModel::LoadedRole).toBool(), false);
    QCOMPARE(q->rowCount(), 300);
    QVERIFY(q->known());
    QCOMPARE(q->identityAt(4), QString());
    // The marker moved at once.
    QCOMPARE(q->currentIndex(), 5);
    QCOMPARE(q->data(q->index(5), QueueModel::CurrentRole).toBool(), true);
    QCOMPARE(q->data(q->index(3), QueueModel::CurrentRole).toBool(), false);
    QTRY_COMPARE(title(4), QStringLiteral("Changed"));
    QCOMPARE(q->currentIndex(), 5);
    QCOMPARE(resets.size(), 0);
    QCOMPARE(removed.size(), 0);
}

void TstQueue::aRefreshAfterAnInsertAtTheTop()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    QSignalSpy resets(q, &QAbstractItemModel::modelReset);
    QSignalSpy inserted(q, &QAbstractItemModel::rowsInserted);
    m_queue.prepend(QStringLiteral("Foreign"));
    ++m_pid;
    setStatus(1);
    QTRY_COMPARE(q->length(), 301);
    QTRY_COMPARE(title(0), QStringLiteral("Foreign"));
    QTRY_COMPARE(title(4), QStringLiteral("Track 3"));
    // The new row came at the end; every row was read again.
    QCOMPARE(inserted.size(), 1);
    QCOMPARE(inserted.first().at(1).toInt(), 300);
    QCOMPARE(resets.size(), 0);
}

void TstQueue::aFailedFirstReadOfARefreshIsRetried()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    QTRY_VERIFY(!q->loading());
    m_player->failWith(QStringLiteral("/Playlist"), 503);
    m_queue[3] = QStringLiteral("Changed");
    ++m_pid;
    const int reads = m_player->requests(QStringLiteral("/Playlist")).size();
    setStatus(0);
    QTRY_VERIFY(m_player->requests(QStringLiteral("/Playlist")).size() > reads);
    QTRY_VERIFY(!q->loading());
    // identityAt() looks without asking, as rows already on screen do.
    QCOMPARE(q->identityAt(3), QString());
    QVERIFY(q->known());
    m_player->stopFailing(QStringLiteral("/Playlist"));
    // Nothing on screen asks again: the model retries by itself.
    QTRY_VERIFY_WITH_TIMEOUT(!q->identityAt(3).isEmpty(), 5000);
    QCOMPARE(title(3), QStringLiteral("Changed"));
}

void TstQueue::clearDoesNotResetTheModel()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    QSignalSpy resets(q, &QAbstractItemModel::modelReset);
    QSignalSpy removed(q, &QAbstractItemModel::rowsRemoved);
    m_client->clearQueue();
    QTRY_COMPARE(q->length(), 0);
    QCOMPARE(q->rowCount(), 0);
    QCOMPARE(removed.size(), 1);
    QCOMPARE(resets.size(), 0);
    QVERIFY(q->known());
}

// Asks for rows first..last the way a view does: again when they change.
void TstQueue::showRows(int first, int last)
{
    QueueModel *q = m_client->queue();
    connect(q, &QAbstractItemModel::dataChanged, this,
            [q, first, last](const QModelIndex &from, const QModelIndex &to) {
        for (int r = qMax(first, from.row()); r <= qMin(last, to.row()); ++r)
            q->data(q->index(r), QueueModel::TitleRole);
    });
    for (int r = first; r <= last && r < q->rowCount(); ++r)
        q->data(q->index(r), QueueModel::TitleRole);
}

void TstQueue::aRefreshReloadsTheRowsInView()
{
    setStatus(0);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    // The user looks at rows far from the playing entry.
    showRows(150, 159);
    QTRY_COMPARE(q->identityAt(155), QStringLiteral("S:Track 155|Track 155"));
    QTRY_VERIFY(!q->loading());
    m_queue[155] = QStringLiteral("Changed");
    ++m_pid;
    setStatus(0);
    QTRY_COMPARE_WITH_TIMEOUT(q->identityAt(155), QStringLiteral("S:Changed|Changed"), 3000);
}

void TstQueue::aFirstReadFailingTwiceIsRetriedAgain()
{
    m_player->failWith(QStringLiteral("/Playlist"), 503);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_VERIFY_WITH_TIMEOUT(m_player->requests(QStringLiteral("/Playlist")).size() >= 3, 5000);
    m_player->stopFailing(QStringLiteral("/Playlist"));
    QTRY_COMPARE_WITH_TIMEOUT(q->length(), 300, 3000);
    QVERIFY(q->known());
}

void TstQueue::aRefreshFailingTwiceIsRetriedAgain()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    QTRY_VERIFY(!q->loading());
    m_player->failWith(QStringLiteral("/Playlist"), 503);
    m_queue[3] = QStringLiteral("Changed");
    ++m_pid;
    const int reads = m_player->requests(QStringLiteral("/Playlist")).size();
    setStatus(0);
    QTRY_VERIFY_WITH_TIMEOUT(m_player->requests(QStringLiteral("/Playlist")).size() >= reads + 3, 5000);
    m_player->stopFailing(QStringLiteral("/Playlist"));
    QTRY_COMPARE_WITH_TIMEOUT(q->identityAt(3), QStringLiteral("S:Changed|Changed"), 3000);
}

void TstQueue::clearReadsNothingAfterwards()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    showRows(0, 9);
    QTRY_VERIFY(!q->loading());
    const int reads = m_player->requests(QStringLiteral("/Playlist")).size();
    m_client->clearQueue();
    QTRY_COMPARE(q->length(), 0);
    QTest::qWait(600);
    QCOMPARE(m_player->requests(QStringLiteral("/Playlist")).size(), reads);
}

void TstQueue::aSavedQueueWithAllRowsLoadedIsKept()
{
    m_queue = m_queue.mid(0, 8);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(7), QStringLiteral("Track 7"));
    QTRY_VERIFY(!q->loading());
    QSignalSpy refreshes(q, &QueueModel::reloaded);
    const int reads = m_player->requests(QStringLiteral("/Playlist")).size();
    saved();
    QTest::qWait(3500);   // three long-poll timeouts with the same status
    QCOMPARE(m_player->requests(QStringLiteral("/Playlist")).size(), reads);
    QCOMPARE(refreshes.size(), 0);
    QCOMPARE(q->currentIndex(), 0);
    setStatus(0);   // play or pause: the status takes the new id
    QTRY_COMPARE(q->pid(), QString::number(m_pid));
    QTest::qWait(600);
    QVERIFY(m_player->requests(QStringLiteral("/Playlist")).size() <= reads + 1);
}

// The name as the dialog gives it, percent-encoded (spec 010, AC 5).
void TstQueue::ownSaveSendsTheNameEncoded()
{
    m_queue = m_queue.mid(0, 8);
    startClient();
    QSignalSpy savedAs(m_client, &Client::queueSaved);
    const QString name = QString::fromUtf8("A & B #1 \xc3\xa9");
    m_client->saveQueue(name);
    QTRY_COMPARE(savedAs.size(), 1);
    QCOMPARE(savedAs.first().first().toString(), name);
    const QList<FakePlayer::Request> saves = m_player->requests(QStringLiteral("/Save"));
    QCOMPARE(saves.size(), 1);
    QCOMPARE(saves.first().target, QByteArray("/Save?name=A%20%26%20B%20%231%20%C3%A9"));
    QCOMPARE(m_playlists, QStringList({ name }));
}

// After its own save the client adopts the new id, so a remove and a move
// right after it are sent, not refused (spec 010; the status keeps its pid).
void TstQueue::removeAndMoveAfterAnOwnSaveAreSent()
{
    m_queue = m_queue.mid(0, 8);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(7), QStringLiteral("Track 7"));
    QTRY_VERIFY(!q->loading());
    QSignalSpy refreshes(q, &QueueModel::reloaded);
    m_client->saveQueue(QStringLiteral("Mine"));
    QTRY_COMPARE(q->pid(), QString::number(m_pid));
    QTRY_VERIFY(!m_client->queueEditing());
    QCOMPARE(refreshes.size(), 0);
    QSignalSpy removeRefused(m_client, &Client::removeRefused);
    m_client->removeQueueEntry(3, q->pid(), q->identityAt(3));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 1);
    QTRY_VERIFY(!m_client->queueEditing());
    QCOMPARE(removeRefused.size(), 0);
    QSignalSpy moveRefused(m_client, &Client::moveRefused);
    m_client->moveQueueEntry(3, 1, q->pid(), q->identityAt(3));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Move")).size(), 1);
    QCOMPARE(moveRefused.size(), 0);
}

// A queue longer than the rows read: the id is adopted all the same.
void TstQueue::ownSaveOfALongQueue()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    QTRY_VERIFY(!q->loading());
    m_client->saveQueue(QStringLiteral("Long"));
    QTRY_COMPARE(q->pid(), QString::number(m_pid));
    QTRY_VERIFY(!m_client->queueEditing());
    m_client->removeQueueEntry(3, q->pid(), q->identityAt(3));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 1);
}

// + and % percent-encoded too, as for preset names: + would otherwise go
// out as is (QUrlQuery), and the player writes + for a space in its own
// URLs (measured, spec 010).
void TstQueue::ownSaveEncodesEveryReservedCharacter()
{
    m_queue = m_queue.mid(0, 8);
    startClient();
    QSignalSpy savedAs(m_client, &Client::queueSaved);
    const QString name = QStringLiteral("C++ 100% %41");
    m_client->saveQueue(name);
    QTRY_COMPARE(savedAs.size(), 1);
    QCOMPARE(m_player->requests(QStringLiteral("/Save")).first().target,
             QByteArray("/Save?name=C%2B%2B%20100%25%20%2541"));
    QCOMPARE(m_playlists, QStringList({ name }));
}

// A clear while the save is in flight: the rows follow the clear, and the
// edit ends.
void TstQueue::clearDuringAnOwnSave()
{
    m_queue = m_queue.mid(0, 8);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(7), QStringLiteral("Track 7"));
    QTRY_VERIFY(!q->loading());
    m_player->delay(QStringLiteral("/Save"), 800);
    m_client->saveQueue(QStringLiteral("Mine"));
    QTRY_VERIFY(m_client->queueEditing());
    m_client->clearQueue();
    QTRY_COMPARE(q->length(), 0);
    QTRY_VERIFY(!m_client->queueEditing());
    QTest::qWait(600);
    QCOMPARE(q->length(), 0);
    QCOMPARE(q->pid(), QString::number(m_pid));
}

// A playlist's delete goes out as the player gave it (spec 010, AC 5).
void TstQueue::deleteUrlIsSentAsGiven()
{
    startClient();
    QSignalSpy done(m_client, &Client::actionDone);
    // A playlist delete's answer as measured: <deleted><name></deleted>.
    m_player->handle(QStringLiteral("/Delete"), [](const QUrlQuery &) -> QByteArray {
        return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<deleted>A &amp; B #1</deleted>";
    });
    m_client->runAction(QStringLiteral("/Delete?name=A+%26+B+%231&service=BluOS"), QStringLiteral("delete"));
    QTRY_COMPARE(done.size(), 1);
    QCOMPARE(done.first().first().toString(), QStringLiteral("delete"));
    QCOMPARE(m_player->requests(QStringLiteral("/Delete")).first().target,
             QByteArray("/Delete?name=A+%26+B+%231&service=BluOS"));
}

void TstQueue::aFailedSaveIsReported()
{
    m_queue = m_queue.mid(0, 8);
    startClient();
    QSignalSpy failed(m_client, &Client::commandFailed);
    QSignalSpy savedAs(m_client, &Client::queueSaved);
    m_client->saveQueue(QString());   // the dialog never sends this; the player's answer
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.first().first().toString(), QStringLiteral("/Save"));
    QCOMPARE(savedAs.size(), 0);
    QVERIFY(!m_client->queueEditing());
    m_player->failWith(QStringLiteral("/Save"), 500);   // invented: an HTTP failure
    m_client->saveQueue(QStringLiteral("Mine"));
    QTRY_COMPARE(failed.size(), 2);
    QVERIFY(!m_client->queueEditing());
    QVERIFY(m_playlists.isEmpty());
}

void TstQueue::noSaveWhileAnEditRuns()
{
    m_queue = m_queue.mid(0, 8);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(7), QStringLiteral("Track 7"));
    m_player->delay(QStringLiteral("/Delete"), 1000);
    m_client->removeQueueEntry(3, q->pid(), q->identityAt(3));
    QTRY_VERIFY(m_client->queueEditing());
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->saveQueue(QStringLiteral("Mine"));
    QCOMPARE(failed.size(), 1);
    QCOMPARE(failed.first().first().toString(), QStringLiteral("/Save"));
    QTest::qWait(300);
    QCOMPARE(m_player->requests(QStringLiteral("/Save")).size(), 0);
}

void TstQueue::playlistNamesAreRead()
{
    m_playlists = QStringList({ QString::fromUtf8("A & B #1 \xc3\xa9"), QStringLiteral("Second") });
    startClient();
    QSignalSpy changed(m_client, &Client::playlistNamesChanged);
    m_client->refreshPlaylistNames();
    QTRY_COMPARE(m_client->playlistNames(), m_playlists);
    QCOMPARE(changed.size(), 1);
    // A failed read: no names, so no warning (spec 010).
    m_player->failWith(QStringLiteral("/Playlists"), 500);   // invented: an HTTP failure
    QTest::qWait(1100);   // one read per second per resource
    m_client->refreshPlaylistNames();
    QTRY_VERIFY(m_client->playlistNames().isEmpty());
}

void TstQueue::startedDuringASaveLagDoesNotReloadAgain()
{
    setStatus(5);
    saved();   // the app starts while the status still has the old pid
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    QTRY_VERIFY(!q->loading());
    QCOMPARE(q->pid(), QString::number(m_pid));
    QSignalSpy reloads(q, &QueueModel::reloaded);
    const int reads = m_player->requests(QStringLiteral("/Playlist")).size();
    QTest::qWait(3500);   // three long-poll timeouts
    QCOMPARE(reloads.size(), 0);
    QCOMPARE(m_player->requests(QStringLiteral("/Playlist")).size(), reads);
    QCOMPARE(q->currentIndex(), 5);
    QSignalSpy refused(m_client, &Client::removeRefused);
    m_client->removeQueueEntry(3, q->pid(), q->identityAt(3));
    QTRY_COMPARE(q->length(), 299);
    QCOMPARE(refused.size(), 0);
    // The status still names the queue from before the save, numbered before
    // the delete: its song does not move the marker back.
    QTest::qWait(1500);
    QCOMPARE(q->currentIndex(), 4);
    QCOMPARE(reloads.size(), 0);
}

void TstQueue::clearDuringASaveLag()
{
    setStatus(5);
    saved();
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    QTRY_VERIFY(!q->loading());
    QSignalSpy reloads(q, &QueueModel::reloaded);
    m_client->clearQueue();
    QTRY_COMPARE(q->length(), 0);
    QCOMPARE(q->currentIndex(), -1);
    const int reads = m_player->requests(QStringLiteral("/Playlist")).size();
    setStatus(0);   // the status reports the cleared queue
    QTest::qWait(1500);
    QCOMPARE(m_player->requests(QStringLiteral("/Playlist")).size(), reads);
    QCOMPARE(reloads.size(), 0);
}

void TstQueue::inactiveDuringASaveLag()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    QTRY_VERIFY(!q->loading());
    q->setActive(false);
    saved();
    QTest::qWait(1500);
    const int reads = m_player->requests(QStringLiteral("/Playlist")).size();
    QSignalSpy refreshes(q, &QueueModel::reloaded);
    q->setActive(true);
    QTest::qWait(1500);
    QCOMPARE(m_player->requests(QStringLiteral("/Playlist")).size(), reads);
    QCOMPARE(refreshes.size(), 0);
}

void TstQueue::failedAdoptionDuringASaveLagReloadsOnce()
{
    setStatus(0);
    saved();
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    QTRY_VERIFY(!q->loading());
    // Another controller adds a track right after our delete is answered.
    m_player->delay(QStringLiteral("/Playlist"), 600);
    m_player->handle(QStringLiteral("/Delete"), [this](const QUrlQuery &query) {
        m_queue.removeAt(query.queryItemValue(QStringLiteral("id")).toInt());
        ++m_pid;
        QTimer::singleShot(100, this, [this]() {
            m_queue.prepend(QStringLiteral("Foreign"));
            ++m_pid;
            setStatus(0);
        });
        return QByteArray("<deleted>2</deleted>");
    });
    m_client->removeQueueEntry(2, q->pid(), q->identityAt(2));
    QTRY_COMPARE_WITH_TIMEOUT(title(0), QStringLiteral("Foreign"), 8000);
    QTest::qWait(2500);
    int firstWindowReads = 0;
    for (const auto &r : m_player->requests(QStringLiteral("/Playlist")))
        firstWindowReads += r.target == QByteArray("/Playlist?start=0&end=49") ? 1 : 0;
    QCOMPARE(firstWindowReads, 2);
}

void TstQueue::aWindowReadAfterASaveReloadsOnce()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(0), QStringLiteral("Track 0"));
    QTRY_VERIFY(!q->loading());
    QSignalSpy reloads(q, &QueueModel::reloaded);
    saved();
    q->data(q->index(120), QueueModel::TitleRole);
    QTRY_COMPARE(q->pid(), QString::number(m_pid));
    QTRY_COMPARE(title(120), QStringLiteral("Track 120"));
    QTest::qWait(1500);
    QCOMPARE(reloads.size(), 1);
    setStatus(0);   // the status catches up: the rows have that id already
    QTest::qWait(600);
    QCOMPARE(reloads.size(), 1);
}

void TstQueue::aWindowDroppedDuringAnOwnEditLoadsAfterIt()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(0), QStringLiteral("Track 0"));
    QTRY_VERIFY(!q->loading());
    QSignalSpy reloads(q, &QueueModel::reloaded);
    // An own edit settles; the player already has its new id.
    q->setHoldPid(true);
    ++m_pid;
    const int reads = m_player->requests(QStringLiteral("/Playlist")).size();
    q->data(q->index(120), QueueModel::TitleRole);
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Playlist")).size(), reads + 1);
    QTRY_VERIFY(!q->loading());
    QCOMPARE(q->data(q->index(120), QueueModel::LoadedRole).toBool(), false);
    QTRY_VERIFY(!q->loading());   // data() above asked once more, also dropped
    const int dropped = m_player->requests(QStringLiteral("/Playlist")).size();
    q->adopt(QString::number(m_pid));
    q->setHoldPid(false);
    // Asked again by the model itself: a view does not ask for rows it shows.
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Playlist")).size(), dropped + 1);
    QTRY_COMPARE(title(120), QStringLiteral("Track 120"));
    QCOMPARE(reloads.size(), 0);
}

void TstQueue::aChangeDuringAnOwnEditIsHandledAfterIt()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    QTRY_VERIFY(!q->loading());
    QSignalSpy reloads(q, &QueueModel::reloaded);
    q->setHoldPid(true);
    m_queue = QStringList({ QStringLiteral("New A"), QStringLiteral("New B") });
    m_pid += 5;   // another controller replaced the queue
    setStatus(0);
    QTest::qWait(1500);
    QCOMPARE(reloads.size(), 0);
    QCOMPARE(q->length(), 300);
    q->setHoldPid(false);
    QTRY_COMPARE(q->length(), 2);
    QCOMPARE(reloads.size(), 1);
}

void TstQueue::staleRemoveIsRefused()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    QSignalSpy refused(m_client, &Client::removeRefused);
    m_client->removeQueueEntry(3, QStringLiteral("not-the-pid"), q->identityAt(3));
    m_client->removeQueueEntry(3, q->pid(), QStringLiteral("someone else|x"));
    QTRY_COMPARE(refused.size(), 2);
    QTest::qWait(400);
    QCOMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 0);
}

void TstQueue::removalByAnotherControllerIsRefused()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    // Another controller deletes row 1.
    m_queue.removeAt(1);
    ++m_pid;
    QSignalSpy refused(m_client, &Client::removeRefused);
    m_client->removeQueueEntry(3, q->pid(), q->identityAt(3));
    QTRY_COMPARE(refused.size(), 1);
    QCOMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 0);
    QCOMPARE(m_queue.at(3), QStringLiteral("Track 4"));
}

void TstQueue::twoRemovesRunOneAfterTheOther()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    // Two remorses fire close together for rows 2 and 3.
    m_client->removeQueueEntry(2, q->pid(), q->identityAt(2));
    m_client->removeQueueEntry(3, q->pid(), q->identityAt(3));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 2);
    // Track 3 moved to position 2 after the first delete, so both go to id=2.
    const auto deletes = m_player->requests(QStringLiteral("/Delete"));
    QCOMPARE(deletes.at(0).target, QByteArray("/Delete?id=2"));
    QCOMPARE(deletes.at(1).target, QByteArray("/Delete?id=2"));
    QCOMPARE(m_queue.at(2), QStringLiteral("Track 4"));
    // Only the removed rows go; the rest stay loaded, so the view keeps its place.
    QTRY_COMPARE(q->length(), 298);
    QVERIFY(q->known());
    QCOMPARE(q->data(q->index(1), QueueModel::LoadedRole).toBool(), true);
    QTRY_COMPARE(title(2), QStringLiteral("Track 4"));
}

void TstQueue::secondRemoveUsesTheShiftedRow()
{
    // The UI path: row 3's remorse ends after row 2's delete has finished;
    // by then that row's index is 2, and that is what the page sends.
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    const QString pid = q->pid();
    const QString second = q->identityAt(3);
    m_client->removeQueueEntry(2, pid, q->identityAt(2));
    QTRY_COMPARE(q->length(), 299);
    QCOMPARE(q->identityAt(2), second);
    QSignalSpy refused(m_client, &Client::removeRefused);
    m_client->removeQueueEntry(2, pid, second);
    QTRY_COMPARE(q->length(), 298);
    QCOMPARE(refused.size(), 0);
    QCOMPARE(m_queue.at(2), QStringLiteral("Track 4"));
}

void TstQueue::ownDeletesDoNotReloadTheList()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    const QString pid = q->pid();
    QSignalSpy refreshes(q, &QueueModel::reloaded);
    QSignalSpy refused(m_client, &Client::removeRefused);
    // Both remorses captured the id the user saw.
    m_client->removeQueueEntry(2, pid, q->identityAt(2));
    m_client->removeQueueEntry(3, pid, q->identityAt(3));
    QTRY_COMPARE(q->length(), 298);
    QTRY_COMPARE(q->pid(), QString::number(m_pid));
    setStatus(0);   // the poll reports the new id
    QTest::qWait(600);
    QCOMPARE(refreshes.size(), 0);
    QCOMPARE(refused.size(), 0);
    QCOMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 2);
    QCOMPARE(m_queue.at(2), QStringLiteral("Track 4"));
    // A remorse that fires later with the id from before is still accepted.
    m_client->removeQueueEntry(2, pid, q->identityAt(2));
    QTRY_COMPARE(q->length(), 297);
    QCOMPARE(refused.size(), 0);
    QCOMPARE(refreshes.size(), 0);
}

void TstQueue::ownDeletesWithAnUnchangedId()
{
    m_bumpOnDelete = false;
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    QSignalSpy refreshes(q, &QueueModel::reloaded);
    m_client->removeQueueEntry(2, q->pid(), q->identityAt(2));
    m_client->removeQueueEntry(3, q->pid(), q->identityAt(3));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 2);
    QTRY_COMPARE(q->length(), 298);
    QCOMPARE(refreshes.size(), 0);
}

void TstQueue::statusBeforeTheDeleteReply()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    QSignalSpy refreshes(q, &QueueModel::reloaded);
    m_player->delay(QStringLiteral("/Delete"), 500);
    m_client->removeQueueEntry(2, q->pid(), q->identityAt(2));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 1);
    // The poll reports the new id before the delete is answered.
    m_player->setStatus("<status etag=\"x\"><state>play</state><pid>" + QByteArray::number(m_pid + 1)
                        + "</pid><song>0</song></status>");
    QTRY_COMPARE(q->length(), 299);
    QTRY_COMPARE(q->pid(), QString::number(m_pid));
    QTest::qWait(600);
    QCOMPARE(refreshes.size(), 0);
}

void TstQueue::foreignChangeAfterOwnDeleteReloads()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    const QString pid = q->pid();
    const QString second = q->identityAt(3);
    QSignalSpy refreshes(q, &QueueModel::reloaded);
    QSignalSpy refused(m_client, &Client::removeRefused);
    // Another controller adds a track right after our delete is answered,
    // before the id is read back.
    m_player->delay(QStringLiteral("/Playlist"), 600);
    m_player->handle(QStringLiteral("/Delete"), [this](const QUrlQuery &query) {
        m_queue.removeAt(query.queryItemValue(QStringLiteral("id")).toInt());
        ++m_pid;
        QTimer::singleShot(100, this, [this]() {
            m_queue.prepend(QStringLiteral("Foreign"));
            ++m_pid;
            setStatus(0);
        });
        return QByteArray("<deleted>2</deleted>");
    });
    m_client->removeQueueEntry(2, pid, q->identityAt(2));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(refreshes.size() > 0, 8000);
    QTRY_COMPARE_WITH_TIMEOUT(q->length(), 300, 8000);
    QTRY_COMPARE_WITH_TIMEOUT(title(0), QStringLiteral("Foreign"), 8000);
    // One reload after the delete, not two (the first load was one too).
    int firstWindowReads = 0;
    for (const auto &r : m_player->requests(QStringLiteral("/Playlist")))
        firstWindowReads += r.target == QByteArray("/Playlist?start=0&end=49") ? 1 : 0;
    QCOMPARE(firstWindowReads, 2);
    // A remorse from before the foreign change is refused.
    m_client->removeQueueEntry(3, pid, second);
    QTRY_COMPARE_WITH_TIMEOUT(refused.size(), 1, 8000);
    QCOMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 1);
}

void TstQueue::removeAfterClearIsRefused()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    const QString pid = q->pid();
    const QString identity = q->identityAt(3);
    m_client->removeQueueEntry(2, pid, q->identityAt(2));
    QTRY_COMPARE(q->length(), 299);
    m_client->clearQueue();
    QTRY_COMPARE(q->length(), 0);
    m_queue = QStringList({ QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C") });
    QSignalSpy refused(m_client, &Client::removeRefused);
    m_client->removeQueueEntry(2, pid, identity);
    QTRY_COMPARE(refused.size(), 1);
    QCOMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 1);
}

void TstQueue::currentMarkerAcrossOwnDelete()
{
    setStatus(5);
    startClient();
    QueueModel *q = m_client->queue();
    QTRY_COMPARE(q->currentIndex(), 5);
    q->setActive(true);
    QTRY_COMPARE(title(5), QStringLiteral("Track 5"));
    m_player->delay(QStringLiteral("/Delete"), 500);
    m_client->removeQueueEntry(2, q->pid(), q->identityAt(2));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 1);
    // The poll reports the new id, and the playing track at its new place,
    // before the delete is answered.
    m_player->setStatus("<status etag=\"y\"><state>play</state><pid>" + QByteArray::number(m_pid + 1)
                        + "</pid><song>4</song></status>");
    QTRY_COMPARE(q->length(), 299);
    QTRY_COMPARE(q->pid(), QString::number(m_pid));
    QCOMPARE(q->currentIndex(), 4);
    QCOMPARE(title(4), QStringLiteral("Track 5"));
    QTest::qWait(400);
    QCOMPARE(q->currentIndex(), 4);
}

void TstQueue::noRepeatedReloadDuringTheFirstRead()
{
    startClient();
    QueueModel *q = m_client->queue();
    m_player->delay(QStringLiteral("/Playlist"), 800);
    q->setActive(true);
    QTRY_VERIFY(q->loading());
    setStatus(0);   // another etag (e.g. volume), the same queue id
    QTRY_COMPARE_WITH_TIMEOUT(q->length(), 300, 5000);
    QCOMPARE(m_player->requests(QStringLiteral("/Playlist")).size(), 1);
}

void TstQueue::removesStillRunAfterLeavingThePage()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    const QString pid = q->pid();
    const QString first = q->identityAt(2);
    const QString second = q->identityAt(3);
    // The page is popped; both pending remorses fire on destruction.
    q->setActive(false);
    m_client->removeQueueEntry(2, pid, first);
    m_client->removeQueueEntry(3, pid, second);
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 2);
    QVERIFY(!m_queue.contains(QStringLiteral("Track 2")));
    QVERIFY(!m_queue.contains(QStringLiteral("Track 3")));
    QCOMPARE(m_queue.at(2), QStringLiteral("Track 4"));
}

void TstQueue::duplicateTrackRemovesTheChosenRow()
{
    m_queue[5] = QStringLiteral("Track 0");   // the same track queued twice
    m_queue[4] = QStringLiteral("Track 0");   // and next to it
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(5), QStringLiteral("Track 0"));
    QCOMPARE(q->identityAt(5), q->identityAt(0));
    m_client->removeQueueEntry(5, q->pid(), q->identityAt(5));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 1);
    QCOMPARE(m_player->requests(QStringLiteral("/Delete")).first().target, QByteArray("/Delete?id=5"));
    QCOMPARE(m_queue.at(0), QStringLiteral("Track 0"));
    QCOMPARE(m_queue.at(4), QStringLiteral("Track 0"));
    QCOMPARE(m_queue.at(5), QStringLiteral("Track 6"));
}

void TstQueue::removingTheCurrentEntry()
{
    setStatus(2);
    startClient();
    QueueModel *q = m_client->queue();
    QTRY_COMPARE(q->currentIndex(), 2);
    q->setActive(true);
    QTRY_COMPARE(title(2), QStringLiteral("Track 2"));
    m_client->removeQueueEntry(2, q->pid(), q->identityAt(2));
    QTRY_COMPARE(q->length(), 299);
    QCOMPARE(m_player->requests(QStringLiteral("/Delete")).first().target, QByteArray("/Delete?id=2"));
    // The player moves on to the next track, now at position 2.
    QCOMPARE(q->currentIndex(), 2);
    QCOMPARE(title(2), QStringLiteral("Track 3"));
}

void TstQueue::failedDeleteIsReportedAndDoesNotBlock()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(3), QStringLiteral("Track 3"));
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_player->failWith(QStringLiteral("/Delete"), 500);
    m_client->removeQueueEntry(2, q->pid(), q->identityAt(2));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.first().at(0).toString(), QStringLiteral("/Delete"));
    QCOMPARE(q->length(), 300);   // nothing removed locally
    m_player->stopFailing(QStringLiteral("/Delete"));
    m_client->removeQueueEntry(3, q->pid(), q->identityAt(3));
    QTRY_COMPARE(q->length(), 299);
    QCOMPARE(m_queue.at(3), QStringLiteral("Track 4"));
}

void TstQueue::failedClearIsReported()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_player->failWith(QStringLiteral("/Clear"), 500);
    m_client->clearQueue();
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.first().at(0).toString(), QStringLiteral("/Clear"));
    QCOMPARE(q->length(), 300);
}

void TstQueue::clearReplyEmptiesTheList()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->length(), 300);
    m_client->clearQueue();
    QTRY_COMPARE(q->length(), 0);
    QCOMPARE(q->pid(), QString::number(m_pid));
    QCOMPARE(m_player->requests(QStringLiteral("/Clear")).size(), 1);
}

void TstQueue::playFromSendsId()
{
    startClient();
    m_client->playQueueEntry(5);
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Play")).size(), 1);
    QCOMPARE(m_player->requests(QStringLiteral("/Play")).first().target, QByteArray("/Play?id=5"));
}

void TstQueue::seekIsSentWithinTheTrack()
{
    // As measured (#73): a radio station has canSeek 0 and no totlen; a queue
    // track canSeek 1 and totlen; a seek past the end plays the next track.
    m_player->setStatus("<status etag=\"r\"><state>stream</state><canSeek>0</canSeek>"
                        "<streamUrl>Invented:radio</streamUrl></status>");
    startClient();
    QTRY_COMPARE(m_client->state(), QStringLiteral("stream"));
    QVERIFY(!m_client->seekable());
    m_client->seek(30);
    m_player->setStatus("<status etag=\"t\"><state>play</state><canSeek>0</canSeek><totlen>183</totlen></status>");
    QTRY_COMPARE(m_client->duration(), 183);
    QVERIFY(!m_client->seekable());   // a length alone is not enough
    m_client->seek(30);
    QTest::qWait(300);
    QVERIFY(m_player->requests(QStringLiteral("/Play")).isEmpty());

    m_player->setStatus("<status etag=\"s\"><state>play</state><canSeek>1</canSeek><totlen>183</totlen></status>");
    QTRY_VERIFY(m_client->seekable());
    m_client->seek(60);
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Play")).size(), 1);
    QCOMPARE(m_player->requests(QStringLiteral("/Play")).first().target, QByteArray("/Play?seek=60"));
    m_client->seek(9999);
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Play")).size(), 2);
    QCOMPARE(m_player->requests(QStringLiteral("/Play")).last().target, QByteArray("/Play?seek=182"));

    // Unreachable: the status is cleared, nothing is sent.
    m_player->close();
    QTRY_COMPARE_WITH_TIMEOUT(m_client->availability(), Client::Offline, 8000);
    QVERIFY(!m_client->seekable());
    m_client->seek(30);
    QTest::qWait(300);
    QCOMPARE(m_player->requests(QStringLiteral("/Play")).size(), 2);
}

void TstQueue::pausedFollowsTheState()
{
    startClient();
    QTRY_COMPARE(m_client->state(), QStringLiteral("play"));
    QVERIFY(!m_client->paused());
    m_player->setStatus("<status etag=\"p1\"><state>pause</state></status>");
    QTRY_VERIFY(m_client->paused());
    m_player->setStatus("<status etag=\"p2\"><state>stop</state></status>");
    QTRY_VERIFY(!m_client->paused());
}

void TstQueue::shuffleAndRepeatFollowTheStatus()
{
    m_shuffle = true;
    m_repeat = 1;
    setStatus(0);
    startClient();
    QTRY_VERIFY(m_client->shuffle());
    QCOMPARE(m_client->repeat(), Client::RepeatTrack);
    // Another controller turns both off.
    m_shuffle = false;
    m_repeat = 2;
    setStatus(0);
    QTRY_VERIFY(!m_client->shuffle());
    QTRY_COMPARE(m_client->repeat(), Client::RepeatOff);
}

void TstQueue::shuffleReordersAfterTheCurrentEntryAndReloads()
{
    m_queue = QStringList { QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C"),
                            QStringLiteral("D"), QStringLiteral("E") };
    setStatus(1);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(4), QStringLiteral("E"));
    const QString before = q->pid();
    m_client->setShuffle(true);
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Shuffle")).size(), 1);
    QCOMPARE(m_player->requests(QStringLiteral("/Shuffle")).first().target, QByteArray("/Shuffle?state=1"));
    QTRY_VERIFY(m_client->shuffle());
    // A new id is a new queue: the list is read again, in the new order.
    QTRY_VERIFY(q->pid() != before);
    QTRY_COMPARE(title(2), QStringLiteral("E"));
    QCOMPARE(title(0), QStringLiteral("A"));
    QCOMPARE(title(1), QStringLiteral("B"));
    QCOMPARE(title(4), QStringLiteral("C"));
}

void TstQueue::shuffleOffRestoresTheOrder()
{
    m_queue = QStringList { QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C") };
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    m_client->setShuffle(true);
    QTRY_VERIFY(m_client->shuffle());
    QTRY_COMPARE(title(1), QStringLiteral("C"));
    m_client->setShuffle(false);
    QTRY_VERIFY(!m_client->shuffle());
    QTRY_COMPARE(title(1), QStringLiteral("B"));
    QCOMPARE(title(2), QStringLiteral("C"));
    QCOMPARE(m_player->requests(QStringLiteral("/Shuffle")).last().target, QByteArray("/Shuffle?state=0"));
}

void TstQueue::repeatKeepsTheQueue()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(0), QStringLiteral("Track 0"));
    const int reads = m_player->requests(QStringLiteral("/Playlist")).size();
    const QString pid = q->pid();
    m_client->setRepeat(Client::RepeatTrack);
    QTRY_COMPARE(m_client->repeat(), Client::RepeatTrack);
    QCOMPARE(m_player->requests(QStringLiteral("/Repeat")).first().target, QByteArray("/Repeat?state=1"));
    m_client->setRepeat(Client::RepeatOff);
    QTRY_COMPARE(m_client->repeat(), Client::RepeatOff);
    QCOMPARE(m_player->requests(QStringLiteral("/Repeat")).last().target, QByteArray("/Repeat?state=2"));
    QCOMPARE(q->pid(), pid);
    QCOMPARE(m_player->requests(QStringLiteral("/Playlist")).size(), reads);
    // Not one of the API's values: nothing is sent.
    m_client->setRepeat(Client::Repeat(5));
    QTest::qWait(400);
    QCOMPARE(m_player->requests(QStringLiteral("/Repeat")).size(), 2);
}

void TstQueue::twoTapsBeforeTheStatusSendTheSameValue()
{
    // The page sends the opposite of the state shown; two taps in a row both
    // read the old state and send state=1, the second after the interval.
    // The player ignores the second (measured: same id, same etag), so the
    // state advances once.
    startClient();
    const int pid = m_pid;
    m_client->setShuffle(!m_client->shuffle());
    m_client->setShuffle(!m_client->shuffle());
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Shuffle")).size(), 2);
    const QList<FakePlayer::Request> sent = m_player->requests(QStringLiteral("/Shuffle"));
    for (const FakePlayer::Request &r : sent)
        QCOMPARE(r.target, QByteArray("/Shuffle?state=1"));
    // Arrival times; the client spaces sends by minIntervalMs (200), transit varies.
    QVERIFY2(sent.at(1).atMs - sent.at(0).atMs >= 150,
             qPrintable(QStringLiteral("%1 ms apart").arg(sent.at(1).atMs - sent.at(0).atMs)));
    QTRY_VERIFY(m_client->shuffle());
    QCOMPARE(m_pid, pid + 1);
}

void TstQueue::failedShuffleIsReported()
{
    m_failShuffle = true;
    startClient();
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setShuffle(true);
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.first().at(0).toString(), QStringLiteral("/Shuffle"));
    QVERIFY(!m_client->shuffle());
}

void TstQueue::moveSendsOneMoveAndAdoptsTheId()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(5), QStringLiteral("Track 5"));
    const int windowReads = [this]() {
        int n = 0;
        for (const auto &r : m_player->requests(QStringLiteral("/Playlist")))
            n += r.target.contains("start=0&end=49") ? 1 : 0;
        return n;
    }();
    QSignalSpy editing(m_client, &Client::queueEditingChanged);
    m_client->moveQueueEntry(2, 5, q->pid(), q->identityAt(2));
    QVERIFY(m_client->queueEditing());
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Move")).size(), 1);
    QCOMPARE(m_player->requests(QStringLiteral("/Move")).first().target, QByteArray("/Move?new=5&old=2"));
    QTRY_COMPARE(q->pid(), QString::number(m_pid));
    QTRY_VERIFY(!m_client->queueEditing());
    QVERIFY(editing.size() >= 2);
    QCOMPARE(title(5), QStringLiteral("Track 2"));
    QCOMPARE(title(2), QStringLiteral("Track 3"));
    // Adopted, not read again.
    int after = 0;
    for (const auto &r : m_player->requests(QStringLiteral("/Playlist")))
        after += r.target.contains("start=0&end=49") ? 1 : 0;
    QCOMPARE(after, windowReads);
    QCOMPARE(m_player->requests(QStringLiteral("/Move")).size(), 1);
}

void TstQueue::moveOfTheCurrentEntryKeepsTheMarker()
{
    setStatus(3);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->currentIndex(), 3);
    QTRY_COMPARE(title(6), QStringLiteral("Track 6"));
    m_client->moveQueueEntry(3, 6, q->pid(), q->identityAt(3));
    QTRY_COMPARE(title(6), QStringLiteral("Track 3"));
    QCOMPARE(q->currentIndex(), 6);
    // From before the playing entry to after it: the marker moves up.
    QTRY_VERIFY(!m_client->queueEditing());
    m_client->moveQueueEntry(0, 7, q->pid(), q->identityAt(0));
    QTRY_COMPARE(title(7), QStringLiteral("Track 0"));
    QCOMPARE(q->currentIndex(), 5);
    // The status agrees (measured: song follows the playing entry).
    QTRY_COMPARE(m_client->status().song, 5);
    QCOMPARE(q->currentIndex(), 5);
}

void TstQueue::moveWithAStaleIdIsRefused()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(2), QStringLiteral("Track 2"));
    QSignalSpy refused(m_client, &Client::moveRefused);
    m_client->moveQueueEntry(2, 5, QStringLiteral("6"), q->identityAt(2));
    QCOMPARE(refused.size(), 1);
    QCOMPARE(refused.first().at(0).toBool(), true);
    QTest::qWait(300);
    QVERIFY(m_player->requests(QStringLiteral("/Move")).isEmpty());
    QVERIFY(!m_client->queueEditing());
}

void TstQueue::moveAfterAnotherControllerIsRefused()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(2), QStringLiteral("Track 2"));
    const QString pid = q->pid();
    const QString identity = q->identityAt(2);
    // Another controller changes the queue; Swell has not seen it yet.
    m_queue.removeAt(1);
    QSignalSpy refused(m_client, &Client::moveRefused);
    m_client->moveQueueEntry(2, 5, pid, identity);
    QTRY_COMPARE(refused.size(), 1);
    QCOMPARE(refused.first().at(0).toBool(), true);
    QVERIFY(m_player->requests(QStringLiteral("/Move")).isEmpty());
    QTRY_VERIFY(!m_client->queueEditing());
}

void TstQueue::moveWhileARemoveRunsIsRefused()
{
    m_player->delay(QStringLiteral("/Delete"), 500);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(4), QStringLiteral("Track 4"));
    m_client->removeQueueEntry(1, q->pid(), q->identityAt(1));
    QVERIFY(m_client->queueEditing());
    QSignalSpy refused(m_client, &Client::moveRefused);
    m_client->moveQueueEntry(3, 4, q->pid(), q->identityAt(3));
    QCOMPARE(refused.size(), 1);
    QCOMPARE(refused.first().at(0).toBool(), false);
    QTRY_VERIFY(!m_client->queueEditing());
    QVERIFY(m_player->requests(QStringLiteral("/Move")).isEmpty());
}

void TstQueue::moveToTheSamePlaceSendsNothing()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(2), QStringLiteral("Track 2"));
    QSignalSpy refused(m_client, &Client::moveRefused);
    m_client->moveQueueEntry(2, 2, q->pid(), q->identityAt(2));
    QCOMPARE(refused.size(), 0);   // the view did not move either
    m_client->moveQueueEntry(2, 300, q->pid(), q->identityAt(2));
    m_client->moveQueueEntry(-1, 2, q->pid(), q->identityAt(2));
    QTest::qWait(300);
    QCOMPARE(refused.size(), 2);
    QVERIFY(m_player->requests(QStringLiteral("/Move")).isEmpty());
    QVERIFY(!m_client->queueEditing());
}

void TstQueue::failedMoveLeavesTheRows()
{
    m_failMove = true;
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(5), QStringLiteral("Track 5"));
    QSignalSpy failed(m_client, &Client::commandFailed);
    QSignalSpy moveFailed(m_client, &Client::moveFailed);
    m_client->moveQueueEntry(2, 5, q->pid(), q->identityAt(2));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(moveFailed.size(), 1);
    QCOMPARE(failed.first().at(0).toString(), QStringLiteral("/Move"));
    QTRY_VERIFY(!m_client->queueEditing());
    QCOMPARE(title(2), QStringLiteral("Track 2"));
    QCOMPARE(title(5), QStringLiteral("Track 5"));
}

void TstQueue::moveAdoptMismatchReloads()
{
    m_moveAlsoDeletes = true;
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(5), QStringLiteral("Track 5"));
    QSignalSpy reloaded(q, &QueueModel::reloaded);
    m_client->moveQueueEntry(2, 5, q->pid(), q->identityAt(2));
    QTRY_VERIFY(reloaded.size() >= 1);
    QTRY_COMPARE(q->length(), 299);
    QTRY_COMPARE(title(0), QStringLiteral("Track 1"));
    QCOMPARE(q->pid(), QString::number(m_pid));
}

void TstQueue::moveEntryDiscardsAWindowInFlight()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(0), QStringLiteral("Track 0"));
    m_player->delay(QStringLiteral("/Playlist"), 300);
    title(60);   // asks for the second window
    const auto secondWindowReads = [this]() {
        int n = 0;
        for (const auto &r : m_player->requests(QStringLiteral("/Playlist")))
            n += r.target.contains("start=50&end=99") ? 1 : 0;
        return n;
    };
    // Sent and held by the player (the delay): its reply has old positions.
    QTRY_COMPARE(secondWindowReads(), 1);
    // A move across that window settles meanwhile (here directly on the
    // model, as after /Move): the held reply has old positions.
    m_queue.move(0, 60);
    q->moveEntry(0, 60);
    // Asked again by moveEntry itself, before any row asks.
    QTRY_COMPARE(secondWindowReads(), 2);
    QTRY_COMPARE(title(59), QStringLiteral("Track 60"));
    QCOMPARE(title(60), QStringLiteral("Track 0"));
    QCOMPARE(title(61), QStringLiteral("Track 61"));
}

void TstQueue::moveWhileOfflineIsRefused()
{
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(2), QStringLiteral("Track 2"));
    const QString pid = q->pid();
    const QString identity = q->identityAt(2);
    m_player->close();
    QTRY_COMPARE_WITH_TIMEOUT(m_client->availability(), Client::Offline, 8000);
    QSignalSpy refused(m_client, &Client::moveRefused);
    m_client->moveQueueEntry(2, 5, pid, identity);
    QCOMPARE(refused.size(), 1);
    QCOMPARE(refused.first().at(0).toBool(), false);
    QVERIFY(!m_client->queueEditing());
}

void TstQueue::secondMoveWhileOneRunsIsRefused()
{
    m_player->delay(QStringLiteral("/Move"), 500);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(5), QStringLiteral("Track 5"));
    m_client->moveQueueEntry(2, 5, q->pid(), q->identityAt(2));
    QSignalSpy refused(m_client, &Client::moveRefused);
    m_client->moveQueueEntry(1, 3, q->pid(), q->identityAt(1));
    QCOMPARE(refused.size(), 1);
    QCOMPARE(refused.first().at(0).toBool(), false);
    QTRY_VERIFY(!m_client->queueEditing());
    QCOMPARE(m_player->requests(QStringLiteral("/Move")).size(), 1);
    QCOMPARE(title(5), QStringLiteral("Track 2"));
}

void TstQueue::removeDuringAMoveRunsAfterIt()
{
    m_player->delay(QStringLiteral("/Move"), 500);
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(title(5), QStringLiteral("Track 5"));
    m_client->moveQueueEntry(2, 5, q->pid(), q->identityAt(2));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Move")).size(), 1);
    // A remove remorse that ran out meanwhile: queued behind the move, and
    // checked against the queue after it.
    m_client->removeQueueEntry(0, q->pid(), q->identityAt(0));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Delete")).size(), 1);
    QVERIFY(m_player->requests(QStringLiteral("/Delete")).first().atMs
            >= m_player->requests(QStringLiteral("/Move")).first().atMs);
    QTRY_VERIFY(!m_client->queueEditing());
    QCOMPARE(title(0), QStringLiteral("Track 1"));
    QCOMPARE(title(4), QStringLiteral("Track 2"));
}

void TstQueue::aReportedLengthIsBounded()
{
    m_reportedLength = 2000000000;
    startClient();
    QueueModel *q = m_client->queue();
    q->setActive(true);
    QTRY_COMPARE(q->length(), MaxListLength);
    QTRY_COMPARE(title(0), QStringLiteral("Track 0"));
}


QTEST_GUILESS_MAIN(TstQueue)
#include "tst_queue.moc"
