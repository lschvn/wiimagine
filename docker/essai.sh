#!/bin/sh
# Plays /essai/jeu.dol on a virtual SD card filled with /essai/sd, then brings back what the game wrote.
# ESSAI_SECONDES: how long to wait before giving up.
set -eu; export PATH="$PATH:/usr/games"
export HOME=/tmp/joueur; U=$HOME/.dolphin; SD=$HOME/sd.raw
mkdir -p "$U/Config" "$U/Wii"
truncate -s "${ESSAI_SD:-128M}" "$SD"
export MTOOLS_SKIP_CHECK=1
mformat -i "$SD" -F ::
[ -d /essai/sd ] && for f in /essai/sd/*; do [ -e "$f" ] && mcopy -s -i "$SD" "$f" ::/; done
mmd -i "$SD" -D s ::/wiimagine 2>/dev/null || true
cat > "$U/Config/Dolphin.ini" <<EOF
[Core]
EnableCheats = True
MMU = True
WiiSDCard = True
WiiSDCardAllowWrites = True
WiiSDCardEnableFolderSync = False
EmulationSpeed = ${ESSAI_VITESSE:-0}
CPUThread = False
GFXBackend = ${ESSAI_VIDEO:-OGL}
AutoDiscChange = False
WiimoteContinuousScanning = False
[General]
WiiSDCardPath = $SD
${ESSAI_GDB:+GDBPort = $ESSAI_GDB}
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
Source = ${ESSAI_WIIMOTE:-0}
EOF
cat > "$U/Config/Logger.ini" <<EOF
[Options]
Verbosity = ${ESSAI_BAVARD:-1}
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
[ -f /essai/WiimoteNew.ini ] && cp /essai/WiimoteNew.ini "$U/Config/WiimoteNew.ini"
[ -n "${ESSAI_AVANT:-}" ] && . /essai/avant.sh
code=0
timeout -k 5 "${ESSAI_SECONDES:-90}" xvfb-run -a -s "-screen 0 854x480x24" \
  dolphin-emu-nogui -u "$U" -p x11 -e /essai/jeu.dol > "$HOME/dolphin.log" 2>&1 || code=$?
tail -c 6000 "$HOME/dolphin.log" > /essai/dolphin.log || true
mkdir -p /essai/sortie
mcopy -n -o -s -i "$SD" ::/wiimagine /essai/sortie/ 2>/dev/null || true
exit "$code"
