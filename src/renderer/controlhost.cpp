// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "controlhost.h"

#include <QLoggingCategory>
#include <QRectF>
#include <QVariantMap>

// QT_LOGGING_RULES="org.ticktock.controls.debug=true" logs what opens and turns.
Q_LOGGING_CATEGORY(lcControls, "org.ticktock.controls", QtWarningMsg)

namespace
{
// PieController.Form (tick-tock-pie-engine, menu format version 2).
constexpr int formReel = 4;
constexpr int formControl = 5;

ticktock::controls::Point pt(qreal x, qreal y)
{
    return {x, y};
}
} // namespace

ControlHost::ControlHost(QObject *parent)
    : QObject(parent)
{
}

ControlHost::~ControlHost()
{
    clearControl();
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
        connect(m_pie, SIGNAL(changed()), this, SLOT(syncFromPie()));
        connect(m_pie, SIGNAL(toggled(QStringList, bool, QString, QString, QVariantMap)), this,
                SLOT(onToggled(QStringList, bool, QString, QString, QVariantMap)));
    }
    Q_EMIT pieChanged();
    syncFromPie();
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
        if (m_dial) {
            clearControl(); // it may be turning this one
        }
        m_bindings.removeAll(binding);
        m_adapters.erase(binding);
    });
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

void ControlHost::clearControl()
{
    m_key.clear();
    m_type.clear();
    m_title.clear();
    m_pointerDown = false;
    // Deleted later: the call that closed it may still be on the stack.
    if (m_dial) {
        m_dial->deleteLater();
        m_dial = nullptr;
    }
    if (m_reel) {
        m_reel->deleteLater();
        m_reel = nullptr;
    }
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
        if (key != m_key) {
            clearControl();
            m_key = key;
            m_title = lv.value(QStringLiteral("label")).toString();
            if (form == formReel) {
                QList<ReelController::Entry> entries;
                for (const QVariant &v : lv.value(QStringLiteral("slices")).toList()) {
                    const QVariantMap s = v.toMap();
                    entries << ReelController::Entry{s.value(QStringLiteral("label")).toString(), s.value(QStringLiteral("icon")).toString(),
                                                     s.value(QStringLiteral("enabled")).toBool(), s.value(QStringLiteral("index")).toInt()};
                }
                m_reel = new ReelController(entries, m_title, this);
                connect(m_reel, &ReelController::ticked, this, [this](int d) {
                    ++m_ticks;
                    Q_EMIT ticked(QStringLiteral("reel"), d);
                });
                // Back from a submenu returns to its name (rule 2.7).
                if (const int aimed = lv.value(QStringLiteral("aimedIndex")).toInt(); aimed >= 0) {
                    m_reel->model().showMenuIndex(std::size_t(aimed));
                }
                m_type = QStringLiteral("reel");
            } else if (form == formControl) {
                m_type = control.value(QStringLiteral("type")).toString();
                if (m_type == QLatin1String("dial")) {
                    const QString id = control.value(QStringLiteral("binding")).toString();
                    m_dial = new DialController(find(id), id, m_title, this);
                    connect(m_dial, &DialController::ticked, this, [this](int d) {
                        ++m_ticks;
                        Q_EMIT ticked(QStringLiteral("dial"), d);
                    });
                }
                // PLACEHOLDER: the detent dial, color wheel and hub pad come
                // with milestone M5; until then ControlLayer shows their name
                // and Back.
            }
            qCDebug(lcControls) << "control opened" << m_type << m_title;
        }
        const double zoom = m_pie->property("zoom").toDouble();
        const ticktock::controls::Point c = pt(lv.value(QStringLiteral("x")).toDouble() + m_origin.x(), lv.value(QStringLiteral("y")).toDouble() + m_origin.y());
        const double hub = lv.value(QStringLiteral("hubRadius")).toDouble();
        const double radius = lv.value(QStringLiteral("radius")).toDouble();
        if (m_dial) {
            m_dial->model().setGeometry(c, hub, radius, zoom);
        }
        if (m_reel) {
            m_reel->model().setGeometry(c, hub, radius, zoom);
        }
    }
    if (!levels.isEmpty()) {
        syncFlips(levels.last().toMap());
    }
    m_syncing = false;
    Q_EMIT changed();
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

void ControlHost::pointerMoved(qreal x, qreal y)
{
    if (m_dial && m_pointerDown) {
        m_dial->model().move(pt(x, y));
    } else if (m_reel && m_pointerDown) {
        m_reel->model().move(pt(x, y), m_reel->now());
    } else if (!controlActive() && m_pie) {
        QMetaObject::invokeMethod(m_pie, "pointerMoved", Q_ARG(qreal, x), Q_ARG(qreal, y));
    }
}

void ControlHost::pointerPressed(qreal x, qreal y)
{
    if (m_dial) {
        m_pointerDown = true;
        m_dial->model().press(pt(x, y));
    } else if (m_reel) {
        m_pointerDown = true;
        m_reel->model().press(pt(x, y), m_reel->now());
    } else if (!controlActive() && m_pie) {
        QMetaObject::invokeMethod(m_pie, "pointerPressed", Q_ARG(qreal, x), Q_ARG(qreal, y));
    }
}

void ControlHost::pointerReleased(qreal x, qreal y)
{
    if (m_dial) {
        const bool wasDown = m_pointerDown;
        m_pointerDown = false;
        if (wasDown && m_dial->model().release(pt(x, y)) == ticktock::controls::DialModel::Outcome::Back) {
            back();
        }
        return;
    }
    if (m_reel) {
        const bool wasDown = m_pointerDown;
        m_pointerDown = false;
        if (!wasDown) {
            return; // the release of the press that opened it
        }
        switch (m_reel->model().release(pt(x, y), m_reel->now())) {
        case ticktock::controls::ReelModel::Outcome::Pick:
            select();
            return;
        case ticktock::controls::ReelModel::Outcome::Back:
            back();
            return;
        case ticktock::controls::ReelModel::Outcome::Letter:
        case ticktock::controls::ReelModel::Outcome::None:
            m_reel->animate();
            return;
        }
        return;
    }
    if (!controlActive() && m_pie) {
        QMetaObject::invokeMethod(m_pie, "pointerReleased", Q_ARG(qreal, x), Q_ARG(qreal, y));
    }
}

void ControlHost::step(int delta)
{
    if (m_dial) {
        m_dial->model().step(delta);
    } else if (m_reel) {
        m_reel->model().step(delta);
        m_reel->animate();
    } else if (!controlActive() && m_pie) {
        QMetaObject::invokeMethod(m_pie, "step", Q_ARG(int, delta));
    }
}

void ControlHost::select()
{
    if (m_dial) {
        // PLACEHOLDER (open point): Enter on the dial keeps the value and
        // closes the pie, as a selection ends a control (rule 2.7).
        invokePie("done");
    } else if (m_reel) {
        // The hub picks the name at the marker (rule 2.15).
        if (const auto index = m_reel->model().pick()) {
            QMetaObject::invokeMethod(m_pie, "chooseItem", Q_ARG(int, int(*index)));
        }
    } else if (!controlActive()) {
        invokePie("select");
    }
}

void ControlHost::back()
{
    // Back closes the control and restores the previous pie (rule 2.7); on a
    // pie it goes back a level or closes (rule 1.12).
    invokePie("back");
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
    if (m_dial) {
        m_dial->model().turn(notches);
    } else if (m_reel) {
        m_reel->model().turn(notches);
        m_reel->animate();
    }
}

void ControlHost::twist(qreal degrees)
{
    if (m_dial) {
        m_dial->model().twist(degrees);
    } else if (m_reel) {
        m_reel->model().twist(degrees);
        m_reel->animate();
    }
}

void ControlHost::jump(int delta)
{
    if (m_dial) {
        m_dial->model().jump(delta);
    } else if (m_reel) {
        m_reel->model().jump(delta);
        m_reel->animate();
    }
}
