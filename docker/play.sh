#!/bin/sh
# Plays /play/game.dol on a virtual SD card filled with /play/sd, then brings back what the game wrote.
# PLAY_SECONDS: how long to wait before giving up.
set -eu; export PATH="$PATH:/usr/games"
export HOME=/tmp/player; U=$HOME/.dolphin; SD=$HOME/sd.raw
mkdir -p "$U/Config" "$U/Wii"
truncate -s "${PLAY_SD:-128M}" "$SD"
export MTOOLS_SKIP_CHECK=1
mformat -i "$SD" -F ::
[ -d /play/sd ] && for f in /play/sd/*; do [ -e "$f" ] && mcopy -s -i "$SD" "$f" ::/; done
mmd -i "$SD" -D s ::/wiimagine 2>/dev/null || true
cat > "$U/Config/Dolphin.ini" <<EOF
[Core]
EnableCheats = True
MMU = True
WiiSDCard = True
WiiSDCardAllowWrites = True
WiiSDCardEnableFolderSync = False
EmulationSpeed = ${PLAY_SPEED:-0}
CPUThread = False
GFXBackend = ${PLAY_VIDEO:-OGL}
AutoDiscChange = False
WiimoteContinuousScanning = False
[General]
WiiSDCardPath = $SD
${PLAY_GDB:+GDBPort = $PLAY_GDB}
[Interface]
ConfirmStop = False
UsePanicHandlers = False
OnScreenDisplayMessages = False
[Analytics]
Enabled = False
PermissionAsked = True
[DSP]
Backend = No Audio Output
EOF
cat > "$U/Config/GFX.ini" <<EOF
[Settings]
InternalResolution = 1
ShaderCompilationMode = 0
WaitForShadersBeforeStarting = False
[Hacks]
EFBToTextureEnable = False
DeferEFBCopies = False
XFBToTextureEnable = True
EOF
cat > "$U/Config/WiimoteNew.ini" <<EOF
[Wiimote1]
Source = ${PLAY_WIIMOTE:-0}
EOF
cat > "$U/Config/Logger.ini" <<EOF
[Options]
Verbosity = ${PLAY_VERBOSE:-1}
WriteToConsole = True
WriteToFile = False
[Logs]
BOOT = True
CORE = True
OSREPORT = True
OSREPORT_HLE = True
IOS_STM = True
IOS_ES = True
POWERPC = True
MASTER = True
MI = True
VIDEO = True
EOF
[ -f /play/WiimoteNew.ini ] && cp /play/WiimoteNew.ini "$U/Config/WiimoteNew.ini"
[ -n "${PLAY_BEFORE:-}" ] && . /play/before.sh
code=0
timeout -k 5 "${PLAY_SECONDS:-90}" xvfb-run -a -s "-screen 0 854x480x24" \
  dolphin-emu-nogui -u "$U" -p x11 -e /play/game.dol > "$HOME/dolphin.log" 2>&1 || code=$?
tail -c 6000 "$HOME/dolphin.log" > /play/dolphin.log || true
mkdir -p /play/out
mcopy -n -o -s -i "$SD" ::/wiimagine /play/out/ 2>/dev/null || true
exit "$code"
