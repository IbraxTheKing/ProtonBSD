#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# Tests ProtonBSD with the wine-proton package, on a disposable FreeBSD machine:
# loads kernel modules, adds a user and installs into /usr/local. Run as root
# from the source tree, with the Windows programs in out-windows/.
set -eu

pkg info wine-proton | head -n 3
kldload snd_dummy                       # a sound card that discards everything
kldload ntsync || echo "no ntsync here" # FreeBSD 15.1 and later
ls -l /dev/ntsync || true

cmake -S . -B out -G Ninja -DPROTONBSD_WERROR=ON \
    -DPROTONBSD_TEST_WINE=/usr/local/wine-proton \
    -DPROTONBSD_TEST_PROGRAMS="$PWD/out-windows" \
    -DPROTONBSD_TEST_WINE_32=ON -DPROTONBSD_TEST_WINE_DESKTOP=ON
cmake --build out
cmake --install out >/dev/null

Xvfb :7 -screen 0 800x600x24 >/dev/null 2>&1 &
trap 'kill $!' EXIT

# Games run as an ordinary user.
pw useradd player -m
chmod -R a+rwX .
export DISPLAY=:7
su -m player -c "env HOME=/home/player ctest --test-dir out -R wine --output-on-failure"

# The installed command, as its user would type it.
cp out-windows/probe64.exe /home/player/demo.exe
touch /home/player/marker.txt
su -m player -c "env HOME=/home/player sh -eux" <<'END'
cd
protonbsd diagnose || test $? -eq 1
protonbsd add demo --exe demo.exe -- show hello
protonbsd run demo
protonbsd logs demo
protonbsd logs demo --output | tee output.txt
grep -F 'argument [hello]' output.txt

# Ctrl-C in the middle of a game.
protonbsd add sleeper --exe demo.exe -- sleep
protonbsd run sleeper & pid=$!
for i in $(seq 60); do
    protonbsd logs sleeper --output 2>/dev/null | grep -q sleeping && break
    sleep 1
done
kill -TERM "$pid"
status=0; wait "$pid" || status=$?
test "$status" -eq 130
sleep 1
! pgrep -lf 'demo.exe|wineserver'
END
