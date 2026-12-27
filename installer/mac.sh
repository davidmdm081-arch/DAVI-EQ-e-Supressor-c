#!/bin/sh
set -e
cd "$(dirname "$0")/.."
A="build/DaviEQ_artefacts/Release"
R="build/pkgroot"
rm -rf "$R"
mkdir -p "$R/Library/Audio/Plug-Ins/VST3" "$R/Library/Audio/Plug-Ins/Components" "$R/Applications" dist
cp -R "$A/VST3/DAVI EQ e Supressor.vst3" "$R/Library/Audio/Plug-Ins/VST3/"
cp -R "$A/AU/DAVI EQ e Supressor.component" "$R/Library/Audio/Plug-Ins/Components/"
cp -R "$A/Standalone/DAVI EQ e Supressor.app" "$R/Applications/"
pkgbuild --root "$R" --identifier br.davi.eq --version 0.4.0 --install-location / dist/DAVI-EQ-Mac.pkg
