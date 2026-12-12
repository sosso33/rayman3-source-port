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
* **des contradictions entre documents**, relevées en écrivant ce manuel. Elles ne sont pas tranchées ici : le manuel
  n'est pas une source, et c'est dans `docs/` qu'elles devront être réglées.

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

* **Les modes du moteur** : leurs valeurs sont celles de l'original, mais leurs noms diffèrent d'un fichier à l'autre
  (`src/main/main.c` contre `src/gam/gam_level.c`), et plusieurs sont « supposé » (chapitre 2).
* **L'IA** : types de nœuds et de valeurs « supposé » ; cibles inconnues des nœuds 21, 26, 28, 31, 35 et des variables 14
  et 23 (chapitre 4).
* **Les données** : le mot +0 de l'en-tête d'un niveau ; `GLI_BIG_GLOBALS->ulUnknown5a594` ; les blocs de dynamique, de
  compte rendu et d'entrée SAI connus seulement par leur taille HD ; 25 en-têtes à vues partielles avec bourrage « à
  revoir » ; plusieurs vues d'une même structure (secteurs, caméras, objets de collision, cinématiques, blocs de
  mémoire, micros) (chapitres 3, 5, 6 ; `README.md`, « Structures »).
* **Le son** : plusieurs champs des banques ; le déroulé de `GetNextPart` à plusieurs parties ; l'ordre gauche/droite de
  la stéréo sur Mac ; les noms de banques des procédures 781 et 782 ; le comportement fin d'usnd (canal, sémaphores,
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

### Contradictions et passages périmés relevés entre les sources

Aucun n'a été corrigé dans `docs/` pour écrire ce manuel ; ils sont listés pour qu'une prochaine passe les règle à la
source.

| sujet | ce que disent les sources | statut probable |
|---|---|---|
| nombre de thèmes musicaux | 803 (`docs/son_banques.md` §4.3), 804 programmes de thème (même document, résumé), 799 programmes (`docs/portage_natif.md`, Intro_20) | non réconcilié ; peut-être des ensembles différents (thèmes de niveau, programmes en tout, programmes d'un relevé) |
| modèle commun des thèmes | « tous sortent d'un même modèle » et un programme « hors modèle » de 4 405 octets, dans la même section | à préciser |
| images 24 bits d'IndirectX | « en B, G, R » (`docs/bugs_originaux.md` §5) contre « R, V, B, retournées » (`docs/portage_natif.md`, corrigé le 2026-12-10) | `bugs_originaux.md` non mis à jour |
| `SND_fn_bIsSoundPlaying` en natif | « plantage en natif », « snd.c devrait » (`docs/son_usnd.md`) contre corrigé (`docs/portage_natif.md`, commit `c1bf221`) | `son_usnd.md` non mis à jour |
| dorsal de son | `docs/son_usnd.md` décrit SDL3 comme « ensuite » ; `docs/son_banques.md` §6.1 bis dit la VM des thèmes « étape 2 » et les thèmes joués en boucle | passages datés, dépassés par la suite des mêmes documents |
| `drivers/themeprog.hxc` | « Mac seulement ; l'exe PC les réclame (supposé) » (`docs/donnees_jeu.md`) contre identique dans l'installateur PC, seul `.hxb` absent (`docs/son_banques.md`, vérifié le 2026-12-10) | `donnees_jeu.md` non mis à jour |
| sons à 44 kHz de la Xbox | 10 bruitages (`docs/son_hd_xbox360.md`, résumé) contre 15 sons (même document, tableau §6) | à préciser |
| rôle des drapeaux des sons | « effet lu en partie » (`docs/son_banques.md` §8) contre rôle établi des drapeaux 8, 0x10, 0x20 (§9) | §8 non mis à jour |
| problèmes 64 bits connus | 229 (`README.md`, « Vérification 64 bits »), 237 → 6 (vague 15), 3 (vague 18) | chiffres datés différemment, non réconciliés |
| bilan du banc | la section « État » du README finit à 2 674 / 2 / 448 (2026-12-08) ; la liste des vagues va jusqu'à 2 929 / 3 (2026-12-10) | ordre de la page trompeur |
| compilation 64 bits | « Aujourd'hui, src/ ne compile pas en 64 bits » (en-tête de `docs/portage_natif.md`) | inventaire du 2026-12-08, dépassé |
| dorsal de rendu | « dorsal null aujourd'hui » (en-tête de `port/glue/d3d8.c`) | commentaire de code périmé |
| pistes des `.bik` | « 1 ou 5 pistes audio » (`docs/donnees_jeu.md`) contre « une piste par langue » (`docs/portage_natif.md`) | conciliables, non dit |
| cause de l'échec de `MEC_fn_vDynamicComputeAbsoluteMatrix` | « non établie » (vague 5) contre « mémoire non initialisée dans l'original » (bilan du chargeur) | la note de la vague 5 n'a pas été reprise |
| numérotation des modes du moteur | 9 = changement de niveau (`src/main/main.c`) contre 5 = changement de niveau, 9 = en jeu (`src/gam/gam_level.c`) | noms « supposé » des deux côtés |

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
