// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "memorybinding.h"

MemoryValueBinding::MemoryValueBinding(QObject *parent)
    : ValueBinding(parent)
{
    setCurrentAvailable(true);
}

void MemoryValueBinding::setCurrent(double v)
{
    setCurrentValue(v);
}
void MemoryValueBinding::setMinimum(double v)
{
    descriptionRef().minimum = v;
    publish();
}
void MemoryValueBinding::setMaximum(double v)
{
    descriptionRef().maximum = v;
    publish();
}
void MemoryValueBinding::setStep(double v)
{
    descriptionRef().step = v;
    publish();
}
void MemoryValueBinding::setPage(double v)
{
    descriptionRef().page = v;
    publish();
}
void MemoryValueBinding::setUnit(const QString &u)
{
    descriptionRef().unit = u.toStdString();
    publish();
}
void MemoryValueBinding::setText(const QString &t)
{
    setCurrentLabel(t);
}
void MemoryValueBinding::setPresent(bool p)
{
    setCurrentAvailable(p);
}
void MemoryValueBinding::setHasToggle(bool t)
{
    descriptionRef().hasToggle = t;
    if (t && descriptionRef().toggleLabel.empty()) {
        descriptionRef().toggleLabel = "Mute"; // PLACEHOLDER wording
    }
    publish();
}
void MemoryValueBinding::setOn(bool on)
{
    setCurrentToggled(on);
}
void MemoryValueBinding::setCurrentColorValue(const QColor &color)
{
    setCurrentColor(fromQColor(color));
}
void MemoryValueBinding::doRequestColor(const ticktock::controls::Hsv &color)
{
    setCurrentColor(color);
}
void MemoryValueBinding::setCurrent2(double v)
{
    setCurrentPair(value(), v);
}
void MemoryValueBinding::doRequestPair(double v, double v2)
{
    setCurrentPair(v, v2);
}
void MemoryValueBinding::doRequestValue(double v)
{
    setCurrentValue(v);
}
void MemoryValueBinding::doRequestToggled(bool on)
{
    setCurrentToggled(on);
}
