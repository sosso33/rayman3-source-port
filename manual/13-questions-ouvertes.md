# 13. Questions ouvertes

*[English version](en/13-questions-ouvertes.md)*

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
* **des choses à confirmer en jouant** : la plupart l'ont été le 13 décembre ; il en reste deux, à comparer à
  l'original, et tout ce qui touche à la manette sur Mac ;
* **des contradictions entre documents**, relevées en écrivant ce manuel le 12 décembre. Elles ont été **tranchées
  dans `docs/`** le même jour, chacune en revenant aux données ou au code ; ce chapitre dit ce qui en est sorti, et
  les chapitres qui en portaient les anciens énoncés ont été alignés.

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

* le thème mis en pause au passage au menu (« à confirmer sur l'original ») ;
* le reflet de l'eau d'Intro_15 limité aux objets marqués (« à confirmer sur l'original », commit `f6cff74`).

**Confirmés en jouant** le 2026-12-13 (même document, « Parties jouées ») : la fin d'Intro_10 avec Murfy piloté jusqu'à
l'embranchement, la reprise d'un lum manqué, l'accroche aux rebords, les voix de cinématique au loin, les bandes noires,
le compteur à chiffres et l'écran de score ; et aussi sauvegarde et chargement, deux pouvoirs de Rayman, le film
d'introduction.

**Pas encore essayés en natif** (même section) : la manette, les boss, les mini-jeux et niveaux bonus, l'album photo, les
films de fin de niveau dans leur enchaînement réel, les mondes après Wood_11.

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
  mémoire, micros) (chapitres 3, 5, 6 ; `docs/decompilation.md`, « Structures »).
* **Le son** : plusieurs champs des banques (drapeau 4 des sons, deux réels des sons, deux champs des
  événements, premier réel des aléatoires ; les drapeaux 8, volume 3D, 0x10, panoramique, et 0x20, hauteur 3D, sont établis,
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
* Le rendu Vulkan, contre l'original, hors de l'écran-titre et du menu principal ; le rendu GXM n'est comparé qu'au rendu
  macOS, sur une scène d'essai (chapitre 8).

### Points ouverts du portage

* **Chargeur** : une seule zone de transition à la fois ; restauration des pointeurs externes sans le test de plage
  (chapitre 3).
* **Mémoire** : deux globales pour une adresse (micros) ; pic de mémoire du GPU au chargement, interne au pilote Metal ;
  petits blocs (45 Mo), « reste à voir » (chapitres 8 et 11).
* **Débordements ASan** listés à la vague 20, dont l'état actuel n'est pas repris (chapitre 11).
* **`char` non signé** dans les deux constructions, à confirmer contre CodeWarrior ; **bibliothèque mathématique** :
  décision non prise (chapitre 11).
* **Manette sur Mac** : axes bruts de l'appareil, dont la correspondance reste à reprendre (chapitre 10).
* **Rendu** : fond 3D de l'écran-titre plus sombre ; normale par défaut d'un sommet sans normale ; teinte des pierres
  d'Intro_10, dont la correction n'est pas confirmée ; fines stries sur les faces presque coplanaires (chapitre 8).
* **Effets de la Xbox** : aucun n'est comparé à une capture de la console ; correction de couleur des reflets, second
  effet d'écran et nuanceurs des personnages à lire (`docs/xbox_rendu.md` §7).
* **PS Vita** : saccades tant que le cache des nuanceurs se remplit ; textures compressées, invites de boutons
  PlayStation et écrans de chargement 16:9 restent à faire dans le moteur (`docs/pack_vita.md`).
* **Plates-formes** : seules macOS arm64 et la PS Vita sont jouées ; Windows x64 est construit et essayé sous Wine
  seulement, jamais sur un vrai PC, et la version Mac Intel sous Rosetta seulement (`docs/portage_natif.md`, « Windows
  x64 » et « Mac Intel »).

### Réglé depuis le 2026-12-12

* **Données PC** : le jeu se lance sur une installation PC, sans rien convertir. Les deux archives de textures sont
  réunies en une archive virtuelle, qui contient aussi la carte d'éclairage dite introuvable ; les dossiers absents sont
  sans effet ; les images se lisent comme celles du Mac (`docs/portage_natif.md`, « Données PC » ; chapitre 3).
* **La cadence sur Mac** : chutes passagères à 36 images par seconde, dues à la synchronisation adaptative d'origine, et
  plafond à 54, dû aux sommeils trop longs de macOS (même document, « Synchronisation adaptative » et « Profileur
  intégré »).
* **L'image étirée en écran large** (« Écran large », chapitre 8).
* **Le stick droit** ne tournait pas la caméra : bug de l'original, corrigé dans le natif seulement
  (`docs/bugs_originaux.md` §1).
* **Le thème de début de niveau entendu deux fois** (chapitre 9).

### Contradictions entre les sources : tranchées le 2026-12-12

La première écriture de ce manuel (instantané `cd3b67b`) en avait relevé une quinzaine. Toutes ont été réglées dans
`docs/`, `README.md` (aujourd'hui `docs/decompilation.md`) et deux commentaires de code par le commit `98ae07e`,
chacune revérifiée sur les données ou le code ; aucune n'a été tranchée ici.

| sujet | ce qui est établi | où |
|---|---|---|
| nombre de thèmes musicaux | 804 programmes = 803 thèmes de niveau (répartis dans 59 banques, 264 thèmes distincts, recopiés dans chaque banque qui les emploie) + le gestionnaire de `themeprog.hxc` ; le « 799 » d'Intro_20 était le compte d'un relevé antérieur | `docs/son_banques.md` §4.3 ; `docs/portage_natif.md`, Intro_20 |
| modèle commun des thèmes | pas tous : 664 suivent le modèle, 97 une variante de 661 octets à une partie, 42 sont écrits à la main (Intro_10 à Intro_20, Sk8, Menu_00, Staff, Tower_40) ; la machine virtuelle exécute les 803 | `docs/son_banques.md` §4.3 |
| images 24 bits d'IndirectX | en R, G, B, lues comme un mot gros-boutiste ; « B, G, R » était l'hypothèse corrigée le 2026-12-10 (commit `ef02353`) | `docs/bugs_originaux.md` §5 |
| `SND_fn_bIsSoundPlaying` en natif | corrigé le 2026-12-11 (commit `c1bf221`) | `docs/son_usnd.md`, « Portage 64 bits » |
| dorsal de son, VM des thèmes | dorsal `sdl3` depuis le 2026-12-10 (et par défaut dans `tools/native/build.sh` depuis le 2026-12-23) ; VM des thèmes faite, partie de sortie le 2026-12-11 | `docs/son_usnd.md` ; `docs/son_banques.md` §6.1 bis |
| `drivers/themeprog.hxc` | identique sur Mac et PC ; seul `themeprog.hxb`, inutile au jeu, est propre au Mac | `docs/donnees_jeu.md` |
| sons à 44 kHz de la Xbox | 15 : les 6 déjà à 44 kHz sur Mac et 9 montés (5 `OI_Diamond*`, `AWb_RiverMedium01`, trois `BA_AirSpray`) | `docs/son_hd_xbox360.md` |
| drapeaux des sons | 8 : volume 3D ; 0x10 : panoramique (même test sur PC) ; 0x20 : hauteur 3D ; 4 reste ouvert | `docs/son_banques.md` §2 et §8 |
| problèmes 64 bits connus | 229 à la création de `check64.py`, 237 au début de la vague 15, 6 après, 3 depuis la vague 18, tous dans `src/mnc/mnc.c` | `docs/decompilation.md`, « Vérification 64 bits » ; `tools/check64_base.txt` |
| bilan du banc | dernière suite complète : 2 929 identiques, 3 en échec expliqués (2026-12-10) ; les vagues 21, 22 et les corrections natives sont vérifiées fonction par fonction, sans nouvelle suite | `docs/decompilation.md`, fin de « État » |
| compilation 64 bits | l'en-tête de `docs/portage_natif.md` est daté : `src/` compile et tourne en natif depuis la vague 15 | `docs/portage_natif.md`, en-tête |
| dorsal de rendu | dorsals `vulkan` (défaut) et `null` ; `gxm` depuis le 2026-12-13, sur Vita | en-tête de `port/render/r3_render.h` |
| pistes des `.bik` | 1 piste, ou 5 pour les films parlés (une par langue) | `docs/donnees_jeu.md` |
| mot +0 de l'en-tête d'un niveau | `PLD_tdstLevelHeader.ulFixChecksum`, jamais égal à la somme du fixe dans les niveaux Mac (message sans conséquence) | `docs/donnees_jeu.md` ; `docs/bugs_originaux.md`, « Données du jeu » |
| échec de `MEC_fn_vDynamicComputeAbsoluteMatrix` | mémoire non initialisée de l'original (`MAT_fn_vCompose`, type tiré au hasard par le banc) ; la note « non établie » de la vague 5 est annotée | `docs/decompilation.md` ; `docs/bugs_originaux.md` |
| modes du moteur | 9 = en jeu ; `src/main/main.c` corrigé (nom de macro seulement, valeur inchangée) | `src/main/main.c`, `src/gam/gam_level.c` |

Les chapitres qui les signalaient (2, 3, 5, 7, 8, 9, 11 et 12) ont été régénérés au même commit : leurs passages
« Ce qui n'est pas établi » ne les listent plus, et leurs « En détail » donnent la réponse établie.

### Ce qui a été écarté

Ces pistes ont été examinées et fermées ; les rouvrir demanderait un fait nouveau.

* **Les démos enregistrées** ne jouent pas à l'écran-titre : c'est une vidéo ; le système de démos est du code mort dans
  la version livrée (`docs/couverture_captures.md`).
* **L'option `-level:`** est sans effet sur Mac : le portage Mac ne remplit pas la ligne de commande
  (`docs/decompilation.md`).
* **Les banques d'animations `ani%d`** n'existent ni sur Mac ni sur PC (`docs/portage_natif.md`, vague 18).
* **Les 149 pointeurs de fonction nuls** des tables natives sont tous sans effet (`docs/portage_natif.md`, « Risques »).
* **Les opérations de texture `PREMODULATE` et `BUMPENVMAP`** ne sont jamais demandées par le jeu (même section).
* **L'avertissement ERM 73 de Knaar_70** vient des données, pas du portage, et ne fait rien d'autre que dans l'original
  (même section).
* **Le micro unique** n'est pas la cause des voix muettes au loin (`docs/portage_natif.md`, « Voix de cinématique »).
* **L'émulation de l'arrondi de la profondeur D24** n'a pas été nécessaire pour les surfaces qui clignotaient : c'était
  le masque de dessin (même document, « Reflet de l'eau incomplet »).
* **Les textures 16 bits pour gagner de la mémoire** : piste fermée sur Mac, où les textures chargées sont en 24 et
  32 bits (`docs/portage_natif.md`, « Mémoire »), mais **rouverte et suivie sur la Vita**, avec le mode 16 bits du jeu.
* **Fixer les fils sur des cœurs de la Vita** : d'abord accusé d'une régression, sans effet en réalité ; laissé en réglage
  (même document, « Fil de rendu »).
* **Le mode ARM au lieu de Thumb** sur la Vita : plus lent, 24,63 ms contre 23,81 (« Fluidité sur Vita »).
* **Rendre au système la mémoire libérée** après un chargement, sous macOS : sans effet (« Mémoire, deuxième passe »).
* **Le jeu de niveaux de la version HD** : gain faible, gardé comme option expérimentale (`docs/hd_niveaux.md`,
  chapitre 11).
* **Les sons Xbox 360 comme source « HD »** : aucun gain de bande sur le Mac (`docs/son_hd_xbox360.md`) ;
  la Xbox de 2003 non plus (`docs/xbox_2003.md` §4).
* **Les noms d'objets dans les `.dbg` HD** : il n'y en a aucun ; les noms sont dans les `.lvl` HD
  (`docs/format_dbg_hd.md`).
* **Plusieurs « bugs de l'original »** étaient des conditions inversées du C : `COL_fn_vAddInStaticCollisionTable`,
  `fn_p_st3DProc` (vague 6), `TFMT_pszReadNextChar` (audit), le bloc du plafond de `MEC_fn_vGiObstacleManagement`
  (vague 10). Deux autres entrées étaient fausses (`DEMO_fn_vLoadFromFile`, `fn_iAppendKey`) (`docs/decompilation.md` ;
  `docs/bugs_originaux.md`, « Entrées retirées »).
* **La stratégie des poignées de 32 bits** pour les données (zones dans une arène de moins de 4 Go) a été écartée au
  profit de la traduction hybride au chargement (`docs/portage_natif.md` §4).

## Où ça vit

| | |
|---|---|
| les incertitudes de chaque sujet | `docs/portage_natif.md` (« À vérifier », problèmes ouverts de la vague 20, « Risques »), `docs/son_usnd.md` (« Écarts et incertitudes »), `docs/son_banques.md` §8, `docs/son_hd.md` §7, `docs/son_hd_xbox360.md` §7, `docs/hd_xbox360.md` §7, `docs/format_dbg_hd.md` §6, `docs/format_sauvegarde.md` (« Progression »), `docs/xbox_rendu.md` §7, `docs/plan_ameliorations.md` §7, `docs/pack_vita.md` (« Plus tard ») |
| ce qui n'est pas vérifiable | `docs/plan_capture.md` (« Inatteignables en jeu »), `docs/couverture_captures.md`, `build/a_verifier.tsv` |
| les bugs de l'original et les entrées retirées | `docs/bugs_originaux.md` |
| l'historique des corrections | `docs/decompilation.md` (« Banc sur états de jeu réels », « État »), `git log` |
| les noms « supposé » | les commentaires de `src/` (recherche du mot « supposé ») |
