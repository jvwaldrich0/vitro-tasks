#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build the app and install it for the current user, or remove it.
# Nothing is written outside of the home directory. For the whole system, use cmake --install.
# usage: install.sh [--remove]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); build=$here/build
prefix=$HOME/.local; data=${XDG_DATA_HOME:-$prefix/share}; id=io.github.jvwaldrich0.VitroTasks
desktop=$data/applications/$id.desktop; icon=$data/icons/hicolor/scalable/apps/$id.svg
bus=$data/dbus-1/services; unit=$data/systemd/user/vitro-tasks.service; start=${XDG_CONFIG_HOME:-$HOME/.config}/autostart/$id.desktop

refresh() { # the menu and the icons, where these tools exist
    { update-desktop-database -q "$data/applications" || true; kbuildsycoca6 || true; } > /dev/null 2>&1
    if [[ -f $data/icons/hicolor/icon-theme.cache ]]; then gtk-update-icon-cache -qtf "$data/icons/hicolor" 2> /dev/null || true; fi
}

if [[ ${1:-} == --remove ]]; then
    systemctl --user disable --now vitro-tasks.service 2> /dev/null || true
    rm -f "$prefix/bin/vitro-tasks" "$prefix/bin/vitro-tasksd" "$desktop" "$icon" "$bus/$id.service" "$bus/$id.Window.service" "$unit" "$start"
    systemctl --user daemon-reload 2> /dev/null || true
    refresh
    echo "Removed. Your tasks are still in $data/vitro-tasks."
    exit
fi

cmake -S "$here" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" > /dev/null
cmake --build "$build" -j"${JOBS:-$(nproc)}" --target vitro-tasks vitro-tasksd > /dev/null
# install replaces the file instead of writing into it, so an open window goes on
install -Dm755 -t "$prefix/bin" "$build/vitro-tasks" "$build/vitro-tasksd"
install -Dm644 "$build/$id.desktop" "$desktop"
install -Dm644 -t "$bus" "$build/$id.service" "$build/$id.Window.service"
install -Dm644 "$build/vitro-tasks.service" "$unit"
install -Dm644 "$here/data/icon.svg" "$icon"
refresh
rm -f "$start" # until 0.1 it was the window that kept the tasks, and it could start with the session
if systemctl --user daemon-reload 2> /dev/null; then
    old=$(busctl --user status "$id" 2> /dev/null | sed -n 's/^Comm=//p' || true)
    if [[ $old == vitro-tasks ]]; then # one of 0.1 is open: it saves what it has and leaves its place to the service
        busctl --user status "$id" | sed -n 's/^PID=//p' | xargs -r kill
    fi
    systemctl --user enable -q vitro-tasks.service
    systemctl --user restart vitro-tasks.service
fi # without systemd it is the bus that starts it
echo "Installed. It is in the applications menu as Vitro Tasks."
