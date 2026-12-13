// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "valuebinding.h"

#include <algorithm>
#include <cmath>

#include <QVariantMap>

using ticktock::controls::BindingDescription;

ValueBinding::ValueBinding(QObject *parent)
    : QObject(parent)
{
}

BindingDescription ValueBinding::description() const
{
    return m_description;
}
bool ValueBinding::available() const
{
    return m_available;
}
double ValueBinding::value() const
{
    return m_value;
}
std::string ValueBinding::label() const
{
    return m_label.toStdString();
}
bool ValueBinding::toggled() const
{
    return m_toggled;
}

void ValueBinding::requestValue(double v)
{
    if (m_available) {
        doRequestValue(clamped(v));
    }
}

void ValueBinding::requestExact(double v)
{
    if (!m_available) {
        return;
    }
    if (!m_description.detents.empty()) {
        doRequestValue(clamped(v)); // stops are the only values there are
        return;
    }
    const double lo = std::min(m_description.minimum, m_description.maximum);
    const double hi = std::max(m_description.minimum, m_description.maximum);
    doRequestValue(std::clamp(v, lo, hi));
}

void ValueBinding::requestToggled(bool on)
{
    if (m_available) {
        doRequestToggled(on);
    }
}

void ValueBinding::doRequestToggled(bool on)
{
    (void)on;
}

QString ValueBinding::bindingId() const
{
    return QString::fromStdString(m_description.id);
}

void ValueBinding::setBindingId(const QString &id)
{
    if (id.toStdString() != m_description.id) {
        m_description.id = id.toStdString();
        publish();
    }
}

QString ValueBinding::toggleBindingId() const
{
    return m_toggleId;
}

void ValueBinding::setToggleBindingId(const QString &id)
{
    if (id != m_toggleId) {
        m_toggleId = id;
        publish();
    }
}

QString ValueBinding::valueText() const
{
    return QString::fromStdString(ticktock::controls::formatValue(m_description, m_value));
}

QString ValueBinding::labelText() const
{
    return m_label;
}

void ValueBinding::setDescription(const BindingDescription &description)
{
    const std::string id = m_description.id;
    m_description = description;
    if (m_description.id.empty()) {
        m_description.id = id;
    }
    publish();
}

void ValueBinding::setCurrentValue(double v)
{
    if (v != m_value) {
        m_value = v;
        publish();
    }
}

void ValueBinding::setCurrentAvailable(bool a)
{
    if (a != m_available) {
        m_available = a;
        publish();
    }
}

void ValueBinding::setCurrentLabel(const QString &l)
{
    if (l != m_label) {
        m_label = l;
        publish();
    }
}

void ValueBinding::setCurrentToggled(bool on)
{
    if (on != m_toggled) {
        m_toggled = on;
        publish();
    }
}

ticktock::controls::Hsv ValueBinding::color() const
{
    return m_color;
}

void ValueBinding::requestColor(const ticktock::controls::Hsv &color)
{
    if (m_available) {
        doRequestColor(color);
    }
}

void ValueBinding::doRequestColor(const ticktock::controls::Hsv &color)
{
    (void)color;
}

void ValueBinding::setCurrentColor(const ticktock::controls::Hsv &color)
{
    if (!(color == m_color)) {
        m_color = color;
        publish();
    }
}

QString ValueBinding::kindName() const
{
    switch (m_description.kind) {
    case ticktock::controls::BindingKind::Color:
        return QStringLiteral("color");
    case ticktock::controls::BindingKind::Pair:
        return QStringLiteral("pair");
    case ticktock::controls::BindingKind::Value:
        break;
    }
    return QStringLiteral("value");
}

void ValueBinding::setKindName(const QString &kind)
{
    const auto k = kind == QLatin1String("color") ? ticktock::controls::BindingKind::Color
        : kind == QLatin1String("pair")           ? ticktock::controls::BindingKind::Pair
                                                  : ticktock::controls::BindingKind::Value;
    if (k != m_description.kind) {
        m_description.kind = k;
        publish();
    }
}

double ValueBinding::value2() const
{
    return m_value2;
}

void ValueBinding::requestPair(double v, double v2)
{
    if (m_available) {
        doRequestPair(clamped(v), clamped2(v2));
    }
}

void ValueBinding::doRequestPair(double v, double v2)
{
    doRequestValue(v);
    (void)v2;
}

void ValueBinding::setCurrentPair(double v, double v2)
{
    if (v != m_value || v2 != m_value2) {
        m_value = v;
        m_value2 = v2;
        publish();
    }
}

#define TT_DESCRIPTION_FIELD(Type, getter, setter, field) \
    Type ValueBinding::getter() const \
    { \
        return m_description.field; \
    } \
    void ValueBinding::setter(Type v) \
    { \
        if (!(m_description.field == v)) { \
            m_description.field = v; \
            publish(); \
        } \
    }
TT_DESCRIPTION_FIELD(double, fullScale, setFullScale, fullScale)
TT_DESCRIPTION_FIELD(bool, percentFromZero, setPercentFromZero, percentFromZero)
TT_DESCRIPTION_FIELD(double, minimum2, setMinimum2, minimum2)
TT_DESCRIPTION_FIELD(double, maximum2, setMaximum2, maximum2)
TT_DESCRIPTION_FIELD(double, step2, setStep2, step2)
TT_DESCRIPTION_FIELD(double, page2, setPage2, page2)
#undef TT_DESCRIPTION_FIELD

#define TT_DESCRIPTION_TEXT(getter, setter, field) \
    QString ValueBinding::getter() const \
    { \
        return QString::fromStdString(m_description.field); \
    } \
    void ValueBinding::setter(const QString &v) \
    { \
        if (m_description.field != v.toStdString()) { \
            m_description.field = v.toStdString(); \
            publish(); \
        } \
    }
TT_DESCRIPTION_TEXT(unit2, setUnit2, unit2)
TT_DESCRIPTION_TEXT(padTop, setPadTop, padTop)
TT_DESCRIPTION_TEXT(padBottom, setPadBottom, padBottom)
TT_DESCRIPTION_TEXT(padLeft, setPadLeft, padLeft)
TT_DESCRIPTION_TEXT(padRight, setPadRight, padRight)
#undef TT_DESCRIPTION_TEXT

QVariantList ValueBinding::presets() const
{
    QVariantList out;
    for (const auto &p : m_description.presets) {
        out << QVariantMap{{QStringLiteral("label"), QString::fromStdString(p.label)}, {QStringLiteral("value"), p.value}, {QStringLiteral("value2"), p.value2}};
    }
    return out;
}

void ValueBinding::setPresets(const QVariantList &list)
{
    const auto presets = presetsFrom(list);
    if (presets != m_description.presets) {
        m_description.presets = presets;
        publish();
    }
}

QVariantList ValueBinding::detents() const
{
    QVariantList out;
    for (double v : m_description.detents) {
        out << v;
    }
    return out;
}

void ValueBinding::setDetents(const QVariantList &list)
{
    const auto detents = detentsFrom(list);
    if (detents != m_description.detents) {
        m_description.detents = detents;
        publish();
    }
}

std::vector<double> ValueBinding::detentsFrom(const QVariantList &list)
{
    std::vector<double> out;
    for (const QVariant &v : list) {
        bool ok = false;
        const double d = v.toDouble(&ok);
        if (ok) {
            out.push_back(d);
        }
    }
    return out;
}

std::vector<ticktock::controls::BindingPreset> ValueBinding::presetsFrom(const QVariantList &list)
{
    std::vector<ticktock::controls::BindingPreset> out;
    for (const QVariant &v : list) {
        const QVariantMap m = v.toMap();
        out.push_back({m.value(QStringLiteral("label")).toString().toStdString(), m.value(QStringLiteral("value")).toDouble(),
                       m.value(QStringLiteral("value2")).toDouble()});
    }
    return out;
}

QColor ValueBinding::qcolor() const
{
    return toQColor(m_color);
}

QColor ValueBinding::toQColor(const ticktock::controls::Hsv &c)
{
    double h = std::fmod(c.h, 360);
    if (h < 0) {
        h += 360;
    }
    return QColor::fromHsvF(float(h / 360), float(std::clamp(c.s, 0.0, 1.0)), float(std::clamp(c.v, 0.0, 1.0)));
}

ticktock::controls::Hsv ValueBinding::fromQColor(const QColor &color)
{
    float h = 0, s = 0, v = 0;
    color.toHsv().getHsvF(&h, &s, &v);
    return {h < 0 ? 0.0 : double(h) * 360, double(s), double(v)}; // a grey has no hue (-1)
}

void ValueBinding::publish()
{
    notifyChanged();
    Q_EMIT changed();
}

double ValueBinding::minimum() const
{
    return m_description.minimum;
}
double ValueBinding::maximum() const
{
    return m_description.maximum;
}
double ValueBinding::step() const
{
    return m_description.step;
}
double ValueBinding::page() const
{
    return m_description.page;
}
QString ValueBinding::unit() const
{
    return QString::fromStdString(m_description.unit);
}
bool ValueBinding::hasToggle() const
{
    return m_description.hasToggle;
}
QString ValueBinding::toggleLabel() const
{
    return QString::fromStdString(m_description.toggleLabel);
}

void ValueBinding::rejectRequest()
{
    notifyRejected();
    Q_EMIT rejected();
}
