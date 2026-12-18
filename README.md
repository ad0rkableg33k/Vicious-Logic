<p align="center"><img src="assets/logo.png" width="600" alt="Vicious Logic"></p>

# Vicious Logic v0.2

## Get the Mac build
1. Make a GitHub repo and push this whole folder (including the hidden .github folder).
2. Actions tab > "Mac build" > wait for green > download the ViciousLogic-mac artifact.
3. Send the ViciousLogic-mac.zip inside it to the Mac.

## Install on the Mac
Unzip, open Terminal, type `bash ` (with a space), drag install.command into the window, press Return.
Restart Logic. Find it under Audio FX > Audio Units > G33KY Dragon.

## Manual bouncer bypass (if copied by hand)
    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Vicious Logic.component"

Only run this on files you trust.

## What's in it
- FX Chain tab: 8 effects, Generate / Lock / Reroll, presets.
- Listen: analyses your audio for a few seconds, then builds a chain aimed at what it heard. Locked effects are kept.
- Master tab: 3-band squeeze, tone, stereo width (bass stays mono), lookahead limiter at -1 dB, auto loudness target.
- Limits: loudness is an estimate, not a certified meter. Listen ignores audio quieter than -55 dBFS. Re-run the installer after updating.

## Tune the taste
Source/Chain.h holds the chance and range of every effect per source.

## Licence
Built on JUCE, which is AGPLv3 or commercial/free-tier licensed. Check juce.com before any release.
