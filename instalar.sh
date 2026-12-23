#!/bin/bash
# Instala Teip McRae para tu usuario. En la Terminal: escribí bash, un espacio, arrastrá este archivo y Enter.
set -e
cd "$(dirname "$0")"
P="$HOME/Library/Audio/Plug-Ins"
mkdir -p "$P/Components" "$P/VST3" "$HOME/Applications"
rm -rf "$P/Components/Teip McRae.component" "$P/VST3/Teip McRae.vst3" "$HOME/Applications/Teip McRae.app"
ditto "Teip McRae.component" "$P/Components/Teip McRae.component"
ditto "Teip McRae.vst3" "$P/VST3/Teip McRae.vst3"
ditto "Teip McRae.app" "$HOME/Applications/Teip McRae.app"
# La app no está firmada por Apple: esto saca la marca de descarga sólo de estos tres archivos
xattr -dr com.apple.quarantine "$P/Components/Teip McRae.component" "$P/VST3/Teip McRae.vst3" "$HOME/Applications/Teip McRae.app" 2>/dev/null || true
echo "Listo. Reiniciá Logic o Ableton y buscá Teip McRae en los instrumentos de DLT Records."
