#!/bin/bash
# Zip prive pour Windows : la meme page que le Web Flasher, servie sur le PC.
set -euo pipefail
cd "$(dirname "$0")/.."
rm -rf dist; D="dist/PokeTama Test-3"; mkdir -p "$D/fichiers"
test -s web/sprites.pak; test -s web/music.pak
ls web/firmware/*-app.bin >/dev/null
! grep -q 'location.replace' web/index.html
cp "tools/pc/OUVRIR POKETAMA.bat" tools/pc/LISEZ-MOI.txt "$D/"
cp tools/pc/serveur.ps1 "$D/fichiers/"
cp -r web "$D/fichiers/web"
rm -rf "$D/fichiers/web/jouer" "$D/fichiers/web/shopify.html" "$D/fichiers/web/README.md"
(cd dist && zip -qr -1 PokeTama-Test-3.zip "PokeTama Test-3")
ls -lh dist/PokeTama-Test-3.zip
