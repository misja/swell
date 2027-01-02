// SPDX-License-Identifier: MIT
// The values QML gets from the player and browse models, read with the
// expressions the pages use (Probe.qml), against the in-process FakePlayer.
// A key or list that does not reach JavaScript fails here instead of showing
// as a blank tile (spec 007, scope item 4). The MPRIS mapping is checked the
// same way, without a session bus (spec 003, AC5).
#include <QtTest>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQmlPropertyMap>
#include <QQuickItem>
#include <QQuickView>

#include "browsemodel.h"
#include "client.h"
#include "fakehousehold.h"
#include "fakeplayer.h"
#include "playermodel.h"
#include "qmlbrowsemodel.h"
#include "qmlplayer.h"
#include "registration.h"

using namespace BluOS;

class TstQmlRuntime : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void presets();
    void inputs();
    void shares();
    void sources();
    void inputsPageFollowsTheBluetoothMode();
    void inputPageSets();
    void inputPageSlider();
    void inputPageSwitch();
    void inputPageOfAnotherPlayer();
    void audioPageSets();
    void audioPageLimits();
    void audioPageShowsWhatThereIs();
    void audioPageResets();
    void audioPageShowsTheReset();
    void aButtonWithAValueIsNotPressed();
    void aPlayerLetGoDuringAChange_data();
    void aPlayerLetGoDuringAChange();
    void audioPageOffline();
    void choiceThatIsNotListed();
    void audioPageOfAnotherPlayer();
    void audioPageOpenedDuringAChange();
    void playerPageSets();
    void playerPageRenames();
    void playerPageShowsWhatThereIs();
    void playerPageOffline();
    void playerPageOfAnotherPlayer();
    void playerPageOpenedDuringAChange();
    void libraryPageSets();
    void libraryPageShowsWhatThereIs();
    void settingsPageRestarts();
    void inputIconPagePicks();
    void inputsPageSwitches();
    void pagesOfASecondary_data();
    void pagesOfASecondary();
    void settingsPageLeadsToTheOthers();
    void libraryPageInAGroup();
    void libraryPageOfflineFromTheStart();
    void renamingAPresetTakesAnyName();
    void miniPlayerOnEveryPage_data();
    void miniPlayerOnEveryPage();
    void miniPlayerWhilePagesMove();
    void miniPlayerNeedsSomethingToPlay();
    void queue();
    void groupValues();
    void shuffleAndRepeat();
    void reorderViewAndModelMove();
    void aViewReadsTheNextPageByItself();
    void reorderDropAndPutBack();
    void reorderCancelAndReload();
    void rowActions();
    void parentActionsArePassedOn();
    void whatBrowsePageAsks();
    void aStationWithoutAPresetActionOffersItsUrl();
    void favouritesAndUnreadRows();
    void letters();
    void moreLinks();
    void presetsFollowThePlayer();
    void mprisFollowsTheStatus();
    void mprisMetadataAndPosition();
    void mprisRequestsReachThePlayer();
    void mprisOffline();
    void mprisWithoutAPlayer();
    void firmwareValues();
    void upgradeStartFromQml();
    void upgradeEndState();

private:
    QString call(const char *function, const QVariant &arg = QVariant());
    QString image(const QString &path) const;

    FakePlayer *m_player = nullptr;
    PlayerModel *m_players = nullptr;
    QQmlEngine *m_engine = nullptr;
    QObject *m_probe = nullptr;
};

static QByteArray album(int i, const QByteArray &extra = QByteArray())
{
    const QByteArray n = QByteArray::number(i);
    return "<item browseKey=\"Lib:Album/" + n + "\" text=\"Album " + n + "\" text2=\"Nobody\" type=\"album\">"
           "<contextMenu>" + extra + "<item actionURL=\"/Add?album=" + n
           + "&amp;where=last\" text=\"Add last\" type=\"addAll-last\"/>"
             "<item actionURL=\"/Share?x=1\" text=\"Share\" type=\"share\"/></contextMenu></item>";
}

static QByteArray section(const QByteArray &letter, const QByteArray &count)
{
    return "<item browseKey=\"Lib:S:" + letter + "\" text=\"" + letter + "\" text2=\"" + count
            + "\" type=\"section\"/>";
}

void TstQmlRuntime::initTestCase()
{
    m_player = new FakePlayer(this);
    QVERIFY(m_player->listen());
    m_player->rememberPort();
    m_player->serve(QStringLiteral("/SyncStatus"),
                    "<SyncStatus etag=\"s\" syncStat=\"s\" name=\"Den\" volume=\"20\" version=\"4.18.18\"/>");
    m_player->serve(QStringLiteral("/upgrade"),
                    "<upgrade inProgress=\"false\" version=\"4.18.20\" available=\"true\">check</upgrade>");
    m_player->setStatus("<status etag=\"e1\"><state>stop</state><prid>1</prid></status>");
    m_player->serve(QStringLiteral("/Presets"),
                    "<presets prid=\"1\">"
                    "<preset id=\"5\" name=\"North Sea FM\" url=\"TuneIn:s1\" image=\"/Artwork?id=5\"/>"
                    "<preset id=\"7\" name=\"Turntable\" url=\"Capture:hw:1?id=input1\" image=\"/images/in.png\"/>"
                    "</presets>");
    m_player->serve(QStringLiteral("/Repeat"), "<playlist length=\"0\" id=\"1\" shuffle=\"0\" repeat=\"0\"/>");
    m_player->serve(QStringLiteral("/RadioBrowse"),
                    "<radiotime service=\"Capture\">"
                    "<item text=\"Optical Input\" inputType=\"spdif\" id=\"input1\" URL=\"Capture%3Ahw%3A1\" image=\"/images/o.png\"/>"
                    "</radiotime>");
    m_player->handle(QStringLiteral("/Browse"), [](const QUrlQuery &q) -> QByteArray {
        const QString key = q.queryItemValue(QStringLiteral("key"), QUrl::FullyDecoded);
        if (key.isEmpty())
            return "<browse type=\"menu\">"
                   "<item browseKey=\"LocalMusic:\" text=\"Library\" type=\"link\"/>"
                   "<item browseKey=\"Airable:\" text=\"Radio\" type=\"link\"/></browse>";
        if (key == QLatin1String("LocalMusic:"))
            return "<browse serviceName=\"Library\" type=\"menu\">"
                   "<item browseKey=\"LocalMusic:MG/LocalMusic-Favourites\" text=\"Favoriten\" type=\"link\"/></browse>";
        // Two pages: the second only through the view's fetchMore.
        if (key == QLatin1String("Paged"))
            return "<browse type=\"albums\" nextKey=\"Paged2\">" + album(0) + album(1) + "</browse>";
        if (key == QLatin1String("Paged2"))
            return "<browse type=\"albums\">" + album(2) + "</browse>";
        if (key == QLatin1String("List"))
            return "<browse type=\"albums\">"
                   + album(0, "<item actionURL=\"/Add?album=0&amp;shuffle=1\" text=\"Shuffle\" type=\"add-shuffle\"/>")
                   + album(1)
                   // A BluOS playlist's menu as measured (spec 010, 2026-11-28):
                   // its delete, the name percent-encoded.
                   + "<item browseKey=\"BluOS:MG/BluOS-Playlist?playlist=A%26B\" text=\"A&amp;B\" type=\"playlist\">"
                     "<contextMenu><item actionURL=\"/Add?playnow=1&amp;service=BluOS&amp;name=A%26B\" text=\"Play now\" type=\"add-now\"/>"
                     "<item actionURL=\"/Delete?name=A%26B&amp;service=BluOS\" text=\"Delete\" type=\"delete\"/>"
                     "</contextMenu></item></browse>";
        // Airable as measured (spec 008 H): the key carries preset_url, the
        // menu no preset action; the second station has the player's own.
        if (key == QLatin1String("Stations"))
            return "<browse type=\"items\">"
                   "<item contextMenuKey=\"Airable:CM/Airable-Item?URL=x&amp;preset_url=Airable%3Aradio%3Ax%2F42\""
                   " image=\"http://images.example/42.png\" text=\"Station 42\" type=\"audio\">"
                   "<contextMenu><item actionURL=\"/AddFavourite?url=x\" text=\"Favourite\" type=\"favourite-add\"/></contextMenu></item>"
                   "<item contextMenuKey=\"TuneIn:CM/x?preset_url=TuneIn%3As1\" text=\"Station 1\" type=\"audio\">"
                   "<contextMenu><item actionURL=\"/SetPreset?name=Station%201&amp;url=TuneIn%3As1\" text=\"Add preset\" type=\"preset\"/></contextMenu></item>"
                   "</browse>";
        if (key == QLatin1String("Index"))
            return "<browse type=\"sections\">" + section("#", "1") + section("A", "2") + section("B", "3")
                    + "</browse>";
        if (key.startsWith(QLatin1String("Lib:S:")))
            return "<browse type=\"albums\">" + album(0) + album(1) + album(2) + "</browse>";
        if (key == QLatin1String("Artist:X"))
            return "<browse serviceName=\"Library\" type=\"menu\">"
                   "<item browseKey=\"Lib:Albums?artist=X\" text=\"Albums\" type=\"link\"/>"
                   "<item browseKey=\"Lib:Songs?artist=X\" text=\"Songs\" type=\"link\"/></browse>";
        if (key == QLatin1String("Lib:Albums?artist=X"))
            return "<browse type=\"albums\">" + album(0) + "</browse>";
        return "<browse type=\"menu\"/>";
    });

    Swell::registerTypes();
    m_players = new Swell::QmlPlayerModel(this);
    Client::Timing t;
    t.pollTimeoutSecs = 1;
    t.deadlineGraceMs = 2000;
    t.commandTimeoutMs = 3000;
    t.readTimeoutMs = 3000;
    t.upgradeTimeoutMs = 3000;
    t.minIntervalMs = 200;
    t.backoffInitialMs = 200;
    t.backoffMaxMs = 400;
    m_players->setClientTiming(t);
    const QString id = QStringLiteral("127.0.0.1:%1").arg(m_player->port());
    m_players->restoreCurrent(id, QString());
    QCOMPARE(m_players->currentId(), id);

    m_engine = new QQmlEngine(this);
    m_engine->rootContext()->setContextProperty(QStringLiteral("players"), m_players);
    QVariantMap roles;
    roles.insert(QStringLiteral("actions"), int(BrowseModel::ActionsRole));
    roles.insert(QStringLiteral("favourites"), int(BrowseModel::FavouritesRole));
    roles.insert(QStringLiteral("loaded"), int(BrowseModel::LoadedRole));
    m_engine->rootContext()->setContextProperty(QStringLiteral("browseRoles"), roles);
    QQmlComponent component(m_engine,
                            QUrl::fromLocalFile(QStringLiteral(SWELL_SOURCE_DIR "/tests/qmlruntime/Probe.qml")));
    m_probe = component.create();
    QVERIFY2(m_probe, qPrintable(component.errorString()));

    Client *client = m_players->client(id);
    QVERIFY(client);
    QTRY_VERIFY(client->online());
    QTRY_COMPARE(m_probe->property("presetCount").toInt(), 2);
    QTRY_COMPARE(m_probe->property("inputCount").toInt(), 1);
    QVERIFY(QMetaObject::invokeMethod(m_probe, "loadAll"));
    QTRY_VERIFY(m_probe->property("ready").toBool());
}

void TstQmlRuntime::cleanupTestCase()
{
    delete m_probe;
    m_probe = nullptr;
}

QString TstQmlRuntime::call(const char *function, const QVariant &arg)
{
    QVariant result;
    const bool ok = arg.isValid()
            ? QMetaObject::invokeMethod(m_probe, function, Q_RETURN_ARG(QVariant, result), Q_ARG(QVariant, arg))
            : QMetaObject::invokeMethod(m_probe, function, Q_RETURN_ARG(QVariant, result));
    if (!ok)
        return QStringLiteral("<no function %1>").arg(QLatin1String(function));
    return result.toString();
}

QString TstQmlRuntime::image(const QString &path) const
{
    return QStringLiteral("http://127.0.0.1:%1%2").arg(m_player->port()).arg(path);
}

void TstQmlRuntime::presets()
{
    const QString radio = QStringLiteral("5|North Sea FM|%1&followRedirects=1|").arg(image(QStringLiteral("/Artwork?id=5")));
    const QString input = QStringLiteral("7|Turntable|%1?followRedirects=1|input1").arg(image(QStringLiteral("/images/in.png")));
    QCOMPARE(call("presetAt", 0), radio);
    QCOMPARE(call("presetAt", 1), input);
    QCOMPARE(call("presetTile", 0), radio);
    QCOMPARE(call("presetTile", 1), input);
}

void TstQmlRuntime::inputs()
{
    const QString optical = QStringLiteral("input1|Optical Input|%1?followRedirects=1|Capture%3Ahw%3A1")
            .arg(image(QStringLiteral("/images/o.png")));
    QCOMPARE(call("inputAt", 0), optical);
    QCOMPARE(call("inputTile", 0), optical);
    QCOMPARE(call("inputImage", QStringLiteral("input1")),
             QStringLiteral("%1?followRedirects=1").arg(image(QStringLiteral("/images/o.png"))));
}

void TstQmlRuntime::shares()
{
    QCOMPARE(call("shares"), QStringLiteral(" 0 false false"));
    m_player->serve(QStringLiteral("/cp/Shares"),
                    "<shares count=\"2\"><share><sharename>\\\\computer\\music</sharename>"
                    "<username></username></share><share><sharename>\\\\computer\\more</sharename>"
                    "<username>someone</username></share></shares>");
    call("refreshShares");
    QTRY_COMPARE(call("shares"),
                 QStringLiteral("\\\\computer\\music| \\\\computer\\more|someone 2 true false"));

    QByteArray message = "Share already mounted";
    m_player->handlePost(QStringLiteral("/cp/AddShare"),
                         [&message](const QUrlQuery &, const QByteArray &) {
        return qMakePair(200, QByteArray("<error><message>" + message + "</message></error>"));
    });
    call("addShare", QStringLiteral("x"));
    QTRY_COMPARE(call("lastShareError"), QStringLiteral("exists"));
    message = "Addshare failed";
    call("addShare", QStringLiteral("x"));
    QTRY_COMPARE(call("lastShareError"), QStringLiteral("refused"));
}

void TstQmlRuntime::sources()
{
    QCOMPARE(call("sources"), QStringLiteral(" false"));
    m_player->serve(QStringLiteral("/Settings"),
                    "<settings><menuGroup id=\"capture\">"
                    "<setting id=\"bluetoothAutoplay\" value=\"1\" explanation=\"Text\">"
                    "<value displayName=\"Manual\" name=\"0\"/>"
                    "<value displayName=\"Automatic\" name=\"1\"/></setting>"
                    "<menuGroup id=\"capture-input1\" displayName=\"Optical Input\""
                    " icon=\"/images/o.png\"/>"
                    "<menuGroup id=\"capture-input2\" displayName=\"Line\" icon=\"/images/l.png\"/>"
                    "</menuGroup></settings>");
    call("refreshSources");
    QTRY_COMPARE(call("sources"),
                 QStringLiteral("input1|Optical Input|false input2|Line|true true"));
    QCOMPARE(call("bluetooth"), QStringLiteral("0|Manual 1|Automatic 1 Text"));
    call("hideSource", QStringLiteral("input1"));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/setting")).size(), 1);
}

// The first item below parent that has this property, with this value if given.
static QQuickItem *findItem(QQuickItem *parent, const char *property, const QVariant &value)
{
    for (QQuickItem *child : parent->childItems()) {
        if (child->property(property).isValid()
                && (!value.isValid() || child->property(property) == value))
            return child;
        if (QQuickItem *found = findItem(child, property, value))
            return found;
    }
    return nullptr;
}

void TstQmlRuntime::inputsPageFollowsTheBluetoothMode()
{
    // Two players with the same modes; the second is on another one.
    QNetworkAccessManager nam;
    FakePlayer doubles[2];
    QScopedPointer<Swell::QmlPlayer> clients[2];
    for (int i = 0; i < 2; ++i) {
        QVERIFY(doubles[i].listen());
        doubles[i].serve(QStringLiteral("/SyncStatus"), "<SyncStatus etag=\"s\" name=\"Den\"/>");
        doubles[i].setStatus("<status etag=\"e\"><state>stop</state></status>");
        doubles[i].serve(QStringLiteral("/RadioBrowse"), "<radiotime service=\"Capture\"/>");
        doubles[i].serve(QStringLiteral("/Settings"),
                         "<settings><menuGroup id=\"capture\"><setting id=\"bluetoothAutoplay\""
                         " value=\"" + QByteArray::number(i) + "\">"
                         "<value displayName=\"Manual\" name=\"0\"/>"
                         "<value displayName=\"Automatic\" name=\"1\"/></setting>"
                         "</menuGroup></settings>");
        clients[i].reset(new Swell::QmlPlayer(&nam, QStringLiteral("127.0.0.1"),
                                              doubles[i].port(), nullptr));
        clients[i]->start();
        QTRY_VERIFY(clients[i]->online());
        clients[i]->refreshSources();
        QTRY_COMPARE(clients[i]->sourcesState(), Client::SourcesRead);
    }

    QQmlPropertyMap players;
    players.insert(QStringLiteral("current"), QVariant::fromValue<QObject *>(clients[0].data()));
    QQmlContext context(m_engine);
    context.setContextProperty(QStringLiteral("players"), &players);
    QQmlComponent component(m_engine, QUrl::fromLocalFile(
            QStringLiteral(SWELL_SOURCE_DIR "/qml/pages/InputsPage.qml")));
    // Opened when the modes are already known.
    QScopedPointer<QObject> object(component.create(&context));
    QQuickItem *page = qobject_cast<QQuickItem *>(object.data());
    QVERIFY2(page, qPrintable(component.errorString()));
    QQuickItem *field = findItem(page, "automaticSelection", QVariant());
    QVERIFY(field);
    QTRY_COMPARE(field->property("value").toString(), QStringLiteral("Manual"));

    // The other player has the same list of modes.
    players.insert(QStringLiteral("current"), QVariant::fromValue<QObject *>(clients[1].data()));
    QTRY_COMPARE(field->property("value").toString(), QStringLiteral("Automatic"));

    // A pick that is refused (invented), then one that is accepted.
    QObject *menu = field->property("menu").value<QObject *>();
    QVERIFY(menu);
    QQuickItem *manual = findItem(qobject_cast<QQuickItem *>(menu), "choice", QStringLiteral("0"));
    QVERIFY(manual);
    QByteArray answer = "<error><message>no</message></error>";
    doubles[1].handlePost(QStringLiteral("/audiomodes"),
                          [&answer](const QUrlQuery &, const QByteArray &) {
        return qMakePair(200, answer);
    });
    QSignalSpy failed(clients[1].data(), &Client::commandFailed);
    // What a tap on it emits.
    QVERIFY(QMetaObject::invokeMethod(manual, "clicked"));
    QVERIFY(QMetaObject::invokeMethod(menu, "activated", Q_ARG(int, 0)));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(field->property("value").toString(), QStringLiteral("Automatic"));
    answer.clear();
    QVERIFY(QMetaObject::invokeMethod(manual, "clicked"));
    QTRY_COMPARE(field->property("value").toString(), QStringLiteral("Manual"));

    // No player.
    players.insert(QStringLiteral("current"), QVariant::fromValue<QObject *>(nullptr));
    QTRY_VERIFY(!field->isVisible());
}

// What a tap on a MouseArea, or letting go of it, emits.
static bool tap(QQuickItem *item, const char *signal = "clicked")
{
    void *event = nullptr;   // of a class that is private to Qt Quick
    return QMetaObject::invokeMethod(item, signal,
                                     QGenericArgument("QQuickMouseEvent*", &event));
}

// An input's page as the player describes it (spec 012), with A/V mode on or off.
static QByteArray inputSettings(bool lowLatency, int latency)
{
    const QByteArray mode = lowLatency ? "ON" : "OFF";
    return "<settings><menuGroup id=\"capture-x\" url=\"/setting\">"
           "<setting name=\"capture-x-name\" class=\"text\" displayName=\"Naam\" value=\"Line\"/>"
           "<setting name=\"capture-x-icon\" class=\"iconlist\" displayName=\"Icoon\""
           " value=\"/images/a.png\"><value name=\"/images/a.png\" icon=\"/images/a.png\"/>"
           "<value name=\"/images/b.png\" icon=\"/images/b.png\"/></setting>"
           "<setting name=\"capture-x-isMqaSource\" class=\"boolean\" displayName=\"MQA\""
           " value=\"OFF\"><dependsOn name=\"capture-x-lowLatency\" value=\"OFF\"/></setting>"
           "<setting name=\"capture-x-lowLatency\" class=\"boolean\" displayName=\"A/V\""
           " explanation=\"Text\" value=\"" + mode + "\"/>"
           "<setting name=\"capture-x-latency\" class=\"range\" displayName=\"Lip\" value=\""
            + QByteArray::number(latency) + "\""
           " hideIfDisabled=\"true\"><value min=\"50\" max=\"150\" step=\"10\" units=\"ms\"/>"
           "<dependsOn name=\"capture-x-lowLatency\" value=\"ON\"/></setting>"
           "</menuGroup></settings>";
}

// The audio page as the player describes it (spec 013), shortened.
static QByteArray audioSettings(const QHash<QByteArray, QByteArray> &values)
{
    const auto setting = [&values](const QByteArray &name, const QByteArray &first,
                                   const QByteArray &attributes, const QByteArray &content) {
        return "<setting name=\"" + name + "\" displayName=\"" + name + " label\" value=\""
                + values.value(name, first) + "\" " + attributes + ">" + content + "</setting>";
    };
    return "<settings><menuGroup id=\"audio\" url=\"/audiomodes\">"
            + setting("subwoofer", "default", "class=\"list\"",
                      "<value name=\"default\" displayName=\"None\"/>"
                      "<value name=\"withsub\" displayName=\"One\"/>")
            + setting("eq-crossover", "80",
                      "class=\"range\" hideIfDisabled=\"true\" url=\"/alsa_setting\"",
                      "<value min=\"40\" max=\"200\" step=\"10\" units=\"Hz\"/>"
                      "<dependsOn name=\"subwoofer\"><value>withsub</value></dependsOn>")
            + setting("replayGainMode", "smart", "class=\"list\"",
                      "<value name=\"none\" displayName=\"Disabled\"/>"
                      "<value name=\"smart\" displayName=\"Smart gain\"/>")
            + setting("channelMode", "default", "class=\"list\"",
                      "<value name=\"default\" displayName=\"Stereo\"/>"
                      "<value name=\"mono\" displayName=\"Mono\"/>")
            + setting("volumeLimits", "-80,0", "class=\"dual-range\"",
                      "<value min=\"-80\" max=\"12\" minRange=\"30\" units=\"dB\"/>")
            + setting("balance", "0", "class=\"range\" url=\"/setting\"",
                      "<value min=\"-7\" max=\"7\"/>")
            + setting("eq-switch", "ON", "class=\"boolean\" url=\"/setting\"", "")
            + setting("eq-bass", "0", "class=\"range\" url=\"/setting\"",
                      "<value min=\"-7\" max=\"7\" units=\"dB\"/>"
                      "<dependsOn name=\"eq-switch\" value=\"ON\"/>")
            + "<setting name=\"reset\" displayName=\"Reset All\" class=\"button\""
              " url=\"/alsa_setting\"/></menuGroup></settings>";
}

// The player's own page as the player describes it (spec 014), shortened.
static QByteArray playerSettings(const QHash<QByteArray, QByteArray> &values)
{
    return "<settings><menuGroup id=\"player\">"
           "<setting name=\"wifi\" displayName=\"WiFi\"><webview url=\"/wificfg\"/></setting>"
           "<setting name=\"nodename\" displayName=\"Room name\" url=\"/Name\" class=\"text\""
           " value=\"" + values.value("nodename", "Den") + "\" pattern=\".{1,255}\""
           " patternError=\"Maximum 255 characters.\"/><menuGroup id=\"capture\"/>"
           "<setting name=\"ledbrightness\" displayName=\"Indicator\" url=\"/setting\""
           " class=\"list\" value=\"" + values.value("ledbrightness", "default") + "\">"
           "<value name=\"default\" displayName=\"Normal\"/>"
           "<value name=\"dim\" displayName=\"Dim\"/></setting>"
           "<setting name=\"lcd-volumedisplay\" displayName=\"Percent\" url=\"/setting\""
           " class=\"boolean\" explanation=\"Text\" value=\""
            + values.value("lcd-volumedisplay", "OFF") + "\"/></menuGroup></settings>";
}

// The library's page as the player describes it (spec 015), shortened.
static QByteArray librarySettings(const QHash<QByteArray, QByteArray> &values)
{
    return "<settings><menuGroup id=\"library\">"
           "<setting name=\"resizeall\" displayName=\"Artwork\" url=\"/setting\" class=\"boolean\""
           " explanation=\"Text\" value=\"" + values.value("resizeall", "ON") + "\"/>"
           "<setting name=\"server\" displayName=\"Server\" url=\"/setting\" class=\"boolean\""
           " explanation=\"Text\" value=\"" + values.value("server", "OFF") + "\"/>"
           "</menuGroup></settings>";
}

// A page opened on a player, with a page stack that keeps what is pushed
// instead of showing it.
class InputPageCase
{
public:
    // Without a model, the player it has is the current one.
    InputPageCase(QQmlEngine *engine, const char *file, QObject *model = nullptr)
        : client(&nam, QStringLiteral("127.0.0.1"), listeningPort(), nullptr), context(engine)
    {
        player.serve(QStringLiteral("/SyncStatus"), "<SyncStatus etag=\"s\" name=\"Den\"/>");
        player.setStatus("<status etag=\"e\"><state>stop</state></status>");
        player.serve(QStringLiteral("/RadioBrowse"), "<radiotime service=\"Capture\"/>");
        player.handle(QStringLiteral("/Settings"), [this](const QUrlQuery &query) {
            if (query.queryItemValue(QStringLiteral("id")) == QLatin1String("audio"))
                return audioPage.isEmpty() ? audioSettings(audio) : audioPage;
            if (query.queryItemValue(QStringLiteral("id")) == QLatin1String("player"))
                return playerPage.isEmpty() ? playerSettings(own) : playerPage;
            if (query.queryItemValue(QStringLiteral("id")) == QLatin1String("library"))
                return libraryPage.isEmpty() ? librarySettings(own) : libraryPage;
            if (query.queryItemValue(QStringLiteral("id")) == QLatin1String("capture-x"))
                return inputSettings(lowLatency, latency);
            return QByteArray("<settings><menuGroup id=\"capture\"><menuGroup id=\"capture-x\""
                              " displayName=\"Line\"/></menuGroup></settings>");
        });
        player.handlePost(QStringLiteral("/setting"), [](const QUrlQuery &, const QByteArray &) {
            return qMakePair(200, QByteArray());
        });
        player.handlePost(QStringLiteral("/Name"), [](const QUrlQuery &, const QByteArray &) {
            return qMakePair(200, QByteArray("<name>x</name>"));
        });
        player.handlePost(QStringLiteral("/audiomodes"), [](const QUrlQuery &, const QByteArray &) {
            return qMakePair(200, QByteArray());
        });
        player.handlePost(QStringLiteral("/alsa_setting"),
                          [](const QUrlQuery &, const QByteArray &body) {
            return qMakePair(body == "reset=1" ? 205 : 200, QByteArray());   // measured
        });
        client.start();
        players.insert(QStringLiteral("current"), QVariant::fromValue<QObject *>(&client));
        QQmlComponent stackComponent(engine);
        stackComponent.setData("import QtQuick 2.0\nQtObject {\n property var top: null\n"
                               " property int pops: 0\n"
                               " function push(url, properties) {\n"
                               "  var component = Qt.createComponent(url)\n"
                               "  top = component.createObject(null, properties || {})\n"
                               "  return top\n }\n function pop() { ++pops }\n"
                               " property Item container: Item {\n"
                               "  property int status: 0\n"
                               " }\n}", QUrl());
        stack.reset(stackComponent.create(&context));
        context.setContextProperty(QStringLiteral("players"), model ? model : &players);
        context.setContextProperty(QStringLiteral("pageStack"), stack.data());
        QQmlComponent component(engine, QUrl::fromLocalFile(
                QStringLiteral(SWELL_SOURCE_DIR "/qml/pages/") + QLatin1String(file)));
        page.reset(component.beginCreate(&context));
        error = component.errorString();
        if (page) {
            page->setProperty("__stack_container", stack->property("container"));
            page->setProperty("player", QVariant::fromValue<QObject *>(&client));
            page->setProperty("inputId", QStringLiteral("x"));
            page->setProperty("inputName", QStringLiteral("Line"));
            component.completeCreate();
        }
    }

    // Whether it is the page on top.
    void show(bool active)
    {
        // PageStatus.Active and Inactive.
        stack->property("container").value<QObject *>()->setProperty("status", active ? 2 : 0);
    }
    void becomeSecondary()
    {
        player.serve(QStringLiteral("/SyncStatus"),
                     "<SyncStatus etag=\"t\" syncStat=\"t\" name=\"Den\">"
                     "<master port=\"11000\">192.0.2.1</master></SyncStatus>");
        player.setStatus("<status etag=\"f\"><state>stop</state><syncStat>t</syncStat></status>");
    }
    // The last page or dialog pushed by this function of the page.
    QObject *push(const char *function)
    {
        QMetaObject::invokeMethod(page.data(), function);
        return stack->property("top").value<QObject *>();
    }
    QList<QByteArray> posts(const char *path = "/setting") const
    {
        QList<QByteArray> bodies;
        for (const FakePlayer::Request &r : player.requests(QLatin1String(path)))
            bodies << r.body;
        return bodies;
    }

    QNetworkAccessManager nam;
    FakePlayer player;
    bool lowLatency = true;
    int latency = 60;
    QHash<QByteArray, QByteArray> audio;   // the values that are not the first ones
    QByteArray audioPage;                  // instead of the page with these
    QHash<QByteArray, QByteArray> own;     // the same two for the player's own page
    QByteArray playerPage;
    QByteArray libraryPage;
    Swell::QmlPlayer client;
    QQmlPropertyMap players;
    QQmlContext context;
    QScopedPointer<QObject> stack;
    QScopedPointer<QObject> page;
    QString error;

private:
    int listeningPort() { return player.listen() ? player.port() : 0; }
};

void TstQmlRuntime::inputPageSets()
{
    InputPageCase c(m_engine, "InputPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.client.refreshSources();
    QTRY_COMPARE(c.client.sourcesState(), Client::SourcesRead);
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());

    QQuickItem *page = qobject_cast<QQuickItem *>(c.page.data());
    QQuickItem *avMode = findItem(page, "text", QStringLiteral("A/V"));
    QQuickItem *mqa = findItem(page, "text", QStringLiteral("MQA"));
    QQuickItem *slider = findItem(page, "stepSize", 10);
    QVERIFY(avMode && mqa && slider);
    QVERIFY(avMode->property("checked").toBool());
    QCOMPARE(avMode->property("description").toString(), QStringLiteral("Text"));
    QVERIFY(avMode->property("enabled").toBool());
    QVERIFY(!mqa->property("enabled").toBool());
    QCOMPARE(slider->property("value").toInt(), 60);
    QCOMPARE(slider->property("valueText").toString(), QStringLiteral("60 ms"));

    // A tap that the player does not carry out (invented): the switch follows the player.
    QSignalSpy failed(&c.client, &Client::commandFailed);
    QVERIFY(tap(avMode));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(c.posts(), QList<QByteArray> { "capture-x-lowLatency=OFF" });
    QVERIFY(avMode->property("checked").toBool());

    // Now it does: MQA can be set, and the delay goes.
    c.lowLatency = false;
    QVERIFY(tap(avMode));
    QTRY_VERIFY(!c.client.sourcesBusy());
    QCOMPARE(failed.size(), 1);
    QCOMPARE(findItem(page, "text", QStringLiteral("A/V")), avMode);   // the same item
    QVERIFY(!avMode->property("checked").toBool());
    QVERIFY(mqa->property("enabled").toBool());
    QVERIFY(!c.page->property("_settings").toMap().value(QStringLiteral("latency")).toMap()
             .value(QStringLiteral("available")).toBool());
    QCOMPARE(slider->property("label").toString(), QString());

    // The name; the dialog refuses what the player changes, or may (spec 012).
    QScopedPointer<QObject> dialog(c.push("_rename"));
    QVERIFY(dialog);
    QQuickItem *field = findItem(qobject_cast<QQuickItem *>(dialog.data()), "placeholderText",
                                 QVariant());
    QVERIFY(field);
    QCOMPARE(field->property("text").toString(), QStringLiteral("Line"));
    QVERIFY(!dialog->property("canAccept").toBool());   // unchanged
    field->setProperty("text", QStringLiteral("  "));
    QVERIFY(!dialog->property("canAccept").toBool());
    QCOMPARE(field->property("description").toString(), QString());
    const QStringList refused { QString::fromUtf8("Café"), QStringLiteral("A & B"),
                                QStringLiteral("A+"), QStringLiteral("100%"), QStringLiteral("a=b"),
                                QStringLiteral("a;b"), QStringLiteral("a\tb"),
                                QString::fromUtf8("“A”"), QString::fromUtf8("🎵") };
    for (const QString &name : refused) {
        field->setProperty("text", name);
        QVERIFY2(!dialog->property("canAccept").toBool(), qPrintable(name));
        QVERIFY2(!field->property("description").toString().isEmpty(), qPrintable(name));
    }
    field->setProperty("text", QStringLiteral(" Tape 2 \"x\" 'y' <z> # "));
    QVERIFY(dialog->property("canAccept").toBool());
    QCOMPARE(field->property("description").toString(), QString());
    // What accepting it emits.
    QVERIFY(QMetaObject::invokeMethod(dialog.data(), "accepted"));
    QTRY_COMPARE(c.posts().size(), 3);
    QCOMPARE(c.posts().last(),
             QByteArray("capture-x-name=Tape%202%20%22x%22%20%27y%27%20%3Cz%3E%20%23"));
    QTRY_VERIFY(!c.client.sourcesBusy());

    // The icon.
    QScopedPointer<QObject> picker(c.push("_pickIcon"));
    QVERIFY(picker);
    QCOMPARE(picker->property("choices").toList().size(), 2);
    QCOMPARE(picker->property("current").toString(), QStringLiteral("/images/a.png"));
    QVERIFY(QMetaObject::invokeMethod(picker.data(), "picked",
                                      Q_ARG(QString, QStringLiteral("/images/b.png"))));
    QTRY_COMPARE(c.posts().size(), 4);
    QCOMPARE(c.posts().last(), QByteArray("capture-x-icon=%2Fimages%2Fb.png"));
}

void TstQmlRuntime::inputPageSlider()
{
    InputPageCase c(m_engine, "InputPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.client.refreshSources();
    QTRY_COMPARE(c.client.sourcesState(), Client::SourcesRead);
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    QQuickItem *slider = findItem(qobject_cast<QQuickItem *>(c.page.data()), "stepSize", 10);
    QVERIFY(slider);
    QCOMPARE(slider->property("value").toInt(), 60);
    // A slider without room for its bar keeps its value.
    qobject_cast<QQuickItem *>(c.page.data())->setSize(QSizeF(540, 960));

    // Let go at the left end; the player does not carry it out (invented).
    QSignalSpy failed(&c.client, &Client::commandFailed);
    QVERIFY(tap(slider, "released"));
    QCOMPARE(slider->property("value").toInt(), 50);
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(c.posts(), QList<QByteArray> { "capture-x-latency=50" });
    QCOMPARE(slider->property("value").toInt(), 60);

    // Now it does; let go there again, it sends nothing.
    c.latency = 50;
    QVERIFY(tap(slider, "released"));
    QTRY_VERIFY(!c.client.sourcesBusy());
    QCOMPARE(slider->property("value").toInt(), 50);
    QCOMPARE(c.posts().size(), 2);
    QVERIFY(tap(slider, "released"));
    QVERIFY(!c.client.sourcesBusy());
    QCOMPARE(failed.size(), 1);
}

void TstQmlRuntime::inputPageSwitch()
{
    InputPageCase c(m_engine, "InputPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.client.refreshSources();
    QTRY_COMPARE(c.client.sourcesState(), Client::SourcesRead);
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    QQuickItem *page = qobject_cast<QQuickItem *>(c.page.data());
    QQuickItem *mode = findItem(page, "text", QStringLiteral("A/V"));
    QQuickItem *mqa = findItem(page, "text", QStringLiteral("MQA"));
    QVERIFY(mode && mqa);
    QCOMPARE(mode->property("checked").toBool(), true);
    QCOMPARE(mqa->property("checked").toBool(), false);

    c.lowLatency = false;
    QVERIFY(tap(mode));
    QTRY_VERIFY(!mode->property("checked").toBool());
    QTRY_VERIFY(!c.client.sourcesBusy());
    c.lowLatency = true;
    QVERIFY(tap(mode));
    QTRY_VERIFY(mode->property("checked").toBool());
    QCOMPARE(c.posts(), (QList<QByteArray> { "capture-x-lowLatency=OFF",
                                             "capture-x-lowLatency=ON" }));
}

void TstQmlRuntime::inputIconPagePicks()
{
    InputPageCase c(m_engine, "InputPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.client.refreshSources();
    QTRY_COMPARE(c.client.sourcesState(), Client::SourcesRead);
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    QScopedPointer<QObject> object(c.push("_pickIcon"));
    QQuickItem *picker = qobject_cast<QQuickItem *>(object.data());
    QVERIFY(picker);
    picker->setSize(QSizeF(540, 960));   // the grid makes its items when it has a size
    QQuickItem *first = nullptr;
    QTRY_VERIFY(first = findItem(picker, "openRemorseBelow", QVariant()));
    QList<QQuickItem *> items;
    for (QQuickItem *item : first->parentItem()->childItems()) {
        if (item->property("openRemorseBelow").isValid())
            items << item;
    }
    QCOMPARE(items.size(), 2);
    std::sort(items.begin(), items.end(),
              [](QQuickItem *a, QQuickItem *b) { return a->x() < b->x(); });

    QVERIFY(tap(items.at(0)));   // the one it has
    QCOMPARE(c.stack->property("pops").toInt(), 1);
    QTest::qWait(100);
    QCOMPARE(c.posts().size(), 0);
    QVERIFY(tap(items.at(1)));
    QCOMPARE(c.stack->property("pops").toInt(), 2);
    QTRY_COMPARE(c.posts(), QList<QByteArray> { "capture-x-icon=%2Fimages%2Fb.png" });
}

void TstQmlRuntime::inputsPageSwitches()
{
    InputPageCase c(m_engine, "InputsPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_COMPARE(c.client.sourcesState(), Client::SourcesRead);
    // Not in the list of inputs, so hidden.
    QQuickItem *line = findItem(qobject_cast<QQuickItem *>(c.page.data()), "text",
                                QStringLiteral("Line"));
    QVERIFY(line);
    QVERIFY(!line->property("checked").toBool());
    const QString settings = QStringLiteral("/Settings");
    const int reads = c.player.requests(settings).size();

    // Left and opened again while the change runs: read once more after it.
    c.player.delay(QStringLiteral("/setting"), 300);
    QVERIFY(tap(line));
    QTRY_COMPARE(c.posts(), QList<QByteArray> { "capture-x-hide=OFF" });
    c.show(false);
    c.show(true);
    QCOMPARE(c.player.requests(settings).size(), reads);
    QTRY_COMPARE(c.player.requests(settings).size(), reads + 1);
    QVERIFY(!c.client.sourcesBusy());
}

void TstQmlRuntime::pagesOfASecondary_data()
{
    QTest::addColumn<QByteArray>("file");
    QTest::newRow("library") << QByteArray("LibraryPage.qml");
    QTest::newRow("inputs") << QByteArray("InputsPage.qml");
    QTest::newRow("an input") << QByteArray("InputPage.qml");
    QTest::newRow("audio") << QByteArray("AudioPage.qml");
    QTest::newRow("the player") << QByteArray("PlayerPage.qml");
}

void TstQmlRuntime::pagesOfASecondary()
{
    QFETCH(QByteArray, file);
    InputPageCase c(m_engine, file.constData());
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTest::qWait(100);
    QCOMPARE(c.stack->property("pops").toInt(), 0);

    // It has nothing to show then, and closes once it is the page on top.
    c.show(false);
    c.becomeSecondary();
    QTRY_COMPARE(c.client.groupRole(), Client::Secondary);
    QCOMPARE(c.stack->property("pops").toInt(), 0);
    const auto reads = [&c]() {
        return c.player.requests(QStringLiteral("/Settings")).size()
                + c.player.requests(QStringLiteral("/cp/Shares")).size();
    };
    QTest::qWait(1200);   // a read that waits for the limit of one a second
    const int before = reads();
    c.show(true);
    QCOMPARE(c.stack->property("pops").toInt(), 1);
    QTest::qWait(1200);
    QCOMPARE(reads(), before);
}

void TstQmlRuntime::settingsPageLeadsToTheOthers()
{
    InputPageCase c(m_engine, "PlayerSettingsPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QQuickItem *page = qobject_cast<QQuickItem *>(c.page.data());
    QVERIFY(c.page->property("_hasSettings").toBool());
    const QHash<QString, const char *> pages { { QStringLiteral("Inputs"), "_hasInputs" },
                                               { QStringLiteral("Music library"), "_hasLibrary" },
                                               { QStringLiteral("Audio"), "_isCurrent" },
                                               { QStringLiteral("Name and display"),
                                                 "_isCurrent" } };
    QList<QQuickItem *> rows;
    for (const QString &text : pages.keys()) {
        QQuickItem *row = findItem(page, "text", text);
        QVERIFY2(row, qPrintable(text));
        QVERIFY(row->isVisible());
        rows << row;
        QVERIFY(tap(row));
        QScopedPointer<QObject> opened(c.stack->property("top").value<QObject *>());
        QVERIFY(opened);
        QVERIFY(opened->property(pages.value(text)).toBool());
    }
    c.becomeSecondary();
    QTRY_VERIFY(!c.page->property("_hasSettings").toBool());
    for (QQuickItem *row : rows)
        QVERIFY(!row->isVisible());
}

void TstQmlRuntime::libraryPageInAGroup()
{
    FakeHousehold house(2);
    Swell::QmlPlayerModel model;
    for (int i = 0; i < house.size(); ++i)
        model.addManual(house.id(i));
    model.setCurrentId(house.id(1));
    InputPageCase c(m_engine, "LibraryPage.qml", &model);
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(model.current()->online());
    c.show(true);

    // Swell goes on with the primary, but only after the page saw a secondary.
    house.group(0, { 1 });
    QTRY_COMPARE(model.currentId(), house.id(0));
    QCOMPARE(c.stack->property("pops").toInt(), 1);
}

void TstQmlRuntime::libraryPageOfflineFromTheStart()
{
    InputPageCase c(m_engine, "LibraryPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QVERIFY(c.page->property("_unreachable").toBool());
    c.show(true);
    QTRY_VERIFY(c.client.online());
    QVERIFY(!c.page->property("_unreachable").toBool());
}

void TstQmlRuntime::inputPageOfAnotherPlayer()
{
    InputPageCase c(m_engine, "InputPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.client.refreshSources();
    QTRY_COMPARE(c.client.sourcesState(), Client::SourcesRead);
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    c.show(false);
    QScopedPointer<QObject> dialog(c.push("_rename"));
    QScopedPointer<QObject> picker(c.push("_pickIcon"));

    // Nothing is sent to the player that is current then, nor to this one.
    c.players.insert(QStringLiteral("current"), QVariant::fromValue<QObject *>(nullptr));
    QVERIFY(!c.page->property("_canChange").toBool());
    QVERIFY(QMetaObject::invokeMethod(dialog.data(), "accepted"));
    QVERIFY(QMetaObject::invokeMethod(picker.data(), "picked",
                                      Q_ARG(QString, QStringLiteral("/images/b.png"))));
    QTest::qWait(200);
    QCOMPARE(c.posts().size(), 0);

    // The page closes once it is shown.
    QCOMPARE(c.stack->property("pops").toInt(), 0);
    c.show(true);
    QCOMPARE(c.stack->property("pops").toInt(), 1);
}

void TstQmlRuntime::audioPageSets()
{
    InputPageCase c(m_engine, "AudioPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    QQuickItem *page = qobject_cast<QQuickItem *>(c.page.data());
    page->setSize(QSizeF(540, 960));
    QSignalSpy failed(&c.client, &Client::commandFailed);

    // Without the tone controls the bass keeps its value, disabled and dimmed.
    QQuickItem *tone = findItem(page, "text", QStringLiteral("eq-switch label"));
    QQuickItem *bass = findItem(page, "label", QStringLiteral("eq-bass label"));
    QQuickItem *balance = findItem(page, "label", QStringLiteral("balance label"));
    QVERIFY(tone && bass && balance);
    QVERIFY(tone->property("checked").toBool());
    QCOMPARE(bass->property("valueText").toString(), QStringLiteral("0 dB"));
    QCOMPARE(balance->property("valueText").toString(), QStringLiteral("0"));
    QCOMPARE(bass->opacity(), 1.0);
    c.audio["eq-switch"] = "OFF";
    QVERIFY(tap(tone));
    QTRY_VERIFY(!c.client.audioBusy());
    QCOMPARE(c.posts(), QList<QByteArray> { "eq-switch=OFF" });
    QVERIFY(!tone->property("checked").toBool());
    QVERIFY(!bass->property("enabled").toBool());
    QVERIFY(bass->opacity() < 1.0);
    QCOMPARE(bass->property("valueText").toString(), QStringLiteral("0 dB"));

    // A slider let go where its handle starts without a press: near the left end.
    c.audio["balance"] = "-6";
    c.player.delay(QStringLiteral("/setting"), 300);
    c.player.handlePost(QStringLiteral("/setting"),
                      [&c](const QUrlQuery &, const QByteArray &body) {
        if (body == "eq-switch=ON")
            c.audio["eq-switch"] = "ON";
        return qMakePair(200, QByteArray());
    });
    QVERIFY(tap(balance, "released"));
    QTest::qWait(100);   // it keeps the value while the change runs
    QVERIFY(c.client.audioBusy());
    QCOMPARE(balance->property("valueText").toString(), QStringLiteral("-6"));

    // Meanwhile the others can be used, and show what is chosen.
    QVERIFY(balance->property("enabled").toBool());
    QVERIFY(tap(tone));
    QVERIFY(tone->property("checked").toBool());
    QCOMPARE(c.posts().last(), QByteArray("balance=-6"));
    QTRY_VERIFY(!c.client.audioBusy());
    QCOMPARE(c.posts().last(), QByteArray("eq-switch=ON"));
    QVERIFY(bass->property("enabled").toBool());
    QCOMPARE(failed.size(), 0);
    c.player.stopDelay(QStringLiteral("/setting"));

    // Not changed by the player (invented): it goes back.
    QVERIFY(tap(bass, "released"));
    QCOMPARE(bass->property("valueText").toString(), QStringLiteral("-6 dB"));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(bass->property("valueText").toString(), QStringLiteral("0 dB"));
    failed.clear();
    QCOMPARE(balance->property("value").toInt(), -6);

    // A choice: refused (invented), then accepted. The items stay.
    QQuickItem *mode = findItem(page, "label", QStringLiteral("channelMode label"));
    QVERIFY(mode);
    QCOMPARE(mode->property("value").toString(), QStringLiteral("Stereo"));
    QQuickItem *menu = qobject_cast<QQuickItem *>(mode->property("menu").value<QObject *>());
    QPointer<QQuickItem> mono = findItem(menu, "choice", QStringLiteral("mono"));
    QVERIFY(mono);
    QVERIFY(QMetaObject::invokeMethod(mono, "clicked"));
    QCOMPARE(mode->property("value").toString(), QStringLiteral("Mono"));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(mode->property("value").toString(), QStringLiteral("Stereo"));
    c.audio["channelMode"] = "mono";
    QVERIFY(QMetaObject::invokeMethod(mono, "clicked"));
    QTRY_COMPARE(mode->property("value").toString(), QStringLiteral("Mono"));
    QTRY_VERIFY(!c.client.audioBusy());
    QTest::qWait(50);   // past a deferred delete
    QVERIFY(mono);
    QCOMPARE(findItem(menu, "choice", QStringLiteral("mono")), mono.data());
    QCOMPARE(failed.size(), 1);

    // The crossover comes with a subwoofer.
    QVERIFY(!findItem(page, "label", QStringLiteral("eq-crossover label")));
    c.audio["subwoofer"] = "withsub";
    c.client.refreshAudio();
    QQuickItem *crossover = nullptr;
    QTRY_VERIFY(crossover = findItem(page, "label", QStringLiteral("eq-crossover label")));
    QCOMPARE(crossover->property("valueText").toString(), QStringLiteral("80 Hz"));
}

void TstQmlRuntime::audioPageLimits()
{
    InputPageCase c(m_engine, "AudioPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    QVERIFY(findItem(qobject_cast<QQuickItem *>(c.page.data()), "text",
                     QStringLiteral("-80 to 0")));
    QScopedPointer<QObject> dialog(c.push("_setLimits"));
    QVERIFY(dialog);
    QQuickItem *item = qobject_cast<QQuickItem *>(dialog.data());
    QQuickItem *lowest = findItem(item, "label", QStringLiteral("Lowest volume"));
    QQuickItem *highest = findItem(item, "label", QStringLiteral("Highest volume"));
    QVERIFY(lowest && highest);
    QVERIFY(!dialog->property("canAccept").toBool());   // unchanged

    // Too close: not accepted, and the other one stays.
    lowest->setProperty("value", -29);
    QVERIFY(!dialog->property("canAccept").toBool());
    QCOMPARE(dialog->property("highest").toInt(), 0);
    lowest->setProperty("value", 5);
    QVERIFY(!dialog->property("canAccept").toBool());
    lowest->setProperty("value", -30);
    QVERIFY(dialog->property("canAccept").toBool());
    highest->setProperty("value", 2);
    QCOMPARE(c.posts("/audiomodes").size(), 0);
    c.audio["volumeLimits"] = "-30,2";
    QVERIFY(QMetaObject::invokeMethod(dialog.data(), "accepted"));
    QTRY_VERIFY(!c.client.audioBusy());
    QCOMPARE(c.posts("/audiomodes"), QList<QByteArray> { "volumeLimits=-30%2C2" });
    QVERIFY(findItem(qobject_cast<QQuickItem *>(c.page.data()), "text",
                     QStringLiteral("-30 to 2")));
}

void TstQmlRuntime::audioPageShowsWhatThereIs()
{
    // Invented: a player with one unknown setting and limits that are none.
    InputPageCase c(m_engine, "AudioPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    c.audioPage = "<settings><menuGroup id=\"audio\" url=\"/setting\">"
                  "<setting name=\"other\" class=\"text\" displayName=\"Other\" value=\"1\"/>"
                  "<setting name=\"volumeLimits\" class=\"dual-range\" value=\"0,-80\">"
                  "<value min=\"-80\" max=\"12\" minRange=\"30\"/></setting>"
                  "</menuGroup></settings>";
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_VERIFY(c.page->property("_read").toBool());
    QVERIFY(c.page->property("_empty").toBool());
    QVERIFY(findItem(qobject_cast<QQuickItem *>(c.page.data()), "text",
                     QStringLiteral("No audio settings")));
}

void TstQmlRuntime::audioPageResets()
{
    InputPageCase c(m_engine, "AudioPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    QQuickItem *page = qobject_cast<QQuickItem *>(c.page.data());
    QQuickItem *reset = findItem(page, "text", QStringLiteral("Reset All"));
    QVERIFY(reset);
    QSignalSpy failed(&c.client, &Client::commandFailed);

    // Nothing else can be changed while it can be cancelled.
    QVERIFY(QMetaObject::invokeMethod(reset, "clicked"));
    QQuickItem *remorse = findItem(page, "text", QStringLiteral("Resetting audio settings"));
    QVERIFY(remorse);
    QVERIFY(remorse->property("active").toBool());
    QVERIFY(!c.page->property("_canChange").toBool());
    QVERIFY(QMetaObject::invokeMethod(remorse, "cancel"));
    QVERIFY(c.page->property("_canChange").toBool());
    QTest::qWait(100);
    QCOMPARE(c.posts("/alsa_setting").size(), 0);

    QVERIFY(QMetaObject::invokeMethod(reset, "clicked"));
    QVERIFY(QMetaObject::invokeMethod(remorse, "trigger"));   // its time is over
    QTRY_COMPARE(c.posts("/alsa_setting"), QList<QByteArray> { "reset=1" });
    QTRY_VERIFY(!c.client.audioBusy());
    QCOMPARE(failed.size(), 0);

    // The player switched while it runs.
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    QVERIFY(QMetaObject::invokeMethod(reset, "clicked"));
    c.players.insert(QStringLiteral("current"), QVariant::fromValue<QObject *>(nullptr));
    QVERIFY(!remorse->property("active").toBool());
    QVERIFY(QMetaObject::invokeMethod(remorse, "trigger"));
    QTest::qWait(100);
    QCOMPARE(c.posts("/alsa_setting").size(), 1);
}

void TstQmlRuntime::choiceThatIsNotListed()
{
    QQmlComponent component(m_engine, QUrl::fromLocalFile(
            QStringLiteral(SWELL_SOURCE_DIR "/qml/pages/SettingComboBox.qml")));
    QScopedPointer<QObject> field(component.create());
    QVERIFY2(field, qPrintable(component.errorString()));
    const auto set = [&field](const char *value, const QStringList &names) {
        QVariantList choices;
        for (const QString &name : names)
            choices.append(QVariantMap { { QStringLiteral("value"), name },
                                         { QStringLiteral("name"), name } });
        field->setProperty("setting", QVariantMap {
                { QStringLiteral("label"), QStringLiteral("Mode") },
                { QStringLiteral("value"), QLatin1String(value) },
                { QStringLiteral("choices"), choices } });
    };
    set("b", { QStringLiteral("a"), QStringLiteral("b") });
    QTRY_COMPARE(field->property("value").toString(), QStringLiteral("b"));

    // Invented: other choices, without the value. Silica looks at them 1 ms
    // later, which can be before the old items are deleted; here it always is,
    // as processEvents() does not delete them and qWait() does.
    set("b", { QStringLiteral("c"), QStringLiteral("d") });
    for (int i = 0; i < 10; ++i) {
        QTest::qSleep(5);
        QCoreApplication::processEvents();
    }
    QCOMPARE(field->property("value").toString(), QString());
    set("d", { QStringLiteral("c"), QStringLiteral("d") });
    QTRY_COMPARE(field->property("value").toString(), QStringLiteral("d"));
}

void TstQmlRuntime::audioPageShowsTheReset()
{
    InputPageCase c(m_engine, "AudioPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    c.audio = { { "channelMode", "mono" }, { "eq-bass", "2" }, { "balance", "-2" },
                { "volumeLimits", "-80,-5" } };
    c.player.handlePost(QStringLiteral("/alsa_setting"),
                      [&c](const QUrlQuery &, const QByteArray &) {
        // As measured: all but the output mode.
        c.audio = { { "channelMode", "mono" }, { "replayGainMode", "none" } };
        return qMakePair(205, QByteArray());
    });
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    QQuickItem *page = qobject_cast<QQuickItem *>(c.page.data());
    QQuickItem *gain = findItem(page, "label", QStringLiteral("replayGainMode label"));
    QQuickItem *mode = findItem(page, "label", QStringLiteral("channelMode label"));
    QQuickItem *bass = findItem(page, "label", QStringLiteral("eq-bass label"));
    QQuickItem *balance = findItem(page, "label", QStringLiteral("balance label"));
    QQuickItem *limits = findItem(page, "text", QStringLiteral("-80 to -5"));
    QVERIFY(gain && mode && bass && balance && limits);
    QTRY_COMPARE(gain->property("value").toString(), QStringLiteral("Smart gain"));
    QCOMPARE(bass->property("valueText").toString(), QStringLiteral("2 dB"));

    // All with the first read, not when the second one is done.
    c.client.pressAudioButton(QStringLiteral("reset"));
    QTRY_COMPARE(limits->property("text").toString(), QStringLiteral("-80 to 0"));
    QVERIFY(c.client.audioBusy());
    QVERIFY(!c.page->property("_canChange").toBool());   // until it is done
    QCOMPARE(gain->property("value").toString(), QStringLiteral("Disabled"));
    QCOMPARE(mode->property("value").toString(), QStringLiteral("Mono"));
    QCOMPARE(bass->property("valueText").toString(), QStringLiteral("0 dB"));
    QCOMPARE(balance->property("valueText").toString(), QStringLiteral("0"));
}

void TstQmlRuntime::aButtonWithAValueIsNotPressed()
{
    // Invented: the measured player sends no value with the reset.
    InputPageCase c(m_engine, "AudioPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    c.audioPage = audioSettings({}).replace("class=\"button\"", "class=\"button\" value=\"0\"");
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
}

void TstQmlRuntime::aPlayerLetGoDuringAChange_data()
{
    QTest::addColumn<bool>("audio");
    QTest::newRow("audio") << true;
    QTest::newRow("the player itself") << false;
}

void TstQmlRuntime::aPlayerLetGoDuringAChange()
{
    QFETCH(bool, audio);
    // The sanitizer is what shows a slot called in a QmlPlayer half gone.
    FakePlayer fake;
    QVERIFY(fake.listen());
    fake.serve(QStringLiteral("/SyncStatus"), "<SyncStatus etag=\"s\" name=\"Den\"/>");
    fake.setStatus("<status etag=\"e\"><state>stop</state></status>");
    fake.serve(QStringLiteral("/Settings"), audio ? audioSettings({}) : playerSettings({}));
    QNetworkAccessManager nam;
    QScopedPointer<Swell::QmlPlayer> player(new Swell::QmlPlayer(
            &nam, QStringLiteral("127.0.0.1"), fake.port(), nullptr));
    player->start();
    QTRY_VERIFY(player->online());
    if (audio) {
        player->refreshAudio();
        QTRY_COMPARE(player->audioState(), Client::SourcesRead);
        player->setAudioSetting(QStringLiteral("eq-bass"), QStringLiteral("3"));
        player->setAudioSetting(QStringLiteral("balance"), QStringLiteral("3"));
        QVERIFY(player->audioBusy());
    } else {
        player->refreshPlayerSettings();
        QTRY_COMPARE(player->playerState(), Client::SourcesRead);
        player->setPlayerSetting(QStringLiteral("ledbrightness"), QStringLiteral("dim"));
        player->switchPlayerSetting(QStringLiteral("lcd-volumedisplay"), true);
        QVERIFY(player->playerBusy());
    }
    player.reset();
    QTest::qWait(50);
    QCOMPARE(fake.requests(QStringLiteral("/setting")).size(), 0);
}

void TstQmlRuntime::audioPageOffline()
{
    InputPageCase c(m_engine, "AudioPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QQuickItem *page = qobject_cast<QQuickItem *>(c.page.data());
    // Before the player is there.
    QVERIFY(!c.client.online());
    QQuickItem *text = findItem(page, "hintText", QVariant());
    QVERIFY(text);
    QVERIFY(text->property("enabled").toBool());
    QCOMPARE(text->property("text").toString(), QStringLiteral("Player not reachable"));

    c.player.failWith(QStringLiteral("/Settings"), 404);   // invented
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_COMPARE(text->property("text").toString(),
                 QStringLiteral("The player could not load this"));
    QTRY_VERIFY(text->property("enabled").toBool());

    // Opened again it is read; without the player the values stay, disabled.
    c.player.stopFailing(QStringLiteral("/Settings"));
    c.show(false);
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    QVERIFY(!text->property("enabled").toBool());
    c.player.close();
    QTRY_VERIFY(!c.client.online());
    QVERIFY(c.page->property("_read").toBool());
    QVERIFY(!c.page->property("_canChange").toBool());
    QVERIFY(!text->property("enabled").toBool());
}

void TstQmlRuntime::audioPageOfAnotherPlayer()
{
    InputPageCase c(m_engine, "AudioPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    c.show(false);
    QScopedPointer<QObject> dialog(c.push("_setLimits"));
    QQuickItem *lowest = findItem(qobject_cast<QQuickItem *>(dialog.data()), "label",
                                  QStringLiteral("Lowest volume"));
    QVERIFY(lowest);
    lowest->setProperty("value", -70);
    c.players.insert(QStringLiteral("current"), QVariant::fromValue<QObject *>(nullptr));
    QVERIFY(QMetaObject::invokeMethod(dialog.data(), "accepted"));
    QTest::qWait(200);
    QCOMPARE(c.posts("/audiomodes").size(), 0);
    c.show(true);
    QCOMPARE(c.stack->property("pops").toInt(), 1);
}

void TstQmlRuntime::audioPageOpenedDuringAChange()
{
    InputPageCase c(m_engine, "AudioPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    c.player.delay(QStringLiteral("/setting"), 300);
    c.audio["eq-bass"] = "3";
    c.client.setAudioSetting(QStringLiteral("eq-bass"), QStringLiteral("3"));
    c.show(false);
    c.show(true);
    const QString settings = QStringLiteral("/Settings");
    const int reads = c.player.requests(settings).size();
    QTRY_VERIFY(!c.client.audioBusy());
    QTRY_COMPARE(c.player.requests(settings).size(), reads + 2);   // the result, and the page
}

void TstQmlRuntime::libraryPageSets()
{
    InputPageCase c(m_engine, "LibraryPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    c.player.serve(QStringLiteral("/cp/Shares"), "<shares/>");
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QQuickItem *page = qobject_cast<QQuickItem *>(c.page.data());
    QTRY_VERIFY(findItem(page, "text", QStringLiteral("Server")));
    QTRY_VERIFY(c.client.sharesRead());
    QQuickItem *server = findItem(page, "text", QStringLiteral("Server"));
    QQuickItem *artwork = findItem(page, "text", QStringLiteral("Artwork"));
    QQuickItem *header = findItem(page, "text", QStringLiteral("Settings"));
    QVERIFY(artwork && header && header->isVisible());
    QCOMPARE(server->property("description").toString(), QStringLiteral("Text"));
    QVERIFY(artwork->property("checked").toBool() && !server->property("checked").toBool());

    // It shows the choice before the player has it, and stays usable.
    QSignalSpy failed(&c.client, &Client::commandFailed);
    c.player.delay(QStringLiteral("/setting"), 100);
    QVERIFY(tap(server));
    QVERIFY(server->property("checked").toBool() && server->property("enabled").toBool());
    c.own = { { "server", "ON" } };
    QTRY_VERIFY(!c.client.libraryBusy());
    QCOMPARE(c.posts(), QList<QByteArray> { "server=ON" });
    QVERIFY(server->property("checked").toBool());
    QCOMPARE(failed.size(), 0);

    // One the player does not carry out (invented): back to what it has.
    QVERIFY(tap(artwork));
    QVERIFY(!artwork->property("checked").toBool());
    QTRY_COMPARE(failed.size(), 1);
    QVERIFY(artwork->property("checked").toBool());

    c.player.close();
    QTRY_VERIFY(!c.client.online());
    QVERIFY(server->property("checked").toBool());   // still shown
    QVERIFY(!server->property("enabled").toBool());
}

void TstQmlRuntime::libraryPageShowsWhatThereIs()
{
    // Invented: a player with neither.
    InputPageCase c(m_engine, "LibraryPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    c.libraryPage = "<settings><menuGroup id=\"library\"/></settings>";
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_COMPARE(c.client.libraryState(), Client::SourcesRead);
    QQuickItem *page = qobject_cast<QQuickItem *>(c.page.data());
    QVERIFY(!findItem(page, "text", QStringLiteral("Settings"))->isVisible());
    QVERIFY(!findItem(page, "text", QStringLiteral("Server")));
}

void TstQmlRuntime::settingsPageRestarts()
{
    InputPageCase c(m_engine, "PlayerSettingsPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    Client::Timing timing;
    timing.restartQuietMs = 500;
    c.client.setTiming(timing);
    c.client.setWebPort(c.player.port());
    c.player.handlePost(QStringLiteral("/reboot"), [](const QUrlQuery &, const QByteArray &) {
        return qMakePair(200, QByteArray());
    });
    QQuickItem *page = qobject_cast<QQuickItem *>(c.page.data());
    QQuickItem *menu = findItem(page, "text", QStringLiteral("Restart player"));
    QVERIFY(menu);
    QQuickItem *pulley = menu->parentItem();
    while (pulley && !pulley->inherits("QQuickFlickable")
           && !pulley->property("quickSelect").isValid())
        pulley = pulley->parentItem();
    QVERIFY(pulley && pulley->property("quickSelect").isValid());
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QVERIFY(pulley->property("visible").toBool());

    QVERIFY(QMetaObject::invokeMethod(menu, "clicked"));
    QScopedPointer<QObject> dialog(c.stack->property("top").value<QObject *>());
    QVERIFY(dialog);
    QVERIFY(dialog->property("canAccept").toBool());
    QVERIFY(QMetaObject::invokeMethod(dialog.data(), "accepted"));
    QVERIFY(!dialog->property("canAccept").toBool());
    QVERIFY(!pulley->property("visible").toBool());
    QTRY_COMPARE(c.client.availability(), Client::Restarting);
    QCOMPARE(c.posts("/reboot"), QList<QByteArray> { "yes=1" });
    QVERIFY(findItem(page, "description", QStringLiteral("Restarting")));
    QTRY_VERIFY(c.client.online());
    QVERIFY(!findItem(page, "description", QStringLiteral("Restarting")));
    QVERIFY(pulley->property("visible").toBool());

    // Not for a secondary, nor from a dialog that was open.
    QVERIFY(dialog->property("canAccept").toBool());
    c.becomeSecondary();
    QTRY_VERIFY(!pulley->property("visible").toBool());
    QVERIFY(!dialog->property("canAccept").toBool());
}

void TstQmlRuntime::playerPageSets()
{
    InputPageCase c(m_engine, "PlayerPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    QQuickItem *page = qobject_cast<QQuickItem *>(c.page.data());
    QQuickItem *percent = findItem(page, "text", QStringLiteral("Percent"));
    QQuickItem *indicator = findItem(page, "label", QStringLiteral("Indicator"));
    QQuickItem *name = findItem(page, "label", QStringLiteral("Room name"));
    QVERIFY(percent && indicator && name);
    QVERIFY(!findItem(page, "text", QStringLiteral("WiFi")));
    QCOMPARE(percent->property("description").toString(), QStringLiteral("Text"));
    QVERIFY(!percent->property("checked").toBool());
    QCOMPARE(indicator->property("value").toString(), QStringLiteral("Normal"));
    QCOMPARE(name->property("value").toString(), QStringLiteral("Den"));

    // Both show the choice before the player has it, and stay usable.
    QSignalSpy failed(&c.client, &Client::commandFailed);
    c.player.delay(QStringLiteral("/setting"), 100);
    QVERIFY(tap(percent));
    QVERIFY(percent->property("checked").toBool());
    QVERIFY(percent->property("enabled").toBool());
    QVERIFY(QMetaObject::invokeMethod(indicator, "picked",
                                      Q_ARG(QString, QStringLiteral("dim"))));
    QCOMPARE(indicator->property("value").toString(), QStringLiteral("Dim"));
    QVERIFY(c.client.playerBusy());
    c.own = { { "lcd-volumedisplay", "ON" }, { "ledbrightness", "dim" } };
    QTRY_VERIFY(!c.client.playerBusy());
    QCOMPARE(c.posts().value(0), QByteArray("lcd-volumedisplay=ON"));
    QVERIFY(percent->property("checked").toBool());
    QCOMPARE(indicator->property("value").toString(), QStringLiteral("Dim"));
    QCOMPARE(failed.size(), 0);

    // One the player does not carry out (invented): back to what it has.
    QVERIFY(tap(percent));
    QVERIFY(!percent->property("checked").toBool());
    QTRY_COMPARE(failed.size(), 1);
    QVERIFY(percent->property("checked").toBool());
}

void TstQmlRuntime::playerPageRenames()
{
    InputPageCase c(m_engine, "PlayerPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    QQuickItem *name = findItem(qobject_cast<QQuickItem *>(c.page.data()), "label",
                                QStringLiteral("Room name"));
    QVERIFY(name);
    QVERIFY(tap(name));
    QScopedPointer<QObject> dialog(c.stack->property("top").value<QObject *>());
    QVERIFY(dialog);
    QQuickItem *field = findItem(qobject_cast<QQuickItem *>(dialog.data()), "placeholderText",
                                 QVariant());
    QVERIFY(field);
    QCOMPARE(field->property("text").toString(), QStringLiteral("Den"));
    QVERIFY(!dialog->property("canAccept").toBool());   // unchanged
    // Empty cannot be accepted either, without the text about 255 characters.
    field->setProperty("text", QStringLiteral("  "));
    QVERIFY(!dialog->property("canAccept").toBool());
    QCOMPARE(field->property("description").toString(), QString());
    // What the player allows is its own pattern, for all of the name.
    field->setProperty("text", QString(256, QLatin1Char('x')));
    QVERIFY(!dialog->property("canAccept").toBool());
    QCOMPARE(field->property("description").toString(), QStringLiteral("Maximum 255 characters."));
    field->setProperty("text", QString(255, QLatin1Char('x')));
    QVERIFY(dialog->property("canAccept").toBool());
    field->setProperty("text", QString::fromUtf8(" Café & 1 "));
    QVERIFY(dialog->property("canAccept").toBool());
    QCOMPARE(field->property("description").toString(), QString());

    c.own = { { "nodename", "Caf\xc3\xa9 &amp; 1" } };
    QVERIFY(QMetaObject::invokeMethod(dialog.data(), "accepted"));
    QCOMPARE(name->property("value").toString(), QString::fromUtf8("Café & 1"));
    QTRY_VERIFY(!c.client.playerBusy());
    QCOMPARE(c.posts("/Name"), QList<QByteArray> { "nodename=Caf%C3%A9%20%26%201" });
    QCOMPARE(name->property("value").toString(), QString::fromUtf8("Café & 1"));

    // The title follows by the status request, as measured.
    QQuickItem *header = findItem(qobject_cast<QQuickItem *>(c.page.data()), "description",
                                  QStringLiteral("Name and display"));
    QVERIFY(header);
    QCOMPARE(header->property("title").toString(), QStringLiteral("Den"));
    c.player.serve(QStringLiteral("/SyncStatus"),
                   "<SyncStatus etag=\"t\" syncStat=\"t\" name=\"Caf\xc3\xa9 &amp; 1\"/>");
    c.player.setStatus("<status etag=\"f\"><state>stop</state><syncStat>t</syncStat></status>");
    QTRY_COMPARE(header->property("title").toString(), QString::fromUtf8("Café & 1"));
}

void TstQmlRuntime::playerPageShowsWhatThereIs()
{
    // Invented: players without some of them.
    InputPageCase c(m_engine, "PlayerPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    c.playerPage = "<settings><menuGroup id=\"player\"><setting name=\"wifi\"/>"
                   "<setting name=\"nodename\" displayName=\"Room name\" url=\"/Name\""
                   " class=\"text\" value=\"Den\"/></menuGroup></settings>";
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_VERIFY(c.page->property("_read").toBool());
    QQuickItem *page = qobject_cast<QQuickItem *>(c.page.data());
    QVERIFY(findItem(page, "label", QStringLiteral("Room name")));
    QVERIFY(!findItem(page, "label", QStringLiteral("Indicator")));
    QVERIFY(!findItem(page, "text", QStringLiteral("Percent")));
    QVERIFY(!c.page->property("_empty").toBool());
    // Without a pattern any name will do.
    QScopedPointer<QObject> dialog(c.push("_rename"));
    QQuickItem *field = findItem(qobject_cast<QQuickItem *>(dialog.data()), "placeholderText",
                                 QVariant());
    QVERIFY(field);
    field->setProperty("text", QString(300, QLatin1Char('x')));
    QVERIFY(dialog->property("canAccept").toBool());
    dialog->setProperty("pattern", QStringLiteral("("));   // nor with one that is none
    QVERIFY(dialog->property("canAccept").toBool());
    dialog->setProperty("pattern", QStringLiteral("y+"));
    QVERIFY(!dialog->property("canAccept").toBool());

    c.playerPage = "<settings><menuGroup id=\"player\"><setting name=\"wifi\"/></menuGroup>"
                   "</settings>";
    c.show(false);
    c.show(true);
    QQuickItem *text = findItem(page, "hintText", QVariant());
    QVERIFY(text);
    QTRY_COMPARE(text->property("text").toString(), QStringLiteral("No player settings"));
    QTRY_VERIFY(text->property("enabled").toBool());
}

void TstQmlRuntime::playerPageOffline()
{
    InputPageCase c(m_engine, "PlayerPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QQuickItem *text = findItem(qobject_cast<QQuickItem *>(c.page.data()), "hintText", QVariant());
    QVERIFY(text);
    QVERIFY(text->property("enabled").toBool());
    QCOMPARE(text->property("text").toString(), QStringLiteral("Player not reachable"));

    c.player.failWith(QStringLiteral("/Settings"), 404);   // invented
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_COMPARE(text->property("text").toString(),
                 QStringLiteral("The player could not load this"));
    QTRY_VERIFY(text->property("enabled").toBool());

    // Opened again it is read; without the player the values stay, disabled.
    c.player.stopFailing(QStringLiteral("/Settings"));
    c.show(false);
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    QVERIFY(!text->property("enabled").toBool());
    QScopedPointer<QObject> dialog(c.push("_rename"));
    c.player.close();
    QTRY_VERIFY(!c.client.online());
    QVERIFY(c.page->property("_read").toBool());
    QVERIFY(!c.page->property("_canChange").toBool());

    // A name accepted by then is refused, and told.
    QSignalSpy failed(&c.client, &Client::commandFailed);
    QQuickItem *field = findItem(qobject_cast<QQuickItem *>(dialog.data()), "placeholderText",
                                 QVariant());
    QVERIFY(field);
    field->setProperty("text", QStringLiteral("Attic"));
    QVERIFY(QMetaObject::invokeMethod(dialog.data(), "accepted"));
    QCOMPARE(failed.size(), 1);
    QCOMPARE(c.posts("/Name").size(), 0);
}

void TstQmlRuntime::playerPageOfAnotherPlayer()
{
    InputPageCase c(m_engine, "PlayerPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    c.show(false);
    QScopedPointer<QObject> dialog(c.push("_rename"));
    QQuickItem *field = findItem(qobject_cast<QQuickItem *>(dialog.data()), "placeholderText",
                                 QVariant());
    QVERIFY(field);
    field->setProperty("text", QStringLiteral("Attic"));
    c.players.insert(QStringLiteral("current"), QVariant::fromValue<QObject *>(nullptr));
    QVERIFY(QMetaObject::invokeMethod(dialog.data(), "accepted"));
    QTest::qWait(200);
    QCOMPARE(c.posts("/Name").size(), 0);
    c.show(true);
    QCOMPARE(c.stack->property("pops").toInt(), 1);
}

void TstQmlRuntime::playerPageOpenedDuringAChange()
{
    InputPageCase c(m_engine, "PlayerPage.qml");
    QVERIFY2(c.page, qPrintable(c.error));
    QTRY_VERIFY(c.client.online());
    c.show(true);
    QTRY_VERIFY(c.page->property("_canChange").toBool());
    c.player.delay(QStringLiteral("/setting"), 300);
    c.own["ledbrightness"] = "dim";
    c.client.setPlayerSetting(QStringLiteral("ledbrightness"), QStringLiteral("dim"));
    c.show(false);
    c.show(true);
    const QString settings = QStringLiteral("/Settings");
    const int reads = c.player.requests(settings).size();
    QTRY_VERIFY(!c.client.playerBusy());
    QTRY_COMPARE(c.player.requests(settings).size(), reads + 2);   // the result, and the page
}

void TstQmlRuntime::renamingAPresetTakesAnyName()
{
    // As PresetsPage opens it, without characters to refuse.
    QQmlComponent component(m_engine, QUrl::fromLocalFile(
            QStringLiteral(SWELL_SOURCE_DIR "/qml/pages/RenamePresetDialog.qml")));
    QScopedPointer<QObject> dialog(component.create());
    QVERIFY2(dialog, qPrintable(component.errorString()));
    QQuickItem *field = findItem(qobject_cast<QQuickItem *>(dialog.data()), "placeholderText",
                                 QVariant());
    QVERIFY(field);
    field->setProperty("text", QString::fromUtf8("Café & Bar"));
    QVERIFY(dialog->property("canAccept").toBool());
    QCOMPARE(field->property("description").toString(), QString());
}

void TstQmlRuntime::miniPlayerOnEveryPage_data()
{
    QTest::addColumn<QString>("way");   // from Home
    QTest::addColumn<QString>("page");
    QTest::addColumn<bool>("shown");
    const auto push = [](const char *file) {
        return QStringLiteral("pageStack.push(Qt.resolvedUrl('pages/%1.qml'), {},"
                              " PageStackAction.Immediate)").arg(QLatin1String(file));
    };
    const QString back = QStringLiteral("pageStack.navigateBack(PageStackAction.Immediate); ");
    const QString forward = QStringLiteral(
            "pageStack.navigateForward(PageStackAction.Immediate); ");
    QTest::newRow("Home") << QString() << "home" << true;
    QTest::newRow("Players") << back << "players" << true;
    QTest::newRow("Now Playing") << forward << "nowPlaying" << false;
    QTest::newRow("Queue") << forward + forward << "queue" << true;
    QTest::newRow("About, from Home") << push("AboutPage") << "about" << true;
    QTest::newRow("About, from Players") << back + push("AboutPage") << "about" << true;
    QTest::newRow("Browse") << push("BrowsePage") << "browse" << true;
    QTest::newRow("Search") << push("SearchPage") << "search" << true;
    QTest::newRow("Presets") << push("PresetsPage") << "presets" << true;
    QTest::newRow("the settings") << push("PlayerSettingsPage") << "PlayerSettingsPage_" << true;
    QTest::newRow("a page on the settings")
            << push("PlayerSettingsPage") + "; " + push("LibraryPage") << "LibraryPage_" << true;
    QTest::newRow("a dialog") << push("AddShareDialog") << "AddShareDialog_" << false;
}

// The app's own window on a player that plays, opened on Home. Not shown, as
// there is no OpenGL here.
class WindowCase
{
public:
    WindowCase()
    {
        QVERIFY(player.listen());
        player.serve(QStringLiteral("/SyncStatus"), "<SyncStatus etag=\"s\" name=\"Den\"/>");
        player.setStatus("<status etag=\"e\"><state>play</state><title1>Song</title1></status>");
        const QString host = QStringLiteral("127.0.0.1:%1").arg(player.port());
        players.addManual(host);
        players.setCurrentId(host);
        view.rootContext()->setContextProperty(QStringLiteral("players"), &players);
        view.rootContext()->setContextProperty(QStringLiteral("appVersion"), QStringLiteral("0"));
        view.setSource(QUrl::fromLocalFile(
                QStringLiteral(SWELL_SOURCE_DIR "/qml/harbour-swell.qml")));
        QVERIFY(view.rootObject());
        QTRY_COMPARE(page(), QStringLiteral("home"));
        QTRY_VERIFY(is("pageStack.nextPage() !== null"));
        QTRY_VERIFY(is("miniPlayer.open"));
    }

    QVariant run(const QString &code)
    {
        QQmlExpression expression(qmlContext(view.rootObject()), view.rootObject(), code);
        const QVariant value = expression.evaluate();
        if (expression.hasError())
            QTest::qFail(qPrintable(expression.error().toString()), __FILE__, __LINE__);
        return value;
    }
    bool is(const char *condition)
    {
        return run(QStringLiteral("(%1) === true").arg(QLatin1String(condition))).toBool();
    }
    // Its type for a page without a name.
    QString page()
    {
        return run(QStringLiteral("pageStack.busy ? 'busy' : pageStack.currentPage.objectName"
                                  " || String(pageStack.currentPage)")).toString();
    }

    FakePlayer player;
    Swell::QmlPlayerModel players;
    QQuickView view;
};

void TstQmlRuntime::miniPlayerOnEveryPage()
{
    QFETCH(QString, way);
    QFETCH(QString, page);
    QFETCH(bool, shown);
    WindowCase c;
    if (QTest::currentTestFailed())
        return;
    c.run(way);
    QTRY_VERIFY(!c.is("pageStack.busy"));
    QVERIFY2(c.page().startsWith(page), qPrintable(c.page()));
    QTRY_COMPARE(c.is("miniPlayer.open"), shown);
    QVERIFY(c.is("players.current.online && players.current.hasContent"));
    if (!shown)
        return;
    c.run(QStringLiteral("miniPlayer.openNowPlaying()"));
    QTRY_COMPARE(c.page(), QStringLiteral("nowPlaying"));
    QTRY_VERIFY(!c.is("miniPlayer.open"));
    // The next visit to Home stays there.
    QVERIFY(c.is("pageStack.previousPage().openNowPlaying === false"));
}

void TstQmlRuntime::miniPlayerWhilePagesMove()
{
    WindowCase c;
    if (QTest::currentTestFailed())
        return;
    // Between other pages it stays, and a tap does nothing.
    c.run(QStringLiteral("pageStack.push(Qt.resolvedUrl('pages/LibraryPage.qml'))"));
    QVERIFY(c.is("pageStack.busy && miniPlayer.open"));
    c.run(QStringLiteral("miniPlayer.openNowPlaying()"));
    QTRY_VERIFY(c.page().startsWith(QLatin1String("LibraryPage_")));
    QVERIFY(c.is("pageStack.previousPage().openNowPlaying === false"));
    c.run(QStringLiteral("pageStack.pop()"));
    QVERIFY(c.is("pageStack.busy && miniPlayer.open"));
    c.run(QStringLiteral("miniPlayer.openNowPlaying()"));
    QTRY_COMPARE(c.page(), QStringLiteral("home"));
    QVERIFY(c.is("miniPlayer.open"));

    // From Home and Players it closes until the page is there.
    c.run(QStringLiteral("pageStack.navigateBack()"));
    QVERIFY(c.is("pageStack.busy && !miniPlayer.open"));
    QTRY_COMPARE(c.page(), QStringLiteral("players"));
    QVERIFY(c.is("miniPlayer.open"));
}

void TstQmlRuntime::miniPlayerNeedsSomethingToPlay()
{
    WindowCase c;
    if (QTest::currentTestFailed())
        return;
    c.player.setStatus("<status etag=\"f\"><state>stop</state></status>");
    QTRY_VERIFY(!c.is("miniPlayer.open"));
    QVERIFY(c.is("players.current.online"));
    c.player.setStatus("<status etag=\"g\"><state>play</state><title1>Song</title1></status>");
    QTRY_VERIFY(c.is("miniPlayer.open"));
}

void TstQmlRuntime::queue()
{
    QCOMPARE(call("queue"), QStringLiteral("true boolean number string boolean number"));
}

void TstQmlRuntime::firmwareValues()
{
    // What HomePage and PlayerSettingsPage read for firmware (spec 006). An
    // earlier test takes the player offline; the values stay as last checked.
    QTRY_COMPARE(call("firmware"), QStringLiteral("true 4.18.20 true 4.18.18 true false number"));
}

void TstQmlRuntime::upgradeStartFromQml()
{
    // UpgradeDialog and the start button (revision 2026-11-25, AC8). Last:
    // the player is updating afterwards. An earlier test took it offline.
    QCOMPARE(call("upgradeCanAccept", QStringLiteral("4.18.20")), QStringLiteral("false"));
    QVERIFY(m_player->listen(m_player->port()));
    m_player->setStatus("<status etag=\"u1\"><state>stop</state><prid>1</prid></status>");
    QTRY_COMPARE_WITH_TIMEOUT(call("upgradeCanAccept", QStringLiteral("4.18.20")), QStringLiteral("true"), 10000);
    QCOMPARE(call("upgradeCanAccept", QStringLiteral("4.18.19")), QStringLiteral("false"));
    QCOMPARE(call("upgradeButton"), QStringLiteral("true true"));
    // A dialog opened for this player cannot accept after a switch.
    call("holdPlayer");
    const QString id = m_players->currentId();
    QVERIFY(m_players->addManual(QStringLiteral("127.0.0.30:1")));
    m_players->setCurrentId(QStringLiteral("127.0.0.30:1"));
    QCOMPARE(call("upgradeCanAccept", QStringLiteral("4.18.20")), QStringLiteral("false"));
    m_players->setCurrentId(id);
    QTRY_COMPARE_WITH_TIMEOUT(call("upgradeCanAccept", QStringLiteral("4.18.20")), QStringLiteral("true"), 10000);
    call("startUpgrade", QStringLiteral("4.18.20"));
    QCOMPARE(call("upgradePhase"), QStringLiteral("checking"));
    QCOMPARE(call("upgradeCanAccept", QStringLiteral("4.18.20")), QStringLiteral("false"));
    QCOMPARE(call("upgradeButton"), QStringLiteral("false false"));
    call("startUpgrade", QStringLiteral("4.18.20"));
    QTRY_COMPARE(call("upgradePhase"), QStringLiteral("starting"));
    QCOMPARE(call("upgradeCanAccept", QStringLiteral("4.18.20")), QStringLiteral("false"));
    QCOMPARE(call("upgradeButton"), QStringLiteral("false false"));
    QTest::qWait(1000);
    int starts = 0;
    for (const FakePlayer::Request &r : m_player->requests(QStringLiteral("/upgrade")))
        starts += r.target == QByteArray("/upgrade?upgrade=this") ? 1 : 0;
    QCOMPARE(starts, 1);
}

void TstQmlRuntime::upgradeEndState()
{
    // Continues the update upgradeStartFromQml started. Once the player runs
    // the new firmware: no start button and no notice, while the check does
    // not answer (a NAD just back, evidence.md; held here, which is
    // invented) and after it says nothing is on offer; a later offer brings
    // them back.
    m_player->serve(QStringLiteral("/SyncStatus"),
                    "<UpgradeStatusStage2 version=\"1.97\" name=\"Den\" model=\"C379\"><total>3</total>"
                    "<step>2</step><percent>1</percent><error>0</error></UpgradeStatusStage2>");
    QTRY_COMPARE_WITH_TIMEOUT(call("upgradePhase"), QStringLiteral("installing"), 10000);
    m_player->silenceIf(QStringLiteral("/upgrade"), [](const QUrlQuery &) { return true; },
                        FakePlayer::Hold);
    m_player->serve(QStringLiteral("/SyncStatus"),
                    "<SyncStatus etag=\"t\" syncStat=\"s\" name=\"Den\" volume=\"20\" version=\"4.18.20\"/>");
    QTRY_COMPARE_WITH_TIMEOUT(call("upgradePhase"), QStringLiteral("done"), 10000);
    QCOMPARE(call("upgradeButton"), QStringLiteral("false false"));
    QCOMPARE(call("upgradeNotice"), QStringLiteral("false false"));
    QCOMPARE(call("upgradeCanAccept", QStringLiteral("4.18.20")), QStringLiteral("false"));

    m_player->stopSilence(QStringLiteral("/upgrade"));
    m_player->serve(QStringLiteral("/upgrade"),
                    "<upgrade inProgress=\"false\" available=\"false\">check</upgrade>");
    Client *client = m_players->client(m_players->currentId());
    const int checks = m_player->requests(QStringLiteral("/upgrade")).size();
    QTRY_VERIFY_WITH_TIMEOUT((client->checkUpgrade(),
                              m_player->requests(QStringLiteral("/upgrade")).size() > checks), 5000);
    QTest::qWait(500);  // for the answer; the state asserted does not change
    QCOMPARE(call("upgradePhase"), QStringLiteral("done"));
    QCOMPARE(call("upgradeButton"), QStringLiteral("false false"));
    QCOMPARE(call("upgradeNotice"), QStringLiteral("false false"));

    m_player->serve(QStringLiteral("/upgrade"),
                    "<upgrade inProgress=\"false\" version=\"4.18.30\" available=\"true\">check</upgrade>");
    QTRY_COMPARE_WITH_TIMEOUT((client->checkUpgrade(), call("upgradeButton")), QStringLiteral("true true"), 5000);
    QCOMPARE(call("upgradePhase"), QStringLiteral("none"));
    QCOMPARE(call("upgradeNotice"), QStringLiteral("true true"));
}

void TstQmlRuntime::groupValues()
{
    // A lone player: what the pages read for a group reaches JavaScript.
    QCOMPARE(call("group"), QStringLiteral("true 0 false -1 false"));
    QTRY_COMPARE(call("playerRow"), QStringLiteral("0 true 0  20 0 false false"));
}

void TstQmlRuntime::shuffleAndRepeat()
{
    // shown (queue is the source), shuffled, repeat on, repeat one
    m_player->setStatus("<status etag=\"r1\"><state>play</state><prid>1</prid>"
                        "<shuffle>1</shuffle><repeat>1</repeat></status>");
    QTRY_COMPARE(call("shuffleRepeat"), QStringLiteral("true true true true"));
    QCOMPARE(call("queueModes"), QStringLiteral("true"));
    m_player->setStatus("<status etag=\"r2\"><state>play</state><prid>1</prid>"
                        "<shuffle>0</shuffle><repeat>0</repeat></status>");
    QTRY_COMPARE(call("shuffleRepeat"), QStringLiteral("true false true false"));
    // An input plays: hidden (API 2.1, streamUrl).
    m_player->setStatus("<status etag=\"r3\"><state>stream</state><prid>1</prid>"
                        "<streamUrl>Capture:x</streamUrl><repeat>2</repeat></status>");
    QTRY_COMPARE(call("shuffleRepeat"), QStringLiteral("false false false false"));
    QCOMPARE(call("queueModes"), QStringLiteral("false"));
    // Stopped without a stream or content: not streaming, but nothing to
    // play (_empty), so no menu either.
    m_player->setStatus("<status etag=\"r4\"><state>stop</state><prid>1</prid></status>");
    QTRY_COMPARE(call("shuffleRepeat"), QStringLiteral("true false false false"));
    QCOMPARE(call("queueModes"), QStringLiteral("false"));
    QCOMPARE(call("seekable"), QStringLiteral("false"));
    m_player->setStatus("<status etag=\"r5\"><state>play</state><prid>1</prid><canSeek>1</canSeek><totlen>183</totlen></status>");
    QTRY_COMPARE(call("seekable"), QStringLiteral("true"));
    m_player->setStatus("<status etag=\"r6\"><state>stop</state><prid>1</prid></status>");
    QTRY_COMPARE(call("seekable"), QStringLiteral("false"));

    // The enum reaches the slot from QML (Player.RepeatQueue is 0, RepeatTrack 1).
    call("setRepeatTo", QStringLiteral("RepeatQueue"));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Repeat")).size(), 1);
    call("setRepeatTo", QStringLiteral("RepeatTrack"));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Repeat")).size(), 2);
    QCOMPARE(m_player->requests(QStringLiteral("/Repeat")).at(0).target, QByteArray("/Repeat?state=0"));
    QCOMPARE(m_player->requests(QStringLiteral("/Repeat")).at(1).target, QByteArray("/Repeat?state=1"));
}

void TstQmlRuntime::aViewReadsTheNextPageByItself()
{
    // A first page that fits: the view (here a Repeater) asks for more
    // through fetchMore when it creates its last item; nothing else asks.
    QTRY_COMPARE(m_probe->property("pagedCount").toInt(), 3);
}

void TstQmlRuntime::reorderViewAndModelMove()
{
    // Qt 5.6 DelegateModel: after items.move(1, 5) the model's own move 1 -> 5
    // leaves the view as it is and keeps the delegate (spec 009, D).
    QCOMPARE(call("compositor"), QStringLiteral("acdefbg acdefbg true"));
}

void TstQmlRuntime::reorderDropAndPutBack()
{
    // lifted, the move requested, the view after the drop, after putBack, ended
    QCOMPARE(call("reorderDropForward"), QStringLiteral("true 1>4 acdebfg abcdefg true"));
    QCOMPARE(call("reorderDropBackward"), QStringLiteral("true 5>2 abfcdeg abcdefg true"));
}

void TstQmlRuntime::reorderCancelAndReload()
{
    QCOMPARE(call("reorderCancel"), QStringLiteral("abdefgc abcdefg true true"));
    QCOMPARE(call("reorderEnd"), QStringLiteral("true false true"));
}

void TstQmlRuntime::rowActions()
{
    // Unknown types (an invented "share") are not offered.
    QCOMPARE(call("rowActions", 0),
             QStringLiteral("2:add-shuffle Shuffle /Add?album=0&shuffle=1|addAll-last Add last /Add?album=0&where=last"));
    QCOMPARE(call("rowActions", 1), QStringLiteral("1:addAll-last Add last /Add?album=1&where=last"));
    // A playlist's delete is offered, its URL as the player gave it (spec 010).
    QCOMPARE(call("rowActions", 2),
             QStringLiteral("2:add-now Play now /Add?playnow=1&service=BluOS&name=A%26B|delete Delete /Delete?name=A%26B&service=BluOS"));
}

void TstQmlRuntime::whatBrowsePageAsks()
{
    Swell::QmlBrowseModel m;
    for (const char *type : { "add-now", "addAll-now", "add-shuffle" })
        QVERIFY2(m.startsPlayback(QLatin1String(type)), type);
    for (const char *type : { "add-next", "add-last", "addAll-next", "addAll-last", "favourite-add",
                              "favourite-delete", "preset", "delete" })
        QVERIFY2(!m.startsPlayback(QLatin1String(type)), type);
    for (const char *type : { "favourite-add", "favourite-delete" })
        QVERIFY2(m.changesFavourites(QLatin1String(type)), type);
    for (const char *type : { "add-now", "add-last", "preset", "favourite", "favourites-add", "delete" })
        QVERIFY2(!m.changesFavourites(QLatin1String(type)), type);
}

void TstQmlRuntime::aStationWithoutAPresetActionOffersItsUrl()
{
    Swell::QmlBrowseModel m;
    m.setClient(m_players->client(m_players->currentId()));
    m.setKey(QStringLiteral("Stations"));
    m.load();
    QTRY_VERIFY(m.ready());
    const QVariantMap preset = m.data(m.index(0), Swell::QmlBrowseModel::PresetRole).toMap();
    QCOMPARE(preset.value(QStringLiteral("url")).toString(), QStringLiteral("Airable%3Aradio%3Ax%2F42"));
    QCOMPARE(preset.value(QStringLiteral("name")).toString(), QStringLiteral("Station 42"));
    QCOMPARE(preset.value(QStringLiteral("image")).toString(), QStringLiteral("http://images.example/42.png"));
    // The player's own action is offered instead.
    QVERIFY(!m.data(m.index(1), Swell::QmlBrowseModel::PresetRole).isValid());
    QCOMPARE(m.roleNames().value(Swell::QmlBrowseModel::PresetRole), QByteArray("preset"));
    // A row not yet loaded (a letter list's placeholder) offers nothing.
    Swell::QmlBrowseModel index;
    index.setClient(m_players->client(m_players->currentId()));
    index.setKey(QStringLiteral("Index"));
    index.load();
    QTRY_VERIFY(index.ready());
    QVERIFY(!index.data(index.index(3), Swell::QmlBrowseModel::PresetRole).isValid());
}

void TstQmlRuntime::parentActionsArePassedOn()
{
    QVERIFY(QMetaObject::invokeMethod(m_probe, "openRow", Q_ARG(QVariant, 0)));
    QCOMPARE(call("shuffleUrl"), QStringLiteral("/Add?album=0&shuffle=1"));
    QVERIFY(QMetaObject::invokeMethod(m_probe, "openRow", Q_ARG(QVariant, 1)));
    QCOMPARE(call("shuffleUrl"), QString());
}

void TstQmlRuntime::favouritesAndUnreadRows()
{
    // The favourites row and a row not read yet both have an empty list of
    // actions, which BrowsePage reads as model.actions.length.
    QTRY_COMPARE(call("rootRow", 0), QStringLiteral("true 0"));
    QCOMPARE(call("unreadActions", 5), QStringLiteral("false 0"));
}

void TstQmlRuntime::letters()
{
    // LetterIndex leaves the "#" section out.
    QCOMPARE(call("letters"), QStringLiteral("A1 B3"));
}

void TstQmlRuntime::moreLinks()
{
    QTRY_COMPARE(call("moreLinks"),
                 QStringLiteral("1:Songs Lib:Songs?artist=X:Songs Lib:Songs?artist=X"));
}

void TstQmlRuntime::presetsFollowThePlayer()
{
    m_player->serve(QStringLiteral("/Presets"),
                    "<presets prid=\"2\"><preset id=\"9\" name=\"Dinner\" url=\"TuneIn:s9\"/></presets>");
    m_player->setStatus("<status etag=\"e2\"><state>stop</state><prid>2</prid></status>");
    QTRY_COMPARE(m_probe->property("presetCount").toInt(), 1);
    QCOMPARE(call("presetTile", 0), QStringLiteral("9|Dinner||"));
}

void TstQmlRuntime::mprisFollowsTheStatus()
{
    // status, canControl, canPlay, canPause, canGoNext, canGoPrevious, hasShuffle, hasLoopStatus
    m_player->setStatus("<status etag=\"m1\"><state>play</state><title1>A</title1></status>");
    QTRY_COMPARE(call("mprisState"), QStringLiteral("1 true true true true true false false"));
    // A stream that offers skip only (API 4.8).
    m_player->setStatus("<status etag=\"m2\"><state>stream</state><streamUrl>Svc:x</streamUrl>"
                        "<actions><action name=\"skip\" url=\"/Action?service=Svc&amp;skip=1\"/></actions></status>");
    QTRY_COMPARE(call("mprisState"), QStringLiteral("1 true true true true false false false"));
    m_player->setStatus("<status etag=\"m3\"><state>stream</state><streamUrl>Radio:x</streamUrl></status>");
    QTRY_COMPARE(call("mprisState"), QStringLiteral("1 true true true false false false false"));
    m_player->setStatus("<status etag=\"m4\"><state>pause</state></status>");
    QTRY_COMPARE(call("mprisState"), QStringLiteral("2 true true true true true false false"));
    m_player->setStatus("<status etag=\"m5\"><state>stop</state><title1>A</title1></status>");
    QTRY_COMPARE(call("mprisState"), QStringLiteral("0 true true true true true false false"));
    // Nothing to play (an emptied queue): nothing to offer, so the system
    // controls hide.
    m_player->setStatus("<status etag=\"m7\"><state>stop</state></status>");
    QTRY_COMPARE(call("mprisState"), QStringLiteral("0 true false false false false false false"));
    QCOMPARE(call("mprisMeta"), QStringLiteral("||||"));
    m_player->setStatus("<status etag=\"m6\"><state>connecting</state></status>");
    QTRY_COMPARE(call("mprisState"), QStringLiteral("0 true true true true true false false"));
}

void TstQmlRuntime::mprisMetadataAndPosition()
{
    m_player->setStatus("<status etag=\"p1\"><state>pause</state><title1>Track A</title1><title2>Nobody</title2>"
                        "<title3>Invented</title3><image>/Artwork?id=1</image><secs>10</secs>"
                        "<totlen>200</totlen></status>");
    QTRY_COMPARE(call("mprisMeta"), QStringLiteral("Track A|Nobody|Invented|%1&followRedirects=1|200000")
                 .arg(image(QStringLiteral("/Artwork?id=1"))));
    QCOMPARE(call("mprisPosition"), QStringLiteral("10000"));
    // No position and no length: 0, not -1000; amber drops a duration of 0.
    m_player->setStatus("<status etag=\"p2\"><state>stop</state><title1>B</title1></status>");
    QTRY_COMPARE(call("mprisMeta"), QStringLiteral("B||||"));
    QCOMPARE(call("mprisPosition"), QStringLiteral("0"));
}

void TstQmlRuntime::mprisRequestsReachThePlayer()
{
    QObject *mpris = m_probe->findChild<QObject *>(QStringLiteral("mpris"));
    QVERIFY(mpris);
    m_player->setStatus("<status etag=\"r1\"><state>play</state></status>");
    QTRY_COMPARE(call("mprisState").left(1), QStringLiteral("1"));
    const int pauses = m_player->requests(QStringLiteral("/Pause")).size();
    const int skips = m_player->requests(QStringLiteral("/Skip")).size();
    const int backs = m_player->requests(QStringLiteral("/Back")).size();
    QVERIFY(QMetaObject::invokeMethod(mpris, "playPauseRequested"));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Pause")).size(), pauses + 1);
    QVERIFY(QMetaObject::invokeMethod(mpris, "nextRequested"));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Skip")).size(), skips + 1);
    QVERIFY(QMetaObject::invokeMethod(mpris, "previousRequested"));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Back")).size(), backs + 1);

    m_player->setStatus("<status etag=\"r2\"><state>pause</state></status>");
    QTRY_COMPARE(call("mprisState").left(1), QStringLiteral("2"));
    const int plays = m_player->requests(QStringLiteral("/Play")).size();
    QVERIFY(QMetaObject::invokeMethod(mpris, "playPauseRequested"));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Play")).size(), plays + 1);
}

void TstQmlRuntime::mprisOffline()
{
    m_player->setStatus("<status etag=\"o1\"><state>play</state><title1>Gone</title1></status>");
    QTRY_COMPARE(call("mprisMeta").left(4), QStringLiteral("Gone"));
    m_player->close();
    QTRY_COMPARE_WITH_TIMEOUT(call("mprisState"), QStringLiteral("0 true false false false false false false"),
                              10000);
    QCOMPARE(call("mprisMeta"), QStringLiteral("||||"));
    QCOMPARE(call("mprisPosition"), QStringLiteral("0"));
}

void TstQmlRuntime::mprisWithoutAPlayer()
{
    // Stopped, nothing to do, nothing shown but the name.
    QCOMPARE(call("mprisNone"), QStringLiteral("0 true false false false false false false:||||"));
}

int main(int argc, char *argv[])
{
    // No display in the build engine.
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "minimal");
    // No session bus: the MPRIS player must never register on a real one.
    qputenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/nonexistent");
    // Nor the settings of an app on this device: they name real players.
    QTemporaryDir config;
    qputenv("XDG_CONFIG_HOME", QFile::encodeName(config.path()));
    QGuiApplication app(argc, argv);
    TstQmlRuntime test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_qmlruntime.moc"
