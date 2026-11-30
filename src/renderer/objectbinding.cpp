// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "objectbinding.h"

#include <QColor>
#include <QVariant>

#include "valuebinding.h"

using ticktock::controls::BindingDescription;

ObjectBinding::ObjectBinding(QObject *source)
    : m_source(source)
{
    if (source && source->metaObject()->indexOfSignal("changed()") >= 0) {
        connect(source, SIGNAL(changed()), this, SLOT(sourceChanged()));
    } else {
        qWarning("ControlHost: a binding needs a changed() signal (docs/bindings.md)");
    }
}

QObject *ObjectBinding::source() const
{
    return m_source;
}

QString ObjectBinding::bindingId() const
{
    return m_source ? m_source->property("bindingId").toString() : QString();
}

QString ObjectBinding::toggleBindingId() const
{
    return m_source ? m_source->property("toggleBindingId").toString() : QString();
}

BindingDescription ObjectBinding::description() const
{
    BindingDescription d;
    if (!m_source) {
        return d;
    }
    auto num = [this](const char *name, double fallback) {
        const QVariant v = m_source->property(name);
        return v.isValid() ? v.toDouble() : fallback;
    };
    d.id = bindingId().toStdString();
    d.minimum = num("minimum", d.minimum);
    d.maximum = num("maximum", d.maximum);
    d.step = num("step", d.step);
    d.page = num("page", d.page);
    if (const QVariant u = m_source->property("unit"); u.isValid()) {
        d.unit = u.toString().toStdString();
    }
    d.hasToggle = m_source->property("hasToggle").toBool();
    d.toggleLabel = m_source->property("toggleLabel").toString().toStdString();
    if (m_source->property("kind").toString() == QLatin1String("color")) {
        d.kind = ticktock::controls::BindingKind::Color;
    }
    return d;
}

bool ObjectBinding::available() const
{
    return m_source && m_source->property("available").toBool();
}

double ObjectBinding::value() const
{
    return m_source ? m_source->property("value").toDouble() : 0;
}

void ObjectBinding::requestValue(double v)
{
    if (m_source) {
        QMetaObject::invokeMethod(m_source, "request", Q_ARG(double, v));
    }
}

std::string ObjectBinding::label() const
{
    return m_source ? m_source->property("label").toString().toStdString() : std::string();
}

bool ObjectBinding::toggled() const
{
    return m_source && m_source->property("toggled").toBool();
}

void ObjectBinding::requestToggled(bool on)
{
    if (m_source) {
        QMetaObject::invokeMethod(m_source, "requestSwitch", Q_ARG(bool, on));
    }
}

ticktock::controls::Hsv ObjectBinding::color() const
{
    return m_source ? ValueBinding::fromQColor(m_source->property("color").value<QColor>()) : ticktock::controls::Hsv{};
}

void ObjectBinding::requestColor(const ticktock::controls::Hsv &color)
{
    if (m_source) {
        QMetaObject::invokeMethod(m_source, "requestColor", Q_ARG(QColor, ValueBinding::toQColor(color)));
    }
}

void ObjectBinding::sourceChanged()
{
    notifyChanged();
}
