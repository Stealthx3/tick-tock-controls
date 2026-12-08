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
    // Optional (interface version 5): a refused request.
    if (source && source->metaObject()->indexOfSignal("rejected()") >= 0) {
        connect(source, SIGNAL(rejected()), this, SLOT(sourceRejected()));
    }
    if (source) {
        // Gone: a control still using it shows it unavailable.
        connect(source, &QObject::destroyed, this, &ObjectBinding::sourceChanged);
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
    // How "%" is written (CT-05's 100% above a raised maximum; a floor read
    // from 0, CT-16). Optional.
    d.fullScale = num("fullScale", d.fullScale);
    d.percentFromZero = m_source->property("percentFromZero").toBool();
    if (const QVariant u = m_source->property("unit"); u.isValid()) {
        d.unit = u.toString().toStdString();
    }
    d.hasToggle = m_source->property("hasToggle").toBool();
    d.toggleLabel = m_source->property("toggleLabel").toString().toStdString();
    d.detents = ValueBinding::detentsFrom(m_source->property("detents").toList());
    const QString kind = m_source->property("kind").toString();
    if (kind == QLatin1String("color")) {
        d.kind = ticktock::controls::BindingKind::Color;
    } else if (kind == QLatin1String("pair")) {
        d.kind = ticktock::controls::BindingKind::Pair;
        d.minimum2 = num("minimum2", d.minimum2);
        d.maximum2 = num("maximum2", d.maximum2);
        d.step2 = num("step2", d.step2);
        d.page2 = num("page2", d.page2);
        if (const QVariant u = m_source->property("unit2"); u.isValid()) {
            d.unit2 = u.toString().toStdString();
        }
        d.padTop = m_source->property("padTop").toString().toStdString();
        d.padBottom = m_source->property("padBottom").toString().toStdString();
        d.padLeft = m_source->property("padLeft").toString().toStdString();
        d.padRight = m_source->property("padRight").toString().toStdString();
        d.presets = ValueBinding::presetsFrom(m_source->property("presets").toList());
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

double ObjectBinding::value2() const
{
    return m_source ? m_source->property("value2").toDouble() : 0;
}

void ObjectBinding::requestPair(double v, double v2)
{
    if (m_source) {
        QMetaObject::invokeMethod(m_source, "requestPair", Q_ARG(double, v), Q_ARG(double, v2));
    }
}

void ObjectBinding::sourceChanged()
{
    notifyChanged();
}

void ObjectBinding::sourceRejected()
{
    notifyRejected();
}
