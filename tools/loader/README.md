# tools/loader — étude du chargeur natif (2026-12-09)

Scripts de mesure de l'étude « Chargeur natif : étude » (docs/portage_natif.md). Ils lisent les instantanés rppc
(/Volumes/r3env/snap*) et les fichiers .lvl/.ptr du jeu Mac.

- `snapmem.py` : mémoire d'un instantané ; `zones.py` : zones chargées ; `relog.py` : relogement d'un .lvl par son .ptr ;
- `refs.py`, `refs_globals.py` : références vers les zones (tas, globales) ; `fixdir.py` : répertoire lu au curseur ;
- `mesures.py` : parts en place / reconstruites / vrac ;
- `layouts.py` (produit `layouts.json`, dispositions i386 par clang) et `walk.py` (parcours typé depuis les racines,
  options `--strict`, `--ovr`, `--diag`).
- Données PC : `walk.py --pc ZONE` et `translate.py --pc ZONE` lisent `/Volumes/r3env/pc/Gamedatabin` (noms sans casse) ;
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
