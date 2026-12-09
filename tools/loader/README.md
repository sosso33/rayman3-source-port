# tools/loader — étude du chargeur natif (2026-12-09)

Scripts de mesure de l'étude « Chargeur natif : étude » (docs/portage_natif.md). Ils lisent les instantanés rppc
(/Volumes/r3env/snap*) et les fichiers .lvl/.ptr du jeu Mac.

- `snapmem.py` : mémoire d'un instantané ; `zones.py` : zones chargées ; `relog.py` : relogement d'un .lvl par son .ptr ;
- `refs.py`, `refs_globals.py` : références vers les zones (tas, globales) ; `fixdir.py` : répertoire lu au curseur ;
- `mesures.py` : parts en place / reconstruites / vrac ;
- `layouts.py` (produit `layouts.json`, dispositions i386 par clang) et `walk.py` (parcours typé depuis les racines,
  options `--strict`, `--ovr`, `--diag`).

Certains chemins d'entrée et de sortie visent encore le bloc-notes de la session d'étude : à adapter avant usage.
