// SPDX-License-Identifier: MIT
// The audio settings (spec 013), and those of the player itself (spec 014) that
// go the same way, against a FakePlayer that answers as the NAD did in the
// measurements of 2027-01-01 (evidence.md of both); anything else is marked
// invented.
#include <QtTest>
#include <QNetworkAccessManager>

#include "client.h"
#include "fakeplayer.h"
#include "timing.h"

using namespace BluOS;

class TstAudio : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theSettingsAreRead();
    void aFailedFirstRead();
    void aFailedReadKeepsTheLastValues();
    void aSettingIsSent_data();
    void aSettingIsSent();
    void aSettingThatIsNotOfferedIsNotSent_data();
    void aSettingThatIsNotOfferedIsNotSent();
    void aSettingWithoutAPathIsNotSent();
    void theValueItHasIsNotSent();
    void aLateValueIsReadAgain();
    void aValueThatDoesNotChangeIsReported();
    void aFailedChangeIsReported_data();
    void aFailedChangeIsReported();
    void aChangeWithoutAnAnswerIsReported();
    void anUnreadResultIsReported();
    void aRedirectIsNotFollowed();
    void aResetIsReadTwice();
    void aReadFromBeforeAChangeDoesNotCount();
    void theResultIsReadAtOnce();
    void changesWaitForEachOther();
    void backToTheValueUnderWay();
    void aChangeThatBecameImpossibleIsDropped();
    void theOthersGoOnAfterARefusal();
    void theOthersAreDropped_data();
    void theOthersAreDropped();
    void droppedOnesAreToldAtOnce();
    void theInputsAreReadWhileAResultIsDue();
    void nothingIsSentWhileOfflineOrStopped();
    void aStopEndsAChange_data();
    void aStopEndsAChange();
    void thePlayersSettingIsSent_data();
    void thePlayersSettingIsSent();
    void aNameThePlayerRefuses();
    void aPageReadRightAfterTheOther();
    void thePagesDoNotMix();
    void aStopEndsTheChangesOfBothPages();
    void theLibrarysSettingsAreSent();
    void aLibrarySettingThatIsRefused();

private:
    QByteArray page() const;
    QByteArray libraryPage() const;
    QByteArray playerPage() const;
    QString playerValue(const QString &key) const;
    void readPlayer();
    QString value(const QString &key) const;
    int sent(const QString &path) const { return m_player->requests(path).size(); }
    QList<QByteArray> posted() const;
    void read();

    QNetworkAccessManager *m_nam = nullptr;
    FakePlayer *m_player = nullptr;
    Client *m_client = nullptr;
    QHash<QString, QString> m_values;
    QHash<QString, QString> m_late;   // what the next read still gives
    bool m_limitsLate = false;
};

static const QString SETTINGS = QStringLiteral("/Settings");
static const QString SETTING = QStringLiteral("/setting");
static const QString MODES = QStringLiteral("/audiomodes");
static const QString ALSA = QStringLiteral("/alsa_setting");
static const QString NAME = QStringLiteral("/Name");
static const QString BASS = QStringLiteral("eq-bass");
static const QString LIMITS = QStringLiteral("volumeLimits");

static QHash<QString, QString> defaults()
{
    return { { QStringLiteral("subwoofer"), QStringLiteral("default") },
             { QStringLiteral("eq-crossover"), QStringLiteral("80") },
             { QStringLiteral("channelMode"), QStringLiteral("default") },
             { LIMITS, QStringLiteral("-80,0") },
             { QStringLiteral("eq-switch"), QStringLiteral("ON") },
             { BASS, QStringLiteral("0") },
             { QStringLiteral("nodename"), QStringLiteral("Den") },
             { QStringLiteral("ledbrightness"), QStringLiteral("default") },
             { QStringLiteral("lcd-volumedisplay"), QStringLiteral("OFF") },
             { QStringLiteral("resizeall"), QStringLiteral("ON") },
             { QStringLiteral("server"), QStringLiteral("OFF") } };
}

// As measured, without some of the settings. "broken" is invented.
QByteArray TstAudio::page() const
{
    const auto setting = [this](const char *key, const char *attributes, const char *content) {
        const QString name = QString::fromLatin1(key);
        return QByteArray("<setting name=\"") + key + "\" value=\""
                + m_late.value(name, m_values.value(name)).toUtf8() + "\" " + attributes + ">"
                + content + "</setting>";
    };
    return "<settings pageId=\"audio\">"
           "<menuGroup id=\"audio\" url=\"http://192.0.2.1:11000/audiomodes\">"
            + setting("subwoofer", "class=\"list\" url=\"http://192.0.2.1:11000/audiomodes\"",
                      "<value name=\"default\"/><value name=\"withsub\"/>"
                      "<value name=\"withsub2\"/>")
            + setting("eq-crossover",
                      "class=\"range\" hideIfDisabled=\"true\""
                      " url=\"http://192.0.2.1:11000/alsa_setting\"",
                      "<value min=\"40\" max=\"200\" step=\"10\" units=\"Hz\"/>"
                      "<dependsOn name=\"subwoofer\"><value>withsub</value><value>withsub2</value>"
                      "</dependsOn>")
            + setting("channelMode", "class=\"list\" url=\"http://192.0.2.1:11000/audiomodes\"",
                      "<value name=\"default\"/><value name=\"mono\"/>")
            + setting("volumeLimits",
                      "class=\"dual-range\" url=\"http://192.0.2.1:11000/audiomodes\"",
                      "<value min=\"-80\" max=\"12\" minRange=\"30\" units=\"dB\"/>")
            + setting("eq-switch", "class=\"boolean\" url=\"/setting\"", "")
            + setting("eq-bass", "class=\"range\" url=\"/setting\"",
                      "<value min=\"-7\" max=\"7\" units=\"dB\"/>"
                      "<dependsOn name=\"eq-switch\" value=\"ON\"/>")
            + "<setting name=\"reset\" class=\"button\""
              " url=\"http://192.0.2.1:11000/alsa_setting\"/>"
              "<setting name=\"broken\" class=\"dual-range\" value=\"x\"/>"
              "</menuGroup></settings>";
}

// As measured (spec 014), shortened.
QByteArray TstAudio::playerPage() const
{
    const auto value = [this](const char *key) {
        return m_values.value(QString::fromLatin1(key)).toHtmlEscaped().toUtf8();
    };
    return "<settings pageId=\"player\"><menuGroup id=\"player\">"
           "<setting name=\"wifi\"><webview url=\"http://192.0.2.1:80/wificfg\"/></setting>"
           "<setting name=\"nodename\" url=\"/Name\" class=\"text\" value=\"" + value("nodename")
            + "\" pattern=\".{1,255}\" patternError=\"Maximum 255 characters.\"/>"
              "<menuGroup id=\"capture\" url=\"/setting\"/>"
              "<setting name=\"ledbrightness\" url=\"/setting\" class=\"list\" value=\""
            + value("ledbrightness")
            + "\"><value name=\"default\"/><value name=\"dim\"/><value name=\"off\"/></setting>"
              "<setting name=\"lcd-volumedisplay\" url=\"/setting\" class=\"boolean\" value=\""
            + value("lcd-volumedisplay") + "\"/></menuGroup></settings>";
}

// As measured (spec 015), shortened.
QByteArray TstAudio::libraryPage() const
{
    const auto setting = [this](const char *key) {
        return QByteArray("<setting name=\"") + key
                + "\" url=\"/setting\" class=\"boolean\" value=\""
                + m_values.value(QString::fromLatin1(key)).toUtf8() + "\"/>";
    };
    return "<settings pageId=\"library\"><menuGroup id=\"library\">" + setting("resizeall")
            + setting("server") + "</menuGroup></settings>";
}

QString TstAudio::playerValue(const QString &key) const
{
    for (const Setting &s : m_client->playerSettings()) {
        if (s.key == key)
            return s.value;
    }
    return QString();
}

QString TstAudio::value(const QString &key) const
{
    for (const Setting &s : m_client->audioSettings()) {
        if (s.key == key)
            return s.value;
    }
    return QString();
}

void TstAudio::init()
{
    m_nam = new QNetworkAccessManager(this);
    m_player = new FakePlayer(this);
    QVERIFY(m_player->listen());
    m_values = defaults();
    m_late.clear();
    m_limitsLate = false;
    m_player->serve(QStringLiteral("/SyncStatus"),
                    "<SyncStatus etag=\"s\" syncStat=\"s\" name=\"Den\" volume=\"20\"/>");
    m_player->serve(QStringLiteral("/Presets"), "<presets prid=\"1\"/>");
    m_player->serve(QStringLiteral("/RadioBrowse"), "<radiotime service=\"Capture\"/>");
    m_player->setStatus("<status etag=\"e\"><state>stop</state><syncStat>s</syncStat></status>");
    m_player->handle(SETTINGS, [this](const QUrlQuery &query) {
        if (query.queryItemValue(QStringLiteral("id")) == QLatin1String("player"))
            return playerPage();
        if (query.queryItemValue(QStringLiteral("id")) == QLatin1String("library"))
            return libraryPage();
        if (query.queryItemValue(QStringLiteral("id")) != QLatin1String("audio"))
            return QByteArray("<settings><menuGroup id=\"capture\"/></settings>");
        const QByteArray xml = page();
        m_late.clear();
        return xml;
    });
    for (const QString &path : { SETTING, MODES, ALSA }) {
        m_player->handlePost(path, [this](const QUrlQuery &, const QByteArray &body) {
            const int equals = body.indexOf('=');
            const QString key = QString::fromUtf8(body.left(equals));
            if (key == QLatin1String("reset")) {
                m_values = defaults();   // invented: that it gives these values
                return qMakePair(205, QByteArray());   // measured
            } else {
                if (key == LIMITS && m_limitsLate)
                    m_late.insert(key, m_values.value(key));
                m_values[key] = QUrl::fromPercentEncoding(body.mid(equals + 1));
            }
            return qMakePair(200, QByteArray());
        });
    }
    m_player->handlePost(NAME, [this](const QUrlQuery &, const QByteArray &body) {
        const QByteArray name = QByteArray::fromPercentEncoding(body.mid(body.indexOf('=') + 1));
        if (name.size() > 255) {   // bytes
            return qMakePair(200, QByteArray("<error>Your player name may not exceed 255"
                                             " characters in length.</error>"));
        }
        m_values[QStringLiteral("nodename")] = QString::fromUtf8(name);
        return qMakePair(200, "<name>" + QString::fromUtf8(name).toHtmlEscaped().toUtf8()
                                      + "</name>");
    });
    m_client = new Client(m_nam, QStringLiteral("127.0.0.1"), m_player->port());
    m_client->setTiming(fastTiming());
    m_client->start();
    QTRY_VERIFY(m_client->online());
}

void TstAudio::cleanup()
{
    delete m_client;
    m_client = nullptr;
    delete m_player;
    m_player = nullptr;
    delete m_nam;
    m_nam = nullptr;
}

void TstAudio::read()
{
    m_client->refreshAudio();
    QTRY_COMPARE(m_client->audioState(), Client::SourcesRead);
    // Past the one-second rule (300 ms here), so a change reads at once.
    QTest::qWait(350);
}

void TstAudio::theSettingsAreRead()
{
    QCOMPARE(m_client->audioState(), Client::SourcesUnread);
    read();
    QCOMPARE(m_player->requests(SETTINGS).value(0).target, QByteArray("/Settings?id=audio"));
    QCOMPARE(m_client->audioSettings().size(), 8);
    QCOMPARE(m_client->audioSettings().at(0).key, QStringLiteral("subwoofer"));
    QCOMPARE(value(LIMITS), QStringLiteral("-80,0"));

    // The same again changes nothing; a change by another app is followed.
    QSignalSpy changed(m_client, &Client::audioSettingsChanged);
    m_client->refreshAudio();
    QTRY_COMPARE(sent(SETTINGS), 2);
    QTest::qWait(350);
    QCOMPARE(changed.size(), 0);
    m_values[BASS] = QStringLiteral("2");
    m_client->refreshAudio();
    QTRY_COMPARE(changed.size(), 1);
    QCOMPARE(value(BASS), QStringLiteral("2"));
}

void TstAudio::aFailedFirstRead()
{
    m_player->failWith(SETTINGS, 404);   // invented
    m_client->refreshAudio();
    QTRY_COMPARE(m_client->audioState(), Client::SourcesFailed);
    m_player->stopFailing(SETTINGS);
    m_client->refreshAudio();
    QCOMPARE(m_client->audioState(), Client::SourcesUnread);   // under way again
    QTRY_COMPARE(m_client->audioState(), Client::SourcesRead);
}

void TstAudio::aFailedReadKeepsTheLastValues()
{
    read();
    m_player->failWith(SETTINGS, 500);   // invented
    QSignalSpy changed(m_client, &Client::audioSettingsChanged);
    m_client->refreshAudio();
    QTRY_COMPARE(sent(SETTINGS), 2);
    QTest::qWait(100);
    QCOMPARE(changed.size(), 0);
    QCOMPARE(m_client->audioState(), Client::SourcesRead);
    QCOMPARE(m_client->audioSettings().size(), 8);
}

void TstAudio::aSettingIsSent_data()
{
    QTest::addColumn<QString>("key");
    QTest::addColumn<QString>("to");
    QTest::addColumn<QString>("path");
    QTest::addColumn<QByteArray>("form");
    QTest::newRow("a list") << "channelMode" << "mono" << MODES << QByteArray("channelMode=mono");
    QTest::newRow("a range") << "eq-bass" << "-7" << SETTING << QByteArray("eq-bass=-7");
    QTest::newRow("a switch") << "eq-switch" << "OFF" << SETTING << QByteArray("eq-switch=OFF");
    QTest::newRow("a dual range") << "volumeLimits" << "-78,0" << MODES
                                  << QByteArray("volumeLimits=-78%2C0");
    QTest::newRow("its closest") << "volumeLimits" << "-18,12" << MODES
                                 << QByteArray("volumeLimits=-18%2C12");
    QTest::newRow("on a third path") << "eq-crossover" << "90" << ALSA
                                     << QByteArray("eq-crossover=90");
}

void TstAudio::aSettingIsSent()
{
    QFETCH(QString, key);
    QFETCH(QString, to);
    QFETCH(QString, path);
    QFETCH(QByteArray, form);
    if (key == QLatin1String("eq-crossover"))
        m_values[QStringLiteral("subwoofer")] = QStringLiteral("withsub");
    read();
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(key, to);
    QVERIFY(m_client->audioBusy());
    QTRY_VERIFY(!m_client->audioBusy());
    QCOMPARE(value(key), to);
    QCOMPARE(failed.size(), 0);
    QCOMPARE(sent(SETTINGS), 2);   // once is enough
    QCOMPARE(sent(SETTING) + sent(MODES) + sent(ALSA), 1);
    const FakePlayer::Request request = m_player->requests(path).value(0);
    QCOMPARE(request.method, QByteArray("POST"));
    QCOMPARE(request.contentType, QByteArray("application/x-www-form-urlencoded"));
    QCOMPARE(request.target, path.toUtf8());
    QCOMPARE(request.body, form);
}

void TstAudio::aSettingThatIsNotOfferedIsNotSent_data()
{
    QTest::addColumn<QString>("key");
    QTest::addColumn<QString>("to");
    QTest::newRow("unknown") << "nothing" << "1";
    QTest::newRow("not a choice") << "channelMode" << "left";
    QTest::newRow("above the range") << "eq-bass" << "8";
    QTest::newRow("no number") << "eq-bass" << "x";
    QTest::newRow("neither on nor off") << "eq-switch" << "1";
    QTest::newRow("not available") << "eq-crossover" << "90";
    QTest::newRow("too close") << "volumeLimits" << "-29,0";
    QTest::newRow("the wrong way round") << "volumeLimits" << "0,-80";
    QTest::newRow("below the limits") << "volumeLimits" << "-81,0";
    QTest::newRow("above the limits") << "volumeLimits" << "-80,13";
    QTest::newRow("one limit") << "volumeLimits" << "-80";
    QTest::newRow("three limits") << "volumeLimits" << "-80,-40,0";
    QTest::newRow("no limits") << "volumeLimits" << ",";
    QTest::newRow("a range without limits") << "broken" << "0,0";
    QTest::newRow("another value of a button") << "reset" << "2";
}

void TstAudio::aSettingThatIsNotOfferedIsNotSent()
{
    QFETCH(QString, key);
    QFETCH(QString, to);
    read();
    QSignalSpy failed(m_client, &Client::commandFailed);
    QSignalSpy changed(m_client, &Client::audioSettingsChanged);
    m_client->setAudioSetting(key, to);
    QCOMPARE(failed.size(), 1);
    QCOMPARE(changed.size(), 1);   // for a control that already has the value
    QVERIFY(m_client->audioPending().isEmpty());
    QVERIFY(!m_client->audioBusy());
    QTest::qWait(50);
    QCOMPARE(sent(SETTING) + sent(MODES) + sent(ALSA), 0);
}

void TstAudio::aSettingWithoutAPathIsNotSent()
{
    m_player->handle(SETTINGS, [](const QUrlQuery &) {   // invented
        return QByteArray("<settings><menuGroup id=\"audio\"><setting name=\"eq-switch\""
                          " class=\"boolean\" value=\"ON\"/></menuGroup></settings>");
    });
    read();
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(QStringLiteral("eq-switch"), QStringLiteral("OFF"));
    QCOMPARE(failed.size(), 1);
    QVERIFY(!m_client->audioBusy());
}

void TstAudio::theValueItHasIsNotSent()
{
    read();
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(BASS, QStringLiteral("0"));
    QVERIFY(!m_client->audioBusy());
    QTest::qWait(50);
    QCOMPARE(sent(SETTING) + failed.size(), 0);
}

void TstAudio::aLateValueIsReadAgain()
{
    m_limitsLate = true;
    read();
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(LIMITS, QStringLiteral("-78,0"));
    QTRY_COMPARE(sent(SETTINGS), 2);
    QTest::qWait(50);
    QVERIFY(m_client->audioBusy());
    QCOMPARE(value(LIMITS), QStringLiteral("-80,0"));
    QTRY_VERIFY(!m_client->audioBusy());
    QCOMPARE(value(LIMITS), QStringLiteral("-78,0"));
    QCOMPARE(sent(SETTINGS), 3);
    QCOMPARE(sent(MODES), 1);
    QCOMPARE(failed.size(), 0);
}

void TstAudio::aValueThatDoesNotChangeIsReported()
{
    read();
    m_player->handlePost(SETTING, [](const QUrlQuery &, const QByteArray &) {
        return qMakePair(200, QByteArray());   // invented
    });
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(0).toString(), SETTING);
    QCOMPARE(failed.at(0).at(1).toString(), QStringLiteral("not changed"));
    QCOMPARE(sent(SETTINGS), 3);
    QCOMPARE(sent(SETTING), 1);
    QVERIFY(!m_client->audioBusy());
}

void TstAudio::aFailedChangeIsReported_data()
{
    // Invented: the player was not seen to refuse.
    QTest::addColumn<int>("http");
    QTest::addColumn<QByteArray>("answer");
    QTest::addColumn<QString>("error");
    QTest::newRow("an error") << 200 << QByteArray("<error><message>no</message></error>") << "no";
    QTest::newRow("an error status") << 500 << QByteArray() << "HTTP 500";
}

void TstAudio::aFailedChangeIsReported()
{
    QFETCH(int, http);
    QFETCH(QByteArray, answer);
    QFETCH(QString, error);
    read();
    m_player->handlePost(SETTING, [http, answer](const QUrlQuery &, const QByteArray &) {
        return qMakePair(http, answer);
    });
    m_values[BASS] = QStringLiteral("1");   // what the read after it finds
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(1).toString(), error);
    QCOMPARE(value(BASS), QStringLiteral("1"));
    QCOMPARE(sent(SETTINGS), 2);
}

void TstAudio::aChangeWithoutAnAnswerIsReported()
{
    read();
    Client::Timing t = fastTiming();
    t.commandTimeoutMs = 200;
    m_client->setTiming(t);
    m_player->delay(SETTING, 600);   // invented
    m_values[BASS] = QStringLiteral("3");   // carried out all the same
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(value(BASS), QStringLiteral("3"));
    QCOMPARE(sent(SETTING), 1);
}

void TstAudio::anUnreadResultIsReported()
{
    read();
    m_player->failWith(SETTINGS, 500);   // invented
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(1).toString(), QStringLiteral("settings not read"));
    QCOMPARE(sent(SETTINGS), 3);
    QCOMPARE(value(BASS), QStringLiteral("0"));
}

void TstAudio::aRedirectIsNotFollowed()
{
    FakePlayer other;
    QVERIFY(other.listen());
    read();
    m_player->stopHandling(SETTING);
    m_player->redirect(SETTING, QUrl(QStringLiteral("http://127.0.0.1:%1/setting")
                                             .arg(other.port())));   // invented
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    QTRY_COMPARE(failed.size(), 1);
    QTest::qWait(100);
    QCOMPARE(other.requests().size(), 0);
}

void TstAudio::aResetIsReadTwice()
{
    m_values[BASS] = QStringLiteral("5");
    read();
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(QStringLiteral("reset"), QStringLiteral("1"));
    QTRY_VERIFY(!m_client->audioBusy());
    QCOMPARE(m_player->requests(ALSA).value(0).body, QByteArray("reset=1"));
    QCOMPARE(value(BASS), QStringLiteral("0"));
    QCOMPARE(sent(SETTINGS), 3);
    QCOMPARE(failed.size(), 0);
}

void TstAudio::aReadFromBeforeAChangeDoesNotCount()
{
    // The old read would be the first of the two, and the late value the second.
    m_limitsLate = true;
    read();
    m_player->delay(SETTINGS, 150);
    m_client->refreshAudio();
    QTRY_COMPARE(sent(SETTINGS), 2);
    m_player->stopDelay(SETTINGS);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(LIMITS, QStringLiteral("-78,0"));
    QTRY_VERIFY(!m_client->audioBusy());
    QCOMPARE(failed.size(), 0);
    QCOMPARE(value(LIMITS), QStringLiteral("-78,0"));
    QCOMPARE(sent(SETTINGS), 4);
}

QList<QByteArray> TstAudio::posted() const
{
    QList<QByteArray> forms;
    for (const FakePlayer::Request &request : m_player->requests()) {
        if (request.method == "POST")
            forms << request.body;
    }
    return forms;
}

void TstAudio::theResultIsReadAtOnce()
{
    read();
    Client::Timing t = fastTiming();
    t.minIntervalMs = 5000;
    m_client->setTiming(t);
    QElapsedTimer timer;
    timer.start();
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    QTRY_VERIFY(!m_client->audioBusy());
    m_client->setAudioSetting(BASS, QStringLiteral("4"));
    QTRY_VERIFY(!m_client->audioBusy());
    QVERIFY(timer.elapsed() < 2500);
    QCOMPARE(value(BASS), QStringLiteral("4"));
}

void TstAudio::changesWaitForEachOther()
{
    read();
    m_player->delay(SETTING, 100);
    QSignalSpy failed(m_client, &Client::commandFailed);
    QSignalSpy changed(m_client, &Client::audioSettingsChanged);
    const QString mode = QStringLiteral("channelMode");
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    QCOMPARE(changed.size(), 1);
    QCOMPARE(m_client->audioPending().value(BASS), QStringLiteral("3"));
    QCOMPARE(value(BASS), QStringLiteral("0"));   // what the player has
    m_client->setAudioSetting(BASS, QStringLiteral("4"));
    m_client->setAudioSetting(mode, QStringLiteral("mono"));
    m_client->setAudioSetting(BASS, QStringLiteral("5"));
    QCOMPARE(m_client->audioPending().value(BASS), QStringLiteral("5"));
    QCOMPARE(m_client->audioPending().value(mode), QStringLiteral("mono"));
    m_client->refreshAudio();   // not during a change
    QTest::qWait(50);
    QCOMPARE(posted(), QList<QByteArray> { "eq-bass=3" });
    QCOMPARE(sent(SETTINGS), 1);

    QTRY_VERIFY(!m_client->audioBusy());
    QCOMPARE(posted(), (QList<QByteArray> { "eq-bass=3", "channelMode=mono", "eq-bass=5" }));
    QCOMPARE(value(BASS), QStringLiteral("5"));
    QCOMPARE(value(mode), QStringLiteral("mono"));
    QVERIFY(m_client->audioPending().isEmpty());
    QCOMPARE(failed.size(), 0);
}

void TstAudio::backToTheValueUnderWay()
{
    read();
    m_player->delay(SETTING, 100);
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    m_client->setAudioSetting(BASS, QStringLiteral("4"));
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    QCOMPARE(m_client->audioPending().value(BASS), QStringLiteral("3"));
    QTRY_VERIFY(!m_client->audioBusy());
    QCOMPARE(posted(), QList<QByteArray> { "eq-bass=3" });

    // And back to the one the player had before.
    m_client->setAudioSetting(BASS, QStringLiteral("4"));
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    QTRY_VERIFY(!m_client->audioBusy());
    QCOMPARE(posted(), (QList<QByteArray> { "eq-bass=3", "eq-bass=4", "eq-bass=3" }));
    QCOMPARE(value(BASS), QStringLiteral("3"));
}

void TstAudio::aChangeThatBecameImpossibleIsDropped()
{
    // The bass depends on the tone controls.
    read();
    m_player->delay(SETTING, 100);
    m_player->handle(SETTINGS, [this](const QUrlQuery &) { return page(); });
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(QStringLiteral("eq-switch"), QStringLiteral("OFF"));
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    QTRY_VERIFY(!m_client->audioBusy());
    QCOMPARE(posted(), QList<QByteArray> { "eq-switch=OFF" });
    QVERIFY(m_client->audioPending().isEmpty());
    QCOMPARE(failed.size(), 0);
}

void TstAudio::theOthersGoOnAfterARefusal()
{
    read();
    m_player->handlePost(SETTING, [](const QUrlQuery &, const QByteArray &) {
        return qMakePair(500, QByteArray());   // invented
    });
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    m_client->setAudioSetting(QStringLiteral("channelMode"), QStringLiteral("mono"));
    QTRY_VERIFY(!m_client->audioBusy());
    QCOMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(0).toString(), SETTING);
    QCOMPARE(value(BASS), QStringLiteral("0"));
    QCOMPARE(value(QStringLiteral("channelMode")), QStringLiteral("mono"));
    QVERIFY(m_client->audioPending().isEmpty());
}

void TstAudio::theOthersAreDropped_data()
{
    QTest::addColumn<bool>("answered");   // invented, both
    QTest::newRow("without an answer") << false;
    QTest::newRow("when the result cannot be read") << true;
}

void TstAudio::theOthersAreDropped()
{
    QFETCH(bool, answered);
    read();
    Client::Timing t = fastTiming();
    t.commandTimeoutMs = 200;
    m_client->setTiming(t);
    if (answered)
        m_player->failWith(SETTINGS, 500);
    else
        m_player->delay(SETTING, 600);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    m_client->setAudioSetting(QStringLiteral("channelMode"), QStringLiteral("mono"));
    QTRY_VERIFY(!m_client->audioBusy());
    QCOMPARE(failed.size(), 1);
    QCOMPARE(sent(MODES), 0);
    QVERIFY(m_client->audioPending().isEmpty());
}

void TstAudio::droppedOnesAreToldAtOnce()
{
    read();
    Client::Timing t = fastTiming();
    t.commandTimeoutMs = 200;
    m_client->setTiming(t);
    m_player->delay(SETTING, 600);
    m_player->delay(SETTINGS, 150);
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    m_client->setAudioSetting(QStringLiteral("channelMode"), QStringLiteral("mono"));
    QSignalSpy changed(m_client, &Client::audioSettingsChanged);
    QTRY_COMPARE(changed.size(), 1);
    QVERIFY(m_client->audioBusy());   // the result is still to be read
    QCOMPARE(m_client->audioPending().keys(), QList<QString> { BASS });
    QTRY_VERIFY(!m_client->audioBusy());
}

void TstAudio::theInputsAreReadWhileAResultIsDue()
{
    m_limitsLate = true;
    read();
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(LIMITS, QStringLiteral("-78,0"));
    QTRY_COMPARE(sent(SETTINGS), 2);
    m_client->refreshSources();
    QTRY_COMPARE(m_client->sourcesState(), Client::SourcesRead);
    QTRY_VERIFY(!m_client->audioBusy());
    QCOMPARE(value(LIMITS), QStringLiteral("-78,0"));
    QCOMPARE(failed.size(), 0);
}

void TstAudio::nothingIsSentWhileOfflineOrStopped()
{
    Client offline(m_nam, QStringLiteral("127.0.0.1"), m_player->port());
    QSignalSpy failed(&offline, &Client::commandFailed);
    offline.refreshAudio();
    offline.setAudioSetting(BASS, QStringLiteral("3"));
    QCOMPARE(failed.size(), 1);

    read();
    m_client->stop();
    QSignalSpy stopped(m_client, &Client::commandFailed);
    m_client->refreshAudio();
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    QCOMPARE(stopped.size(), 1);
    QTest::qWait(350);
    QCOMPARE(sent(SETTINGS), 1);
    QCOMPARE(sent(SETTING), 0);
}

void TstAudio::aStopEndsAChange_data()
{
    QTest::addColumn<QString>("slow");   // where the change is when it stops
    QTest::newRow("at the player") << SETTING;
    QTest::newRow("reading the result") << SETTINGS;
    QTest::newRow("waiting to read it again") << QString();
}

void TstAudio::aStopEndsAChange()
{
    QFETCH(QString, slow);
    read();
    if (slow.isEmpty()) {
        m_player->handlePost(SETTING, [](const QUrlQuery &, const QByteArray &) {
            return qMakePair(200, QByteArray());
        });
        Client::Timing t = fastTiming();
        t.minIntervalMs = 800;
        m_client->setTiming(t);
        QTest::qWait(500);   // past this interval too, so that the first read runs
    } else {
        m_player->delay(slow, 300);
    }
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    m_client->setAudioSetting(QStringLiteral("channelMode"), QStringLiteral("mono"));   // waits
    QTRY_COMPARE(sent(SETTING), 1);
    if (slow != SETTING)
        QTRY_COMPARE(sent(SETTINGS), 2);
    QTest::qWait(50);
    QVERIFY(m_client->audioBusy());
    const int reads = sent(SETTINGS);
    m_client->stop();
    QTRY_VERIFY(!m_client->audioBusy());
    QTest::qWait(900);
    QCOMPARE(sent(SETTINGS), reads);
    QCOMPARE(sent(MODES), 0);
    QVERIFY(m_client->audioPending().isEmpty());
    QCOMPARE(failed.size(), 0);

    // Started again, it changes as before.
    m_player->stopDelay(slow);
    m_player->handlePost(SETTING, [this](const QUrlQuery &, const QByteArray &) {
        m_values[BASS] = QStringLiteral("4");
        return qMakePair(200, QByteArray());
    });
    m_client->start();
    m_client->setAudioSetting(BASS, QStringLiteral("4"));
    QTRY_VERIFY(!m_client->audioBusy());
    QCOMPARE(value(BASS), QStringLiteral("4"));
    QCOMPARE(failed.size(), 0);
}

void TstAudio::readPlayer()
{
    m_client->refreshPlayerSettings();
    QTRY_COMPARE(m_client->playerState(), Client::SourcesRead);
    QTest::qWait(350);   // as read()
}

void TstAudio::thePlayersSettingIsSent_data()
{
    QTest::addColumn<QString>("key");
    QTest::addColumn<QString>("to");
    QTest::addColumn<QString>("path");
    QTest::addColumn<QByteArray>("form");
    QTest::newRow("the indicator") << "ledbrightness" << "dim" << SETTING
                                   << QByteArray("ledbrightness=dim");
    QTest::newRow("the display") << "lcd-volumedisplay" << "ON" << SETTING
                                 << QByteArray("lcd-volumedisplay=ON");
    QTest::newRow("the name") << "nodename" << QString::fromUtf8("Café & <1> + 5% 🎵") << NAME
                              << QByteArray("nodename=Caf%C3%A9%20%26%20%3C1%3E%20%2B%205%25%20"
                                            "%F0%9F%8E%B5");
}

void TstAudio::thePlayersSettingIsSent()
{
    QFETCH(QString, key);
    QFETCH(QString, to);
    QFETCH(QString, path);
    QFETCH(QByteArray, form);
    QCOMPARE(m_client->playerState(), Client::SourcesUnread);
    readPlayer();
    QCOMPARE(m_player->requests(SETTINGS).value(0).target, QByteArray("/Settings?id=player"));
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setPlayerSetting(key, to);
    QVERIFY(m_client->playerBusy());
    QCOMPARE(m_client->playerPending().value(key), to);
    QTRY_VERIFY(!m_client->playerBusy());
    QCOMPARE(playerValue(key), to);
    QCOMPARE(failed.size(), 0);
    QCOMPARE(sent(SETTINGS), 2);
    QCOMPARE(posted(), QList<QByteArray> { form });
    QCOMPARE(sent(path), 1);
}

void TstAudio::aNameThePlayerRefuses()
{
    readPlayer();
    QSignalSpy failed(m_client, &Client::commandFailed);
    // 128 characters, which its pattern allows, but 256 bytes.
    m_client->setPlayerSetting(QStringLiteral("nodename"), QString(128, QChar(0xe9)));
    QTRY_VERIFY(!m_client->playerBusy());
    QCOMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(0).toString(), NAME);
    QCOMPARE(sent(SETTINGS), 2);   // once: it is refused, not late
    QCOMPARE(playerValue(QStringLiteral("nodename")), QStringLiteral("Den"));
    QVERIFY(m_client->playerPending().isEmpty());
}

void TstAudio::aPageReadRightAfterTheOther()
{
    // They share the limit of one a second; the second one waits for it.
    m_client->refreshAudio();
    m_client->refreshPlayerSettings();
    QTRY_COMPARE(m_client->audioState(), Client::SourcesRead);
    QCOMPARE(sent(SETTINGS), 1);
    QTRY_COMPARE(m_client->playerState(), Client::SourcesRead);
    QCOMPARE(sent(SETTINGS), 2);
    QCOMPARE(m_player->requests(SETTINGS).value(1).target, QByteArray("/Settings?id=player"));
}

void TstAudio::thePagesDoNotMix()
{
    const QString led = QStringLiteral("ledbrightness");
    read();
    readPlayer();
    QCOMPARE(m_client->audioSettings().size(), 8);
    QSignalSpy audioChanged(m_client, &Client::audioSettingsChanged);
    QSignalSpy audioBusy(m_client, &Client::audioBusyChanged);
    QSignalSpy playerChanged(m_client, &Client::playerSettingsChanged);
    QSignalSpy playerBusy(m_client, &Client::playerBusyChanged);
    QSignalSpy failed(m_client, &Client::commandFailed);

    // A setting of the other page is not one of this page.
    m_client->setPlayerSetting(BASS, QStringLiteral("3"));
    QCOMPARE(failed.size(), 1);
    QCOMPARE(playerChanged.size(), 1);

    m_client->setPlayerSetting(led, QStringLiteral("dim"));
    QTRY_VERIFY(!m_client->playerBusy());
    QCOMPARE(playerBusy.size(), 2);
    QCOMPARE(audioChanged.size() + audioBusy.size(), 0);
    playerChanged.clear();
    playerBusy.clear();
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    QTRY_VERIFY(!m_client->audioBusy());
    QCOMPARE(audioBusy.size(), 2);
    QCOMPARE(playerChanged.size() + playerBusy.size(), 0);

    // At the same time: neither waits for the other, nor shows its value.
    m_player->delay(SETTING, 100);
    m_client->setAudioSetting(BASS, QStringLiteral("4"));
    m_client->setPlayerSetting(led, QStringLiteral("off"));
    QCOMPARE(m_client->audioPending().keys(), QList<QString> { BASS });
    QCOMPARE(m_client->playerPending().keys(), QList<QString> { led });
    QTRY_COMPARE(sent(SETTING), 4);
    QVERIFY(m_client->audioBusy() && m_client->playerBusy());
    QTRY_VERIFY(!m_client->audioBusy() && !m_client->playerBusy());
    QCOMPARE(value(BASS), QStringLiteral("4"));
    QCOMPARE(playerValue(led), QStringLiteral("off"));
    QCOMPARE(failed.size(), 1);
}

void TstAudio::aStopEndsTheChangesOfBothPages()
{
    read();
    readPlayer();
    m_player->delay(SETTINGS, 300);
    m_client->setAudioSetting(BASS, QStringLiteral("3"));
    m_client->setPlayerSetting(QStringLiteral("ledbrightness"), QStringLiteral("dim"));
    m_client->setPlayerSetting(QStringLiteral("lcd-volumedisplay"), QStringLiteral("ON"));
    QTRY_COMPARE(sent(SETTINGS), 4);   // both read their result
    QSignalSpy audioChanged(m_client, &Client::audioSettingsChanged);
    QSignalSpy playerChanged(m_client, &Client::playerSettingsChanged);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->stop();
    QVERIFY(!m_client->audioBusy() && !m_client->playerBusy());
    QVERIFY(m_client->audioPending().isEmpty() && m_client->playerPending().isEmpty());
    QCOMPARE(audioChanged.size(), 1);
    QCOMPARE(playerChanged.size(), 1);
    QTest::qWait(400);
    QCOMPARE(sent(SETTINGS), 4);
    QCOMPARE(sent(SETTING), 2);
    QCOMPARE(failed.size(), 0);
}

void TstAudio::theLibrarysSettingsAreSent()
{
    m_client->refreshLibrarySettings();
    QTRY_COMPARE(m_client->libraryState(), Client::SourcesRead);
    QCOMPARE(m_player->requests(SETTINGS).value(0).target, QByteArray("/Settings?id=library"));
    QCOMPARE(m_client->librarySettings().size(), 2);
    QSignalSpy failed(m_client, &Client::commandFailed);
    QSignalSpy others(m_client, &Client::playerSettingsChanged);
    m_client->setLibrarySetting(QStringLiteral("server"), QStringLiteral("ON"));
    m_client->setLibrarySetting(QStringLiteral("resizeall"), QStringLiteral("OFF"));
    QVERIFY(m_client->libraryBusy());
    QCOMPARE(m_client->libraryPending().size(), 2);
    QTRY_VERIFY(!m_client->libraryBusy());
    QCOMPARE(posted(), (QList<QByteArray> { "server=ON", "resizeall=OFF" }));
    QCOMPARE(m_client->librarySettings().at(0).value, QStringLiteral("OFF"));
    QCOMPARE(m_client->librarySettings().at(1).value, QStringLiteral("ON"));
    QCOMPARE(failed.size() + others.size(), 0);
}

void TstAudio::aLibrarySettingThatIsRefused()
{
    m_client->refreshLibrarySettings();
    QTRY_COMPARE(m_client->libraryState(), Client::SourcesRead);
    m_player->failWith(SETTING, 500);   // invented
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setLibrarySetting(QStringLiteral("server"), QStringLiteral("ON"));
    QTRY_VERIFY(!m_client->libraryBusy());
    QCOMPARE(failed.size(), 1);
    QVERIFY(m_client->libraryPending().isEmpty());
    QCOMPARE(m_client->librarySettings().at(1).value, QStringLiteral("OFF"));
}

QTEST_GUILESS_MAIN(TstAudio)
#include "tst_audio.moc"
