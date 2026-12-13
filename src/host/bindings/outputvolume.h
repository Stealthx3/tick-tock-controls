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

#include <KConfigWatcher>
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
    /// Which device: the default output (a sink) or input (a source).
    enum class Device { Output, Input };

    /// 1.5 while Plasma's "Raise maximum volume" is on (plasmaparc
    /// [General] RaiseMaximumVolume, as plasma-pa's sliders), else 1.
    double ceiling() const
    {
        return m_ceiling;
    }

protected:
    OutputVolumeBinding(Device device, QObject *parent);

    void doRequestValue(double value) override;
    void doRequestToggled(bool on) override;
    void timerEvent(QTimerEvent *event) override;

private:
    friend struct Private;
    void refresh();
    void connectToPipeWire();
    void disconnectFromPipeWire();
    void readCeiling();
    const char *mediaClass() const;

    Device m_device = Device::Output;
    double m_ceiling = 1;
    KConfigWatcher::Ptr m_paWatcher; ///< plasmaparc: Plasma's "raise maximum volume".

    std::shared_ptr<Private> d; // shared: pending WirePlumber loads hold weak references (audit CT-06)
    QBasicTimer m_retry; ///< Reconnects when PipeWire goes away and comes back.
};

/// The default input's volume (the microphone), as OutputVolume does the
/// output's: binding "input-volume", its mute "input-mute".
class InputVolumeBinding : public OutputVolumeBinding
{
    Q_OBJECT
    QML_NAMED_ELEMENT(InputVolume)

public:
    explicit InputVolumeBinding(QObject *parent = nullptr);
};
