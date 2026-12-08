# Portage natif 64 bits : ce que le code devra adapter

Inventaire du 2026-12-08 sur src/ (95 000 lignes), par compilation clang pour x86_64, aarch64, i386 et armv7 avec les
avertissements de conversion pointeur ↔ entier. Les données de jeu sont traduites au chargement
(voir `donnees_jeu.md`) ; ce document couvre ce qui reste à adapter dans le code.

**Aujourd'hui, src/ ne compile pas en 64 bits** : 34 `_Static_assert(sizeof)` échouent.

## Établi

- **Ordre des octets : presque rien.** Le C lit des champs, pas des octets d'un mot ; aucun champ de bits (le PC
  teste les mêmes masques aux mêmes décalages). Les retournements explicites du Mac (`CByteSwap`, `ApplyTemplate`)
  convertissent tous du petit-boutiste vers l'hôte : sur hôte petit-boutiste, `R3_ByteSwap*` ne fait rien. À passer
  par des macros `R3_ReadLE16/32` : lecteurs GF hors .cnt (fil.c:755) et démos (demo.c:176-211).
- **Disposition** : les 477 `R3_CHECK_OFFSET` et 90 `sizeof` tiennent sur i386 et armv7 ; seule la taille des
  pointeurs change la disposition. En 64 bits, 372 vérifications de décalage échouent sur 131 structures.
- **Pointeurs dans des mots de 32 bits** (226 conversions, 90 % dans l'IA) :
  - `tdstNodeInterpret.lParam` et `tdstGetSetParam.uParam.lValue` (ubiS32) portent des pointeurs (refs.c,
    cam.c:1076, sons.c:73…) ; les nœuds de l'IA sont des données : nœud élargi ou table de handles de 32 bits ;
  - mémoire des variables du concepteur : `fn_ulSizeOfDsgVar` (ai_interp/dsgvar.c:262) compte 4 octets par pointeur,
    décalages `ulOffsetInDsgMem` lus du fichier : à recalculer au chargement ;
  - allocateurs MMG (mmg.c:145-157), ai_engine/memory.c, AGO2 : chaînage en ubiU32 ;
  - `SND_tduRefEvt` = ubiU32 contenant un pointeur (snd.h:15).
- **Unions dans les données** : `IPT_tduKeyWordParam` (ipt.h:32) et `lParam` : à convertir élément par élément selon
  le type, pas avec un gabarit unique.
- **Tailles et décalages en dur** (une vingtaine) : blocks.c:18-21 et 50, blocs_objet.c:89-114, gli_dx8.c:2013,
  copies de 0x70 octets (gli.c:1374, 2479, 2764), systeme.c:171-172, misc.c:505-506, anim.c:238, hie.c:1529,
  gam_viewport.c:381, cam_shooter.c:378, cam.c:3796 ; tableaux d'octets tenant lieu de structures (sect.h:69-72 lus
  dans zdx.c:441, 546, 661 ; gam_object.h:255).
- **Arithmétique modulo 2³²** imitée par fidélité (always.c:22, gli.c:840, isi.c:36, geo.c, col.c, hie.c) : boucles
  ordinaires en natif.
- **ABI** :
  - `long` (49 occurrences, hors structures) : correct en LP64, pas sous Windows 64 bits ;
  - `char` simple (une trentaine d'endroits, ex. `cChannel` comparé à 255) : le banc compile pour powerpc-linux,
    char NON signé ; x86 et arm64 Apple ont char signé. Le build natif doit garder la sémantique vérifiée
    (`-funsigned-char`, ou types ubiU8/ubiS8 explicites) — à confirmer contre le comportement de CodeWarrior ;
  - libm (sin, cos, atan2, pow… ~100 appels) : résultats différents de MSL au dernier bit ;
  - protection.c:34 et 97 lit des mots de l'exécutable : à neutraliser ; functions6.c:93 lit un octet d'un pointeur
    de fonction.

## Priorités proposées

1. Pointeurs dans les données de l'IA (nœuds, valeurs, dsgvar, SAI) : types dédiés et accesseurs, ~200 lignes.
2. Disposition : `R3_CHECK_OFFSET` réservé à la disposition du fichier ; disposition native vérifiée par `offsetof`
   dans le traducteur ; tailles en dur remplacées ; allocateurs en `uintptr_t`.
3. Unions dans les données, converties selon le type.
4. Petits points : lectures petit-boutistes, char, `uintptr_t`, protection, astuces modulo 2³².
5. Détection automatique dans le banc : build x86_64/aarch64 avec
   `-Werror=pointer-to-int-cast,int-to-pointer-cast,int-conversion -Wshorten-64-to-32` et `R3_CHECK_OFFSET` forcé,
   plus un build i386 pour garantir que seuls les pointeurs changent la disposition.

## À vérifier

- index compressés des octrees (col.c:914, int.c:854) : même flux sur PC, seul le compte à retourner ?
- relecture de `MNC_g_ulLastChecksum` (somme des mots du .lvl brut, dépend de l'ordre des octets) ;
- signe de `char` dans CodeWarrior pour les cas non couverts par le banc.
