# Niveaux de Rayman 3 HD contre Mac : ce qu'ils changent au jeu (mesures du 14 décembre 2026)

*[English version](en/hd_niveaux.md)*

But : décider si le jeu de niveaux HD (`r3pack.py --jeu=hd`, `packs.md`) vaut son coût. Trois mesures, sur les
données Xbox 360 (intactes) et Mac 1.0.2.

## 1. IA (`tools/hd/ia_diff.py` → `build/hd/ia_diff.json`)

Comportements appariés par `tools/hd/noms.py` (modèles dans l'ordre, noms HD des comportements), puis comparés nœud
par nœud, valeurs comprises (identifiants ramenés à la numérotation Mac, constantes ; références comparées par
genre).

| | Comportements |
|---|---|
| appariés | 10 871 |
| identiques | 10 015 (92 %) |
| identiques une fois retirés les appels de succès | 64 |
| autres écarts | 792, dont 614 dans 4 modèles |

**Succès et trophées.** 12 succès Xbox (`ArcadeInfo.xml` : identifiants 1–6, 8–12, 15), 12 trophées PS3
(`TROPHY.TRP`, noms et descriptions en anglais et en français). Deux procédures HD les servent :
- **877 (numéro du succès)** : 877(10) au ramassage d'un superpouvoir (`YAM_mPowerz`, 62 appels) = « Superpouvoirs
  en force » ; 877(12) dans le menu photo du réalisateur = « Journaliste junior » ; 877(9) dans la cinématique de
  Murfy d'intro_15 = « La main sur le prix ». Les numéros sont ceux des succès Xbox ;
- **878 (compteur, puis deux variables du perso)** : 878(4) caméléons détectés (`NIK_mChameleon`) = Matuvus
  (« Lutte contre les nuisibles ») ; 878(5) cadeau de Tribelle (« Pouvoir des fleurs ») ; 878(6) objets ramassés
  (`NIK_mPickupItem`, 88 appels : joyaux, Ptizêtres) ; 878(2) téléporteurs des menus (jeux d'arcade, « La monnaie de
  sa pièce »).
- procédure 97 (1 appel, raz_map) et fonction 451 : propres à la HD, rôle non établi.

**Les 792 autres écarts**, par nature :
- **suivi des succès** (l'essentiel) : `NIK_mPickupItem` (225) et `NIK_mPickup` (215) : bits personnalisés 40/41 et
  compteurs ajoutés autour du ramassage ; `NIK_mChameleon`, `NIK_mTribelle` ; variables de conception ajoutées
  (indices décalés de 1 ou 2 dans le modèle de Rayman, menumap, artilleur) ;
- **console et interface** : boutons et conditions de manette ajoutés (`GlobalActorModel`, `ZHT_BonusInterface`,
  course de Rayman), vibration (`PAD2`) retirée de certaines scènes, positions de la barre de vie, réglages de la
  caméra `ODA_Look` (distances 34→37, 64→60), menus et téléporteurs, générique (`Mic_mCreditDisplayer`) ;
- **apparitions** : `ODA_GenArrival` (78) et `ODA_mDarkLum` (96) réécrits (initialisation, vol des Lums noirs) ;
- **retouches de jeu isolées** : délais des cages (115→120, −15→−20), grimace de Rayman (19,5→8), fin de mort de
  Rayman (cinématique remplacée), quelques constantes de niveaux (crush, ten_map).
Aucune correction de bogue évidente n'a été repérée ; la HD retouche surtout pour les succès, la manette et
l'interface console.

## 2. Collision (`tools/hd/collision_diff.py` → `build/hd/collision_diff.json`)

Objets de collision appariés par sphère englobante, puis comparés point par point. **Correction d'une affirmation
antérieure** : la collision n'est pas « refaite partout » ; c'est l'octree (structure d'accélération) qui est
recalculé. La géométrie de collision est identique dans la plupart des niveaux ; elle change nettement dans :

| Niveau | Faces Mac → HD | Nature |
|---|---|---|
| fact_22 | 3 745 → 13 662 | objets refaits (jusqu'à 4 800 faces au lieu de 0–32) |
| snipe_00 | 19 363 → 36 318 | terrain subdivisé : chaque objet exactement × 3 |
| intro_15 | 6 126 → 10 017 | 3 objets ajoutés (740 à 1 690 faces) |
| intro_10 | 5 155 → 7 821 | objets ajoutés (1 940 et 760 faces), un grand objet retouché |
| menumap | 22 027 → 32 310 | 3 objets ajoutés (≈ 2 550 faces chacun) |
| mount_4x | 5 134 → 5 168 | 18 petits quadrilatères de 2 → 4 faces |
| mount_50, sentinel, sea_10, knaar_60… | quelques retouches | |

## 3. Géométrie à l'écran (captures, `build/hd_tous`)

Captures Mac et HD appariées par ressemblance (points de départ), puis Rayman téléporté (`R3_TELEPORT`) aux endroits
les plus modifiés d'intro_10, intro_15 et snipe_00 : **images quasi identiques**. Les ajouts de la HD sont des
maillages plus fins ou des objets de collision supplémentaires, sans changement visible net aux endroits essayés.

## Bilan

Le jeu de niveaux HD apporte peu au joueur du portage :
- la plupart des retouches d'IA servent les succès et la manette de console, qui demanderaient du code à nous ;
- collision et géométrie ne changent nettement que dans 5 niveaux (petites retouches ailleurs, §2), sans différence visible nette aux endroits essayés ;
- textes illisibles, ombres absentes et tests de non-régression perdus restent à payer.

Recommandation : garder `--jeu=hd` comme option expérimentale, sans y investir pour l'instant. Les succès HD peuvent
en revanche inspirer des **succès du portage sur les niveaux Mac** : les déclencheurs sont connus (superpouvoirs,
Matuvus, Tribelles, joyaux, Ptizêtres, photo, arcade, mains de Rayman, vraie fin, trip disco).
