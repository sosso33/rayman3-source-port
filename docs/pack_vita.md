# Pack de données pour la PS Vita (2026-12-16)

*[English version](en/pack_vita.md)*

Le profil `vita` de `tools/pack/r3pack.py` assemble un dossier de données pour la console, à copier tel quel dans
`ux0:data/rayman3` (sans `--liens` : la carte mémoire ne suit pas les liens vers le Mac). Comme tout pack, il contient
des données d'Ubisoft : il va dans un dossier de l'utilisateur, jamais dans le dépôt.

```
python3 tools/pack/r3pack.py --sources=SOURCES.json --profil=vita --sortie=DOSSIER [--jobs=N] [--verifier]
```

## Contraintes de la console

- Mémoire vidéo : 64 Mo réservés par le rendu (Swamp_60 en fidèle : 28,5 Mo) ; les films demandent ~16 Mo de mémoire
  vidéo libre à part. Textures en 16 bits par défaut (`tex16.cnt`), sauf celles à dégradé de transparence, lues dans
  `tex32.cnt` (`TexturesAlpha32`, `portage_natif.md`).
- Films : SceAvPlayer, H.264 **Baseline** seulement (le décodeur de la console ne démarre pas sur du Main avec images
  B), son à part en Ogg Vorbis (stb_vorbis).
- Processeur lent : tout ce qui peut se faire à la construction du pack plutôt qu'au chargement y gagne.

## Première partie (faite) : rien à changer dans le moteur

| Élément | Source | Conversion | Pourquoi |
|---|---|---|---|
| Niveaux (`.lvl`/`.ptr`, fixe) | Mac | petit-boutiste (`--ordre=petit`, défaut du profil), contrôles a, b, c de `packs.md` | ordre de la console : le chargeur n'a plus à retourner les octets |
| Réglages par niveau (`.spc`) | Xbox 2003 | copie dans `GAMEDATABIN/<niveau>/` | étalonnage, glow et reflets sans dossier Xbox à part (`XboxDataDir=ux0:data/rayman3`) |
| Films de la HD (11) | Rayman 3 HD (Xbox 360), Bink 1280×720 | H.264 Baseline 3.1 960×544 (16:9), son Ogg par langue | déjà fait par `tools/video/convert_films.sh` |
| Films sans version HD (9 : balloon, brkplier, bulb, crzplier, hammer, harry, james, satyr, toilet) | **Xbox 2003**, WMV2 640×480, son PCM | H.264 Baseline 640×480, son Ogg | au lieu du PC (image 4:3 de 320×300 agrandie) ; montages propres (balloon : 879 images contre 917 sur PC) |
| feral, zonic | Mac | H.264 Baseline | logos propres au Mac |
| Textures | Mac (`tex16.cnt` et `tex32.cnt`) | aucune | `tex32.cnt` sert aux textures à dégradé de transparence |

Les films remplacés sont retirés de `Videos/` (les `.smil`, que le jeu ouvre, restent).

Construction (`r3pack.py --profil=vita --jobs=4 --verifier`) : 59 niveaux convertis, contrôles a, b, c sans erreur ;
59 `.spc` ; 22 films (HD 11, Xbox 9, Mac 2) ; 1,6 Go ; environ 1 h 40, surtout les films. Essai sous Vita3K
(`R3_VITA_DATA=<pack> tools/native/vita3k_jeu.sh`) : ordre petit-boutiste détecté, 60 images/s, aucun échec de libgxm.

Le pack contient `reglages_pack.ini`, qui active les effets Xbox (`XboxGrading`, `XboxGlow`, `XboxScreenFx`,
`XboxLensDrops`, `XboxMirrorBlur`) et `TexturesAlpha32`. Le portage le lit quand le `Rayman3Port.ini` de
l'utilisateur ne donne pas la clé. `XboxDataDir` peut rester vide : les `.spc` sont pris dans le pack. Essai sous
Vita3K, Swamp_60 : `.spc` du pack lus (gamma 0,75, glow 0,2 ± 0,1), 57 images/s, ini de l'utilisateur intact.

## Plus tard : demande du travail dans le moteur

1. **Invites de manette PlayStation.** Le Mac montre Échap et les flèches. Rayman 3 HD (PS3) a la police
   `texts\typoray3_ps2` (△ □ ✕ ○, L1/R1, L2/R2) et le cadre `menu\mnu_gen` à boutons PlayStation. À vérifier : que
   chaque case de la police remplace la même action que la case du Mac ; le cadre HD est en bois (celui du Mac en
   pierre) : sa découpe doit correspondre, sinon n'ajouter que les boutons au cadre du Mac.
2. **Écrans de chargement en 16:9** (`loadingb_01…08` de Better Rayman 3 HD, réduits à 960×544, la taille de l'écran)
   et **écran titre HD** (1 280×720 par langue) : le jeu ne lit pas encore `remplacements/vignette`, et l'écran est
   dessiné dans la bande 4:3 (2D recadrée) ; il faudra un cas plein écran pour une image 16:9.
3. **Textures compressées.** La Vita lit DXT1 (4 bits par point) et DXT5 (8 bits, alpha sur 8 bits) : textures
   opaques en DXT1 au double de la taille du Mac pour la même mémoire que le 565 actuel ; textures transparentes en
   DXT5 (à la taille du Mac : moitié du 4444 et alpha fin ; au double : deux fois le 4444). Sources : Better Rayman 3
   HD → HD → Xbox 2003 ×2 (déjà en DXT : blocs copiés sans recompression, mipmaps à ajouter). À faire : formats DXT1
   et DXT5 dans l'interface de rendu (GXM : natifs ; Vulkan sur puce Apple : BC1/BC3), `D3DFMT_DXT1`/`DXT5` dans la
   couche D3D, chargeur de remplacements pour un fichier compressé, profil qui réduit, compresse et plafonne avec un
   budget par niveau (listes de textures par niveau de la HD). À vérifier : la disposition des blocs exigée par GXM.

## Écarté

- Sons HD (PS3, 48 kHz) : 2 Mo de sons portés à 8–9 Mo, plus le décodage, pour les haut-parleurs de la console.
- Jeu de niveaux HD : textes et ombres encore cassés (`packs.md`).
- Textures 4K : hors budget.
