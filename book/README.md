# Le moteur de Rayman 3, lu et reconstruit — le livre

*[English version](en/README.md), dans `en/` : `build.py --en` l'assemble depuis `en/chapters/`.*

Un livre pour développeurs, en français, sur le moteur de *Rayman 3* dans sa version Mac 1.0.2 (PowerPC), et sur
le projet rayman3-source-port qui l'a décompilé fonction par fonction puis porté en natif. Il se lit **dans l'ordre**, de la
première page à la dernière : chaque chapitre s'appuie sur les précédents, explique les mécanismes par des schémas
et des comparaisons (Unity, OpenGL, Vulkan), et garde peu de chiffres, seulement ceux qui portent une idée.

| Fichier | Contenu |
|---|---|
| `livre.md` | le livre en un seul fichier Markdown, chapitres dans l'ordre, table des matières en tête |
| `livre.html` | le même livre en une page HTML autonome (feuille de style incluse) |
| `chapters/*.md` | la source, un fichier par chapitre, dans l'ordre des pages |
| `figures/*.svg` | les schémas ; `figures/make_figures.py` les dessine |
| `build.py` | assemble `livre.md` et `livre.html` |

## Sa place à côté du manuel et de la documentation

- Le **manuel** (`../manual/`), rédigé en parallèle, est l'ouvrage de référence : on l'ouvre avec une question
  précise. Ce livre est le compagnon qu'on lit avant, d'un bout à l'autre.
- La **documentation** (`../docs/`, et `../docs/decompilation.md`) porte les constats et leurs preuves. Le livre en est un
  récit **dérivé** : en cas de désaccord, **`docs/` a raison**, et le livre n'est **jamais** cité comme preuve.
  Quand un document dit d'une chose qu'elle est « supposée » ou « à vérifier », le livre le dit aussi.
- Contrairement au manuel, le livre est un **brouillon** qu'on modifie normalement : quand un constat change dans
  `docs/`, le chapitre qui le raconte doit changer avec lui. Le chapitre 13 signale quelques points où les sources
  ne s'accordent pas encore.

## Construire

```sh
python3 -I book/figures/make_figures.py   # les schémas SVG, si un schéma a changé
python3 -I book/build.py                  # livre.md + livre.html
python3 -I book/build.py --mermaid        # idem, la page charge Mermaid depuis un CDN
```

Bibliothèque standard de Python seulement : `build.py` convertit lui-même le sous-ensemble de Markdown qu'utilisent
les chapitres (titres, paragraphes, gras, italique, code, liens, images, blocs de code, citations, listes imbriquées,
tableaux, filets, lignes de HTML brut). Il affiche le nombre de mots de chaque chapitre.

`livre.md` et `livre.html` sont des **produits** de la construction : on modifie les chapitres, puis on reconstruit.
Les chemins des images y sont relatifs au dossier `book/` (`figures/…` pour les schémas, `../docs/…` pour les trois
captures d'écran) : ouvrez les deux fichiers depuis ce dossier.

### Les schémas

- La plupart des schémas sont en **ASCII**, dans des blocs ```` ```text ````. Ils se lisent partout : dans un
  éditeur, sur une forge, dans la page HTML, et dans un PDF.
- Quatre schémas sont en **SVG**, dessinés par `figures/make_figures.py` (boîtes, flèches et noms du projet ; aucun
  contenu du jeu). Relancez ce script après l'avoir modifié.
- Les blocs ```` ```mermaid ```` sont acceptés mais pas utilisés aujourd'hui. `build.py` les sort en
  `<pre class="mermaid">` : sans option, ils restent lisibles comme texte ; avec `--mermaid`, la page charge le script
  de Mermaid depuis un CDN et les dessine (il faut alors un accès au réseau à la lecture). On a préféré l'ASCII et le
  SVG pour que le livre ne dépende d'aucun service extérieur.

### Le PDF

`livre.pdf` (A4, 72 pages au 2026-12-12) est `livre.html` imprimé par Chrome sans interface :

```sh
python3 -I book/build.py --pdf
```

`build.py` cherche Chrome ou Chromium, l'ouvre avec un profil jetable dans un dossier temporaire (le profil de
l'utilisateur n'est jamais touché) et utilise la mise en page d'impression de la feuille de style : marges, un
chapitre par page, blocs de code repliés plutôt que coupés. Sans Chrome, imprimer `livre.html` depuis un autre
navigateur (« Enregistrer au format PDF ») donne le même résultat ; avec pandoc et un moteur LaTeX :
`pandoc livre.md -o livre.pdf --pdf-engine=xelatex --toc -V lang=fr -V geometry:margin=2cm`.

## Ce que le livre ne contient pas

Aucun contenu propriétaire : ni code ni assembleur copié de l'exécutable original, ni données du jeu, ni nouvelle
image du jeu. Les seules images sont les trois captures d'écran déjà suivies dans `../docs/`, prises dans
l'original émulé. Les schémas sont dessinés par le projet. Les noms de fonctions et de structures cités sont ceux du
code de référence de `../src/`.
