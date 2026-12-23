# 12. Les preuves

*[English version](en/12-les-preuves.md)*

← [Sommaire](README.md) · précédent : [Le portage](11-le-portage.md) · suivant : [Questions ouvertes](13-questions-ouvertes.md)

---

## En bref

Le projet affirme qu'une fonction C « fait la même chose » que la fonction du jeu. Cette affirmation n'a de valeur que
par la façon dont elle a été vérifiée, et il y a plusieurs façons, de forces très différentes.

1. **Le banc aléatoire.** On exécute la fonction d'origine, dans un processeur PowerPC émulé fidèle au G4, et sa
   version réécrite en C, sur les mêmes entrées tirées au hasard, puis on compare au bit près tout ce qu'elles ont
   écrit. C'est rapide et systématique, mais le hasard atteint mal les cas rares : une condition inversée sur une
   valeur que le hasard ne tire presque jamais passe inaperçue.
2. **Le banc sur états réels.** On prend, pendant une vraie partie dans l'émulateur, une photographie complète de
   la mémoire à l'entrée d'une fonction, puis on rejoue cette entrée dans les deux versions. Les entrées sont alors
   celles du jeu, pas celles du hasard.
3. **La greffe.** On appelle n'importe quelle fonction sur la mémoire d'une telle photographie, avec des arguments
   choisis, pour atteindre les branches que le jeu n'a pas prises pendant la capture.
4. **Le jeu lui-même.** Jouer au portage natif et comparer à l'original : c'est ce qui a trouvé les dernières erreurs,
   celles que les trois premiers moyens laissaient passer.

À côté de ces preuves de comportement, d'autres contrôles portent sur la forme : que le code machine PowerPC ne change
pas pendant le passage en 64 bits, que le chargeur produise octet pour octet la même image qu'un traducteur de
référence, que le décodeur de son reproduise au bit près celui de l'original, qu'une sauvegarde relue et réécrite
redonne le même fichier.

Ce chapitre dit ce que chacun prouve, et surtout ce qu'il ne prouve pas.

## En détail

### Les règles qui rendent la comparaison possible

`docs/decompilation.md` (« Code recompilé ») :

* **compilation** : `-ffp-contract=off -fno-strict-aliasing -fno-delete-null-pointer-checks -fwrapv`, plus
  `-mno-altivec` pour le banc (le calcul AltiVec n'est pas IEEE). Sans `-fwrapv`, clang a transformé `--n > 0` en
  `n > 1` ;
* les fusions `fmadds`/`fmsubs` de CodeWarrior sont écrites explicitement (`R3_FMA`/`R3_FMS`) : même résultat au
  bit près sur PowerPC, ARM64 et x86-64 avec FMA. La PS Vita n'a pas cette instruction : le calcul y est fait en
  ligne, en double précision, avec les mêmes résultats que la fonction `fmaf` de sa bibliothèque C
  (`docs/portage_natif.md`, « Fil de rendu », test 14) ;
* simple précision partout ; conversions flottant → entier par `R3_FloatToS32`, troncature saturée comme l'instruction
  du PowerPC ;
* pas d'astuce dépendante de l'ordre des octets ;
* **écarts tolérés** : charge utile et signe des NaN quand plusieurs opérandes sont NaN ; lecture de la page 0 par
  l'original seul (CodeWarrior avance parfois une lecture avant le test du pointeur nul) ; boucles sans fin des deux
  côtés ;
* **ABI** : sous CFM, un argument flottant réserve aussi un registre entier ; sous SysV non. Les raccords du banc s'en
  chargent.

Chaque fonction de `src/` est précédée d'un commentaire qui commence par les adresses de toutes ses copies d'origine :
le banc et `tools/status.py` s'en servent.

### Le banc aléatoire : `difftest2.py`

`docs/decompilation.md` (« Bancs ») :

* `src/` est compilé pour PowerPC (clang, `-mcpu=7450`) et chargé dans le même Unicorn que le fragment d'origine,
  l'Unicorn corrigé de rppc, fidèle au 7447A ; les noms décorés sont lus par `tools/cw_demangle.py` ;
* entrées : une zone de test de 4 Ko (pointeurs vers la zone, petits entiers, flottants avec cas limites), arguments
  d'après le nom décoré, globales lues par la fonction tirées au hasard ; tirages répétés jusqu'à n cas où l'original
  s'exécute sans faute ; pile, mémoire et **tous les registres** remis à zéro avant chaque exécution ;
* comparaison au bit près : zone, globales, registre de résultat entier ou flottant selon le type de retour ;
* tout appel vers une fonction pas encore recompilée passe par un raccord qui appelle l'original : les deux versions
  exécutent le même code appelé ;
* appels par pointeur de fonction (`tools/icall.py`) et appels aux bibliothèques du système (`tools/imports.py`,
  `tools/platform_handlers.py`, qui sert à l'identique la bibliothèque C, `rand` de la MSL compris) ; le journal des
  appels sans effet visible est comparé ;
* **un tirage où seul l'original fait une faute** est indécidable (entrée invalide pour l'original) ; une faute du
  seul code recompilé est un échec ;
* **une fonction pour laquelle aucun tirage ne s'exécute sans faute dans l'original est « non vérifiée »** : rien n'a
  été comparé ;
* **cache** par empreinte (assembleur normalisé de la fonction et de ses appelées, adresses utilisées, signature,
  version du banc), **parallèle**, réserve de 4 Mo de mots aléatoires. Mesure du 2026-12-08 sur quatre modules :
  385 s → 94 s cumulées ;
* 50 cas par défaut pendant le travail, 200 dans `suite.py`, limite de 2 millions d'instructions par exécution.

**Le bilan de la suite, dans le temps** (`docs/decompilation.md`, sections « État » et « Banc sur états de jeu
réels ») :

| date | identiques | en échec | non vérifiées |
|---|---|---|---|
| 2026-12-04 (feuilles) | 352 | 0 | — (3 sautées) |
| 2026-12-04 (vague 2) | 979 | 0 | 142 |
| 2026-12-07 (vague 3, IA) | 1 879 | 0 | 265 |
| 2026-12-08 (vague 4) | 2 248 | 0 | 349 |
| 2026-12-08 (vague 5) | 2 579 | 1 | 409 |
| 2026-12-08 (vague 6) | 2 669 | 2 | 448 |
| 2026-12-09 (vague 10) | 2 804 | 3 | 536 (couvertes en partie par les greffes) |
| 2026-12-10 (vagues 17 et 18, dernière suite complète) | **2 929** | **3** | — |

Les trois échecs sont **tous expliqués** (`docs/decompilation.md`, « Chargeur natif ») :

* `MEC_fn_vDynamicComputeAbsoluteMatrix` : mémoire non initialisée dans l'original ;
* `GLI_xAdjustCameraToViewport2` : registre de résultat non défini laissé par `sqrt`, transmis par l'appelant ;
* `AGO_vCreateFootStep` : **limite du banc** — CodeWarrior passe un vecteur de 16 octets par valeur dans quatre
  registres, la construction clang passe un pointeur.

### Le banc sur états réels : `snaptest.py`

La capture est un ajout **local** au clone de rppc, jamais poussé (`docs/decompilation.md`, « Banc sur états de jeu
réels ») :

* à l'armement, la première instruction de chaque fonction visée est remplacée par une passerelle native qui prend
  l'instantané puis exécute l'instruction d'origine : aucun ralentissement hors des appels visés ;
* un instantané contient les registres et toutes les pages lisibles, stockées par contenu ;
* les fonctions de l'IA peuvent être prises une fois par **nouvel identifiant** de nœud : une même fonction traite des
  dizaines de procédures ;
* le rejeu recharge la mémoire page par page au premier accès (une fonction touche quelques centaines des quelque
  73 000 pages), compare les valeurs finales des adresses écrites **hors pile**, les appels natifs et les registres de
  résultat.

**Les campagnes de capture** (`docs/decompilation.md`) :

* 2026-12-04 : 65 fonctions capturées, 65 identiques ; deux vraies erreurs trouvées que le banc aléatoire laissait
  passer (conditions inversées dans HIE) ; puis 1 124 adresses visées, **768 fonctions capturées, 738 identiques**,
  six vraies erreurs corrigées ;
* 2026-12-07 : 522 fonctions de plus capturées, 495 identiques ; capture arrêtée faute de place sur le disque ;
* 2026-12-08 : 670 capturées, 560 identiques ; vrais écarts corrigés (matériau, tampons Direct3D), puis deux
  conditions inversées de plus tranchées par une **trace des écritures** (`R3_TRACE_ADDR`) ;
* capture de moor_60 : 546 instantanés, 138 fonctions et 101 identifiants de l'IA vus pour la première fois ; rejeu
  330 identiques, 0 en échec après correction de trois conditions inversées ;
* 2026-12-09 : fin des captures après `snap_v12` (wood_19 et son boss : 51 fonctions nouvelles, toutes identiques).

**Pourquoi les captures se sont arrêtées** (`docs/plan_capture.md`, « Arrêt des captures ») : le plan affectait 728
fonctions jamais capturées à des étapes de jeu (493 atteignables, dont une partie seulement « supposée », 235
inatteignables). Sur 531 fonctions visées par les étapes, 85 ont été capturées ; les étapes jouées ont peu rapporté
(changer de niveau : 2 sur 36 ; focus : 4 sur 16 ; mort par les coups : 0 sur 10), parce que l'action ne prend pas la
branche qui appelle la fonction. Le reste se vérifie au banc avec la mesure de couverture, et par le port jouable.

### La couverture et la greffe

`difftest2.py --cov` et `suite.py --cov` mesurent la part des instructions de l'original exécutées sur les tirages
menés sans faute. Résultat après l'arrêt des captures : **355 fonctions jamais capturées et mal couvertes** (non
vérifiées ou sous 50 %) (`docs/decompilation.md`).

`tools/graft.py` appelle n'importe quelle fonction sur la mémoire d'un instantané, original puis C, avec des
arguments posés, des cas multiples, des bouchons et une couverture cumulée. À la vague 10 (cinq agents,
vérification et non écriture), les 355 fonctions sont vérifiées sur des états réels, la plupart à 90–100 % de
l'original ; pour les fonctions que les données n'utilisent jamais, l'état est **construit** (arbres de l'IA,
caméra shooter, liens, lumières). **Douze conditions inversées** sont corrigées, que ni le banc aléatoire ni les
captures n'avaient vues (`docs/decompilation.md`, vague 10).

Depuis, chaque fonction nouvelle des vagues 11 à 22 est « vérifiée par greffe » (`docs/decompilation.md` ;
`docs/portage_natif.md`, vague 22 : 100 % de couverture de l'original hors code inatteignable).

### Ce qui reste hors d'atteinte

* **Le code mort.** 402 fonctions ne sont appelées que par de l'IA qu'aucun niveau n'utilise, ni Mac ni PC
  (`docs/couverture_captures.md`). Le plan de capture compte 235 fonctions inatteignables, par raison : IA absente
  des données (70, « établi »), chargement non binarisé et outils (63), son positionnel jamais appelé par le pilote
  du portage (39), formats de fichiers absents (16), démos (13, « établi »), mots-clés d'entrée (10), mise au point
  (9), chemins d'erreur (8), variable jamais posée (7, « établi ») (`docs/plan_capture.md`, « Inatteignables »).
  Elles ne sont vérifiables qu'au banc aléatoire ou sur états construits.
* **Les démos enregistrées** : aucun dossier `Demos\<niveau>\` dans les installations Mac et PC ; une vingtaine de
  fonctions ne peuvent être vérifiées qu'au banc aléatoire (`docs/couverture_captures.md`).
* **Les fonctions natives seulement** : `VIDSPE_fn_vPlayVideoNow` manipule des `std::wstring` que le banc ne peut
  pas raccorder (`src/vid/vid_play_v14.c`). `AGO3_DigitalScoreDisplay_vDesInit` est « non vérifiée au banc » ;
  l'écran de score où elle sert est confirmé en jouant (chapitre 6).

### Les contrôles de forme

| contrôle | ce qu'il garantit | source |
|---|---|---|
| `tools/native/asmdiff.py` | l'assembleur PowerPC de chaque fonction est identique avant et après une passe de portage (3 612 fonctions à la vague 15) | `docs/decompilation.md` |
| `tools/check64.py` | aucun **nouveau** problème 64 bits (conversions, troncatures) ; tous les `R3_CHECK_OFFSET` tiennent en i386 ; lancé à la fin de `suite.py`, environ 5 s | `docs/decompilation.md` |
| `tools/loader/ldrtest.c`, `ldrcompare.py` | le chargeur C produit la même image que `translate.py`, octet pour octet, sur les 62 zones Mac et 62 PC, sous ASan et UBSan ; les mêmes zones en ARMv7 sous Vita3K | `docs/portage_natif.md`, vague 19 et « Portage Vita : premiers pas » |
| `walk.py` et le `.ptr` | chaque mot relogé tombe dans un champ pointeur typé ; aucune instance rejetée | `docs/portage_natif.md`, vagues 17 à 20 |
| `tools/sound/sndtest.c` | les sons des banques Mac et PC (63/63) ; décodeur ADPCM identique bit à bit à l'original émulé | `docs/son_banques.md` ; `git log`, `1354749` |
| `tools/native/systest.c` | la couche système se comporte de même sur chaque plate-forme : 77 vérifications, aucun échec sur macOS ni sous Vita3K | `docs/portage_natif.md`, « Portage Vita : premiers pas » |
| `tools/native/rentest.c` | les dorsals de rendu donnent la même image d'essai : écart moyen de 1,1 niveau entre une vraie PS Vita et la référence macOS | `docs/portage_natif.md`, « Rendu GXM pour la Vita » |
| `tools/pack/niveaux.py --verifier` | un niveau converti dans l'autre ordre des octets donne la même image native, revient à l'identique et se relit sans erreur | `docs/packs.md`, « Ordre des octets » |
| `tools/savetool.py check` | aller-retour exact sur les cinq sauvegardes du joueur | `docs/format_sauvegarde.md` |

### Les comparaisons d'image et de comportement en jeu

* Rendu : écran-titre et menu principal comparés aux captures rppc en 1024 × 768 : écart moyen 4,8 et 2,6 sur 255
  (`docs/portage_natif.md`, Rendu).
* Comportement : de nombreuses corrections ont été confirmées en comparant le natif aux instantanés rppc de
  l'original — position et cap de Murfy, caméra qui passe en `ODA_Mario`, types sonores des ailes de Murfy
  (chapitres 4 à 6).
* Mesures chiffrées en jeu : vol plané convergé vers −4,0 m/s ; danse des Ptizêtres à environ 193 °/s ; poings qui
  rebondissent sur les vitraux (chapitres 5 à 7).
* Parties jouées le 2026-12-13 sur macOS : fin d'Intro_10, rebords, voix et bandes noires des cinématiques, score
  de fin de niveau, sauvegarde et chargement, deux pouvoirs, film d'introduction. **Pas essayés** à cette date : la
  manette, les boss, les mini-jeux et niveaux bonus, l'album photo, les films de fin de niveau dans leur
  enchaînement, les mondes après Wood_11 (`docs/portage_natif.md`, « Parties jouées »).
* Cadence : `R3_PROF` mesure chaque zone de la trame, et `R3_BENCH` rejoue le même passage. Deux parties libres
  « ne se comparent pas à quelques pourcents près » (même document, « Fluidité sur Vita »).

### Ce qu'un banc prouve, et ce qu'il ne prouve pas

* **Identique au banc aléatoire** veut dire : identique sur les tirages où l'original s'exécute sans faute. Ce
  n'est pas une preuve d'équivalence. Les leçons des agents (`docs/decompilation.md`, vague 5) : le banc aléatoire
  laisse passer les conditions inversées sur des valeurs rares ; `GlobalAlloc` y rend 0, et le gestionnaire de
  mémoire n'y est testé que sur son chemin d'erreur ; les structures passées par valeur ne sont pas gérées.
* **Identique sur état réel** veut dire : identique sur les entrées que le jeu a réellement fournies pendant la
  capture, pour les branches prises. `snaptest` **ne compare pas la pile** : un résultat écrit dans la pile de
  l'appelant lui échappe. C'est ainsi que la condition 86 inversée est passée (`docs/portage_natif.md`, « Caméra
  figée de côté »).
* **Les erreurs qui n'existent qu'en 64 bits** (vues partielles, tailles en dur) sont invisibles aux deux bancs,
  qui exécutent du code PowerPC 32 bits. Seuls le jeu natif, ASan et les assertions statiques les révèlent.
* **Les erreurs propres à un compilateur** leur échappent aussi. Un tableau déclaré avec un seul élément marchait
  avec clang ; GCC en a déduit que la boucle s'arrêtait au premier, et la caméra était détruite au changement de
  niveau sur PS Vita (chapitre 6).
* **Une référence partage les erreurs de ce qu'elle a servi à écrire.** Les 62 zones du chargeur étaient identiques
  à `translate.py`, qui avait les deux mêmes trous en 32 bits : seul le jeu lancé les a montrés (chapitre 3).
* **Un émulateur n'est pas la console.** Vita3K jouait des films que la console refusait et ne borne pas la mémoire
  comme elle ; ses temps ne disent rien de la vraie machine (`docs/portage_natif.md`, « Portage Vita : premiers
  pas » et « Le jeu sur Vita »).
* **Les erreurs trouvées en jouant** montrent la limite : le tableau du chapitre 4 en compte plusieurs, toutes
  passées au travers du banc aléatoire, et certaines des captures.
* **Un écart propre au banc** n'est pas un échec : copies de pile jamais initialisée par l'original, registre non
  défini laissé par une fonction de bibliothèque. Ils sont nommés un par un dans `docs/decompilation.md`.
* **Un bug de l'original pris pour une erreur, ou l'inverse** : l'audit indépendant du 2026-12-08 a relu les 46
  entrées de `docs/bugs_originaux.md` dans l'assembleur ; deux étaient fausses, et une condition inversée du C
  avait été prise pour un bug de l'original (`docs/decompilation.md`). Deux autres entrées ont été retirées pour la
  même raison à la vague 6.

## Où ça vit

| | |
|---|---|
| le banc aléatoire | `tools/difftest2.py`, `difftest.py`, `suite.py`, `benchcache.py`, `icall.py`, `imports.py`, `platform_handlers.py`, `cw_demangle.py`, `pefemu.py`, `pefreloc.py`, `build_unicorn_g4.sh` |
| le banc sur états réels | `tools/snaptest.py`, `graft.py`, `snapindex.py` ; capture dans le clone local de rppc (`darwin-user/process.c`, hors dépôt) ; instantanés dans `$R3ENV/snap*` |
| l'avancement | `tools/status.py`, `build/difftest.json`, `build/suite/bilan.txt`, `build/a_verifier.tsv` |
| la couverture et le plan | `tools/uncaptured.py`, `tools/ai_usage.py`, `tools/plan_capture/`, `docs/plan_capture.md`, `docs/couverture_captures.md` |
| les contrôles de forme | `tools/native/asmdiff.py`, `tools/check64.py`, `tools/loader/ldrtest.c`, `ldrcompare.py`, `tools/sound/sndtest.*`, `tools/savetool.py` |
| les bancs du portage | `tools/native/systest.c`, `tools/native/rentest.c`, `tools/loader/vita3k_ldrtest.sh`, `tools/native/vita3k_systest.sh`, `tools/native/vita3k_rentest.sh`, `port/r3_prof.c` |
| les outils d'analyse | `tools/disas.py`, `fundump.py`, `leafdump.py`, `survey.py`, `reach.py`, `tb_names.py`, `ppcdis.py` |
| l'original | `tools/rsession.py` |
| les constats | `docs/decompilation.md` (« Code recompilé », « Bancs », « Banc sur états de jeu réels », « État »), `docs/bugs_originaux.md` |

## Ce qui n'est pas établi

* **L'état du banc après le 2026-12-10** n'a pas de bilan : `docs/decompilation.md` (« État ») dit que les vagues
  21 et 22 et les corrections natives ont été vérifiées fonction par fonction, « sans nouvelle suite complète ».
* **Les « claviers morts » de rppc** en mode fenêtre : cause non trouvée.
* **Les 536 fonctions non vérifiées au banc aléatoire** (vague 10) sont « couvertes en partie » par les greffes :
  la part exacte n'est pas donnée.
* **Les entrées de `docs/bugs_originaux.md` §1** n'ont pas toutes été observées en jeu ; celles qui ne sont vérifiées
  qu'au banc aléatoire « restent à confirmer sur des captures ».
* **Aucune comparaison d'image en jeu** (hors titre et menu) et aucune comparaison automatique de comportement
  entre le natif et l'original n'existent dans les sources lues (le banc de rendu compare les dorsals entre eux,
  pas au jeu d'origine) : les confirmations en jeu sont faites au cas par cas.
