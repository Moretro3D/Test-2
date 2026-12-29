#!/bin/bash
# Build TamaPoke pour le Web Flasher.
# Le sketch est copié dans un dossier temporaire nommé "TamaPoke"
# afin qu'Arduino CLI trouve toujours TamaPoke.ino, quel que soit
# le nom du dépôt GitHub (ex: Test-1).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

FQBN="esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB"
VERSION="1.51.5-moretro3d-v13"

echo "Préparation du sketch TamaPoke..."
python3 "$ROOT/tools/audit_no_personal_save.py"
TMP="$(mktemp -d "${TMPDIR:-/tmp}/tamapoke-ci.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT

SKETCH="$TMP/TamaPoke"
BUILD="$TMP/build"
mkdir -p "$SKETCH" "$BUILD" "$ROOT/web/firmware"

# Arduino exige que le fichier .ino principal porte le même nom que
# le dossier du sketch. On copie donc toutes les sources dans TamaPoke/.
cp "$ROOT/TamaPoke.ino" "$SKETCH/TamaPoke.ino"
cp "$ROOT"/*.cpp "$SKETCH/" 2>/dev/null || true
cp "$ROOT"/*.h   "$SKETCH/" 2>/dev/null || true

BUILD_ID="${GITHUB_SHA:-}"
BUILD_ID="${BUILD_ID:0:7}"
if [[ -n "$BUILD_ID" ]]; then
  printf '#pragma once\n#define POKETAMA_BUILD "%s"\n' "$BUILD_ID" > "$SKETCH/build_id.h"
fi

echo "Compilation..."
TEST_FLAGS=()
if [[ "${GITHUB_REPOSITORY:-}" == "Moretro3D/Test-3" || "${GITHUB_REPOSITORY:-}" == "Moretro3D/Test-2" ]]; then
  TEST_FLAGS+=(--build-property 'compiler.cpp.extra_flags=-DPOKETAMA_LOCAL_PLAY=1 -DPOKETAMA_TEST_MENU=1')
fi
arduino-cli compile \
  "${TEST_FLAGS[@]}" \
  --fqbn "$FQBN" \
  --build-path "$BUILD" \
  "$SKETCH"

echo "Copie des binaires pour le Web Flasher..."
cp "$BUILD/TamaPoke.ino.bootloader.bin" "$ROOT/web/firmware/poketama-$VERSION-bootloader.bin"
cp "$BUILD/TamaPoke.ino.partitions.bin" "$ROOT/web/firmware/poketama-$VERSION-partitions.bin"
cp "$BUILD/boot_app0.bin" "$ROOT/web/firmware/poketama-$VERSION-boot_app0.bin"
cp "$BUILD/TamaPoke.ino.bin" "$ROOT/web/firmware/poketama-$VERSION-app.bin"

# Une adresse differente a chaque compilation : le navigateur ne peut plus
# reinstaller un ancien firmware garde en cache.
if [[ -n "$BUILD_ID" && ( "${GITHUB_REPOSITORY:-}" == "Moretro3D/Test-2" || "${GITHUB_REPOSITORY:-}" == "Moretro3D/Test-3" ) ]]; then
  sed -i "s/\.bin\"/.bin?b=$BUILD_ID\"/" "$ROOT/web/manifest.json"
  sed -i "s/manifest\.json?v=1\.51\.5-moretro3d-v13/&\&b=$BUILD_ID/; s|<div class=\"version\">PokeTama V14</div>|&<div class=\"version\">Build $BUILD_ID</div>|" "$ROOT/web/index.html"
  grep -q "app.bin?b=$BUILD_ID" "$ROOT/web/manifest.json"
  grep -q "v13&b=$BUILD_ID" "$ROOT/web/index.html"
fi

echo "Firmware OK."
ls -lh "$ROOT/web/firmware/poketama-$VERSION-app.bin"

echo "Vérification de Pillow pour le générateur PMD..."
python3 - <<'PY'
try:
    from PIL import Image
    print("Pillow disponible :", Image.__version__)
except Exception as exc:
    raise SystemExit("Pillow/PIL absent : " + str(exc))
PY

if python3 "$ROOT/tools/audit_386_assets.py"; then
  echo "Les 386 sprites normaux/Shiny et les miniatures sont déjà présents : téléchargement évité."
else
  echo "Ressources manquantes : téléchargement des 386 sprites PMD originaux."
  python3 "$ROOT/tools/pack_pmd.py" $(seq 1 386)
fi
if [[ ! -s "$ROOT/tools/sdcard/mons/thumbs.bin" ||
      ! -s "$ROOT/tools/sdcard/mons/thumbs_shiny.bin" ]]; then
  python3 "$ROOT/tools/make_thumbs.py"
fi

echo "Empaquetage des sprites, decors et OST pour l'installation automatique..."
python3 "$ROOT/tools/pack_arena_art.py"
python3 "$ROOT/tools/pack_scene_art.py"
python3 "$ROOT/tools/pack_bundle.py"
python3 "$ROOT/tools/audit_arena_bundle.py"
python3 "$ROOT/tools/audit_sd_allowlist.py"
python3 "$ROOT/tools/pack_music.py"

echo "Audit intégral des assets #001-386..."
python3 "$ROOT/tools/audit_386_assets.py"

echo "Audit intégral des évolutions #001-386..."
python3 "$ROOT/tools/audit_evolutions.py"

echo "Audit final V13 interface + combat + habitats..."
python3 "$ROOT/tools/audit_final_v13.py"

echo "BUILD TERMINE"
