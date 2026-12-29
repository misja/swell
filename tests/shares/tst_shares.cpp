// SPDX-License-Identifier: MIT
// Network shares and reindexing (spec 011) against a FakePlayer that answers
// as the NAD did in the measurement of 2026-12-29
// (specs/011-music-library/evidence.md). Names and passwords are invented.
#include <QtTest>
#include <QNetworkAccessManager>

#include "client.h"
#include "fakeplayer.h"
#include "timing.h"

using namespace BluOS;

class TstShares : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { qRegisterMetaType<Client::ShareError>(); }   // for QSignalSpy
    void init();
    void cleanup();

    void theListIsRead_data();
    void theListIsRead();
    void aFailedReadKeepsTheList();
    void addSendsTheForm_data();
    void addSendsTheForm();
    void aFailedAddIsReported_data();
    void aFailedAddIsReported();
    void anAddWithoutAnAnswerReadsTheList();
    void theFormIsNotSentOnAfterARedirect();
    void aRemoveOrReindexWithoutAnAnswerIsReported();
    void removeSendsTheName();
    void aFailedRemoveIsReported();
    void reindexIsShown();
    void aFailedReindexIsReported();
    void oneChangeAtATime();
    void aReadDuringAChangeSendsNothing();
    void aReadFromBeforeAChangeDoesNotCount();
    void aNewerReadReplacesOne();
    void aStopEndsARead();
    void aStopEndsAReadThatWaits();
    void nothingIsSentWhileAway();

private:
    void publish(int indexing);
    int posts(const char *path) const;

    QNetworkAccessManager *m_nam = nullptr;
    FakePlayer *m_player = nullptr;
    Client *m_client = nullptr;
    QStringList m_names;
    QHash<QString, QString> m_users;
    int m_etag = 0;
};

static const QString ADD = QStringLiteral("/cp/AddShare");
static const QString REMOVE = QStringLiteral("/cp/RemoveShare");
static const QString LIST = QStringLiteral("/cp/Shares");
static const QString MUSIC = QStringLiteral("\\\\computer\\music");

// A form value as the player decodes it.
static QString field(const QByteArray &body, const char *name)
{
    const QByteArray key = QByteArray(name) + '=';
    for (const QByteArray &pair : body.split('&')) {
        if (pair.startsWith(key)) {
            const QByteArray value = pair.mid(key.size()).replace('+', ' ');
            return QString::fromUtf8(QByteArray::fromPercentEncoding(value));
        }
    }
    return QStringLiteral("(missing)");
}

void TstShares::publish(int indexing)
{
    m_player->setStatus("<status etag=\"e" + QByteArray::number(++m_etag)
                        + "\"><state>stop</state><indexing>" + QByteArray::number(indexing)
                        + "</indexing><syncStat>s</syncStat></status>");
}

int TstShares::posts(const char *path) const
{
    return m_player->requests(QString::fromLatin1(path)).size();
}

void TstShares::init()
{
    m_nam = new QNetworkAccessManager(this);
    m_player = new FakePlayer(this);
    QVERIFY(m_player->listen());
    m_names = QStringList { MUSIC };
    m_users.clear();
    m_player->serve(QStringLiteral("/SyncStatus"),
                    "<SyncStatus etag=\"s\" syncStat=\"s\" name=\"Den\" volume=\"20\"/>");
    m_player->serve(QStringLiteral("/Presets"), "<presets prid=\"1\"/>");
    m_player->serve(QStringLiteral("/RadioBrowse"), "<radiotime service=\"Capture\"/>");
    m_player->handle(LIST, [this](const QUrlQuery &) {
        QByteArray xml = "<shares count=\"" + QByteArray::number(m_names.size()) + "\">\n";
        for (const QString &name : m_names) {
            xml += "<share>\n<sharename>" + name.toHtmlEscaped().toUtf8()
                    + "</sharename>\n<username>" + m_users.value(name).toHtmlEscaped().toUtf8()
                    + "</username>\n</share>\n";
        }
        return xml + "\n</shares>";
    });
    // The share `refused` stands for an unknown computer or folder and for a
    // wrong password: the player answers all three alike.
    m_player->handlePost(ADD, [this](const QUrlQuery &, const QByteArray &body) {
        const QByteArray mounted = "<error><message>Share already mounted</message></error>";
        const QString name = field(body, "sharename");
        if (m_names.contains(name))
            return qMakePair(200, mounted);
        if (name.endsWith(QLatin1String("refused")))
            return qMakePair(200, QByteArray("<error><message>Addshare failed</message></error>"));
        m_names.append(name);
        m_users.insert(name, field(body, "username"));
        publish(1);
        return qMakePair(200, QByteArray("<addshare><message>Share added</message></addshare>"));
    });
    m_player->handlePost(REMOVE, [this](const QUrlQuery &, const QByteArray &body) {
        if (!m_names.removeOne(field(body, "sharename")))
            return qMakePair(200, QByteArray("<error><message>Share not found</message></error>"));
        publish(1);
        const QByteArray removed = "<removeshare><message>Share removed</message></removeshare>";
        return qMakePair(200, removed);
    });
    m_player->handle(QStringLiteral("/Reindex"), [this](const QUrlQuery &) {
        publish(1);
        return QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<indexing>1</indexing>");
    });
    publish(0);

    m_client = new Client(m_nam, QStringLiteral("127.0.0.1"), m_player->port());
    m_client->setTiming(fastTiming());
    m_client->start();
    QTRY_VERIFY(m_client->online());
}

void TstShares::cleanup()
{
    delete m_client;
    m_client = nullptr;
    delete m_player;
    m_player = nullptr;
    delete m_nam;
    m_nam = nullptr;
}

void TstShares::theListIsRead_data()
{
    QTest::addColumn<QStringList>("names");
    QTest::newRow("none") << QStringList();
    QTest::newRow("one") << QStringList { MUSIC };
    QTest::newRow("two") << QStringList { MUSIC, QStringLiteral("\\\\computer\\Rock & Pop") };
}

void TstShares::theListIsRead()
{
    QFETCH(QStringList, names);
    m_names = names;
    QVERIFY(!m_client->sharesRead());
    m_client->refreshShares();
    QTRY_VERIFY(m_client->sharesRead());
    QStringList read;
    for (const Share &s : m_client->shares())
        read << s.name;
    QCOMPARE(read, names);
}

void TstShares::aFailedReadKeepsTheList()
{
    m_player->failWith(LIST, 404);
    m_client->refreshShares();
    QTRY_COMPARE(m_player->requests(LIST).size(), 1);
    QTest::qWait(100);
    QVERIFY(!m_client->sharesRead());

    m_player->stopFailing(LIST);
    m_client->refreshShares();
    QTRY_COMPARE(m_client->shares().size(), 1);

    m_player->failWith(LIST, 500);
    m_client->refreshShares();
    QTRY_COMPARE(m_player->requests(LIST).size(), 3);
    QTest::qWait(100);
    QCOMPARE(m_client->shares().size(), 1);
}

void TstShares::addSendsTheForm_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("user");
    QTest::addColumn<QString>("password");
    QTest::addColumn<QByteArray>("form");
    QTest::newRow("no account") << "\\\\computer\\new" << "" << ""
        << QByteArray("sharename=%5C%5Ccomputer%5Cnew&username=&password=");
    QTest::newRow("reserved characters") << QStringLiteral("\\\\computer\\R&B + \u00e9")
        << "a b" << " p&1+2%3=\\ "
        << QByteArray("sharename=%5C%5Ccomputer%5CR%26B%20%2B%20%C3%A9&username=a%20b"
                      "&password=%20p%261%2B2%253%3D%5C%20");
}

void TstShares::addSendsTheForm()
{
    QFETCH(QString, name);
    QFETCH(QString, user);
    QFETCH(QString, password);
    QFETCH(QByteArray, form);
    QSignalSpy added(m_client, &Client::shareAdded);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->addShare(name, user, password);
    QVERIFY(m_client->sharesBusy());
    QTRY_COMPARE(added.size(), 1);
    QCOMPARE(added.at(0).at(0).toString(), name);
    QVERIFY(!m_client->sharesBusy());
    QCOMPARE(failed.size(), 0);

    const FakePlayer::Request sent = m_player->requests(ADD).value(0);
    QCOMPARE(sent.method, QByteArray("POST"));
    QCOMPARE(sent.contentType, QByteArray("application/x-www-form-urlencoded"));
    QCOMPARE(sent.target, QByteArray("/cp/AddShare"));   // nothing in the URL
    QCOMPARE(sent.body, form);
    QCOMPARE(field(sent.body, "password"), password);

    // The list follows, and so does the indexing the player starts itself.
    QTRY_COMPARE(m_client->shares().size(), 2);
    QCOMPARE(m_client->shares().at(1).name, name);
    QCOMPARE(m_client->shares().at(1).userName, user);
    QTRY_COMPARE(m_client->indexing(), 1);
    QCOMPARE(posts("/Reindex"), 0);
}

void TstShares::aFailedAddIsReported_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<int>("http");
    QTest::addColumn<QByteArray>("answer");   // empty: as measured
    QTest::addColumn<int>("error");           // -1: commandFailed
    QTest::newRow("refused") << "\\\\computer\\refused" << 0 << QByteArray()
        << int(Client::ShareRefused);
    QTest::newRow("already there") << MUSIC << 0 << QByteArray() << int(Client::ShareExists);
    // Invented:
    QTest::newRow("the password repeated") << "\\\\computer\\new" << 200
        << QByteArray("<error><message>bad password s3cret&amp;1</message></error>")
        << int(Client::ShareRefused);
    QTest::newRow("another document") << "\\\\computer\\new" << 200
        << QByteArray("<html>s3cret&amp;1</html>") << -1;
    QTest::newRow("an error status") << "\\\\computer\\new" << 500
        << QByteArray("<addshare><message>s3cret&amp;1</message></addshare>") << -1;
}

void TstShares::aFailedAddIsReported()
{
    QFETCH(QString, name);
    QFETCH(int, http);
    QFETCH(QByteArray, answer);
    QFETCH(int, error);
    if (http) {
        m_player->handlePost(ADD, [http, answer](const QUrlQuery &, const QByteArray &) {
            return qMakePair(http, answer);
        });
    }
    QSignalSpy added(m_client, &Client::shareAdded);
    QSignalSpy failed(m_client, &Client::shareAddFailed);
    QSignalSpy command(m_client, &Client::commandFailed);
    m_client->addShare(name, QStringLiteral("someone"), QStringLiteral("s3cret&1"));
    QTRY_COMPARE(failed.size() + command.size(), 1);   // one notice
    if (error < 0) {
        QCOMPARE(command.size(), 1);
        QVERIFY(!command.at(0).at(1).toString().contains(QLatin1String("s3cret")));
    } else {
        QCOMPARE(failed.size(), 1);
        QCOMPARE(int(failed.at(0).at(0).value<Client::ShareError>()), error);
    }
    QVERIFY(!m_client->sharesBusy());
    QTRY_COMPARE(m_client->shares().size(), 1);
    QCOMPARE(added.size(), 0);
    QCOMPARE(posts("/cp/AddShare"), 1);
}

void TstShares::anAddWithoutAnAnswerReadsTheList()
{
    Client::Timing t = fastTiming();
    t.commandTimeoutMs = 1000;
    m_client->setTiming(t);
    // Carried out, but answered too late (invented).
    m_player->delay(ADD, 3000);
    m_names << QStringLiteral("\\\\computer\\late");
    QSignalSpy failed(m_client, &Client::shareAddFailed);
    m_client->addShare(QStringLiteral("\\\\computer\\late"), QString(), QString());
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(0).value<Client::ShareError>(), Client::ShareNoAnswer);
    QTRY_COMPARE(m_client->shares().size(), 2);
    QCOMPARE(posts("/cp/AddShare"), 1);
}

void TstShares::theFormIsNotSentOnAfterARedirect()
{
    FakePlayer other;
    QVERIFY(other.listen());
    other.serve(ADD, "<addshare><message>Share added</message></addshare>");
    FakePlayer player;
    QVERIFY(player.listen());
    player.serve(QStringLiteral("/SyncStatus"),
                 "<SyncStatus etag=\"s\" syncStat=\"s\" name=\"Den\"/>");
    player.setStatus("<status etag=\"e\"><state>stop</state><syncStat>s</syncStat></status>");
    player.redirect(ADD, QUrl(QStringLiteral("http://127.0.0.1:%1/cp/AddShare").arg(other.port())));
    Client client(m_nam, QStringLiteral("127.0.0.1"), player.port());
    client.setTiming(fastTiming());
    client.start();
    QTRY_VERIFY(client.online());
    QSignalSpy added(&client, &Client::shareAdded);
    QSignalSpy failed(&client, &Client::commandFailed);
    client.addShare(QStringLiteral("\\\\computer\\new"), QString(), QStringLiteral("s3cret"));
    QTRY_COMPARE(added.size() + failed.size(), 1);
    QCOMPARE(failed.size(), 1);
    QCOMPARE(player.requests(ADD).size(), 1);
    QTest::qWait(200);
    QCOMPARE(other.requests().size(), 0);
}

void TstShares::aRemoveOrReindexWithoutAnAnswerIsReported()
{
    Client::Timing t = fastTiming();
    t.commandTimeoutMs = 1000;
    m_client->setTiming(t);
    m_player->delay(REMOVE, 3000);   // invented
    m_player->delay(QStringLiteral("/Reindex"), 3000);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->removeShare(MUSIC);
    QTRY_COMPARE(failed.size(), 1);
    QVERIFY(!m_client->sharesBusy());
    m_client->reindex();
    QTRY_COMPARE(failed.size(), 2);
    QVERIFY(!m_client->sharesBusy());
    QCOMPARE(posts("/cp/RemoveShare"), 1);
    QCOMPARE(posts("/Reindex"), 1);
}

void TstShares::removeSendsTheName()
{
    m_names << QStringLiteral("\\\\computer\\R&B");
    m_client->refreshShares();
    QTRY_COMPARE(m_client->shares().size(), 2);
    QSignalSpy removed(m_client, &Client::shareRemoved);
    m_client->removeShare(m_client->shares().at(1).name);
    QTRY_COMPARE(removed.size(), 1);
    QCOMPARE(m_player->requests(REMOVE).value(0).body,
             QByteArray("sharename=%5C%5Ccomputer%5CR%26B"));
    QTRY_COMPARE(m_client->shares().size(), 1);
    QCOMPARE(m_client->shares().at(0).name, MUSIC);
}

void TstShares::aFailedRemoveIsReported()
{
    QSignalSpy failed(m_client, &Client::commandFailed);
    QSignalSpy removed(m_client, &Client::shareRemoved);
    m_client->removeShare(QStringLiteral("\\\\computer\\gone"));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(1).toString(), QStringLiteral("Share not found"));
    QTRY_COMPARE(m_client->shares().size(), 1);
    // Without a name nothing is sent.
    m_client->removeShare(QString());
    QCOMPARE(failed.size(), 2);
    QTest::qWait(100);
    QCOMPARE(posts("/cp/RemoveShare"), 1);
    QCOMPARE(removed.size(), 0);
}

void TstShares::reindexIsShown()
{
    QCOMPARE(m_client->indexing(), 0);
    m_client->reindex();
    QVERIFY(m_client->sharesBusy());
    QTRY_COMPARE(m_client->indexing(), 1);
    QTRY_VERIFY(!m_client->sharesBusy());
    publish(500);
    QTRY_COMPARE(m_client->indexing(), 500);
    publish(0);
    QTRY_COMPARE(m_client->indexing(), 0);
    QCOMPARE(posts("/Reindex"), 1);
}

void TstShares::aFailedReindexIsReported()
{
    m_player->handle(QStringLiteral("/Reindex"), [](const QUrlQuery &) {
        return QByteArray("<error><message>invented</message></error>");
    });
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->reindex();
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(1).toString(), QStringLiteral("invented"));
    QVERIFY(!m_client->sharesBusy());
}

void TstShares::oneChangeAtATime()
{
    QSignalSpy added(m_client, &Client::shareAdded);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->addShare(QStringLiteral("\\\\computer\\new"), QString(), QString());
    m_client->addShare(QStringLiteral("\\\\computer\\second"), QString(), QString());
    m_client->removeShare(MUSIC);
    m_client->reindex();
    QCOMPARE(failed.size(), 3);
    QTRY_COMPARE(added.size(), 1);
    QTest::qWait(400);
    QCOMPARE(posts("/cp/AddShare"), 1);
    QCOMPARE(posts("/cp/RemoveShare"), 0);
    QCOMPARE(posts("/Reindex"), 0);
}

void TstShares::aReadDuringAChangeSendsNothing()
{
    m_client->addShare(QStringLiteral("\\\\computer\\new"), QString(), QString());
    m_client->refreshShares();
    QTRY_COMPARE(m_client->shares().size(), 2);
    QTest::qWait(400);
    QCOMPARE(m_player->requests(LIST).size(), 1);
}

void TstShares::aReadFromBeforeAChangeDoesNotCount()
{
    // The first read would be answered after the change and before the next
    // read is due (300 ms), with the list as it was (invented).
    m_player->handle(LIST, [this](const QUrlQuery &) {
        const QByteArray one = "<shares><share><sharename>x</sharename></share></shares>";
        return m_player->requests(LIST).size() == 1 ? QByteArray("<shares></shares>") : one;
    });
    m_player->delay(LIST, 150);
    QSignalSpy changed(m_client, &Client::sharesChanged);
    m_client->refreshShares();
    QTRY_COMPARE(m_player->requests(LIST).size(), 1);
    m_client->addShare(QStringLiteral("\\\\computer\\new"), QString(), QString());
    QTRY_COMPARE(m_client->shares().size(), 1);
    QCOMPARE(m_player->requests(LIST).size(), 2);
    QCOMPARE(changed.size(), 1);
}

void TstShares::aNewerReadReplacesOne()
{
    // The first read hangs; its answer, after the second's, would be an old
    // list (invented).
    int answers = 0;
    m_player->handle(LIST, [&answers](const QUrlQuery &) {
        const QByteArray one = "<shares><share><sharename>x</sharename></share></shares>";
        return ++answers == 1 ? one : QByteArray("<shares></shares>");
    });
    m_player->delay(LIST, 800);
    QSignalSpy changed(m_client, &Client::sharesChanged);
    m_client->refreshShares();
    QTRY_COMPARE(m_player->requests(LIST).size(), 1);
    m_player->delay(LIST, 0);
    m_client->refreshShares();
    QTRY_COMPARE(changed.size(), 1);
    QCOMPARE(m_player->requests(LIST).size(), 2);
    QTest::qWait(1000);
    QCOMPARE(changed.size(), 1);
    QCOMPARE(m_client->shares().size(), 1);
}

void TstShares::aStopEndsARead()
{
    m_player->delay(LIST, 300);
    QSignalSpy changed(m_client, &Client::sharesChanged);
    m_client->refreshShares();
    QTRY_COMPARE(m_player->requests(LIST).size(), 1);
    m_client->stop();
    QTest::qWait(400);
    QCOMPARE(changed.size(), 0);
    m_client->start();
    QTRY_VERIFY(m_client->online());
    m_client->refreshShares();
    QTRY_COMPARE(changed.size(), 1);
    QCOMPARE(m_client->shares().size(), 1);
}

void TstShares::aStopEndsAReadThatWaits()
{
    // The second read waits for the one-second rule.
    m_client->refreshShares();
    QTRY_VERIFY(m_client->sharesRead());
    m_client->refreshShares();
    m_client->stop();
    QTest::qWait(400);
    QCOMPARE(m_player->requests(LIST).size(), 1);
}

void TstShares::nothingIsSentWhileAway()
{
    QSignalSpy failed(m_client, &Client::commandFailed);
    QSignalSpy notAdded(m_client, &Client::shareAddFailed);
    m_client->stop();
    QVERIFY(m_client->online());   // a stopped client keeps its last availability
    m_client->addShare(QStringLiteral("\\\\computer\\new"), QString(), QString());
    m_client->removeShare(MUSIC);
    m_client->reindex();
    m_client->refreshShares();
    QCOMPARE(failed.size(), 2);
    QCOMPARE(notAdded.size(), 1);
    QCOMPARE(notAdded.at(0).at(0).value<Client::ShareError>(), Client::ShareNoAnswer);
    QVERIFY(!m_client->sharesBusy());
    QTest::qWait(400);
    QCOMPARE(posts("/cp/AddShare") + posts("/cp/RemoveShare"), 0);
    QCOMPARE(posts("/Reindex") + posts("/cp/Shares"), 0);
}

QTEST_GUILESS_MAIN(TstShares)
#include "tst_shares.moc"
