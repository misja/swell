// SPDX-License-Identifier: MIT
// Grouping (spec 005) against FakeHousehold: roles from both sides, grouping
// and ungrouping, group volume, and keeping a secondary's volume current.
#include <QtTest>
#include <QNetworkAccessManager>

#include "client.h"
#include "playerlistmodel.h"
#include "playermodel.h"
#include "fakehousehold.h"
#include "timing.h"

using namespace BluOS;

class TstGroup : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void rolesFromBothSides();
    void aPrimaryNamingItselfIsStillPrimary();
    void addOne();
    void addSeveralOneAtATime();
    void aSilentlyFailedAddIsReported();
    void removeOne();
    void removeSeveral();
    void removingThePrimaryOfThree();
    void groupVolumeIsKeptApartFromOwnVolume();
    void aSecondarysVolumeNeedsTheSyncWatch();
    void theVolumeAnswerShowsAtOnce();
    void aLonePlayerHasNoSyncLongPoll();
    void theCurrentPlayerFollowsItsPrimary();
    void choosingAMemberChoosesItsPrimary();
    void watchingTheGroupKeepsMembersCurrent();
    void joinAndLeaveThroughTheModel();
    void aStoppedPlayersOldGroupIsIgnored();
    void thePlayerListShowsWhoCanJoin();
    void aMembershipChangeElsewhereShows();
    void aLonePlayersRequestsAreUnchanged();
    void aReconnectingSecondary();
    void groupAndMemberMute();
    void groupMuteWithMembersNotShown();
    void aFollowerOfAnUnknownLeaderOffersIt();
    void leaveWithoutALeaderUsesTheCurrentOnlyIfItListsTheMember();
    void theCurrentGroupIsAProperty();
    void thePlayerListShowsOneRowPerGroup();
    void perPlayerShowsTheCurrentGroup();
    void aStatusChangesOnlyItsOwnRow();
    void anotherCurrentPlayerChangesWhoCanJoin();
    void pairHalvesHubsAndZonesCannotJoin();
    void onlyTheCurrentPlayerIsAskedForFirmware();

private:
    Client *client(int i);

    QNetworkAccessManager *m_nam = nullptr;
    FakeHousehold *m_house = nullptr;
    QList<Client *> m_clients;
};

static Client::Timing fast()
{
    Client::Timing t = fastTiming();
    t.syncPollTimeoutSecs = 2;
    t.minIntervalMs = 200;
    return t;
}

void TstGroup::init()
{
    m_nam = new QNetworkAccessManager(this);
    m_house = new FakeHousehold(3, this);
    m_house->setName(0, QStringLiteral("Living Room"));
    m_house->setName(1, QStringLiteral("Kitchen"));
    m_house->setName(2, QStringLiteral("Studio"));
}

void TstGroup::cleanup()
{
    qDeleteAll(m_clients);
    m_clients.clear();
    delete m_house;
    m_house = nullptr;
    delete m_nam;
    m_nam = nullptr;
}

Client *TstGroup::client(int i)
{
    auto *c = new Client(m_nam, QStringLiteral("127.0.0.1"), m_house->port(i));
    c->setTiming(fast());
    c->start();
    m_clients.append(c);
    return c;
}

void TstGroup::rolesFromBothSides()
{
    m_house->group(0, { 1, 2 });
    Client *lead = client(0);
    Client *member = client(1);
    QTRY_COMPARE(lead->groupRole(), Client::Primary);
    QCOMPARE(lead->secondaryIds(), QStringList({ m_house->id(1), m_house->id(2) }));
    QCOMPARE(lead->groupName(), QStringLiteral("Living Room + 2"));
    QTRY_COMPARE(member->groupRole(), Client::Secondary);
    QCOMPARE(member->primaryId(), m_house->id(0));
    QVERIFY(member->secondaryIds().isEmpty());
}

void TstGroup::aPrimaryNamingItselfIsStillPrimary()
{
    // The section 2.2 example: <master> on the primary, naming itself.
    m_house->setPrimaryNamesItself(true);
    m_house->group(0, { 1 });
    Client *lead = client(0);
    QTRY_COMPARE(lead->groupRole(), Client::Primary);
    QVERIFY(lead->syncStatus().namesPrimary());   // naming a primary does not make a secondary
    QVERIFY(lead->primaryId().isEmpty());
}

void TstGroup::addOne()
{
    Client *lead = client(0);
    QTRY_VERIFY(lead->online());
    QSignalSpy failed(lead, &Client::commandFailed);
    lead->addSecondaries({ m_house->id(1) });
    QVERIFY(lead->groupBusy());
    QTRY_COMPARE(m_house->leaderOf(1), 0);
    QTRY_COMPARE(lead->groupRole(), Client::Primary);
    QTRY_VERIFY(!lead->groupBusy());
    QCOMPARE(failed.size(), 0);
    const auto requests = m_house->player(0)->requests(QStringLiteral("/AddSlave"));
    QCOMPARE(requests.size(), 1);
    QCOMPARE(requests.first().target,
             QByteArray("/AddSlave?slave=127.0.0.1&port=") + QByteArray::number(m_house->port(1)));
}

void TstGroup::addSeveralOneAtATime()
{
    Client *lead = client(0);
    QTRY_VERIFY(lead->online());
    m_house->player(0)->delay(QStringLiteral("/AddSlave"), 1000);
    lead->addSecondaries({ m_house->id(1), m_house->id(2) });
    QTRY_COMPARE(m_house->player(0)->requests(QStringLiteral("/AddSlave")).size(), 1);
    QTest::qWait(300);   // the first is not answered yet: no second request
    QCOMPARE(m_house->player(0)->requests(QStringLiteral("/AddSlave")).size(), 1);
    QTRY_COMPARE(m_house->player(0)->requests(QStringLiteral("/AddSlave")).size(), 2);
    QTRY_COMPARE(m_house->leaderOf(2), 0);
    QCOMPARE(m_house->leaderOf(1), 0);
    QTRY_VERIFY(!lead->groupBusy());
}

void TstGroup::aSilentlyFailedAddIsReported()
{
    m_house->refuseToJoin(2);
    Client *lead = client(0);
    QTRY_VERIFY(lead->online());
    QSignalSpy failed(lead, &Client::commandFailed);
    lead->addSecondaries({ m_house->id(2) });
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.first().at(0).toString(), QStringLiteral("/AddSlave"));
    QCOMPARE(m_house->leaderOf(2), -1);
}

void TstGroup::removeOne()
{
    m_house->group(0, { 1 });
    Client *lead = client(0);
    QTRY_COMPARE(lead->groupRole(), Client::Primary);
    lead->removeSecondaries({ m_house->id(1) });
    QTRY_COMPARE(m_house->leaderOf(1), -1);
    // The answer is the primary's /SyncStatus, taken over at once.
    QTRY_COMPARE(lead->groupRole(), Client::Alone);
    QCOMPARE(m_house->player(0)->requests(QStringLiteral("/RemoveSlave")).first().target,
             QByteArray("/RemoveSlave?slave=127.0.0.1&port=") + QByteArray::number(m_house->port(1)));
}

void TstGroup::removeSeveral()
{
    m_house->group(0, { 1, 2 });
    Client *lead = client(0);
    QTRY_COMPARE(lead->groupRole(), Client::Primary);
    lead->removeSecondaries({ m_house->id(1), m_house->id(2) });
    QTRY_COMPARE(lead->groupRole(), Client::Alone);
    QCOMPARE(m_house->player(0)->requests(QStringLiteral("/RemoveSlave")).first().target,
             QByteArray("/RemoveSlave?slaves=127.0.0.1,127.0.0.1&ports=")
             + QByteArray::number(m_house->port(1)) + "," + QByteArray::number(m_house->port(2)));
}

void TstGroup::removingThePrimaryOfThree()
{
    // Inferred, not documented: the primary removes itself and the other two
    // stay together (spec 005). Checked against the household's model only.
    m_house->group(0, { 1, 2 });
    Client *lead = client(0);
    Client *next = client(1);
    QTRY_COMPARE(lead->groupRole(), Client::Primary);
    lead->removeSecondaries({ m_house->id(0) });
    QTRY_COMPARE(lead->groupRole(), Client::Alone);
    QTRY_COMPARE(next->groupRole(), Client::Primary);
    QCOMPARE(next->secondaryIds(), QStringList({ m_house->id(2) }));
}

void TstGroup::groupVolumeIsKeptApartFromOwnVolume()
{
    m_house->group(0, { 1, 2 });
    Client *lead = client(0);
    QTRY_COMPARE(lead->groupRole(), Client::Primary);
    lead->setGroupVolume(40);
    lead->setVolume(12);   // same path, other key: neither replaces the other
    QTRY_COMPARE(m_house->player(0)->requests(QStringLiteral("/Volume")).size(), 2);
    const auto requests = m_house->player(0)->requests(QStringLiteral("/Volume"));
    QCOMPARE(requests.at(0).target, QByteArray("/Volume?level=40&tell_slaves=1"));
    QCOMPARE(requests.at(1).target, QByteArray("/Volume?level=12"));
    // What the members then have is the double's invention (FakeHousehold).
    QCOMPARE(m_house->volume(0), 12);
}

void TstGroup::aSecondarysVolumeNeedsTheSyncWatch()
{
    // A secondary's /Status (and its syncStat) is its primary's copy, so a
    // change to its own volume elsewhere only shows in its own /SyncStatus.
    m_house->group(0, { 1, 2 });
    Client *watched = client(1);
    Client *unwatched = client(2);
    QTRY_COMPARE(watched->groupRole(), Client::Secondary);
    QTRY_COMPARE(unwatched->groupRole(), Client::Secondary);
    watched->setSyncWatch(true);
    // The watch's long poll is held before the change.
    auto watching = [this]() {
        for (const auto &r : m_house->player(1)->requests(QStringLiteral("/SyncStatus")))
            if (r.query.hasQueryItem(QStringLiteral("timeout")))
                return true;
        return false;
    };
    QTRY_VERIFY(watching());
    m_house->setVolume(1, 77);
    m_house->setVolume(2, 66);
    QTRY_COMPARE(watched->volume(), 77);
    QTest::qWait(1500);
    QCOMPARE(unwatched->volume(), 30);
}

void TstGroup::theVolumeAnswerShowsAtOnce()
{
    Client *lone = client(0);
    QTRY_VERIFY(lone->syncStatus().ok);
    // /SyncStatus now answers slowly, so the new level can only come from the
    // /Volume answer within the time allowed.
    m_house->player(0)->delay(QStringLiteral("/SyncStatus"), 2000);
    lone->setVolume(55);
    QTRY_COMPARE_WITH_TIMEOUT(lone->volume(), 55, 1000);
}

void TstGroup::aLonePlayerHasNoSyncLongPoll()
{
    Client *lone = client(0);
    QTRY_VERIFY(lone->online());
    QTest::qWait(1500);
    for (const auto &r : m_house->player(0)->requests(QStringLiteral("/SyncStatus")))
        QVERIFY2(!r.query.hasQueryItem(QStringLiteral("etag")), r.target.constData());
}

static PlayerModel *household(FakeHousehold *house, QObject *parent)
{
    auto *model = new PlayerModel(parent);
    model->setClientTiming(fast());
    for (int i = 0; i < house->size(); ++i)
        model->addManual(house->id(i));
    return model;
}

void TstGroup::theCurrentPlayerFollowsItsPrimary()
{
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setCurrentId(m_house->id(1));
    QTRY_VERIFY(model->current()->online());
    // Kitchen joins Living Room's group from elsewhere.
    model->setPollAll(true);
    m_house->group(0, { 1 });
    QTRY_COMPARE(model->currentId(), m_house->id(0));
}

void TstGroup::choosingAMemberChoosesItsPrimary()
{
    m_house->group(0, { 1, 2 });
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setPollAll(true);
    QTRY_COMPARE(model->leaderOf(m_house->id(2)), m_house->id(0));
    model->setCurrentId(m_house->id(2));
    QCOMPARE(model->currentId(), m_house->id(0));
    QCOMPARE(model->memberIds(m_house->id(0)), QStringList({ m_house->id(1), m_house->id(2) }));
    const int row = model->indexOf(m_house->id(0));
    QCOMPARE(model->data(model->index(row), PlayerModel::MemberNamesRole).toStringList(),
             QStringList({ QStringLiteral("Kitchen"), QStringLiteral("Studio") }));
    QCOMPARE(model->data(model->index(model->indexOf(m_house->id(1))), PlayerModel::LeaderIdRole).toString(),
             m_house->id(0));
}

void TstGroup::watchingTheGroupKeepsMembersCurrent()
{
    m_house->group(0, { 1 });
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setCurrentId(m_house->id(0));
    QTRY_COMPARE(model->current()->groupRole(), Client::Primary);
    // Without the watch only the current player polls.
    QTest::qWait(500);
    QVERIFY(!model->client(m_house->id(1))->running());
    model->setWatchGroup(true);
    QTRY_VERIFY(model->client(m_house->id(1))->running());
    m_house->setVolume(1, 64);
    QTRY_COMPARE(model->client(m_house->id(1))->volume(), 64);
    QVERIFY(!model->client(m_house->id(2))->running());   // not a member
    model->setWatchGroup(false);
    QVERIFY(!model->client(m_house->id(1))->running());
    QVERIFY(!model->client(m_house->id(2))->running());
}

void TstGroup::joinAndLeaveThroughTheModel()
{
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setCurrentId(m_house->id(0));
    QTRY_VERIFY(model->current()->online());
    model->join(m_house->id(2));
    QTRY_COMPARE(m_house->leaderOf(2), 0);
    QTRY_COMPARE(model->current()->groupRole(), Client::Primary);
    model->leave(m_house->id(2));
    QTRY_COMPARE(m_house->leaderOf(2), -1);
    QTRY_COMPARE(model->current()->groupRole(), Client::Alone);
}

void TstGroup::aStoppedPlayersOldGroupIsIgnored()
{
    // Kitchen last saw Living Room as its primary, then stopped polling.
    m_house->group(0, { 1 });
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setPollAll(true);
    model->setCurrentId(m_house->id(0));
    QTRY_COMPARE(model->client(m_house->id(1))->groupRole(), Client::Secondary);
    model->setPollAll(false);
    QVERIFY(!model->client(m_house->id(1))->running());
    // Elsewhere, Living Room now follows Kitchen, while Kitchen's last known
    // state still says it follows Living Room: a loop through stale states.
    QSignalSpy changes(model.data(), &PlayerModel::currentChanged);
    m_house->group(1, { 0 });
    QTRY_COMPARE(model->currentId(), m_house->id(1));
    // Kitchen's own answer comes and changes nothing: one step, and no way back.
    QTRY_COMPARE(model->client(m_house->id(1))->groupRole(), Client::Primary);
    QTest::qWait(500);
    QCOMPARE(model->currentId(), m_house->id(1));
    QCOMPARE(changes.count(), 1);
}

void TstGroup::thePlayerListShowsWhoCanJoin()
{
    // The player list polls everyone (pollAll); canJoin follows from that.
    m_house->group(1, { 2 });
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setCurrentId(m_house->id(0));
    model->setPollAll(true);
    auto canJoin = [&model](const QString &id) {
        return model->data(model->index(model->indexOf(id)), PlayerModel::CanJoinRole).toBool();
    };
    QTRY_COMPARE(model->client(m_house->id(2))->groupRole(), Client::Secondary);
    QTRY_COMPARE(model->client(m_house->id(1))->groupRole(), Client::Primary);
    QVERIFY(!canJoin(m_house->id(0)));   // the current player
    QVERIFY(!canJoin(m_house->id(1)));   // leads its own group
    QVERIFY(!canJoin(m_house->id(2)));   // in a group
    model->leave(m_house->id(2));        // through its own primary, not the current player
    QTRY_COMPARE(m_house->leaderOf(2), -1);
    QTRY_VERIFY(canJoin(m_house->id(2)));
    QCOMPARE(m_house->player(0)->requests(QStringLiteral("/RemoveSlave")).size(), 0);
}

void TstGroup::aMembershipChangeElsewhereShows()
{
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setCurrentId(m_house->id(0));
    QTRY_VERIFY(model->current()->online());
    model->setWatchGroup(true);
    m_house->group(0, { 2 });   // the official app groups Studio
    QTRY_COMPARE(model->memberIds(m_house->id(0)), QStringList({ m_house->id(2) }));
    QTRY_COMPARE(model->client(m_house->id(2))->groupRole(), Client::Secondary);
}

void TstGroup::aLonePlayersRequestsAreUnchanged()
{
    Client *lone = client(0);
    QTRY_VERIFY(lone->online());
    QTest::qWait(2500);
    QSet<QString> paths;
    for (const auto &r : m_house->player(0)->requests())
        paths.insert(r.path);
    const QSet<QString> expected{ QStringLiteral("/Status"), QStringLiteral("/SyncStatus"),
                                  QStringLiteral("/Presets"), QStringLiteral("/RadioBrowse"),
                                  QStringLiteral("/Playlist"),
                                  QStringLiteral("/upgrade") };  // 006: the firmware check
    const QSet<QString> extra = paths - expected;
    QVERIFY2(extra.isEmpty(), qPrintable(QStringList(extra.values()).join(QLatin1Char(','))));
    // As before 005: one read at start, before /Status gives a syncStat, and
    // one more for the syncStat it then learns. No long poll.
    QCOMPARE(m_house->player(0)->requests(QStringLiteral("/SyncStatus")).size(), 2);
}

void TstGroup::aReconnectingSecondary()
{
    m_house->group(0, { 1 });
    m_house->setReconnecting(1, true);
    Client *member = client(1);
    QTRY_VERIFY(member->primaryReconnecting());
    m_house->setReconnecting(1, false);
    member->setSyncWatch(true);
    QTRY_VERIFY(!member->primaryReconnecting());
}

// An LSDP announcement (API appendix) for a household player on 127.0.0.1.
static QByteArray announce(char node, quint16 classId, quint16 port)
{
    auto prefixed = [](const QByteArray &b) { return char(b.size()) + b; };
    QByteArray m("A");
    m.append(prefixed(QByteArray("\x02\x00\x00\x00\x00", 5) + node));
    m.append(prefixed(QByteArray("\x7F\x00\x00\x01", 4)));
    m.append(char(1));
    m.append(char(classId >> 8)).append(char(classId & 0xFF)).append(char(1));
    m.append(prefixed("port")).append(prefixed(QByteArray::number(port)));
    return QByteArray("\x06LSDP\x01", 6) + char(m.size() + 1) + m;
}

void TstGroup::pairHalvesHubsAndZonesCannotJoin()
{
    // Before the model, so the model's clients go first.
    QScopedPointer<FakeHousehold> house(new FakeHousehold(5));
    house->setFixedSecondary(2, true);
    PlayerModel model;
    model.setClientTiming(fast());
    model.addManual(house->id(0));
    model.addManual(house->id(1));
    model.addManual(house->id(2));
    model.discovery()->handleDatagram(announce('\x03', 0x0006, house->port(3)));   // pair half
    model.discovery()->handleDatagram(announce('\x04', 0x0008, house->port(4)));   // Hub
    QCOMPARE(model.rowCount(), 5);
    model.setCurrentId(house->id(0));
    model.setPollAll(true);
    auto canJoin = [&model](const QString &id) {
        return model.data(model.index(model.indexOf(id)), PlayerModel::CanJoinRole).toBool();
    };
    QTRY_VERIFY(canJoin(house->id(1)));
    QTRY_VERIFY(model.client(house->id(2))->syncStatus().fixedSecondary);
    QTRY_VERIFY(model.client(house->id(3))->online());
    QTRY_VERIFY(model.client(house->id(4))->online());
    QVERIFY(!canJoin(house->id(0)));   // the current player
    QVERIFY(!canJoin(house->id(2)));   // in a fixed group
    QVERIFY(!canJoin(house->id(3)));   // the second half of a stereo pair
    QVERIFY(!canJoin(house->id(4)));   // a Hub
    model.setPollAll(false);
}

void TstGroup::groupAndMemberMute()
{
    m_house->group(0, { 1, 2 });
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setCurrentId(m_house->id(0));
    QTRY_COMPARE(model->current()->groupRole(), Client::Primary);
    // Group mute and group volume in one burst: different keys, both sent.
    model->current()->setGroupMuted(true);
    model->current()->setGroupVolume(20);
    QTRY_COMPARE(m_house->player(0)->requests(QStringLiteral("/Volume")).size(), 2);
    QTRY_COMPARE(m_house->volume(2), 20);
    model->setWatchGroup(true);
    QTRY_VERIFY(model->client(m_house->id(1))->muted());
    QTRY_VERIFY(model->client(m_house->id(2))->muted());
    QTRY_VERIFY(model->groupMuted(m_house->id(0)));
    // One member alone.
    model->setPlayerMuted(m_house->id(1), false);
    QTRY_VERIFY(!model->client(m_house->id(1))->muted());
    QTest::qWait(300);
    QVERIFY(model->client(m_house->id(2))->muted());
    QVERIFY(model->current()->muted());
    QVERIFY(!model->groupMuted(m_house->id(0)));   // no longer all of them
}

void TstGroup::groupMuteWithMembersNotShown()
{
    // Per player closed: members are not polled; the leader's state counts.
    m_house->group(0, { 1 });
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setCurrentId(m_house->id(0));
    QTRY_COMPARE(model->current()->groupRole(), Client::Primary);
    model->current()->setGroupMuted(true);
    QTRY_VERIFY(model->groupMuted(m_house->id(0)));
    QCOMPARE(m_house->player(0)->requests(QStringLiteral("/Volume")).last().target,
             QByteArray("/Volume?mute=1&tell_slaves=1"));
    model->current()->setGroupMuted(false);
    QTRY_VERIFY(!model->groupMuted(m_house->id(0)));
}

void TstGroup::aFollowerOfAnUnknownLeaderOffersIt()
{
    // Kitchen follows Living Room, which Swell has not found or been given.
    m_house->group(0, { 1 });
    PlayerModel model;
    model.setClientTiming(fast());
    model.addManual(m_house->id(1));
    model.setPollAll(true);
    const QModelIndex row = model.index(model.indexOf(m_house->id(1)));
    QTRY_COMPARE(model.data(row, PlayerModel::GroupRoleRole).toInt(), int(Client::Secondary));
    QCOMPARE(model.data(row, PlayerModel::LeaderIdRole).toString(), QString());
    QCOMPARE(model.data(row, PlayerModel::PrimaryIdRole).toString(), m_house->id(0));
    // Adding it makes the group known.
    QVERIFY(model.addManual(model.data(row, PlayerModel::PrimaryIdRole).toString()));
    QTRY_COMPARE(model.data(model.index(model.indexOf(m_house->id(1))), PlayerModel::LeaderIdRole).toString(),
                 m_house->id(0));
}

void TstGroup::leaveWithoutALeaderUsesTheCurrentOnlyIfItListsTheMember()
{
    m_house->group(1, { 2 });
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setCurrentId(m_house->id(0));
    QTRY_VERIFY(model->current()->online());
    // Studio is not in the current player's group and its own leader is not
    // polled: nothing is sent.
    model->leave(m_house->id(2));
    QTest::qWait(500);
    QCOMPARE(m_house->player(0)->requests(QStringLiteral("/RemoveSlave")).size(), 0);
    QCOMPARE(m_house->leaderOf(2), 1);
}

void TstGroup::theCurrentGroupIsAProperty()
{
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    QSignalSpy changed(model.data(), &PlayerModel::currentGroupChanged);
    model->setCurrentId(m_house->id(0));
    QTRY_VERIFY(model->current()->online());
    QVERIFY(model->currentMemberIds().isEmpty());
    m_house->group(0, { 1, 2 });
    QTRY_COMPARE(model->currentMemberIds(), QStringList({ m_house->id(1), m_house->id(2) }));
    QVERIFY(changed.size() >= 1);
    QVERIFY(!model->currentGroupMuted());
    model->current()->setGroupMuted(true);
    QTRY_VERIFY(model->currentGroupMuted());
    model->current()->setGroupMuted(false);
    QTRY_VERIFY(!model->currentGroupMuted());
}

void TstGroup::thePlayerListShowsOneRowPerGroup()
{
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setPollAll(true);
    Swell::PlayerListModel list;
    list.setSourceModel(model.data());
    QTRY_VERIFY(model->client(m_house->id(2))->online());
    QCOMPARE(list.rowCount(), 3);
    m_house->group(0, { 1, 2 });
    QTRY_COMPARE(list.rowCount(), 1);   // the group, as its primary
    QCOMPARE(list.data(list.index(0, 0), PlayerModel::IdRole).toString(), m_house->id(0));
    QCOMPARE(list.data(list.index(0, 0), PlayerModel::MemberIdsRole).toStringList(),
             QStringList({ m_house->id(1), m_house->id(2) }));
    model->leave(m_house->id(2), m_house->id(0));
    QTRY_COMPARE(list.rowCount(), 2);
}

void TstGroup::anotherCurrentPlayerChangesWhoCanJoin()
{
    // Who can join depends on the current player: every row hears of it.
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setCurrentId(m_house->id(0));
    model->setPollAll(true);
    for (int i = 0; i < m_house->size(); ++i)
        QTRY_VERIFY(model->client(m_house->id(i))->online());
    qRegisterMetaType<QVector<int>>();
    QSignalSpy changed(model.data(), &QAbstractItemModel::dataChanged);
    model->setCurrentId(m_house->id(1));
    bool all = false;
    for (const QList<QVariant> &args : changed) {
        const QVector<int> roles = args.at(2).value<QVector<int>>();
        all = all || (args.at(0).toModelIndex().row() == 0
                      && args.at(1).toModelIndex().row() == model->rowCount() - 1
                      && (roles.isEmpty() || roles.contains(PlayerModel::CanJoinRole)));
    }
    QVERIFY(all);
}

void TstGroup::aStatusChangesOnlyItsOwnRow()
{
    // /Status shows only on the player's own row; its group, name and
    // reachability are in /SyncStatus.
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setPollAll(true);
    for (int i = 0; i < m_house->size(); ++i)
        QTRY_VERIFY(model->client(m_house->id(i))->online());
    const int row = model->indexOf(m_house->id(1));
    qRegisterMetaType<QVector<int>>();
    QSignalSpy changed(model.data(), &QAbstractItemModel::dataChanged);
    m_house->setStatus(1, "<state>play</state><title1>Song</title1>");
    QTRY_COMPARE(model->data(model->index(row), PlayerModel::NowPlayingRole).toString(), QStringLiteral("Song"));
    // Other players may still report their own changes (a late
    // /SyncStatus), and group roles span every row; a change that carries a
    // status is one row, and this player's row has one.
    bool own = false;
    for (const QList<QVariant> &args : changed) {
        const QVector<int> roles = args.at(2).value<QVector<int>>();
        if (!roles.isEmpty() && !roles.contains(PlayerModel::NowPlayingRole))
            continue;
        QCOMPARE(args.at(0).toModelIndex().row(), args.at(1).toModelIndex().row());
        own = own || args.at(0).toModelIndex().row() == row;
    }
    QVERIFY(own);
}

void TstGroup::perPlayerShowsTheCurrentGroup()
{
    // Now Playing's Per player: the current player and its members only.
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setCurrentId(m_house->id(0));
    model->setPollAll(true);
    Swell::CurrentGroupModel group;
    group.setSourceModel(model.data());
    QTRY_VERIFY(model->client(m_house->id(2))->online());
    QCOMPARE(group.rowCount(), 1);
    m_house->group(0, { 2 });
    QTRY_COMPARE(group.rowCount(), 2);
    QCOMPARE(group.data(group.index(1, 0), PlayerModel::IdRole).toString(), m_house->id(2));
    model->leave(m_house->id(2), m_house->id(0));
    QTRY_COMPARE(group.rowCount(), 1);
    model->setCurrentId(m_house->id(1));
    QCOMPARE(group.rowCount(), 1);
    QCOMPARE(group.data(group.index(0, 0), PlayerModel::IdRole).toString(), m_house->id(1));
}

void TstGroup::onlyTheCurrentPlayerIsAskedForFirmware()
{
    // 006: the player list polls everyone, but only the current player is
    // asked about firmware.
    QScopedPointer<PlayerModel> model(household(m_house, nullptr));
    model->setCurrentId(m_house->id(1));
    model->setPollAll(true);
    for (int i = 0; i < m_house->size(); ++i)
        QTRY_VERIFY(model->client(m_house->id(i))->online());
    QTRY_COMPARE(m_house->player(1)->requests(QStringLiteral("/upgrade")).size(), 1);
    QTest::qWait(800);
    QVERIFY(m_house->player(0)->requests(QStringLiteral("/upgrade")).isEmpty());
    QVERIFY(m_house->player(2)->requests(QStringLiteral("/upgrade")).isEmpty());

    model->setCurrentId(m_house->id(2));
    QTRY_COMPARE(m_house->player(2)->requests(QStringLiteral("/upgrade")).size(), 1);
}

QTEST_GUILESS_MAIN(TstGroup)
#include "tst_group.moc"
