// SPDX-License-Identifier: MIT
// Features 006 and 015: the firmware check, starting an update, a player that
// updates, and a restart, against the in-process FakePlayer. The documents follow
// azzurro's observations and the answers of a real player (the specs); of all this
// the API has only the restart.
#include <QtTest>
#include <QNetworkAccessManager>
#include <QNetworkReply>

#include "client.h"
#include "fakeplayer.h"
#include "timing.h"
#include "playermodel.h"

using namespace BluOS;

namespace {

QByteArray status(const QByteArray &etag)
{
    return "<status etag=\"" + etag + "\"><state>stop</state><title1>Track</title1>"
           "<syncStat>s1</syncStat></status>";
}

QByteArray syncStatus(const QByteArray &version, const QByteArray &extra = QByteArray())
{
    return "<SyncStatus etag=\"" + version + "\" syncStat=\"s1\" name=\"Living Room\" "
           "modelName=\"Test Model\" volume=\"30\" version=\"" + version + "\" "
           "id=\"127.0.0.1:11000\"" + extra + "/>";
}

QByteArray check(bool available, bool inProgress = false, const QByteArray &version = QByteArray())
{
    QByteArray xml = "<upgrade inProgress=\"" + QByteArray(inProgress ? "true" : "false") + "\"";
    if (!version.isEmpty())
        xml += " version=\"" + version + "\"";
    return xml + " available=\"" + QByteArray(available ? "true" : "false") + "\">check</upgrade>";
}

bool isStart(const QUrlQuery &query)
{
    return query.queryItemValue(QStringLiteral("upgrade")) == QLatin1String("this");
}

// LSDP announcements, as in tests/model.
QByteArray lengthPrefixed(const QByteArray &bytes)
{
    return char(bytes.size()) + bytes;
}

QByteArray packet(const QByteArray &message)
{
    return QByteArray("\x06LSDP\x01", 6) + char(message.size() + 1) + message;
}

QByteArray announce(char node, char lastOctet, quint16 port)
{
    QByteArray m("A");
    m.append(lengthPrefixed(QByteArray("\x02\x00\x00\x00\x00", 5) + node));
    m.append(lengthPrefixed(QByteArray("\x7F\x00\x00", 3) + lastOctet));  // 127.0.0.x
    m.append(char(1));
    m.append(char(0)).append(char(1)).append(char(2));
    m.append(lengthPrefixed("port")).append(lengthPrefixed(QByteArray::number(port)));
    m.append(lengthPrefixed("name")).append(lengthPrefixed("Den"));
    return packet(m);
}

QByteArray deletion(char node)
{
    QByteArray m("D");
    m.append(lengthPrefixed(QByteArray("\x02\x00\x00\x00\x00", 5) + node));
    m.append(char(1)).append('\x00').append('\x01');
    return packet(m);
}

Client::Timing fast()
{
    Client::Timing t = fastTiming();
    t.commandTimeoutMs = 2000;
    t.upgradeTimeoutMs = 2000;
    return t;
}

} // namespace

static const QString REBOOT = QStringLiteral("/reboot");

class TstFirmware : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void availableWithVersion();
    void notAvailable();
    void onlyEverAsks();
    void checkedHourly();
    void noAnswerKeepsWhatWasKnown();
    void notCheckedWithoutStatusPolling();
    void fixedSecondaryShowsNoUpdate();
    void inProgressMeansUpdating();
    void anUpdateRunsThroughToTheNewVersion();
    void aStageRootIsNotNotAPlayer();
    void stopDuringACheck();
    void stillAPlayerWhileDownloading();
    void noLongPollOnTheWatchWhileUpdating();
    void checksCanBeSwitchedOff();

    // Starting an update (revision 2026-11-25, AC7).
    void whyTheStartHasItsOwnSocket();
    void startSendsOnceAfterAFreshCheck();
    void startWithoutAVersion();
    void refusedByTheFreshCheck_data();
    void refusedByTheFreshCheck();
    void refusedWhenNotReady();
    void cancelledWhilePending_data();
    void cancelledWhilePending();
    void onlyOneStart();
    void noRetry_data();
    void noRetry();
    void recordSurvivesANewClient_data();
    void recordSurvivesANewClient();
    void pendingStartAcrossAPlayerChange_data();
    void pendingStartAcrossAPlayerChange();
    void updatingAfterAStart();
    void boundEndsOnlyOnAnAnswer();
    void unfinishedKeepsTheRecord();
    void theMeasuredNadUpdate();
    void anUpdateFromElsewhereDropsTheOffer();
    void canStartUpgradeFollowsItsParts();
    void becomingAFixedSecondaryHidesTheOffer();

    // A restart (spec 015).
    void theMeasuredRestart();
    void aRestartIsSentOnce_data();
    void aRestartIsSentOnce();
    void aRestartThatIsNotAccepted_data();
    void aRestartThatIsNotAccepted();
    void noRestartDuringAnUpdate();
    void aRestartWithoutAnAnswerToTheCheck();
    void offlineDuringTheCheck();
    void anotherPlayerDuringTheCheck();
    void noUpdateWhileARestartIsAsked();
    void aRestartThatDoesNotHappen();
    void anAnswerBeforeItGoesAway();
    void thePollsFromBeforeARestartEnd();
    void aRestartThatTakesTooLong();
    void aStopEndsARestart_data();
    void aStopEndsARestart();
    void aRestartOfAPlayerNotCurrentAnymore();

private:
    void startForRestart(int boundMs = 30000);
    int restarts() const { return m_player->requests(REBOOT).size(); }
    void startClient(const Client::Timing &timing = fast());
    void startWithOffer();
    // How many starts reached the player; -1000 once anything else but a
    // check or a start reached /upgrade.
    int starts() const;

    QNetworkAccessManager *m_nam = nullptr;
    FakePlayer *m_player = nullptr;
    Client *m_client = nullptr;
};

void TstFirmware::init()
{
    m_nam = new QNetworkAccessManager(this);
    m_player = new FakePlayer(this);
    QVERIFY(m_player->listen());
    m_player->rememberPort();
    m_player->setStatus(status("e1"));
    m_player->serve(QStringLiteral("/SyncStatus"), syncStatus("4.18.18"));
    m_player->serve(QStringLiteral("/upgrade"), check(false));
}

void TstFirmware::cleanup()
{
    delete m_client;
    m_client = nullptr;
    delete m_player;
    m_player = nullptr;
    delete m_nam;
    m_nam = nullptr;
}

void TstFirmware::startClient(const Client::Timing &timing)
{
    m_client = new Client(m_nam, QStringLiteral("127.0.0.1"), m_player->port());
    m_client->setTiming(timing);
    m_client->start();
}

void TstFirmware::availableWithVersion()
{
    m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.20"));
    startClient();
    QSignalSpy changed(m_client, &Client::upgradeChanged);
    QTRY_VERIFY(m_client->upgradeAvailable());
    QCOMPARE(m_client->upgradeVersion(), QStringLiteral("4.18.20"));
    QCOMPARE(m_client->firmwareVersion(), QStringLiteral("4.18.18"));
    QCOMPARE(changed.count(), 1);
}

void TstFirmware::notAvailable()
{
    startClient();
    QTRY_VERIFY(m_client->online());
    QTRY_VERIFY(m_client->upgradeChecked());
    QCOMPARE(m_player->requests(QStringLiteral("/upgrade")).size(), 1);
    QVERIFY(!m_client->upgradeAvailable());
    QVERIFY(m_client->upgradeVersion().isEmpty());
}

void TstFirmware::onlyEverAsks()
{
    Client::Timing t = fast();
    t.upgradeCheckIntervalMs = 400;
    startClient(t);
    QTRY_VERIFY(m_client->online());
    m_client->checkUpgrade();
    QTRY_VERIFY(m_player->requests(QStringLiteral("/upgrade")).size() >= 3);
    for (const FakePlayer::Request &r : m_player->requests(QStringLiteral("/upgrade")))
        QCOMPARE(r.target, QByteArray("/upgrade?upgrade=check"));
}

void TstFirmware::checkedHourly()
{
    // The interval is the policy; tests shorten it.
    Client::Timing t = fast();
    t.upgradeCheckIntervalMs = 500;
    startClient(t);
    QTRY_VERIFY(m_client->online());
    QTRY_COMPARE(m_player->requests(QStringLiteral("/upgrade")).size(), 1);
    QVERIFY(!m_client->upgradeAvailable());
    m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.20"));
    QTRY_VERIFY(m_client->upgradeAvailable());

    // With the default interval, nothing more is asked for a while.
    delete m_client;
    m_client = nullptr;
    const int before = m_player->requests(QStringLiteral("/upgrade")).size();
    startClient();
    QTRY_VERIFY(m_client->online());
    QTRY_COMPARE(m_player->requests(QStringLiteral("/upgrade")).size(), before + 1);
    QTest::qWait(1500);
    QCOMPARE(m_player->requests(QStringLiteral("/upgrade")).size(), before + 1);
}

void TstFirmware::noAnswerKeepsWhatWasKnown()
{
    m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.20"));
    startClient();
    QTRY_VERIFY(m_client->upgradeAvailable());

    // A 404, a document that is not an answer, and no answer at all.
    m_player->failWith(QStringLiteral("/upgrade"), 404);
    m_client->checkUpgrade();
    QTRY_COMPARE(m_player->requests(QStringLiteral("/upgrade")).size(), 2);
    m_player->stopFailing(QStringLiteral("/upgrade"));
    m_player->serve(QStringLiteral("/upgrade"), "<html><body>Upgrade</body></html>", "text/html");
    QTest::qWait(400);
    m_client->checkUpgrade();
    QTRY_COMPARE(m_player->requests(QStringLiteral("/upgrade")).size(), 3);
    m_player->delay(QStringLiteral("/upgrade"), 5000);
    QTest::qWait(400);
    m_client->checkUpgrade();
    QTest::qWait(2500);   // past upgradeTimeoutMs
    QVERIFY(m_client->upgradeAvailable());
    QCOMPARE(m_client->upgradeVersion(), QStringLiteral("4.18.20"));
    QCOMPARE(m_client->availability(), Client::Online);
}

void TstFirmware::notCheckedWithoutStatusPolling()
{
    // A player shown beside the current one.
    m_client = new Client(m_nam, QStringLiteral("127.0.0.1"), m_player->port());
    m_client->setTiming(fast());
    m_client->setStatusPolling(false);
    m_client->setSyncWatch(true);
    m_client->start();
    QTRY_VERIFY(m_client->online());
    m_client->checkUpgrade();
    QTest::qWait(800);
    QVERIFY(m_player->requests(QStringLiteral("/upgrade")).isEmpty());

    // Once it becomes the current player, it is asked.
    m_client->setStatusPolling(true);
    QTRY_COMPARE(m_player->requests(QStringLiteral("/upgrade")).size(), 1);
}

void TstFirmware::fixedSecondaryShowsNoUpdate()
{
    m_player->serve(QStringLiteral("/SyncStatus"),
                    syncStatus("4.18.18", " zone=\"Lounge\" zoneSlave=\"true\""));
    m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.20"));
    startClient();
    QTRY_VERIFY(m_client->online());
    QTRY_VERIFY(m_client->syncStatus().fixedSecondary);
    QTest::qWait(500);
    QVERIFY(!m_client->upgradeAvailable());
    QVERIFY(m_client->upgradeVersion().isEmpty());
}

void TstFirmware::inProgressMeansUpdating()
{
    startClient();
    QTRY_VERIFY(m_client->online());
    // The user started the update on the player's page; then the page closes.
    m_player->serve(QStringLiteral("/upgrade"), check(false, true));
    m_player->serve(QStringLiteral("/SyncStatus"), "<UpgradeStatusStage1 name=\"Living Room\"/>");
    m_client->checkUpgrade();
    QTRY_COMPARE(m_client->availability(), Client::Updating);
    QVERIFY(!m_client->online());
}

void TstFirmware::anUpdateRunsThroughToTheNewVersion()
{
    m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.20"));
    startClient();
    QTRY_VERIFY(m_client->upgradeAvailable());
    m_player->serve(QStringLiteral("/upgrade"), check(false, true));
    m_client->checkUpgrade();
    QTRY_COMPARE(m_client->availability(), Client::Updating);

    // Silent while it restarts: still updating, not offline.
    QSignalSpy availability(m_client, &Client::availabilityChanged);
    m_player->close();
    QTest::qWait(1500);
    QCOMPARE(m_client->availability(), Client::Updating);
    QVERIFY(m_player->listen(m_player->port()));

    // Answering again, but as an updating player: /Status is not asked.
    m_player->serve(QStringLiteral("/SyncStatus"), "<UpgradeStatusStage2 name=\"Living Room\"/>");
    const int statusReads = m_player->requests(QStringLiteral("/Status")).size();
    QTest::qWait(1500);
    QCOMPARE(m_client->availability(), Client::Updating);
    QCOMPARE(m_player->requests(QStringLiteral("/Status")).size(), statusReads);
    QVERIFY(!m_player->requests(QStringLiteral("/SyncStatus")).isEmpty());
    for (const FakePlayer::Request &r : m_player->requests(QStringLiteral("/SyncStatus")))
        QVERIFY2(!r.query.hasQueryItem(QStringLiteral("timeout")), r.target.constData());
    QCOMPARE(availability.count(), 0);

    // Back with the new firmware: online, and the notice clears.
    m_player->serve(QStringLiteral("/SyncStatus"), syncStatus("4.18.20"));
    m_player->serve(QStringLiteral("/upgrade"), check(false));
    QTRY_COMPARE_WITH_TIMEOUT(m_client->availability(), Client::Online, 5000);
    QCOMPARE(m_client->firmwareVersion(), QStringLiteral("4.18.20"));
    QTRY_VERIFY(!m_client->upgradeAvailable());
}

void TstFirmware::aStageRootIsNotNotAPlayer()
{
    startClient();
    QTRY_VERIFY(m_client->online());
    // /Status during an update is not observed; whatever it answers, the
    // /SyncStatus read decides.
    m_player->serve(QStringLiteral("/SyncStatus"), "<UpgradeStatusStage1 name=\"Living Room\"/>");
    m_player->setStatus("<html><body>Upgrading</body></html>");
    QTRY_COMPARE(m_client->availability(), Client::Updating);

    // Without a stage root, the same /Status is not a player.
    delete m_client;
    m_client = nullptr;
    m_player->serve(QStringLiteral("/SyncStatus"), "<html/>");
    startClient();
    QTRY_COMPARE(m_client->availability(), Client::NotAPlayer);
}

void TstFirmware::stopDuringACheck()
{
    m_player->delay(QStringLiteral("/upgrade"), 500);
    m_player->serve(QStringLiteral("/upgrade"), check(true, true, "4.18.20"));
    startClient();
    QTRY_COMPARE(m_player->requests(QStringLiteral("/upgrade")).size(), 1);
    m_client->stop();
    QTest::qWait(1000);
    QVERIFY(!m_client->upgradeAvailable());
    QCOMPARE(m_client->availability(), Client::Online);
}

void TstFirmware::stillAPlayerWhileDownloading()
{
    // While the update downloads, /SyncStatus still answers as a player, but
    // the check says it is in progress: the player stays Updating, and the
    // check is asked at most once per probe, on the backoff.
    startClient();
    QTRY_VERIFY(m_client->online());
    m_player->serve(QStringLiteral("/upgrade"), check(false, true));
    m_client->checkUpgrade();
    QTRY_COMPARE(m_client->availability(), Client::Updating);
    QSignalSpy availability(m_client, &Client::availabilityChanged);
    const int checks = m_player->requests(QStringLiteral("/upgrade")).size();
    QTest::qWait(3000);
    QCOMPARE(m_client->availability(), Client::Updating);
    QCOMPARE(availability.count(), 0);
    // Backoff of at most 400 ms, plus the paced reads: well under one per 200 ms.
    QVERIFY(m_player->requests(QStringLiteral("/upgrade")).size() - checks <= 15);

    // Done: the check no longer says so, and the player is back.
    m_player->serve(QStringLiteral("/upgrade"), check(false));
    QTRY_COMPARE_WITH_TIMEOUT(m_client->availability(), Client::Online, 5000);
}

void TstFirmware::noLongPollOnTheWatchWhileUpdating()
{
    Client::Timing t = fast();
    t.syncPollTimeoutSecs = 1;
    startClient(t);
    m_client->setSyncWatch(true);
    QTRY_VERIFY(m_client->online());
    QTRY_VERIFY(!m_player->requests(QStringLiteral("/SyncStatus")).isEmpty());
    m_player->serve(QStringLiteral("/upgrade"), check(false, true));
    m_player->serve(QStringLiteral("/SyncStatus"), "<UpgradeStatusStage1 name=\"Living Room\"/>");
    m_client->checkUpgrade();
    QTRY_COMPARE(m_client->availability(), Client::Updating);
    const int before = m_player->requests(QStringLiteral("/SyncStatus")).size();
    QTest::qWait(2500);
    const QList<FakePlayer::Request> reads = m_player->requests(QStringLiteral("/SyncStatus"));
    QVERIFY(reads.size() > before);
    for (int i = before; i < reads.size(); ++i)
        QVERIFY2(!reads.at(i).query.hasQueryItem(QStringLiteral("timeout")), reads.at(i).target.constData());
}

void TstFirmware::checksCanBeSwitchedOff()
{
    m_client = new Client(m_nam, QStringLiteral("127.0.0.1"), m_player->port());
    m_client->setTiming(fast());
    m_client->setUpgradeChecks(false);
    m_client->start();
    QTRY_VERIFY(m_client->online());
    m_client->checkUpgrade();
    QTest::qWait(800);
    QVERIFY(m_player->requests(QStringLiteral("/upgrade")).isEmpty());
    QVERIFY(!m_client->upgradeChecked());
    m_client->setUpgradeChecks(true);
    QTRY_VERIFY(m_client->upgradeChecked());
    QCOMPARE(m_player->requests(QStringLiteral("/upgrade")).size(), 1);
}

int TstFirmware::starts() const
{
    int n = 0;
    for (const FakePlayer::Request &r : m_player->requests(QStringLiteral("/upgrade"))) {
        if (r.target == QByteArray("/upgrade?upgrade=this"))
            ++n;
        else if (r.target != QByteArray("/upgrade?upgrade=check"))
            return -1000;
    }
    return n;
}

void TstFirmware::startWithOffer()
{
    m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.20"));
    startClient();
    QTRY_VERIFY(m_client->online());
    QTRY_VERIFY(m_client->upgradeAvailable());
}

void TstFirmware::whyTheStartHasItsOwnSocket()
{
    // Qt 5.6's QNetworkAccessManager sends a request again when the server
    // reads it and closes without a byte (spec 006, Facts, Qt). If this ever
    // fails, the reason for OneShotRequest is gone.
    m_player->silenceIf(QStringLiteral("/upgrade"), isStart, FakePlayer::Drop);
    QNetworkReply *reply = m_nam->get(QNetworkRequest(QUrl(
            QStringLiteral("http://127.0.0.1:%1/upgrade?upgrade=this").arg(m_player->port()))));
    QTRY_VERIFY(reply->isFinished());
    reply->deleteLater();
    QVERIFY2(starts() > 1, qPrintable(QString::number(starts())));
}

void TstFirmware::startSendsOnceAfterAFreshCheck()
{
    startWithOffer();
    const int before = m_player->requests(QStringLiteral("/upgrade")).size();
    QSignalSpy refused(m_client, &Client::upgradeStartRefused);
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QCOMPARE(m_client->upgradePhase(), Client::UpgradeChecking);
    QTRY_COMPARE(starts(), 1);
    // A check after the call, then the start.
    const QList<FakePlayer::Request> reads = m_player->requests(QStringLiteral("/upgrade"));
    QCOMPARE(reads.size(), before + 2);
    QCOMPARE(reads.at(before).target, QByteArray("/upgrade?upgrade=check"));
    QCOMPARE(reads.at(before + 1).target, QByteArray("/upgrade?upgrade=this"));
    QVERIFY(m_client->upgradeStarted());
    QCOMPARE(m_client->upgradePhase(), Client::UpgradeStarting);
    QCOMPARE(m_client->availability(), Client::Updating);
    QCOMPARE(m_client->upgradeStartFirmware(), QStringLiteral("4.18.18"));
    QTest::qWait(1500);
    QCOMPARE(starts(), 1);
    QCOMPARE(refused.count(), 0);
}

void TstFirmware::startWithoutAVersion()
{
    // Equality only: no version on the offer and none confirmed.
    m_player->serve(QStringLiteral("/upgrade"), check(true));
    startClient();
    QTRY_VERIFY(m_client->upgradeAvailable());
    m_client->startUpgrade(QString());
    QTRY_COMPARE(starts(), 1);
}

void TstFirmware::refusedByTheFreshCheck_data()
{
    QTest::addColumn<QString>("answer");
    QTest::newRow("not available") << "not available";
    QTest::newRow("in progress") << "in progress";
    QTest::newRow("another version") << "another version";
    QTest::newRow("404") << "404";
    QTest::newRow("malformed") << "malformed";
    QTest::newRow("no answer") << "no answer";
}

void TstFirmware::refusedByTheFreshCheck()
{
    QFETCH(QString, answer);
    startWithOffer();
    if (answer == QLatin1String("not available"))
        m_player->serve(QStringLiteral("/upgrade"), check(false));
    else if (answer == QLatin1String("in progress"))
        m_player->serve(QStringLiteral("/upgrade"), check(true, true, "4.18.20"));
    else if (answer == QLatin1String("another version"))
        m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.21"));
    else if (answer == QLatin1String("404"))
        m_player->failWith(QStringLiteral("/upgrade"), 404);
    else if (answer == QLatin1String("malformed"))
        m_player->serve(QStringLiteral("/upgrade"), "<html><body>Upgrade</body></html>", "text/html");
    else
        m_player->silenceIf(QStringLiteral("/upgrade"), [](const QUrlQuery &) { return true; },
                            FakePlayer::Hold);
    QSignalSpy refused(m_client, &Client::upgradeStartRefused);
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QTRY_COMPARE_WITH_TIMEOUT(refused.count(), 1, 4000);
    QCOMPARE(m_client->upgradePhase(), Client::NoUpgrade);
    QVERIFY(!m_client->upgradeStarted());
    QTest::qWait(500);
    QCOMPARE(starts(), 0);
}

void TstFirmware::refusedWhenNotReady()
{
    // Not the current player (checks off), not running, a fixed-group
    // secondary, offline, updating: refused at once, nothing sent.
    startWithOffer();
    QSignalSpy refused(m_client, &Client::upgradeStartRefused);
    m_client->setUpgradeChecks(false);
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QCOMPARE(refused.count(), 1);
    m_client->setUpgradeChecks(true);
    m_client->stop();
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QCOMPARE(refused.count(), 2);
    m_client->start();
    QTRY_VERIFY(m_client->online());

    m_player->serve(QStringLiteral("/upgrade"), check(true, true, "4.18.20"));
    m_client->checkUpgrade();
    QTRY_COMPARE(m_client->availability(), Client::Updating);
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QCOMPARE(refused.count(), 3);

    delete m_client;
    m_client = nullptr;
    m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.20"));
    m_player->serve(QStringLiteral("/SyncStatus"),
                    syncStatus("4.18.18", " zone=\"Lounge\" zoneSlave=\"true\""));
    startClient();
    QTRY_VERIFY(m_client->syncStatus().fixedSecondary);
    QSignalSpy refusedSecondary(m_client, &Client::upgradeStartRefused);
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QCOMPARE(refusedSecondary.count(), 1);

    delete m_client;
    m_client = nullptr;
    m_player->serve(QStringLiteral("/SyncStatus"), syncStatus("4.18.18"));
    startWithOffer();
    m_player->close();
    QTRY_COMPARE(m_client->availability(), Client::Offline);
    QSignalSpy refusedOffline(m_client, &Client::upgradeStartRefused);
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QCOMPARE(refusedOffline.count(), 1);
    QCOMPARE(starts(), 0);
}

void TstFirmware::cancelledWhilePending_data()
{
    QTest::addColumn<QString>("how");
    QTest::newRow("stop") << "stop";
    QTest::newRow("checks off") << "checks off";
    QTest::newRow("status polling off") << "status polling off";
    QTest::newRow("stop and start again") << "stop and start again";
}

void TstFirmware::cancelledWhilePending()
{
    QFETCH(QString, how);
    startWithOffer();
    m_player->delay(QStringLiteral("/upgrade"), 800);
    QSignalSpy refused(m_client, &Client::upgradeStartRefused);
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QCOMPARE(m_client->upgradePhase(), Client::UpgradeChecking);
    if (how == QLatin1String("stop")) {
        m_client->stop();
    } else if (how == QLatin1String("checks off")) {
        m_client->setUpgradeChecks(false);   // another player became current
    } else if (how == QLatin1String("status polling off")) {
        m_client->setStatusPolling(false);
    } else {
        m_client->stop();
        m_client->start();
    }
    QCOMPARE(m_client->upgradePhase(), Client::NoUpgrade);
    QCOMPARE(refused.count(), 1);
    QTest::qWait(2000);
    QCOMPARE(starts(), 0);
    QVERIFY(!m_client->upgradeStarted());
}

void TstFirmware::onlyOneStart()
{
    startWithOffer();
    QSignalSpy refused(m_client, &Client::upgradeStartRefused);
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    m_client->startUpgrade(QStringLiteral("4.18.20"));   // while pending
    QCOMPARE(refused.count(), 1);
    QTRY_COMPARE(starts(), 1);
    m_client->startUpgrade(QStringLiteral("4.18.20"));   // after it was sent
    QCOMPARE(refused.count(), 2);
    QTest::qWait(1500);
    QCOMPARE(starts(), 1);
}

void TstFirmware::noRetry_data()
{
    QTest::addColumn<QString>("how");
    QTest::newRow("closed without a byte") << "drop";
    QTest::newRow("no answer before the deadline") << "hold";
    QTest::newRow("an error document") << "error";
}

void TstFirmware::noRetry()
{
    QFETCH(QString, how);
    if (how == QLatin1String("drop")) {
        m_player->silenceIf(QStringLiteral("/upgrade"), isStart, FakePlayer::Drop);
    } else if (how == QLatin1String("hold")) {
        m_player->silenceIf(QStringLiteral("/upgrade"), isStart, FakePlayer::Hold);
    } else {
        m_player->handle(QStringLiteral("/upgrade"), [](const QUrlQuery &q) -> QByteArray {
            return isStart(q) ? QByteArray("<error><message>busy</message></error>")
                              : check(true, false, "4.18.20");
        });
    }
    startWithOffer();
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QTRY_COMPARE(starts(), 1);
    // Past twice the deadline (upgradeTimeoutMs, 2 s).
    QTest::qWait(5000);
    QCOMPARE(starts(), 1);
    QVERIFY(m_client->upgradeStarted());
}

void TstFirmware::recordSurvivesANewClient_data()
{
    QTest::addColumn<QString>("how");
    QTest::newRow("address change") << "address change";
    QTest::newRow("lost and found") << "lost and found";
    QTest::newRow("removed and added") << "removed and added";
    QTest::newRow("added by address, announced, then moved") << "merged then moved";
}

void TstFirmware::recordSurvivesANewClient()
{
    QFETCH(QString, how);
    m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.20"));
    PlayerModel model;
    model.setClientTiming(fast());
    const QString id = QStringLiteral("127.0.0.1:%1").arg(m_player->port());
    const QString node = QStringLiteral("02:00:00:00:00:0A");
    if (how == QLatin1String("removed and added") || how == QLatin1String("merged then moved")) {
        QVERIFY(model.addManual(id));
        model.setCurrentId(id);
    } else {
        model.restoreCurrent(id, node);
    }
    Client *first = model.current();
    QVERIFY(first);
    QTRY_VERIFY(first->online());
    QTRY_VERIFY(first->upgradeAvailable());
    first->startUpgrade(QStringLiteral("4.18.20"));
    QTRY_COMPARE(starts(), 1);

    if (how == QLatin1String("address change")) {
        model.discovery()->handleDatagram(announce('\x0A', 20, m_player->port()));
    } else if (how == QLatin1String("merged then moved")) {
        // Recorded by address; the announcement gives the node, then the
        // player comes back at another address.
        model.discovery()->handleDatagram(announce('\x0A', 1, m_player->port()));
        QCOMPARE(model.current(), first);
        model.discovery()->handleDatagram(announce('\x0A', 20, m_player->port()));
    } else if (how == QLatin1String("lost and found")) {
        QVERIFY(model.addManual(QStringLiteral("127.0.0.30:1")));
        model.setCurrentId(QStringLiteral("127.0.0.30:1"));
        model.discovery()->handleDatagram(deletion('\x0A'));
        QCOMPARE(model.indexOf(id), -1);
        model.discovery()->handleDatagram(announce('\x0A', 1, m_player->port()));
        model.setCurrentId(id);
    } else {
        model.removeManual(id);
        QCOMPARE(model.indexOf(id), -1);
        QVERIFY(model.addManual(id));
        model.setCurrentId(id);
    }
    Client *second = model.current();
    QVERIFY(second);
    QVERIFY(second != first);
    QVERIFY(second->upgradeStarted());
    QCOMPARE(second->upgradeStartFirmware(), QStringLiteral("4.18.18"));
    QSignalSpy refused(second, &Client::upgradeStartRefused);
    second->startUpgrade(QStringLiteral("4.18.20"));
    QCOMPARE(refused.count(), 1);
    QTest::qWait(1000);
    QCOMPARE(starts(), 1);
}

void TstFirmware::pendingStartAcrossAPlayerChange_data()
{
    QTest::addColumn<QString>("how");
    QTest::newRow("address change") << "address change";
    QTest::newRow("another current player") << "another current player";
}

void TstFirmware::pendingStartAcrossAPlayerChange()
{
    // The check for a start is pending when the Client is replaced or the
    // user picks another player: nothing is sent, nothing is recorded.
    QFETCH(QString, how);
    m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.20"));
    PlayerModel model;
    model.setClientTiming(fast());
    const QString id = QStringLiteral("127.0.0.1:%1").arg(m_player->port());
    model.restoreCurrent(id, QStringLiteral("02:00:00:00:00:0A"));
    Client *first = model.current();
    QTRY_VERIFY(first->online());
    QTRY_VERIFY(first->upgradeAvailable());
    m_player->delay(QStringLiteral("/upgrade"), 800);
    first->startUpgrade(QStringLiteral("4.18.20"));
    QCOMPARE(first->upgradePhase(), Client::UpgradeChecking);
    if (how == QLatin1String("address change")) {
        model.discovery()->handleDatagram(announce('\x0A', 20, m_player->port()));
        QVERIFY(!model.current()->upgradeStarted());
    } else {
        QVERIFY(model.addManual(QStringLiteral("127.0.0.30:1")));
        model.setCurrentId(QStringLiteral("127.0.0.30:1"));
        QCOMPARE(first->upgradePhase(), Client::NoUpgrade);
    }
    QTest::qWait(2000);
    QCOMPARE(starts(), 0);
    for (int row = 0; row < model.rowCount(); ++row)
        QVERIFY(!model.client(model.idAt(row))->upgradeStarted());
}

void TstFirmware::updatingAfterAStart()
{
    startWithOffer();
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QTRY_COMPARE(m_client->upgradePhase(), Client::UpgradeStarting);
    QCOMPARE(m_client->availability(), Client::Updating);
    const int syncReads = m_player->requests(QStringLiteral("/SyncStatus")).size();

    // The player still answers as before: no sign of an update yet, so
    // still Updating, read plainly.
    QSignalSpy availability(m_client, &Client::availabilityChanged);
    QTest::qWait(2000);
    QCOMPARE(m_client->availability(), Client::Updating);
    QCOMPARE(m_client->upgradePhase(), Client::UpgradeStarting);
    QCOMPARE(availability.count(), 0);
    const QList<FakePlayer::Request> reads = m_player->requests(QStringLiteral("/SyncStatus"));
    QVERIFY(reads.size() > syncReads + 1);
    for (int i = syncReads; i < reads.size(); ++i)
        QVERIFY2(!reads.at(i).query.hasQueryItem(QStringLiteral("timeout")), reads.at(i).target.constData());

    // Installing, then silent while it restarts.
    m_player->serve(QStringLiteral("/SyncStatus"), "<UpgradeStatusStage1 name=\"Living Room\"/>");
    QTRY_COMPARE(m_client->upgradePhase(), Client::UpgradeInstalling);
    m_player->close();
    QTRY_COMPARE(m_client->upgradePhase(), Client::UpgradeRestarting);
    QCOMPARE(m_client->availability(), Client::Updating);

    // Back on the new version: online, done, and the record is cleared.
    // The check does not answer yet, as a NAD just back (evidence.md): the
    // old offer is gone all the same.
    QVERIFY(m_player->listen(m_player->port()));
    m_player->serve(QStringLiteral("/SyncStatus"), syncStatus("4.18.20"));
    m_player->failWith(QStringLiteral("/upgrade"), 503);
    QTRY_COMPARE_WITH_TIMEOUT(m_client->availability(), Client::Online, 5000);
    QCOMPARE(m_client->upgradePhase(), Client::UpgradeDone);
    QVERIFY(!m_client->upgradeStarted());
    QCOMPARE(m_client->firmwareVersion(), QStringLiteral("4.18.20"));
    QVERIFY(!m_client->upgradeAvailable());
    QVERIFY(m_client->upgradeVersion().isEmpty());
    QCOMPARE(starts(), 1);
}

void TstFirmware::boundEndsOnlyOnAnAnswer()
{
    Client::Timing t = fast();
    t.upgradeStartBoundMs = 1500;
    m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.20"));
    startClient(t);
    QTRY_VERIFY(m_client->upgradeAvailable());
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QTRY_COMPARE(m_client->upgradePhase(), Client::UpgradeStarting);

    // Silent past the bound: still Updating, nothing seen of an update.
    m_player->close();
    QTest::qWait(2500);
    QCOMPARE(m_client->availability(), Client::Updating);
    QCOMPARE(m_client->upgradePhase(), Client::UpgradeStarting);

    // An ordinary answer past the bound: the update did not start.
    QVERIFY(m_player->listen(m_player->port()));
    QTRY_COMPARE_WITH_TIMEOUT(m_client->availability(), Client::Online, 5000);
    QCOMPARE(m_client->upgradePhase(), Client::UpgradeNotStarted);
    QVERIFY(m_client->upgradeStarted());
    QSignalSpy refused(m_client, &Client::upgradeStartRefused);
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QCOMPARE(refused.count(), 1);
    QTest::qWait(1000);
    QCOMPARE(starts(), 1);
}

void TstFirmware::unfinishedKeepsTheRecord()
{
    startWithOffer();
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QTRY_COMPARE(m_client->upgradePhase(), Client::UpgradeStarting);
    m_player->serve(QStringLiteral("/upgrade"), check(true, true, "4.18.20"));
    QTRY_COMPARE(m_client->upgradePhase(), Client::UpgradeInstalling);
    // The check no longer says so, and the player is back on the same version.
    m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.20"));
    QTRY_COMPARE_WITH_TIMEOUT(m_client->availability(), Client::Online, 5000);
    QCOMPARE(m_client->upgradePhase(), Client::UpgradeUnfinished);
    QVERIFY(m_client->upgradeStarted());
    QCOMPARE(starts(), 1);
}

void TstFirmware::theMeasuredNadUpdate()
{
    // The update on the NAD C 379, 4.18.18 to 4.18.26, as measured
    // (evidence.md): ordinary answers, silent, Stage2 with child elements
    // while the check does not answer, silent again, back on the new firmware
    // while the check still does not answer, then not available. Only the
    // times are shorter, and the name is the test's. Invented: silence as a
    // refused connection (close) and the unanswered check as a held one;
    // evidence.md has only "no answer within 4 s".
    startWithOffer();
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QTRY_COMPARE(m_client->upgradePhase(), Client::UpgradeStarting);

    // Silent, before any sign of an update: still Starting.
    m_player->close();
    QTest::qWait(1500);
    QCOMPARE(m_client->upgradePhase(), Client::UpgradeStarting);
    QCOMPARE(m_client->availability(), Client::Updating);

    // Stage2 as the NAD sends it; its version attribute is not the firmware.
    QVERIFY(m_player->listen(m_player->port()));
    m_player->silenceIf(QStringLiteral("/upgrade"), [](const QUrlQuery &) { return true; },
                        FakePlayer::Hold);
    m_player->serve(QStringLiteral("/SyncStatus"),
                    "<UpgradeStatusStage2 version=\"1.97\" name=\"Living Room\" model=\"C379\">"
                    "<format>0</format><git>4.18.20</git><total>3</total><step>2</step>"
                    "<percent>1</percent><retry>0</retry><error>0</error><abortable>0</abortable>"
                    "<started>1</started></UpgradeStatusStage2>");
    QTRY_COMPARE(m_client->upgradePhase(), Client::UpgradeInstalling);
    QCOMPARE(m_client->firmwareVersion(), QStringLiteral("4.18.18"));
    QVERIFY(m_client->upgradeStarted());

    // Silent again while it restarts.
    m_player->close();
    QTRY_COMPARE(m_client->upgradePhase(), Client::UpgradeRestarting);

    // Back on the new firmware; the check is held without an answer.
    QVERIFY(m_player->listen(m_player->port()));
    m_player->serve(QStringLiteral("/SyncStatus"), syncStatus("4.18.20"));
    QTRY_COMPARE_WITH_TIMEOUT(m_client->upgradePhase(), Client::UpgradeDone, 5000);
    QCOMPARE(m_client->availability(), Client::Online);
    QVERIFY(!m_client->upgradeStarted());
    QVERIFY(!m_client->upgradeAvailable());

    // Then the check answers: nothing on offer; Updated stays.
    m_player->stopSilence(QStringLiteral("/upgrade"));
    m_player->serve(QStringLiteral("/upgrade"), check(false));
    const int checks = m_player->requests(QStringLiteral("/upgrade")).size();
    QTRY_VERIFY_WITH_TIMEOUT((m_client->checkUpgrade(),
                              m_player->requests(QStringLiteral("/upgrade")).size() > checks), 5000);
    QTest::qWait(500);  // for the answer; the state asserted does not change
    QCOMPARE(m_client->upgradePhase(), Client::UpgradeDone);
    QVERIFY(!m_client->upgradeAvailable());

    // A later offer replaces Updated.
    m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.30"));
    QTRY_VERIFY((m_client->checkUpgrade(), m_client->upgradeAvailable()));
    QCOMPARE(m_client->upgradePhase(), Client::NoUpgrade);
    QCOMPARE(starts(), 1);
}

void TstFirmware::anUpdateFromElsewhereDropsTheOffer()
{
    // Another controller updates the player: when it runs other firmware
    // than the offer was checked on, the offer is gone, also while the
    // check does not answer.
    startWithOffer();
    m_player->silenceIf(QStringLiteral("/upgrade"), [](const QUrlQuery &) { return true; },
                        FakePlayer::Hold);
    m_player->serve(QStringLiteral("/SyncStatus"), syncStatus("4.18.20"));
    m_player->setStatus("<status etag=\"e2\"><state>stop</state><title1>Track</title1>"
                        "<syncStat>s2</syncStat></status>");
    QTRY_COMPARE(m_client->firmwareVersion(), QStringLiteral("4.18.20"));
    QVERIFY(!m_client->upgradeAvailable());
    QCOMPARE(m_client->upgradePhase(), Client::NoUpgrade);
    QCOMPARE(starts(), 0);
}

void TstFirmware::canStartUpgradeFollowsItsParts()
{
    // The one condition for the start button, the notice and the dialog.
    startWithOffer();
    QTRY_VERIFY(m_client->canStartUpgrade());
    QSignalSpy changed(m_client, &Client::canStartUpgradeChanged);
    m_client->setUpgradeChecks(false);
    QVERIFY(!m_client->canStartUpgrade());
    m_client->setUpgradeChecks(true);
    QVERIFY(m_client->canStartUpgrade());
    m_client->setStatusPolling(false);
    QVERIFY(!m_client->canStartUpgrade());
    m_client->setStatusPolling(true);
    QVERIFY(m_client->canStartUpgrade());
    QCOMPARE(changed.count(), 4);

    // Offline and back.
    m_player->close();
    QTRY_VERIFY(!m_client->canStartUpgrade());
    QVERIFY(m_player->listen(m_player->port()));
    QTRY_VERIFY_WITH_TIMEOUT(m_client->canStartUpgrade(), 5000);

    // While the start's own check runs, and once it was sent: no.
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QCOMPARE(m_client->upgradePhase(), Client::UpgradeChecking);
    QVERIFY(!m_client->canStartUpgrade());
    QTRY_COMPARE(m_client->upgradePhase(), Client::UpgradeStarting);
    QVERIFY(!m_client->canStartUpgrade());
    m_client->stop();
    QVERIFY(!m_client->canStartUpgrade());
    QCOMPARE(starts(), 1);
}

void TstFirmware::becomingAFixedSecondaryHidesTheOffer()
{
    // The offer is hidden on a fixed-group secondary; joining or leaving
    // such a group is told, so what shows the offer follows.
    startWithOffer();
    QTRY_VERIFY(m_client->canStartUpgrade());
    QSignalSpy changed(m_client, &Client::upgradeChanged);
    QSignalSpy canStart(m_client, &Client::canStartUpgradeChanged);
    m_player->serve(QStringLiteral("/SyncStatus"),
                    syncStatus("4.18.18", " zone=\"Lounge\" zoneSlave=\"true\""));
    m_player->setStatus("<status etag=\"e2\"><state>stop</state><title1>Track</title1>"
                        "<syncStat>s2</syncStat></status>");
    QTRY_VERIFY(m_client->syncStatus().fixedSecondary);
    QVERIFY(!m_client->upgradeAvailable());
    QVERIFY(!m_client->canStartUpgrade());
    QCOMPARE(changed.count(), 1);
    QCOMPARE(canStart.count(), 1);

    m_player->serve(QStringLiteral("/SyncStatus"), syncStatus("4.18.18"));
    m_player->setStatus("<status etag=\"e3\"><state>stop</state><title1>Track</title1>"
                        "<syncStat>s3</syncStat></status>");
    QTRY_VERIFY(!m_client->syncStatus().fixedSecondary);
    QVERIFY(m_client->upgradeAvailable());
    QVERIFY(m_client->canStartUpgrade());
    QCOMPARE(changed.count(), 2);
    QCOMPARE(canStart.count(), 2);
}

// The player's port 80 is the same double here.
void TstFirmware::startForRestart(int boundMs)
{
    Client::Timing t = fast();
    t.restartQuietMs = 400;
    t.restartBoundMs = boundMs;
    m_player->handlePost(REBOOT, [](const QUrlQuery &, const QByteArray &) {
        return qMakePair(200, QByteArray());
    });
    startClient(t);
    m_client->setWebPort(m_player->port());
    QTRY_VERIFY(m_client->online());
    QTRY_VERIFY(m_client->upgradeChecked());
    QVERIFY(m_client->canRestart());
}

void TstFirmware::theMeasuredRestart()
{
    // As measured on the NAD C 379 (specs/015-library-restart/evidence.md): 200 at
    // once, it still answers for a moment, refuses, is silent, and is back with a
    // status without a state, then stop. Only the times are shorter.
    startForRestart();
    QSignalSpy failed(m_client, &Client::commandFailed);
    QSignalSpy can(m_client, &Client::canRestartChanged);
    const int checks = m_player->requests(QStringLiteral("/upgrade")).size();
    m_client->restart();
    QVERIFY(!m_client->canRestart());
    QCOMPARE(m_client->availability(), Client::Online);
    QTRY_COMPARE(m_client->availability(), Client::Restarting);
    QCOMPARE(can.size(), 1);
    QVERIFY(!m_client->canRestart());
    QCOMPARE(m_player->requests(QStringLiteral("/upgrade")).size(), checks + 1);
    const FakePlayer::Request request = m_player->requests(REBOOT).value(0);
    QCOMPARE(request.method, QByteArray("POST"));
    QCOMPARE(request.body, QByteArray("yes=1"));
    QCOMPARE(request.contentType, QByteArray("application/x-www-form-urlencoded"));
    QTest::qWait(200);
    QCOMPARE(m_client->availability(), Client::Restarting);

    m_player->close();
    QTest::qWait(600);
    QCOMPARE(m_client->availability(), Client::Restarting);
    const auto all = [](const QUrlQuery &) { return true; };
    m_player->silenceIf(QStringLiteral("/Status"), all, FakePlayer::Hold);
    m_player->silenceIf(QStringLiteral("/SyncStatus"), all, FakePlayer::Hold);
    QVERIFY(m_player->listen(m_player->port()));
    QTest::qWait(500);
    QCOMPARE(m_client->availability(), Client::Restarting);
    m_player->close();

    m_player->stopSilence(QStringLiteral("/Status"));
    m_player->stopSilence(QStringLiteral("/SyncStatus"));
    m_player->setStatus("<status etag=\"r1\"><syncStat>s1</syncStat></status>");
    QVERIFY(m_player->listen(m_player->port()));
    QTRY_COMPARE(m_client->availability(), Client::Online);
    QVERIFY(m_client->canRestart());
    m_player->setStatus(status("r2"));
    QTRY_COMPARE(m_client->status().state, QStringLiteral("stop"));
    QCOMPARE(restarts(), 1);
    QCOMPARE(failed.size(), 0);

    // Away again later is not a restart.
    m_player->close();
    QTRY_COMPARE(m_client->availability(), Client::Offline);
}

void TstFirmware::aRestartIsSentOnce_data()
{
    QTest::addColumn<int>("how");
    QTest::newRow("closed without an answer") << int(FakePlayer::Drop);
    QTest::newRow("kept open") << int(FakePlayer::Hold);
}

void TstFirmware::aRestartIsSentOnce()
{
    // Without an answer it counts as sent (invented: that a player does this).
    QFETCH(int, how);
    startForRestart();
    m_player->stopHandling(REBOOT);
    m_player->silenceIf(REBOOT, [](const QUrlQuery &) { return true; }, FakePlayer::Silence(how));
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->restart();
    m_client->restart();   // refused: one runs
    QCOMPARE(failed.size(), 1);
    QTRY_COMPARE(m_client->availability(), Client::Restarting);
    QTRY_COMPARE(m_client->availability(), Client::Online);
    QTest::qWait(300);
    QCOMPARE(restarts(), 1);
    QCOMPARE(failed.size(), 1);
}

void TstFirmware::aRestartThatIsNotAccepted_data()
{
    QTest::addColumn<int>("http");   // 0: nothing listens there
    QTest::newRow("an error") << 500;
    QTest::newRow("not there") << 404;
    QTest::newRow("no connection") << 0;
}

void TstFirmware::aRestartThatIsNotAccepted()
{
    QFETCH(int, http);   // invented
    startForRestart();
    if (http) {
        m_player->failWith(REBOOT, http);
    } else {
        FakePlayer gone;
        QVERIFY(gone.listen());
        m_client->setWebPort(gone.port());
        gone.close();
    }
    QSignalSpy failed(m_client, &Client::commandFailed);
    QSignalSpy availability(m_client, &Client::availabilityChanged);
    m_client->restart();
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(0).toString(), REBOOT);
    QVERIFY(m_client->canRestart());
    QTest::qWait(300);
    QCOMPARE(availability.size(), 0);
}

void TstFirmware::noRestartDuringAnUpdate()
{
    startForRestart();
    m_player->serve(QStringLiteral("/upgrade"), check(true, true));
    QSignalSpy refused(m_client, &Client::restartRefused);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->restart();
    QTRY_COMPARE(refused.size(), 1);
    QCOMPARE(m_client->availability(), Client::Updating);
    QVERIFY(!m_client->canRestart());
    QTest::qWait(300);
    QCOMPARE(restarts(), 0);
    QCOMPARE(failed.size(), 0);
}

void TstFirmware::aRestartWithoutAnAnswerToTheCheck()
{
    // A player that is just back does not answer it (spec 006). It is not waited
    // for as long as the check every hour is.
    startForRestart();
    m_player->silenceIf(QStringLiteral("/upgrade"), [](const QUrlQuery &) { return true; },
                        FakePlayer::Hold);
    Client::Timing t = fast();
    t.commandTimeoutMs = 300;
    t.upgradeTimeoutMs = 60000;
    m_client->setTiming(t);
    m_client->restart();
    QTRY_COMPARE(restarts(), 1);
    QTRY_COMPARE(m_client->availability(), Client::Restarting);
}

void TstFirmware::offlineDuringTheCheck()
{
    startForRestart();
    m_player->delay(QStringLiteral("/upgrade"), 1500);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->restart();
    QTRY_COMPARE(m_player->requests(QStringLiteral("/upgrade")).size(), 2);
    m_player->failWith(QStringLiteral("/Status"), 500);
    m_player->failWith(QStringLiteral("/SyncStatus"), 500);
    QTRY_COMPARE(m_client->availability(), Client::Offline);
    QTRY_COMPARE(failed.size(), 1);
    QVERIFY(!m_client->canRestart());
    QCOMPARE(restarts(), 0);
}

void TstFirmware::anotherPlayerDuringTheCheck()
{
    startForRestart();
    m_client->setSyncWatch(true);   // it stays, as a member of the other's group
    m_player->delay(QStringLiteral("/upgrade"), 300);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->restart();
    m_client->setStatusPolling(false);
    QTest::qWait(600);
    QCOMPARE(restarts(), 0);
    QCOMPARE(failed.size(), 0);
    m_client->setStatusPolling(true);
    QTRY_VERIFY(m_client->canRestart());
}

void TstFirmware::noUpdateWhileARestartIsAsked()
{
    m_player->serve(QStringLiteral("/upgrade"), check(true, false, "4.18.20"));
    startForRestart();
    QVERIFY(m_client->canStartUpgrade());
    m_client->restart();
    QVERIFY(!m_client->canStartUpgrade());
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QTRY_COMPARE(m_client->availability(), Client::Restarting);
    QTRY_VERIFY(m_client->canStartUpgrade());
    QCOMPARE(starts(), 0);

    // Nor the other way round.
    m_client->startUpgrade(QStringLiteral("4.18.20"));
    QCOMPARE(m_client->upgradePhase(), Client::UpgradeChecking);
    QVERIFY(!m_client->canRestart());
    m_client->restart();
    QTRY_COMPARE(starts(), 1);
    QCOMPARE(restarts(), 1);
}

void TstFirmware::aRestartThatDoesNotHappen()
{
    // Accepted, but the player stays (invented).
    startForRestart();
    m_client->restart();
    QTRY_COMPARE(m_client->availability(), Client::Restarting);
    QTRY_COMPARE(m_client->availability(), Client::Online);
    QVERIFY(m_client->canRestart());
}

void TstFirmware::anAnswerBeforeItGoesAway()
{
    // Another player chosen and this one again, at once: the player still answers,
    // and is not asked yet.
    startForRestart();
    Client::Timing t = fast();
    t.restartQuietMs = 2000;
    m_client->setTiming(t);
    m_client->restart();
    QTRY_COMPARE(m_client->availability(), Client::Restarting);
    m_client->setStatusPolling(false);
    const int before = m_player->requests(QStringLiteral("/Status")).size();
    m_client->setStatusPolling(true);
    QTest::qWait(500);
    QCOMPARE(m_player->requests(QStringLiteral("/Status")).size(), before);

    // What the watch reads then does not end the restart.
    m_client->setStatusPolling(false);
    m_client->setSyncWatch(true);
    QTRY_COMPARE_WITH_TIMEOUT(m_client->availability(), Client::Online, 1000);
    m_player->close();
    QTRY_COMPARE(m_client->availability(), Client::Restarting);
}

void TstFirmware::thePollsFromBeforeARestartEnd()
{
    // The player holds both; what it answers as the sound stops is not its return,
    // and a connection it left behind is not waited for.
    startForRestart();
    Client::Timing t = fast();
    t.restartQuietMs = 2000;
    m_client->setTiming(t);
    m_client->setSyncWatch(true);
    const QString sync = QStringLiteral("/SyncStatus");
    QTRY_VERIFY(!m_player->requests(sync).isEmpty()
                && m_player->requests(sync).last().query.hasQueryItem(QStringLiteral("etag")));
    QTest::qWait(350);
    m_client->restart();
    QTRY_COMPARE(m_client->availability(), Client::Restarting);
    const int polls = m_player->requests(QStringLiteral("/Status")).size();
    const int watches = m_player->requests(sync).size();
    m_player->setStatus(status("stopped"));
    QTRY_VERIFY(m_player->requests(sync).size() > watches);
    QVERIFY(!m_player->requests(sync).last().query.hasQueryItem(QStringLiteral("etag")));
    QTest::qWait(700);
    QCOMPARE(m_client->availability(), Client::Restarting);
    QCOMPARE(m_player->requests(QStringLiteral("/Status")).size(), polls);
}

void TstFirmware::aRestartThatTakesTooLong()
{
    startForRestart(3000);
    Client::Timing t = fast();
    t.restartQuietMs = 400;
    t.restartBoundMs = 3000;
    t.backoffInitialMs = t.backoffMaxMs = 20000;   // it does not wait for the next poll
    m_client->setTiming(t);
    m_client->restart();
    QTRY_COMPARE(m_client->availability(), Client::Restarting);
    m_player->close();
    QTest::qWait(2000);
    QCOMPARE(m_client->availability(), Client::Restarting);
    QTRY_COMPARE(m_client->availability(), Client::Offline);
}

void TstFirmware::aStopEndsARestart_data()
{
    QTest::addColumn<QString>("slow");
    QTest::newRow("during the check") << QStringLiteral("/upgrade");
    QTest::newRow("before its answer") << REBOOT;
    QTest::newRow("while it restarts") << QString();
}

void TstFirmware::aStopEndsARestart()
{
    QFETCH(QString, slow);
    startForRestart();
    if (!slow.isEmpty())
        m_player->delay(slow, 300);
    const int before = m_player->requests(slow).size();
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->restart();
    if (slow.isEmpty())
        QTRY_COMPARE(m_client->availability(), Client::Restarting);
    else
        QTRY_COMPARE(m_player->requests(slow).size(), before + 1);
    m_client->stop();
    QVERIFY(m_client->availability() != Client::Restarting);
    QTest::qWait(500);
    QVERIFY(m_client->availability() != Client::Restarting);
    QCOMPARE(restarts(), slow == QLatin1String("/upgrade") ? 0 : 1);
    QCOMPARE(failed.size(), 0);
    m_client->start();
    QTRY_VERIFY(m_client->canRestart());
}

void TstFirmware::aRestartOfAPlayerNotCurrentAnymore()
{
    // Another player was chosen: only the watch reads this one (Players).
    startForRestart();
    m_client->setSyncWatch(true);
    m_client->restart();
    QTRY_COMPARE(m_client->availability(), Client::Restarting);
    m_client->setStatusPolling(false);
    m_player->close();
    QTest::qWait(600);
    QCOMPARE(m_client->availability(), Client::Restarting);
    QVERIFY(m_player->listen(m_player->port()));
    QTRY_COMPARE(m_client->availability(), Client::Online);

    // Away again later is not a restart.
    m_player->close();
    QTRY_COMPARE(m_client->availability(), Client::Offline);
}

QTEST_MAIN(TstFirmware)
#include "tst_firmware.moc"
