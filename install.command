#!/bin/bash
# Installs Vicious Logic for this user and clears the quarantine flag.
cd "$(dirname "$0")" || exit 1
AU="$HOME/Library/Audio/Plug-Ins/Components"
VST="$HOME/Library/Audio/Plug-Ins/VST3"
mkdir -p "$AU" "$VST"
rm -rf "$AU/Vicious Logic.component" "$VST/Vicious Logic.vst3"
cp -R "Vicious Logic.component" "$AU/" || exit 1
cp -R "Vicious Logic.vst3" "$VST/" || exit 1
xattr -dr com.apple.quarantine "$AU/Vicious Logic.component" "$VST/Vicious Logic.vst3" 2>/dev/null
killall -9 AudioComponentRegistrar 2>/dev/null
echo "Installed. Restart Logic."
