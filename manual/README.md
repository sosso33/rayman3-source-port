# Le manuel de rayman3-source-port

*[English version](en/README.md)*

**Comment fonctionne *Rayman 3: Hoodlum Havoc* (Ubisoft, 2003) dans sa version Mac 1.0.2 pour PowerPC, et comment
le projet `rayman3-source-port` le décompile en C, puis porte ce C sur des systèmes modernes.**

Deux registres, côte à côte, dans chaque chapitre :

* **En bref** : le langage courant. Ni adresse, ni hexadécimal, ni décalage de champ. Pour qui veut comprendre la
  machine sans la modifier.
* **En détail** : le récit technique, avec les structures, les constantes, et le nom de la fonction de l'original
  (avec son adresse dans la section de code du fragment Mac, quand les documents la donnent) qui établit chaque
  point.

Puis, dans chaque chapitre, deux sections qui comptent autant que la prose : **Où ça vit** (les fichiers du dépôt,
côté jeu et côté portage) et **Ce qui n'est pas établi**, parce qu'un manuel qui ne décrit que ce qui est connu
donne l'impression que tout l'est.

---

## La première règle : ce document n'est régénéré QUE sur demande explicite

**Ne mettez pas `manual/` à jour en passant, à l'occasion d'un autre travail.** Ni quand une fonction est vérifiée,
ni quand un format est compris, ni quand un chapitre paraît dépassé, ni « tant qu'on y est ». Le manuel est un
**instantané pris sur demande** : sa valeur tient à ce qu'il donne une image cohérente d'un moment, et non une
surface qui dérive d'un paragraphe à la fois.

Un commit qui modifie `src/`, `port/`, `tools/`, `include/` ou `docs/` **ne doit pas toucher `manual/`**. Si un
chapitre vieillit, il reste vieilli ; c'est la date de l'instantané, plus bas, qui le dit au lecteur.

Pour régénérer, il faut le demander en toutes lettres, par exemple :

> *« régénère le manuel »* · *« mets à jour manual/08-le-rendu.md »* · *« refais le chapitre des preuves du
> manuel »*

Toute demande moins explicite n'est pas une demande de régénération.

---

## Cet instantané

| | |
|---|---|
| **Généré le** | 2026-12-12 ; mis à jour le 2026-12-23 |
| **Commit du dépôt** | `cd70de7` (2026-12-23) pour la mise à jour ; première écriture à `cd3b67b`, reprise partielle à `98ae07e` (2026-12-12) |
| **Sources de la première écriture** | `docs/decompilation.md`, alors `README.md` (toutes ses sections : pourquoi le Mac, rppc, environnement, outils, données Mac et PC, structures, code recompilé et bancs, état) ; `docs/portage_natif.md` par sections (établi, chargement d'un niveau, squelette natif, couche du portage, chargeur natif et vagues 17 à 20, premières parties jouées, performances, mémoire, vidéos) ; `docs/son_usnd.md`, `docs/son_banques.md`, `docs/son_hd.md`, `docs/son_hd_xbox360.md` (résumés, recommandations, incertitudes) ; `docs/format_sauvegarde.md`, `docs/donnees_jeu.md` ; `docs/format_dbg_hd.md`, `docs/hd_xbox360.md`, `docs/shaders_hd.md` (sections utiles) ; `docs/bugs_originaux.md` ; `docs/plan_capture.md` et `docs/couverture_captures.md` (méthode, arrêt, synthèses) ; les en-têtes de fichiers et commentaires de `src/` (main, gam, ai, ai_interp, hie, sect, col, cam, dnm, mec, pla, ago, cine, m2d, ipt, ino, gli, gld) et de `port/` (interfaces `r3_render.h`, `r3_sound.h`, `r3_host.h`, `r3_sys.h`, `r3_video.h`, `r3_loader.h`, colle et dorsals) ; l'arborescence de `tools/` ; les sujets des 80 derniers commits (`git log --oneline`) |
| **Sources de la mise à jour** | les commits de `98ae07e` à `cd70de7` (`git log`) ; les sections de `docs/portage_natif.md` datées du 2026-12-13 et après ; `docs/plan_ameliorations.md`, `docs/packs.md`, `docs/pack_vita.md`, `docs/xbox_2003.md`, `docs/xbox_rendu.md`, `docs/hd_niveaux.md`, `docs/donnees_jeu.md`, `docs/bugs_originaux.md`, `docs/decompilation.md` ; `README.fr.md` ; les scripts de construction et la table des réglages (`port/win32_config.c`) |
| **Méthode de la mise à jour** | des retouches ciblées des treize chapitres, et non une réécriture complète comme le veut « Comment régénérer » : une phrase périmée a pu échapper à la relecture. Les contradictions trouvées dans `docs/` n'ont pas été tranchées ici |
| **Chapitres** | 13 |
| **État du portage** | Construit et joué sur macOS arm64 et PS Vita ; Windows x64 expérimental, essayé sous Wine seulement (`docs/portage_natif.md`, « Windows x64 »). Confirmé en jouant le 2026-12-13 : sauvegarde et chargement, écran de score, cinématiques, fin d'Intro_10. **Pas encore essayés** : boss, niveaux bonus, album photo, mondes après Wood_11 (même document, « Parties jouées »). Dernière suite complète du banc : 2 929 fonctions d'origine identiques, 3 en échec, toutes expliquées (`docs/decompilation.md`, « Chargeur natif, 2026-12-09 et 10 ») |

## Les règles de ce document

Ce sont les règles qu'une régénération doit suivre. Elles existent parce que le manuel est le seul document du
dépôt qui soit *dérivé*, et qu'un document dérivé est l'endroit le plus commode pour qu'une affirmation fausse
prenne de l'autorité.

### 1. Ne régénérer que sur demande explicite

Énoncée plus haut, répétée ici parce que c'est la règle qu'on enfreint le plus volontiers par serviabilité.

### 2. Le manuel est dérivé, jamais une source

`docs/` porte les constats. `docs/decompilation.md` porte l'état du banc et l'historique des vagues. Le code (`src/`, `port/`)
et ses commentaires portent les décisions. Ce manuel **ne porte rien de tout cela** : il le raconte.

* Si le manuel et un document se contredisent, **le document a raison**.
* **Ne jamais citer le manuel comme preuve**, ni dans un message de commit, ni dans un commentaire de source, ni dans
  un autre document.
* **Ne jamais laisser un constat entrer dans le dépôt par le manuel.** Si une régénération découvre quelque chose
  de nouveau, ce quelque chose va d'abord dans `docs/` avec sa preuve ; le manuel ne peut le raconter qu'ensuite.

### 3. Chaque chiffre porte sa source

Un nombre du manuel nomme la section du document dont il vient. Un nombre sans source est une affirmation sans
contrôle derrière elle. Si un nombre ne peut pas être sourcé, on le retire plutôt que de l'arrondir.

### 4. Reproduire l'incertitude, pas seulement le résultat

Les documents du dépôt graduent leurs constats : « établi », « supposé », « à vérifier », « à confirmer en jouant »,
« mesuré le… », « vérifié au banc », « vérifié par greffe », « non vérifiée au banc ». **Ces étiquettes voyagent
avec l'affirmation jusque dans le manuel.** Mettre au même rang une fonction identique au bit près sur des milliers
de tirages et un rôle deviné d'après un nom est la seule façon dont ce document peut faire du tort, parce qu'il est
lu par des gens qui ne retourneront pas à la source.

Quand un chapitre décrit ce que le dépôt n'a pas tranché, il le dit dans **Ce qui n'est pas établi**, et le
chapitre 13 les rassemble.

### 5. Deux registres, dans cet ordre, dans chaque chapitre

`## En bref` → `## En détail` → `## Où ça vit` → `## Ce qui n'est pas établi`.

La partie « En bref » doit se lire seule, par quelqu'un qui n'a jamais ouvert le dépôt. Elle peut simplifier ; elle
ne peut rien dire que la partie détaillée contredise.

Seule exception : le chapitre 13, qui **est** la section « pas établi » de tout le manuel, et s'arrête donc à « Où
ça vit ». Tous les autres chapitres ont les quatre parties, et une section « Ce qui n'est pas établi » vide n'est
pas permise : si un chapitre n'a vraiment rien d'ouvert, il le dit en une phrase, parce que « pas de section » et
« rien d'ouvert » se lisent pareil et qu'un seul des deux est une affirmation.

### 6. Les illustrations sont reproductibles, ou ce sont des captures existantes

Deux sortes d'images, et pas de troisième :

* **Les captures de l'original déjà suivies dans le dépôt** : les trois PNG de `docs/`
  (`2026-12-04_titre_rppc.png`, `2026-12-04_niveau1_rppc.png`, `2026-12-04_video_ubisoft_rppc.png`), prises dans
  rppc. Elles sont citées par leur chemin relatif, jamais copiées, recadrées ni réencodées dans `manual/`.
* **Les schémas**, en Mermaid ou en ASCII dans un bloc de code : ils se comparent en texte et se refont.

Aucune nouvelle image du jeu n'entre dans `manual/` : ce serait du contenu propriétaire. Aucun schéma ne peut
affirmer une structure que le texte n'affirme pas.

### 7. Il explique ; il n'instruit pas

Les instructions de construction et de lancement sont dans `README.fr.md` et dans les documents de `docs/`. Le manuel
peut montrer une variable d'environnement ou une commande pour illustrer un mécanisme ; ce n'est pas un tutoriel,
et il ne doit pas devenir l'endroit où l'on cherche comment construire.

### 8. Rien de propriétaire

Ni code ni assembleur recopiés de l'exécutable original, ni données du jeu, ni extraits des nuanceurs HD. Le manuel
décrit avec ses propres mots, comme `docs/shaders_hd.md` le fait déjà. Les noms de fonctions, de structures et
les adresses sont des repères, pas du code.

---

## Comment régénérer

La procédure, pour que deux régénérations à un an d'écart produisent un document de même forme :

1. **Lire les sources dans cet ordre** : `README.fr.md` et `docs/decompilation.md` en entier ; `docs/portage_natif.md` section par section
   (`grep -n '^## '`, puis `sed -n`), jamais d'un bloc ; puis les autres documents de `docs/`, par sections ; enfin
   les en-têtes des fichiers de `src/` et de `port/`, sans lire les gros fichiers en entier.
2. **Prendre l'état du banc dans `docs/decompilation.md`**, au dernier bilan daté, et non dans un résumé, y compris l'édition
   précédente de ce manuel. La dernière entrée de « État » renvoie au dernier bilan de suite ; le plus récent se
   juge par la date, pas par la place dans la page.
3. **Prendre l'historique dans `git log --oneline`**, pas dans un document.
4. **Mettre à jour le tableau « Cet instantané »** : date, commit, sources lues, nombre de chapitres, état du
   portage.
5. **Ne lancer ni le jeu, ni le banc, ni une construction** pour une régénération : ils n'affirment rien sur ce
   dossier.

Une régénération est une réécriture, pas une retouche : les chapitres sont dérivés à nouveau des sources plutôt que
modifiés sur place. C'est ce qui empêche une phrase périmée de survivre à trois régénérations faute d'avoir été
relue.

---

## Les chapitres

| # | chapitre | ce qu'il couvre |
|---|---|---|
| 1 | [L'original](01-l-original.md) | le jeu, ses versions (PC, Mac, HD), pourquoi le Mac 1.0.2 est la base, et rppc |
| 2 | [Démarrage et boucle de trame](02-demarrage-et-trame.md) | de `main` à la première image ; les modes du moteur ; ce qu'est une trame ; les limiteurs de cadence |
| 3 | [Les données](03-les-donnees.md) | `.lvl` et `.ptr`, l'ordre des octets, les différences Mac/PC, le chargeur natif, les archives, les sauvegardes |
| 4 | [L'IA](04-l-ia.md) | l'interprète des arbres de comportement, les tables, les variables de conception, et les erreurs de décompilation qu'elle a révélées |
| 5 | [Le monde](05-le-monde.md) | la hiérarchie, les secteurs, les collisions, la caméra, la dynamique |
| 6 | [Les personnages](06-les-personnages.md) | l'objet moteur et ses blocs, les états et animations, les objets « always », les effets AGO |
| 7 | [Menus 2D, cinématiques et vidéos](07-menus-cinematiques-videos.md) | le menu, les cinématiques et leurs bandes, les films du démarrage et de fin de niveau |
| 8 | [Le rendu](08-le-rendu.md) | le GLI, le Direct3D 8 émulé, IndirectX, le dorsal Vulkan sous MoltenVK, les nuanceurs spécialisés, les performances |
| 9 | [Le son](09-le-son.md) | usnd vu par le jeu, les banques `.hxc`, les codecs, les thèmes, la 3D, et les sons HD |
| 10 | [Entrées, options et fenêtre](10-entrees-options-fenetre.md) | les actions et mots-clés, DirectInput, les options, le plein écran, les réglages du portage |
| 11 | [Le portage](11-le-portage.md) | la règle (une interface abstraite, un dorsal par plate-forme), la passe 64 bits, la colle, la mémoire |
| 12 | [Les preuves](12-les-preuves.md) | difftest2, snaptest, la greffe, rppc, les captures ; ce qu'un banc prouve et ce qu'il ne prouve pas |
| 13 | [Questions ouvertes](13-questions-ouvertes.md) | ce qui n'est pas connu, ce qui se contredit, et ce qui a été écarté |

---

## Licence et propriété

La prose suit le régime des autres documents du dépôt. Les trois captures de `docs/` sont des images du jeu
original : elles ne sont pas à nous et ne sont citées ici que par leur chemin.
