// SPDX-License-Identifier: MIT
// The settings of inputs and the Bluetooth mode (spec 012) against a FakePlayer that
// answers as the NAD did in the measurement of 2026-12-31
// (specs/012-inputs/evidence.md); anything else is marked invented.
#include <QtTest>
#include <QNetworkAccessManager>

#include "client.h"
#include "fakeplayer.h"
#include "timing.h"

using namespace BluOS;

class TstSources : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void everyInputIsListed();
    void theSettingsAreReadAfterARedirect();
    void aPlayerWithoutBluetoothModes();
    void aFailedFirstRead_data();
    void aFailedFirstRead();
    void aFailedReadKeepsTheLastValues();
    void hidingSendsTheSetting_data();
    void hidingSendsTheSetting();
    void aFailedHideIsReported_data();
    void aFailedHideIsReported();
    void aHideWithoutAnAnswerReadsTheInputs();
    void anUnchangedInputIsReported();
    void anUnreadResultIsReported();
    void busyLastsUntilTheResultIsRead();
    void aReadFromBeforeAChangeDoesNotCount();
    void aChangeFromAHandlerWaitsForItsOwnRead();
    void aSettingsReadGoesOnDuringAHide();
    void theSettingsOfAnInputAreRead();
    void anotherInputReplacesTheSettings();
    void aFailedReadOfAnInput_data();
    void aFailedReadOfAnInput();
    void aFailedReadKeepsTheSettingsOfAnInput();
    void anInputThatIsGoneFails();
    void anInputIsNotReadDuringAChange();
    void aSettingIsSent_data();
    void aSettingIsSent();
    void aSettingThatIsNotOfferedIsNotSent_data();
    void aSettingThatIsNotOfferedIsNotSent();
    void aSettingGoesToThePathOfThePage();
    void aFailedSettingIsReported_data();
    void aFailedSettingIsReported();
    void aSettingFromBeforeAChangeDoesNotCount();
    void otherReadsGoOnDuringASetting();
    void anInputIsReadWhileAnotherIsHidden();
    void inputsFromBeforeASettingDoNotCount();
    void namesFromBeforeASettingDoNotCount();
    void theBluetoothModeIsTheOneSent();
    void aReadRightAfterAModeChangeWaits();
    void aModeFromBeforeAChangeDoesNotCount();
    void theInputsAreReadAfterAModeChange();
    void aFailedModeIsReportedAndReadAgain_data();
    void aFailedModeIsReportedAndReadAgain();
    void aRedirectIsNotFollowed();
    void oneChangeAtATime();
    void unknownValuesAreNotSent();
    void nothingIsSentBeforeTheSourcesAreRead();
    void nothingIsSentWhileOffline();
    void nothingIsSentWhileStopped();
    void aStopFromAHandlerIsNoFailure();
    void aRestartDuringASettingReadsTheResult();
    void aStopEndsAChange_data();
    void aStopEndsAChange();

private:
    QByteArray inputs() const;
    QByteArray settings() const;
    QByteArray settingsOf(int input) const;
    QString value(const QString &key) const;
    void open(int input);
    QStringList shown() const;
    int sent(const QString &path) const { return m_player->requests(path).size(); }
    void read();

    QNetworkAccessManager *m_nam = nullptr;
    FakePlayer *m_player = nullptr;
    Client *m_client = nullptr;
    QStringList m_hidden;
    QStringList m_names;     // of IDS
    QHash<QString, QByteArray> m_values;   // the other settings of IDS.at(0), by key
    QByteArray m_mode;
    QByteArray m_lastMode;   // what the next read still gives
};

static const QString SETTINGS = QStringLiteral("/Settings");
static const QString INPUTS = QStringLiteral("/RadioBrowse");
static const QString HIDE = QStringLiteral("/setting");
static const QString MODE = QStringLiteral("/audiomodes");
static const QStringList IDS { QStringLiteral("xdynamic-Source1"),
                               QStringLiteral("xdynamic-Source2") };

// The inputs that are not hidden, and Bluetooth under its other id. That a new
// name is in this list at once is invented.
QByteArray TstSources::inputs() const
{
    QByteArray xml = "<radiotime service=\"Capture\"><item text=\"Bluetooth\" id=\"input0\" "
                     "inputType=\"bluetooth\" URL=\"Capture%3Abluez\"/>";
    for (int i = 0; i < IDS.size(); ++i) {
        const QString id = IDS.at(i);
        if (!m_hidden.contains(id))
            xml += "<item text=\"" + m_names.at(i).toHtmlEscaped().toUtf8()
                    + "\" id=\"" + id.toUtf8()
                    + "\" inputType=\"coax\" URL=\"Capture%3Ahw\"/>";
    }
    return xml + "</radiotime>";
}

QByteArray TstSources::settings() const
{
    QByteArray xml = "<settings pageId=\"capture\"><menuGroup id=\"capture\" url=\"/setting\">"
                     "<setting id=\"bluetoothAutoplay\" class=\"list\" url=\"/audiomodes\" value=\""
            + (m_lastMode.isEmpty() ? m_mode : m_lastMode) + "\" explanation=\"Text\">"
              "<value displayName=\"Manual\" name=\"0\"/>"
              "<value displayName=\"Automatic\" name=\"1\"/>"
              "<value displayName=\"Guest\" name=\"2\"/>"
              "<value displayName=\"Disabled\" name=\"3\"/></setting>";
    for (int i = 0; i < IDS.size(); ++i)
        xml += "<menuGroup id=\"capture-" + IDS.at(i).toUtf8() + "\" displayName=\""
                + m_names.at(i).toHtmlEscaped().toUtf8()
                + "\" icon=\"/images/i.png\"/>";
    return xml + "</menuGroup></settings>";
}

// As measured, with two of the icons.
QByteArray TstSources::settingsOf(int input) const
{
    const QByteArray page = "capture-" + IDS.at(input).toUtf8();
    const auto setting = [&](const QByteArray &key, const QByteArray &type,
                             const QByteArray &attributes, const QByteArray &content) {
        const QByteArray name = page + '-' + key;
        return "<setting id=\"" + name + "\" name=\"" + name + "\" displayName=\"" + key
                + " label\" class=\"" + type + "\" value=\""
                + (key == "name" ? m_names.at(input).toHtmlEscaped().toUtf8()
                                 : m_values.value(QString::fromUtf8(key)))
                + "\" " + attributes + ">" + content + "</setting>";
    };
    const auto needs = [&](const QByteArray &key, const QByteArray &value) {
        return "<dependsOn name=\"" + page + '-' + key + "\" value=\"" + value + "\"/>";
    };
    return "<settings pageId=\"" + page + "\"><menuGroup id=\"" + page + "\" url=\"/setting\">"
            + setting("name", "text", "", "")
            + setting("icon", "iconlist", "",
                      "<value name=\"/images/a.png\" icon=\"/images/a.png\"/>"
                      "<value name=\"/images/b.png\" icon=\"/images/b.png\"/>")
            + setting("isMqaSource", "boolean", "", needs("lowLatency", "OFF"))
            + setting("lowLatency", "boolean", "explanation=\"Text\" helpUrl=\"http://h/\"",
                      needs("isMqaSource", "OFF"))
            + setting("latency", "range", "hideIfDisabled=\"true\"",
                      "<value min=\"50\" max=\"150\" step=\"10\" units=\"ms\"/>"
                      + needs("lowLatency", "ON"))
            + "</menuGroup></settings>";
}

QString TstSources::value(const QString &key) const
{
    for (const Setting &s : m_client->sourceSettings()) {
        if (s.key == key)
            return s.value;
    }
    return QString();
}

QStringList TstSources::shown() const
{
    QStringList ids;
    for (const Source &s : m_client->sources()) {
        if (!s.hidden)
            ids << s.id;
    }
    return ids;
}

void TstSources::init()
{
    m_nam = new QNetworkAccessManager(this);
    m_player = new FakePlayer(this);
    QVERIFY(m_player->listen());
    m_hidden = QStringList { IDS.at(1) };
    m_names = IDS;
    m_values = { { QStringLiteral("icon"), "/images/a.png" },
                 { QStringLiteral("isMqaSource"), "OFF" }, { QStringLiteral("lowLatency"), "ON" },
                 { QStringLiteral("latency"), "50" } };
    m_mode = "1";
    m_lastMode.clear();
    m_player->serve(QStringLiteral("/SyncStatus"),
                    "<SyncStatus etag=\"s\" syncStat=\"s\" name=\"Den\" volume=\"20\"/>");
    m_player->serve(QStringLiteral("/Presets"), "<presets prid=\"1\"/>");
    m_player->setStatus("<status etag=\"e\"><state>stop</state><syncStat>s</syncStat></status>");
    m_player->handle(INPUTS, [this](const QUrlQuery &) { return inputs(); });
    m_player->handle(SETTINGS, [this](const QUrlQuery &query) {
        for (int i = 0; i < IDS.size(); ++i) {
            if (query.queryItemValue(QStringLiteral("id")) == QLatin1String("capture-") + IDS.at(i))
                return settingsOf(i);
        }
        const QByteArray xml = settings();
        m_lastMode.clear();
        return xml;
    });
    m_player->handlePost(HIDE, [this](const QUrlQuery &, const QByteArray &body) {
        for (int i = 0; i < IDS.size(); ++i) {
            const QString id = IDS.at(i);
            const QByteArray name = "capture-" + id.toUtf8() + "-name=";
            if (body.startsWith(name))
                m_names[i] = QUrl::fromPercentEncoding(body.mid(name.size()));
            else if (body == "capture-" + id.toUtf8() + "-hide=ON" && !m_hidden.contains(id))
                m_hidden << id;
            else if (body == "capture-" + id.toUtf8() + "-hide=OFF")
                m_hidden.removeAll(id);
            for (const QString &key : m_values.keys()) {
                const QByteArray other = "capture-" + id.toUtf8() + '-' + key.toUtf8() + '=';
                if (body.startsWith(other))
                    m_values[key] = QByteArray::fromPercentEncoding(body.mid(other.size()));
            }
        }
        return qMakePair(200, QByteArray());
    });
    m_player->handlePost(MODE, [this](const QUrlQuery &, const QByteArray &body) {
        m_lastMode = m_mode;
        m_mode = body.mid(body.indexOf('=') + 1);
        return qMakePair(200, QByteArray());
    });

    m_client = new Client(m_nam, QStringLiteral("127.0.0.1"), m_player->port());
    m_client->setTiming(fastTiming());
    m_client->start();
    QTRY_VERIFY(m_client->online());
}

void TstSources::cleanup()
{
    delete m_client;
    m_client = nullptr;
    delete m_player;
    m_player = nullptr;
    delete m_nam;
    m_nam = nullptr;
}

void TstSources::read()
{
    m_client->refreshSources();
    QTRY_COMPARE(m_client->sourcesState(), Client::SourcesRead);
    // Past the one-second rule (300 ms here), so a change reads at once.
    QTest::qWait(350);
}

// Reads the settings of an input.
void TstSources::open(int input)
{
    m_client->readSource(IDS.at(input));
    QTRY_COMPARE(m_client->sourceSettingsState(), Client::SourcesRead);
    QTest::qWait(350);   // as in read()
}

void TstSources::everyInputIsListed()
{
    QCOMPARE(m_client->sourcesState(), Client::SourcesUnread);
    m_client->refreshSources();
    QTRY_COMPARE(m_client->sourcesState(), Client::SourcesRead);
    QCOMPARE(m_player->requests(SETTINGS).value(0).target, QByteArray("/Settings?id=capture"));
    QCOMPARE(m_client->sources().size(), 2);
    QCOMPARE(m_client->sources().at(0).name, IDS.at(0));
    QCOMPARE(m_client->sources().at(0).image, QStringLiteral("/images/i.png"));
    QCOMPARE(shown(), QStringList { IDS.at(0) });
    QCOMPARE(m_client->bluetoothModes().size(), 4);
    QCOMPARE(m_client->bluetoothModes().at(1).value, QStringLiteral("1"));
    QCOMPARE(m_client->bluetoothModes().at(1).name, QStringLiteral("Automatic"));
    QCOMPARE(m_client->bluetoothMode(), QStringLiteral("1"));
    QCOMPARE(m_client->bluetoothExplanation(), QStringLiteral("Text"));

    // The same again changes nothing.
    QSignalSpy sources(m_client, &Client::sourcesChanged);
    QSignalSpy modes(m_client, &Client::bluetoothModesChanged);
    QSignalSpy mode(m_client, &Client::bluetoothModeChanged);
    m_client->refreshSources();
    QTRY_COMPARE(sent(SETTINGS), 2);
    QTest::qWait(100);
    QCOMPARE(sources.size() + modes.size() + mode.size(), 0);

    // An input hidden elsewhere follows a read of the inputs alone (Home).
    m_hidden = IDS;
    m_client->refreshInputs();
    QTRY_COMPARE(sources.size(), 1);
    QCOMPARE(shown(), QStringList());
}

void TstSources::theSettingsAreReadAfterARedirect()
{
    // The API port sends the reader on to another port (measured).
    FakePlayer other;
    QVERIFY(other.listen());
    other.handle(SETTINGS, [this](const QUrlQuery &) { return settings(); });
    m_player->stopHandling(SETTINGS);
    m_player->redirect(SETTINGS, QUrl(QStringLiteral("http://127.0.0.1:%1/Settings?id=capture")
                                              .arg(other.port())));
    m_client->refreshSources();
    QTRY_COMPARE(m_client->sources().size(), 2);
    QCOMPARE(other.requests(SETTINGS).size(), 1);
}

void TstSources::aPlayerWithoutBluetoothModes()
{
    // Invented: a player with one input and no Bluetooth.
    m_player->handle(SETTINGS, [](const QUrlQuery &) {
        return QByteArray("<settings><menuGroup id=\"capture\"><menuGroup id=\"capture-x\"/>"
                          "</menuGroup></settings>");
    });
    read();
    QCOMPARE(m_client->sources().size(), 1);
    QCOMPARE(m_client->bluetoothModes().size(), 0);
}

void TstSources::aFailedFirstRead_data()
{
    QTest::addColumn<QString>("path");
    QTest::newRow("the settings") << SETTINGS;
    QTest::newRow("the inputs") << INPUTS;
}

void TstSources::aFailedFirstRead()
{
    QFETCH(QString, path);
    // A client that has not read the inputs yet. Invented, as a failed read
    // was not seen.
    m_player->failWith(path, 404);
    Client client(m_nam, QStringLiteral("127.0.0.1"), m_player->port());
    client.setTiming(fastTiming());
    client.start();
    QTRY_VERIFY(client.online());
    client.refreshSources();
    QTRY_COMPARE(client.sourcesState(), Client::SourcesFailed);
    QCOMPARE(client.sources().size(), 0);
    m_player->stopFailing(path);
    client.refreshSources();
    QCOMPARE(client.sourcesState(), Client::SourcesUnread);   // under way again
    QTRY_COMPARE(client.sourcesState(), Client::SourcesRead);
    QCOMPARE(client.sources().size(), 2);
}

void TstSources::aFailedReadKeepsTheLastValues()
{
    read();
    m_player->failWith(SETTINGS, 500);   // invented
    m_player->failWith(INPUTS, 500);
    QSignalSpy sources(m_client, &Client::sourcesChanged);
    const int before = sent(INPUTS);
    m_client->refreshSources();
    QTRY_COMPARE(sent(SETTINGS), 2);
    QTRY_COMPARE(sent(INPUTS), before + 1);
    QTest::qWait(100);
    QCOMPARE(sources.size(), 0);
    QCOMPARE(m_client->sourcesState(), Client::SourcesRead);
    QCOMPARE(m_client->sources().size(), 2);
    QCOMPARE(m_client->bluetoothMode(), QStringLiteral("1"));
}

void TstSources::hidingSendsTheSetting_data()
{
    QTest::addColumn<int>("input");
    QTest::addColumn<bool>("hidden");
    QTest::addColumn<QByteArray>("form");
    QTest::addColumn<QStringList>("shownThen");
    QTest::newRow("hide") << 0 << true << QByteArray("capture-xdynamic-Source1-hide=ON")
                          << QStringList();
    QTest::newRow("show") << 1 << false << QByteArray("capture-xdynamic-Source2-hide=OFF") << IDS;
}

void TstSources::hidingSendsTheSetting()
{
    QFETCH(int, input);
    QFETCH(bool, hidden);
    QFETCH(QByteArray, form);
    QFETCH(QStringList, shownThen);
    read();
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceHidden(IDS.at(input), hidden);
    QVERIFY(m_client->sourcesBusy());
    QTRY_VERIFY(!m_client->sourcesBusy());
    QCOMPARE(shown(), shownThen);
    QCOMPARE(m_client->inputs().size(), shownThen.size() + 1);   // Home's list too
    QCOMPARE(failed.size(), 0);
    QCOMPARE(sent(HIDE), 1);
    const FakePlayer::Request request = m_player->requests(HIDE).value(0);
    QCOMPARE(request.method, QByteArray("POST"));
    QCOMPARE(request.contentType, QByteArray("application/x-www-form-urlencoded"));
    QCOMPARE(request.target, QByteArray("/setting"));
    QCOMPARE(request.body, form);
}

void TstSources::aFailedHideIsReported_data()
{
    // Invented: the player was not seen to refuse.
    QTest::addColumn<int>("http");
    QTest::addColumn<QByteArray>("answer");
    QTest::addColumn<QString>("error");
    QTest::newRow("an error") << 200 << QByteArray("<error><message>no</message></error>") << "no";
    QTest::newRow("an error status") << 500 << QByteArray() << "HTTP 500";
}

void TstSources::aFailedHideIsReported()
{
    QFETCH(int, http);
    QFETCH(QByteArray, answer);
    QFETCH(QString, error);
    read();
    m_player->handlePost(HIDE, [http, answer](const QUrlQuery &, const QByteArray &) {
        return qMakePair(http, answer);
    });
    const int reads = sent(INPUTS);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceHidden(IDS.at(0), true);
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(1).toString(), error);
    QVERIFY(!m_client->sourcesBusy());
    QCOMPARE(shown(), QStringList { IDS.at(0) });
    QCOMPARE(sent(HIDE), 1);
    QCOMPARE(sent(INPUTS), reads + 1);
}

void TstSources::aHideWithoutAnAnswerReadsTheInputs()
{
    read();
    Client::Timing t = fastTiming();
    t.commandTimeoutMs = 500;
    m_client->setTiming(t);
    // Carried out, but answered too late (invented).
    m_player->delay(HIDE, 2000);
    m_hidden = IDS;
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceHidden(IDS.at(0), true);
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(1).toString(), QStringLiteral("no answer"));
    QCOMPARE(shown(), QStringList());
    QCOMPARE(sent(HIDE), 1);
}

void TstSources::anUnchangedInputIsReported()
{
    read();
    // Invented: accepted, but nothing changed.
    m_player->handlePost(HIDE, [](const QUrlQuery &, const QByteArray &) {
        return qMakePair(200, QByteArray());
    });
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceHidden(IDS.at(0), true);
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(1).toString(), QStringLiteral("not changed"));
    QCOMPARE(shown(), QStringList { IDS.at(0) });
}

void TstSources::anUnreadResultIsReported()
{
    read();
    m_player->failWith(INPUTS, 500);   // invented
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceHidden(IDS.at(0), true);
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(1).toString(), QStringLiteral("inputs not read"));
    QVERIFY(!m_client->sourcesBusy());
}

void TstSources::busyLastsUntilTheResultIsRead()
{
    read();
    m_client->refreshInputs();   // so the read after the change has to wait
    const int reads = sent(INPUTS);
    QTRY_COMPARE(sent(INPUTS), reads + 1);
    bool readWhenDone = false;
    connect(m_client, &Client::sourcesBusyChanged, m_client, [&]() {
        if (!m_client->sourcesBusy())
            readWhenDone = shown().isEmpty();
    });
    m_client->setSourceHidden(IDS.at(0), true);
    QTRY_COMPARE(sent(HIDE), 1);
    QTRY_VERIFY(!m_client->sourcesBusy());
    QVERIFY(readWhenDone);
}

void TstSources::aReadFromBeforeAChangeDoesNotCount()
{
    read();
    // A read that is answered after the change with the list as it was
    // (invented).
    const QByteArray old = inputs();
    const int reads = sent(INPUTS);
    m_player->handle(INPUTS, [this, old, reads](const QUrlQuery &) {
        return sent(INPUTS) == reads + 1 ? old : inputs();
    });
    m_player->delay(INPUTS, 200);
    m_client->refreshInputs();
    QTRY_COMPARE(sent(INPUTS), reads + 1);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceHidden(IDS.at(0), true);
    m_client->refreshInputs();   // sends nothing during a change
    m_client->refreshSources();
    QTRY_VERIFY(!m_client->sourcesBusy());
    QCOMPARE(failed.size(), 0);
    QCOMPARE(shown(), QStringList());
    QCOMPARE(sent(INPUTS), reads + 2);
    QCOMPARE(sent(SETTINGS), 1);
}

void TstSources::aChangeFromAHandlerWaitsForItsOwnRead()
{
    read();
    bool started = false;
    connect(m_client, &Client::sourcesChanged, m_client, [&]() {
        if (!started) {
            started = true;
            m_client->setSourceHidden(IDS.at(0), true);
        }
    });
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_hidden.clear();   // shown elsewhere, which this read finds
    m_client->refreshInputs();
    QTRY_VERIFY(started);
    QTRY_VERIFY(!m_client->sourcesBusy());
    QCOMPARE(failed.size(), 0);
    QCOMPARE(shown(), QStringList { IDS.at(1) });
}

void TstSources::aSettingsReadGoesOnDuringAHide()
{
    read();
    m_mode = "2";   // set elsewhere
    m_player->delay(SETTINGS, 200);
    m_player->delay(INPUTS, 500);
    m_client->refreshSources();
    QTRY_COMPARE(sent(SETTINGS), 2);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceHidden(IDS.at(0), true);
    QTRY_COMPARE(m_client->bluetoothMode(), QStringLiteral("2"));
    QVERIFY(m_client->sourcesBusy());   // that read did not end the change
    QTRY_VERIFY(!m_client->sourcesBusy());
    QCOMPARE(failed.size(), 0);
    QCOMPARE(shown(), QStringList());
}

void TstSources::theSettingsOfAnInputAreRead()
{
    m_client->readSource(IDS.at(0));   // not known yet
    QTest::qWait(100);
    QCOMPARE(sent(SETTINGS), 0);
    read();
    QCOMPARE(m_client->sourceSettingsState(), Client::SourcesUnread);
    open(0);
    QCOMPARE(m_player->requests(SETTINGS).value(1).target,
             QByteArray("/Settings?id=capture-xdynamic-Source1"));
    QCOMPARE(m_client->sourceSettingsId(), IDS.at(0));
    QCOMPARE(m_client->sourceSettings().size(), 5);
    QCOMPARE(value(QStringLiteral("name")), IDS.at(0));
    const Setting latency = m_client->sourceSettings().at(4);
    QVERIFY(latency.ranged && latency.available);
    QCOMPARE(latency.maximum, 150);
}

void TstSources::anotherInputReplacesTheSettings()
{
    read();
    open(0);
    m_player->delay(SETTINGS, 200);
    m_client->readSource(IDS.at(0));   // still under way when the other is asked for
    QTRY_COMPARE(sent(SETTINGS), 3);
    m_client->readSource(IDS.at(1));
    QCOMPARE(m_client->sourceSettingsId(), IDS.at(1));
    QCOMPARE(m_client->sourceSettingsState(), Client::SourcesUnread);
    QVERIFY(m_client->sourceSettings().isEmpty());
    QTRY_COMPARE(m_client->sourceSettingsState(), Client::SourcesRead);
    QCOMPARE(value(QStringLiteral("name")), IDS.at(1));
}

void TstSources::aFailedReadOfAnInput_data()
{
    // Invented: neither was seen.
    QTest::addColumn<QByteArray>("answer");   // empty: HTTP 500
    QTest::newRow("an error status") << QByteArray();
    QTest::newRow("another page") << QByteArray("<settings><menuGroup id=\"capture\"/></settings>");
}

void TstSources::aFailedReadOfAnInput()
{
    QFETCH(QByteArray, answer);
    read();
    if (answer.isEmpty())
        m_player->failWith(SETTINGS, 500);
    else
        m_player->handle(SETTINGS, [answer](const QUrlQuery &) { return answer; });
    m_client->readSource(IDS.at(0));
    QTRY_COMPARE(m_client->sourceSettingsState(), Client::SourcesFailed);
    QCOMPARE(m_client->sourceSettingsId(), IDS.at(0));
    m_client->readSource(IDS.at(0));   // tries again
    QCOMPARE(m_client->sourceSettingsState(), Client::SourcesUnread);
    QTRY_COMPARE(sent(SETTINGS), 3);
}

void TstSources::aFailedReadKeepsTheSettingsOfAnInput()
{
    read();
    open(0);
    m_player->failWith(SETTINGS, 500);
    m_client->readSource(IDS.at(0));
    QTRY_COMPARE(sent(SETTINGS), 3);
    QTest::qWait(100);
    QCOMPARE(m_client->sourceSettingsState(), Client::SourcesRead);
    QCOMPARE(value(QStringLiteral("name")), IDS.at(0));
}

void TstSources::anInputThatIsGoneFails()
{
    read();
    open(0);
    m_client->readSource(QStringLiteral("input0"));   // not one of the settings
    QCOMPARE(m_client->sourceSettingsId(), QStringLiteral("input0"));
    QCOMPARE(m_client->sourceSettingsState(), Client::SourcesFailed);
    QVERIFY(m_client->sourceSettings().isEmpty());
    QTest::qWait(100);
    QCOMPARE(sent(SETTINGS), 2);
}

void TstSources::anInputIsNotReadDuringAChange()
{
    read();
    open(0);
    m_client->setSourceHidden(IDS.at(0), true);
    m_client->readSource(IDS.at(1));   // not during a change
    QCOMPARE(m_client->sourceSettingsId(), IDS.at(0));
    QTRY_VERIFY(!m_client->sourcesBusy());
    m_client->stop();
    m_client->readSource(IDS.at(1));
    QTest::qWait(400);
    QCOMPARE(sent(SETTINGS), 2);
}

void TstSources::aSettingIsSent_data()
{
    QTest::addColumn<int>("input");
    QTest::addColumn<QString>("key");
    QTest::addColumn<QString>("sentValue");
    QTest::addColumn<QByteArray>("form");
    QTest::newRow("a name") << 0 << "name" << "Tape deck"
                            << QByteArray("capture-xdynamic-Source1-name=Tape%20deck");
    QTest::newRow("a hidden input") << 1 << "name" << "Tape"
                                    << QByteArray("capture-xdynamic-Source2-name=Tape");
    // At once the player has this name as sent; it changes it later (measured).
    QTest::newRow("encoded") << 0 << "name" << QString::fromUtf8("Test & é + 100% \"x\"")
                             << QByteArray("capture-xdynamic-Source1-name="
                                           "Test%20%26%20%C3%A9%20%2B%20100%25%20%22x%22");
    QTest::newRow("an icon") << 0 << "icon" << "/images/b.png"
                             << QByteArray("capture-xdynamic-Source1-icon=%2Fimages%2Fb.png");
    QTest::newRow("a switch") << 0 << "lowLatency" << "OFF"
                              << QByteArray("capture-xdynamic-Source1-lowLatency=OFF");
    QTest::newRow("a step") << 0 << "latency" << "150"
                            << QByteArray("capture-xdynamic-Source1-latency=150");
}

void TstSources::aSettingIsSent()
{
    QFETCH(int, input);
    QFETCH(QString, key);
    QFETCH(QString, sentValue);
    QFETCH(QByteArray, form);
    read();
    open(input);
    const int reads = sent(INPUTS);
    QSignalSpy failed(m_client, &Client::commandFailed);
    QString valueWhenDone;
    connect(m_client, &Client::sourcesBusyChanged, m_client, [&]() {
        if (!m_client->sourcesBusy())
            valueWhenDone = value(key);
    });
    m_client->setSourceSetting(IDS.at(input), key, sentValue);
    QVERIFY(m_client->sourcesBusy());
    QTRY_VERIFY(!m_client->sourcesBusy());
    QCOMPARE(valueWhenDone, sentValue);
    QCOMPARE(shown(), QStringList { IDS.at(0) });
    QCOMPARE(failed.size(), 0);
    QCOMPARE(sent(HIDE), 1);
    const FakePlayer::Request request = m_player->requests(HIDE).value(0);
    QCOMPARE(request.method, QByteArray("POST"));
    QCOMPARE(request.target, QByteArray("/setting"));
    QCOMPARE(request.body, form);
    QCOMPARE(sent(SETTINGS), 3);
    // Home's list follows.
    QTRY_COMPARE(sent(INPUTS), reads + 1);
    if (input == 0 && key == QLatin1String("name"))
        QTRY_COMPARE(m_client->inputs().at(1).text, sentValue);
}

void TstSources::aSettingThatIsNotOfferedIsNotSent_data()
{
    QTest::addColumn<int>("input");
    QTest::addColumn<QString>("key");
    QTest::addColumn<QString>("newValue");
    QTest::newRow("another input") << 1 << "name" << "Tape";
    QTest::newRow("an unknown key") << 0 << "groupCompress" << "ON";
    QTest::newRow("an unknown icon") << 0 << "icon" << "/images/c.png";
    QTest::newRow("no switch value") << 0 << "lowLatency" << "maybe";
    QTest::newRow("below the range") << 0 << "latency" << "40";
    QTest::newRow("above the range") << 0 << "latency" << "160";
    QTest::newRow("between two steps") << 0 << "latency" << "55";
    QTest::newRow("no number") << 0 << "latency" << "";
    QTest::newRow("not available") << 0 << "isMqaSource" << "ON";
}

void TstSources::aSettingThatIsNotOfferedIsNotSent()
{
    QFETCH(int, input);
    QFETCH(QString, key);
    QFETCH(QString, newValue);
    read();
    open(0);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceSetting(IDS.at(input), key, newValue);
    QCOMPARE(failed.size(), 1);
    QVERIFY(!m_client->sourcesBusy());
    QTest::qWait(100);
    QCOMPARE(sent(HIDE), 0);
}

void TstSources::aSettingGoesToThePathOfThePage()
{
    // Invented: an input's settings on another path.
    m_player->handle(SETTINGS, [this](const QUrlQuery &query) {
        if (query.queryItemValue(QStringLiteral("id")) == QLatin1String("capture"))
            return settings();
        return settingsOf(0).replace("url=\"/setting\"", "url=\"/audiomodes\"");
    });
    read();
    open(0);
    m_client->setSourceSetting(IDS.at(0), QStringLiteral("name"), QStringLiteral("Tape"));
    QTRY_COMPARE(sent(MODE), 1);
    QCOMPARE(sent(HIDE), 0);
}

void TstSources::aFailedSettingIsReported_data()
{
    // Invented, as for hiding.
    QTest::addColumn<int>("http");   // 0: no answer in time
    QTest::addColumn<QByteArray>("answer");
    QTest::addColumn<bool>("readable");
    QTest::addColumn<QString>("error");
    QTest::newRow("an error") << 200 << QByteArray("<error><message>no</message></error>")
                              << true << "no";
    QTest::newRow("an error status") << 500 << QByteArray() << true << "HTTP 500";
    QTest::newRow("no answer") << 0 << QByteArray() << true << "no answer";
    QTest::newRow("another value") << 200 << QByteArray() << true << "not changed";
    QTest::newRow("not read") << 200 << QByteArray() << false << "settings not read";
}

void TstSources::aFailedSettingIsReported()
{
    QFETCH(int, http);
    QFETCH(QByteArray, answer);
    QFETCH(bool, readable);
    QFETCH(QString, error);
    read();
    open(0);
    m_player->handlePost(HIDE, [http, answer](const QUrlQuery &, const QByteArray &) {
        return qMakePair(http, answer);
    });
    if (http == 0) {
        Client::Timing t = fastTiming();
        t.commandTimeoutMs = 500;
        m_client->setTiming(t);
        m_player->delay(HIDE, 2000);
    }
    if (!readable)
        m_player->failWith(SETTINGS, 500);
    m_names[0] = QStringLiteral("Other");   // what the player has then
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceSetting(IDS.at(0), QStringLiteral("name"), QStringLiteral("Tape"));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(1).toString(), error);
    QVERIFY(!m_client->sourcesBusy());
    QCOMPARE(value(QStringLiteral("name")), readable ? QStringLiteral("Other") : IDS.at(0));
    QCOMPARE(sent(HIDE), 1);
    QCOMPARE(sent(SETTINGS), 3);
}

void TstSources::aSettingFromBeforeAChangeDoesNotCount()
{
    read();
    open(0);
    // Answered after the change with the settings as they were (invented).
    const QByteArray old = settingsOf(0);
    m_player->handle(SETTINGS, [this, old](const QUrlQuery &) {
        return sent(SETTINGS) == 3 ? old : settingsOf(0);
    });
    m_player->delay(SETTINGS, 200);
    m_client->readSource(IDS.at(0));
    QTRY_COMPARE(sent(SETTINGS), 3);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceSetting(IDS.at(0), QStringLiteral("latency"), QStringLiteral("80"));
    m_client->readSource(IDS.at(0));   // sends nothing during a change
    QTRY_VERIFY(!m_client->sourcesBusy());
    QCOMPARE(failed.size(), 0);
    QCOMPARE(value(QStringLiteral("latency")), QStringLiteral("80"));
    QCOMPARE(sent(SETTINGS), 4);
}

void TstSources::otherReadsGoOnDuringASetting()
{
    read();
    open(0);
    m_hidden = IDS;   // hidden elsewhere
    const int reads = sent(INPUTS);
    m_player->delay(INPUTS, 200);
    m_player->delay(SETTINGS, 500);
    m_client->refreshInputs();
    QTRY_COMPARE(sent(INPUTS), reads + 1);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceSetting(IDS.at(0), QStringLiteral("name"), QStringLiteral("Tape"));
    QTRY_COMPARE(shown(), QStringList());
    QVERIFY(m_client->sourcesBusy());   // that read did not end the change
    QTRY_VERIFY(!m_client->sourcesBusy());
    QCOMPARE(failed.size(), 0);
    QCOMPARE(value(QStringLiteral("name")), QStringLiteral("Tape"));
}

void TstSources::anInputIsReadWhileAnotherIsHidden()
{
    read();
    m_player->delay(SETTINGS, 200);
    m_player->delay(INPUTS, 600);
    m_client->readSource(IDS.at(1));
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceHidden(IDS.at(0), true);
    QTRY_COMPARE(m_client->sourceSettingsState(), Client::SourcesRead);
    QVERIFY(m_client->sourcesBusy());   // that read did not end the change
    QTRY_VERIFY(!m_client->sourcesBusy());
    QCOMPARE(failed.size(), 0);
}

void TstSources::inputsFromBeforeASettingDoNotCount()
{
    read();
    open(0);
    const QByteArray old = inputs();
    const int reads = sent(INPUTS);
    m_player->handle(INPUTS, [this, old, reads](const QUrlQuery &) {
        return sent(INPUTS) == reads + 1 ? old : inputs();
    });
    m_player->delay(INPUTS, 1000);   // answered after the change (invented)
    m_client->refreshInputs();
    QTRY_COMPARE(sent(INPUTS), reads + 1);
    m_client->setSourceSetting(IDS.at(0), QStringLiteral("name"), QStringLiteral("Tape"));
    QTRY_VERIFY(!m_client->sourcesBusy());
    QTRY_COMPARE(sent(INPUTS), reads + 2);
    QTRY_COMPARE(m_client->inputs().at(1).text, QStringLiteral("Tape"));
}

void TstSources::namesFromBeforeASettingDoNotCount()
{
    read();
    open(0);
    const QByteArray old = settings();
    const auto lists = [this]() {
        int n = 0;
        for (const FakePlayer::Request &r : m_player->requests(SETTINGS))
            n += r.query.queryItemValue(QStringLiteral("id")) == QLatin1String("capture");
        return n;
    };
    const int reads = lists();
    m_player->handle(SETTINGS, [=](const QUrlQuery &query) {
        if (query.queryItemValue(QStringLiteral("id")) != QLatin1String("capture"))
            return settingsOf(0);
        return lists() == reads + 1 ? old : settings();
    });
    m_player->delay(SETTINGS, 1000);   // answered after the change (invented)
    m_client->refreshSources();
    QTRY_COMPARE(lists(), reads + 1);
    m_player->stopDelay(SETTINGS);
    m_client->setSourceSetting(IDS.at(0), QStringLiteral("name"), QStringLiteral("Tape"));
    QTRY_VERIFY(!m_client->sourcesBusy());
    m_client->refreshSources();   // as the page does when it is shown again
    QTRY_COMPARE(m_client->sources().at(0).name, QStringLiteral("Tape"));
}

void TstSources::theBluetoothModeIsTheOneSent()
{
    read();
    QSignalSpy changed(m_client, &Client::bluetoothModeChanged);
    QSignalSpy failed(m_client, &Client::commandFailed);
    // The page enables its menu before it shows the new mode.
    bool busyThen = true;
    connect(m_client, &Client::bluetoothModeChanged, m_client,
            [&]() { busyThen = m_client->sourcesBusy(); });
    m_client->setBluetoothMode(QStringLiteral("0"));
    QVERIFY(m_client->sourcesBusy());
    QTRY_COMPARE(changed.size(), 1);
    QVERIFY(!busyThen);
    QCOMPARE(m_client->bluetoothMode(), QStringLiteral("0"));
    QCOMPARE(m_player->requests(MODE).value(0).body, QByteArray("bluetoothAutoplay=0"));
    // Not read again: the player would still give the old one.
    QTest::qWait(400);
    QCOMPARE(sent(SETTINGS), 1);
    QCOMPARE(m_lastMode, QByteArray("1"));

    m_client->setBluetoothMode(QStringLiteral("0"));   // already set
    QVERIFY(!m_client->sourcesBusy());
    QTest::qWait(100);
    QCOMPARE(sent(MODE), 1);
    QCOMPARE(failed.size(), 0);
}

void TstSources::aReadRightAfterAModeChangeWaits()
{
    read();
    // The page opened again during the change reads when it ends.
    connect(m_client, &Client::sourcesBusyChanged, m_client, [&]() {
        if (!m_client->sourcesBusy())
            m_client->refreshSources();
    });
    m_client->setBluetoothMode(QStringLiteral("0"));
    QTRY_COMPARE(m_client->bluetoothMode(), QStringLiteral("0"));
    QTest::qWait(100);
    QCOMPARE(sent(SETTINGS), 1);
    m_lastMode.clear();   // by then the player gives the new one (measured)
    QTRY_COMPARE(sent(SETTINGS), 2);
    QTest::qWait(100);
    QCOMPARE(m_client->bluetoothMode(), QStringLiteral("0"));
}

void TstSources::aModeFromBeforeAChangeDoesNotCount()
{
    read();
    m_player->delay(SETTINGS, 200);   // invented; answered with the old mode
    m_client->refreshSources();
    QTRY_COMPARE(sent(SETTINGS), 2);
    m_client->setBluetoothMode(QStringLiteral("0"));
    QTRY_COMPARE(m_client->bluetoothMode(), QStringLiteral("0"));
    QTest::qWait(400);
    QCOMPARE(m_client->bluetoothMode(), QStringLiteral("0"));
}

void TstSources::theInputsAreReadAfterAModeChange()
{
    read();
    const int reads = sent(INPUTS);
    m_client->setBluetoothMode(QStringLiteral("2"));
    m_client->refreshInputs();   // sends nothing during the change
    QTRY_COMPARE(m_client->bluetoothMode(), QStringLiteral("2"));
    QTRY_COMPARE(sent(INPUTS), reads + 1);
}

void TstSources::aFailedModeIsReportedAndReadAgain_data()
{
    // Invented, as for hiding.
    QTest::addColumn<int>("http");   // 0: no answer in time
    QTest::addColumn<QByteArray>("answer");
    QTest::addColumn<QString>("error");
    QTest::newRow("an error") << 200 << QByteArray("<error><message>no</message></error>") << "no";
    QTest::newRow("an error status") << 500 << QByteArray() << "HTTP 500";
    QTest::newRow("no answer") << 0 << QByteArray() << "no answer";
}

void TstSources::aFailedModeIsReportedAndReadAgain()
{
    QFETCH(int, http);
    QFETCH(QByteArray, answer);
    QFETCH(QString, error);
    read();
    m_mode = "2";   // set elsewhere meanwhile
    m_player->handlePost(MODE, [http, answer](const QUrlQuery &, const QByteArray &) {
        return qMakePair(http, answer);
    });
    if (http == 0) {
        Client::Timing t = fastTiming();
        t.commandTimeoutMs = 500;
        m_client->setTiming(t);
        m_player->delay(MODE, 2000);
    }
    QSignalSpy failed(m_client, &Client::commandFailed);
    QString modeThen;
    connect(m_client, &Client::commandFailed, m_client,
            [&]() { modeThen = m_client->bluetoothMode(); });
    m_client->setBluetoothMode(QStringLiteral("0"));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(1).toString(), error);
    QCOMPARE(modeThen, QStringLiteral("1"));
    QTRY_COMPARE(m_client->bluetoothMode(), QStringLiteral("2"));
}

void TstSources::aRedirectIsNotFollowed()
{
    read();
    FakePlayer other;
    QVERIFY(other.listen());
    const QString to = QStringLiteral("http://127.0.0.1:%1%2");
    m_player->stopHandling(HIDE);
    m_player->stopHandling(MODE);
    m_player->redirect(HIDE, QUrl(to.arg(other.port()).arg(HIDE)));
    m_player->redirect(MODE, QUrl(to.arg(other.port()).arg(MODE)));
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setBluetoothMode(QStringLiteral("0"));
    QTRY_COMPARE(failed.size(), 1);
    m_client->setSourceHidden(IDS.at(0), true);
    QTRY_COMPARE(failed.size(), 2);
    QTest::qWait(100);
    QCOMPARE(other.requests().size(), 0);
    QCOMPARE(m_client->bluetoothMode(), QStringLiteral("1"));
}

void TstSources::oneChangeAtATime()
{
    read();
    open(0);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceHidden(IDS.at(0), true);
    m_client->setSourceHidden(IDS.at(1), false);
    m_client->setSourceSetting(IDS.at(0), QStringLiteral("name"), QStringLiteral("Tape"));
    m_client->setBluetoothMode(QStringLiteral("0"));
    QCOMPARE(failed.size(), 3);
    QTRY_VERIFY(!m_client->sourcesBusy());
    QTest::qWait(100);
    QCOMPARE(sent(HIDE), 1);
    QCOMPARE(sent(MODE), 0);
    m_client->setBluetoothMode(QStringLiteral("0"));   // and then again
    QTRY_COMPARE(m_client->bluetoothMode(), QStringLiteral("0"));
}

void TstSources::unknownValuesAreNotSent()
{
    read();
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceHidden(QStringLiteral("input0"), true);
    m_client->setSourceSetting(QStringLiteral("input0"), QStringLiteral("name"),
                               QStringLiteral("Tape"));
    m_client->setBluetoothMode(QStringLiteral("9"));
    QCOMPARE(failed.size(), 3);
    QVERIFY(!m_client->sourcesBusy());
    QTest::qWait(100);
    QCOMPARE(sent(HIDE) + sent(MODE), 0);
}

void TstSources::nothingIsSentBeforeTheSourcesAreRead()
{
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceHidden(IDS.at(0), true);
    m_client->setBluetoothMode(QStringLiteral("0"));
    QCOMPARE(failed.size(), 2);
    QTest::qWait(100);
    QCOMPARE(sent(HIDE) + sent(MODE), 0);
}

void TstSources::nothingIsSentWhileOffline()
{
    read();
    // Invented: a player that answers its polls with an error.
    m_player->failWith(QStringLiteral("/Status"), 500);
    m_player->failWith(QStringLiteral("/SyncStatus"), 500);
    QTRY_VERIFY_WITH_TIMEOUT(!m_client->online(), 10000);
    const int reads = sent(INPUTS) + sent(SETTINGS);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceHidden(IDS.at(0), true);
    m_client->setBluetoothMode(QStringLiteral("0"));
    m_client->refreshSources();
    QCOMPARE(failed.size(), 2);
    QCOMPARE(failed.at(0).at(1).toString(), QStringLiteral("offline"));
    QTest::qWait(400);
    QCOMPARE(sent(HIDE) + sent(MODE), 0);
    QCOMPARE(sent(INPUTS) + sent(SETTINGS), reads);
    QCOMPARE(m_client->sources().size(), 2);
}

void TstSources::nothingIsSentWhileStopped()
{
    read();
    const int reads = sent(INPUTS) + sent(SETTINGS);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->stop();
    QVERIFY(m_client->online());   // a stopped client keeps its last availability
    m_client->setSourceHidden(IDS.at(0), true);
    m_client->setBluetoothMode(QStringLiteral("0"));
    m_client->refreshSources();
    QCOMPARE(failed.size(), 2);
    QVERIFY(!m_client->sourcesBusy());
    QTest::qWait(400);
    QCOMPARE(sent(HIDE) + sent(MODE), 0);
    QCOMPARE(sent(INPUTS) + sent(SETTINGS), reads);
}

void TstSources::aStopFromAHandlerIsNoFailure()
{
    read();
    open(0);
    connect(m_client, &Client::sourceSettingsChanged, m_client, [&]() { m_client->stop(); });
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceSetting(IDS.at(0), QStringLiteral("name"), QStringLiteral("Tape"));
    QTRY_VERIFY(!m_client->sourcesBusy());
    QTest::qWait(100);
    QCOMPARE(value(QStringLiteral("name")), QStringLiteral("Tape"));
    QCOMPARE(failed.size(), 0);
}

void TstSources::aRestartDuringASettingReadsTheResult()
{
    read();
    open(0);
    m_player->delay(HIDE, 300);
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->setSourceSetting(IDS.at(0), QStringLiteral("name"), QStringLiteral("Tape"));
    QTRY_COMPARE(sent(HIDE), 1);
    m_names[0] = QStringLiteral("Tape");   // a delayed POST does not reach the handler
    m_client->stop();
    m_client->start();
    QTRY_VERIFY(!m_client->sourcesBusy());
    QCOMPARE(value(QStringLiteral("name")), QStringLiteral("Tape"));
    QCOMPARE(sent(SETTINGS), 3);
}

void TstSources::aStopEndsAChange_data()
{
    QTest::addColumn<bool>("setting");
    QTest::addColumn<QString>("slow");   // where the change is when it stops
    QTest::newRow("hide, at the player") << false << HIDE;
    QTest::newRow("hide, reading the result") << false << INPUTS;
    QTest::newRow("hide, waiting to read it") << false << QString();
    QTest::newRow("a setting, at the player") << true << HIDE;
    QTest::newRow("a setting, reading the result") << true << SETTINGS;
    QTest::newRow("a setting, waiting to read it") << true << QString();
}

void TstSources::aStopEndsAChange()
{
    QFETCH(bool, setting);
    QFETCH(QString, slow);
    const QString result = setting ? SETTINGS : INPUTS;   // what shows it
    read();
    open(0);
    if (slow.isEmpty()) {
        Client::Timing t = fastTiming();
        t.minIntervalMs = 1500;   // so that it still waits when it stops
        m_client->setTiming(t);
        const int reads = sent(result);
        m_client->refreshSources();
        QTRY_COMPARE(sent(result), reads + 1);
        QTest::qWait(50);
    } else {
        m_player->delay(slow, 300);
    }
    const int reads = sent(result);
    QSignalSpy failed(m_client, &Client::commandFailed);
    if (setting)
        m_client->setSourceSetting(IDS.at(0), QStringLiteral("name"), QStringLiteral("Tape"));
    else
        m_client->setSourceHidden(IDS.at(0), true);
    QTRY_COMPARE(sent(HIDE), 1);
    if (slow == result)
        QTRY_COMPARE(sent(result), reads + 1);
    else
        QTest::qWait(50);
    QVERIFY(m_client->sourcesBusy());
    m_hidden = IDS;   // a delayed POST does not reach the handler
    m_client->stop();
    QTRY_VERIFY(!m_client->sourcesBusy());
    QTest::qWait(slow.isEmpty() ? 1600 : 400);   // past the read that waited
    QCOMPARE(failed.size(), 0);
    QCOMPARE(sent(result), slow == result ? reads + 1 : reads);

    // Started again, it reads and changes as before.
    m_player->stopDelay(slow);
    m_client->start();
    m_client->refreshSources();
    QTRY_COMPARE(shown(), QStringList());
    m_client->setSourceHidden(IDS.at(0), false);
    QTRY_COMPARE(shown(), QStringList { IDS.at(0) });
}

QTEST_GUILESS_MAIN(TstSources)
#include "tst_sources.moc"
