#!/bin/sh
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The output volume binding against a real PipeWire and WirePlumber, in a
# private runtime folder on a private session bus, with a two-channel null
# sink as the default output, and PipeWire's PulseAudio server where it is
# installed. Every process started here is killed on exit
# (by PID: dash keeps no job list). Exit 77 skips.
#   outputvolume-real.sh <output volume test program>
set -u
TEST="$1"
for tool in pipewire wireplumber pw-cli pw-dump wpctl; do
    command -v "$tool" >/dev/null 2>&1 || { echo "SKIP: $tool is not installed"; exit 77; }
done
home=$(mktemp -d)
mkdir -p "$home/runtime" "$home/config" "$home/state"
chmod 700 "$home/runtime"
export XDG_RUNTIME_DIR="$home/runtime" XDG_CONFIG_HOME="$home/config" XDG_STATE_HOME="$home/state"
unset PIPEWIRE_REMOTE
pids=""
cleanup() {
    for p in $pids; do kill "$p" 2>/dev/null; done
    rm -rf "$home"
}
trap cleanup EXIT
trap 'exit 1' INT TERM
pipewire >"$home/pipewire.log" 2>&1 &
pids="$pids $!"
sleep 0.5
wireplumber >"$home/wireplumber.log" 2>&1 &
pids="$pids $!"
# PipeWire's PulseAudio server where it is installed, for the media volume's
# PulseAudio clients (browsers play through it); TT_PULSE says it is up.
if command -v pipewire-pulse >/dev/null 2>&1; then
    pipewire-pulse >"$home/pipewire-pulse.log" 2>&1 &
    pids="$pids $!"
    export TT_PULSE=1
fi
sleep 1
# node.always-process keeps both running: PipeWire 1.4 (Debian 13) drops a
# volume set on a suspended null node, so none of the tests' volumes took.
# Exported: the device churn test destroys and re-creates it.
export TT_TEST_SINK='{ factory.name=support.null-audio-sink node.name=tt-test-sink node.description="Test speakers" media.class=Audio/Sink audio.position=[ FL FR ] object.linger=true monitor.channel-volumes=true node.always-process=true priority.session=1500 }'
pw-cli create-node adapter "$TT_TEST_SINK" >"$home/pwcli.log" 2>&1
# A microphone too, for the input volume (timepiece#155), at a real one's
# priority: WirePlumber 0.5.8 otherwise prefers the speakers' monitor. A
# virtual source: a null node of class Audio/Source fails on PipeWire 1.4.
export TT_TEST_SOURCE='{ factory.name=support.null-audio-sink node.name=tt-test-source node.description="Test microphone" media.class=Audio/Source/Virtual audio.position=[ FL FR ] object.linger=true node.always-process=true priority.session=2000 }'
pw-cli create-node adapter "$TT_TEST_SOURCE" >>"$home/pwcli.log" 2>&1
for i in $(seq 1 50); do wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null | grep -q Volume && break; sleep 0.2; done
wpctl get-volume @DEFAULT_AUDIO_SINK@ >/dev/null 2>&1 || { echo "SKIP: no default sink"; tail -5 "$home/wireplumber.log"; exit 77; }
"$TEST"
