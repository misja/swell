// SPDX-License-Identifier: MIT
// BrowseModel and the client's browse requests against the in-process
// FakePlayer. The /Browse replies are synthetic, shaped like those recorded
// from a player (spec 004, "Facts").
#include <QtTest>
#include <QElapsedTimer>
#include <QNetworkAccessManager>

#include "browsemodel.h"
#include "client.h"
#include "qmlbrowsemodel.h"
#include "fakeplayer.h"

using namespace BluOS;

class TstBrowse : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void keysAndSearchTextAreEncodedOnce();
    void rootKeepsLinksAndOffersFavourites();
    void rootWithoutLibraryFavourites();
    void sectionsHaveTheirLengthAtOnce();
    void theLetterInViewLoadsAndPassedLettersAreNot();
    void pagingContinuesWithinALetter();
    void countMismatchesFollowTheReply();
    void unusableCountsFallBackToLetterRows();
    void plainListGrowsThroughNextKey();
    void lettersPointAtTheirFirstRows();
    void errorReplyIsShown();
    void modelGoneMidRequest();
    void additiveActionsAreNeverMerged();
    void playerPathsAreSentAsGivenOrRefused();
    void severalVisibleLettersAllLoad();
    void lettersFollowInsertedRows();
    void aFailedLetterIsAskedForAgain();
    void aRepeatedNextKeyEndsTheList();
    void aFailedPageIsReadAgainAfterTheBackoff();
    void readingRowsLoadsNothing();
    void presetUrlOfAKey_data();
    void presetUrlOfAKey();
    void aStationWithoutAPresetActionOffersItsUrl();
    void aLetterFailedOfflineIsReadWhenThePlayerIsBack();
    void nothingIsSentAfterLeavingDuringABackoff();
    void aColdJumpReadsOnlyThatLetter();
    void playPathsGoThroughTheGateOrAreRefused();
    void searchEverywhereListsSources();
    void anArtistOpensOnItsAlbums();
    void aLetterListFindsItsFavourites();
    void noFavouritesWhenTheLibraryHasNone();
    void songListsGetNoFavourites();
    void whatBrowsePageAsks();
    void aReportedCountIsBounded();
    void aStationOffersAddPreset();

private:
    void startClient();
    BrowseModel *open(const QString &key, bool root = false, const QString &query = QString());
    Swell::QmlBrowseModel *openQml(const QString &key);
    QString text(BrowseModel *m, int row);
    QStringList browseKeys();

    QNetworkAccessManager *m_nam = nullptr;
    FakePlayer *m_player = nullptr;
    Client *m_client = nullptr;
    bool m_libraryFavourites = true;
};

static QByteArray section(const QByteArray &letter, const QByteArray &count)
{
    return "<item browseKey=\"Lib:S:" + letter + "\" text=\"" + letter + "\" text2=\"" + count
            + "\" type=\"section\"/>";
}

static QByteArray albums(const QString &letter, int from, int to, const QByteArray &next = QByteArray())
{
    QByteArray xml = "<browse type=\"albums\"" + (next.isEmpty() ? QByteArray() : " nextKey=\"" + next + "\"") + ">";
    for (int i = from; i < to; ++i) {
        const QByteArray name = letter.toUtf8() + " album " + QByteArray::number(i);
        xml += "<item browseKey=\"Lib:Album/" + name + "\" text=\"" + name + "\" text2=\"Nobody\" type=\"album\">"
               "<contextMenu><item actionURL=\"/Add?album=" + QByteArray::number(i)
               + "&amp;where=last\" text=\"Add last\" type=\"addAll-last\"/>"
                 "<item actionURL=\"/Delete?x=1\" text=\"Delete\" type=\"delete\"/></contextMenu></item>";
    }
    return xml + "</browse>";
}

void TstBrowse::init()
{
    m_nam = new QNetworkAccessManager(this);
    m_player = new FakePlayer(this);
    QVERIFY(m_player->listen());
    m_libraryFavourites = true;
    m_player->serve(QStringLiteral("/SyncStatus"), "<SyncStatus etag=\"s\" syncStat=\"s\" name=\"Den\" volume=\"20\"/>");
    m_player->setStatus("<status etag=\"e1\"><state>stop</state></status>");
    m_player->serve(QStringLiteral("/Add"), "<addsong length=\"3\"/>");
    m_player->handle(QStringLiteral("/Browse"), [this](const QUrlQuery &q) -> QByteArray {
        const QString key = q.queryItemValue(QStringLiteral("key"), QUrl::FullyDecoded);
        if (q.hasQueryItem(QStringLiteral("q")))
            return "<browse type=\"menu\"><item browseKey=\"Lib:Search/x\" text=\"Library\" type=\"link\"/></browse>";
        if (key.isEmpty())
            return "<browse type=\"menu\">"
                   "<item browseKey=\"BluOS:\" text=\"Playlists\" type=\"link\"/>"
                   "<item playURL=\"/Play?url=Capture%3Abluez%3Abluetooth\" text=\"Bluetooth\" type=\"audio\" inputType=\"bluetooth\"/>"
                   "<item browseKey=\"LocalMusic:\" text=\"Library\" type=\"link\"/>"
                   "<item playURL=\"/Play?url=Spotify%3Aplay\" text=\"Spotify\" type=\"audio\"/>"
                   "<item browseKey=\"Airable:\" text=\"Radio\" type=\"link\"/></browse>";
        if (key == QLatin1String("LocalMusic:"))
            return QByteArray("<browse serviceName=\"Library\" type=\"menu\">"
                              "<item browseKey=\"LocalMusic:bySection:Album\" text=\"Albums\" type=\"link\"/>")
                    + (m_libraryFavourites ? "<item browseKey=\"LocalMusic:MG/LocalMusic-Favourites\" text=\"Favoriten\" type=\"link\"/>" : "")
                    + "</browse>";
        if (key == QLatin1String("Index"))
            return "<browse type=\"sections\">" + section("A", "3") + section("B", "60") + section("C", "2")
                    + section("D", "4") + "</browse>";
        // A station as the NAD sent it (4.18.26, 2026-11-26, spec 008).
        if (key == QLatin1String("Stations"))
            return QByteArray("<browse serviceName=\"Radio Paradise\" type=\"items\"><item contextMenuKey=\"RadioParadise:CM/RadioParadise-Item?URL=RadioParadise%3A%2F2%3A20%2FRockIt%2521&amp;text=RockIt%21\" playURL=\"/Play?url=RadioParadise%3A%2F2%3A20%2FRockIt%2521&amp;title=RockIt%21\" text=\"RockIt!\" type=\"audio\"><contextMenu><item actionURL=\"/SetPreset?image=https%3A%2F%2Fimg.radioparadise.com%2Fchannels%2F0%2F2%2Fcover_512x512%2F0.jpg&amp;name=RockIt%21&amp;service=RadioParadise&amp;url=RadioParadise%3A%2F2%3A20%2FRockIt%2521\" text=\"Add preset\" type=\"preset\"></item></contextMenu></item></browse>");
        if (key == QLatin1String("HugeIndex"))
            return "<browse type=\"sections\">" + section("A", "2000000000") + section("B", "2000000000")
                    + "</browse>";
        if (key == QLatin1String("BadIndex"))
            return "<browse type=\"sections\">" + section("A", "3") + section("B", "many") + "</browse>";
        if (key == QLatin1String("Lib:S:A"))
            return albums(QStringLiteral("A"), 0, 3);
        if (key == QLatin1String("Lib:S:B"))
            return albums(QStringLiteral("B"), 0, 50, "Lib:S:B?start=50");
        if (key == QLatin1String("Lib:S:B?start=50"))
            return albums(QStringLiteral("B"), 50, 60);
        if (key == QLatin1String("Lib:S:C"))
            return albums(QStringLiteral("C"), 0, 3);   // announced 2
        if (key == QLatin1String("Lib:S:D"))
            return albums(QStringLiteral("D"), 0, 1);   // announced 4
        // Station rows as Radio (Airable) lists them (shape measured 2026-11-28,
        // values invented): no preset action, preset_url in the key; and a
        // station whose menu has the player's own preset action (its key with
        // a preset_url is invented, to show that the player's action wins).
        if (key == QLatin1String("AirableStations"))
            return "<browse type=\"items\">"
                   "<item contextMenuKey=\"Airable:CM/Airable-Item?URL=Airable%3Aradio%3Ax%2F42&amp;image=http%3A%2F%2Fimages.example%2F42.png&amp;preset_id=x&amp;preset_url=Airable%3Aradio%3Ax%2F42\""
                   " text=\"Station 42\" image=\"http://images.example/42.png\" type=\"audio\">"
                   "<contextMenu><item actionURL=\"/AddFavourite?service=Airable&amp;url=x\" text=\"Favourite\" type=\"favourite-add\"/></contextMenu></item>"
                   "<item contextMenuKey=\"TuneIn:CM/x?preset_url=TuneIn%3As1\" text=\"Station 1\" type=\"audio\">"
                   "<contextMenu><item actionURL=\"/SetPreset?name=Station%201&amp;url=TuneIn%3As1\" text=\"Add preset\" type=\"preset\"/></contextMenu></item>"
                   "</browse>";
        if (key == QLatin1String("List"))
            return albums(QStringLiteral("L"), 0, 30, "List?start=30");
        if (key == QLatin1String("List?start=30"))
            return albums(QStringLiteral("L"), 30, 45);
        if (key == QLatin1String("Small"))
            return "<browse type=\"sections\">" + section("X", "1") + section("Y", "1") + section("Z", "1") + "</browse>";
        if (key == QLatin1String("Lib:S:X") || key == QLatin1String("Lib:S:Y") || key == QLatin1String("Lib:S:Z"))
            return albums(key.right(1), 0, 1);
        if (key == QLatin1String("Loop"))
            return albums(QStringLiteral("O"), 0, 20, "Loop");
        if (key == QLatin1String("Artist:X"))
            return "<browse serviceName=\"Library\" type=\"menu\">"
                   "<item browseKey=\"Lib:Albums?artist=X\" text=\"Albums\" type=\"link\"/>"
                   "<item browseKey=\"Lib:Songs?artist=X\" text=\"Songs\" type=\"link\"/></browse>";
        if (key == QLatin1String("Lib:Albums?artist=X"))
            return albums(QStringLiteral("X"), 0, 2);
        if (key == QLatin1String("LocalMusic:MG/LocalMusic-Favourites"))
            return "<browse type=\"menu\">"
                   "<item browseKey=\"LocalMusic:Artist/%2Flibrary%2Fv1%2FArtists%3Fcategory=FAVOURITES&amp;service=LocalMusic\" text=\"Artists\" type=\"link\"/>"
                   "<item browseKey=\"LocalMusic:Album/%2Flibrary%2Fv1%2FAlbums%3Fcategory=FAVOURITES&amp;service=LocalMusic\" text=\"Albums\" type=\"link\"/></browse>";
        if (key == QLatin1String("LocalMusic:bySection:Album/%2Flibrary%2Fv1%2FAlbums%3Fservice=LocalMusic"))
            return "<browse type=\"sections\">" + section("A", "3") + "</browse>";
        if (key == QLatin1String("LocalMusic:bySection:Song/%2Flibrary%2Fv1%2FSongs%3Fall=1&service=LocalMusic"))
            return "<browse type=\"sections\">" + section("A", "3") + "</browse>";
        if (key == QLatin1String("Broken"))
            return "<error><message>Service unavailable</message></error>";
        return "<browse type=\"menu\"/>";
    });
}

void TstBrowse::cleanup()
{
    delete m_client;
    m_client = nullptr;
    delete m_player;
    m_player = nullptr;
    delete m_nam;
    m_nam = nullptr;
}

void TstBrowse::startClient()
{
    m_client = new Client(m_nam, QStringLiteral("127.0.0.1"), m_player->port());
    Client::Timing t;
    t.pollTimeoutSecs = 1;
    t.deadlineGraceMs = 2000;
    t.commandTimeoutMs = 3000;
    t.readTimeoutMs = 3000;
    t.minIntervalMs = 200;
    t.backoffInitialMs = 200;
    t.backoffMaxMs = 400;
    m_client->setTiming(t);
    m_client->start();
    QTRY_VERIFY(m_client->online());
}

BrowseModel *TstBrowse::open(const QString &key, bool root, const QString &query)
{
    auto *m = new BrowseModel(this);
    m->setClient(m_client);
    m->setKey(key);
    m->setRoot(root);
    m->setQuery(query);
    m->load();
    return m;
}

Swell::QmlBrowseModel *TstBrowse::openQml(const QString &key)
{
    auto *m = new Swell::QmlBrowseModel(this);
    m->setClient(m_client);
    m->setKey(key);
    m->load();
    return m;
}

QString TstBrowse::text(BrowseModel *m, int row)
{
    return m->data(m->index(row), BrowseModel::TextRole).toString();
}

QStringList TstBrowse::browseKeys()
{
    QStringList keys;
    for (const auto &r : m_player->requests(QStringLiteral("/Browse")))
        keys << r.query.queryItemValue(QStringLiteral("key"), QUrl::FullyDecoded);
    return keys;
}

void TstBrowse::keysAndSearchTextAreEncodedOnce()
{
    startClient();
    const QString key = QString::fromUtf8("Lib:S:x/%2Fa%3Fb=1&c=d+e \xc3\xa9#");
    QScopedPointer<BrowseModel> m(open(key, false, QStringLiteral("C++ & co")));
    QTRY_VERIFY(m->ready());
    const QByteArray target = m_player->requests(QStringLiteral("/Browse")).last().target;
    QCOMPARE(target, QByteArray("/Browse?key=Lib%3AS%3Ax%2F%252Fa%253Fb%3D1%26c%3Dd%2Be%20%C3%A9%23"
                                "&q=C%2B%2B%20%26%20co&withContextMenuItems=1"));
    // The player sees exactly the key it handed out.
    QCOMPARE(browseKeys().last(), key);
}

void TstBrowse::rootKeepsLinksAndOffersFavourites()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QString(), true));
    QTRY_VERIFY(m->ready());
    QTRY_COMPARE(m->rowCount(), 4);
    QCOMPARE(m->data(m->index(0), BrowseModel::FavouritesRole).toBool(), true);
    QCOMPARE(m->data(m->index(0), BrowseModel::BrowseKeyRole).toString(),
             QStringLiteral("LocalMusic:MG/LocalMusic-Favourites"));
    QCOMPARE(m->data(m->index(0), BrowseModel::Text2Role).toString(), QStringLiteral("Library"));
    QCOMPARE(m->data(m->index(0), BrowseModel::DurationRole).toInt(), -1);   // no NaN:NaN
    // Every role has a value, as on any other row (BrowsePage reads actions.length).
    const QVariant actions = m->data(m->index(0), BrowseModel::ActionsRole);
    QCOMPARE(actions.userType(), qMetaTypeId<QList<BrowseAction>>());
    QVERIFY(actions.value<QList<BrowseAction>>().isEmpty());
    for (int role : { BrowseModel::TextRole, BrowseModel::PlayUrlRole, BrowseModel::AutoplayUrlRole,
                      BrowseModel::SectionRole })
        QVERIFY2(m->data(m->index(0), role).isValid(), qPrintable(QString::number(role)));
    QCOMPARE(text(m.data(), 1), QStringLiteral("Playlists"));
    QCOMPARE(text(m.data(), 2), QStringLiteral("Library"));
    QCOMPARE(text(m.data(), 3), QStringLiteral("Radio"));
}

void TstBrowse::rootWithoutLibraryFavourites()
{
    m_libraryFavourites = false;
    startClient();
    QScopedPointer<BrowseModel> m(open(QString(), true));
    QTRY_VERIFY(m->ready());
    QTRY_COMPARE(browseKeys().size(), 2);   // the root, then the Library menu
    QTest::qWait(200);
    QCOMPARE(m->rowCount(), 3);
    QCOMPARE(m->data(m->index(0), BrowseModel::FavouritesRole).toBool(), false);
    // The favourites key itself is never read blind.
    QVERIFY(!browseKeys().contains(QStringLiteral("LocalMusic:MG/LocalMusic-Favourites")));
}

void TstBrowse::sectionsHaveTheirLengthAtOnce()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Index")));
    QTRY_VERIFY(m->ready());
    QVERIFY(m->sectioned());
    QCOMPARE(m->rowCount(), 3 + 60 + 2 + 4);
    QTest::qWait(200);
    QCOMPARE(browseKeys(), QStringList({ QStringLiteral("Index") }));   // nothing read until shown
    // A row's letter is known without reading it (the ListView asks for the
    // sections beside the rows it shows).
    QCOMPARE(m->data(m->index(64), BrowseModel::SectionRole).toString(), QStringLiteral("C"));
    QTest::qWait(100);
    QCOMPARE(browseKeys(), QStringList({ QStringLiteral("Index") }));
    // A row of B is a placeholder with its letter; showing it reads B only.
    QCOMPARE(m->data(m->index(3), BrowseModel::SectionRole).toString(), QStringLiteral("B"));
    QCOMPARE(m->data(m->index(3), BrowseModel::LoadedRole).toBool(), false);
    m->show(3, 3);
    QTRY_COMPARE(text(m.data(), 3), QStringLiteral("B album 0"));
    QCOMPARE(browseKeys(), QStringList({ QStringLiteral("Index"), QStringLiteral("Lib:S:B") }));
}

void TstBrowse::theLetterInViewLoadsAndPassedLettersAreNot()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Index")));
    QTRY_VERIFY(m->ready());
    m_player->delay(QStringLiteral("/Browse"), 300);
    m->show(64, 64);                    // C, in view after a jump
    QTRY_VERIFY(m->loading());
    m->show(0, 0);                      // A passed on the way back…
    m->show(4, 4);                      // …then B: what is shown when C answers
    QTRY_COMPARE(text(m.data(), 4), QStringLiteral("B album 1"));
    QTest::qWait(400);
    QCOMPARE(browseKeys(), QStringList({ QStringLiteral("Index"), QStringLiteral("Lib:S:C"), QStringLiteral("Lib:S:B") }));
    QCOMPARE(m->data(m->index(0), BrowseModel::LoadedRole).toBool(), false);
}

void TstBrowse::pagingContinuesWithinALetter()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Index")));
    QTRY_VERIFY(m->ready());
    m->show(3, 3);
    QTRY_COMPARE(text(m.data(), 3), QStringLiteral("B album 0"));
    QCOMPARE(m->data(m->index(3 + 55), BrowseModel::LoadedRole).toBool(), false);
    m->show(3 + 55, 3 + 55);            // a jump into B: B pages on to that row
    QTRY_COMPARE(text(m.data(), 3 + 55), QStringLiteral("B album 55"));
    QVERIFY(browseKeys().contains(QStringLiteral("Lib:S:B?start=50")));
    QCOMPARE(m->rowCount(), 69);
}

void TstBrowse::countMismatchesFollowTheReply()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Index")));
    QTRY_VERIFY(m->ready());
    QSignalSpy changed(m.data(), &QAbstractItemModel::dataChanged);
    m->show(63, 63);                    // C: announced 2, three arrive
    QTRY_COMPARE(m->rowCount(), 70);
    QCOMPARE(text(m.data(), 65), QStringLiteral("C album 2"));
    // Only the rows that changed: C's two announced rows.
    QCOMPARE(changed.size(), 1);
    QCOMPARE(changed.first().at(0).toModelIndex().row(), 63);
    QCOMPARE(changed.first().at(1).toModelIndex().row(), 64);
    QCOMPARE(m->data(m->index(66), BrowseModel::SectionRole).toString(), QStringLiteral("D"));
    m->show(66, 66);                    // D: announced 4, one arrives
    QTRY_COMPARE(m->rowCount(), 67);
    QCOMPARE(text(m.data(), 66), QStringLiteral("D album 0"));
}

void TstBrowse::unusableCountsFallBackToLetterRows()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("BadIndex")));
    QTRY_VERIFY(m->ready());
    QVERIFY(!m->sectioned());
    QCOMPARE(m->rowCount(), 2);
    QCOMPARE(m->data(m->index(1), BrowseModel::BrowseKeyRole).toString(), QStringLiteral("Lib:S:B"));
}

void TstBrowse::plainListGrowsThroughNextKey()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("List")));
    QTRY_VERIFY(m->ready());
    QCOMPARE(m->rowCount(), 30);
    // The view asks for more when it creates its last delegate.
    QVERIFY(m->canFetchMore(QModelIndex()));
    m_player->delay(QStringLiteral("/Browse"), 300);
    m->fetchMore(QModelIndex());
    QVERIFY(!m->canFetchMore(QModelIndex()));
    m->fetchMore(QModelIndex());        // in flight: sends nothing (no canFetchMore check by the view)
    QTRY_COMPARE(m->rowCount(), 45);
    QCOMPARE(browseKeys().size(), 2);
    QCOMPARE(text(m.data(), 44), QStringLiteral("L album 44"));
    // Every action is passed on, also types the pages do not offer.
    const auto actions = m->data(m->index(0), BrowseModel::ActionsRole).value<QList<BrowseAction>>();
    QCOMPARE(actions.size(), 2);
    QCOMPARE(actions.first().type, QStringLiteral("addAll-last"));
    QCOMPARE(actions.last().type, QStringLiteral("delete"));
}

void TstBrowse::lettersPointAtTheirFirstRows()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Index")));
    QTRY_VERIFY(m->ready());
    const QList<BrowseModel::Letter> letters = m->letters();
    QCOMPARE(letters.size(), 4);
    QCOMPARE(letters.at(2).text, QStringLiteral("C"));
    QCOMPARE(letters.at(2).row, 63);
}

void TstBrowse::errorReplyIsShown()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Broken")));
    QTRY_VERIFY(m->ready());
    QCOMPARE(m->error(), QStringLiteral("Service unavailable"));
    QCOMPARE(m->rowCount(), 0);
}

void TstBrowse::modelGoneMidRequest()
{
    startClient();
    m_player->delay(QStringLiteral("/Browse"), 300);
    BrowseModel *m = open(QStringLiteral("List"));
    QTRY_VERIFY(m->loading());
    delete m;   // the page was popped
    QTest::qWait(500);
    QVERIFY(m_client->online());
}

void TstBrowse::additiveActionsAreNeverMerged()
{
    startClient();
    QSignalSpy done(m_client, &Client::actionDone);
    m_client->runAction(QStringLiteral("/Add?service=LocalMusic&album=A&where=next"), QStringLiteral("addAll-next"));
    m_client->runAction(QStringLiteral("/Add?service=LocalMusic&album=B&where=last"), QStringLiteral("addAll-last"));
    QTRY_COMPARE(done.size(), 2);
    const auto adds = m_player->requests(QStringLiteral("/Add"));
    QCOMPARE(adds.size(), 2);
    QCOMPARE(adds.at(0).target, QByteArray("/Add?service=LocalMusic&album=A&where=next"));
    QCOMPARE(adds.at(1).target, QByteArray("/Add?service=LocalMusic&album=B&where=last"));
    QCOMPARE(done.at(1).at(0).toString(), QStringLiteral("addAll-last"));
}

void TstBrowse::playerPathsAreSentAsGivenOrRefused()
{
    startClient();
    QSignalSpy failed(m_client, &Client::commandFailed);
    const QStringList refused = {
        QStringLiteral("http://elsewhere/Add?x=1"), QStringLiteral("//elsewhere/Add"),
        QStringLiteral("Add?x=1"), QStringLiteral("/Add?album=Low Tide"), QStringLiteral("/Add?x=1#frag"),
        QString::fromUtf8("/Add?artist=\xc3\xa9"),
    };
    for (const QString &path : refused)
        m_client->runAction(path, QStringLiteral("add-last"));
    QCOMPARE(failed.size(), refused.size());
    const QString exact = QStringLiteral("/Add?album=Low+Tide&artist=%C3%A9&file=%2Fm%2F1.flac");
    m_client->runAction(exact, QStringLiteral("add-last"));
    QTRY_COMPARE(m_player->requests(QStringLiteral("/Add")).size(), 1);
    QCOMPARE(m_player->requests(QStringLiteral("/Add")).first().target, exact.toLatin1());
}

void TstBrowse::severalVisibleLettersAllLoad()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Small")));
    QTRY_VERIFY(m->ready());
    QSignalSpy changed(m.data(), &QAbstractItemModel::dataChanged);
    // X, Y and Z are on screen together: all three letters are read, one
    // after the other, without the rows being read again.
    m->show(0, 2);
    QTRY_VERIFY(browseKeys().contains(QStringLiteral("Lib:S:Z")));
    QTRY_VERIFY(!m->loading());
    QVERIFY(browseKeys().contains(QStringLiteral("Lib:S:X")));
    QVERIFY(browseKeys().contains(QStringLiteral("Lib:S:Z")));
    QCOMPARE(text(m.data(), 1), QStringLiteral("Y album 0"));
    // Each reply changes its own rows; nothing re-reads all rows.
    for (const QList<QVariant> &args : changed)
        QCOMPARE(args.at(0).toModelIndex().row(), args.at(1).toModelIndex().row());
}

void TstBrowse::lettersFollowInsertedRows()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Index")));
    QTRY_VERIFY(m->ready());
    QSignalSpy changed(m.data(), &BrowseModel::lettersChanged);
    m->show(63, 63);   // C: announced 2, three arrive
    QTRY_COMPARE(m->rowCount(), 70);
    QVERIFY(changed.size() >= 1);
    QCOMPARE(m->letters().at(3).row, 66);
}

void TstBrowse::aFailedLetterIsAskedForAgain()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Small")));
    QTRY_VERIFY(m->ready());
    m_player->failWith(QStringLiteral("/Browse"), 503);
    m->show(0, 0);
    QTRY_VERIFY(!m->loading());
    QCOMPARE(m->data(m->index(0), BrowseModel::LoadedRole).toBool(), false);
    m_player->stopFailing(QStringLiteral("/Browse"));
    QElapsedTimer waited;
    waited.start();
    // Nothing touches the row: the model reads the letter again after the
    // backoff (3 s), as it is still on screen.
    QTRY_COMPARE_WITH_TIMEOUT(text(m.data(), 0), QStringLiteral("X album 0"), 8000);
    QVERIFY2(waited.elapsed() >= 2500, qPrintable(QString::number(waited.elapsed())));
}

void TstBrowse::aRepeatedNextKeyEndsTheList()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Loop")));
    QTRY_VERIFY(m->ready());
    QCOMPARE(m->rowCount(), 20);
    m->fetchMore(QModelIndex());
    QTRY_VERIFY(browseKeys().size() >= 2);
    QTRY_VERIFY(!m->loading());
    QVERIFY(!m->canFetchMore(QModelIndex()));
    m->fetchMore(QModelIndex());
    QTest::qWait(300);
    QCOMPARE(browseKeys().size(), 2);   // the repeat was not followed again
}

void TstBrowse::aFailedPageIsReadAgainAfterTheBackoff()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("List")));
    QTRY_VERIFY(m->ready());
    m_player->failWith(QStringLiteral("/Browse"), 503);
    m->fetchMore(QModelIndex());
    QTRY_VERIFY(!m->loading());
    QCOMPARE(m->rowCount(), 30);
    QVERIFY(!m->canFetchMore(QModelIndex()));   // backing off
    m_player->stopFailing(QStringLiteral("/Browse"));
    QElapsedTimer waited;
    waited.start();
    QTRY_COMPARE_WITH_TIMEOUT(m->rowCount(), 45, 8000);
    QVERIFY2(waited.elapsed() >= 2500, qPrintable(QString::number(waited.elapsed())));
}

void TstBrowse::readingRowsLoadsNothing()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Index")));
    QTRY_VERIFY(m->ready());
    for (int row = 0; row < m->rowCount(); ++row)
        text(m.data(), row);
    QScopedPointer<BrowseModel> list(open(QStringLiteral("List")));
    QTRY_VERIFY(list->ready());
    for (int row = 0; row < list->rowCount(); ++row)
        text(list.data(), row);
    QTest::qWait(300);
    QCOMPARE(browseKeys(), QStringList({ QStringLiteral("Index"), QStringLiteral("List") }));
}

void TstBrowse::aLetterFailedOfflineIsReadWhenThePlayerIsBack()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Small")));
    QTRY_VERIFY(m->ready());
    const quint16 port = m_player->port();
    m_player->close();
    QTRY_COMPARE_WITH_TIMEOUT(m_client->availability(), Client::Offline, 8000);
    m->show(0, 0);
    QTRY_VERIFY(!m->loading());
    QCOMPARE(m->data(m->index(0), BrowseModel::LoadedRole).toBool(), false);
    // No retry while away; when the player is back, the letter on screen is
    // read (the page reloads only when its first read failed).
    QVERIFY(m_player->listen(port));
    QTRY_COMPARE_WITH_TIMEOUT(m_client->availability(), Client::Online, 8000);
    QTRY_COMPARE_WITH_TIMEOUT(text(m.data(), 0), QStringLiteral("X album 0"), 8000);
}

void TstBrowse::nothingIsSentAfterLeavingDuringABackoff()
{
    startClient();
    BrowseModel *m = open(QStringLiteral("Small"));
    QTRY_VERIFY(m->ready());
    m_player->failWith(QStringLiteral("/Browse"), 503);
    m->show(0, 0);
    QTRY_VERIFY(!m->loading());
    const int sent = browseKeys().size();
    delete m;   // the page was popped during the backoff
    m_player->stopFailing(QStringLiteral("/Browse"));
    QTest::qWait(3500);
    QCOMPARE(browseKeys().size(), sent);
}

void TstBrowse::aColdJumpReadsOnlyThatLetter()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Index")));
    QTRY_VERIFY(m->ready());
    m->show(3 + 55, 3 + 55);   // a jump into B, nothing read yet
    QTRY_COMPARE(text(m.data(), 3 + 55), QStringLiteral("B album 55"));
    QTRY_VERIFY(!m->loading());
    QCOMPARE(browseKeys(), QStringList({ QStringLiteral("Index"), QStringLiteral("Lib:S:B"),
                                         QStringLiteral("Lib:S:B?start=50") }));
}

void TstBrowse::presetUrlOfAKey_data()
{
    QTest::addColumn<QString>("key");
    QTest::addColumn<QString>("url");
    QTest::newRow("present") << "Airable:CM/Airable-Item?URL=a&preset_id=b&preset_url=Airable%3Aradio%3Ax" << "Airable%3Aradio%3Ax";
    QTest::newRow("absent") << "Airable:CM/Airable-Item?URL=a&image=b" << "";
    QTest::newRow("no query") << "Airable:CM/Airable-Item" << "";
    QTest::newRow("empty") << "Airable:CM/x?preset_url=" << "";
    QTest::newRow("twice") << "Airable:CM/x?preset_url=a&preset_url=b" << "";
    QTest::newRow("not a prefix match") << "Airable:CM/x?xpreset_url=a" << "";
    QTest::newRow("an encoded &") << "Airable:CM/x?preset_url=a%26b&image=c" << "a%26b";
}

void TstBrowse::presetUrlOfAKey()
{
    QFETCH(QString, key);
    QFETCH(QString, url);
    QCOMPARE(BrowseModel::presetUrlOf(key), url);
}

void TstBrowse::aStationWithoutAPresetActionOffersItsUrl()
{
    startClient();
    // The library passes the key and the image on as sent; the app builds the
    // preset from them.
    QScopedPointer<BrowseModel> base(open(QStringLiteral("AirableStations")));
    QTRY_VERIFY(base->ready());
    QVERIFY(base->data(base->index(0), BrowseModel::ContextMenuKeyRole).toString()
            .startsWith(QLatin1String("Airable:CM/Airable-Item?")));
    QCOMPARE(base->data(base->index(0), BrowseModel::ImagePathRole).toString(),
             QStringLiteral("http://images.example/42.png"));
    QScopedPointer<Swell::QmlBrowseModel> m(openQml(QStringLiteral("AirableStations")));
    QTRY_VERIFY(m->ready());
    const QVariantMap preset = m->data(m->index(0), Swell::QmlBrowseModel::PresetRole).toMap();
    QCOMPARE(preset.value(QStringLiteral("url")).toString(), QStringLiteral("Airable%3Aradio%3Ax%2F42"));
    QCOMPARE(preset.value(QStringLiteral("name")).toString(), QStringLiteral("Station 42"));
    QCOMPARE(preset.value(QStringLiteral("image")).toString(), QStringLiteral("http://images.example/42.png"));
    // The player's own action is offered instead, once.
    QVERIFY(!m->data(m->index(1), Swell::QmlBrowseModel::PresetRole).isValid());
    QCOMPARE(m->roleNames().value(Swell::QmlBrowseModel::PresetRole), QByteArray("preset"));
    // A row not yet loaded (a letter list's placeholder) offers nothing.
    QScopedPointer<Swell::QmlBrowseModel> index(openQml(QStringLiteral("Index")));
    QTRY_VERIFY(index->ready());
    QVERIFY(!index->data(index->index(3), Swell::QmlBrowseModel::PresetRole).isValid());
}

void TstBrowse::playPathsGoThroughTheGateOrAreRefused()
{
    startClient();
    m_player->serve(QStringLiteral("/Play"), "<state>play</state>");
    QSignalSpy failed(m_client, &Client::commandFailed);
    m_client->playPath(QStringLiteral("http://elsewhere/Play?url=x"));
    QCOMPARE(failed.size(), 1);
    // Two quick taps on different albums: the last one wins.
    m_client->playPath(QStringLiteral("/Add?playnow=1&service=LocalMusic&album=A"));
    m_client->playPath(QStringLiteral("/Add?playnow=1&service=LocalMusic&album=B"));
    QTRY_VERIFY(m_player->requests(QStringLiteral("/Add")).size() >= 1);
    QTest::qWait(400);
    QCOMPARE(m_player->requests(QStringLiteral("/Add")).last().target,
             QByteArray("/Add?playnow=1&service=LocalMusic&album=B"));
}

void TstBrowse::searchEverywhereListsSources()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QString(), false, QStringLiteral("bodega")));
    QTRY_VERIFY(m->ready());
    QCOMPARE(m_player->requests(QStringLiteral("/Browse")).last().target,
             QByteArray("/Browse?q=bodega&withContextMenuItems=1"));
    QCOMPARE(m->rowCount(), 1);
    QCOMPARE(m->data(m->index(0), BrowseModel::BrowseKeyRole).toString(), QStringLiteral("Lib:Search/x"));
}

void TstBrowse::anArtistOpensOnItsAlbums()
{
    startClient();
    auto *m = new BrowseModel(this);
    m->setClient(m_client);
    m->setKey(QStringLiteral("Artist:X"));
    m->setExpandFirst(true);
    m->load();
    QTRY_VERIFY(m->ready());
    QTRY_COMPARE(m->rowCount(), 2);
    QCOMPARE(text(m, 0), QStringLiteral("X album 0"));
    QCOMPARE(m->listType(), QStringLiteral("albums"));
    QCOMPARE(m->moreLinks().size(), 1);
    QCOMPARE(m->moreLinks().first().browseKey, QStringLiteral("Lib:Songs?artist=X"));
    delete m;
}

void TstBrowse::aLetterListFindsItsFavourites()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("LocalMusic:bySection:Album/%2Flibrary%2Fv1%2FAlbums%3Fservice=LocalMusic")));
    QTRY_VERIFY(m->ready());
    QVERIFY(m->sectioned());
    QTRY_COMPARE(m->favouritesKey(),
                 QStringLiteral("LocalMusic:Album/%2Flibrary%2Fv1%2FAlbums%3Fcategory=FAVOURITES&service=LocalMusic"));
    QVERIFY(m->favouriteAlbums());
    // Only after the Library menu offered Favourites.
    const QStringList keys = browseKeys();
    QVERIFY(keys.indexOf(QStringLiteral("LocalMusic:")) < keys.indexOf(QStringLiteral("LocalMusic:MG/LocalMusic-Favourites")));
}

void TstBrowse::noFavouritesWhenTheLibraryHasNone()
{
    m_libraryFavourites = false;
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("LocalMusic:bySection:Album/%2Flibrary%2Fv1%2FAlbums%3Fservice=LocalMusic")));
    QTRY_VERIFY(m->ready());
    QTRY_VERIFY(browseKeys().contains(QStringLiteral("LocalMusic:")));
    QTest::qWait(300);
    QCOMPARE(m->favouritesKey(), QString());
    QVERIFY(!browseKeys().contains(QStringLiteral("LocalMusic:MG/LocalMusic-Favourites")));
}

void TstBrowse::songListsGetNoFavourites()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("LocalMusic:bySection:Song/%2Flibrary%2Fv1%2FSongs%3Fall=1&service=LocalMusic")));
    QTRY_VERIFY(m->ready());
    QVERIFY(m->sectioned());
    // Agreed for Albums and Artists only: the Library is not even asked.
    QTest::qWait(300);
    QVERIFY(!browseKeys().contains(QStringLiteral("LocalMusic:")));
    QCOMPARE(m->favouritesKey(), QString());
}

void TstBrowse::whatBrowsePageAsks()
{
    BrowseModel m;
    QVERIFY(!m.favouritesList());
    m.setKey(QString::fromLatin1(BrowseModel::FavouritesKey));
    QVERIFY(m.favouritesList());
    QVERIFY(!m.favouriteAlbums());
}

void TstBrowse::aReportedCountIsBounded()
{
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("HugeIndex")));
    QTRY_VERIFY(m->ready());
    QCOMPARE(m->rowCount(), MaxListLength);   // for all letters together
}


void TstBrowse::aStationOffersAddPreset()
{
    // The player's own action, kept and sent byte for byte (%21, %2521).
    startClient();
    QScopedPointer<BrowseModel> m(open(QStringLiteral("Stations")));
    QTRY_VERIFY(m->ready());
    const auto actions = m->data(m->index(0), BrowseModel::ActionsRole).value<QList<BrowseAction>>();
    QCOMPARE(actions.size(), 1);
    QCOMPARE(actions.first().type, QStringLiteral("preset"));
    const QString url = actions.first().actionUrl;
    QCOMPARE(url, QStringLiteral("/SetPreset?image=https%3A%2F%2Fimg.radioparadise.com%2Fchannels%2F0%2F2%2F"
                                 "cover_512x512%2F0.jpg&name=RockIt%21&service=RadioParadise"
                                 "&url=RadioParadise%3A%2F2%3A20%2FRockIt%2521"));
    QString path;
    QString query;
    QVERIFY(m_client->splitPlayerPath(url, &path, &query));
    QCOMPARE(path + QLatin1Char('?') + query, url);
}

QTEST_GUILESS_MAIN(TstBrowse)
#include "tst_browse.moc"
