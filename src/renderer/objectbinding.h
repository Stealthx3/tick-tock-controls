// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Any QObject with a binding's interface (valuebinding.h, docs/bindings.md),
// read by name, as a core Binding the controls can turn. ControlHost makes
// one for each of its bindings, so bindings can come from any module (the
// desktop host's built-in ones, an app's) with no link between them.

#pragma once

#include <QObject>
#include <QPointer>

#include <binding.h>

class ObjectBinding : public QObject, public ticktock::controls::Binding
{
    Q_OBJECT

public:
    explicit ObjectBinding(QObject *source);

    QObject *source() const;
    QString bindingId() const;
    QString toggleBindingId() const;

    ticktock::controls::BindingDescription description() const override;
    bool available() const override;
    double value() const override;
    void requestValue(double value) override;
    std::string label() const override;
    bool toggled() const override;
    void requestToggled(bool on) override;
    ticktock::controls::Hsv color() const override;
    void requestColor(const ticktock::controls::Hsv &color) override;
    double value2() const override;
    void requestPair(double value, double value2) override;

private Q_SLOTS:
    void sourceChanged();
    void sourceRejected();

private:
    QPointer<QObject> m_source;
};
