// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "controlhost.h"

#include <QLineF>
#include <QLoggingCategory>
#include <QRectF>
#include <QTimer>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <optional>

// QT_LOGGING_RULES="org.ticktock.controls.debug=true" logs what opens and turns.
Q_LOGGING_CATEGORY(lcControls, "org.ticktock.controls", QtWarningMsg)

namespace
{
// PieController.Form (tick-tock-pie-engine, menu format version 2).
constexpr int formList = 3;
constexpr int formReel = 4;
constexpr int formControl = 5;

// Motion studies, "Pull past the rim": let go early, the slice springs back
// to the rim in 180 ms, 360 ms at the default half-speed look.
constexpr int pullSpringBackMs = 360;

// PLACEHOLDER: a stick tilted less than this is let go; turning it round
// counts only while it is tilted past it (no design document sets one).
constexpr double aimTilt = 0.5;
// PLACEHOLDER: a trigger let go from the notch reaches 0 within this; eased
// back more slowly, the pull unlocks as a pointer dragged back does (motion
// studies, gamepad row: "pulled to the notch, eased back, let go").
constexpr int triggerLetGoMs = 120;
constexpr int dropMs = 200; ///< The music control outlives its view by this (drop()).

ticktock::controls::Point pt(qreal x, qreal y)
{
    return {x, y};
}
} // namespace

ControlHost::ControlHost(QObject *parent)
    : QObject(parent)
{
    m_foldTimeout.setSingleShot(true);
    m_foldTimeout.setInterval(foldTimeoutMs);
    connect(&m_foldTimeout, &QTimer::timeout, this, &ControlHost::folded);
    m_letGo.setSingleShot(true);
    m_letGo.setInterval(triggerLetGoMs);
    connect(&m_letGo, &QTimer::timeout, this, [this] {
        // Eased back, not let go: apply where the trigger is now.
        if (m_easedTo && m_triggerPull && m_pull) {
            const double to = *m_easedTo;
            m_easedTo.reset();
            moveTriggerPull(to);
        }
    });
    // On the frame clock where Qt Quick draws the controls, as its own
    // animations are.
    m_zoomAnim.setStartValue(0.0);
    m_zoomAnim.setEndValue(1.0);
    m_zoomAnim.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_zoomAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        const double t = value.toDouble();
        const auto between = [t](double a, double b) {
            return a + (b - a) * t;
        };
        // The sizes are the zoom's, exactly: a theme's ring works out its own
        // from the zoom alone (controlRadius * shownZoom / controlZoom).
        const double zoom = between(m_from.zoom, m_target.zoom);
        const double share = m_target.zoom > 0 ? zoom / m_target.zoom : 1;
        m_shown = {m_from.center + (m_target.center - m_from.center) * t, m_target.hub * share, m_target.radius * share, zoom};
        Q_EMIT shownChanged();
    });
    connect(&m_zoomAnim, &QVariantAnimation::finished, this, [this] {
        m_shown = m_target;
        Q_EMIT shownChanged();
        m_zoomSettle.start();
    });
    m_zoomSettle.setSingleShot(true);
    m_zoomSettle.setInterval(zoomSettleMs);
    connect(&m_zoomSettle, &QTimer::timeout, this, [this] {
        settleZoom();
    });
}

ControlHost::~ControlHost()
{
    // At once: the controls' models unsubscribe from the adapters, which go
    // with this host's members, before QObject would delete its children.
    // That includes controls already deleted later but not yet gone.
    clearControl(false);
    qDeleteAll(findChildren<DialController *>(Qt::FindDirectChildrenOnly));
    qDeleteAll(findChildren<ReelController *>(Qt::FindDirectChildrenOnly));
    qDeleteAll(findChildren<ColorWheelController *>(Qt::FindDirectChildrenOnly));
    qDeleteAll(findChildren<HubPadController *>(Qt::FindDirectChildrenOnly));
    qDeleteAll(findChildren<MusicController *>(Qt::FindDirectChildrenOnly));
    qDeleteAll(findChildren<CalendarController *>(Qt::FindDirectChildrenOnly));
}

QObject *ControlHost::pie() const
{
    return m_pie;
}

void ControlHost::setPie(QObject *pie)
{
    if (pie == m_pie) {
        return;
    }
    if (m_pie) {
        disconnect(m_pie, nullptr, this, nullptr);
    }
    m_pie = pie;
    if (m_pie) {
        // Controls can be drawn and driven: long levels become reels and
        // control slices open in the pie's place (menu format version 2).
        m_pie->setProperty("controlsAvailable", true);
        forwardInput();
        connect(m_pie, SIGNAL(changed()), this, SLOT(syncFromPie()));
        if (pieHasControlZoom()) {
            // A control has a zoom of its own, apart from the pie's, and its
            // zoom comes by its own signal: no levels to read.
            m_pie->setProperty("separateControlZoom", true);
            connect(m_pie, SIGNAL(controlGeometryChanged()), this, SLOT(syncControlGeometry()));
        }
        connect(m_pie, SIGNAL(toggled(QStringList, bool, QString, QString, QVariantMap)), this,
                SLOT(onToggled(QStringList, bool, QString, QString, QVariantMap)));
    }
    Q_EMIT pieChanged();
    syncFromPie();
}

QString ControlHost::input() const
{
    return m_input;
}

void ControlHost::setInput(const QString &input)
{
    if (input == m_input) {
        return;
    }
    m_input = input;
    forwardInput();
    applyFlingInput();
    Q_EMIT inputChanged();
}

void ControlHost::applyFlingInput()
{
    // A finger or pen flings at a lower speed than a mouse or touchpad drag;
    // an unknown input counts as a pointer (the higher bar).
    const bool pointer = m_input != QLatin1String("touch") && m_input != QLatin1String("pen");
    if (m_reel) {
        m_reel->model().setPointerInput(pointer);
    }
    if (m_dial) {
        m_dial->model().setPointerInput(pointer);
    }
    if (m_music) {
        m_music->setInput(m_input);
    }
}

void ControlHost::forwardInput()
{
    // Only to a declared property: a dynamic one would be read by nothing
    // (input IN-1).
    if (m_pie && !m_input.isEmpty() && m_pie->metaObject()->indexOfProperty("input") >= 0) {
        m_pie->setProperty("input", m_input);
    }
}

QQmlListProperty<QObject> ControlHost::bindingsList()
{
    return QQmlListProperty<QObject>(
        this,
        nullptr,
        [](QQmlListProperty<QObject> *l, QObject *b) {
            static_cast<ControlHost *>(l->object)->addBinding(b);
        },
        [](QQmlListProperty<QObject> *l) {
            return qsizetype(static_cast<ControlHost *>(l->object)->m_bindings.size());
        },
        [](QQmlListProperty<QObject> *l, qsizetype i) {
            return static_cast<ControlHost *>(l->object)->m_bindings.at(i);
        },
        [](QQmlListProperty<QObject> *l) {
            auto *host = static_cast<ControlHost *>(l->object);
            host->clearControl();
            host->m_bindings.clear();
            for (auto &[source, adapter] : host->m_adapters) {
                host->m_retired.push_back(std::move(adapter)); // the folding control may read it
            }
            host->m_adapters.clear();
        });
}

void ControlHost::addBinding(QObject *binding)
{
    if (!binding || m_bindings.contains(binding)) {
        return;
    }
    m_bindings << binding;
    m_adapters[binding] = std::make_unique<ObjectBinding>(binding);
    // A bound value changed elsewhere: flip slices show it at once.
    if (binding->metaObject()->indexOfSignal("changed()") >= 0) {
        connect(binding, SIGNAL(changed()), this, SLOT(syncFromPie()));
    }
    connect(binding, &QObject::destroyed, this, [this, binding] {
        m_bindings.removeAll(binding);
        if (auto it = m_adapters.find(binding); it != m_adapters.end()) {
            // A control may be using it, also one that has folded and is not
            // deleted yet: an open one stays, showing it unavailable (its
            // source is gone), and the adapter with it.
            if (hasBoundControl()) {
                m_retired.push_back(std::move(it->second));
            }
            m_adapters.erase(it);
        }
    });
}

bool ControlHost::hasBoundControl() const
{
    return findChild<DialController *>(Qt::FindDirectChildrenOnly) || findChild<ColorWheelController *>(Qt::FindDirectChildrenOnly)
        || findChild<HubPadController *>(Qt::FindDirectChildrenOnly);
}

QObject *ControlHost::binding(const QString &id) const
{
    const ObjectBinding *b = find(id);
    return b ? b->source() : nullptr;
}

ObjectBinding *ControlHost::find(const QString &id) const
{
    for (QObject *o : m_bindings) {
        const auto it = m_adapters.find(o);
        if (it != m_adapters.end() && it->second->bindingId() == id) {
            return it->second.get();
        }
    }
    return nullptr;
}

ObjectBinding *ControlHost::toggleBinding(const QString &id, bool *viaToggle) const
{
    // "output-mute" is output volume's switch; a binding of its own name
    // with a switch works too.
    for (QObject *o : m_bindings) {
        const auto it = m_adapters.find(o);
        if (it != m_adapters.end() && !it->second->toggleBindingId().isEmpty() && it->second->toggleBindingId() == id) {
            *viaToggle = true;
            return it->second.get();
        }
    }
    *viaToggle = false;
    return id.isEmpty() ? nullptr : find(id);
}

bool ControlHost::isOpen() const
{
    return m_pie && m_pie->property("open").toBool();
}

int ControlHost::mode() const
{
    return m_pie ? m_pie->property("mode").toInt() : 0;
}

void ControlHost::setMode(int mode)
{
    if (m_pie) {
        m_pie->setProperty("mode", mode);
    }
}

bool ControlHost::controlActive() const
{
    return !m_type.isEmpty();
}
QString ControlHost::activeType() const
{
    return m_type;
}
QString ControlHost::activeTitle() const
{
    return m_title;
}
DialController *ControlHost::dial() const
{
    return m_dial;
}
ReelController *ControlHost::reel() const
{
    return m_reel;
}
QPointF ControlHost::origin() const
{
    return m_origin;
}
int ControlHost::tickCount() const
{
    return m_ticks;
}

ColorWheelController *ControlHost::colorWheel() const
{
    return m_color;
}

HubPadController *ControlHost::hubPad() const
{
    return m_pad;
}

MusicController *ControlHost::music() const
{
    return m_dial || m_reel ? nullptr : m_music.data();
}

QObject *ControlHost::mediaSource() const
{
    return m_mediaSource;
}

void ControlHost::setMediaSource(QObject *source)
{
    if (source == m_mediaSource) {
        return;
    }
    m_mediaSource = source;
    if (m_music) {
        m_music->setSource(source);
    }
    Q_EMIT mediaSourceChanged();
}

CalendarController *ControlHost::calendar() const
{
    return m_cal;
}

QObject *ControlHost::calendarSource() const
{
    return m_calendarSource;
}

void ControlHost::setCalendarSource(QObject *source)
{
    if (source == m_calendarSource) {
        return;
    }
    m_calendarSource = source;
    Q_EMIT calendarSourceChanged(); // an open calendar keeps the one it opened with
}

PullController *ControlHost::pullSlice() const
{
    return m_pull;
}

void ControlHost::turnPie()
{
    // The rotating pull (maintainer, 2026-12-10): the pie turns so the pulled
    // slice points at the pointer. Not for a trigger, which has no direction.
    // An engine before tick-tock-pie-engine#104 has no turn: the slice stays.
    if (!m_pull || m_triggerPull || !m_pie || !m_pull->model().active()
        || m_pie->metaObject()->indexOfMethod("setPullAngle(int,double)") < 0) {
        return;
    }
    bool turned = false;
    QMetaObject::invokeMethod(m_pie, "setPullAngle", Q_RETURN_ARG(bool, turned), Q_ARG(int, m_pull->index()), Q_ARG(qreal, m_pull->direction()));
}

void ControlHost::dropPull(bool springBack)
{
    // Let go, if it was not: a cancelled pull springs back, and its pulses and
    // its sound end here, not when it is gone.
    if (m_pull && m_pull->held()) {
        m_pull->release();
    }
    // The pie turns back (the engine eases it); harmless if it never turned.
    if (m_pull && m_pie && m_pie->metaObject()->indexOfMethod("endPull()") >= 0) {
        QMetaObject::invokeMethod(m_pie, "endPull");
    }
    m_pulling = false;
    m_triggerPull = false;
    m_easedTo.reset();
    m_letGo.stop();
    if (!m_pull) {
        return;
    }
    QPointer<PullController> pull = m_pull;
    if (springBack) {
        // Drawn while it springs back, unless a new pull replaces it.
        QTimer::singleShot(pullSpringBackMs, this, [this, pull] {
            if (pull && m_pull == pull) {
                m_pull = nullptr;
                pull->deleteLater();
                Q_EMIT changed();
            }
        });
        return;
    }
    m_pull = nullptr;
    pull->deleteLater();
}

QVariantMap ControlHost::aimedPullSlice(QVariantMap *level) const
{
    const QVariantList levels = m_pie && !controlActive() && m_pie->property("open").toBool() ? m_pie->property("levels").toList() : QVariantList();
    const QVariantMap lv = levels.isEmpty() ? QVariantMap() : levels.last().toMap();
    const int aimed = lv.value(QStringLiteral("aimedIndex"), -1).toInt();
    if (level) {
        *level = lv;
    }
    if (aimed < 0 || lv.value(QStringLiteral("form")).toInt() == formList) {
        return {};
    }
    for (const QVariant &v : lv.value(QStringLiteral("slices")).toList()) {
        const QVariantMap s = v.toMap();
        if (s.value(QStringLiteral("index")).toInt() == aimed) {
            if (s.value(QStringLiteral("control")).toString() == QLatin1String("pull") && s.value(QStringLiteral("enabled")).toBool()) {
                return s;
            }
            break;
        }
    }
    return {};
}

bool ControlHost::pullAimed() const
{
    return !aimedPullSlice().isEmpty();
}

bool ControlHost::watchPull(QPointF p, bool byTrigger)
{
    if (m_pulling) {
        return false;
    }
    const bool held = m_pie && m_pie->property("held").toBool();
    QVariantMap lv;
    const QVariantMap slice = (held || byTrigger) ? aimedPullSlice(&lv) : QVariantMap();
    const int aimed = slice.value(QStringLiteral("index"), -1).toInt();
    if (slice.isEmpty()) {
        if (m_pull && m_pull->held()) {
            dropPull();
        }
        return false;
    }
    if (m_pull && m_pull->held() && m_pull->index() == aimed) {
        return true; // already watching it
    }
    // Held on a pull slice: grabbed here (or at the rim, if inside it). It is
    // pulled once the pointer moves outward past the grab. A trigger grabs
    // it at the rim.
    if (byTrigger) {
        p = QPointF(lv.value(QStringLiteral("x")).toDouble() + m_origin.x(), lv.value(QStringLiteral("y")).toDouble() + m_origin.y());
    }
    if (m_pull) {
        m_pull->deleteLater();
    }
    m_pull = makePull(lv, slice, p);
    Q_EMIT changed();
    return true;
}

PullController *ControlHost::makePull(const QVariantMap &lv, const QVariantMap &slice, QPointF grabbedAt)
{
    const QPointF c(lv.value(QStringLiteral("x")).toDouble() + m_origin.x(), lv.value(QStringLiteral("y")).toDouble() + m_origin.y());
    // The slice as it lies unturned: a pie still turning back from an earlier
    // pull draws its slices turned (levels[].rotation, pie-engine#104).
    const double turn = lv.value(QStringLiteral("rotation")).toDouble();
    const double angle = slice.value(QStringLiteral("center")).toDouble() - turn;
    const double rim = lv.value(QStringLiteral("radius")).toDouble();
    const double zoom = m_pie->property("zoom").toDouble();
    // The pull goes in any direction (the ring turns the slice toward the
    // pointer), so the farthest the pointer gets from the centre is the
    // screen corner farthest from it. The engine keeps room for the whole
    // notch in at least one direction round pies, fans and hollow rings
    // (pie-engine#104, #123): there this changes nothing. A child ring is
    // centred on its pie and from about zoom 2 on a small screen it is too
    // large for that, so there the notch comes in to that corner.
    const QRectF screen = m_pie->property("screen").toRectF();
    double reach = 0;
    if (!screen.isEmpty()) {
        reach = std::hypot(std::max(c.x() - screen.left(), screen.right() - c.x()), std::max(c.y() - screen.top(), screen.bottom() - c.y()));
    }
    ticktock::controls::PullModel model(pt(c.x(), c.y()), angle, rim, zoom, pt(grabbedAt.x(), grabbedAt.y()), reach);
    model.setHaptics(m_haptics);
    auto *pull = new PullController(slice.value(QStringLiteral("index")).toInt(), slice.value(QStringLiteral("label")).toString(),
                                    slice.value(QStringLiteral("from")).toDouble() - turn, slice.value(QStringLiteral("to")).toDouble() - turn,
                                    lv.value(QStringLiteral("innerRadius")).toDouble(), std::move(model), this);
    connect(pull, &PullController::pulsed, this, [this](double strength) {
        Q_EMIT pulsed(QStringLiteral("pull"), strength);
    });
    connect(pull, &PullController::clicked, this, [this] {
        ++m_ticks;
        qCDebug(lcControls) << "pull locked";
        Q_EMIT ticked(QStringLiteral("pull"), 1);
    });
    return pull;
}

void ControlHost::followPull(const QVariantList &levels)
{
    if (!m_pull || !m_pull->held() || levels.isEmpty()) {
        return;
    }
    const QVariantMap lv = levels.last().toMap();
    const QPointF c(lv.value(QStringLiteral("x")).toDouble() + m_origin.x(), lv.value(QStringLiteral("y")).toDouble() + m_origin.y());
    const double rim = lv.value(QStringLiteral("radius")).toDouble();
    if (QLineF(c, m_pull->center()).length() < 1e-6 && std::abs(rim - m_pull->rim()) < 1e-6) {
        return; // only turned, or nothing changed
    }
    QVariantMap slice;
    if (lv.value(QStringLiteral("form")).toInt() != formList) {
        for (const QVariant &v : lv.value(QStringLiteral("slices")).toList()) {
            const QVariantMap s = v.toMap();
            if (s.value(QStringLiteral("index")).toInt() == m_pull->index()) {
                if (s.value(QStringLiteral("control")).toString() == QLatin1String("pull") && s.value(QStringLiteral("enabled")).toBool()) {
                    slice = s;
                }
                break;
            }
        }
    }
    if (slice.isEmpty()) {
        dropPull(m_pulling); // the slice is gone: it springs back
        Q_EMIT changed();
        return;
    }
    // Where the pointer is (a pull under way follows it), or how far the
    // trigger is in, measured on the old level.
    const ticktock::controls::PullModel &was = m_pull->model();
    const bool pulled = was.active();
    const ticktock::controls::Point pointer = ticktock::controls::pointAt(pt(m_pull->center().x(), m_pull->center().y()), was.direction(), was.grab() + was.stretch());
    const double amount = was.locked() ? 1 : (was.notch() > 0 ? std::min(1.0, was.stretch() / was.notch()) : 0);
    qCDebug(lcControls) << "pull measured again" << m_pull->label() << "rim" << m_pull->rim() << "to" << rim;
    m_pull->deleteLater();
    // Grabbed at the new rim: the reach and the notch are the new zoom's.
    m_pull = makePull(lv, slice, c);
    if (m_triggerPull) {
        moveTriggerPull(amount);
    } else if (pulled) {
        m_pull->move(QPointF(pointer.x, pointer.y)); // past the new notch already: it snaps
        // The new level is turned as the old one was; the pie turns the slice
        // to the pointer again once this change is through.
        QTimer::singleShot(0, this, [this, pull = QPointer<PullController>(m_pull)] {
            if (pull && m_pull == pull) {
                turnPie();
            }
        });
    }
    Q_EMIT changed();
}

void ControlHost::finishPull(bool pointer)
{
    const int index = m_pull->index();
    m_letGo.stop();
    m_easedTo.reset();
    if (m_pull->release() == ticktock::controls::PullModel::Outcome::Confirm) {
        // Let go at the notch: the action runs and the pie closes (rule 2.14).
        qCDebug(lcControls) << "pull confirmed" << m_pull->label();
        dropPull();
        bool done = false;
        QMetaObject::invokeMethod(m_pie, "confirmPull", Q_RETURN_ARG(bool, done), Q_ARG(int, index));
        Q_EMIT changed();
        return;
    }
    // Let go early: it springs back and nothing happens. After a pointer, the
    // pie takes the release on the slice itself, which only aims it, so it
    // stays open whatever lies under the pointer.
    qCDebug(lcControls) << "pull cancelled" << m_pull->label();
    const double mid = (m_pull->innerRadius() + m_pull->rim()) / 2;
    const ticktock::controls::Point on = ticktock::controls::pointAt(pt(m_pull->center().x(), m_pull->center().y()), m_pull->angle(), mid);
    dropPull(true);
    Q_EMIT changed();
    if (pointer) {
        QMetaObject::invokeMethod(m_pie, "pointerReleased", Q_ARG(qreal, on.x), Q_ARG(qreal, on.y));
    }
}

void ControlHost::moveTriggerPull(double amount)
{
    const ticktock::controls::Point at =
        ticktock::controls::pointAt(pt(m_pull->center().x(), m_pull->center().y()), m_pull->angle(), m_pull->grab() + amount * m_pull->notch());
    m_pull->move(QPointF(at.x, at.y));
}

void ControlHost::clearControl(bool fold)
{
    endSlide();
    m_pressedOnBack = false;
    if (m_backAimed || m_backPressed) {
        m_backAimed = m_backPressed = false;
        Q_EMIT backHighlightChanged();
    }
    QObject *open = m_dial ? static_cast<QObject *>(m_dial.data())
        : m_reel           ? static_cast<QObject *>(m_reel.data())
        : m_color          ? static_cast<QObject *>(m_color.data())
        : m_pad            ? static_cast<QObject *>(m_pad.data())
        : m_cal            ? static_cast<QObject *>(m_cal.data())
                           : static_cast<QObject *>(m_music.data());
    const QString type = m_type;
    const QPointF shift = m_music ? m_musicShift : m_shift;
    m_shift = {};
    m_musicShift = {};
    if (m_music) {
        m_music->disconnect(this); // it may still hear from its player while it folds
        m_music->finish();
        if (open != m_music) { // under its dial or reel, which folds
            if (fold) {
                drop(m_music); // its own view may still be fading out
            } else {
                delete m_music.data();
            }
        }
        m_music = nullptr;
        m_morePlayers.clear();
    }
    m_zoomAnim.stop();
    m_zoomSettle.stop();
    m_key.clear();
    m_type.clear();
    m_title.clear();
    m_pointerDown = false;
    m_aimAngle.reset(); // audit CT-32
    if (m_dial) {
        m_dial->stop(); // a fling ends with the dial
    }
    m_dial = nullptr;
    m_reel = nullptr;
    m_color = nullptr;
    m_pad = nullptr;
    m_cal = nullptr;
    if (fold && open) {
        letGo(open, type, shift);
        return;
    }
    if (open) {
        delete open; // at once: its binding may be going
    }
    if (m_closing) {
        if (fold) {
            drop(m_closing);
        } else {
            delete m_closing.data();
        }
        m_closing = nullptr;
        m_closingType.clear();
        m_foldTimeout.stop();
        Q_EMIT closingChanged();
    }
}

void ControlHost::letGo(QObject *control, const QString &type, const QPointF &shift)
{
    // The one before, if still going, is dropped now. Deleted later: the call
    // that closed it may be on the stack.
    if (m_closing) {
        drop(m_closing);
    }
    m_closing = control;
    m_closingType = type;
    // It goes where and as large as it was drawn, whatever opens next.
    m_closingScale = shownScale();
    m_closingOffset = shownOffset();
    m_closingShift = (m_laid.center + shift - m_shown.center) / m_closingScale;
    m_foldTimeout.start();
    Q_EMIT closingChanged();
}

void ControlHost::settleMorph()
{
    // With an engine that has no morph there is nothing to settle.
    if (controlActive() && m_pie && m_pie->metaObject()->indexOfMethod("settleControl()") >= 0) {
        QMetaObject::invokeMethod(m_pie, "settleControl");
    }
}

void ControlHost::drop(QObject *control)
{
    if (qobject_cast<MusicController *>(control)) {
        // Its view reads it to the end, and goes in the next turns of the
        // event loop: this one a moment after (or with this host). The other
        // views read theirs null-safe.
        QTimer::singleShot(dropMs, control, &QObject::deleteLater);
        return;
    }
    control->deleteLater();
}

void ControlHost::folded()
{
    if (!m_closing) {
        return;
    }
    drop(m_closing);
    m_closing = nullptr;
    m_closingType.clear();
    m_foldTimeout.stop();
    Q_EMIT closingChanged();
}

QObject *ControlHost::closing() const
{
    return m_closing;
}

QString ControlHost::closingType() const
{
    return m_closingType;
}

QPointF ControlHost::shift() const
{
    return m_shift;
}

QPointF ControlHost::closingShift() const
{
    return m_closingShift;
}

void ControlHost::syncFromPie()
{
    if (m_syncing) {
        return;
    }
    m_syncing = true;
    const QVariantList levels = m_pie ? m_pie->property("levels").toList() : QVariantList();
    const bool active = m_pie && m_pie->property("controlActive").toBool() && !levels.isEmpty();
    const QRectF screen = m_pie ? m_pie->property("screen").toRectF() : QRectF();
    m_origin = screen.topLeft();

    if ((!m_pie || !m_pie->property("open").toBool() || active) && m_pull && m_pull->held()) {
        dropPull(); // the pie closed or changed under the pull
    } else if (m_pull && m_pull->held()) {
        followPull(levels); // laid out again under it: a zoom, say
    }
    if (!active) {
        if (!m_type.isEmpty()) {
            qCDebug(lcControls) << "control closed" << m_type;
            clearControl();
        }
    } else {
        const QVariantMap lv = levels.last().toMap();
        const int form = lv.value(QStringLiteral("form")).toInt();
        const QVariantMap control = lv.value(QStringLiteral("control")).toMap();
        const QString key = QString::number(levels.size()) + QLatin1Char('/') + lv.value(QStringLiteral("path")).toStringList().join(QLatin1Char('/'));
        const bool opening = key != m_key;
        if (opening) {
            clearControl();
            m_key = key;
            m_title = lv.value(QStringLiteral("label")).toString();
            if (form == formReel) {
                QList<ReelController::Entry> entries;
                for (const QVariant &v : lv.value(QStringLiteral("slices")).toList()) {
                    const QVariantMap s = v.toMap();
                    entries << ReelController::Entry{s.value(QStringLiteral("label")).toString(), s.value(QStringLiteral("icon")).toString(),
                                                     s.value(QStringLiteral("enabled")).toBool(), s.value(QStringLiteral("index")).toInt(),
                                                     s.value(QStringLiteral("description")).toString()};
                }
                // A reel slice may keep its items' order (args.order "kept":
                // the clipboard history, newest first); the rest go A to Z.
                const bool kept = control.value(QStringLiteral("args")).toMap().value(QStringLiteral("order")).toString() == QLatin1String("kept");
                openReel(entries, m_title, kept ? ticktock::controls::ReelOrder::Kept : ticktock::controls::ReelOrder::AToZ);
                m_reel->setHasMore(m_moreEnabled);
                // Back from a submenu returns to its name (rule 2.7).
                if (const int aimed = lv.value(QStringLiteral("aimedIndex")).toInt(); aimed >= 0) {
                    m_reel->model().showMenuIndex(std::size_t(aimed));
                }
                m_aimAngle.reset(); // the stick's last angle was the pie's (audit CT-32)
            } else if (form == formControl) {
                m_type = control.value(QStringLiteral("type")).toString();
                m_aimAngle.reset(); // the stick's last angle was the pie's (audit CT-32)
                if (m_type == QLatin1String("dial") || m_type == QLatin1String("detent-dial")) {
                    openDial(m_type, control.value(QStringLiteral("binding")).toString(), m_title);
                }
                if (m_type == QLatin1String("music")) {
                    openMusic();
                }
                if (m_type == QLatin1String("color-wheel")) {
                    m_color = new ColorWheelController(find(control.value(QStringLiteral("binding")).toString()), m_title, this);
                    connect(m_color, &ColorWheelController::ticked, this, [this](int d) {
                        ++m_ticks;
                        Q_EMIT ticked(QStringLiteral("color-wheel"), d);
                    });
                }
                if (m_type == QLatin1String("hub-pad")) {
                    m_pad = new HubPadController(find(control.value(QStringLiteral("binding")).toString()), m_title, this);
                    connect(m_pad, &HubPadController::ticked, this, [this](int d) {
                        ++m_ticks;
                        Q_EMIT ticked(QStringLiteral("hub-pad"), d);
                    });
                }
                if (m_type == QLatin1String("calendar")) {
                    // args.plugins: the event plugins, comma separated (optional).
                    const QStringList plugins = control.value(QStringLiteral("args")).toMap().value(QStringLiteral("plugins")).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
                    m_cal = new CalendarController(m_calendarSource, plugins, m_title, this);
                    connect(m_cal, &CalendarController::ticked, this, [this](int d) {
                        ++m_ticks;
                        Q_EMIT ticked(QStringLiteral("calendar"), d);
                    });
                }
                // A control type this host does not know (a newer menu): its
                // name and Back (ControlLayer).
            }
            qCDebug(lcControls) << "control opened" << m_type << m_title;
            folded(); // one control in the pie's place: the last one stops folding
        }
        Placed placed = pieGeometry(lv);
        if (opening && m_music) {
            // It says what its orbits need before it is placed.
            m_music->setGeometry(placed.center, placed.radius, placed.zoom);
            askForRoom();
            placed = pieGeometry(lv);
        }
        const QPointF c = placed.center;
        place(placed, opening);
        if (opening) {
            m_openedFrom = levels.size() >= 2 ? levels.at(levels.size() - 2).toMap() : QVariantMap();
        }
        if (opening && levels.size() >= 2) {
            // The pie it replaced: near a screen edge the engine moved the
            // control off its place, so it stays whole (open point 11).
            const QVariantMap &from = m_openedFrom;
            m_shift = QPointF(from.value(QStringLiteral("x")).toDouble() + m_origin.x() - c.x(), from.value(QStringLiteral("y")).toDouble() + m_origin.y() - c.y());
            m_musicShift = m_shift;
        }
    }
    if (!levels.isEmpty()) {
        syncFlips(levels.last().toMap());
    }
    m_syncing = false;
    Q_EMIT changed();
}

void ControlHost::openDial(const QString &type, const QString &bindingId, const QString &title)
{
    // The detent dial (rule 2.11) is the dial in detent mode.
    m_type = type;
    m_dial = new DialController(find(bindingId), bindingId, title, type == QLatin1String("detent-dial"), this);
    applyFlingInput();
    connect(m_dial, &DialController::ticked, this, [this, type](int d) {
        ++m_ticks;
        Q_EMIT ticked(type, d);
    });
}

void ControlHost::openReel(const QList<ReelController::Entry> &entries, const QString &title, ticktock::controls::ReelOrder order)
{
    m_type = QStringLiteral("reel");
    m_reel = new ReelController(entries, title, this, order);
    applyFlingInput();
    connect(m_reel, &ReelController::ticked, this, [this](int d) {
        ++m_ticks;
        Q_EMIT ticked(QStringLiteral("reel"), d);
    });
}

void ControlHost::openMusic()
{
    m_music = new MusicController(m_mediaSource, m_title, this);
    applyFlingInput();
    connect(m_music, &MusicController::ticked, this, [this](int d) {
        ++m_ticks;
        Q_EMIT ticked(QStringLiteral("music"), d);
    });
    // Its volume steps tick as every volume does (maintainer, 2026-12-17).
    connect(m_music, &MusicController::volumeTicked, this, [this](int d) {
        ++m_ticks;
        Q_EMIT ticked(QStringLiteral("music-volume"), d);
    });
    connect(m_music, &MusicController::flipped, this, [this](bool on) {
        Q_EMIT flipped(QStringLiteral("music"), on);
    });
    // Back, or the last player has gone: from its dial or reel too.
    connect(m_music, &MusicController::backRequested, this, [this] {
        invokePie("back");
    });
    connect(m_music, &MusicController::closeRequested, this, [this] {
        invokePie("done");
    });
    connect(m_music, &MusicController::volumeRequested, this, &ControlHost::openMusicVolume);
    connect(m_music, &MusicController::morePlayersRequested, this, &ControlHost::openMorePlayers);
    connect(m_music, &MusicController::roomChanged, this, &ControlHost::askForRoom);
    connect(m_music, &MusicController::changed, this, [this] {
        if (m_reel && !m_syncing) {
            openMorePlayers(); // a player came or went
        }
    });
}

void ControlHost::askForRoom()
{
    if (!m_music || !m_pie || m_music->zoom() <= 0 || m_pie->metaObject()->indexOfProperty("controlRoom") < 0) {
        return;
    }
    // At zoom 1, in quarters of a pixel: a zoom alone asks for nothing new.
    const QRectF r = m_music->room();
    const auto up = [z = m_music->zoom()](double v) {
        return std::ceil(v / z * 4 - 1e-6) / 4;
    };
    m_pie->setProperty("controlRoom", QRectF(QPointF(-up(-r.left()), -up(-r.top())), QPointF(up(r.right()), up(r.bottom()))));
}

void ControlHost::openMusicVolume()
{
    if (!music()) {
        return;
    }
    m_music->pointerCancelled();
    m_title = tr("Volume");
    openDial(QStringLiteral("dial"), QStringLiteral("media-volume"), m_title);
    placeInner();
}

void ControlHost::openMorePlayers()
{
    if (!m_music || m_dial) {
        return;
    }
    const QVariantList players = m_music->morePlayers();
    QList<ReelController::Entry> entries;
    QStringList ids;
    int chosen = -1;
    for (const QVariant &p : players) {
        const QVariantMap m = p.toMap();
        chosen = m.value(QStringLiteral("current")).toBool() ? int(ids.size()) : chosen;
        entries << ReelController::Entry{m.value(QStringLiteral("name")).toString(), m.value(QStringLiteral("icon")).toString(), true, int(ids.size())};
        ids << m.value(QStringLiteral("id")).toString();
    }
    if (m_reel && ids == m_morePlayers) {
        return;
    }
    if (entries.isEmpty()) {
        closeInner(); // they all have a pill again
        return;
    }
    if (m_reel) {
        endSlide();
        m_reel->deleteLater();
    } else {
        m_music->pointerCancelled();
    }
    m_morePlayers = ids;
    m_title = tr("More players");
    openReel(entries, m_title);
    m_reel->setChooses(true);
    if (chosen >= 0) {
        m_reel->model().showMenuIndex(std::size_t(chosen));
    }
    placeInner();
}

void ControlHost::placeInner()
{
    m_pointerDown = false;
    m_aimAngle.reset();
    m_shift = {}; // it is where the music control is: nothing glides in
    settleZoom(true);
    Q_EMIT changed();
}

void ControlHost::closeInner()
{
    endSlide();
    // Kept a moment as closing(), so its view fades out over the music control.
    if (m_dial) {
        m_dial->stop();
    }
    QObject *inner = m_dial ? static_cast<QObject *>(m_dial.data()) : m_reel.data();
    m_dial = nullptr;
    m_reel = nullptr;
    if (inner) {
        letGo(inner, m_type, {});
    }
    m_morePlayers.clear();
    m_pressedOnBack = false;
    if (m_backAimed || m_backPressed) {
        m_backAimed = m_backPressed = false;
        Q_EMIT backHighlightChanged();
    }
    m_type = QStringLiteral("music");
    m_title = m_music->title();
    placeInner();
}

bool ControlHost::pieHasControlZoom() const
{
    return m_pie && m_pie->metaObject()->indexOfProperty("separateControlZoom") >= 0
        && m_pie->metaObject()->indexOfSignal("controlGeometryChanged()") >= 0;
}

ControlHost::Placed ControlHost::pieGeometry(const QVariantMap &level) const
{
    if (pieHasControlZoom()) {
        return {m_pie->property("controlCenter").toPointF() + m_origin, m_pie->property("controlHubRadius").toDouble(),
                m_pie->property("controlRadius").toDouble(), m_pie->property("controlZoom").toDouble()};
    }
    return {QPointF(level.value(QStringLiteral("x")).toDouble(), level.value(QStringLiteral("y")).toDouble()) + m_origin,
            level.value(QStringLiteral("hubRadius")).toDouble(), level.value(QStringLiteral("radius")).toDouble(), m_pie->property("zoom").toDouble()};
}

void ControlHost::syncControlGeometry()
{
    if (m_syncing || !m_pie || (!m_dial && !m_reel && !m_color && !m_pad && !m_music && !m_cal)) {
        return;
    }
    // With the control closed the pie says no size, before changed() says it
    // closed: it folds from where it is drawn.
    if (const Placed to = pieGeometry({}); to.radius > 0) {
        place(to, false);
    }
}

void ControlHost::place(const Placed &to, bool opening)
{
    if (!opening && to == m_target) {
        return;
    }
    m_target = to;
    if (opening || m_zoomMs <= 0) {
        m_zoomAnim.stop();
        m_shown = to;
        settleZoom(opening);
        return;
    }
    // From wherever it is drawn now: a quick notch takes over in mid-ease.
    m_zoomSettle.stop();
    m_zoomAnim.stop();
    m_from = m_shown;
    m_zoomAnim.setDuration(m_zoomMs);
    m_zoomAnim.start();
}

void ControlHost::settleZoom(bool opening)
{
    m_zoomSettle.stop();
    if (m_pointerDown && !opening) {
        m_zoomSettle.start(); // not under a drag
        Q_EMIT shownChanged();
        return;
    }
    m_laid = m_shown;
    const ticktock::controls::Point c = pt(m_laid.center.x(), m_laid.center.y());
    if (m_dial) {
        m_dial->model().setGeometry(c, m_laid.hub, m_laid.radius, m_laid.zoom);
    }
    if (m_reel) {
        m_reel->model().setGeometry(c, m_laid.hub, m_laid.radius, m_laid.zoom);
    }
    if (m_color) {
        m_color->model().setGeometry(c, m_laid.hub, m_laid.radius, m_laid.zoom);
    }
    if (m_pad) {
        m_pad->model().setGeometry(c, m_laid.hub, m_laid.radius, m_laid.zoom);
    }
    if (m_cal) {
        m_cal->model().setGeometry(c, m_laid.hub, m_laid.radius, m_laid.zoom);
    }
    if (m_music) { // under its dial or reel too
        m_music->setGeometry(m_laid.center, m_laid.radius, m_laid.zoom);
    }
    Q_EMIT shownChanged();
}

qreal ControlHost::shownScale() const
{
    return m_laid.radius > 0 && m_shown.radius > 0 ? m_shown.radius / m_laid.radius : 1;
}

QPointF ControlHost::shownOffset() const
{
    return m_shown.center - m_laid.center * shownScale();
}

ticktock::controls::Point ControlHost::laid(qreal x, qreal y) const
{
    const QPointF p = (QPointF(x, y) - shownOffset()) / shownScale();
    return pt(p.x(), p.y());
}

void ControlHost::setZoomMs(int ms)
{
    if (ms != m_zoomMs) {
        m_zoomMs = std::max(0, ms);
        Q_EMIT zoomMotionChanged();
    }
}

void ControlHost::setZoomCurve(const QVariantList &curve)
{
    if (curve == m_zoomCurve) {
        return;
    }
    m_zoomCurve = curve;
    QEasingCurve easing(QEasingCurve::OutCubic);
    if (curve.size() >= 6 && curve.size() % 6 == 0) {
        easing = QEasingCurve(QEasingCurve::BezierSpline);
        for (qsizetype i = 0; i < curve.size(); i += 6) {
            const auto at = [&](qsizetype k) {
                return curve.at(i + k).toDouble();
            };
            easing.addCubicBezierSegment({at(0), at(1)}, {at(2), at(3)}, {at(4), at(5)});
        }
    }
    m_zoomAnim.setEasingCurve(easing);
    Q_EMIT zoomMotionChanged();
}

void ControlHost::syncFlips(const QVariantMap &level)
{
    // Flip slices show their bound value (rule 2.12), whatever changed it.
    const QStringList path = level.value(QStringLiteral("path")).toStringList();
    for (const QVariant &v : level.value(QStringLiteral("slices")).toList()) {
        const QVariantMap s = v.toMap();
        if (!s.value(QStringLiteral("flip")).toBool()) {
            continue;
        }
        bool viaToggle = false;
        ObjectBinding *b = toggleBinding(s.value(QStringLiteral("binding")).toString(), &viaToggle);
        if (!b || !b->available()) {
            continue;
        }
        const bool on = viaToggle || b->description().hasToggle ? b->toggled() : b->value() != b->description().minimum;
        if (on != s.value(QStringLiteral("checked")).toBool()) {
            QMetaObject::invokeMethod(m_pie, "setChecked", Q_ARG(QStringList, path + QStringList{s.value(QStringLiteral("id")).toString()}), Q_ARG(bool, on));
        }
    }
}

void ControlHost::onToggled(const QStringList &path, bool checked, const QString &bindingId, const QString &actionType, const QVariantMap &actionArgs)
{
    bool viaToggle = false;
    ObjectBinding *b = toggleBinding(bindingId, &viaToggle);
    qCDebug(lcControls) << "flip" << path << checked << bindingId << (b ? "bound" : "unbound");
    if (!b) {
        Q_EMIT unboundToggled(path, checked, actionType, actionArgs);
        return;
    }
    if (viaToggle || b->description().hasToggle) {
        b->requestToggled(checked);
    } else {
        // A plain value as a switch: on is its maximum, off its minimum.
        b->requestValue(checked ? b->description().maximum : b->description().minimum);
    }
}

void ControlHost::invokePie(const char *method)
{
    if (m_pie) {
        QMetaObject::invokeMethod(m_pie, method);
    }
}

bool ControlHost::overReelHub(qreal x, qreal y) const
{
    const ticktock::controls::Point p = laid(x, y);
    return QLineF(m_reel->center(), QPointF(p.x, p.y)).length() <= m_reel->hubRadius();
}

void ControlHost::activationHeld(bool held)
{
    if (m_reel) {
        m_reel->setHubHeld(held && !m_ownsPointer);
    }
}

void ControlHost::setOwnsPointer(bool owns)
{
    if (owns != m_ownsPointer) {
        m_ownsPointer = owns;
        Q_EMIT ownsPointerChanged();
    }
}

void ControlHost::endSlide()
{
    if (!m_ownsPointer) {
        return;
    }
    setOwnsPointer(false);
    m_pointerDown = false;
    if (m_reel) {
        m_reel->model().cancel();
        m_reel->animate();
    }
}

void ControlHost::trackBack(qreal x, qreal y, bool press, bool release)
{
    std::optional<ticktock::controls::Point> at;
    double radius = 0;
    if (m_dial) {
        at = m_dial->model().backCenter();
        radius = m_dial->model().backRadius();
    } else if (m_color) {
        at = m_color->model().backCenter();
        radius = m_color->model().backRadius();
    } else if (m_pad) {
        at = m_pad->model().backCenter();
        radius = m_pad->model().backRadius();
    } else if (m_cal) {
        at = m_cal->model().backCenter();
        radius = m_cal->model().backRadius();
    }
    const ticktock::controls::Point p = laid(x, y);
    const bool over = at && std::hypot(p.x - at->x, p.y - at->y) <= radius;
    if (press) {
        m_pressedOnBack = over;
    }
    const bool aimed = over && (!m_pointerDown || m_pressedOnBack || press);
    const bool pressed = over && m_pressedOnBack && !release;
    if (release || !at) {
        m_pressedOnBack = false;
    }
    if (aimed != m_backAimed || pressed != m_backPressed) {
        m_backAimed = aimed;
        m_backPressed = pressed;
        Q_EMIT backHighlightChanged();
    }
}

void ControlHost::pointerMoved(qreal x, qreal y)
{
    trackBack(x, y, false, false);
    if (m_pad && m_pointerDown) {
        m_pad->model().move(laid(x, y));
    } else if (m_cal) {
        if (m_pointerDown) {
            m_cal->model().move(laid(x, y));
        }
    } else if (m_color && m_pointerDown) {
        m_color->model().move(laid(x, y));
    } else if (m_dial && m_pointerDown) {
        m_dial->model().move(laid(x, y), m_dial->now());
    } else if (m_reel && m_ownsPointer) {
        // Sliding round the letters: over the hub, Back, a name or outside
        // the pie, the pointer only turns the reel.
        const bool slid = m_reel->scrubbing();
        m_reel->model().move(laid(x, y), m_reel->now());
        if (m_reel->scrubbing() && !slid) {
            qCDebug(lcControls) << "reel slide starts at" << m_reel->aimedLetterText();
        }
        m_reel->animate(); // a step glides on the frame clock
    } else if (m_reel) {
        // The hub's hover highlight: only an unpressed move starts it (a
        // finger moves only while down), a drag off the hub ends it.
        const bool over = overReelHub(x, y);
        if (!over) {
            m_reel->setHubHeld(false);
        }
        m_reel->setHubHovered(over && (!m_pointerDown || m_reel->hubHovered()));
        if (m_pointerDown) {
            m_reel->model().move(laid(x, y), m_reel->now());
        } else {
            m_reel->model().hover(laid(x, y)); // aims a letter on the band
        }
    } else if (m_music) {
        const ticktock::controls::Point p = laid(x, y);
        m_music->pointerMoved(p.x, p.y);
    } else if (!controlActive() && m_pie) {
        if (m_triggerPull) {
            return; // the trigger is pulling: the pointer waits
        }
        if (m_pull && m_pull->held()) {
            m_pull->move(QPointF(x, y));
            if (m_pull->model().active()) {
                turnPie();
                if (!m_pulling) {
                    m_pulling = true;
                    qCDebug(lcControls) << "pull" << m_pull->label();
                    Q_EMIT changed();
                }
                return; // the slice is held: the pie does not see the pointer
            }
            if (m_pulling) {
                // Back inside the grab: the slice is let go, the pointer is the pie's again.
                dropPull(true);
                Q_EMIT changed();
            }
        }
        QMetaObject::invokeMethod(m_pie, "pointerMoved", Q_ARG(qreal, x), Q_ARG(qreal, y));
        watchPull(QPointF(x, y));
    }
}

void ControlHost::pointerPressed(qreal x, qreal y)
{
    if (m_ownsPointer) {
        return; // another button or finger
    }
    settleMorph();
    trackBack(x, y, true, false);
    if (m_pad) {
        m_pointerDown = true;
        m_pad->model().press(laid(x, y));
    } else if (m_cal) {
        m_pointerDown = true;
        m_cal->model().press(laid(x, y));
    } else if (m_color) {
        m_pointerDown = true;
        m_color->model().press(laid(x, y));
    } else if (m_dial) {
        m_pointerDown = true;
        m_dial->model().press(laid(x, y), m_dial->now());
    } else if (m_reel) {
        m_pointerDown = true;
        m_reel->setHubHeld(overReelHub(x, y));
        m_reel->model().press(laid(x, y), m_reel->now());
        setOwnsPointer(m_reel->model().bandHeld());
        if (m_ownsPointer) {
            m_reel->setHubHovered(false);
        }
    } else if (m_music) {
        m_pointerDown = true;
        const ticktock::controls::Point p = laid(x, y);
        m_music->pointerPressed(p.x, p.y);
    } else if (!controlActive() && m_pie) {
        QMetaObject::invokeMethod(m_pie, "pointerPressed", Q_ARG(qreal, x), Q_ARG(qreal, y));
        watchPull(QPointF(x, y));
    }
}

void ControlHost::pointerReleased(qreal x, qreal y)
{
    trackBack(x, y, false, true);
    if (m_pad) {
        const bool wasDown = m_pointerDown;
        m_pointerDown = false;
        if (!wasDown) {
            return;
        }
        const std::optional<std::size_t> preset = m_pad->model().pressedPreset();
        switch (m_pad->model().release(laid(x, y))) {
        case ticktock::controls::HubPadModel::Outcome::Back:
            back();
            break;
        case ticktock::controls::HubPadModel::Outcome::Preset:
            Q_EMIT m_pad->presetApplied(int(preset.value_or(0)));
            break;
        case ticktock::controls::HubPadModel::Outcome::None:
            break;
        }
        return;
    }
    if (m_cal) {
        const bool wasDown = m_pointerDown;
        m_pointerDown = false;
        // Not the release of the press that opened it.
        if (wasDown && m_cal->model().release(laid(x, y)) == ticktock::controls::CalendarModel::Outcome::Back) {
            back();
        }
        return;
    }
    if (m_color) {
        const bool wasDown = m_pointerDown;
        m_pointerDown = false;
        if (wasDown && m_color->model().release(laid(x, y)) == ticktock::controls::ColorWheelModel::Outcome::Back) {
            back();
        }
        return;
    }
    if (m_dial) {
        const bool wasDown = m_pointerDown;
        m_pointerDown = false;
        if (!wasDown) {
            return;
        }
        if (m_dial->model().release(laid(x, y), m_dial->now()) == ticktock::controls::DialModel::Outcome::Back) {
            back();
            return;
        }
        m_dial->animate(); // a fling carries it on
        return;
    }
    if (m_reel) {
        const bool wasDown = m_pointerDown;
        m_pointerDown = false;
        m_reel->setHubHeld(false); // a tap ended or cancelled
        if (!wasDown) {
            return; // the release of the press that opened it
        }
        const ticktock::controls::ReelModel::Outcome outcome = m_reel->model().release(laid(x, y), m_reel->now());
        if (m_ownsPointer) {
            setOwnsPointer(false);
            m_reel->animate();
            // Everything answers again, from where the pointer is now. A
            // lifted finger is nowhere: its letter stays aimed.
            if (m_input != QLatin1String("touch") && std::isfinite(x) && std::isfinite(y)) {
                m_reel->model().hover(laid(x, y));
                m_reel->setHubHovered(overReelHub(x, y));
            }
            return; // a letter at most: nothing is chosen
        }
        switch (outcome) {
        case ticktock::controls::ReelModel::Outcome::Pick:
            select();
            return;
        case ticktock::controls::ReelModel::Outcome::Back:
            back();
            return;
        case ticktock::controls::ReelModel::Outcome::More:
            more();
            return;
        case ticktock::controls::ReelModel::Outcome::Letter:
        case ticktock::controls::ReelModel::Outcome::None:
            m_reel->animate();
            return;
        }
        return;
    }
    if (m_music) {
        const bool wasDown = m_pointerDown;
        m_pointerDown = false;
        if (wasDown) { // else the release of the press that opened it
            const ticktock::controls::Point p = laid(x, y);
            m_music->pointerReleased(p.x, p.y); // may open its dial or reel, or close it
        }
        return;
    }
    if (m_triggerPull) {
        return; // the trigger is pulling
    }
    if (m_pulling && m_pull) {
        finishPull(true);
        return;
    }
    if (m_pull && m_pull->held()) {
        dropPull();
    }
    if (!controlActive() && m_pie) {
        QMetaObject::invokeMethod(m_pie, "pointerReleased", Q_ARG(qreal, x), Q_ARG(qreal, y));
    }
}

void ControlHost::pointerCancelled()
{
    trackBack(-1e9, -1e9, false, true);
    const bool wasDown = m_pointerDown;
    m_pointerDown = false;
    if (m_pad) {
        if (wasDown) {
            m_pad->model().cancel();
        }
        return;
    }
    if (m_cal) {
        if (wasDown) {
            m_cal->model().cancel();
        }
        return;
    }
    if (m_color) {
        if (wasDown) {
            m_color->model().cancel();
        }
        return;
    }
    if (m_dial) {
        if (wasDown) {
            m_dial->model().cancel();
        }
        return;
    }
    if (m_reel) {
        m_reel->setHubHeld(false);
        if (m_ownsPointer) {
            endSlide();
        } else if (wasDown) {
            m_reel->model().cancel();
            m_reel->animate();
        }
        return;
    }
    if (m_music) {
        if (wasDown) {
            m_music->pointerCancelled();
        }
        return;
    }
    if (m_triggerPull) {
        return; // the trigger is pulling
    }
    if (m_pull && (m_pulling || m_pull->held())) {
        // A held or pulled slice springs back; nothing is confirmed.
        dropPull(m_pulling);
        Q_EMIT changed();
    }
    if (!controlActive() && m_pie && m_pie->metaObject()->indexOfMethod("pointerCancelled()") >= 0) {
        QMetaObject::invokeMethod(m_pie, "pointerCancelled");
    }
}

void ControlHost::step(int delta)
{
    if (m_ownsPointer) {
        return;
    }
    settleMorph();
    if (m_pad) {
        m_pad->model().step(delta);
    } else if (m_cal) {
        m_cal->model().step(delta);
    } else if (m_color) {
        m_color->model().step(delta);
    } else if (m_dial) {
        m_dial->model().step(delta);
    } else if (m_reel) {
        m_reel->model().step(delta);
        m_reel->animate();
    } else if (m_music) {
        m_music->step(delta);
    } else if (!controlActive() && m_pie) {
        QMetaObject::invokeMethod(m_pie, "step", Q_ARG(int, delta));
    }
}

void ControlHost::select()
{
    if (m_ownsPointer) {
        return;
    }
    settleMorph();
    if (m_cal) {
        // Enter shows the aimed day's events, and again returns to the month.
        m_cal->model().toggleDay();
    } else if (m_dial || m_color || m_pad) {
        // PLACEHOLDER (open point): Enter on the dial, the color wheel or the
        // hub pad keeps the value and closes the pie, as a selection ends a control (rule 2.7).
        invokePie("done");
    } else if (m_reel) {
        // The hub picks the name at the marker (rule 2.15); during a spin it
        // stops the reel there first (maintainer decision on CT-20).
        if (m_reel->model().stopSpin()) {
            return;
        }
        if (const auto index = m_reel->model().pick(); index && m_music) {
            const QString player = m_morePlayers.value(qsizetype(*index));
            closeInner(); // first: the choice may change the pills
            m_music->choose(player);
        } else if (index) {
            QMetaObject::invokeMethod(m_pie, "chooseItem", Q_ARG(int, int(*index)));
        }
    } else if (m_music) {
        m_music->select();
    } else if (!controlActive()) {
        invokePie("select");
    }
}

void ControlHost::back()
{
    // Back closes the control and restores the previous pie (rule 2.7); on a
    // pie it goes back a level or closes (rule 1.12). From the music control's
    // dial or reel, back to it.
    if (m_music && !music()) {
        closeInner();
        return;
    }
    if (m_cal && m_cal->model().dayOpen()) {
        m_cal->model().closeDay(); // from a day's events, back to its month
        return;
    }
    invokePie("back");
}

void ControlHost::more()
{
    if (m_ownsPointer) {
        return;
    }
    settleMorph();
    if (!m_reel || !m_moreEnabled || m_music) {
        return;
    }
    const int index = m_reel->markerMenuIndex();
    if (index < 0) {
        return;
    }
    Q_EMIT moreRequested(index, m_reel->moreCenter() * shownScale() + shownOffset());
}

void ControlHost::setMoreEnabled(bool enabled)
{
    if (m_moreEnabled == enabled) {
        return;
    }
    m_moreEnabled = enabled;
    if (m_reel && !m_music) {
        m_reel->setHasMore(enabled);
    }
    Q_EMIT moreEnabledChanged();
}

void ControlHost::goHome()
{
    if (!controlActive()) {
        invokePie("goHome");
    }
}

bool ControlHost::quickSelect(const QString &shortcut)
{
    bool done = false;
    if (!controlActive() && m_pie) {
        QMetaObject::invokeMethod(m_pie, "quickSelect", Q_RETURN_ARG(bool, done), Q_ARG(QString, shortcut));
    }
    return done;
}

void ControlHost::zoomBy(int notches)
{
    if (m_ownsPointer) {
        return;
    }
    settleMorph();
    if (m_pie) {
        QMetaObject::invokeMethod(m_pie, "zoomBy", Q_ARG(int, notches));
    }
}

void ControlHost::dismiss()
{
    invokePie("dismiss");
}

void ControlHost::turn(qreal notches)
{
    if (m_ownsPointer) {
        return;
    }
    settleMorph();
    if (m_pad) {
        m_pad->model().turn(notches);
    } else if (m_cal) {
        m_cal->model().turn(notches);
    } else if (m_color) {
        m_color->model().turn(notches);
    } else if (m_dial) {
        m_dial->model().turn(notches);
    } else if (m_reel) {
        m_reel->model().turn(notches);
        m_reel->animate();
    } else if (m_music) {
        m_music->turn(notches);
    }
}

void ControlHost::twist(qreal degrees)
{
    if (m_ownsPointer) {
        return;
    }
    settleMorph();
    if (m_pad) {
        m_pad->model().twist(degrees);
    } else if (m_cal) {
        m_cal->model().twist(degrees);
    } else if (m_color) {
        m_color->model().twist(degrees);
    } else if (m_dial) {
        m_dial->model().twist(degrees);
    } else if (m_reel) {
        m_reel->model().twist(degrees);
        m_reel->animate();
    } else if (m_music) {
        m_music->twist(degrees);
    }
}

bool ControlHost::typeLetter(const QString &text)
{
    if (!m_reel || text.isEmpty()) {
        return false;
    }
    if (m_ownsPointer) {
        return true; // taken, so the host starts no search either
    }
    // The first character only, as the reel files its names.
    const int length = text.at(0).isHighSurrogate() && text.size() > 1 ? 2 : 1;
    if (!m_reel->model().typeLetter(text.left(length).toStdString())) {
        return false;
    }
    settleMorph();
    m_reel->animate();
    return true;
}

void ControlHost::jump(int delta)
{
    if (m_ownsPointer) {
        return;
    }
    settleMorph();
    if (m_pad) {
        m_pad->model().jump(delta);
    } else if (m_cal) {
        m_cal->model().jump(delta);
    } else if (m_color) {
        m_color->model().jump(delta);
    } else if (m_dial) {
        m_dial->model().jump(delta);
    } else if (m_reel) {
        m_reel->model().jump(delta);
        m_reel->animate();
    } else if (m_music) {
        m_music->jump(delta);
    }
}

void ControlHost::aim(qreal angle, qreal tilt)
{
    if (m_ownsPointer) {
        m_aimAngle.reset(); // turned meanwhile: it starts from where it is then
        return;
    }
    if (tilt >= aimTilt) {
        settleMorph();
    }
    if (MusicController *m = music()) {
        m->aim(angle, tilt); // at a slice
        return;
    }
    if (tilt < aimTilt) {
        m_aimAngle.reset(); // let go, or springing back to the middle
        return;
    }
    const std::optional<double> last = m_aimAngle;
    m_aimAngle = angle;
    if (m_color) {
        m_color->model().aim(angle);
    } else if (last && (m_dial || m_reel || m_cal)) {
        // Turning the stick round turns the dial (rule 2.10) or spins the reel, as a twist.
        twist(ticktock::controls::wrapDelta(angle - *last));
    }
    // The hub pad takes no direction: its values step (open point 31). On
    // the pie, the stick's angle is release 2 (tick-tock-input).
}

void ControlHost::pull(qreal amount)
{
    amount = std::clamp(double(amount), 0.0, 1.0);
    if (!m_pie || controlActive() || (m_pulling && !m_triggerPull)) {
        return; // a pull slice is on a pie; a pointer may be pulling it
    }
    if (!m_triggerPull) {
        if (amount <= 0 || !watchPull(QPointF(), true)) {
            return; // no pull slice aimed
        }
        m_triggerPull = true;
        m_pulling = true;
        qCDebug(lcControls) << "pull by trigger" << m_pull->label();
        Q_EMIT changed();
    }
    if (amount <= 0) {
        finishPull(false);
        return;
    }
    if (m_pull->locked()) {
        // Would this unlock it? Then wait: a trigger let go passes through
        // every amount on its way to 0.
        ticktock::controls::PullModel probe = m_pull->model();
        probe.pulsed = nullptr;
        probe.lockChanged = nullptr;
        const ticktock::controls::Point at =
            ticktock::controls::pointAt(pt(m_pull->center().x(), m_pull->center().y()), m_pull->angle(), m_pull->grab() + amount * m_pull->notch());
        probe.move(at);
        if (!probe.locked()) {
            m_easedTo = amount;
            if (!m_letGo.isActive()) {
                m_letGo.start();
            }
            return;
        }
    }
    m_letGo.stop();
    m_easedTo.reset();
    moveTriggerPull(amount);
}

void ControlHost::step2(int delta)
{
    if (m_ownsPointer) {
        return;
    }
    settleMorph();
    if (m_pad) {
        m_pad->model().step2(delta);
    } else if (m_cal) {
        m_cal->model().step2(delta); // a day later or earlier
    } else if (m_color) {
        m_color->model().step2(delta);
    } else if (MusicController *m = music()) {
        m->step2(delta); // the next or the previous song
    } else {
        step(delta); // one axis: a step (matrix format version 3)
    }
}

void ControlHost::stepStop(int delta)
{
    settleMorph();
    if (MusicController *m = music()) {
        m->stepStop(delta);
    }
}

void ControlHost::primaryAction()
{
    settleMorph();
    if (MusicController *m = music()) {
        m->activate(QStringLiteral("cover"));
    } else if (m_cal) {
        m_cal->goToday(); // Space: back to today
    }
}

void ControlHost::secondaryAction()
{
    settleMorph();
    if (MusicController *m = music()) {
        m->openPlayer();
    }
}
