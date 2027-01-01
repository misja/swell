// SPDX-License-Identifier: MIT
// Control API document tests. The documents are written for this project in
// the shape the API v1.7 describes; names, addresses and ids are invented
// (TEST-NET-1 addresses, locally administered MACs).
#include <QtTest>

#include "xml.h"

using namespace BluOS;

class TstXml : public QObject
{
    Q_OBJECT

private slots:
    void status();
    void statusStreamAndFixedVolume();
    void statusIgnoresUnknownElements();
    void statusMalformed_data();
    void statusMalformed();
    void syncStatusPrimary();
    void syncStatusSecondary();
    void syncStatusWrongRoot();
    void groupVolumeInStatus();
    void groupAddAnswer();
    void volumeAnswer();
    void fixedGroupFields();
    void upgradeCheck();
    void syncStatusDuringUpgrade();
    void statusPrid();
    void statusStreamActions();
    void statusQueuePosition();
    void statusCanSeek();
    void statusShuffleAndRepeat_data();
    void statusShuffleAndRepeat();
    void shuffleAndRepeatReplies();
    void moveReply();
    void playlistWindow();
    void playlistStatusForm();
    void playlistMalformed();
    void browseMenu();
    void browseSections();
    void browseAlbumsWithContextMenu();
    void browseTracks();
    void browseCategoryAndPaging();
    void browseError();
    void browseMalformed();
    void presets();
    void presetsEmptyAndMalformed();
    void captureInputs();
    void captureInputsMalformed();
    void saved();
    void playlists();
    void indexing();
    void shares();
    void sharesMalformed();
    void captureSettings();
    void captureSettingsMalformed();
    void sourceSettings();
    void sourceSettingsMalformed();
    void audioSettings();
    void playerSettings();
    void settingPaths_data();
    void settingPaths();
    void rootElement();
};

void TstXml::indexing()
{
    QCOMPARE(parseStatus("<status etag=\"a\"><indexing>4500</indexing></status>").indexing, 4500);
    QCOMPARE(parseStatus("<status etag=\"a\"><indexing>0</indexing></status>").indexing, 0);
    QCOMPARE(parseStatus("<status etag=\"a\"></status>").indexing, 0);
}

void TstXml::shares()
{
    // The reply's form as measured (spec 011); the names are invented.
    const Shares s = parseShares("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                                 "<shares count=\"2\">\n<share>\n"
                                 "<sharename>\\\\computer\\Rock &amp; Pop</sharename>\n"
                                 "<username></username>\n</share>\n"
                                 "<share>\n<sharename>\\\\computer\\more</sharename>\n"
                                 "<username>someone</username>\n"
                                 "</share>\n\n</shares>");
    QVERIFY(s.ok);
    QCOMPARE(s.items.size(), 2);
    QCOMPARE(s.items.at(0).name, QStringLiteral("\\\\computer\\Rock & Pop"));
    QVERIFY(s.items.at(0).userName.isEmpty());
    QCOMPARE(s.items.at(1).name, QStringLiteral("\\\\computer\\more"));
    QCOMPARE(s.items.at(1).userName, QStringLiteral("someone"));

    const Shares none = parseShares("<shares count=\"0\"></shares>");
    QVERIFY(none.ok);
    QVERIFY(none.items.isEmpty());
}

void TstXml::sharesMalformed()
{
    QVERIFY(!parseShares("").ok);
    QVERIFY(!parseShares("<html></html>").ok);
    QVERIFY(!parseShares("<shares><share><sharename>x</sharename>").ok);
}

void TstXml::captureSettings()
{
    // The reply's form as measured (spec 012), shortened.
    const CaptureSettings s = parseCaptureSettings(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<settings pageId=\"capture\" schemaVersion=\"28\">\n"
        "\t<menuGroup id=\"capture\" displayName=\"Customize sources\" url=\"/setting\">\n"
        "\t\t<setting id=\"bluetoothAutoplay\" name=\"bluetoothAutoplay\" class=\"list\""
        " url=\"/audiomodes\" value=\"1\" explanation=\"One. &#xA;&#xA;Two.\">\n"
        "\t\t\t<value displayName=\"Manual\" name=\"0\"></value>\n"
        "\t\t\t<value displayName=\"Automatic\" name=\"1\"></value>\n\t\t</setting>\n"
        "\t\t<menuGroup id=\"capture-xdynamic-Source1\" displayName=\"Optical 1\""
        " icon=\"/images/capture/ic_opticalinput.png\" url=\"/setting\"></menuGroup>\n"
        "\t\t<setting id=\"other\" value=\"5\"><value name=\"5\"/></setting>\n"
        "\t\t<menuGroup id=\"capture-xdynamic-Source2\" displayName=\"R &amp; B\"></menuGroup>\n"
        "\t</menuGroup>\n</settings>");
    QVERIFY(s.ok);
    QCOMPARE(s.sources.size(), 2);
    QCOMPARE(s.sources.at(0).id, QStringLiteral("xdynamic-Source1"));
    QCOMPARE(s.sources.at(0).name, QStringLiteral("Optical 1"));
    QCOMPARE(s.sources.at(0).image, QStringLiteral("/images/capture/ic_opticalinput.png"));
    QCOMPARE(s.sources.at(1).name, QStringLiteral("R & B"));
    QCOMPARE(s.bluetoothModes.size(), 2);
    QCOMPARE(s.bluetoothModes.at(1).value, QStringLiteral("1"));
    QCOMPARE(s.bluetoothModes.at(1).name, QStringLiteral("Automatic"));
    QCOMPARE(s.bluetoothMode, QStringLiteral("1"));
    QCOMPARE(s.bluetoothExplanation, QStringLiteral("One. \n\nTwo."));

    const CaptureSettings none = parseCaptureSettings("<settings></settings>");
    QVERIFY(none.ok);
    QVERIFY(none.sources.isEmpty() && none.bluetoothModes.isEmpty());
}

void TstXml::captureSettingsMalformed()
{
    QVERIFY(!parseCaptureSettings("").ok);
    QVERIFY(!parseCaptureSettings("<html></html>").ok);
    QVERIFY(!parseCaptureSettings("<settings><menuGroup id=\"capture\"><setting>").ok);
}

void TstXml::sourceSettings()
{
    // The reply's form as measured (spec 012), shortened.
    const QByteArray xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<settings pageId=\"capture-s8\" schemaVersion=\"28\">\n"
        "\t<menuGroup id=\"capture-s8\" displayName=\"R &amp; B\" url=\"/setting\">\n"
        "\t\t<setting id=\"capture-s8-name\" name=\"capture-s8-name\" displayName=\"Name\""
        " class=\"text\" value=\"R &amp; B\"></setting>\n"
        "\t\t<setting name=\"capture-s8-icon\" displayName=\"Icon\" class=\"iconlist\""
        " value=\"/images/tv.png\">\n"
        "\t\t\t<value name=\"/images/cd.png\" displayName=\"CD\" icon=\"/images/cd.png\"></value>\n"
        "\t\t\t<value name=\"/images/tv.png\" icon=\"/images/tv2.png\"></value>\n\t\t</setting>\n"
        "\t\t<setting name=\"capture-s8-isMqaSource\" class=\"boolean\" value=\"OFF\">\n"
        "\t\t\t<dependsOn name=\"capture-s8-lowLatency\" value=\"OFF\"></dependsOn>\n"
        "\t\t</setting>\n"
        "\t\t<setting name=\"capture-s8-lowLatency\" displayName=\"A/V mode\" class=\"boolean\""
        " value=\"ON\" explanation=\"Text\" helpUrl=\"https://example.com/\">\n"
        "\t\t\t<dependsOn name=\"capture-s8-isMqaSource\" value=\"OFF\"></dependsOn>\n"
        "\t\t</setting>\n"
        "\t\t<setting name=\"capture-s8-latency\" class=\"range\" value=\"50\""
        " hideIfDisabled=\"true\">\n"
        "\t\t\t<value min=\"50\" max=\"150\" step=\"10\" units=\"ms\"></value>\n"
        "\t\t\t<dependsOn name=\"capture-s8-lowLatency\" value=\"ON\"></dependsOn>\n"
        "\t\t</setting>\n"
        "\t\t<setting name=\"other\" class=\"text\" value=\"\"></setting>\n"
        "\t</menuGroup>\n</settings>";
    const SettingsPage s = parseSettingsPage(xml, QStringLiteral("capture-s8"),
                                             QStringLiteral("capture-s8-"));
    QVERIFY2(s.ok, qPrintable(s.error));
    QCOMPARE(s.items.size(), 5);
    QCOMPARE(s.items.at(0).key, QStringLiteral("name"));
    QCOMPARE(s.items.at(0).label, QStringLiteral("Name"));
    QCOMPARE(s.items.at(0).type, QStringLiteral("text"));
    QCOMPARE(s.items.at(0).value, QStringLiteral("R & B"));
    QCOMPARE(s.items.at(1).choices.size(), 2);
    QCOMPARE(s.items.at(1).choices.at(0).name, QStringLiteral("CD"));
    QCOMPARE(s.items.at(1).choices.at(1).value, QStringLiteral("/images/tv.png"));
    QCOMPARE(s.items.at(1).choices.at(1).image, QStringLiteral("/images/tv2.png"));
    QVERIFY(!s.items.at(2).available);          // needs the next one off
    QVERIFY(!s.items.at(2).hideUnavailable);
    QVERIFY(s.items.at(3).available);
    QCOMPARE(s.items.at(3).explanation, QStringLiteral("Text"));
    QCOMPARE(s.items.at(3).helpUrl, QStringLiteral("https://example.com/"));
    const Setting latency = s.items.at(4);
    QVERIFY(latency.available && latency.hideUnavailable && latency.ranged);
    QCOMPARE(latency.minimum, 50);
    QCOMPARE(latency.maximum, 150);
    QCOMPARE(latency.step, 10);
    QCOMPARE(latency.unit, QStringLiteral("ms"));
    QVERIFY(latency.choices.isEmpty());
}

void TstXml::sourceSettingsMalformed()
{
    const QString id = QStringLiteral("capture-s8");
    QVERIFY(!parseSettingsPage("", id).ok);
    QVERIFY(!parseSettingsPage("<settings><menuGroup id=\"capture-s8\"><setting>", id).ok);
    // Another page.
    QVERIFY(!parseSettingsPage("<settings><menuGroup id=\"capture-s80\"/></settings>", id).ok);
    // A range that cannot be used.
    for (const char *step : { "0", "-10", "", "0.5" }) {
        const SettingsPage s = parseSettingsPage(
            QByteArray("<settings><menuGroup id=\"capture-s8\">"
                       "<setting name=\"capture-s8-latency\" class=\"range\" value=\"50\">"
                       "<value min=\"50\" max=\"150\" step=\"") + step
                + "\"/></setting></menuGroup></settings>", id, QStringLiteral("capture-s8-"));
        QVERIFY(s.ok);
        QVERIFY2(!s.items.at(0).ranged, step);
    }
}

void TstXml::playerSettings()
{
    // As measured (spec 014); the address is a placeholder.
    const SettingsPage s = parseSettingsPage(
        "<settings pageId=\"player\" schemaVersion=\"28\">\n"
        "\t<menuGroup id=\"player\" displayName=\"Player\">\n"
        "\t\t<setting id=\"wifi\" name=\"wifi\" displayName=\"WiFi\">\n"
        "\t\t\t<webview url=\"http://192.0.2.1:80/wificfg?noheader=1\"></webview>\n"
        "\t\t</setting>\n"
        "\t\t<setting id=\"nodename\" name=\"nodename\" displayName=\"Room name\" url=\"/Name\""
        " class=\"text\" value=\"Den\" pattern=\".{1,255}\""
        " patternError=\"Maximum 255 characters.\" refresh=\"true\"></setting>\n"
        "\t\t<menuGroup id=\"capture\" displayName=\"Customize sources\" url=\"/setting\">"
        "</menuGroup>\n"
        "\t\t<setting id=\"ledbrightness\" name=\"ledbrightness\""
        " displayName=\"Indicator brightness\" url=\"/setting\" class=\"list\""
        " value=\"default\" description=\"Normal\">\n"
        "\t\t\t<value displayName=\"Normal\" name=\"default\"></value>\n"
        "\t\t\t<value displayName=\"Dim\" name=\"dim\"></value>\n"
        "\t\t</setting>\n"
        "\t</menuGroup>\n</settings>", QStringLiteral("player"));
    QVERIFY(s.ok);
    QCOMPARE(s.items.size(), 3);
    QCOMPARE(s.items.at(0).key, QStringLiteral("wifi"));
    QCOMPARE(s.items.at(0).path, QString());   // so it cannot be set
    QCOMPARE(s.items.at(1).key, QStringLiteral("nodename"));
    QCOMPARE(s.items.at(1).path, QStringLiteral("/Name"));
    QCOMPARE(s.items.at(1).pattern, QStringLiteral(".{1,255}"));
    QCOMPARE(s.items.at(1).patternError, QStringLiteral("Maximum 255 characters."));
    QCOMPARE(s.items.at(2).choices.size(), 2);
    QCOMPARE(s.items.at(2).pattern, QString());

    Setting other = s.items.at(1);
    other.pattern = QStringLiteral(".{1,40}");
    QVERIFY(!(other == s.items.at(1)));
    other = s.items.at(1);
    other.patternError = QStringLiteral("Maximum 40 characters.");
    QVERIFY(!(other == s.items.at(1)));
}

void TstXml::audioSettings()
{
    // The reply's form as measured (spec 013), shortened.
    const QByteArray xml =
        "<settings pageId=\"audio\" schemaVersion=\"28\">\n"
        "\t<menuGroup id=\"audio\" displayName=\"Audio\""
        " url=\"http://192.0.2.1:11000/audiomodes\">\n"
        "\t\t<setting id=\"subwoofer\" name=\"subwoofer\" displayName=\"Speakers\""
        " class=\"list\" value=\"default\">\n"
        "\t\t\t<value displayName=\"No Subwoofer\" name=\"default\"></value>\n"
        "\t\t\t<value displayName=\"1 Subwoofer\" name=\"withsub\"></value>\n\t\t</setting>\n"
        "\t\t<setting name=\"eq-crossover\" class=\"range\" value=\"80\" hideIfDisabled=\"true\""
        " url=\"http://192.0.2.1:11000/alsa_setting\">\n"
        "\t\t\t<value min=\"40\" max=\"200\" step=\"10\" units=\"Hz\"></value>\n"
        "\t\t\t<dependsOn name=\"subwoofer\">\n\t\t\t\t<value>withsub</value>\n"
        "\t\t\t\t<value>withsub2</value>\n\t\t\t</dependsOn>\n\t\t</setting>\n"
        "\t\t<setting name=\"replayGainMode\" class=\"list\" value=\"smart\""
        " description=\"Smart gain\"></setting>\n"
        "\t\t<setting name=\"volumeLimits\" class=\"dual-range\" value=\"-80,0\">\n"
        "\t\t\t<value min=\"-80\" max=\"12\" minRange=\"30\" units=\"dB\"></value>\n"
        "\t\t</setting>\n"
        "\t\t<setting name=\"balance\" url=\"/setting\" class=\"range\" value=\"0\">\n"
        "\t\t\t<value min=\"-7\" max=\"7\"></value>\n\t\t</setting>\n"
        "\t</menuGroup>\n</settings>";
    const QString audio = QStringLiteral("audio");
    const SettingsPage s = parseSettingsPage(xml, audio);
    QVERIFY2(s.ok, qPrintable(s.error));
    QCOMPARE(s.items.size(), 5);
    QCOMPARE(s.items.at(0).choices.at(1).name, QStringLiteral("1 Subwoofer"));
    QCOMPARE(s.items.at(0).path, QStringLiteral("/audiomodes"));   // of the group
    const Setting crossover = s.items.at(1);
    QVERIFY(!crossover.available && crossover.hideUnavailable);
    QCOMPARE(crossover.path, QStringLiteral("/alsa_setting"));
    QCOMPARE(crossover.step, 10);
    QCOMPARE(s.items.at(2).description, QStringLiteral("Smart gain"));
    const Setting limits = s.items.at(3);
    QVERIFY(limits.ranged);
    QCOMPARE(limits.value, QStringLiteral("-80,0"));
    QCOMPARE(limits.minimum, -80);
    QCOMPARE(limits.maximum, 12);
    QCOMPARE(limits.minimumDistance, 30);
    const Setting balance = s.items.at(4);
    QVERIFY(balance.ranged);
    QCOMPARE(balance.step, 1);
    QCOMPARE(balance.unit, QString());

    // Either value makes the crossover available.
    for (const char *value : { "withsub", "withsub2" }) {
        QByteArray with = xml;
        with.replace("value=\"default\"", QByteArray("value=\"") + value + '"');
        QVERIFY(parseSettingsPage(with, audio).items.at(1).available);
    }
}

void TstXml::settingPaths_data()
{
    QTest::addColumn<QByteArray>("group");
    QTest::addColumn<QByteArray>("setting");
    QTest::addColumn<QString>("path");
    QTest::newRow("a path") << QByteArray("/a") << QByteArray("/b") << "/b";
    QTest::newRow("an address") << QByteArray("/a")
                                << QByteArray("http://192.0.2.1:11000/b") << "/b";
    // The next ones are invented.
    QTest::newRow("another host") << QByteArray() << QByteArray("//example.com/b") << "/b";
    QTest::newRow("the group's") << QByteArray("/a") << QByteArray() << "/a";
    QTest::newRow("no path") << QByteArray("/a") << QByteArray("http://192.0.2.1") << "/a";
    QTest::newRow("none") << QByteArray() << QByteArray() << QString();
    QTest::newRow("relative") << QByteArray() << QByteArray("b") << QString();
}

void TstXml::settingPaths()
{
    QFETCH(QByteArray, group);
    QFETCH(QByteArray, setting);
    QFETCH(QString, path);
    const SettingsPage s = parseSettingsPage("<settings><menuGroup id=\"p\" url=\"" + group
                                             + "\"><setting name=\"x\" url=\"" + setting
                                             + "\"/></menuGroup></settings>", QStringLiteral("p"));
    QCOMPARE(s.items.size(), 1);
    QCOMPARE(s.items.at(0).path, path);
}

void TstXml::rootElement()
{
    QVERIFY(hasRoot("<addshare><message>Share added</message></addshare>", "addshare"));
    QVERIFY(!hasRoot("<error><message>Addshare failed</message></error>", "addshare"));
    QVERIFY(!hasRoot("<addshare><message>", "addshare"));
    QVERIFY(!hasRoot("", "addshare"));
}

void TstXml::status()
{
    const Status s = parseStatus(
        "<status etag=\"e1\">"
        "<album>Invented Album</album><artist>Nobody</artist><name>Track A</name>"
        "<title1>Track A</title1><title2>Nobody</title2><title3>Invented Album</title3>"
        "<twoline_title1>Track A</twoline_title1><twoline_title2>Nobody - Invented Album</twoline_title2>"
        "<image>/Artwork?service=LocalMusic&amp;album=Invented</image>"
        "<state>play</state><secs>42</secs><totlen>180</totlen>"
        "<volume>23</volume><mute>0</mute><canSeek>1</canSeek><syncStat>s7</syncStat>"
        "</status>");
    QVERIFY2(s.ok, qPrintable(s.error));
    QCOMPARE(s.etag, QStringLiteral("e1"));
    QCOMPARE(s.title1, QStringLiteral("Track A"));
    QCOMPARE(s.title2, QStringLiteral("Nobody"));
    QCOMPARE(s.title3, QStringLiteral("Invented Album"));
    QCOMPARE(s.twolineTitle2, QStringLiteral("Nobody - Invented Album"));
    QCOMPARE(s.image, QStringLiteral("/Artwork?service=LocalMusic&album=Invented"));
    QVERIFY(s.isPlaying());
    QCOMPARE(s.secs, 42);
    QCOMPARE(s.totlen, 180);
    QCOMPARE(s.volume, 23);
    QVERIFY(!s.mute);
    QVERIFY(!s.hasStreamUrl);
    QCOMPARE(s.syncStat, QStringLiteral("s7"));
}

void TstXml::statusStreamAndFixedVolume()
{
    const Status s = parseStatus(
        "<status etag=\"e2\"><state>stream</state><streamUrl>opaque:1</streamUrl>"
        "<volume>-1</volume><mute>1</mute></status>");
    QVERIFY(s.ok);
    QVERIFY(s.isPlaying());
    QVERIFY(s.hasStreamUrl);
    QCOMPARE(s.volume, -1);
    QVERIFY(s.mute);
    QCOMPARE(s.secs, -1);
}

void TstXml::statusIgnoresUnknownElements()
{
    const Status s = parseStatus(
        "<status etag=\"e3\" future=\"x\"><futureThing a=\"1\"><nested>y</nested></futureThing>"
        "<battery level=\"80\" charging=\"1\"/><title1>Still here</title1></status>");
    QVERIFY2(s.ok, qPrintable(s.error));
    QCOMPARE(s.title1, QStringLiteral("Still here"));
}

void TstXml::statusMalformed_data()
{
    QTest::addColumn<QByteArray>("xml");
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("html") << QByteArray("<html><body>Not a player</body></html>");
    QTest::newRow("truncated") << QByteArray("<status etag=\"e4\"><title1>Cut");
    QTest::newRow("mismatched") << QByteArray("<status><title1>x</title2></status>");
    QTest::newRow("garbage") << QByteArray("\x00\x01\x02 not xml", 12);
}

void TstXml::statusMalformed()
{
    QFETCH(QByteArray, xml);
    const Status s = parseStatus(xml);
    QVERIFY(!s.ok);
    QVERIFY(!s.error.isEmpty());
}

void TstXml::syncStatusPrimary()
{
    const SyncStatus s = parseSyncStatus(
        "<SyncStatus icon=\"/images/players/x.png\" volume=\"30\" modelName=\"Test Model\" "
        "name=\"Living Room\" model=\"T1\" brand=\"Testbrand\" etag=\"9\" schemaVersion=\"35\" "
        "initialized=\"true\" group=\"Living Room + 1\" syncStat=\"9\" id=\"192.0.2.10:11000\" "
        "mac=\"02:00:00:00:00:0A\">"
        "<slave port=\"11000\" id=\"192.0.2.11\"/><unknown/></SyncStatus>");
    QVERIFY2(s.ok, qPrintable(s.error));
    QCOMPARE(s.id, QStringLiteral("192.0.2.10:11000"));
    QCOMPARE(s.name, QStringLiteral("Living Room"));
    QCOMPARE(s.modelName, QStringLiteral("Test Model"));
    QCOMPARE(s.volume, 30);
    QCOMPARE(s.syncStat, QStringLiteral("9"));
    QVERIFY(s.initialized);
    QVERIFY(!s.namesPrimary());
    QCOMPARE(s.secondaries, QStringList({ QStringLiteral("192.0.2.11:11000") }));
}

void TstXml::syncStatusSecondary()
{
    const SyncStatus s = parseSyncStatus(
        "<SyncStatus volume=\"12\" mute=\"1\" name=\"Kitchen\" etag=\"4\" syncStat=\"4\" "
        "id=\"192.0.2.11:11000\" initialized=\"false\">"
        "<master port=\"11010\" reconnecting=\"true\">192.0.2.10</master></SyncStatus>");
    QVERIFY2(s.ok, qPrintable(s.error));
    QVERIFY(s.namesPrimary());
    QCOMPARE(s.primaryHost, QStringLiteral("192.0.2.10"));
    QCOMPARE(s.primaryPort, 11010);
    QVERIFY(s.primaryReconnecting);
    QVERIFY(s.mute);
    QCOMPARE(s.volume, 12);
    QVERIFY(!s.initialized);
}

void TstXml::syncStatusWrongRoot()
{
    const SyncStatus s = parseSyncStatus("<status etag=\"1\"/>");
    QVERIFY(!s.ok);
    QVERIFY(s.error.contains(QStringLiteral("status")));
}


void TstXml::statusQueuePosition()
{
    const Status s = parseStatus("<status etag=\"q\"><pid>692</pid><song>3</song></status>");
    QVERIFY(s.ok);
    QCOMPARE(s.pid, QStringLiteral("692"));
    QCOMPARE(s.song, 3);
}

void TstXml::statusCanSeek()
{
    // As the NAD C 379 reported them (#73): a queue track, a radio station.
    const Status track = parseStatus("<status etag=\"e\"><canSeek>1</canSeek><totlen>183</totlen></status>");
    QVERIFY(track.ok);
    QVERIFY(track.canSeek);
    QCOMPARE(track.totlen, 183);
    const Status radio = parseStatus("<status etag=\"e\"><canSeek>0</canSeek><streamUrl>x</streamUrl></status>");
    QVERIFY(!radio.canSeek);
    QCOMPARE(radio.totlen, -1);
    QVERIFY(!parseStatus("<status etag=\"e\"><totlen>183</totlen></status>").canSeek);
}

void TstXml::statusShuffleAndRepeat_data()
{
    QTest::addColumn<QByteArray>("inner");
    QTest::addColumn<bool>("shuffle");
    QTest::addColumn<int>("repeat");
    // As the NAD C 379 reported them (spec 009, evidence.md).
    QTest::newRow("defaults of the NAD") << QByteArray("<shuffle>0</shuffle><repeat>0</repeat>") << false << 0;
    QTest::newRow("shuffled, repeat track") << QByteArray("<shuffle>1</shuffle><repeat>1</repeat>") << true << 1;
    QTest::newRow("repeat off") << QByteArray("<repeat>2</repeat>") << false << 2;
    QTest::newRow("missing: off") << QByteArray() << false << 2;
    QTest::newRow("unknown repeat: off") << QByteArray("<repeat>7</repeat>") << false << 2;
    QTest::newRow("not a number: off") << QByteArray("<shuffle>x</shuffle><repeat>x</repeat>") << false << 2;
}

void TstXml::statusShuffleAndRepeat()
{
    QFETCH(QByteArray, inner);
    QFETCH(bool, shuffle);
    QFETCH(int, repeat);
    const Status s = parseStatus("<status etag=\"e\"><state>play</state>" + inner + "</status>");
    QVERIFY2(s.ok, qPrintable(s.error));
    QCOMPARE(s.shuffle, shuffle);
    QCOMPARE(s.repeat, repeat);
}

void TstXml::shuffleAndRepeatReplies()
{
    // The replies of /Shuffle and /Repeat, as measured: the queue's status form.
    const Playlist shuffled = parsePlaylist(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<playlist length=\"8\" id=\"26\" modified=\"1\" shuffle=\"1\" repeat=\"0\"></playlist>");
    QVERIFY(shuffled.ok);
    QCOMPARE(shuffled.id, QStringLiteral("26"));
    QCOMPARE(shuffled.length, 8);
    const Playlist repeated = parsePlaylist(
        "<playlist length=\"8\" id=\"27\" modified=\"1\" shuffle=\"0\" repeat=\"1\"></playlist>");
    QVERIFY(repeated.ok);
    QCOMPARE(repeated.id, QStringLiteral("27"));
}

void TstXml::moveReply()
{
    // /Move answers <moved>moved</moved>, also when it moved nothing (out of
    // range, measured): not an error, and not a queue.
    const QByteArray moved = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><moved>moved</moved>";
    QVERIFY(parseError(moved).isEmpty());
    QVERIFY(!parsePlaylist(moved).ok);
}

void TstXml::playlistWindow()
{
    const Playlist p = parsePlaylist(
        "<playlist name=\"Mix\" modified=\"0\" length=\"160\" id=\"1054\">"
        "<song service=\"Svc\" songid=\"Svc:1\" id=\"5\"><title>Ebb</title><art>Nobody</art>"
        "<alb>Invented</alb><fn>Svc:1</fn><time>221</time><image>/Artwork?x=1</image><future/></song>"
        "<song id=\"6\"><title>Slack Water</title><art>Nobody</art><alb>Invented</alb><fn>/f/2.flac</fn></song>"
        "<song><title>No position</title></song></playlist>");
    QVERIFY2(p.ok, qPrintable(p.error));
    QCOMPARE(p.length, 160);
    QCOMPARE(p.id, QStringLiteral("1054"));
    QCOMPARE(p.songs.size(), 2);
    QCOMPARE(p.songs.at(0).position, 5);
    QCOMPARE(p.songs.at(0).duration, 221);
    QCOMPARE(p.songs.at(0).image, QStringLiteral("/Artwork?x=1"));
    QCOMPARE(p.songs.at(0).identity(), QStringLiteral("Svc:1|Ebb"));
    QCOMPARE(p.songs.at(1).duration, -1);
    QCOMPARE(p.songs.at(1).identity(), QStringLiteral("/f/2.flac|Slack Water"));
}

void TstXml::playlistStatusForm()
{
    const Playlist p = parsePlaylist("<playlist><length>13</length><id>243</id><name></name><modified>1</modified></playlist>");
    QVERIFY(p.ok);
    QCOMPARE(p.length, 13);
    QCOMPARE(p.id, QStringLiteral("243"));
    QVERIFY(p.songs.isEmpty());
    const Playlist cleared = parsePlaylist("<playlist modified=\"0\" length=\"0\" id=\"1056\"/>");
    QVERIFY(cleared.ok);
    QCOMPARE(cleared.length, 0);
    QCOMPARE(cleared.id, QStringLiteral("1056"));
}

void TstXml::playlistMalformed()
{
    QVERIFY(!parsePlaylist("").ok);
    QVERIFY(!parsePlaylist("<playlist length=\"3\"><song id=\"0\"><title>x").ok);
    QVERIFY(!parsePlaylist("<status/>").ok);
}

void TstXml::browseMenu()
{
    const Browse b = parseBrowse(
        "<browse type=\"menu\">"
        "<item browseKey=\"BluOS:\" text=\"Playlists\" image=\"/images/p.png\" type=\"link\"></item>"
        "<item playURL=\"/Play?url=Capture%3Abluez%3Abluetooth\" text=\"Bluetooth\" type=\"audio\" inputType=\"bluetooth\"></item>"
        "<item browseKey=\"LocalMusic:\" text=\"Library\" type=\"link\"><future/></item>"
        "</browse>");
    QVERIFY2(b.ok, qPrintable(b.error));
    QCOMPARE(b.type, QStringLiteral("menu"));
    QCOMPARE(b.items.size(), 3);
    QCOMPARE(b.items.at(0).browseKey, QStringLiteral("BluOS:"));
    QCOMPARE(b.items.at(1).type, QStringLiteral("audio"));
    QCOMPARE(b.items.at(1).inputType, QStringLiteral("bluetooth"));
    QCOMPARE(b.items.at(1).playUrl, QStringLiteral("/Play?url=Capture%3Abluez%3Abluetooth"));
}

void TstXml::browseSections()
{
    const Browse b = parseBrowse(
        "<browse serviceName=\"Library\" searchKey=\"LocalMusic:Search\" type=\"sections\">"
        "<item browseKey=\"LocalMusic:S:Album/%2Flibrary%2Fv1%2FAlbums%3Fservice=LocalMusic&amp;limit=50&amp;section=%23\" text=\"#\" text2=\"17\" type=\"section\"/>"
        "<item browseKey=\"LocalMusic:S:Album/x&amp;section=A\" text=\"A\" text2=\"65\" type=\"section\"/>"
        "</browse>");
    QVERIFY(b.ok);
    QCOMPARE(b.type, QStringLiteral("sections"));
    QCOMPARE(b.searchKey, QStringLiteral("LocalMusic:Search"));
    QCOMPARE(b.items.at(0).browseKey,
             QStringLiteral("LocalMusic:S:Album/%2Flibrary%2Fv1%2FAlbums%3Fservice=LocalMusic&limit=50&section=%23"));
    QCOMPARE(b.items.at(1).text2, QStringLiteral("65"));
}

void TstXml::browseAlbumsWithContextMenu()
{
    const Browse b = parseBrowse(
        "<browse type=\"albums\"><item browseKey=\"LocalMusic:MG/LocalMusic-Album?album=Low+Tide&amp;artist=Harbour+Lights\""
        " playURL=\"/Add?playnow=1&amp;service=LocalMusic&amp;album=Low+Tide\" text=\"Low Tide\" text2=\"Harbour Lights\""
        " image=\"/Artwork?service=LocalMusic&amp;album=Low+Tide\" type=\"album\"><contextMenu>"
        "<item actionURL=\"/AddFavourite?album=Low+Tide&amp;service=LocalMusic\" text=\"Favourite\" type=\"favourite-add\"/>"
        "<item actionURL=\"/Add?album=Low+Tide&amp;playnow=-1&amp;service=LocalMusic&amp;where=last\" text=\"Add last\" type=\"addAll-last\"/>"
        "<item text=\"No URL\" type=\"add-next\"/>"
        "</contextMenu></item></browse>");
    QVERIFY2(b.ok, qPrintable(b.error));
    QCOMPARE(b.items.size(), 1);
    const BrowseItem &album = b.items.first();
    QCOMPARE(album.text2, QStringLiteral("Harbour Lights"));
    QCOMPARE(album.actions.size(), 2);
    QCOMPARE(album.actions.at(1).type, QStringLiteral("addAll-last"));
    QCOMPARE(album.actions.at(1).actionUrl,
             QStringLiteral("/Add?album=Low+Tide&playnow=-1&service=LocalMusic&where=last"));
}

void TstXml::browseTracks()
{
    const Browse b = parseBrowse(
        "<browse type=\"tracks\" playURL=\"/Add?service=LocalMusic&amp;album=Low+Tide&amp;playnow=1\">"
        "<item playURL=\"/Add?playnow=1&amp;file=%2Fm%2F1.flac\" autoplayURL=\"/Add?listindex=0&amp;playnow=1\""
        " text=\"1. Ebb\" duration=\"221\" type=\"track\"/></browse>");
    QVERIFY(b.ok);
    QCOMPARE(b.playUrl, QStringLiteral("/Add?service=LocalMusic&album=Low+Tide&playnow=1"));
    QCOMPARE(b.items.first().duration, 221);
    QCOMPARE(b.items.first().autoplayUrl, QStringLiteral("/Add?listindex=0&playnow=1"));
}

void TstXml::browseCategoryAndPaging()
{
    const Browse b = parseBrowse(
        "<browse type=\"tracks\" nextKey=\"LocalMusic:S:Song/x&amp;start=50\">"
        "<category text=\"Songs\"><item text=\"Ebb\" type=\"track\"/></category>"
        "<item text=\"Loose\" type=\"track\"/></browse>");
    QVERIFY(b.ok);
    QCOMPARE(b.nextKey, QStringLiteral("LocalMusic:S:Song/x&start=50"));
    QCOMPARE(b.items.size(), 2);
    QCOMPARE(b.items.at(0).category, QStringLiteral("Songs"));
    QCOMPARE(b.items.at(1).category, QString());
}

void TstXml::browseError()
{
    const Browse b = parseBrowse("<error><message>Not signed in</message><detail>x</detail></error>");
    QVERIFY(!b.ok);
    QVERIFY(b.playerError);
    QCOMPARE(b.error, QStringLiteral("Not signed in"));
}

void TstXml::browseMalformed()
{
    QVERIFY(!parseBrowse("").ok);
    QVERIFY(!parseBrowse("<browse><item text=\"x\"").ok);
    QVERIFY(!parseBrowse("<status/>").ok);
    QVERIFY(!parseBrowse("<browse/>").playerError);
}

void TstXml::statusStreamActions()
{
    const Status s = parseStatus(
        "<status etag=\"e6\"><streamUrl>Svc:station</streamUrl><actions>"
        "<action name=\"back\"/>"
        "<action name=\"skip\" url=\"/Action?service=Svc&amp;skip=42\"/>"
        "<action name=\"love\" url=\"/Action?service=Svc&amp;love=42\" text=\"Love\"/>"
        "</actions><title1>After</title1></status>");
    QVERIFY2(s.ok, qPrintable(s.error));
    QVERIFY(s.hasStreamUrl);
    QCOMPARE(s.skipActionUrl, QStringLiteral("/Action?service=Svc&skip=42"));
    QVERIFY(s.backActionUrl.isEmpty());
    QCOMPARE(s.title1, QStringLiteral("After"));
}

void TstXml::statusPrid()
{
    const Status s = parseStatus("<status etag=\"e5\"><prid>4</prid></status>");
    QVERIFY(s.ok);
    QCOMPARE(s.prid, QStringLiteral("4"));
}

void TstXml::presets()
{
    const Presets p = parsePresets(
        "<presets prid=\"3\">"
        "<preset id=\"1\" name=\"CD Player\" url=\"Capture:hw:x,0/1/25/2?id=xdynamic-Source3\" image=\"/images/capture/o.png\"/>"
        "<preset id=\"7\" name=\"North Sea FM\" url=\"Radio:/1/north\" image=\"https://img.example/n.jpg\"/>"
        "<preset id=\"2\" name=\"Morning Mix\" url=\"/Load?service=X&amp;id=1\" image=\"/Artwork?service=X&amp;id=1\"/>"
        "<preset name=\"No id\"/><future/></presets>");
    QVERIFY2(p.ok, qPrintable(p.error));
    QCOMPARE(p.prid, QStringLiteral("3"));
    QCOMPARE(p.items.size(), 3);
    QCOMPARE(p.items.at(0).inputId(), QStringLiteral("xdynamic-Source3"));
    QCOMPARE(p.items.at(1).id, 7);
    QCOMPARE(p.items.at(1).name, QStringLiteral("North Sea FM"));
    QCOMPARE(p.items.at(1).inputId(), QString());
    QCOMPARE(p.items.at(2).id, 2);
    QCOMPARE(p.items.at(2).image, QStringLiteral("/Artwork?service=X&id=1"));
    QCOMPARE(p.items.at(2).inputId(), QString());
}

void TstXml::presetsEmptyAndMalformed()
{
    const Presets empty = parsePresets("<presets prid=\"1\"/>");
    QVERIFY(empty.ok);
    QVERIFY(empty.items.isEmpty());
    QVERIFY(!parsePresets("<presets><preset id=\"1\"").ok);
    QVERIFY(!parsePresets("<status/>").ok);
}

void TstXml::captureInputs()
{
    const Inputs in = parseCaptureInputs(
        "<radiotime service=\"Capture\">"
        "<item playerName=\"Den\" text=\"Bluetooth\" inputType=\"bluetooth\" id=\"input2\""
        " URL=\"Capture%3Abluez%3Abluetooth\" image=\"/images/BluetoothIcon.png\" type=\"audio\"/>"
        "<item playerName=\"Den\" text=\"Optical Input\" inputType=\"spdif\" id=\"input1\""
        " URL=\"Capture%3Ahw%3Aimxspdif%2C0%2F1%2F25%2F2%3Fid%3Dinput1\" image=\"/images/o.png\" type=\"audio\"/>"
        "<item playerName=\"Den\" text=\"Cloud Thing\" id=\"Cloud\" URL=\"Cloud%3Aplay\""
        " serviceType=\"CloudService\" type=\"audio\"/>"
        "<category text=\"Hub\"><remoteitem text=\"Analog\" inputType=\"analog\" URL=\"Hub%3A%2F%2Fx\"/></category>"
        "</radiotime>");
    QVERIFY2(in.ok, qPrintable(in.error));
    QCOMPARE(in.items.size(), 2);
    QCOMPARE(in.items.at(0).text, QStringLiteral("Bluetooth"));
    QCOMPARE(in.items.at(0).inputType, QStringLiteral("bluetooth"));
    QCOMPARE(in.items.at(1).url, QStringLiteral("Capture%3Ahw%3Aimxspdif%2C0%2F1%2F25%2F2%3Fid%3Dinput1"));
}

void TstXml::captureInputsMalformed()
{
    QVERIFY(!parseCaptureInputs("").ok);
    QVERIFY(!parseCaptureInputs("<radiotime><item").ok);
    QVERIFY(!parseCaptureInputs("<presets/>").ok);
    const Inputs none = parseCaptureInputs("<radiotime service=\"Capture\"/>");
    QVERIFY(none.ok);
    QVERIFY(none.items.isEmpty());
}

void TstXml::groupVolumeInStatus()
{
    const Status s = parseStatus("<status etag=\"1\"><state>play</state><groupVolume>42</groupVolume></status>");
    QVERIFY2(s.ok, qPrintable(s.error));
    QCOMPARE(s.groupVolume, 42);
    QCOMPARE(parseStatus("<status etag=\"1\"><state>play</state></status>").groupVolume, -1);
}

void TstXml::groupAddAnswer()
{
    const GroupAdd a = parseGroupAdd("<addSlave><slave port=\"11000\" id=\"192.0.2.11\"/>"
                                     "<slave port=\"11010\" id=\"192.0.2.12\"/></addSlave>");
    QVERIFY2(a.ok, qPrintable(a.error));
    QCOMPARE(a.added, QStringList({ QStringLiteral("192.0.2.11:11000"), QStringLiteral("192.0.2.12:11010") }));
    QVERIFY(parseGroupAdd("<addSlave/>").added.isEmpty());
    QVERIFY(!parseGroupAdd("<error><message>x</message></error>").ok);
}

void TstXml::volumeAnswer()
{
    const VolumeReply v = parseVolume("<volume db=\"-30\" mute=\"1\" etag=\"v2\">15</volume>");
    QVERIFY2(v.ok, qPrintable(v.error));
    QCOMPARE(v.level, 15);
    QVERIFY(v.mute);
    QVERIFY(!parseVolume("<volume>x</volume>").ok);
}

void TstXml::upgradeCheck()
{
    // As azzurro captured it; then as a NAD C 379 answered (2026-11-08).
    UpgradeCheck u = parseUpgradeCheck("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                                       "<upgrade inProgress=\"false\" version=\"4.16.22\" available=\"true\">check</upgrade>");
    QVERIFY2(u.ok, qPrintable(u.error));
    QVERIFY(u.available);
    QVERIFY(!u.inProgress);
    QCOMPARE(u.version, QStringLiteral("4.16.22"));

    u = parseUpgradeCheck("<upgrade inProgress=\"false\" available=\"false\">check</upgrade>");
    QVERIFY2(u.ok, qPrintable(u.error));
    QVERIFY(!u.available);
    QVERIFY(u.version.isEmpty());

    u = parseUpgradeCheck("<upgrade inProgress=\"true\" available=\"false\">check</upgrade>");
    QVERIFY(u.ok && u.inProgress);

    QVERIFY(!parseUpgradeCheck("<html><body>Not found</body></html>").ok);
    QVERIFY(!parseUpgradeCheck("<upgrade available=\"true\">").ok);
    QVERIFY(!parseUpgradeCheck(QByteArray()).ok);
}

void TstXml::syncStatusDuringUpgrade()
{
    SyncStatus s = parseSyncStatus("<UpgradeStatusStage1 name=\"Powernode\" model=\"N330\"/>");
    QVERIFY(!s.ok);
    QCOMPARE(s.upgradeStage, 1);
    s = parseSyncStatus("<UpgradeStatusStage2 name=\"Powernode\" model=\"N330\"/>");
    QVERIFY(!s.ok);
    QCOMPARE(s.upgradeStage, 2);
    s = parseSyncStatus("<html/>");
    QCOMPARE(s.upgradeStage, 0);
    s = parseSyncStatus("<SyncStatus etag=\"1\" name=\"Powernode\" version=\"4.16.22\"/>");
    QVERIFY2(s.ok, qPrintable(s.error));
    QCOMPARE(s.upgradeStage, 0);
    QCOMPARE(s.version, QStringLiteral("4.16.22"));
}

void TstXml::fixedGroupFields()
{
    const SyncStatus s = parseSyncStatus("<SyncStatus etag=\"1\" name=\"Right\" zone=\"Lounge\" "
                                         "zoneSlave=\"true\" id=\"192.0.2.12:11000\"/>");
    QVERIFY2(s.ok, qPrintable(s.error));
    QCOMPARE(s.fixedGroup, QStringLiteral("Lounge"));
    QVERIFY(s.fixedSecondary);
    QVERIFY(!s.fixedPrimary);
}

// /Save as measured on the NAD C 379 (spec 010, 2026-11-28).
void TstXml::saved()
{
    const SaveReply s = parseSaved("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<saved><entries>8</entries></saved>");
    QVERIFY(s.ok);
    QCOMPARE(s.entries, 8);
    // The answer to an empty name (measured).
    const QByteArray noName = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<error>No name</error>";
    QVERIFY(!parseSaved(noName).ok);
    QCOMPARE(parseError(noName), QStringLiteral("error"));
    QVERIFY(!parseSaved("<saved></saved>").ok);
    QVERIFY(!parseSaved("<saved><entries>x</entries></saved>").ok);
}

// /Playlists as measured (spec 010, 2026-11-30): the name as stored, &amp;
// for &, # and é as UTF-8; empty without playlists.
void TstXml::playlists()
{
    const Playlists p = parsePlaylists(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<playlists service=\"BluOS\">"
            "<name image=\"/Artwork?service=LocalMusic&amp;fn=x\">A &amp; B #1 \xc3\xa9</name>"
            "<name image=\"/Artwork?service=LocalMusic&amp;fn=y\">Second</name></playlists>");
    QVERIFY(p.ok);
    QCOMPARE(p.names, QStringList({ QString::fromUtf8("A & B #1 \xc3\xa9"), QStringLiteral("Second") }));
    const Playlists none = parsePlaylists("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<playlists service=\"BluOS\"></playlists>");
    QVERIFY(none.ok);
    QVERIFY(none.names.isEmpty());
    QVERIFY(!parsePlaylists("<error>x</error>").ok);
}

QTEST_GUILESS_MAIN(TstXml)
#include "tst_xml.moc"
