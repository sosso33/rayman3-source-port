# Leçon 9 — Ajouter un dorsal dans `port/`

*[English version](en/09-un-dorsal.md)*

## Objectif

Écrire un dorsal de rendu complet (petit), le choisir à la construction, le faire tourner sous le jeu, et
vérifier la règle qui organise tout `port/` : **rien en dehors d'un dorsal n'appelle une API de plate-forme**.

## Lire

* `docs/portage_natif.md`, « Couche du portage », le paragraphe **Couche système** : pourquoi la règle existe
  (une plate-forme comme la PS Vita ne crée de fils que par son API à elle ; si un seul fichier hors du dorsal
  appelle pthreads, le portage entier en dépend).
* `port/render/r3_render.h` en entier : c'est le contrat. Chaque fonction a une ligne de commentaire.
* `port/render/null/r3_render_null.c` en entier : 66 lignes, le plus petit dorsal possible.
* `tools/native/build.sh`, les lignes qui choisissent les dorsaux (`R3_SYS`, `R3_HOST`, `R3_RENDER`,
  `R3_SOUND`, `R3_VIDEO`) et la boucle qui compile `port/render/$R3_RENDER/*.c`.

## Ce qu'est un dorsal ici

Une **interface** est un en-tête C de `port/<couche>/` : des fonctions `R3REN_…` (rendu), `R3SND_…` (son),
`R3HOST_…` (hôte), `R3SYS_…` (système), `R3VID_…` (vidéo, servie au jeu par `R3MOV_Play`). Un **dorsal** est un dossier
`port/<couche>/<nom>/` qui les définit toutes. `build.sh` compile **un** dorsal par couche, choisi par une
variable ; il n'y a ni table de pointeurs ni chargement dynamique : le choix se fait à l'édition de liens.

Un dorsal de rendu peut avoir son `build.sh` (lu par `tools/native/build.sh`) pour ajouter des options, des
bibliothèques et des étapes : `port/render/vulkan/build.sh` compile les nuanceurs et ajoute `-lvulkan`. Le
dorsal `null` n'en a pas besoin.

Le dorsal `null` ne dessine rien mais **compte** : images, dessins, primitives, effacements, envois de texture,
écrits à la fermeture si `R3_RENDER_STATS` est mis. Il sert à faire tourner le jeu là où il n'y a pas de GPU, et
à séparer un défaut du moteur d'un défaut de rendu.

## Lancer

La règle, vérifiée par trois recherches (aucune sortie attendue) :

```
grep -rlE '\bSDL_[A-Za-z]+\(' port src | grep -v '/sdl3/'
grep -rlE '\bvk[A-Z][A-Za-z]+\(' port src | grep -v '/vulkan/'
grep -rlE '\bpthread_[a-z_]+\(' port src | grep -v '/posix/'
```

Rien : aucun fichier hors des dorsaux SDL3 n'appelle SDL, aucun hors de `render/vulkan/` n'appelle Vulkan,
aucun hors de `sys/posix/` n'appelle pthreads. Le code du jeu (`src/`) et la colle (`port/glue/`) ne voient
que les interfaces.

## Modifier

Crée un dorsal `journal` : une copie de `null` qui écrit, toutes les 300 images, combien de dessins le jeu a
soumis.

```
mkdir port/render/journal
cp port/render/null/r3_render_null.c port/render/journal/r3_render_journal.c
```

Dans la copie, change la première ligne (le commentaire), l'étiquette `[render null]` en `[render journal]`, et
remplace `R3REN_Present` par :

```c
void R3REN_Present(void)
{
    static uint64_t ullDrawsBefore;
    r3r_stStats.ullFrames++;
    if (r3r_stStats.ullFrames % 300 == 0) {
        printf("[journal] image %llu : %llu dessins sur les 300 dernières images\n",
               (unsigned long long)r3r_stStats.ullFrames, (unsigned long long)(r3r_stStats.ullDraws - ullDrawsBefore));
        ullDrawsBefore = r3r_stStats.ullDraws;
    }
}
```

Construis avec ce dorsal, et ferme le jeu proprement par un script pour obtenir le bilan de fermeture :

```
R3_RENDER=journal tools/native/build.sh $T/build
ls $T/build/obj | grep -i render
printf '30 quit\n' > $T/quit.txt
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 45 $T/l09.log \
    R3_NO_VIDEO=1 R3_RENDER_STATS=1 R3_INPUT_SCRIPT=$T/quit.txt
cat $T/l09.log
```

## Vérifier

```
compiled 319 files, 0 failure(s)
linked: /tmp/r3tuto/build/r3 (arm64; render journal, sound sdl3, video ffmpeg)
port_render_common_r3_fx.c.o
port_render_common_r3_png.c.o
port_render_common_r3_render_mt.c.o
port_render_journal_r3_render_journal.c.o
```

Un seul dorsal de rendu, le tien, avec les trois fichiers communs à tous (`port/render/common/`) : `build.sh` n'a compilé ni `vulkan` ni `null`. Le journal du jeu :

```
done
2026-12-12 01:10:08.643 r3[50823:3967578] [script] /tmp/r3tuto/quit.txt: 1 events
[loader] big-endian (Mac) data (byte order detected on fix)
[pack] replacement textures: none
level checksum doesn't match with fix checksum !!!
[journal] image 300 : 124679 dessins sur les 300 dernières images
[journal] image 600 : 144256 dessins sur les 300 dernières images
[journal] image 900 : 122992 dessins sur les 300 dernières images
[journal] image 1200 : 113143 dessins sur les 300 dernières images
[journal] image 1500 : 96144 dessins sur les 300 dernières images
2026-12-12 01:10:38.659 r3[50823:3967578] [script] 30.02 s, frame 1750: quit 0x00
[render journal] 1747 frames, 687879 draws, 57056198 primitives, 3468 clears, 2578 texture uploads
```

* plus de ligne `[vulkan]` : aucun périphérique graphique n'a été ouvert ;
* trois à cinq cents dessins par image sur l'écran-titre, qui varient avec ce que la caméra voit ;
* le bilan `[render journal]` n'apparaît que grâce au `quit` : `run.sh` tue le jeu sinon, et `R3REN_Shutdown`
  n'est jamais appelé.

Le jeu entier tourne sans GPU : chargement, IA, son, menus. C'est ce qui permet de chercher un défaut de
logique sur une machine sans Vulkan, ou de mesurer le moteur sans le coût du rendu.

Maintenant, enfreins la règle exprès. Ajoute à la fin de ton dossier un appel SDL (un dorsal de **rendu** n'a
pas à parler à SDL : la fenêtre est l'affaire de l'hôte) :

```
echo '/* essai */ static void r3r_vEssai(void) { SDL_Log("x"); }' >> port/render/journal/r3_render_journal.c
grep -rlE '\bSDL_[A-Za-z]+\(' port src | grep -v '/sdl3/'
```

```
port/render/journal/r3_render_journal.c
```

La recherche le trouve. Retire la ligne (`sed -i '' '$d' port/render/journal/r3_render_journal.c`) et relance
la recherche : plus rien. Si un dorsal de rendu a besoin de quelque chose de la fenêtre, il le demande à
l'interface de l'hôte, comme le fait Vulkan (`R3HOST_Vulkan…`, `R3HOST_WindowPixelSize` dans
`port/host/r3_host.h`) : c'est l'hôte SDL3 qui crée la surface.

## Défaire

Un dossier nouveau n'apparaît pas dans `git diff` : il faut le supprimer, et vérifier `git status`.

```
rm -r port/render/journal
git status --short
tools/native/build.sh $T/build
```

Sans `R3_RENDER`, `build.sh` revient au dorsal `vulkan`. Vérifie-le au prochain lancement : la ligne `[vulkan]`
doit revenir en tête du journal.
