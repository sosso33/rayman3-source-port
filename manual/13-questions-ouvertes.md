# 13. Questions ouvertes

← [Sommaire](README.md) · précédent : [Les preuves](12-les-preuves.md)

---

## En bref

Ce chapitre rassemble ce qui n'est pas connu. Il dit aussi ce qui a déjà été **écarté**, ce qui est aussi utile, parce
que cela évite de refaire une recherche.

Les questions ouvertes du projet sont de cinq sortes :

* **le jeu au-delà des premiers niveaux** : le portage natif a été joué jusqu'à Intro_20 et dans quelques niveaux
  choisis ; le reste n'a été que chargé, Rayman immobile ;
* **des champs et des rôles devinés** : beaucoup de noms dans le code portent la mention « supposé », et quelques
  structures ne sont connues que par leur taille ;
* **ce qu'aucun banc ne peut vérifier** : le code mort, les fonctions que le jeu n'appelle jamais, et ce qui n'existe
  qu'en natif ;
* **des choses à confirmer en jouant** : des corrections faites, prouvées sur des instantanés, mais pas encore vues par
  un joueur ;
* **des contradictions entre documents**, relevées en écrivant ce manuel le 12 décembre. Elles ont été **tranchées
  dans `docs/`** le même jour, chacune en revenant aux données ou au code ; ce chapitre, régénéré après, dit ce qui en
  est sorti. Les chapitres 1 à 12, eux, restent à l'instantané `cd3b67b` et portent encore certains des anciens
  énoncés (liste plus bas).

## En détail

### Le jeu au-delà des premiers niveaux

* Dix niveaux de la suite (Sk8_00, Swamp_60, Sea_10, Mount_50, Tower_40, Knaar_70, Fact_34, Lept_15, Endgame, Intro_15)
  ont été chargés directement et ont tourné 35 s chacun **sans plantage**, Rayman immobile : ennemis, mécanismes et
  cinématiques ne sont pas couverts (`docs/portage_natif.md`, « Risques pour la suite du jeu »).
* Les corrections les plus récentes ont été faites dans Intro_10, Intro_15, Intro_17, Intro_20, Wood_10, Wood_11 et
  Menu_00 ; d'autres défauts du même type (vues partielles, tailles en dur, tables incomplètes) sont attendus ailleurs
  (chapitre 11).
* Les étapes de capture jamais jouées couvrent la manette, la souris, l'écran partagé, les miroirs et portails, les
  lumières dynamiques particulières, l'eau, la chaleur et l'herbe, le mode photo, les pages bonus, la fin de partie
  (`docs/plan_capture.md`, « Synthèse » ; la plupart « supposé »).

### À confirmer en jouant

D'après `docs/portage_natif.md` (« Premières parties jouées ») :

* la fin d'Intro_10 (piloter Murfy à l'embranchement du nœud 24) ;
* la reprise d'un lum manqué au premier tour ;
* l'accroche aux rebords, après la correction de `fn_p_stAffectOperator` ;
* le compteur à chiffres et l'écran de score de fin de niveau ;
* les voix de cinématique au loin (cas signalé non reproduit) ;
* les bandes noires et le compteur d'une cinématique (cas signalé non reproduit) ;
* le thème mis en pause au passage au menu (« à confirmer sur l'original ») ;
* le reflet de l'eau d'Intro_15 limité aux objets marqués (« à confirmer sur l'original », commit `f6cff74`).

### Rôles devinés et structures incomplètes

* **Les modes du moteur** : leurs valeurs sont celles de l'original. Le mode 9 est « en jeu » : `fn_vChooseTheGoodInit`
  (`src/gam/gam_level.c`) y passe à la fin de chaque initialisation, et `src/main/main.c` le nomme désormais ainsi
  (il l'appelait « changement de niveau »). Les modes 2 (arrêt, posé quand la sortie est demandée), 3, 6, 8 et 10
  gardent des noms « supposé » (chapitre 2).
* **L'IA** : types de nœuds et de valeurs « supposé » ; cibles inconnues des nœuds 21, 26, 28, 31, 35 et des variables 14
  et 23 (chapitre 4).
* **Les données** : `GLI_BIG_GLOBALS->ulUnknown5a594` ; les blocs de dynamique, de
  compte rendu et d'entrée SAI connus seulement par leur taille HD ; 25 en-têtes à vues partielles avec bourrage « à
  revoir » ; plusieurs vues d'une même structure (secteurs, caméras, objets de collision, cinématiques, blocs de
  mémoire, micros) (chapitres 3, 5, 6 ; `README.md`, « Structures »).
* **Le son** : plusieurs champs des banques (drapeaux 4 et 0x20 des sons, deux réels des sons, deux champs des
  événements, premier réel des aléatoires ; les drapeaux 8, volume 3D, et 0x10, panoramique, sont établis,
  `docs/son_banques.md` §2) ; le déroulé de `GetNextPart` à plusieurs parties, jamais lu à la main mais exécuté tel
  quel par la machine virtuelle du portage, ce qui ôte l'obstacle (§4.3) ; l'ordre gauche/droite de la stéréo sur
  Mac ; les noms de banques des procédures 781 et 782 ; le comportement fin d'usnd (canal, sémaphores,
  fonction de fin, vol de voix) (chapitre 9).
* **Les vidéos** : le rôle du booléen de `PlayMovie` (chapitre 7).
* **Les sauvegardes** : les bits d'état des niveaux (« très probablement » ceux de `global save`) ; la frontière des
  niveaux entre environnements, « supposée » (chapitre 3).
* **Le portage Mac** : l'ordre de démarrage de `CMacGame::Run` ; le mode « trame lente » d'IndirectX (chapitre 2).

### Ce qu'aucun banc ne vérifie

* 402 fonctions de l'IA absentes des données, et 235 fonctions inatteignables en jeu par d'autres raisons (chapitre 12).
* Les fonctions natives seulement (`VIDSPE_fn_vPlayVideoNow`) et une fonction écrite d'après l'assembleur non vérifiée
  (`AGO3_DigitalScoreDisplay_vDesInit`).
* Les erreurs propres au 64 bits, que seuls le jeu natif et AddressSanitizer révèlent.
* Le rendu Vulkan, contre l'original, hors de l'écran-titre et du menu principal.

### Points ouverts du portage

* **Données PC dans le jeu natif** : textures par CD à réunir, dossiers `drivers` et `Mac Strings` absents, carte
  d'éclairage introuvable, ordre des mots des images source « à vérifier » (chapitres 3 et 8).
* **Chargeur** : une seule zone de transition à la fois ; restauration des pointeurs externes sans le test de plage
  (chapitre 3).
* **Mémoire** : deux globales pour une adresse (micros) ; pic de mémoire du GPU au chargement, interne au pilote Metal ;
  bloc binaire de 18 Mo peut-être inutile avec le chargeur natif, « à mesurer » (chapitres 8 et 11).
* **Débordements ASan** listés à la vague 20, dont l'état actuel n'est pas repris (chapitre 11).
* **`char` signé**, **bibliothèque mathématique** : décisions non prises (chapitre 11).
* **Rendu** : fond 3D de l'écran-titre plus sombre ; normale par défaut d'un sommet sans normale ; teinte des pierres
  d'Intro_10, dont la correction n'est pas confirmée ; fines stries sur les faces presque coplanaires (chapitre 8).
* **Plates-formes** : aucune autre que macOS arm64 n'est construite ni essayée.

### Contradictions entre les sources : tranchées le 2026-12-12

La première écriture de ce manuel (instantané `cd3b67b`) en avait relevé quinze. Toutes ont été réglées dans
`docs/`, `README.md` et deux commentaires de code par le commit `98ae07e`, chacune revérifiée sur les données ou le
code ; aucune n'a été tranchée ici.

| sujet | ce qui est établi | où |
|---|---|---|
| nombre de thèmes musicaux | 804 programmes = 803 thèmes de niveau (répartis dans 59 banques, 264 thèmes distincts, recopiés dans chaque banque qui les emploie) + le gestionnaire de `themeprog.hxc` ; le « 799 » d'Intro_20 était le compte d'un relevé antérieur | `docs/son_banques.md` §4.3 ; `docs/portage_natif.md`, Intro_20 |
| modèle commun des thèmes | pas tous : 664 suivent le modèle, 97 une variante de 661 octets à une partie, 42 sont écrits à la main (Intro_10 à Intro_20, Sk8, Menu_00, Staff, Tower_40) ; la machine virtuelle exécute les 803 | `docs/son_banques.md` §4.3 |
| images 24 bits d'IndirectX | en R, G, B, lues comme un mot gros-boutiste ; « B, G, R » était l'hypothèse corrigée le 2026-12-10 (commit `ef02353`) | `docs/bugs_originaux.md` §5 |
| `SND_fn_bIsSoundPlaying` en natif | corrigé le 2026-12-11 (commit `c1bf221`) | `docs/son_usnd.md`, « Portage 64 bits » |
| dorsal de son, VM des thèmes | dorsal `sdl3` depuis le 2026-12-10 (`null` reste le défaut de `build.sh`) ; VM des thèmes faite, partie de sortie le 2026-12-11 | `docs/son_usnd.md` ; `docs/son_banques.md` §6.1 bis |
| `drivers/themeprog.hxc` | identique sur Mac et PC ; seul `themeprog.hxb`, inutile au jeu, est propre au Mac | `docs/donnees_jeu.md` |
| sons à 44 kHz de la Xbox | 15 : les 6 déjà à 44 kHz sur Mac et 9 montés (5 `OI_Diamond*`, `AWb_RiverMedium01`, trois `BA_AirSpray`) | `docs/son_hd_xbox360.md` |
| drapeaux des sons | 8 : volume 3D ; 0x10 : panoramique (même test sur PC) ; 4 et 0x20 restent ouverts | `docs/son_banques.md` §2 et §8 |
| problèmes 64 bits connus | 229 à la création de `check64.py`, 237 au début de la vague 15, 6 après, 3 depuis la vague 18, tous dans `src/mnc/mnc.c` | `README.md`, « Vérification 64 bits » ; `tools/check64_base.txt` |
| bilan du banc | dernière suite complète : 2 929 identiques, 3 en échec expliqués (2026-12-10) ; les vagues 21, 22 et les corrections natives sont vérifiées fonction par fonction, sans nouvelle suite | `README.md`, fin de « État » |
| compilation 64 bits | l'en-tête de `docs/portage_natif.md` est daté : `src/` compile et tourne en natif depuis la vague 15 | `docs/portage_natif.md`, en-tête |
| dorsal de rendu | dorsals `vulkan` (défaut) et `null` | en-tête de `port/glue/d3d8.c` |
| pistes des `.bik` | 1 piste, ou 5 pour les films parlés (une par langue) | `docs/donnees_jeu.md` |
| mot +0 de l'en-tête d'un niveau | `PLD_tdstLevelHeader.ulFixChecksum`, jamais égal à la somme du fixe dans les niveaux Mac (message sans conséquence) | `docs/donnees_jeu.md` ; `docs/bugs_originaux.md`, « Données du jeu » |
| échec de `MEC_fn_vDynamicComputeAbsoluteMatrix` | mémoire non initialisée de l'original (`MAT_fn_vCompose`, type tiré au hasard par le banc) ; la note « non établie » de la vague 5 est annotée | `README.md` ; `docs/bugs_originaux.md` |
| modes du moteur | 9 = en jeu ; `src/main/main.c` corrigé (nom de macro seulement, valeur inchangée) | `src/main/main.c`, `src/gam/gam_level.c` |

**Ce que les chapitres 1 à 12 disent encore à l'ancienne** (instantané `cd3b67b`, non régénérés) : le chapitre 2 sur
les noms des modes, le chapitre 3 sur le mot +0 de l'en-tête (« à établir »), le chapitre 8 sur l'ordre des images
24 bits (signalé comme contradiction), le chapitre 9 sur le nombre et le modèle des thèmes, les drapeaux des sons et
`SND_fn_bIsSoundPlaying`. Le tableau ci-dessus l'emporte ; une régénération complète les alignera.

### Ce qui a été écarté

Ces pistes ont été examinées et fermées ; les rouvrir demanderait un fait nouveau.

* **Les démos enregistrées** ne jouent pas à l'écran-titre : c'est une vidéo ; le système de démos est du code mort dans
  la version livrée (`docs/couverture_captures.md`).
* **L'option `-level:`** est sans effet sur Mac : le portage Mac ne remplit pas la ligne de commande (`README.md`).
* **Les banques d'animations `ani%d`** n'existent ni sur Mac ni sur PC (`docs/portage_natif.md`, vague 18).
* **Les 149 pointeurs de fonction nuls** des tables natives sont tous sans effet (`docs/portage_natif.md`, « Risques »).
* **Les opérations de texture `PREMODULATE` et `BUMPENVMAP`** ne sont jamais demandées par le jeu (même section).
* **L'avertissement ERM 73 de Knaar_70** vient des données, pas du portage, et ne fait rien d'autre que dans l'original
  (même section).
* **Le micro unique** n'est pas la cause des voix muettes au loin (`docs/portage_natif.md`, « Voix de cinématique »).
* **L'émulation de l'arrondi de la profondeur D24** n'a pas été nécessaire pour les surfaces qui clignotaient : c'était
  le masque de dessin (même document, « Reflet de l'eau incomplet »).
* **Les textures 16 bits pour gagner de la mémoire** : la piste tombe, les textures du jeu étant en 24 et 32 bits
  (`docs/portage_natif.md`, « Mémoire »).
* **Les sons Xbox 360 comme source « HD »** : aucun gain de bande sur le Mac (`docs/son_hd_xbox360.md`).
* **Les noms d'objets dans les `.dbg` HD** : il n'y en a aucun ; les noms sont dans les `.lvl` HD
  (`docs/format_dbg_hd.md`).
* **Plusieurs « bugs de l'original »** étaient des conditions inversées du C : `COL_fn_vAddInStaticCollisionTable`,
  `fn_p_st3DProc` (vague 6), `TFMT_pszReadNextChar` (audit), le bloc du plafond de `MEC_fn_vGiObstacleManagement`
  (vague 10). Deux autres entrées étaient fausses (`DEMO_fn_vLoadFromFile`, `fn_iAppendKey`) (`README.md` ;
  `docs/bugs_originaux.md`, « Entrées retirées »).
* **La stratégie des poignées de 32 bits** pour les données (zones dans une arène de moins de 4 Go) a été écartée au
  profit de la traduction hybride au chargement (`docs/portage_natif.md` §4).

## Où ça vit

| | |
|---|---|
| les incertitudes de chaque sujet | `docs/portage_natif.md` (« À vérifier », problèmes ouverts de la vague 20, « Risques »), `docs/son_usnd.md` (« Écarts et incertitudes »), `docs/son_banques.md` §8, `docs/son_hd.md` §7, `docs/son_hd_xbox360.md` §7, `docs/hd_xbox360.md` §7, `docs/format_dbg_hd.md` §6, `docs/format_sauvegarde.md` (« Progression ») |
| ce qui n'est pas vérifiable | `docs/plan_capture.md` (« Inatteignables en jeu »), `docs/couverture_captures.md`, `build/a_verifier.tsv` |
| les bugs de l'original et les entrées retirées | `docs/bugs_originaux.md` |
| l'historique des corrections | `README.md` (« Banc sur états de jeu réels », « État »), `git log` |
| les noms « supposé » | les commentaires de `src/` (recherche du mot « supposé ») |
