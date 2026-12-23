# tools/loader — étude du chargeur natif (2026-12-09)

*[English version](README.en.md)*

Scripts de mesure de l'étude « Chargeur natif : étude » (docs/portage_natif.md). Ils lisent les instantanés rppc
(`$R3ENV/snap*` ; `$R3ENV` : voir docs/decompilation.md, « Environnement ») et les fichiers .lvl/.ptr du jeu Mac.

- `snapmem.py` : mémoire d'un instantané ; `zones.py` : zones chargées ; `relog.py` : relogement d'un .lvl par son .ptr ;
- `refs.py`, `refs_globals.py` : références vers les zones (tas, globales) ; `fixdir.py` : répertoire lu au curseur ;
- `mesures.py` : parts en place / reconstruites / vrac ;
- `layouts.py` (produit `layouts.json`, dispositions i386 par clang) et `walk.py` (parcours typé depuis les racines,
  options `--strict`, `--ovr`, `--diag`).
- Données PC : `walk.py --pc ZONE` et `translate.py --pc ZONE` lisent `$R3ENV/pc/Gamedatabin` (noms sans casse) ;
  l'ordre des octets est détecté sur chaque .lvl (walk.E / walk.BO), la variante de disposition (`VARIANTES` de
  walk.py : chemin de l'en-tête de niveau 1024 / 260) en découle et est contrôlée sur la zone ; sorties
  `build/loader_claims_pc_*.json`, `build/loader_translate_pc_*.json`.

Certains chemins d'entrée et de sortie visent encore le bloc-notes de la session d'étude : à adapter avant usage.

## Chargeur natif C (vague 19)

- `gen_loader.py` : génère `port/loader/r3_loader_tables.h` et `r3_loader_tables_<cible>.c` depuis le schéma (walk.py,
  schema/) et les dispositions (`loader_layouts.json`, `loader_layouts_<cible>.json`) ; les fonctions Python du schéma
  sont reprises à la main dans `port/loader/r3_loader_rules.c` et reconnues par empreinte
  (`gen_loader_empreintes.json` ; `--empreintes` après relecture de la règle C) ;
- `build_ldrtest.sh` construit `build/ldrtest` (banc, AddressSanitizer ; `ASAN=0` sans) depuis `ldrtest.c` ;
- `translate.py ZONE --dump FICHIER` écrit l'image de référence au format de `ldrtest -o` ; `--sans-dsg` sans
  réagencement des tampons de variables de conception (et `R3L_SANS_DSG=1` pour le C) ;
- `ldrcompare.py [--pc] [-j N] [niveaux…]` compare les deux images octet par octet (toutes les zones par défaut).

## Vita (ARMv7, 32 bits ; 2026-12-13)

- `native_layouts.py --target=armv7a-none-eabi` (en-têtes de newlib de vitasdk) → `build/loader_layouts_armv7.json` ;
  `gen_loader.py --cible=armv7` → `port/loader/r3_loader_tables_armv7.c` (pointeurs de 4 octets, garde `__arm__`) ;
- `translate.py --cible=armv7` : référence pour 4 octets par pointeur (tailles des variables de conception, `long`,
  adresses simulées `(z + 1) << 27`) ; défaut arm64, inchangé ;
- `build_ldrtest_vita.sh` → `build/ldrtest_vita/ldrtest.vpk` (titre R3LD00001 ; sur la Vita, les invocations sont
  lues dans `ux0:data/r3/ldrtest.txt` et la sortie va dans `ux0:data/r3/ldrtest.log`) ;
- `vita3k_ldrtest.sh [--pc] fix NIVEAU…` : installe le paquet dans Vita3K (`~/Applications/Vita3K.app`, stockage
  émulé `~/Library/Application Support/Vita3K/rayman3-fs`, données reliées par lien symbolique dans
  `ux0:data/r3/mac` et `pc`), l'exécute, puis `ldrcompare.py --cible=armv7 --images=…` compare chaque image à la
  référence. Le chemin du stockage est dans la configuration GLOBALE de Vita3K (`pref-path`), reposé à chaque
  lancement.
