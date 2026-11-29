# Status

## Check first: the haptic tick on haptic touchpads (answered 2026-11-29)

**Result: the hardware and the kernel can tick, but nothing lets a Wayland client ask for it today.** The dial, the detent dial and the reel report every tick as an event (`ControlHost.tick`), so a haptic route can be added later without touching the controls; until then the tick is visual only (the dial turns one tick mark).

What exists, layer by layer (sources checked 29 Nov 2026):

- **Kernel: yes, since Linux 6.18.** Haptic touchpads that follow the HID Haptics page (the Windows "haptic touchpad" pads, first the Elan 2703) are driven by `hid-multitouch` with the new `hid-haptic` code (`CONFIG_HID_HAPTIC`). Userspace plays effects through ordinary evdev force feedback: upload an `FF_HAPTIC` effect (`struct ff_haptic_effect`: a HID waveform usage, vendor waveform page, intensity in percent, repeat count, retrigger period) with `EVIOCSFF`, then write `EV_FF` to play it. Waveforms are whatever the pad lists. The pad's firmware plays its own press and release clicks ("device mode"); uploading PRESS or RELEASE effects switches it to "host mode", where userspace must play every click. The device property `INPUT_PROP_PRESSUREPAD` marks such pads. ([HID pull for 6.18](https://lkml.iu.edu/2509.3/04466.html), [series v3](https://lkml.iu.edu/2508.2/02879.html), [`hid-haptic.c`](https://github.com/torvalds/linux/blob/master/drivers/hid/hid-haptic.c), [`input.h`](https://github.com/torvalds/linux/blob/master/include/uapi/linux/input.h)). Fixes followed in 2026 (FF set-up race; a reported use-after-free when an evdev fd outlives the device, [LKML](https://lkml.iu.edu/2607.3/02023.html)); which distribution kernels enable `CONFIG_HID_HAPTIC` is not checked.
- **Device access: only the compositor.** `/dev/input/event*` is `root:input 0660`; logind hands the touchpad's fd to KWin (`TakeDevice`), and `70-uaccess` gives the session user joysticks only, not touchpads. A shell client such as the pie cannot open the pad, and putting the user in the `input` group would expose every keyboard: not an option.
- **libinput: no haptics API.** It reads `INPUT_PROP_PRESSUREPAD` to recognise pressure pads (MR 1359, merged). An open proposal (MR 1508, August 2026) would have libinput take host mode, upload click effects and add pressure thresholds and click strength; it offers nothing to clients and is not merged ([MR 1359](https://gitlab.freedesktop.org/libinput/libinput/-/merge_requests/1359), [MR 1508](https://gitlab.freedesktop.org/libinput/libinput/-/merge_requests/1508)).
- **Wayland and KWin: nothing.** No protocol in wayland-protocols or plasma-wayland-protocols, and no KWin merge request, offers clients haptic or force feedback (searched by title and description; the closest is KWin's game-controller work item, [kwin#296](https://invent.kde.org/plasma/kwin/-/work_items/296)). KWin scripts have no force-feedback API either.

What it would take (for the project, not built): a small Wayland protocol (or a KWin D-Bus call) through which a privileged shell surface asks the compositor to play a named effect ("tick", "detent", "lock") on the device that produced the last input event, with KWin uploading `FF_HAPTIC` effects to pads that have them. That is a KDE merge request to KWin and plasma-wayland-protocols (standing rules: upstream first, no compiled KWin plugin). It cannot be checked without a haptic pad; see Open points.

## Milestone M0 (Groundwork): done

Merged (#1): the layered CMake skeleton, the exported package, CI and REUSE.

## Milestone M3 (core interaction): in progress

Branch `m3-controls`.

## Open points

- See the release 1 plan, section 10, for design points this component touches.
- **Haptic route.** Which component asks KWin and the protocol upstream for it (above), and testing it on a real haptic touchpad: needs the hardware (plan section 8, "Hardware coverage").
- Placeholder names chosen at M0 by the integration session, not by a design document: CMake package `TickTockControls`, targets `TickTock::ControlsCore`, QML URI `org.ticktock.controls`. To confirm or rename before other projects depend on them.
- Toolchain minimums (CMake 3.24, Qt 6.8, KDE Frameworks 6.13) are the lowest that Debian 13 brings; whether release 1 needs lower or higher ones follows from the 6.6 LTS question (plan section 10).

## Interface needs

- None recorded yet.
