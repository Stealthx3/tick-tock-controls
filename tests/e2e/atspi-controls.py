#!/usr/bin/env python3
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Walks the AT-SPI tree of a program showing an open control and checks the
# roles and names the engine's convention asks of tick-tock-controls
# (tick-tock-pie-engine docs/accessibility.md, "For tick-tock-controls";
# docs/accessibility.md here; plan task 7.1).
#
#   atspi-controls.py --app NAME --expect "ROLE:NAME" ... [--absent "ROLE:NAME"] ...
#
# ROLE names an AT-SPI role ("dial", "list", "list item", "button",
# "slider", "panel"); NAME is a shell pattern. --absent fails if any node matches.
# Prints the tree, then one line per check, "ok" or "FAIL"; exits 1 on a failure.
#
# Roles are compared as AT-SPI's role values, not as the names it prints for
# them: the names are not stable across at-spi2-core releases (the push-button
# role is "push button" in 2.52, as in KDE neon's Ubuntu 24.04 base, and
# "button" in 2.60 and later), the role is.
import argparse
import fnmatch
import sys

import gi
gi.require_version("Atspi", "2.0")
from gi.repository import Atspi, GLib

parser = argparse.ArgumentParser()
parser.add_argument("--app", required=True)
parser.add_argument("--expect", action="append", default=[])
parser.add_argument("--absent", action="append", default=[])
parser.add_argument("--selected", action="append", default=[], help="ROLE:NAME that must be selected")
args = parser.parse_args()

nodes = []

# The role names this script takes where they differ from the role's own
# (Atspi.Role.PUSH_BUTTON for "button").
ROLE_ALIASES = {"button": Atspi.Role.PUSH_BUTTON}


def role_of(name):
    """The Atspi.Role a ROLE in a check names; exits 2 on an unknown name."""
    if name in ROLE_ALIASES:
        return ROLE_ALIASES[name]
    role = getattr(Atspi.Role, name.upper().replace(" ", "_"), None)
    if not isinstance(role, Atspi.Role):
        print(f"unknown AT-SPI role {name!r}")
        sys.exit(2)
    return role



def walk(node, depth):
    try:
        role, role_name = node.get_role(), node.get_role_name()
        name, desc = node.get_name() or "", node.get_description() or ""
        st = node.get_state_set()
        selected = st.contains(Atspi.StateType.SELECTED)
        count = node.get_child_count()
    except GLib.Error:
        return
    nodes.append((role, name, desc, selected))
    print("  " * depth + f"{role_name}: {name!r}" + (f" ({desc})" if desc else "") + (" [selected]" if selected else ""))
    for i in range(count):
        try:
            child = node.get_child_at_index(i)
        except GLib.Error:
            continue
        if child is not None:
            walk(child, depth + 1)


desktop = Atspi.get_desktop(0)
app = None
for i in range(desktop.get_child_count()):
    a = desktop.get_child_at_index(i)
    if a is not None and args.app.lower() in (a.get_name() or "").lower():
        app = a
if app is None:
    print(f"FAIL no application matching {args.app!r} on the accessibility bus")
    sys.exit(1)
walk(app, 0)

failures = 0


def matches(spec, node):
    role, _, pattern = spec.partition(":")
    return node[0] == role_of(role) and fnmatch.fnmatchcase(node[1], pattern)


for spec in args.expect:
    ok = any(matches(spec, n) for n in nodes)
    print(("ok   " if ok else "FAIL ") + "present: " + spec)
    failures += not ok
for spec in args.absent:
    bad = [n for n in nodes if matches(spec, n)]
    print(("ok   " if not bad else "FAIL ") + "absent: " + spec + (f" ({len(bad)} found)" if bad else ""))
    failures += bool(bad)
for spec in args.selected:
    ok = any(matches(spec, n) and n[3] for n in nodes)
    print(("ok   " if ok else "FAIL ") + "selected: " + spec)
    failures += not ok
sys.exit(1 if failures else 0)
