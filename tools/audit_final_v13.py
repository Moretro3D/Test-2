#!/usr/bin/env python3
from pathlib import Path
import re, subprocess, sys, csv, wave, shutil, ast

ROOT=Path(__file__).resolve().parents[1]
# Les pages de la fiche vivent dans card_pages.h et menu_pages.h, incluses dans le .ino.
ino=(ROOT/"TamaPoke.ino").read_text(encoding="utf-8")+(ROOT/"card_pages.h").read_text(encoding="utf-8")+(ROOT/"menu_pages.h").read_text(encoding="utf-8")
dex=(ROOT/"dex.h").read_text(encoding="utf-8")
battle=(ROOT/"battle.cpp").read_text(encoding="utf-8")
battle_bases=(ROOT/"battle_bases.h").read_text(encoding="utf-8")
pet=(ROOT/"pet.cpp").read_text(encoding="utf-8")
pet_h=(ROOT/"pet.h").read_text(encoding="utf-8")
audio=(ROOT/"audio.cpp").read_text(encoding="utf-8")
chirp=(ROOT/"species_chirp.cpp").read_text(encoding="utf-8")
sdmon=(ROOT/"sdmon.cpp").read_text(encoding="utf-8")
workflow=(ROOT/".github/workflows/pages.yml").read_text(encoding="utf-8")

def ok(cond,msg):
    if not cond:
        raise SystemExit("FAIL V13: "+msg)
    print("OK  ",msg)

ok("1.51.5-moretro3d-v13" in ino and
   "1.51.5-moretro3d-v13" in (ROOT/"web/manifest.json").read_text(encoding="utf-8") and
   "1.51.5-moretro3d-v13" in (ROOT/"web/index.html").read_text(encoding="utf-8") and
   "1.51.5-moretro3d-v13" in (ROOT/"web/shopify.html").read_text(encoding="utf-8") and
   "1.51.5-moretro3d-v13" in (ROOT/"tools/build_web.sh").read_text(encoding="utf-8"),
   "version 1.51.5 coherente et caches installateur invalides")
workflow=(ROOT/".github/workflows/pages.yml").read_text(encoding="utf-8")
ok("1.51.5-moretro3d-v13" in workflow and "1.51.4-moretro3d-v13" not in workflow and
   "cries-installer.js?v=1.51.5" in workflow and "cries-installer.js?v=1.51.4" not in workflow,
   "workflow GitHub synchronise sur 1.51.5")
ok('BootAnim::sprite(screen,BOOT_TITLE_PIXELS' in ino and (ROOT/"boot_title.h").exists() and
   '<div class="version">PokeTama V14</div>' in (ROOT/"web/index.html").read_text(encoding="utf-8") and
   '<div class="version">PokeTama V14</div>' in (ROOT/"web/shopify.html").read_text(encoding="utf-8") and
   '"name": "PokeTama V14"' in (ROOT/"web/manifest.json").read_text(encoding="utf-8"),
   "nom public PokeTama V14 sur appareil, Test-2 et Shopify")
ok("<footer>" not in (ROOT/"web/index.html").read_text(encoding="utf-8") and
   "<footer>" not in (ROOT/"web/shopify.html").read_text(encoding="utf-8") and
   "footer1" not in (ROOT/"web/index.html").read_text(encoding="utf-8") and
   "footer1" not in (ROOT/"web/shopify.html").read_text(encoding="utf-8"),
   "textes inferieurs retires de Test-2 et de la page officielle")
ok("0 profil, 1 boite, 2 combat, 3 arenes Kanto, 4 caractere, 5 quotidien, 6 medailles, 7 progres, 8 expedition" in ino and
   "if (cardPage == 1) renderCardBox();" in ino and
   "else if (cardPage == 2) renderCardStats();" in ino and
   "else if (cardPage == 3) renderCardKantoGyms();" in ino and
   "else if (cardPage == 4) renderCardPersonality();" in ino and
   "else if (cardPage == 5) renderCardDaily();" in ino and
   "else if (cardPage == 6) renderCardMedals();" in ino and
   "else if (cardPage == 7) renderCardProgress();" in ino and
   "else renderCardExpedition();" in ino and
   "if(cardPage!=1) boxSelectionDex=0;" in ino,
   "ordre Profil, Boite, Combat, Arenes puis autres pages synchronise")
pet_cpp = (ROOT/"pet.cpp").read_text(encoding="utf-8")
pet_h = (ROOT/"pet.h").read_text(encoding="utf-8")
ok(all(goal in pet_h for goal in ("DAILY_GOAL_FEED", "DAILY_GOAL_CLEAN")) and
   "DAILY_GOAL_FEED, DAILY_GOAL_PLAY, DAILY_GOAL_CATCH, DAILY_GOAL_CLEAN" in pet_cpp and
   "DAILY_GOAL_BATTLE, DAILY_GOAL_CARE, DAILY_GOAL_MEMO" in pet_cpp,
   "sept missions quotidiennes variees sans doublon")
ok("itemCounts[reward]++" in pet_cpp and
   "joy = clamp100((int)joy + 12)" in pet_cpp and
   "addBond(3)" in pet_cpp and
   "T(dailyRewardLabelId(pet.dailyRewardItem()))" in ino,
   "lot quotidien visible avec objet, joie, energie et lien")
ok("drawDailyGoalRow(136 + i * 69, i)" in ino and
   "cardGauge(108, y + 38, 294, 10, progress, target" in ino and
   "gfx->print(idx + 1)" not in ino,
   "page Quotidien corrigee sans numeros de cases et progression elargie")
ok("if (gameOpen && gameMode == 5) return 58;" in ino and
   "runnerLastFrameAt = now;" in ino and
   "float step = elapsed / 16.0f;" in ino and
   "gfx->fillScreen" not in ino[ino.index("void renderRunnerGame()"):ino.index("void renderGame()")],
   "course sans rafraichissements noirs, physique temporelle et DMA espace")
ok("Btn buttons[5]" in ino and
   "drawHomeBattleIcon" not in ino and
   "{ IC_BERRY, IC_PAD, IC_MOON, IC_WATER, IC_BALL }" in ino and
   "drawMapSized(SPR_ICON_FOOD, 16, cx, cy, 32, false)" in ino and
   "drawBattleCaughtBall(cx, cy, 29, 31)" in ino and
   "if (!pet.sleeping) startBattle();" in ino,
   "bouton Combat en Pokeball et bouton Mini-jeux en manette pixel-art")
ok("menuTileAt(x, y)" in ino and "case 5: startRunnerGame()" in ino and
   "gameMode = 5" in ino and "renderRunnerGame" in ino and
   "applyRunnerResult" in pet and "trSpe = v > 100 ? 100 : v" in pet and
   "if (score > gameHi) gameHi = score" in pet and
   "gameNewHi = (gameScore > pet.gameHi)" in ino and
   "COURSE TERMINEE" in ino and "TOUCHE POUR FERMER" in ino and
   "gfx->setTextColor(gold)" in ino and "pet.gameHi" in ino and
   "gameOpen && gameMode == 5) return 58" in ino and
   "case IC_PAD: return IT_GAMEPAD;" in ino,
   "course premium sans ecran blanc, score et record persistants, decor enrichi et vraie manette pixel-art")
audio_cpp = (ROOT/"audio.cpp").read_text(encoding="utf-8")
audio_h = (ROOT/"audio.h").read_text(encoding="utf-8")
ok("audioSetMusicEnabled" in audio_cpp and "audioMusicEnabled" in audio_h and
   'p.putBool("music", on)' in audio_cpp and
   "!gMusicEnabled || gVolume == 0" in audio_cpp,
   "musique desactivable independamment des sons et interactions")
ok("audioSetVolume" in audio_cpp and "audioVolume" in audio_h and
   'p.putUChar("vol", gVolume)' in audio_cpp and "314UL * vol / 100UL" in ino,
   "volume precis 0-100 par jauge tactile et migration des anciens paliers")
ok("bool volumeDrag" in ino and "audioPreviewVolume" in ino and
   "audioSetVolume(audioVolume())" in ino and "void audioPreviewVolume" in audio_cpp,
   "curseur de volume glissable en temps reel et sauvegarde seulement au relachement")
ok("maybePlayCareReminder" in ino and
   "speciesChirpPlay(pet.speciesId)" in ino and
   "audioMode() != SOUND_OFF" in ino,
   "cri lors des caresses et rappels de besoins ecran assombri ou eteint")
ok(all(name in audio_h for name in ("SFX_NEED_SLEEP", "SFX_NEED_HUNGER", "SFX_NEED_HYGIENE")) and
   all(name in audio for name in ("N_NEED_SLEEP", "N_NEED_HUNGER", "N_NEED_HYGIENE")) and
   "pet.energy <= pet.fullness" in ino and "pet.fullness <= pet.hygiene" in ino and
   "speciesChirpPlay(pet.speciesId);  // vrai cri" in ino and
   "if (pet.sleeping) sfxPlay(SFX_NEED_SLEEP)" in ino,
   "vrai cri a la caresse et alertes distinctes sommeil faim hygiene")
ok("void drawBiomeCanvasBackground(uint8_t biome)" in ino and
   '#include "radar_forest.h"' in ino and "sceneArt(SceneBiome,index)" in ino and
   "radarRadius[4]={32,58,87,116}" in ino and
   "drawBiomeMap(biomeSelected);" in ino and "drawBiomeSearchLabels(biomeSearchText()" in ino and
   "if (biomeSelected<6) drawBattleBackgroundBiome" not in ino,
   "radar de recherche sur les sept pixel arts de biomes sans ancien fond")
ok("drawBiomeCanvasBackground(biome);" in ino and
   "drawBattleBackgroundBiome" not in ino and "drawSkyBiomeBackground" not in ino and
   '#include "battle_backgrounds.h"' not in ino,
   "sept decors Canvas du radar reutilises comme fonds de combat")
cries_web=(ROOT/"web/cries-installer.js").read_text(encoding="utf-8")
ok("/cries/%03u.wav" in audio and "WAVE" in audio and "playSpeciesChirp" in audio and
   "PREPARE_CRIES" in sdmon and 'SD_MMC.mkdir("/cries")' in sdmon and
   "PokeAPI/cries" in cries_web and "for(let id=completed+1;id<=386;id++)" in cries_web and
   "TARGET_RATE=16000" in cries_web and "audioBufferToWav16" in cries_web,
   "386 cris fideles convertis en WAV 16 kHz sur SD avec secours synthetique")
ok("PROGRESS_KEY" in cries_web and "attempt<=3" in cries_web and
   "localStorage.setItem(PROGRESS_KEY,String(id))" in cries_web and
   'SD_MMC.exists("/cries") || SD_MMC.mkdir("/cries")' in sdmon and
   'clearSdTree("/cries")' not in sdmon and "millis() + 15000" in sdmon,
   "installation des cris reprenable avec trois tentatives et sans effacer les fichiers termines")
ok('id="cries"' not in (ROOT/"web/index.html").read_text(encoding="utf-8") and
   'id="music"' not in (ROOT/"web/index.html").read_text(encoding="utf-8") and
   'id="cries"' not in (ROOT/"web/shopify.html").read_text(encoding="utf-8") and
   'id="music"' not in (ROOT/"web/shopify.html").read_text(encoding="utf-8") and
   "cries-installer.js?v=1.51.5" in (ROOT/"web/index.html").read_text(encoding="utf-8") and
   "https://moretro3d.github.io/Test-1/cries-installer.js?v=1.51.5" in (ROOT/"web/shopify.html").read_text(encoding="utf-8"),
   "un seul bouton microSD sur les importateurs USB GitHub et Shopify")
ok((ROOT/"web/index.html").read_text(encoding="utf-8").count("installAuthenticCries(criesOptions())") == 1 and
   (ROOT/"web/shopify.html").read_text(encoding="utf-8").count("installAuthenticCries(criesOptions())") == 1 and
   "const criesOptions = () => ({" in (ROOT/"web/index.html").read_text(encoding="utf-8") and
   "writer, waitFor, sendOne, log" in (ROOT/"web/shopify.html").read_text(encoding="utf-8"),
   "sprites decors OST et cris inclus dans le bouton unique Tout installer")
ok(pet_cpp.count("ageMinutes % 4 == 0) energy = clamp100(energy + 3)") == 2,
   "recuperation d'energie legerement acceleree pendant le sommeil en ligne et hors ligne")
ok("Verifier que la page correspond exactement au firmware" in workflow and
   '! grep -q \'id="cries"\' web/index.html' in workflow and
   (ROOT/"ENVOYER_FIRMWARE_ET_PAGE_OFFICIELLE.bat").exists() and
   "Firmware et page officielle" in (ROOT/"ENVOYER_TEST_1.bat").read_text(encoding="utf-8"),
   "firmware et page officielle publies ensemble avec verification bloquante")
ok("ageMinutes % 5 == 0) { uint8_t oldFullness" in pet_cpp and
   "ageMinutes % 6 == 0) energy" in pet_cpp and
   "ageMinutes % 6 == 0) hygiene" in pet_cpp and
   "joy = dropTo(joy, 1 + poops" in pet_cpp,
   "baisse des quatre jauges ralentie a plusieurs heures")
ok("(oldFullness+24)/25" in pet_cpp and "random(100) < 12) poops++" not in pet_cpp and
   pet_cpp.count("joy = dropTo(joy, 1 + poops") >= 3,
   "une crotte par tranche de 25 pourcent de faim et joie acceleree par 1-3 crottes")
ok("POKEMON[] = { 0, 7, 4, 6 }" in ino and "COMBAT[]  = { 2, 3 }" in ino and
   "AVENTURE[] = { 5, 8 }" in ino and "case 2: showCard(PAGE_COLLECTION)" in ino,
   "les neuf pages rangees par famille et toutes accessibles depuis le menu")
ok("bool shinyDexMode" in ino and 'shinyDexMode ? "SHINYDEX" : "POKEDEX"' in ino and
   "galleryPmd.load(dex, shinyDexMode)" in ino and 'gfx->print("*")' not in ino[ino.find("void renderGallery()"):ino.find("void galleryTap")],
   "Shinydex distinct a droite et Pokedex a gauche sans etoile")
ok("SdThumbs shinyThumbs" in (ROOT/"sdmon.cpp").read_text(encoding="utf-8") and
   'shinyThumbs.load("/mons/thumbs_shiny.bin")' in ino and
   "(shinyDexMode ? shinyThumbs : thumbs).get" in ino and
   (ROOT/"tools/sdcard/mons/thumbs_shiny.bin").exists(),
   "386 miniatures Shiny colorees distinctes chargees dans le Shinydex")
ok("/save/profiles/p%03d%s" in pet_cpp and
   "writeSdStoredProfile(speciesId, p)" in pet_cpp and
   "readSdStoredProfile(dex, p)" in pet_cpp and
   "profileChecksum" in pet_cpp,
   "niveau et profil individuel de chaque Pokemon sauvegardes sur microSD avec CRC")
ok("Migration transparente des profils des anciennes versions" in pet_cpp and
   "for (int16_t dex=1; dex<=DEX_COUNT; dex++)" in pet_cpp,
   "anciens profils NVS migres sur microSD sans effacer la collection")
privacy_audit = (ROOT/"tools/audit_no_personal_save.py").read_text(encoding="utf-8")
workflow = (ROOT/".github/workflows/pages.yml").read_text(encoding="utf-8")
ok("aucune sauvegarde personnelle" in privacy_audit and
   "audit_no_personal_save.py" in workflow and
   "audit_no_personal_save.py" in (ROOT/"tools/build_web.sh").read_text(encoding="utf-8"),
   "publication bloquee automatiquement si une sauvegarde personnelle est detectee")
ok('location.replace("https://moretro3d.fr/pages/poketama")' in (ROOT/"web/index.html").read_text(encoding="utf-8") and
   'https://moretro3d.github.io/Test-1/manifest.json' in (ROOT/"web/shopify.html").read_text(encoding="utf-8"),
   "GitHub Pages redirige vers Shopify et conserve le Web Flasher officiel")
workflow=(ROOT/".github/workflows/pages.yml").read_text(encoding="utf-8")
ok("github.repository == 'Moretro3D/Test-2'" in workflow and
   "sed -i '/http-equiv=\"refresh\"/d' web/index.html" in workflow and
   "! grep -q 'location.replace' web/index.html" in workflow,
   "Test-2 affiche son Web Flasher sans redirection Shopify")
test2_launcher=(ROOT/"OUVRIR_WEB_FLASHER_TEST_2.bat").read_text(encoding="utf-8")
ok("https://moretro3d.github.io/Test-2/?v=1.51.5-moretro3d-v13" in test2_launcher,
   "lanceur direct Test-2 avec contournement du cache")
push_scripts = [(ROOT/name).read_text(encoding="utf-8") for name in
                ("ENVOYER_TEST_1.bat", "ENVOYER_TEST_2.bat", "ENVOYER_SUR_GITHUB.bat")]
ok(all("config --global --add safe.directory" not in script and
       "rebase origin/main" in script and "rebase --abort" in script
       for script in push_scripts),
   "envois GitHub sans conflit de proprietaire avec seconde tentative securisee")
scene=ino[ino.index("void drawScene("):ino.index("void drawStarterPokeball(")]
ok("HORIZON-38" not in scene and "uint16_t sea=" not in scene and
   "Aucun ancien habitat n'est dessine ici" in scene and
   "drawHomeGymCabin(phase,b);" in scene and "drawHomeHabitatGround(b);" in scene,
   "ancienne bande d'eau supprimee, ciel dynamique et nouveaux sols conserves")

ok('T(S_CAUGHT_COUNT_FMT), (unsigned)boxEntryCount()' in ino and
   'pet.isCaught(dex) && !pet.legacyCaptureWasSent(dex)' in ino and
   'pet.isShinyRegistered(dex)==(boxFavoriteView==3)' in ino and
   '#define POKETAMA_UNLOCK_ALL_386 0' in pet_h and
   '#define SPRITE_AUDIT_BUILD 0' in ino,
   "compteur Boite reel et debloquages de test desactives")

# 466x466 / UI 1.75"
ok("#define CX 233" in ino and "#define CY 233" in ino, "centre écran 466x466")
ok("#define GAL_CELL 72" in ino and "#define GAL_X 89" in ino, "Pokédex compact dans le rond")

# Pokedex
ok("Pagination compacte" not in ino, "billes pagination Pokédex supprimées")
ok('gfx->fillRoundRect(18, 214, 48, 52' in ino, "flèche gauche Pokédex centrée")
ok('gfx->fillRoundRect(400, 214, 48, 52' in ino, "flèche droite Pokédex centrée")
ok('gfx->fillRoundRect(136, 398, 194, 40' in ino, "bouton RETOUR Pokédex remonté")
ok("galleryPage--" in ino and "galleryPage++" in ino, "navigation tactile flèches Pokédex")
ok("galleryFilter" not in ino and "S_FILTER_ALL" not in ino and
   "R:%u C:%u" not in ino and "S_RAISED_MARK" not in ino and
   "S_CAUGHT_MARK" not in ino,
   "Pokedex sans filtres ni mentions eleve/capture")
ok("drawBattleCaughtBall(350,354,24,26)" not in ino,
   "aucun pictogramme de capture personnel dans le Pokedex")
ok("#define GAL_ROWS 3" in ino and "#define GAL_PAGE_SIZE (GAL_COLS * GAL_ROWS)" in ino and
   "galleryPage * GAL_PAGE_SIZE" in ino and
   "pokedexSeenLabel()" in ino and "pet.knownDexCount()" in ino and
   "pet.caughtCount(),(unsigned)DEX_COUNT" not in ino,
   "Pokedex en grille 4x3 avec compteur des Pokemon vus")
ok("switchToCaught(galleryDetail)" not in ino and
   "drawPokedexInfoPopup(galleryDetail)" in ino and
   "galleryInfoOpen=true" in ino and
   'snprintf(line,sizeof(line),"PV %u  ATK %u"' in ino and
   'snprintf(line,sizeof(line),"EVOL: %s N.%u"' in ino,
   "popup Informations du Pokedex avec types habitat stats et evolution")
ok("boxSelectionDex=dex" in ino and
   "pet.switchToCaught(dex)" in ino and
   "boxPopupButton(240, 302, 144, T(S_CARE_ACTION)" in ino and
   "galleryDetail = dex;" not in ino[ino.index("else if (cardPage == 1)"):ino.index("else if (cardPage == 2")],
   "popup S'occuper selectionne le compagnon sans quitter la Boite")
ok("confirmUntil" not in ino and "pet.release();" not in ino,
   "relachement par appui long totalement retire de l'accueil")
ok("if (battleOpen) return !battleDirty" in ino and
   "void performBattleAction(BattleAction action)" in ino and
   "battleDirty = true;" in ino[ino.index("void performBattleAction"):ino.index("void battleTap")],
   "combat redessine uniquement lors des changements pour eviter les flashs noirs")
ok("battleCatchAnimPhase" in ino and "drawBattleCatchAnimation()" in ino and
   "elapsed >= 4000UL" in ino and
   "uint32_t battleAnimNow = millis()" in ino and
   "uint32_t elapsed = battleAnimNow - battleCatchAnimStart" in ino and
   "battleCatchAnimPhase = battleCatchSuccess ? 3 : 4" in ino and
   "bool hideEnemy = battleCatchAnimPhase==2 || battleCatchAnimPhase==3" in ino and
   "constexpr int ballRestY=160" in ino and
   "y=266-(int)((266-ballRestY)*t/650UL)" in ino,
   "capture animee prolongee avec Ball remontee, fermee en succes et reapparition en echec")
ok("dropByStyle[7]={1,2,2,1,3,2,1}" in ino and
   "const int height=enemy?2:min(2,318-y)" in ino,
   "sols descendus selon le terrain sans deborder sur le bandeau")

# Aide : meme structure dans les six langues et lignes lisibles sur le rond.
help_match=re.search(r'HELP_LINES\[LANG_COUNT\]\[HELP_PAGE_COUNT\]\[HELP_LINE_COUNT\]\s*=\s*\{(.*?)\n\};', ino, re.S)
ok(help_match is not None and "#define HELP_PAGE_COUNT 6" in ino, "aide reduite a six pages")
help_lines=ast.literal_eval("["+help_match.group(1).replace("{","[").replace("}","]")+"]")
ok(len(help_lines)==6 and all(len(lang)==6 and all(len(page)==6 for page in lang) for lang in help_lines),
   "six pages et six lignes pour chaque langue")
ok(all(len(line)<=31 and line.isascii() for lang in help_lines for page in lang for line in page),
   "aide lisible sur ecran rond et compatible police bitmap")
ok("light sleep" not in ino and "Sans erase garde save" not in ino and
   "Faim basse = erreur" not in ino and "SON TOUT: touche pet" not in ino,
   "ancienne aide technique et formulations incorrectes supprimees")

# Fiche
ok('label = T(S_LAN_BACK)' in ino and 'cardTextC(label, CX, 374, 2' in ino, "bouton RETOUR fiche traduit")
ok("#define CARD_COUNT 9" in ino and "renderCardKantoGyms" in ino and
   "else if (cardPage == 8) renderCardRecords()" not in ino and
   "KANTO_LEADER_DEX[8] = { 95, 121, 26, 45, 110, 65, 59, 112 }" in ino,
   "page Records retiree et huit arenes conservees")
ok("cardStage(50, 112, 204, 172)" in ino and
   "drawCollectionFrame(152, 194, 72, pet.collectionFrame)" in ino and
   "SERIE / MAX" in ino and "T(S_BERRY_UNK)" in ino,
   "fiche Pokemon reorganisee avec portrait et informations separees")
ok("const char *title = arenaTitle(region);" in ino and
   "renderArenaList(region, arenaBadgeCount(region));" in ino,
   "titre de ligue conserve sur la liste et retire de la fiche champion")
ok("kantoArenaDetail" in ino and "earned || (nextArena && requirementsMet)" in ino and
   "startArenaBattle" in ino,
   "champions deverrouilles progressivement avec confirmation de combat")
ok("KANTO_LEADER_LEVEL[8] = { 12, 20, 28, 36, 45, 54, 64, 76 }" in ino and
   "KANTO_REQUIRED_LEVEL[8] = { 10, 18, 26, 34, 43, 52, 62, 75 }" in ino and
   "KANTO_REQUIRED_CAUGHT[8] = { 3, 8, 15, 25, 40, 58, 82, 110 }" in ino and
   "arenaCaughtCount(region) < REQUIRED_CAUGHT[region][index]" in ino and
   "for(int16_t dex=1;dex<=151;dex++) if(pet.isCaught(dex))" in ino and
   "Niv.%u  %u capt." in ino,
   "progression Kanto lissee avec niveau, captures et adversaires coherents")
ok("arenaRequirementInfo" in ino and
   '"REMPLIS LES OBJECTIFS"' in ino and
   '"BADGE PRECEDENT"' in ino and
   "arenaRequirementInfo = arena" in ino and
   "arenaGoal(172, pet.level() >= level, v)" in ino and "arenaGoal(222, have >= need, v)" in ino,
   "clic sur arene grisee affiche les trois conditions et leur progression")
ok('drawArenaSprite("kanto","leader",index' in ino and
   "galleryPmd.load(LEADER_DEX[arenaRegion][arena], false)" in ino and
   "drawBattlePmd(galleryPmd,leaderDex,region?388:371,ARENA_FEET_Y,92" in ino and
   "drawKantoLeaderSprite(96,ARENA_FEET_Y,i)" in ino and
   "gfx->setCursor(124-(int)strlen(leader)*9,80)" in ino,
   "champions agrandis et Pokemon emblematiques affiches en PMD complet")
ok("void drawKantoArenaBackground(uint8_t index)" in ino and
   "static const uint16_t sky[8]" in ino and
   "static const uint16_t wall[8]" in ino and
   "static const uint16_t floorCol[8]" in ino and
   "drawKantoArenaBackground(i)" in ino and
   "drawArenaBadge(region,CX,233,i,hasArenaBadge(region,i),true)" in ino,
   "huit fonds d'arene thematiques et champion decale dans le cadre")
ok("gfx->fillRoundRect(ARENA_FIGHT_X,ARENA_FIGHT_Y,ARENA_FIGHT_W,ARENA_FIGHT_H,12,UI_BAR_BAD)" in ino and
   "x < ARENA_FIGHT_X+ARENA_FIGHT_W" in ino and "y < ARENA_FIGHT_Y+ARENA_FIGHT_H" in ino and
   "cardPage == 3 && (kantoArenaDetail >= 0 || arenaRequirementInfo >= 0)" in ino and
   "x = (i & 1) ? 238 : 50, y = 96 + (i / 2) * 52" in ino,
   "retour doublon retire, retour inferieur actif et badges agrandis descendus")
ok('prefs.putUChar("kbadge", kantoBadges)' in pet and
   'prefs.getUChar("kbadge", 0)' in pet and "awardKantoBadge" in pet and
   "battleCatchOffered = !battleArena" in ino,
   "badges persistants compatibles anciennes sauvegardes et sans capture d'arene")
ok("JOHTO_LEADER_DEX[8] = { 17, 123, 241, 94, 62, 208, 221, 230 }" in ino and
   "JOHTO_REQUIRED_LEVEL[8]" in ino and "JOHTO_REQUIRED_CAUGHT[8]" in ino and
   "for(int16_t dex=152;dex<=251;dex++) if(pet.isCaught(dex))" in ino and
   "startArenaBattle(uint8_t region, uint8_t index)" in ino,
   "huit arenes Johto avec progression, niveaux et captures propres")
ok('prefs.putUChar("jbadge", johtoBadges)' in pet and
   'prefs.getUChar("jbadge", 0)' in pet and "awardJohtoBadge" in pet and
   "else if (battleArenaRegion) pet.awardJohtoBadge" in ino,
   "badges Johto persistants dans une cle separee de Kanto")
ok('drawArenaSprite("johto",large?"badge64":"badge32",index' in ino and
   'drawArenaSprite("johto","leader",index' in ino and
   (ROOT/"assets/design/badges-johto-integres.png").exists() and
   (ROOT/"assets/design/champions-johto-integres.png").exists() and
   "drawJohtoBadge" in ino and "drawJohtoLeaderSprite" in ino and
   "drawJohtoArenaBackground" in ino and '{ "KANTO", "JOHTO", "HOENN" }' in ino and 'arenaBadgeCount(region - 1)' in ino and
   'arenaGoal(272, regionOpen(region), v)' in ino and
   "region==0 || arenaBadgeCount(region-1)==8" in ino and "arena < 8 && regionOpen(arenaRegion)" in ino,
   "Johto et Hoenn consultables avec conditions propres et combats verrouilles avant Kanto")
ok("UI_ACCENT" not in ino and
   "const bool on = region == r" in ino,
   "onglets Kanto Johto Hoenn compiles avec les couleurs UI existantes")
build_sh = (ROOT/"tools/build_web.sh").read_text(encoding="utf-8")
ok("-DPOKETAMA_LOCAL_PLAY=1 -DPOKETAMA_TEST_MENU=1" in build_sh and '== "Moretro3D/Test-2" ]]; then\n  TEST_FLAGS+=' in build_sh,
   "mode test compile sur Test-2 et jamais sur le depot officiel")
ok("HOENN_LEADER_DEX[8] = { 299, 296, 82, 324, 289, 334, 338, 350 }" in ino and
   "for(int16_t dex=252;dex<=386;dex++) if(pet.isCaught(dex))" in ino and
   "HOENN_LEADER_LEVEL[8] = { 100, 100, 100, 100, 100, 100, 100, 100 }" in ino and "HOENN_TUNING[8] = { 14, 60, 6, -8, -26, 6, 26, 56 }" in ino and
   'prefs.putUChar("hbadge", hoennBadges)' in pet and 'prefs.getUChar("hbadge", 0)' in pet and
   "if (battleArenaRegion == 2) pet.awardHoennBadge" in ino and
   all((ROOT/"assets/design"/f).exists() for f in ("hoenn-arenes.png", "champions-hoenn-integres.png", "badges-hoenn-integres.png")),
   "huit arenes Hoenn avec badges persistants, decors et champions")
ok('drawArenaSprite("kanto",large?"badge64":"badge32",index' in ino and
   "#define KANTO_BADGE_W 32" in (ROOT/"kanto_badge_sprites.h").read_text(encoding="utf-8") and
   (ROOT/"kanto_badge_sprites.h").exists() and
   (ROOT/"assets/design/badges-kanto-originaux.png").exists(),
   "huit nouveaux badges Kanto HD integres en pixel-perfect")
ok("if (col >= 0 && row >= 0 && row < 4 && (earned || (nextArena && requirementsMet) || testArenasAvailable()))" in ino and
   "return pet.testSession && testArenaUnlock;" in ino,
   "fiches verrouillees conservees pour garder le mystere")
ok('drawArenaSprite("kanto","leader",index' in ino and
   (ROOT/"kanto_leader_sprites.h").exists() and
   (ROOT/"assets/design/champions-kanto-recolores.png").exists() and
   (ROOT/"assets/design/champions-kanto-recolores-hd.png").exists() and
   (ROOT/"tools/prepare_kanto_leaders_hd.py").exists(),
   "huit sprites recolores des champions integres sans fond")
ok('cardTextC("<", 103, 371, 3, ink)' in ino and
   'cardTextC(">", 365, 371, 3, ink)' in ino and
   'cardDots(cardFamilyIndex(cardPage), familyCount)' in ino,
   "deux fleches et position de la page dans la fiche")
ok('bool cardBackHit(int16_t x, int16_t y) { return x >= 136 && x <= 330 && y >= 354 && y <= 412; }' in ino, "zone tactile RETOUR fiche")
ok("cardPage == 0 && y >= 366 && y <= 398" not in ino, "ancienne zone cachée de cadre supprimée")

# Accueil / heure / habitat
ok("drawHomeIdentity" in ino, "nom + niveau séparés sur accueil")
ok("if (pet.weight > 60) return T(S_CHUBBY)" not in ino, "message ambigu 'un peu rond' supprimé")
ok("gNight = pet.sleeping || h < 6 || h >= 20;" in ino, "fond piloté par heure réelle, pas par thème sombre")
ok("06-07 lever" in ino and "08-17 jour" in ino and "18-19 coucher" in ino, "cycle 24h en 4 phases")
sun_code=ino[ino.index("void drawScene("):ino.index("void drawStarterPokeball(")]
sun_points=[]
for minute in (6*60, 8*60, 13*60, 18*60, 20*60):
    daylight=minute-6*60
    x=94+(278*daylight)//(14*60)
    y=232-18-(600*daylight*(14*60-daylight))//((14*60)*(14*60))
    sun_points.append((x,y))
ok("int sunX=94+(278*daylight)/(14*60);" in sun_code and
   "int sunY=HORIZON-18-" in sun_code and
   all(f"gfx->fillCircle(sunX,sunY,{radius}" in sun_code for radius in (32,25,34)) and
   sun_points[0][0]<sun_points[1][0]<sun_points[2][0]<sun_points[3][0]<sun_points[4][0] and
   sun_points[2][1]<sun_points[0][1] and sun_points[2][1]<sun_points[4][1] and
   all((x-233)**2+(y-233)**2 < (233-34)**2 for x,y in sun_points),
   "soleil de gauche a droite et toujours dans l'ecran rond")
ok("DEX_TBL[pet.speciesId].biome" in ino, "habitat lié au Pokémon actif")
ok("drawCollectionFrame(CX, PET_GROUND - 96" not in ino, "aucun anneau/flèche latérale sur accueil")

# 386
ok("#define DEX_COUNT 386" in dex, "Pokédex 386")
entries=re.findall(r'\{\s*"[^"]+",\s*\d+,\s*\d+,\s*[A-Z_]+,\s*0x[0-9A-Fa-f]+,\s*\d+,\s*\d+,\s*\d+,\s*\d+,\s*TYPE_[A-Z_]+,\s*TYPE_[A-Z_]+,\s*\d+\s*\},\s*//\s*(\d+)',dex)
ok(len(entries)>=386, "386 entrées combat/habitat présentes")

m=re.search(r'// FR\n  \{ ([^\n]+) \},',dex)
ok(m is not None, "table noms FR présente")
fr=re.findall(r'"([^"]*)"',m.group(1))
ok(len(fr)==387 and all(fr[i] for i in range(1,387)), "386 noms français non vides")

# Battle UI
ok("PAL[0]" not in battle_bases and "RLE[0]" not in battle_bases,
   "aucune palette de sol vide incompatible avec le compilateur")
ok("void drawBattlePmd" in ino and "visibleW" in ino and
   "uint8_t fi=0" in ino and
   ino.count("drawOnStage(gfx->getFramebuffer()") == 3 and
   "void drawBattleThumb" in ino and
   "drawBattleThumb(th,battleDex,354,190,84,false,false,&STAGE_ENEMY)" in ino and
   "drawBattleThumb(th,playerDex,110,302,104,true,false,&STAGE_PLAYER)" in ino and
   (ROOT/"tools/audit_battle_sprite_sizes.py").exists() and
   "drawBattlePmd(wildPmd, battleDex, 354, 190, 84" in ino and
   "drawBattlePmd(pmd, playerDex, 110, 302, 104" in ino,
   "sprites PMD et miniatures de combat normalises")
ok("battlePanel(dexName(battleDex),battleLevel,enemySex,foe.type1,battleEnemyShiny,80,64,196" in ino and
   "battlePlayer.level,playerSex,mine.type1,pet.shiny,214,230,226" in ino,
   "informations combat opposees aux sprites")
ok("if(type1==TYPE_FIRE||type2==TYPE_FIRE) return 2" in ino and
   "if(type1==TYPE_STEEL||type2==TYPE_STEEL) return 4" in ino and
   "if(type1==TYPE_GROUND||type2==TYPE_GROUND) return 4" in ino and
   "if(type1==TYPE_FLYING||type2==TYPE_FLYING) return 6" in ino and
   "return 3;" in ino,
   "priorites des sept familles de sols explicites")
ok("void drawBattleCaughtBall(int cx, int cy, int outW=27, int outH=29)" in ino and
   "drawBattleCaughtBall(236,80,18,19)" in ino and
   "drawBattleCaughtBall(cx, cy, 29, 31)" in ino,
   "Pokeball pixel art transparente en combat et sur le bouton d'accueil")
boxbg=(ROOT/"box_backgrounds.h").read_text(encoding="utf-8")
ok("BOX_BG_COUNT=16" in boxbg and "BOX_BG_COUNT=16" in ino and "sceneArt(SceneBox,style)" in ino and
   len(list((ROOT/"assets/box_backgrounds").glob("box-*.png")))==16,
   "planche decoupee en 16 fonds de Boite")
ok("renderBoxBackgroundSettings" in ino and "boxBgPreview" in ino and
   "setBoxBackground(boxBgPreview)" in ino and
   "drawBoxBackgroundAsset(pet.boxBackground,-67,-20,4)" in ino,
   "selection, apercu, validation et affichage du fond de Boite")
ok("if (galleryPmd.loaded) drawPmdActM(galleryPmd, PMD_IDLE, CX, 240, 0, true, false, 3, dex);" in ino and
   ino.count("pokemonCardZoom(dex,visibleW,visibleH)") == 2 and
   "galleryPmd.load(dex,entry.shiny);" in ino and
   "if (thumb) drawBoxSelectionThumbCentered(thumb, dex, CX, 240);" in ino and
   "if (thumb) drawMiniature(thumb, x + 38, y + 38, 68, 2, false);" in ino,
   "sprite PMD complet du popup proportionnel avec miniature de secours")
ok("boxPopupButton(82, 302, 144" in ino and
   "boxPopupButton(240, 302, 144" in ino and
   "x>=82 && x<=226 && y>=302 && y<=346" in ino and
   "x>=240 && x<=384 && y>=302 && y<=346" in ino,
   "boutons Retour et S'occuper de taille et zones tactiles identiques")
ok("pet.boxBackground=boxBgPreview" in ino and "cardDirty=true" in ino,
   "fond de Boite applique immediatement sans redemarrage")
ok("Mode cover : 600x432" in ino and "-67,-20,4" in ino,
   "fond de Boite debordant sans marges haut gauche droite")
ok('snprintf(known' not in ino and 'snprintf(goal' not in ino and
   'gfx->fillRoundRect(302, 62, 106, 28' not in ino,
   "Connus, But Dex et bouton de tri DEX supprimes de la Boite")
ok("return 75 + (i % 4) * 80;" in ino and
   "return 128 + (i / 4) * 82;" in ino and
   "cardPage == 1 && boxSelectionDex <= 0" in ino and
   "gfx->fillRect(0,350,466,116" not in ino,
   "grille Boite reduite et pagination sur le decor")
ok("gfx->fillRect(0,350,466,116" not in ino and "gfx->fillRect(0, 346, 466, 120, uiBg()); gfx->fillRect(0, 344, 466, 3, line);" in ino and
   "cardPanel(76, 360, 52, 42" in ino,
   "ligne fine et zone navigation sur fond clair/sombre du theme")
ok("boxCellAt(x, y) >= 0" in ino and "boxTabAt(x, y) >= 0" in ino and
   "x >= boxCellX(i) && x < boxCellX(i) + 76" in ino,
   "cadre titre agrandi, grille descendue et tactile synchronise")
ok('prefs.putUChar("boxbg", boxBackground)' in pet and
   'prefs.getUChar("boxbg", 0)' in pet,
   "fond de Boite memorise apres redemarrage")
ok("int16_t boxFavorites[2][8]" in pet_h and
   'prefs.putBytes("boxfav1"' in pet and 'prefs.putBytes("boxfav2"' in pet and
   'prefs.getBytes("boxfav1"' in pet and 'prefs.getBytes("boxfav2"' in pet and
   "toggleBoxFavorite" in pet and "boxFavoriteView" in ino and
   '"FAVORI 1",' in ino and '"FAVORI 2",' in ino and
   "boxDisplayedEntryAt" in ino and "pet.boxFavoriteAt(boxFavoriteView-1,index)" in ino,
   "deux equipes favorites de huit Pokemon selectionnables et persistantes")
ok("void drawHomeGymCabin(uint8_t phase, uint8_t biome)" in ino and
   "drawHomeGymCabin(phase,b)" in ino and
   "sceneArt(SceneGym,0)" in ino and "drawHomeGymCabinLegacy(phase,biome); return;" in ino and
   (ROOT/"home_gym_sprite.h").exists() and
   "x >= 155 && x <= 311 && y >= 122 && y <= 270" in ino and
   "const int16_t x0=155, y0=128" in ino and
   "const int x=318, y=132" in ino and
   "Toit rouge étagé, large et immédiatement lisible" in ino and
   "Grand emblème Poké Ball centré dans le fronton" in ino and
   "Deux colonnes épaisses encadrent les doubles portes" in ino and
   "cardPage = 3" in ino and "kantoArenaDetail = -1" in ino,
   "arene Pokemon pixel art tactile ouvrant directement les arenes Kanto")
ok('p.getUChar("gymplace", p.getBool("homegym", true) ? 0 : 2)' in ino and
   'p.putUChar("gymplace", gymPlace)' in ino and
   "displayArenaLabel()" in ino and
   "renderArenaPopup" in ino and "HOME_TAB_ARENA" in ino and
   "if(showHomeGym)" in ino and
   "if (showHomeGym && x >= 155" in ino,
   "reglage Affichage Arenes persistant et zone tactile desactivee avec le decor")
ok("sceneArt(SceneHabitat,b)" in ino and
   "void drawHomeHabitatGround(uint8_t biome)" in ino and
   "drawHomeHabitatGround(b)" in ino and
   "const int16_t x0=-17" in ino and "const int16_t y0=(b==3)?181:(b==4?189:193)" in ino and
   "gfx->fillRect(0,HORIZON,466,466-HORIZON,bot)" in ino and
   "if (color)" in ino and
   (ROOT/"home_habitat_sprites.h").exists() and
   all((ROOT/"assets/home_habitats_v10_19"/f"{name}.png").exists()
       for name in ("meadow","water","forest","volcano","mountain","snow")),
   "six sols pixel art detailles integres sur l'accueil selon le biome")
ok((ROOT/"assets/home_habitat_mountain_v10_31.png").exists() and
   'MOUNTAIN_SOURCE = ROOT / "assets" / "home_habitat_mountain_v10_31.png"' in (ROOT/"tools/generate_home_habitat_sprites.py").read_text(encoding="utf-8") and
   "if row == 1 and col == 1 and MOUNTAIN_SOURCE.exists()" in (ROOT/"tools/generate_home_habitat_sprites.py").read_text(encoding="utf-8"),
   "plateforme rocheuse integree directement au pixel art montagne")
ok(all((ROOT/"assets"/f"battle_ground_{name}_v10_32.png").exists()
       for name in ("grass","water","fire","normal","rock","ice","cloud")),
   "sept nouveaux pixel arts joueur et adversaire integres au combat")
home_platform=ino[ino.index("void drawHomeGymPlatform"):ino.index("void drawScene")]
ok("if (biome==1)" in home_platform and "else if (biome==4)" not in home_platform and
   "gfx->fillRoundRect(129,242,208,38,13,edge)" not in home_platform and
   scene.index("drawHomeHabitatGround(b);") < scene.index("drawHomeGymPlatform(b,phase);") < scene.index("drawHomeGymCabin(phase,b);"),
   "volcan releve, ilot eau conserve et arene posee directement sur le pixel art roche")
ok("STARTER_DEX[3][3]" in ino and "{ 252, 255, 258 }" in ino,
   "starters 1G, 2G et 3G presents")
ok("#define SPRITE_AUDIT_BUILD 0" in ino and
   "#define POKETAMA_UNLOCK_ALL_386 1" not in pet_h and
   "#define POKETAMA_UNLOCK_ALL_386 0" in pet_h and
   'gfx->print("JOUEUR")' not in ino and 'gfx->print("ADVERSAIRE")' not in ino,
   "mode test 386 retire sans effacer les Pokemon obtenus")
layout=(ROOT/"battle_sprite_layout.h").read_text(encoding="utf-8")
ok("startBleBeacon();\n  ready=bleStarted;" in (ROOT/"local_link.h").read_text(encoding="utf-8") and
   "LocalLink::startBleBeacon" not in ino and "SCREEN_AUTO_OFF_MS" in ino and "Test 2\"" not in ino,
   "Bluetooth limite au mode local et extinction automatique de l'ecran")
ok("POKEMON_SIZE_PERCENT[386]" in layout and "drawSpriteZoom" in layout and
   ino.count("pokemonZoom(dex,") == 1 and ino.count("pokemonPixelZoom(dex,") == 1 and "pokemonSpriteScale" not in ino,
   "taille Pokedex unique pour les 386 Pokemon sur choix accueil fiche et combat")
ok("dex == 144" not in layout and "dex == 144 ||" not in ino,
   "aucune exception de taille codee en dur")
ok("spriteSizePercent" not in ino and "battleAuditScalePercent" not in ino and
   "pokemonVisualScalePercent" not in ino and "pokemon_visual_scale.h" not in ino,
   "anciens coefficients et exceptions de taille entierement retires")
workflow=(ROOT/".github/workflows/pages.yml").read_text(encoding="utf-8")
build_web=(ROOT/"tools/build_web.sh").read_text(encoding="utf-8")
ok("python3 \"$ROOT/tools/pack_pmd.py\" $(seq 1 386)" in build_web and
   "poketama-pmd-original-386-v3" in workflow and "restore-keys" not in workflow,
   "386 formes normales et Shiny rechargees depuis les sources originales")
ok("int8_t forcedShiny = -1" not in ino and
   "startBattleWith(wildPromptDex, wildPromptLevel, -1)" in ino and
   "startBattleWith(foundDex, foundLevel, -1)" in ino,
   "prototype Arduino sans argument par defaut duplique")
ok('"..........kkk..."' in (ROOT/"species.h").read_text(encoding="utf-8") and
   '".....kkkkk.k...."' in (ROOT/"species.h").read_text(encoding="utf-8") and
   '"...........lLk.."' in (ROOT/"species.h").read_text(encoding="utf-8"),
   "nouvelle planche de baies et super bonbon integree en 16x16")
ok("drawStarterPokeball" in ino and "starterPreviewDex" in ino,
   "Pokeballs et popup de confirmation starter presentes")
load_part=pet[pet.index("void Pet::load()"):]
ok("repairCaughtProfiles();" not in load_part and
   "persistCollection();" in load_part and
   "La collection appartient uniquement a cette sauvegarde" in load_part and
   "soin individuels ne doivent jamais fabriquer de captures" in load_part,
   "captures strictement personnelles et collection persistante")
ok('SD_SAVE_MAIN = "/save/poketama.bin"' in pet and
   'SD_SAVE_BACKUP = "/save/poketama.bak"' in pet and
   'SD_SAVE_TEMP = "/save/poketama.tmp"' in pet and
   "sdSaveChecksum" in pet and "syncSdSave" in pet and
   "pet.syncSdSave();" in ino,
   "sauvegarde personnelle SD atomique avec secours et CRC")
ok('SD_MMC.begin("/sdcard", true /* modo 1-bit */, false' in sdmon and
   'clearSdTree("/save")' not in sdmon,
   "aucun formatage automatique et dossier save preserve")
ok(all(name in audio for name in ("OST_MORNING", "OST_LOFI", "OST_NIGHT")) and
   "AUDIO_EVENT_AMBIENT" in audio and "audioAmbientPlay" in ino,
   "trois OST originales et lecture ambiante non bloquante")
ok("hour>=7 && hour<13" in ino and "hour>=13 && hour<20" in ino,
   "selection OST automatique matin, lo-fi et nuit")
ok("pickWildSpeciesForBiome" in battle and
   "DEX_TBL[dex].biome == biome" in battle and
   "TYPE_FLYING" in battle and
   "for (uint8_t biome = 0; biome < 7; biome++)" in (ROOT/"tests/battle_tests.cpp").read_text(encoding="utf-8") and
   "testBiomeSelectionAlwaysMatchesChosenBiome" in (ROOT/"tests/battle_tests.cpp").read_text(encoding="utf-8"),
   "tirage sauvage filtre et teste sur six habitats plus le biome Ciel reserve au type Vol")
ok("biomeSelectOpen" in ino and "renderBiomeSelection" in ino and
   "drawBiomeMap(biomeSelected)" in ino and
   "battleEnvironmentBiome" in ino and
   "biomeSearchUntil=millis()+2400UL" in ino and
   "startBattleWith(foundDex, foundLevel, -1)" in ino,
   "selection de biome et exploration animee avant revelation")
ok("void biomeZoneCenter" in ino and
   "drawBiomeLabel(biome,battleBiomeName(biome),LX[biome],LY[biome]);" in ino and
   "if(d<nearest) { nearest=d; biome=i; }" in ino and (ROOT/"biome_maps.h").exists() and
   "UI_BLACK" not in ino,
   "carte de region a sept zones tactiles sans chevauchement")
thumb=(ROOT/"biome_thumbnails.h").read_text(encoding="utf-8")
ok(   "#define BIOME_THUMB_W 88" in thumb and "#define BIOME_THUMB_H 88" in thumb and
   all(f"BIOME_{name}_PIXELS" in thumb for name in
       ("PRAIRIE","PLAGE","FORET","VOLCAN","MONTAGNE","NEIGE","CIEL")) and
   all((ROOT/"assets/biome_thumbnails_canva"/f"{name}.png").exists() for name in
       ("prairie","plage","foret","volcan","montagne","neige","ciel")),
   "sources des sept vignettes de biome conservees")
music=ROOT/"tools/sdcard/music"
for filename in ("morning.wav", "lofi.wav", "night.wav"):
    with wave.open(str(music/filename), "rb") as wav:
        ok(wav.getnchannels()==1 and wav.getsampwidth()==2 and
           wav.getframerate()==16000 and wav.getnframes()==384000,
           f"{filename} PCM mono 16 bits, 16 kHz, 24 secondes")
ok("SD_MMC.open(MUSIC_PATHS[theme]" in audio and
   "SAMPLE_RATE * 240 / 1000" in audio,
   "lecture WAV SD en blocs courts avec repli synthetise")
ok("gAmbientKeepAliveUntil" in audio and "uxQueueMessagesWaiting(gQ) > 0" in audio and
   "musicGainPct() / 100" in audio and "gVolume * 130U / 100U" in audio and "ps_malloc(bytes)" in audio,
   "OST WAV continue, sans coupure d'ampli entre blocs et sans saturation")
ok("SD_MMC.exists(path) && !SD_MMC.remove(path)" in sdmon,
   "chargement USB remplace les fichiers SD sans les agrandir")
ok('line == "PREPARE"' in sdmon and 'Serial.println("READY")' not in sdmon and
   '"READY" : "ERRCLEAN"' in sdmon,
   "preparation USB nettoie les anciens assets avant transfert")
ok("maintainTamaPokeSd()" in sdmon and "logicalTpk2Size" in sdmon and
   "logical < physical) SD_MMC.remove(path)" in sdmon,
   "maintenance SD supprime les intrus et anciens TPK2 dupliques")
ok('Serial.println("ERRFULL")' in sdmon and "freeBytes" in sdmon,
   "reserve d'espace controlee avant chaque ecriture SD")
ok("ARRÊT SÉCURISÉ" in ino or "ARRÊT SÉCURISÉ" in (ROOT/"web/index.html").read_text(encoding="utf-8"),
   "installateur web stoppe des la premiere erreur")
ok("cardText(name, x + 13, y + 9, cardFit(name, w - 44, 2)" in ino, "noms combat auto-ajustés")
ok('snprintf(v, sizeof(v), "%u/%u", (unsigned)hp, (unsigned)maxHp)' in ino, "PV courant/max affichés")
pet_h=(ROOT/"pet.h").read_text(encoding="utf-8")
ok("#define MAX_LEVEL 100" in pet_h and
   "calculated > MAX_LEVEL ? MAX_LEVEL" in pet_h and
   "if (top) snprintf(v, sizeof(v), \"MAX\")" in ino,
   "niveau reel plafonne a 100 et page Progres adaptee")
ok("gfx->fillRect(0, 320, 466, 146" in ino and
   "battleKeys(battleAttackMenuUntil!=0,battleRun.restUsesLeft)" in ino and
   "battleKey(240, 383, 134, 50, T(S_RUN_BATTLE)" in ino,
   "bandeau combat sans filet clair, barre noire et menu 2x2")
ok("gfx->setCursor(msgX,302); gfx->print(battleMsg);" in ino and
   "int msgX=396-msgW;" in ino and "if (msgX < 238) msgX=238;" in ino and
   "x >= 40 && x <= 232 && y >= 326 && y <= 381" in ino and
   "x >= 233 && x <= 426 && y >= 382 && y <= 452" in ino,
   "effets de combat remontes a droite et quatre grandes zones tactiles")
ok("sceneArt(enemy?SceneFoe:SceneOwn,style<7?style:0)" in ino and
   '#include "battle_ground_map.h"' in ino and
   "drawBattleBaseFor(battleGroundStyleForDex(battleDex),true)" in ino and
   "drawBattleBaseFor(battleGroundStyleForDex(playerDex),false)" in ino and
   "const int y=102+sy*2+drop" in ino and "gfx->fillRect(-23+sx*2,y,take*2,height,color)" in ino,
   "sol de chacun des 386 Pokemon choisi par table auditee")
ok("ENEMY_BASELINE = 48" in (ROOT/"tools/make_battle_bases.py").read_text(encoding="utf-8") and
   "PLAYER_BASELINE = 108" in (ROOT/"tools/make_battle_bases.py").read_text(encoding="utf-8") and
   "paste_on_fixed_baseline(scene, player, 0, PLAYER_BASELINE)" in (ROOT/"tools/make_battle_bases.py").read_text(encoding="utf-8") and
   'if pb[3] != 108 or eb[3] != 48' in (ROOT/"tools/audit_battle_grounds.py").read_text(encoding="utf-8"),
   "sept demi-sols joueur a Y108 et adversaires entiers a Y48")
ground_generator=(ROOT/"tools/make_battle_bases.py").read_text(encoding="utf-8")
ok(all(f'(\"{name}\",' in ground_generator for name in
       ("PLANTE","EAU","FEU","NORMAL","ROCHE","GLACE","NUAGES")) and
   (ROOT/"tools/audit_battle_grounds.py").exists() and
   (ROOT/"tools/generate_battle_ground_map.py").exists() and
   len((ROOT/"assets/battle-ground-map-386.csv").read_text(encoding="utf-8").splitlines())==387,
   "sept sols semantiques et affectation des 386 Pokemon audites")
ok(not any(f'#include "{h}.h"' in ino for h in ("radar_biomes","battle_bases","box_backgrounds","home_gym_sprite",
       "home_habitat_sprites","biome_thumbnails","local_duel_fallback","biome_maps")),
   "grands decors hors du firmware, lus sur la microSD")
ok('#include "radar_forest.h"' in ino and
   "drawBiomeCanvasBackground(biome);" in ino and
   "i<runCount" in ino and
   "gfx->fillRect(x*2,y*2,length*2,2" in ino,
   "sept fonds Canvas plein cadre partages entre radar et combats")
ok("void battlePanel(" in ino and
   "void drawBattleSex" in ino and
   "battleSpeciesGenderless" in ino and
   "battlePanel(dexName(battleDex),battleLevel,enemySex,foe.type1,battleEnemyShiny,80,64,196" in ino and
   "battlePanel(pet.nick[0]?pet.nick:dexName(pet.speciesId),battlePlayer.level,playerSex,mine.type1,pet.shiny,214,230,226" in ino and
   "void drawBattleResult()" in ino and "void drawBallPicker()" in ino,
   "barres HP DS sans EXP, nom niveau sexe dans zone sure ronde")
ok('#include "battle_ball_icon.h"' in ino and "BATTLE_BALL_MASK" in ino and
   (ROOT/"battle_ball_icon.h").exists(), "Pokeball pixel art transparente embarquee")
ok("T(S_QUICK_ATTACK)" in ino and "T(S_NORMAL_ATTACK)" in ino and "T(S_HEAVY_ATTACK)" in ino, "menu attaques traduit")
ok("int16_t pickWildSpecies(uint32_t roll)" in battle and
   "rarityRoll < 55" in battle and "rarityRoll < 80" in battle and "rarityRoll < 98" in battle and
   "generation = (uint8_t)(x % 3)" in battle,
   "rencontres variees sur les 386 Pokemon et les trois generations")
ok("(random(128)==0)" in ino and "battleEnemyShiny=(forcedShiny >= 0)" in ino and
   "wildPmd.load(battleDex, battleEnemyShiny)" in ino and
   "drawBattleShinyEntrance(354,146)" in ino and
   "registerCaught(wildDex, wildShiny)" in pet,
   "Shiny sauvages 1/128, animation et capture memorisee")
ok("BATTLE_ATTACK_QUICK" in ino and "BATTLE_ATTACK_HEAVY" in ino, "menu relié au moteur réel")

# HP / damage exact
ok("if (turn.playerDamage > battle.enemyHp) turn.playerDamage = battle.enemyHp;" in battle,
   "dégâts joueur = PV réellement retirés")
ok("turn.enemyDamage = enemyHit > battle.playerHp ? battle.playerHp : enemyHit;" in battle,
   "dégâts ennemi = PV réellement retirés")
ok("hpLeft -= dealt;" in battle, "aucun PV négatif")
ok("battle.playerHp += turn.playerHeal;" in battle, "soin borné par PV max")

# Legendary captures must remain difficult but never impossible.
ok("const bool legendary = wild.rarity == R_LEGENDARIO" in pet and
   "legendary ? 10 : (wild.rarity == R_RARO ? 15 : 25)" in pet and
   "legendary && chance > 14" in pet and
   "legendary ? 5 :" in pet and "chance*(ball+1U)" in pet and "value>95 ? 95" in pet and
   "wild.rarity == R_LEGENDARIO) return 0" not in pet,
   "légendaires capturables entre 5 et 14 pour cent à la Poke Ball, seule la Master Ball garantit")

# Chirps 386
ok("clampPitch(160 + dex * 6)" in chirp, "cris synthétiques 001-386 dans plage sûre")

# Background SD assets
bg=ROOT/"tools/sdcard/backgrounds"
pngs=list(bg.glob("*_466.png"))
ok(len(pngs)==24, "24 fonds SD (6 habitats x 4 phases)")
rows=list(csv.reader((bg/"habitats_001_386.csv").open(encoding="utf-8-sig"),delimiter=";"))
ok(len(rows)==387, "mapping habitat SD pour 386 Pokémon")

# Existing audits syntax / shell
for script in ["audit_evolutions.py","audit_386_assets.py","verify_web.py"]:
    p=ROOT/"tools"/script
    ok(p.exists(), f"{script} présent")
    subprocess.run([sys.executable,"-m","py_compile",str(p)],check=True)
if shutil.which("bash"):
    ok(subprocess.run(["bash","-n",str(ROOT/"tools/build_web.sh")]).returncode==0, "build_web.sh syntaxe")
else:
    print("SKIP build_web.sh syntaxe (bash absent sur ce poste)")

print("AUDIT FINAL V13 OK")
