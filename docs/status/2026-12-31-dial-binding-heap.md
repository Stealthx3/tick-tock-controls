<!-- SPDX-FileCopyrightText: Tick-Tock contributors -->
<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# 2026-12-31: a binding that goes just after its control has folded (branch fix/dial-binding-heap)

## The fault

tick-tock-timepiece's renderer test was once stopped by glibc with "double free or corruption (!prev)", on a busy machine, while it deleted its scene: `ControlHost::~ControlHost`, `DialModel::~DialModel`, `Binding::unsubscribe`. AddressSanitizer names it: a heap-use-after-free of the host's `ObjectBinding`.

- A control that has folded away is dropped with `deleteLater()`. Until the event loop deletes it, its model is still subscribed to the binding's adapter (`ObjectBinding`).
- When a binding object went, `ControlHost` kept its adapter only for a control it still pointed at (open, or `closing()`). A dropped one was in neither, so the adapter was freed under it.
- The dropped control then unsubscribed from a freed map.

It takes a binding that is destroyed while the host lives, between the end of the fold and the next turn of the event loop. In the test, the window holds the bindings and the Timepiece, and deletes the bindings first. The dial, the color wheel and the hub pad all had it.

## Done

- `ControlHost` keeps the adapter while any dial, color wheel or hub pad of its own is left, dropped ones included (`hasBoundControl()`).

## Tests

- `renderer.controlhost`: `aBindingGoingAfterTheFoldLeavesItsAdapter`, for the dial, the detent dial, the color wheel and the hub pad. It writes over what was freed, so it fails on the old code without a sanitizer too.

## Shipped hosts

None was found that does this. Their bindings either live as long as the host or are destroyed after it (the Timepiece deletes its windows first on exit, tick-tock-home's `ControlHost` comes before the bindings in its window, and the others give no bindings).
