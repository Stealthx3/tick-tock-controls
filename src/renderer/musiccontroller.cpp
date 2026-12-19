// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "musiccontroller.h"

#include <QMetaObject>
#include <QVariantMap>

#include <algorithm>
#include <cmath>

using namespace ticktock::controls;

namespace
{
constexpr int noticeMs = 4000; ///< PLACEHOLDER.
constexpr int secondMs = 250; // PLACEHOLDER: how often the place is drawn anew while it plays

const std::pair<MusicPart, const char *> partNames[] = {
    {MusicPart::Cover, "cover"},     {MusicPart::Volume, "volume"},     {MusicPart::Next, "next"}, {MusicPart::Shuffle, "shuffle"}, {MusicPart::Pill, "pill"},       {MusicPart::Open, "open"},
    {MusicPart::Repeat, "repeat"},   {MusicPart::Previous, "previous"}, {MusicPart::Ring, "ring"}, {MusicPart::Back, "back"},
};
QString nameOf(MusicPart part)
{
    for (const auto &[p, name] : partNames) {
        if (p == part) {
            return QString::fromLatin1(name);
        }
    }
    return {};
}
MusicPart partOf(const QString &name)
{
    for (const auto &[p, n] : partNames) {
        if (name == QLatin1String(n)) {
            return p;
        }
    }
    return MusicPart::None;
}

QString clockText(double seconds)
{
    const int s = int(std::max(0.0, std::floor(seconds + 1e-6)));
    const QString tail = QStringLiteral("%1:%2").arg(s / 60 % 60, s >= 3600 ? 2 : 1, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0'));
    return s >= 3600 ? QStringLiteral("%1:%2").arg(s / 3600).arg(tail) : tail;
}
} // namespace

/// The source, read by name.
class MusicController::Player : public MusicPlayer
{
public:
    QPointer<QObject> source;

    QVariant get(const char *name) const
    {
        return source ? source->property(name) : QVariant();
    }
    bool is(const char *name) const
    {
        return get(name).toBool();
    }

    State state() const override
    {
        State s;
        s.available = is("available");
        s.playing = is("playing");
        s.track = get("track").toString().toStdString();
        s.length = get("length").toDouble() / 1000;
        s.hasPosition = is("hasPosition");
        s.rate = source ? get("rate").toDouble() : 1;
        s.canSeek = is("canSeek");
        s.canPlay = is(s.playing ? "canPause" : "canPlay");
        s.canNext = is("canGoNext");
        s.canPrevious = is("canGoPrevious");
        s.volume = source ? get("volume").toDouble() : 1;
        s.canSetVolume = is("canSetVolume");
        s.shuffle = is("shuffle");
        s.canShuffle = is("hasShuffle") && is("canControl");
        const QString loop = get("loop").toString();
        s.loop = loop == QLatin1String("track") ? Loop::Track : loop == QLatin1String("list") ? Loop::List : Loop::Off;
        s.canLoop = is("hasLoop") && is("canControl");
        s.canOpen = get("canOpenPlayer").toBool();
        const QVariantList players = get("players").toList();
        for (const QVariant &p : players) {
            const QVariantMap m = p.toMap();
            s.sources.push_back({m.value(QStringLiteral("id")).toString().toStdString(), m.value(QStringLiteral("current")).toBool(),
                                 !m.value(QStringLiteral("automatic")).toBool() && m.value(QStringLiteral("status")).toString() == QLatin1String("playing")});
        }
        if (!is("responding")) {
            // It would refuse: nothing but another player, and Back.
            s.canSeek = s.canPlay = s.canNext = s.canPrevious = s.canSetVolume = s.canShuffle = s.canLoop = false;
        }
        return s;
    }
    double position() const override
    {
        return get("position").toDouble() / 1000;
    }
    void playPause() override { call("playPause"); }
    void next() override { call("next"); }
    void previous() override { call("previous"); }
    void seekTo(double seconds) override { call("seekTo", qint64(std::llround(seconds * 1000))); }
    void setVolume(double volume) override { call("setVolume", volume); }
    void setShuffle(bool on) override { call("setShuffle", on); }
    void choose(const std::string &id) override { call("choose", QString::fromStdString(id)); }
    void setLoop(Loop loop) override
    {
        call("setLoop", loop == Loop::Track ? QStringLiteral("track") : loop == Loop::List ? QStringLiteral("list") : QStringLiteral("off"));
    }

private:
    template<typename... Args>
    void call(const char *method, Args... args)
    {
        if (source) {
            QMetaObject::invokeMethod(source.data(), method, Qt::DirectConnection, args...);
        }
    }
};

MusicController::MusicController(QObject *parent)
    : MusicController(nullptr, QString(), parent)
{
}

MusicController::MusicController(QObject *source, const QString &title, QObject *parent)
    : QObject(parent)
    , m_player(std::make_unique<Player>())
    , m_title(title)
{
    m_clock.start();
    m_noticeTime.setSingleShot(true);
    connect(&m_noticeTime, &QTimer::timeout, this, [this] {
        setNotice({});
    });
    m_player->source = source;
    m_model = std::make_unique<MusicModel>(*m_player);
    m_model->changed = [this] {
        m_changes = (m_changes + 1) & 0xffffff;
        updatePills();
        Q_EMIT changed();
        Q_EMIT moved();
    };
    m_model->ticked = [this](int direction) {
        Q_EMIT ticked(direction);
    };
    m_model->volumeTicked = [this](int direction) {
        Q_EMIT volumeTicked(direction);
    };
    m_model->flipped = [this](bool on) {
        Q_EMIT flipped(on);
    };
    m_player->source = nullptr;
    setSource(source);
}

MusicController::~MusicController()
{
    finish();
    if (m_player->source) {
        m_player->source->setProperty("positionInterval", 0);
    }
}

QObject *MusicController::source() const
{
    return m_player->source;
}

void MusicController::setSource(QObject *source)
{
    if (source == m_player->source) {
        return;
    }
    if (m_player->source) {
        m_player->source->disconnect(this);
        m_player->source->setProperty("positionInterval", 0);
    }
    m_player->source = source;
    if (source) {
        connect(source, SIGNAL(changed()), this, SLOT(sourceStateChanged()));
        connect(source, SIGNAL(playersChanged()), this, SLOT(sourceStateChanged()));
        connect(source, SIGNAL(coverChanged()), this, SIGNAL(changed()));
        connect(source, SIGNAL(positionChanged()), this, SLOT(sourceMoved()));
        connect(source, SIGNAL(requestFailed(QString)), this, SLOT(requestFailed(QString)));
        if (source->metaObject()->indexOfSignal("playerOpened()") >= 0) {
            connect(source, SIGNAL(playerOpened()), this, SLOT(playerOpened()));
        }
        source->setProperty("positionInterval", secondMs);
        QMetaObject::invokeMethod(source, "refresh", Qt::DirectConnection); // for players that change without saying so
    }
    sourceStateChanged();
    Q_EMIT sourceChanged();
}

void MusicController::sourceStateChanged()
{
    const bool was = available();
    m_model->playerChanged(now());
    animate(); // pills may have new places to go to
    if (was && !available()) {
        Q_EMIT backRequested(); // the last player has gone: nothing to control
    }
}

void MusicController::sourceMoved()
{
    Q_EMIT moved();
}

void MusicController::requestFailed(const QString &action)
{
    if (action == QLatin1String("seek")) {
        m_model->refused(MusicPart::Ring);
    } else if (action == QLatin1String("volume")) {
        m_model->refused(MusicPart::Volume);
    } else if (action == QLatin1String("openPlayer") && !m_opening.isEmpty()) {
        setNotice(tr("%1 did not open").arg(std::exchange(m_opening, {}))); // PLACEHOLDER words
    }
}

// ---- The bead that opens the player ----

void MusicController::openPlayer()
{
    if (!m_model->enabled(MusicPart::Open) || !m_opening.isEmpty()) {
        return;
    }
    setNotice({});
    m_opening = openName().isEmpty() ? title() : openName();
    bool asked = false;
    QMetaObject::invokeMethod(m_player->source, "openPlayer", Qt::DirectConnection, Q_RETURN_ARG(bool, asked));
    if (!asked) {
        requestFailed(QStringLiteral("openPlayer"));
    }
}

void MusicController::playerOpened()
{
    if (!std::exchange(m_opening, {}).isEmpty()) {
        Q_EMIT closeRequested();
    }
}

void MusicController::setNotice(const QString &notice)
{
    m_noticeTime.stop();
    if (!notice.isEmpty()) {
        m_noticeTime.start(noticeMs);
    }
    if (notice != m_notice) {
        m_notice = notice;
        Q_EMIT noticeChanged();
        Q_EMIT changed(); // the hub's words
    }
}

QPointF MusicController::openCenter() const
{
    const Point p = m_model->openCenter();
    return {p.x, p.y};
}

QString MusicController::openName() const
{
    const QString name = m_player->get("openName").toString();
    return name.isEmpty() ? playerName() : name;
}

QString MusicController::openLabel() const
{
    const QString name = openName();
    return name.isEmpty() ? tr("Open the player") : tr("Open %1").arg(name);
}

// ---- Time ----

double MusicController::now() const
{
    return double(m_clock.nsecsElapsed()) / 1e6 + m_ahead;
}

void MusicController::animate()
{
    if (m_model->busy()) {
        m_frames.run();
    }
}

void MusicController::frame(double)
{
    if (!m_model->advance(now())) {
        m_frames.halt();
    }
}

void MusicController::advance(double ms)
{
    m_frames.halt();
    m_ahead += ms;
    m_model->advance(now());
}

// ---- Input ----

void MusicController::setCoasts(bool coasts)
{
    if (coasts != m_coasts) {
        m_coasts = coasts;
        m_model->setCoasts(coasts);
        Q_EMIT coastsChanged();
    }
}

void MusicController::setInput(const QString &input)
{
    m_input = input;
    m_model->setPointerInput(input != QLatin1String("touch") && input != QLatin1String("pen"));
}

void MusicController::pointerMoved(qreal x, qreal y)
{
    m_model->move({x, y}, now());
    animate();
}

void MusicController::pointerPressed(qreal x, qreal y)
{
    m_model->press({x, y}, now());
    animate();
}

void MusicController::pointerReleased(qreal x, qreal y)
{
    const QString part = pressed();
    const QString pill = pressedPill();
    const auto outcome = m_model->release({x, y}, now());
    if (m_input == QLatin1String("touch")) {
        m_model->leave(); // a finger that is lifted aims at nothing
    }
    if (part == QLatin1String("pill")) {
        Q_EMIT pillActivated(pill);
    } else if (!part.isEmpty() && part != QLatin1String("ring")) {
        Q_EMIT activated(part);
    }
    animate();
    act(outcome);
}

void MusicController::pointerCancelled()
{
    m_model->cancel(now());
    animate();
}

void MusicController::turn(qreal notches)
{
    m_model->scroll(notches, now());
    animate();
}

void MusicController::twist(qreal degrees)
{
    m_model->twist(degrees, now());
    animate();
}

void MusicController::aim(qreal angle, qreal tilt)
{
    m_model->aim(angle, tilt);
}

void MusicController::step(int delta)
{
    m_model->stepVolume(delta, now());
    animate();
}

void MusicController::step2(int delta)
{
    activate(delta > 0 ? QStringLiteral("next") : QStringLiteral("previous"));
}

void MusicController::jump(int delta)
{
    m_model->stepSeek(delta, now());
    animate();
}

void MusicController::select()
{
    const QString part = aimed();
    const QString pill = aimedPill();
    const auto outcome = m_model->select();
    if (part == QLatin1String("pill")) {
        Q_EMIT pillActivated(pill);
    } else {
        Q_EMIT activated(part.isEmpty() || part == QLatin1String("ring") ? QStringLiteral("cover") : part);
    }
    act(outcome);
}

void MusicController::choose(const QString &id)
{
    m_player->choose(id.toStdString());
}

QString MusicController::stopText() const
{
    if (!m_model->atStop()) {
        return {};
    }
    if (aimed() == QLatin1String("back")) {
        return tr("Back");
    }
    const QString status = hubStatus();
    return status.isEmpty() ? hubTitle() : hubTitle() + QStringLiteral(", ") + status;
}

void MusicController::activate(const QString &part)
{
    const MusicPart p = partOf(part);
    if (!m_model->enabled(p)) {
        return;
    }
    const auto outcome = m_model->activate(p);
    Q_EMIT activated(part);
    act(outcome);
}

void MusicController::stepStop(int delta)
{
    m_model->stepStop(delta);
}

void MusicController::activatePill(const QString &id)
{
    const auto outcome = m_model->activatePill(id.toStdString());
    Q_EMIT pillActivated(id);
    act(outcome);
}

void MusicController::act(MusicModel::Outcome outcome)
{
    switch (outcome) {
    case MusicModel::Outcome::Back:
        Q_EMIT backRequested();
        break;
    case MusicModel::Outcome::OpenVolume:
        finish();
        Q_EMIT volumeRequested();
        break;
    case MusicModel::Outcome::OpenPlayer:
        openPlayer();
        break;
    case MusicModel::Outcome::MorePlayers:
        Q_EMIT morePlayersRequested();
        break;
    case MusicModel::Outcome::None:
        break;
    }
}

void MusicController::finish()
{
    m_model->finish(now());
    animate();
}

// ---- The pills ----

QVariantMap MusicController::sourceOf(const QString &id) const
{
    const QVariantList players = m_player->get("players").toList();
    for (const QVariant &p : players) {
        const QVariantMap m = p.toMap();
        if (m.value(QStringLiteral("id")).toString() == id) {
            return m;
        }
    }
    return {};
}

void MusicController::updatePills()
{
    std::vector<MusicPills::Row> rows;
    for (const MusicPill &k : m_model->pills()) {
        MusicPills::Row r;
        r.id = QString::fromStdString(k.id);
        r.from = k.from;
        r.to = k.to;
        r.grown = k.grown;
        r.more = k.more;
        r.automatic = k.automatic;
        r.chosen = k.chosen;
        r.playing = k.playing;
        r.leaving = k.leaving;
        if (k.more) {
            r.name = r.shortName = tr("More");
            r.icon = QStringLiteral("tt-players");
        } else if (k.automatic) {
            r.name = tr("Automatic");
            r.shortName = tr("Auto", "short for Automatic");
            r.icon = QStringLiteral("tt-auto"); // PLACEHOLDER name until tick-tock-themes has the drawing's glyph
        } else if (const QVariantMap m = sourceOf(r.id); !m.isEmpty()) {
            r.name = m.value(QStringLiteral("name")).toString();
            const QString shorter = m.value(QStringLiteral("shortName")).toString();
            r.shortName = shorter.isEmpty() ? r.name : shorter;
            r.icon = m.value(QStringLiteral("icon")).toString();
            r.through = m.value(QStringLiteral("through")).toString();
        } else { // gone: as it was
            for (const MusicPills::Row &was : m_pills.rows()) {
                if (was.id == r.id) {
                    r.name = was.name;
                    r.shortName = was.shortName;
                    r.icon = was.icon;
                    r.through = was.through;
                }
            }
        }
        rows.push_back(r);
    }
    m_pills.set(std::move(rows));
    if (const QRectF now = room(); now != m_room) {
        m_room = now;
        Q_EMIT roomChanged();
    }
}

double MusicController::orbitRadius() const { return m_model->orbitRadius(); }
QString MusicController::aimedPill() const { return aimed() == QLatin1String("pill") ? QString::fromStdString(m_model->aimedPill()) : QString(); }
QString MusicController::pressedPill() const { return pressed() == QLatin1String("pill") ? QString::fromStdString(m_model->pressedPill()) : QString(); }

QString MusicController::hubTitle() const
{
    if (!m_notice.isEmpty()) {
        return m_notice;
    }
    if (aimed() == QLatin1String("open")) {
        return openLabel();
    }
    if (aimed() != QLatin1String("pill")) {
        return {};
    }
    const QString id = aimedPill();
    for (const MusicPills::Row &r : m_pills.rows()) {
        if (r.id == id) {
            return r.more ? tr("%n more players", nullptr, int(m_model->moreSources().size())) : r.name;
        }
    }
    return {};
}

QString MusicController::hubLine() const
{
    if (!m_notice.isEmpty() || aimed() != QLatin1String("pill")) {
        return {};
    }
    const QString id = aimedPill();
    if (id == QLatin1String(MusicModel::moreId)) {
        QStringList names;
        for (const QVariant &p : morePlayers()) {
            names << p.toMap().value(QStringLiteral("name")).toString();
        }
        return names.join(QStringLiteral(", "));
    }
    if (id.isEmpty()) {
        const QString follows = m_player->get("followedName").toString();
        return follows.isEmpty() ? QString() : tr("Follows %1").arg(follows); // the drawing's words
    }
    return sourceOf(id).value(QStringLiteral("title")).toString();
}

QString MusicController::hubStatus() const
{
    if (!m_notice.isEmpty() || aimed() != QLatin1String("pill") || aimedPill() == QLatin1String(MusicModel::moreId)) {
        return {};
    }
    const QString status = sourceOf(aimedPill()).value(QStringLiteral("status")).toString();
    return status == QLatin1String("playing") ? tr("Playing") : status == QLatin1String("paused") ? tr("Paused") : tr("Stopped");
}

QVariantList MusicController::morePlayers() const
{
    QVariantList out;
    for (const std::string &id : m_model->moreSources()) {
        out << sourceOf(QString::fromStdString(id));
    }
    return out;
}

void MusicController::setPillsEase(double ms)
{
    if (ms != m_pillsEase) {
        m_pillsEase = ms;
        m_model->setPillsEase(ms);
        Q_EMIT pillsEaseChanged();
    }
}

QRectF MusicController::room() const
{
    const MusicModel::Room r = m_model->room();
    return QRectF(QPointF(-r.left, -r.top), QPointF(r.right, r.bottom));
}

// ---- What it shows ----

bool MusicController::available() const { return m_model->state().available; }
bool MusicController::playing() const { return m_model->state().playing; }
QString MusicController::song() const { return m_player->get("title").toString(); }
QString MusicController::artist() const { return m_player->get("artist").toString(); }
QUrl MusicController::cover() const { return m_player->get("cover").toUrl(); }
QString MusicController::playerName() const { return m_player->get("playerName").toString(); }
QString MusicController::playerIcon() const { return m_player->get("playerIcon").toString(); }
double MusicController::volume() const { return m_model->volume(); }
bool MusicController::shuffle() const { return m_model->state().shuffle; }

QString MusicController::loop() const
{
    const auto l = m_model->state().loop;
    return l == MusicPlayer::Loop::Track ? QStringLiteral("track") : l == MusicPlayer::Loop::List ? QStringLiteral("list") : QStringLiteral("off");
}

double MusicController::position() const { return m_model->position(); }
double MusicController::fraction() const { return m_model->fraction(); }
double MusicController::length() const { return m_model->state().length; }
bool MusicController::seekable() const { return m_model->seekable(); }

QString MusicController::timeText() const
{
    const MusicPlayer::State &s = m_model->state();
    if (!s.available || !s.hasPosition) {
        return s.length > 0 ? clockText(s.length) : QString();
    }
    return s.length > 0 ? clockText(position()) + QStringLiteral(" / ") + clockText(s.length) : clockText(position());
}

bool MusicController::dragging() const { return m_model->dragging(); }
bool MusicController::coasting() const { return m_model->coasting(); }
QString MusicController::aimed() const { return nameOf(m_model->aimed()); }
QString MusicController::pressed() const { return nameOf(m_model->pressed()); }
QPointF MusicController::center() const { return {m_model->center().x, m_model->center().y}; }
double MusicController::radius() const { return m_model->radius(); }
double MusicController::coverRadius() const { return m_model->coverRadius(); }
double MusicController::zoom() const { return m_model->zoom(); }
double MusicController::ringOuter() const { return m_model->ringOuter(); }
QPointF MusicController::backCenter() const { return {m_model->backCenter().x, m_model->backCenter().y}; }
double MusicController::backRadius() const { return m_model->backRadius(); }

QVariantList MusicController::slices() const
{
    QVariantList out;
    for (const auto &[part, name] : partNames) {
        if (MusicModel::isSlice(part)) {
            double from = 0, to = 0;
            m_model->sliceAngles(part, &from, &to);
            out << QVariantMap{{QStringLiteral("part"), QString::fromLatin1(name)}, {QStringLiteral("from"), from}, {QStringLiteral("to"), to}};
        }
    }
    return out;
}

bool MusicController::enabled(const QString &part) const { return m_model->enabled(partOf(part)); }

void MusicController::setGeometry(const QPointF &center, double radius, double zoom)
{
    m_model->setGeometry({center.x(), center.y()}, radius, zoom);
}

void MusicController::setRingOuter(double radius) { m_model->setRingOuter(radius); }
