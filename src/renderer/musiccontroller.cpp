// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "musiccontroller.h"

#include <QMetaObject>
#include <QTimerEvent>
#include <QVariantMap>

#include <algorithm>
#include <cmath>

using namespace ticktock::controls;

namespace
{
constexpr int frameMs = 16;
constexpr int secondMs = 250; // PLACEHOLDER: how often the place is drawn anew while it plays

const std::pair<MusicPart, const char *> partNames[] = {
    {MusicPart::Cover, "cover"},     {MusicPart::Volume, "volume"},     {MusicPart::Next, "next"}, {MusicPart::Shuffle, "shuffle"}, {MusicPart::Players, "players"},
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
        s.players = int(get("players").toList().size()) - 1; // the first is "automatic"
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
    m_player->source = source;
    m_model = std::make_unique<MusicModel>(*m_player);
    m_model->changed = [this] {
        m_changes = (m_changes + 1) & 0xffffff;
        Q_EMIT changed();
        Q_EMIT moved();
    };
    m_model->ticked = [this](int direction) {
        Q_EMIT ticked(direction);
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
    }
}

// ---- Time ----

double MusicController::now() const
{
    return double(m_clock.nsecsElapsed()) / 1e6 + m_ahead;
}

void MusicController::animate()
{
    if (m_model->busy() && !m_frames.isActive()) {
        m_frames.start(frameMs, this);
    }
}

void MusicController::timerEvent(QTimerEvent *event)
{
    if (event->timerId() != m_frames.timerId()) {
        QObject::timerEvent(event);
        return;
    }
    if (!m_model->advance(now())) {
        m_frames.stop();
    }
}

void MusicController::advance(double ms)
{
    m_frames.stop();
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
    const auto outcome = m_model->release({x, y}, now());
    if (m_input == QLatin1String("touch")) {
        m_model->leave(); // a finger that is lifted aims at nothing
    }
    if (!part.isEmpty() && part != QLatin1String("ring")) {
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
    const QString stick = aimed();
    const auto outcome = m_model->select();
    if (outcome == MusicModel::Outcome::None) {
        Q_EMIT activated(m_model->stickAims() ? stick : QStringLiteral("cover"));
    }
    act(outcome);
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
    case MusicModel::Outcome::OpenPlayers:
        Q_EMIT playersRequested();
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
