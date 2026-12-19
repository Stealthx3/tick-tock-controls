// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "mediaplayersource.h"

#include <KApplicationTrader>
#include <KIO/ApplicationLauncherJob>
#include <KService>
#include <KSycoca>
#include <KWaylandExtras>
#include <KWindowSystem>
#include <kwindowsystem_version.h>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QTimer>
#include <QWindow>

#include <algorithm>
#include <functional>
#include <memory>

using namespace Qt::StringLiterals;
using namespace ticktock::media;

Q_LOGGING_CATEGORY(lcMedia, "org.ticktock.controls.mediaplayers", QtWarningMsg)

namespace
{
const QString openAction = u"openPlayer"_s;
constexpr int tokenMs = 500; ///< KWin answers in a few; a press must not hang on it.

/// Has KWin note `appId` as the app the person is opening now, from the window
/// they pressed in, then calls `then`, once. Without Wayland, a window or an
/// answer, `then` all the same: the player is asked, and KWin decides.
void askForToken(QObject *context, const QString &appId, const std::function<void()> &then)
{
    QWindow *window = QGuiApplication::focusWindow();
    if (!window) {
        const QWindowList all = QGuiApplication::topLevelWindows();
        const auto seen = std::find_if(all.cbegin(), all.cend(), [](const QWindow *w) {
            return w->isVisible();
        });
        window = seen == all.cend() ? nullptr : *seen;
    }
    if (!KWindowSystem::isPlatformWayland() || !window || appId.isEmpty()) {
        then();
        return;
    }
    auto *wait = new QTimer(context);
    wait->setSingleShot(true);
    const auto once = [wait, then] {
        if (wait->isActive()) {
            wait->stop();
            wait->deleteLater();
            then();
        }
    };
    QObject::connect(wait, &QTimer::timeout, context, [wait, then] {
        wait->deleteLater();
        then();
    });
    wait->start(tokenMs);
#if KWINDOWSYSTEM_VERSION >= QT_VERSION_CHECK(6, 19, 0)
    KWaylandExtras::xdgActivationToken(window, appId).then(wait, [once](const QString &) {
        once();
    });
#else
    QObject::connect(KWaylandExtras::self(), &KWaylandExtras::xdgActivationTokenArrived, wait, once);
    KWaylandExtras::requestXdgActivationToken(window, KWaylandExtras::lastInputSerial(window), appId);
#endif
}

const QString prefix = u"org.mpris.MediaPlayer2."_s;
const QString busDaemon = u"org.freedesktop.DBus"_s;

/// playerctld shows another player once more, under its own name.
bool isProxy(const QString &busName)
{
    return busName == prefix + "playerctld"_L1;
}

/// A phone's player, which KDE Connect shows here: org.mpris.MediaPlayer2.kdeconnect.mpris_<id>.
bool isPhones(const MprisPlayer *player)
{
    return std::any_of(player->busNames.cbegin(), player->busNames.cend(), [](const QString &name) {
        return name.startsWith("org.mpris.MediaPlayer2.kdeconnect."_L1);
    });
}

/// The phone's name in "Player - Phone", the only place KDE Connect's players
/// have it. Either name may hold " - ": the last one counts, so of a phone
/// named "Kitchen - Tablet" this is "Tablet".
QString phoneOf(const QString &identity)
{
    const qsizetype at = identity.lastIndexOf(" - "_L1);
    return at < 0 ? QString() : identity.sliced(at + 3).trimmed();
}

QDBusMessage daemonCall(const QString &method, const QVariantList &arguments = {})
{
    QDBusMessage m = QDBusMessage::createMethodCall(busDaemon, u"/org/freedesktop/DBus"_s, busDaemon, method);
    m.setArguments(arguments);
    return m;
}

QString statusName(MprisPlayer::Status s)
{
    return s == MprisPlayer::Status::Playing ? u"playing"_s : s == MprisPlayer::Status::Paused ? u"paused"_s : u"stopped"_s;
}

template<typename Use>
void onReply(QObject *parent, const QDBusMessage &call, Use use)
{
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), parent);
    QObject::connect(w, &QDBusPendingCallWatcher::finished, parent, [w, use] {
        w->deleteLater();
        use(w);
    });
}
} // namespace

MediaPlayerSource::MediaPlayerSource(QObject *parent)
    : QObject(parent)
{
    m_tick.setInterval(0);
    connect(&m_tick, &QTimer::timeout, this, &MediaPlayerSource::positionChanged);
    connect(&m_covers, &CoverCache::fetched, this, [this](const QString &artUrl, const QUrl &file) {
        if (m_current && m_current->track().artUrl == artUrl && m_cover != file) {
            m_cover = file;
            Q_EMIT coverChanged();
        }
    });

    // An app installed or removed since: its icon, and whether it can be opened.
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, [this] {
        for (Entry &e : m_players) {
            e.iconFor.clear();
            if (e.player->ready()) {
                onPlayerChanged(e.player);
            }
        }
    });

    // Listening first, then asking who is there: none is missed, and one
    // told of twice is added once.
    QDBusConnection::sessionBus().connect(busDaemon, u"/org/freedesktop/DBus"_s, busDaemon, u"NameOwnerChanged"_s, this, SLOT(onNameOwnerChanged(QString, QString, QString)));
    onReply(this, daemonCall(u"ListNames"_s), [this](QDBusPendingCallWatcher *w) {
        const QDBusPendingReply<QStringList> names = *w;
        for (const QString &name : names.isValid() ? names.value() : QStringList()) {
            if (!name.startsWith(prefix) || isProxy(name)) {
                continue;
            }
            onReply(this, daemonCall(u"GetNameOwner"_s, {name}), [this, name](QDBusPendingCallWatcher *w) {
                if (const QDBusPendingReply<QString> owner = *w; owner.isValid()) {
                    add(name, owner.value());
                }
            });
        }
    });
}

MediaPlayerSource::~MediaPlayerSource() = default;

// ---- Who is there ----

void MediaPlayerSource::onNameOwnerChanged(const QString &name, const QString &oldOwner, const QString &newOwner)
{
    if (!name.startsWith(prefix) || isProxy(name)) {
        return;
    }
    if (!oldOwner.isEmpty()) {
        remove(name, oldOwner);
    }
    if (!newOwner.isEmpty()) {
        add(name, newOwner);
    }
}

bool MediaPlayerSource::known(const QString &name, const QString &owner)
{
    // One player per owner: VLC holds org.mpris.MediaPlayer2.vlc and
    // …vlc.instance<pid> for the same one.
    const Entry *e = nullptr;
    for (const Entry &other : std::as_const(m_players)) {
        e = other.player->owner == owner ? &other : e;
    }
    if (e && !e->player->busNames.contains(name)) {
        e->player->busNames << name;
    }
    return e;
}

void MediaPlayerSource::add(const QString &name, const QString &owner)
{
    if (known(name, owner)) {
        return;
    }
    // Added at once, so its going away again is not missed while its
    // process is asked for.
    auto *p = new MprisPlayer(name, owner, this);
    onReply(p, daemonCall(u"GetConnectionUnixProcessID"_s, {owner}), [p](QDBusPendingCallWatcher *w) {
        const QDBusPendingReply<uint> pid = *w;
        p->setPid(pid.isValid() ? pid.value() : 0);
    });
    Entry entry;
    entry.player = p;
    m_players << entry;
    connect(p, &MprisPlayer::becameReady, this, [this, p] {
        onReady(p);
    });
    connect(p, &MprisPlayer::changed, this, [this, p] {
        onPlayerChanged(p);
    });
    connect(p, &MprisPlayer::statusChanged, this, [this, p] {
        onStatusChanged(p);
    });
    connect(p, &MprisPlayer::positionMoved, this, [this, p] {
        if (p == m_current) {
            Q_EMIT positionChanged();
        }
    });
    connect(p, &MprisPlayer::requestFailed, this, [this](const QString &action) {
        m_opening = m_opening && action != openAction;
        Q_EMIT requestFailed(action);
    });
    connect(p, &MprisPlayer::requestDone, this, [this](const QString &action) {
        if (action == openAction) {
            m_opening = false;
            Q_EMIT playerOpened();
        }
    });
}

void MediaPlayerSource::remove(const QString &name, const QString &owner)
{
    for (qsizetype i = 0; i < m_players.size(); ++i) {
        MprisPlayer *p = m_players.at(i).player;
        if (p->owner != owner || !p->busNames.removeOne(name)) {
            continue;
        }
        if (!p->busNames.isEmpty()) {
            update(); // the same player under its other name
            if (p == m_current) {
                Q_EMIT changed();
            }
            return;
        }
        // Out of the list before it tells what failed: whoever hears that
        // sees the state without it.
        m_players.removeAt(i);
        update();
        p->abandon();
        p->deleteLater();
        return;
    }
}

MediaPlayerSource::Entry *MediaPlayerSource::entryOf(const MprisPlayer *player)
{
    for (Entry &e : m_players) {
        if (e.player == player) {
            return &e;
        }
    }
    return nullptr;
}

const MediaPlayerSource::Entry *MediaPlayerSource::entryOf(const MprisPlayer *player) const
{
    return const_cast<MediaPlayerSource *>(this)->entryOf(player);
}

void MediaPlayerSource::describe(Entry &entry)
{
    // As Plasma: the name it gives itself, and its desktop entry's icon. One
    // whose entry is not installed under that name may be a Flatpak app's:
    // then the app its process runs in (Plasma 6.9 looks there too).
    const MprisPlayer *p = entry.player;
    entry.name = p->identity();
    entry.shortName = isPhones(p) ? phoneOf(entry.name) : QString();
    const QString iconFor = p->desktopEntry() + u'\n' + p->flatpakApp();
    if (iconFor == entry.iconFor) {
        return;
    }
    entry.iconFor = iconFor;
    entry.icon = u"emblem-music-symbolic"_s; // as Plasma's
    entry.app.clear();
    entry.through.clear();
    if (isPhones(p)) {
        // Whatever plays on the phone: KDE Connect's icon and its app, also
        // where its desktop entry is not found.
        const KService::Ptr app = KService::serviceByDesktopName(u"org.kde.kdeconnect.app"_s);
        entry.icon = u"kdeconnect"_s;
        entry.app = app ? app->desktopEntryName() : QString();
        entry.through = app ? app->name() : u"KDE Connect"_s;
        return;
    }
    for (QString id : {p->desktopEntry(), p->flatpakApp()}) {
        if (id.endsWith(".desktop"_L1)) {
            id.chop(8);
        }
        const KService::Ptr app = id.isEmpty() ? KService::Ptr() : KService::serviceByDesktopName(id);
        if (app && entry.app.isEmpty()) {
            entry.app = app->desktopEntryName();
        }
        if (app && !app->icon().isEmpty()) {
            entry.icon = app->icon();
            return;
        }
    }
}

QList<MprisPlayer *> MediaPlayerSource::shown() const
{
    QList<MprisPlayer *> out;
    for (const Entry &e : m_players) {
        // Plasma's browser integration names the browser it plays for, and
        // knows more than the browser's own player: that one is left out.
        const bool repeated = std::any_of(m_players.cbegin(), m_players.cend(), [&e](const Entry &other) {
            return other.player != e.player && other.player->ready() && other.player->browserPid() != 0 && other.player->browserPid() == e.player->pid();
        });
        if (e.player->ready() && !repeated) {
            out << e.player;
        }
    }
    return out;
}

// ---- Which one counts ----

void MediaPlayerSource::onReady(MprisPlayer *player)
{
    // In the order they became ready, as Plasma lists them.
    for (qsizetype i = 0; i < m_players.size(); ++i) {
        if (m_players.at(i).player == player) {
            m_players.move(i, m_players.size() - 1);
        }
    }
    describe(m_players.last());
    qCDebug(lcMedia) << "a player:" << player->busNames.value(0);
    update();
}

void MediaPlayerSource::onStatusChanged(MprisPlayer *player)
{
    // The multiplexer's onPlaybackStatusChanged(). changed() follows.
    if (!m_followed || !m_shown.contains(player) || m_followed->status() == MprisPlayer::Status::Playing) {
        return;
    }
    if (player->status() == MprisPlayer::Status::Playing) {
        m_followed = player;
    } else {
        evaluate();
    }
}

void MediaPlayerSource::evaluate()
{
    for (MprisPlayer *p : std::as_const(m_shown)) {
        if (p->status() == MprisPlayer::Status::Playing) {
            m_followed = p;
            return;
        }
    }
    if (!m_followed) {
        m_followed = m_shown.value(0);
    }
}

void MediaPlayerSource::update()
{
    const QList<MprisPlayer *> before = std::exchange(m_shown, shown());
    if (m_followed && !m_shown.contains(m_followed)) {
        m_followed = nullptr;
        evaluate();
    }
    for (MprisPlayer *p : std::as_const(m_shown)) {
        // One that came (the multiplexer's onRowsInserted()).
        if (!before.contains(p)
            && (!m_followed || (m_followed->status() != MprisPlayer::Status::Playing && p->status() == MprisPlayer::Status::Playing))) {
            m_followed = p;
        }
    }
    const bool wasAutomatic = automatic();
    if (m_chosen && !m_shown.contains(m_chosen)) {
        m_chosen = nullptr;
    }
    MprisPlayer *const current = m_chosen ? m_chosen : m_followed;
    const bool other = std::exchange(m_current, current) != current;
    updateCover();
    updateTick();

    const QVariantList list = players();
    const bool listChanged = std::exchange(m_list, list) != list;
    if (other || wasAutomatic != automatic()) {
        Q_EMIT changed();
    }
    if (other) {
        Q_EMIT positionChanged();
    }
    if (listChanged) {
        Q_EMIT playersChanged();
    }
}

void MediaPlayerSource::onPlayerChanged(MprisPlayer *player)
{
    Entry *e = entryOf(player);
    if (!e || !player->ready()) {
        return;
    }
    describe(*e);
    const MprisPlayer *before = m_current;
    update();
    if (player == m_current && m_current == before) {
        Q_EMIT changed();
    }
}

bool MediaPlayerSource::choose(const QString &id)
{
    MprisPlayer *to = nullptr;
    for (MprisPlayer *p : std::as_const(m_shown)) {
        to = p->busNames.contains(id) ? p : to;
    }
    if (!to && !id.isEmpty()) {
        return false;
    }
    if (to != m_chosen) {
        const bool was = automatic();
        const MprisPlayer *before = m_current;
        m_chosen = to;
        update();
        if (m_current == before && was != automatic()) {
            Q_EMIT changed();
        }
    }
    return true;
}

void MediaPlayerSource::refresh()
{
    for (const Entry &e : std::as_const(m_players)) {
        e.player->refresh();
    }
}

// ---- What it shows ----

QVariantList MediaPlayerSource::players() const
{
    QVariantList out;
    const auto entry = [](const MprisPlayer *p) {
        return QVariantMap{{u"status"_s, statusName(p->status())}, {u"title"_s, p->track().title}};
    };
    if (m_followed) {
        QVariantMap first = entry(m_followed);
        first.insert({{u"id"_s, QString()},
                      {u"automatic"_s, true},
                      {u"name"_s, QCoreApplication::translate("MediaPlayerSource", "Choose player automatically")}, // Plasma's words
                      {u"icon"_s, u"emblem-favorite"_s}, // and its icon
                      {u"current"_s, automatic()}});
        out << first;
    }
    for (const MprisPlayer *p : m_shown) {
        const Entry *e = entryOf(p);
        QVariantMap m = entry(p);
        m.insert({{u"id"_s, p->busNames.value(0)}, {u"automatic"_s, false}, {u"name"_s, e->name}, {u"icon"_s, e->icon}, {u"current"_s, p == m_chosen}, {u"through"_s, e->through},
                  {u"shortName"_s, e->shortName}});
        out << m;
    }
    return out;
}

QString MediaPlayerSource::followedId() const { return m_followed ? m_followed->busNames.value(0) : QString(); }

QString MediaPlayerSource::followedName() const
{
    const Entry *e = entryOf(m_followed);
    return e ? e->name : QString();
}

void MediaPlayerSource::updateCover()
{
    const Track *t = m_current ? &m_current->track() : nullptr;
    // A player that gives no album may name every cover by the same URL (a
    // radio's): the title sets those apart.
    const QString album = !t ? QString() : t->album.isEmpty() ? t->title : t->album;
    const QString wanted = t && !t->artUrl.isEmpty() ? t->artUrl + u'\n' + album : QString();
    if (wanted == m_coverFor) {
        return;
    }
    m_coverFor = wanted;
    const QUrl cover = wanted.isEmpty() ? QUrl() : m_covers.cover(t->artUrl, album);
    if (cover != m_cover) {
        m_cover = cover;
        Q_EMIT coverChanged();
    }
}

void MediaPlayerSource::setPositionInterval(int ms)
{
    ms = std::max(0, ms);
    if (ms != m_tick.interval()) {
        m_tick.stop();
        m_tick.setInterval(ms);
        updateTick();
        Q_EMIT positionIntervalChanged();
    }
}

void MediaPlayerSource::updateTick()
{
    const bool run = m_tick.interval() > 0 && m_current && m_current->hasPosition() && m_current->status() == MprisPlayer::Status::Playing;
    if (run != m_tick.isActive()) {
        run ? m_tick.start() : m_tick.stop();
    }
}

QString MediaPlayerSource::playerId() const { return m_current ? m_current->busNames.value(0) : QString(); }

QString MediaPlayerSource::playerName() const
{
    const Entry *e = entryOf(m_current);
    return e ? e->name : QString();
}

QString MediaPlayerSource::playerIcon() const
{
    const Entry *e = entryOf(m_current);
    return e ? e->icon : QString();
}

bool MediaPlayerSource::responding() const { return !m_current || m_current->responding(); }
QString MediaPlayerSource::status() const { return statusName(m_current ? m_current->status() : MprisPlayer::Status::Stopped); }
bool MediaPlayerSource::playing() const { return m_current && m_current->status() == MprisPlayer::Status::Playing; }
QString MediaPlayerSource::track() const { return m_current ? m_current->owner + u'\n' + m_current->track().key : QString(); }
QString MediaPlayerSource::title() const { return m_current ? m_current->track().title : QString(); }
QString MediaPlayerSource::artist() const { return m_current ? m_current->track().artist : QString(); }
QString MediaPlayerSource::album() const { return m_current ? m_current->track().album : QString(); }
qint64 MediaPlayerSource::length() const { return m_current ? m_current->track().length : 0; }
qint64 MediaPlayerSource::position() const { return m_current ? m_current->position() : 0; }
bool MediaPlayerSource::hasPosition() const { return m_current && m_current->hasPosition(); }
double MediaPlayerSource::rate() const { return m_current ? m_current->rate() : 1; }
double MediaPlayerSource::volume() const { return m_current ? m_current->volume().value_or(1) : 1; }
bool MediaPlayerSource::hasVolume() const { return m_current && m_current->volume(); }
bool MediaPlayerSource::canSetVolume() const { return m_current && m_current->canSetVolume(); }
uint MediaPlayerSource::playerPid() const { return m_current ? m_current->pid() : 0; }
QString MediaPlayerSource::playerFlatpakApp() const { return m_current ? m_current->flatpakApp() : QString(); }
bool MediaPlayerSource::shuffle() const { return m_current && m_current->shuffle().value_or(false); }
bool MediaPlayerSource::hasShuffle() const { return m_current && m_current->shuffle(); }

QString MediaPlayerSource::loop() const
{
    const MprisPlayer::Loop l = m_current ? m_current->loop().value_or(MprisPlayer::Loop::Off) : MprisPlayer::Loop::Off;
    return l == MprisPlayer::Loop::Track ? u"track"_s : l == MprisPlayer::Loop::List ? u"list"_s : u"off"_s;
}

bool MediaPlayerSource::hasLoop() const { return m_current && m_current->loop(); }
bool MediaPlayerSource::canControl() const { return m_current && m_current->canControl(); }
bool MediaPlayerSource::canPlay() const { return m_current && m_current->canPlay(); }
bool MediaPlayerSource::canPause() const { return m_current && m_current->canPause(); }
bool MediaPlayerSource::canGoNext() const { return m_current && m_current->canGoNext(); }
bool MediaPlayerSource::canGoPrevious() const { return m_current && m_current->canGoPrevious(); }
bool MediaPlayerSource::canSeek() const { return m_current && m_current->canSeek(); }
bool MediaPlayerSource::canRaise() const { return m_current && m_current->canRaise(); }
bool MediaPlayerSource::canQuit() const { return m_current && m_current->canQuit(); }
bool MediaPlayerSource::canSetFullscreen() const { return m_current && m_current->canSetFullscreen(); }

// ---- What it does ----

bool MediaPlayerSource::playPause() { return m_current && m_current->playPause(); }
bool MediaPlayerSource::next() { return m_current && m_current->next(); }
bool MediaPlayerSource::previous() { return m_current && m_current->previous(); }
bool MediaPlayerSource::seekBy(qint64 ms) { return m_current && m_current->seekBy(ms); }
bool MediaPlayerSource::seekTo(qint64 ms) { return m_current && m_current->seekTo(ms); }
bool MediaPlayerSource::setVolume(double volume) { return m_current && m_current->setVolume(volume); }
bool MediaPlayerSource::setShuffle(bool on) { return m_current && m_current->setShuffle(on); }
bool MediaPlayerSource::raise() { return m_current && m_current->raise(); }

bool MediaPlayerSource::setLoop(const QString &loop)
{
    const std::optional<MprisPlayer::Loop> l = loop == "off"_L1 ? std::optional(MprisPlayer::Loop::Off)
        : loop == "track"_L1                                    ? std::optional(MprisPlayer::Loop::Track)
        : loop == "list"_L1                                     ? std::optional(MprisPlayer::Loop::List)
                                                                : std::nullopt;
    return m_current && l && m_current->setLoop(*l);
}

// ---- Bringing the player forward ----

QString MediaPlayerSource::appOf(const MprisPlayer *player) const
{
    const Entry *e = entryOf(player);
    return e ? e->app : QString();
}

bool MediaPlayerSource::canOpenPlayer() const
{
    return m_current && (m_current->canRaise() || !appOf(m_current).isEmpty());
}

QString MediaPlayerSource::openName() const
{
    const Entry *e = entryOf(m_current);
    return !e ? QString() : !e->through.isEmpty() && !m_current->canRaise() ? e->through : e->name;
}

bool MediaPlayerSource::openPlayer()
{
    if (m_opening || !canOpenPlayer()) {
        return false;
    }
    if (!m_current->canRaise()) {
        const KService::Ptr app = KService::serviceByDesktopName(appOf(m_current));
        if (!app) {
            return false; // removed since
        }
        m_opening = true;
        auto *job = new KIO::ApplicationLauncherJob(app, this); // brings its own token
        connect(job, &KJob::result, this, [this, job] {
            m_opening = false;
            if (job->error()) {
                qCWarning(lcMedia) << "the player's app did not start:" << job->errorString();
                Q_EMIT requestFailed(openAction);
            } else {
                Q_EMIT playerOpened();
            }
        });
        job->start();
        return true;
    }
    // Raise() has no room for a token. But KWin also lets a window come
    // forward whose app the last token was asked for (Workspace::mayActivate,
    // Plasma 6.6 and later): so ask for one in the player's name first.
    m_opening = true;
    QString appId = m_current->desktopEntry().isEmpty() ? m_current->flatpakApp() : m_current->desktopEntry();
    if (appId.endsWith(".desktop"_L1)) {
        appId.chop(8);
    }
    askForToken(this, appId, [this, player = QPointer<MprisPlayer>(m_current)] {
        if (!player || !player->raise(openAction)) {
            m_opening = false;
            Q_EMIT requestFailed(openAction);
        }
    });
    return true;
}

// ---- Nothing open: the default music app ----

void MediaPlayerSource::lookUpDefaultApp() const
{
    // As System Settings' "Music player" does (plasma-workspace,
    // kcms/componentchooser: audio/mpeg's preferred app).
    const KService::Ptr s = KApplicationTrader::preferredService(u"audio/mpeg"_s);
    m_defaultApp = s ? App{s->storageId(), s->name(), s->icon()} : App();
}

QString MediaPlayerSource::defaultAppName() const
{
    if (!m_defaultApp) {
        lookUpDefaultApp();
        // From the first look on, follow what is installed and set.
        auto *self = const_cast<MediaPlayerSource *>(this);
        connect(KSycoca::self(), &KSycoca::databaseChanged, self, [self] {
            const std::optional<App> before = self->m_defaultApp;
            self->lookUpDefaultApp();
            if (self->m_defaultApp != before) {
                Q_EMIT self->defaultAppChanged();
            }
        });
    }
    return m_defaultApp->name;
}

QString MediaPlayerSource::defaultAppIcon() const
{
    defaultAppName();
    return m_defaultApp->icon;
}

bool MediaPlayerSource::hasDefaultApp() const
{
    defaultAppName();
    return !m_defaultApp->id.isEmpty();
}

bool MediaPlayerSource::openDefaultApp()
{
    // Looked up now: it may have been set since.
    const KService::Ptr s = KApplicationTrader::preferredService(u"audio/mpeg"_s);
    if (!s) {
        qCDebug(lcMedia) << "no app plays audio";
        return false;
    }
    auto *job = new KIO::ApplicationLauncherJob(s, this);
    connect(job, &KJob::result, this, [this, job] {
        if (job->error()) {
            qCWarning(lcMedia) << "the default music app did not start:" << job->errorString();
            Q_EMIT requestFailed(u"openDefaultApp"_s);
        }
    });
    job->start();
    return true;
}
