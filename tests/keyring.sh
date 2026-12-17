#!/bin/sh
# Run each phase in a fresh application process on a private bus with a temporary login keyring.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
unset OPENAI_API_KEY GNOME_KEYRING_CONTROL GNOME_KEYRING_PID
export HOME="$tmp" XDG_RUNTIME_DIR="$tmp/run" XDG_DATA_HOME="$tmp/data"
export XDG_CONFIG_HOME="$tmp/config" XDG_CACHE_HOME="$tmp/cache" QT_QPA_PLATFORM=offscreen
mkdir -m 700 "$XDG_RUNTIME_DIR"
dbus-run-session -- sh -ec '
    export GENESIS_TEST_BUS="$DBUS_SESSION_BUS_ADDRESS"
    printf "%s" test-login | gnome-keyring-daemon --foreground --unlock --components=secrets \
        --control-directory="$XDG_RUNTIME_DIR/keyring" >/dev/null &
    pid=$!
    trap "kill $pid 2>/dev/null || true" EXIT
    for n in $(seq 1 50); do
        if gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
            --method org.freedesktop.DBus.NameHasOwner org.freedesktop.secrets | grep -q true; then
            break
        fi
        sleep .1
    done
    kill -0 "$pid"
    test -e "$XDG_DATA_HOME/keyrings/login.keyring"
    "$1" save
    "$1" reuse
    "$1" removed
    if grep -qr test-secret "$XDG_CONFIG_HOME"; then exit 1; fi
    gdbus call --session --dest org.freedesktop.secrets --object-path /org/freedesktop/secrets \
        --method org.freedesktop.Secret.Service.SearchItems "{\"service\": \"api.openai.com\"}" | grep -q "(@ao \\[\\], @ao \\[\\])"
' sh "$1"
