// SPDX-License-Identifier: MIT
// Parsers for the control API documents (BluOS Custom Integration API v1.7,
// sections 2, 4.8, 6.1 and 11.1). Unknown elements and attributes are ignored, as the API
// requires; malformed input yields ok == false and an error message.
#ifndef BLUOS_XML_H
#define BLUOS_XML_H

#include <QByteArray>
#include <QString>
#include <QList>
#include <QMetaType>
#include <QStringList>

namespace BluOS {

// The most placeholder rows this library makes from a length a player announces:
// a queue's length, or the counts of a library list's letters together.
// This library's own bound against a wrong or hostile number, not a limit of the API
// or of a player. Announced rows beyond it are not made; rows a reply
// actually brings are kept.
constexpr int MaxListLength = 100000;

// /Status (section 2.1).
struct Status {
    bool ok = false;
    QString error;

    QString etag;
    QString state;          // play, pause, stop, stream, connecting, ...
    // Three-line and two-line now-playing text; the API requires these to be
    // used instead of album/artist/name.
    QString title1;
    QString title2;
    QString title3;
    QString twolineTitle1;
    QString twolineTitle2;
    QString image;          // may be relative and may redirect (/Artwork)
    QString syncStat;       // matches /SyncStatus syncStat; changes when it changes
    QString prid;           // preset list id; changes when the presets change (section 6.1)
    QString pid;            // play queue id; changes when the queue is replaced (section 5.1)
    int song = -1;          // current queue position; where playback resumes while streaming
    int secs = -1;          // position at the time of the response
    int totlen = -1;
    bool canSeek = false;   // /Play?seek= works (section 2.1); only with totlen
    int volume = -1;        // 0..100, -1 = fixed volume
    bool mute = false;
    int groupVolume = -1;   // on a group's primary (section 2.1); -1 otherwise
    bool hasStreamUrl = false; // queue not the source: no next/previous, shuffle or repeat
    bool shuffle = false;   // the queue is shuffled (section 4.6)
    int indexing = 0;       // songs indexed so far, 0 when idle (measured, spec 011)
    int repeat = 2;         // 0 the queue, 1 the track, 2 off (section 4.7); unknown counts as off
    // Stream actions (section 4.8): the URL to call for skip/back, empty when
    // the stream does not offer it. Relevant only with hasStreamUrl.
    QString skipActionUrl;
    QString backActionUrl;

    bool isPlaying() const { return state == QLatin1String("play") || state == QLatin1String("stream"); }
    // Something to play: a stopped player with an empty queue and no source
    // reports no titles and no stream (observed 2026-11-13).
    bool hasContent() const
    {
        return !title1.isEmpty() || hasStreamUrl || state != QLatin1String("stop");
    }
};

// /SyncStatus (section 2.2). The API names group members master and slave
// (and zoneMaster, zoneSlave for fixed groups) in its XML and requests;
// This library's names are primary and secondary.
struct SyncStatus {
    bool ok = false;
    QString error;

    QString etag;
    QString id;             // "host:port"
    QString name;
    QString model;
    QString modelName;
    QString brand;
    QString mac;
    QString syncStat;
    QString group;
    int volume = -1;        // 0..100, -1 = fixed volume
    bool mute = false;
    bool initialized = true;
    // On a secondary player in a group. The section 2.2 example also shows a
    // primary naming itself here, so Client::groupRole() compares it with the
    // player's own address.
    QString primaryHost;
    int primaryPort = 0;
    bool primaryReconnecting = false;
    // On the primary player of a group: "host:port" entries.
    QStringList secondaries;
    // A fixed group (stereo pair, surround set), configured in the player;
    // out of scope for grouping (section 8).
    QString fixedGroup;
    bool fixedPrimary = false;
    bool fixedSecondary = false;

    // Not in the API: the firmware version, as azzurro observed it.
    QString version;
    // Not in the API: while a firmware update runs, the player answers
    // /SyncStatus with <UpgradeStatusStage1> or <UpgradeStatusStage2>
    // (observed by azzurro). Then ok is false and this is 1 or 2.
    int upgradeStage = 0;

    // Not the same as being a secondary; see above.
    bool namesPrimary() const { return !primaryHost.isEmpty(); }
};

// The answer to /upgrade?upgrade=check on port 11000. Not in the API; the
// official app reads it (observed by azzurro). Asking does not start anything.
struct UpgradeCheck {
    bool ok = false;
    QString error;

    bool available = false;
    bool inProgress = false;
    QString version;        // the offered release, when the player names one
};

// The answer to /AddSlave (section 8.1, 8.2): the players that were added.
// A player that could not be added is only missing from it.
struct GroupAdd {
    bool ok = false;
    QString error;

    QStringList added;      // "host:port"
};

// The answer to /Volume (section 3): the player's level after the change.
struct VolumeReply {
    bool ok = false;
    QString error;

    int level = -1;
    bool mute = false;
};

// The answer to /Save (API v1.7 section 5): the number of entries saved, as
// <saved><entries>N</entries></saved> (measured, spec 010).
struct SaveReply {
    bool ok = false;
    QString error;

    int entries = -1;
};

// /Playlists (API v1.7): the player's playlists by name, as stored, in
// <name> elements of <playlists> (measured, spec 010).
struct Playlists {
    bool ok = false;
    QString error;

    QStringList names;
};

// /cp/Shares (not in the API; measured, spec 011): the network shares the
// player builds its library from.
struct Share {
    QString name;           // \\computer\share
    QString userName;       // empty when none was given

    bool operator==(const Share &o) const { return name == o.name && userName == o.userName; }
    bool operator!=(const Share &o) const { return !(*this == o); }
};

struct Shares {
    bool ok = false;
    QString error;

    QList<Share> items;
};

// /Presets (section 6.1). Ids are not sequential; play a preset by its id.
struct Preset {
    int id = 0;
    QString name;
    QString image;          // may be relative and may redirect, or an absolute URL
    QString url;            // what the preset loads, e.g. "Capture:…?id=<input id>"
    int volume = -1;        // the preset's own volume, or -1 (set in the official app)
    // The capture input this preset selects, from the id= in its url; empty otherwise.
    QString inputId() const;

    bool operator==(const Preset &o) const
    {
        return id == o.id && name == o.name && image == o.image && url == o.url && volume == o.volume;
    }
    bool operator!=(const Preset &o) const { return !(*this == o); }
};

struct Presets {
    bool ok = false;
    QString error;

    QString prid;
    QList<Preset> items;
};

// /RadioBrowse?service=Capture (section 11.1). Only local hardware inputs,
// i.e. top-level items with an inputType; cloud entries and Hub categories
// are skipped.
struct Input {
    QString id;
    QString text;
    QString inputType;      // e.g. spdif, analog, arc, bluetooth
    QString image;
    QString url;            // as given: already percent-encoded, play with /Play?url=

    bool operator==(const Input &o) const
    {
        return id == o.id && text == o.text && inputType == o.inputType && image == o.image
                && url == o.url;
    }
    bool operator!=(const Input &o) const { return !(*this == o); }
};

struct Inputs {
    bool ok = false;
    QString error;

    QList<Input> items;
};

// /Settings?id=capture (not in the API; measured, spec 012): every input,
// also a hidden one, and how Bluetooth behaves.
struct Source {
    QString id;             // the id the input has in /RadioBrowse?service=Capture
    QString name;
    QString image;
    // Not in this document; Client takes it from the list of inputs.
    bool hidden = false;

    bool operator==(const Source &o) const
    {
        return id == o.id && name == o.name && image == o.image && hidden == o.hidden;
    }
    bool operator!=(const Source &o) const { return !(*this == o); }
};

struct BluetoothMode {
    QString value;          // what the player takes, e.g. "1"
    QString name;           // in the language of the request

    bool operator==(const BluetoothMode &o) const { return value == o.value && name == o.name; }
    bool operator!=(const BluetoothMode &o) const { return !(*this == o); }
};

struct CaptureSettings {
    bool ok = false;
    QString error;

    QList<Source> sources;
    // Empty for a player without the setting.
    QList<BluetoothMode> bluetoothModes;
    QString bluetoothMode;          // the value of the current one
    QString bluetoothExplanation;
};

// One page of /Settings (measured too): what can be set for one input
// (id=capture-<id>, spec 012), or for the sound (id=audio, spec 013).
struct SettingChoice {
    QString value;
    QString name;           // the icons have none
    QString image;

    bool operator==(const SettingChoice &o) const
    {
        return value == o.value && name == o.name && image == o.image;
    }
};

struct Setting {
    QString key;            // "lowLatency", "eq-bass", ...: for an input without its id
    QString label;          // in the language of the request, as explanation
    // The player's class: "text", "list", "iconlist", "boolean", "range",
    // "dual-range", "button".
    QString type;
    QString value;          // "ON" or "OFF" for a boolean, "-80,0" for a dual-range
    QString path;           // where a change is posted; empty when the page names none
    QString description;
    QString explanation;
    QString helpUrl;
    // For a text: the regular expression all of it has to match, as in an HTML
    // form, and what the player says of one that does not.
    QString pattern;
    QString patternError;
    QList<SettingChoice> choices;
    bool ranged = false;    // the next five hold
    int minimum = 0;
    int maximum = 0;
    int step = 1;
    int minimumDistance = 0;    // between the two values of a dual-range
    QString unit;
    // Whether the settings it depends on have the value it needs, and whether
    // it is to be hidden when they do not.
    bool available = true;
    bool hideUnavailable = false;

    bool operator==(const Setting &o) const
    {
        return key == o.key && label == o.label && type == o.type && value == o.value
                && path == o.path && description == o.description
                && explanation == o.explanation && helpUrl == o.helpUrl && pattern == o.pattern
                && patternError == o.patternError && choices == o.choices
                && ranged == o.ranged && minimum == o.minimum && maximum == o.maximum
                && step == o.step && minimumDistance == o.minimumDistance && unit == o.unit
                && available == o.available && hideUnavailable == o.hideUnavailable;
    }
};

struct SettingsPage {
    bool ok = false;
    QString error;

    QList<Setting> items;     // in the player's order
};

// /Playlist (section 5.1): either the status form (length/id only) or a
// window of songs from ?start=&end=. A song's position is its queue index.
struct QueueEntry {
    int position = -1;
    QString title;
    QString artist;
    QString album;
    QString image;          // observed, not in 5.1; may be relative
    int duration = -1;      // seconds, from <time>; observed, not in 5.1
    QString songId;         // song attribute songid, when present
    QString fn;
    // Identifies the track independently of its position, for safe removal.
    QString identity() const { return (songId.isEmpty() ? fn : songId) + QLatin1Char('|') + title; }
};

struct Playlist {
    bool ok = false;
    QString error;

    int length = -1;        // the whole queue, not the window
    QString id;             // equals /Status pid
    QList<QueueEntry> songs;
};

// /Browse (section 7.1, search 7.2). All values are attributes. Keys and
// URLs are kept exactly as received (after XML unescaping).
struct BrowseAction {
    QString type;           // e.g. add-now, addAll-last, favourite-add
    QString text;
    QString actionUrl;
};

struct BrowseItem {
    QString type;           // link, audio, album, artist, track, section, …
    QString text;
    QString text2;
    QString image;          // may be relative
    QString browseKey;
    QString playUrl;
    QString autoplayUrl;
    QString contextMenuKey;
    QString inputType;
    int duration = -1;      // seconds, tracks only
    QString category;       // title of the enclosing <category>, if any
    QList<BrowseAction> actions;  // inline context menu
};

struct Browse {
    bool ok = false;
    QString error;          // parse error, or the player's <error> message
    bool playerError = false;

    QString type;           // menu, sections, albums, tracks, …
    QString serviceName;
    QString serviceIcon;
    QString searchKey;
    QString nextKey;
    QString parentKey;
    QString playUrl;        // the whole list (e.g. an album)
    QList<BrowseItem> items;
};

Status parseStatus(const QByteArray &xml);
Browse parseBrowse(const QByteArray &xml);
Playlist parsePlaylist(const QByteArray &xml);
Presets parsePresets(const QByteArray &xml);
Inputs parseCaptureInputs(const QByteArray &xml);
CaptureSettings parseCaptureSettings(const QByteArray &xml);
// Fails when the document does not have the group id. Only settings whose name
// starts with prefix, which their key leaves out.
SettingsPage parseSettingsPage(const QByteArray &xml, const QString &id,
                               const QString &prefix = QString());
SyncStatus parseSyncStatus(const QByteArray &xml);
GroupAdd parseGroupAdd(const QByteArray &xml);
VolumeReply parseVolume(const QByteArray &xml);
UpgradeCheck parseUpgradeCheck(const QByteArray &xml);
SaveReply parseSaved(const QByteArray &xml);
Playlists parsePlaylists(const QByteArray &xml);
Shares parseShares(const QByteArray &xml);
// Whether xml is a well-formed document with this root element.
bool hasRoot(const QByteArray &xml, const char *name);
// The message of an <error> document (API 7.1), "error" when it has none;
// empty when the document is not an <error>.
QString parseError(const QByteArray &xml);

} // namespace BluOS

// A browse model's ActionsRole holds a QList<BluOS::BrowseAction>.
Q_DECLARE_METATYPE(BluOS::BrowseAction)

#endif
