// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The built-in binding for output volume (case study p. 40, "Built-in
// bindings"): the default audio output's volume and mute, through PipeWire's
// session manager, WirePlumber (its mixer and default-nodes APIs, as wpctl
// uses them). Volume is on WirePlumber's cubic scale, the one Plasma's volume
// applet and wpctl show, from 0 to 100%; one tick is 2% (rule 2.10).
//
// Binding ids: "output-volume" (the dial) and "output-mute" (its switch, for
// a flip slice).

#pragma once

#include <QBasicTimer>
#include <qqmlregistration.h>

#include <valuebinding.h>

#include <memory>

class OutputVolumeBinding : public ValueBinding
{
    Q_OBJECT
    QML_NAMED_ELEMENT(OutputVolume)

public:
    explicit OutputVolumeBinding(QObject *parent = nullptr);
    ~OutputVolumeBinding() override;

    struct Private;

protected:
    void doRequestValue(double value) override;
    void doRequestToggled(bool on) override;
    void timerEvent(QTimerEvent *event) override;

private:
    friend struct Private;
    void refresh();
    void connectToPipeWire();
    void disconnectFromPipeWire();

    std::shared_ptr<Private> d; // shared: pending WirePlumber loads hold weak references (audit CT-06)
    QBasicTimer m_retry; ///< Reconnects when PipeWire goes away and comes back.
};
