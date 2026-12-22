<!-- SPDX-FileCopyrightText: Tick-Tock contributors -->
<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# 2026-12-22: the volume binding recovers after audio devices come and go (branch fix/volume-after-device-churn)

## The fault

Seen twice on the maintainer's machine (Plasma 6.6, PipeWire 1.6.2, WirePlumber 0.5.13), some time after login, while audio devices were being removed and made again (monitors waking, a USB device): in the Timepiece's volume pie, Volume and Mute were greyed out and the hub said "Volume: …", while the list of outputs in the same pie worked. A freshly started Timepiece worked.

`OutputVolume` (and `InputVolume`) set `available` to false when the default node could not be read (the default-nodes API gave none, or the mixer's `get-volume` gave nothing), with no log and no retry, and only read again on the mixer's or the default-nodes API's `changed` or its own object manager's `objects-changed`. In WirePlumber 0.5 none of those need come:

- `default-nodes-api` emits `changed` only when its metadata changes, not when the named node reaches its own object manager.
- `mixer-api` emits `changed` only for a node in its own object manager (which wants every feature of a node). A node whose activation there is aborted (`wp_object_abort_activation`, on a proxy error or a failed transition) is never added and never tried again: `get-volume` gives nothing for it for as long as that connection lives, while other object managers (and the Timepiece's output list, on its own connection) have the node.

## Done

- **Reads again until it can.** While WirePlumber names a default device (its `default` metadata) that cannot be read here, the binding reads again after 100 ms, doubling up to 30 s. Every sixth try (first after some 6 s) it connects to PipeWire afresh: a new core, mixer and default-nodes API, which is what a newly started Timepiece has. No default named, or the input's default being the output's monitor (no microphone), is not a fault and is not retried.
- **A new node for the default** (the device made again) is read once more 250 ms later, in case the read caught the old node on its way out.
- **Logged once.** A cause that lasts three tries (some 700 ms) is logged once as a warning (`org.ticktock.controls.volume`): "WirePlumber names a default output, but its node is not known here" or "WirePlumber's mixer has no volume for the default output (node N)"; then "still not readable after 6 tries; connecting to PipeWire afresh", and "readable again" when it is. A device that only comes and goes leaves nothing in the journal.

## Reproduction

Not reproduced by device churn alone. In the ubuntu-plasma image (PipeWire 1.6.2, WirePlumber 0.5.13, as on the maintainer's machine) with a private PipeWire, WirePlumber and session bus, the default sink was destroyed and made again under the same name 40 times in a row, with gaps of 0 to 60 ms and sometimes no sink at all, beside another sink, with a stream playing into it, with the event loop held up for up to 300 ms at a time as at login, and with bindings starting meanwhile: in 3 runs of each of the four cases, none of 6 bindings ended unavailable with the old code. The `mixer-api` gap above was found by reading WirePlumber 0.5.13's `module-mixer-api.c`, `module-default-nodes-api.c`, `object-manager.c` and `proxy.c`; it needs a node proxy error or an aborted activation on a live node, which a null sink does not give.

## Tests

`tests/host/outputvolume_test.cpp` (`tick-tock-controls.host.output-volume`, real PipeWire and WirePlumber):

- `aMissedReadIsReadAgain`: the mixer gives no volume for 1.5 s and nothing announces when it does; the binding reads again, warns once, and is available.
- `aMixerThatNeverReadsIsReplaced`: a connection whose mixer never gives a volume; after six tries the binding connects afresh and turns the output.
- `survivesDeviceChurn` (alone, beside another output, playing, while busy): the churn above, as a regression case.

The two faults are compiled into the test program only (`TICKTOCK_CONTROLS_VOLUME_FAULTS`).

## Open

- Whether the maintainer's case was the aborted activation: the warnings now in the journal will say which cause it was, if it comes back.
- tick-tock-timepiece's `AudioDevices` gets the same recovery in its own pull request (independent of this one).
