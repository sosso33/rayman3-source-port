#!/usr/bin/env python3
"""Dessine les schémas du livre en SVG (bibliothèque standard seulement).

Chaque schéma illustre ce que le texte affirme, rien de plus. Aucun contenu du jeu : des boîtes, des flèches
et des noms de fichiers ou de fonctions du projet.

    python3 -I book/figures/make_figures.py         # figures/*.svg
    python3 -I book/figures/make_figures.py --en    # en/figures/*.svg, textes anglais

EN: Draws the book's diagrams in SVG (standard library only).

Each diagram illustrates what the text states, nothing more. No game content: boxes, arrows and names of
files or functions of the project.

    python3 -I book/figures/make_figures.py         # figures/*.svg
    python3 -I book/figures/make_figures.py --en    # en/figures/*.svg, English texts
"""
import os
import sys

SORTIE = os.path.dirname(os.path.abspath(__file__))
POLICE = "Helvetica, Arial, sans-serif"
ENCRE = "#1d1d1f"
TEINTE = {
    "orig": "#e8eefc",    # l'original (PowerPC, données) | EN: the original (PowerPC, data)
    "recomp": "#e9f6ec",  # le code recompilé, le portage | EN: the rewritten code, the port
    "donnees": "#fdf1e3",
    "gris": "#f2f2f4",
    "alerte": "#fdecec",
    "bleu": "#3b73b9",
    "vert": "#2e8b57",
    "rouge": "#c0392b",
}


# Version anglaise (--en) : mêmes dessins, textes remplacés par cette table ; un texte absent est une erreur
# EN: English version (--en): same drawings, texts replaced through this table; a missing text is an error
ANGLAIS = {
    "Tirage d'un cas": "Drawing a case",
    "zone de test de 4 Ko, arguments d'après le nom décoré,": "4 KB test area, arguments from the decorated name,",
    "globales lues par la fonction": "globals read by the function",
    "Un seul Unicorn, corrigé pour se comporter comme un G4 (PowerPC 7447A)":
        "A single Unicorn, fixed to behave like a G4 (PowerPC 7447A)",
    "Fonction d'origine": "Original function",
    "fragment PEF du jeu Mac 1.0.2": "PEF fragment of the Mac game 1.0.2",
    "(ABI CFM, TOC dans r2)": "(CFM ABI, TOC in r2)",
    "Même fonction, réécrite en C": "Same function, rewritten in C",
    "src/ compilé par clang pour PowerPC": "src/ compiled by clang for PowerPC",
    "(ABI SysV, liée à part)": "(SysV ABI, linked separately)",
    "Fonctions qu'elle appelle et qui ne sont pas encore en C": "Functions it calls that are not in C yet",
    "exécutées dans l'original, par un raccord SysV → CFM": "run in the original, through a SysV → CFM stub",
    "Comparaison au bit près": "Bit-exact comparison",
    "zone de test, globales, r3 et f1,": "test area, globals, r3 and f1,",
    "journal des appels de bibliothèque": "log of the library calls",
    "Boucle du moteur (fn_vEngine)": "Engine loop (fn_vEngine)",
    "son synchronisé, hiérarchie dynamique, caméras, textures animées":
        "synchronized sound, dynamic hierarchy, cameras, animated textures",
    "Ordres de l'IA traités par lot": "AI orders processed in a batch",
    "AI_vBatchProccessOrder": "AI_vBatchProccessOrder",
    "Échange des tampons": "Buffer swap",
    "attente de la synchronisation, présentation de l'image précédente": "wait for sync, previous frame presented",
    "Horloge du moteur": "Engine clock",
    "durée de la trame, temps utile": "frame duration, useful time",
    "Affichage de chaque fenêtre de joueur": "Display of each player viewport",
    "caméra, secteurs visibles, objets, effets": "camera, visible sectors, objects, effects",
    "Objets superposés": "Overlaid objects",
    "fenêtre « fixe » : interface, textes": "\"fix\" viewport: interface, texts",
    "Lecture des entrées": "Reading the inputs",
    "clavier, souris, manettes": "keyboard, mouse, gamepads",
    "Attente": "Wait",
    "reste de la durée minimale d'une trame (FrameRateLimit)": "rest of the minimum frame duration (FrameRateLimit)",
    "Pour chaque personnage actif": "For each active character",
    "Animation": "Animation",
    "image suivante des canaux": "next frame of the channels",
    "Réflexion": "Thinking",
    "réflexes, puis intelligence": "reflexes, then intelligence",
    "Mécanique": "Mechanics",
    "selon la carte d'identité": "according to the identity card",
    "Lumière": "Light",
    "Secteur": "Sector",
    "a-t-il changé ?": "has it changed?",
    "fichier .lvl": ".lvl file",
    "vidage de la mémoire du moteur": "dump of the engine memory",
    "(pointeurs sur 32 bits)": "(32-bit pointers)",
    "fichier .ptr": ".ptr file",
    "où sont les pointeurs,": "where the pointers are,",
    "et vers quelle zone": "and to which zone",
    "Jeu d'origine (Mac, 32 bits, gros-boutiste)": "Original game (Mac, 32-bit, big-endian)",
    "Zone lue d'un bloc": "Zone read in one block",
    "chaque pointeur relogé :": "each pointer relocated:",
    "début de la zone + décalage": "start of the zone + offset",
    "Le jeu suit les pointeurs": "The game follows the pointers",
    "un petit répertoire lu au curseur,": "a small directory read by cursor,",
    "tout le reste utilisé en place": "everything else used in place",
    "Portage natif (64 bits, ordre des octets de l'hôte)": "Native port (64-bit, host byte order)",
    "Schéma de types": "Type schema",
    "123 zones décrites,": "123 zones described,",
    "chaque mot du .ptr": "each word of the .ptr",
    "réclamé par un": "claimed by a",
    "champ pointeur": "pointer field",
    "Tampon (vrac)": "Buffer (bulk)",
    "sommets, index, clés :": "vertices, indices, keys:",
    "en place, retournés": "in place, swapped",
    "Arène": "Arena",
    "structures à pointeurs": "structures with pointers",
    "recopiées champ par champ": "copied field by field",
    "Table": "Table",
    "décalage du fichier": "file offset",
    "→ adresse native": "→ native address",
    "(recible tous": "(retargets all",
    "les pointeurs)": "the pointers)",
    "src/ : code de référence": "src/: reference code",
    "le moteur réécrit en C, vérifié au banc ; ne connaît que Win32, Direct3D 8, DirectInput 8, usnd, QuickTime":
        "the engine rewritten in C, checked on the bench; only knows Win32, Direct3D 8, DirectInput 8, usnd, QuickTime",
    "Colle et émulations (port/glue, port/win32_*, lecteur de films) : ce que le jeu croit appeler":
        "Glue and emulations (port/glue, port/win32_*, movie player): what the game thinks it calls",
    "zones .lvl/.ptr": ".lvl/.ptr zones",
    "Interfaces abstraites (une par service)": "Abstract interfaces (one per service)",
    "Dorsaux, choisis à la construction (tools/native/build.sh)": "Backends, chosen at build time (tools/native/build.sh)",
    "MoltenVK sur Mac": "MoltenVK on Mac",
    "mixeur logiciel": "software mixer",
    "C standard": "standard C",
    "tables générées": "generated tables",
    "fenêtre, entrées, fils": "window, inputs, threads",
    "décodeurs": "decoders",
}
# noms de fichiers et d'API, identiques dans les deux langues | EN: file and API names, the same in both languages
COMMUNS = {"", "d3d8.c", "Direct3D 8", "snd.c", "usnd", "r3_zones.c", "win32_*.c, dinput8.c", "Win32, DirectInput",
           "r3_movie.c", "QuickTime", "r3_render.h", "r3_sound.h", "r3_loader.h", "r3_host.h · r3_sys.h", "r3_video.h",
           "vulkan · null", "sdl3 · null", "sdl3 · posix", "ffmpeg · null"}
EN = "--en" in sys.argv
if EN:
    SORTIE = os.path.join(os.path.dirname(SORTIE), "en", "figures")
    os.makedirs(SORTIE, exist_ok=True)


def _tr(t):
    return t if not EN or t in COMMUNS else ANGLAIS[t]


def _esc(t):
    t = _tr(t)
    return t.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


class Svg:
    def __init__(self, l, h):
        self.l, self.h = l, h
        self.dessus = []  # titres des cadres, écrits en dernier | EN: box titles, written last
        self.morceaux = [
            '<defs><marker id="fl" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" '
            'orient="auto-start-reverse"><path d="M0,0 L10,5 L0,10 z" fill="%s"/></marker></defs>' % ENCRE]

    def texte(self, x, y, t, taille=12, gras=False, ancre="middle", couleur=ENCRE, italique=False, halo=False,
              dest=None):
        attrs = ' font-style="italic"' if italique else ""
        if halo:  # liseré blanc : le texte reste lisible quand une flèche passe dessous | EN: white outline: the text stays readable when an arrow passes underneath
            attrs += ' stroke="white" stroke-width="5" paint-order="stroke"'
        (self.morceaux if dest is None else dest).append(
            '<text x="%g" y="%g" font-family="%s" font-size="%g" font-weight="%s" text-anchor="%s" fill="%s"%s>'
            '%s</text>' % (x, y, POLICE, taille, "bold" if gras else "normal", ancre, couleur, attrs, _esc(t)))

    def boite(self, x, y, l, h, lignes, fond="#fff", taille=12.5, trait=ENCRE, tirets=False, gauche=False):
        d = ' stroke-dasharray="5,4"' if tirets else ""
        self.morceaux.append(
            '<rect x="%g" y="%g" width="%g" height="%g" rx="6" fill="%s" stroke="%s" stroke-width="1.3"%s/>'
            % (x, y, l, h, fond, trait, d))
        n = len(lignes)
        ih = taille * 1.35
        y0 = y + h / 2 - (n - 1) * ih / 2 + taille * 0.35
        for k, t in enumerate(lignes):
            if gauche:
                self.texte(x + 10, y0 + k * ih, t, taille if k == 0 else taille - 1.5, gras=(k == 0), ancre="start")
            else:
                self.texte(x + l / 2, y0 + k * ih, t, taille if k == 0 else taille - 1.5, gras=(k == 0))

    def cadre(self, x, y, l, h, titre, fond="none", tirets=True):
        d = ' stroke-dasharray="6,4"' if tirets else ""
        self.morceaux.append(
            '<rect x="%g" y="%g" width="%g" height="%g" rx="10" fill="%s" stroke="#888" stroke-width="1.2"%s/>'
            % (x, y, l, h, fond, d))
        self.texte(x + 12, y + 18, titre, 12, gras=True, ancre="start", couleur="#555", halo=True, dest=self.dessus)

    def fleche(self, x1, y1, x2, y2, etiquette=None, dy=-6, couleur=ENCRE, tirets=False, taille=11):
        d = ' stroke-dasharray="5,4"' if tirets else ""
        self.morceaux.append(
            '<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="%s" stroke-width="1.5" marker-end="url(#fl)"%s/>'
            % (x1, y1, x2, y2, couleur, d))
        if etiquette:
            self.texte((x1 + x2) / 2, (y1 + y2) / 2 + dy, etiquette, taille, couleur=couleur)

    def chemin(self, d, couleur=ENCRE, tirets=False):
        t = ' stroke-dasharray="5,4"' if tirets else ""
        self.morceaux.append('<path d="%s" fill="none" stroke="%s" stroke-width="1.5" marker-end="url(#fl)"%s/>'
                             % (d, couleur, t))

    def ecrire(self, nom):
        s = ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d">'
             '<rect width="100%%" height="100%%" fill="white"/>%s</svg>\n'
             % (self.l, self.h, self.l, self.h, "".join(self.morceaux + self.dessus)))
        with open(os.path.join(SORTIE, nom), "w", encoding="utf-8") as f:
            f.write(s)
        print("écrit", nom)


def fig01_banc():
    """Chapitre 3 : le banc différentiel. | EN: Chapter 3: the differential test bench."""
    s = Svg(820, 470)
    s.boite(210, 20, 400, 62, ["Tirage d'un cas", "zone de test de 4 Ko, arguments d'après le nom décoré,",
                                "globales lues par la fonction"], TEINTE["gris"])
    s.cadre(20, 110, 780, 250, "Un seul Unicorn, corrigé pour se comporter comme un G4 (PowerPC 7447A)")
    s.boite(50, 150, 320, 90, ["Fonction d'origine", "fragment PEF du jeu Mac 1.0.2", "(ABI CFM, TOC dans r2)"],
            TEINTE["orig"])
    s.boite(450, 150, 320, 90, ["Même fonction, réécrite en C", "src/ compilé par clang pour PowerPC",
                                 "(ABI SysV, liée à part)"], TEINTE["recomp"])
    s.fleche(330, 82, 210, 150)
    s.fleche(490, 82, 610, 150)
    s.boite(200, 280, 420, 60, ["Fonctions qu'elle appelle et qui ne sont pas encore en C",
                                 "exécutées dans l'original, par un raccord SysV → CFM"], TEINTE["donnees"])
    s.chemin("M 610 240 L 520 280", tirets=True)
    s.chemin("M 210 240 L 300 280", tirets=True)
    s.boite(140, 385, 540, 62, ["Comparaison au bit près", "zone de test, globales, r3 et f1,",
                                 "journal des appels de bibliothèque"], "#fff")
    s.chemin("M 80 240 L 80 416 L 140 416", couleur=TEINTE["bleu"])
    s.chemin("M 740 240 L 740 416 L 680 416", couleur=TEINTE["vert"])
    s.ecrire("fig01-banc.svg")


def fig02_trame():
    """Chapitre 4 : une trame du moteur. | EN: Chapter 4: one engine frame."""
    s = Svg(820, 600)
    etapes = [
        ("Boucle du moteur (fn_vEngine)", "son synchronisé, hiérarchie dynamique, caméras, textures animées"),
        ("Ordres de l'IA traités par lot", "AI_vBatchProccessOrder"),
        ("Échange des tampons", "attente de la synchronisation, présentation de l'image précédente"),
        ("Horloge du moteur", "durée de la trame, temps utile"),
        ("Affichage de chaque fenêtre de joueur", "caméra, secteurs visibles, objets, effets"),
        ("Objets superposés", "fenêtre « fixe » : interface, textes"),
        ("Lecture des entrées", "clavier, souris, manettes"),
        ("Attente", "reste de la durée minimale d'une trame (FrameRateLimit)"),
    ]
    y = 20
    for k, (titre, detail) in enumerate(etapes):
        fond = TEINTE["recomp"] if k == 0 else (TEINTE["orig"] if k in (2, 4, 5) else TEINTE["gris"])
        s.boite(40, y, 420, 52, [titre, detail], fond, taille=12)
        if k < len(etapes) - 1:
            s.fleche(250, y + 52, 250, y + 70)
        y += 70
    s.cadre(490, 20, 310, 330, "Pour chaque personnage actif")
    perso = [("Animation", "image suivante des canaux"), ("Réflexion", "réflexes, puis intelligence"),
             ("Mécanique", "selon la carte d'identité"), ("Lumière", ""), ("Secteur", "a-t-il changé ?")]
    yy = 45
    for k, (t, d) in enumerate(perso):
        s.boite(520, yy, 250, 46, [t, d] if d else [t], TEINTE["recomp"], taille=12)
        if k < len(perso) - 1:
            s.fleche(645, yy + 46, 645, yy + 60)
        yy += 60
    s.chemin("M 460 46 L 490 60", tirets=True)
    s.ecrire("fig02-trame.svg")


def fig03_chargement():
    """Chapitre 5 : deux façons de charger une zone. | EN: Chapter 5: two ways of loading an area."""
    s = Svg(860, 470)
    s.boite(20, 30, 200, 70, ["fichier .lvl", "vidage de la mémoire du moteur", "(pointeurs sur 32 bits)"],
            TEINTE["donnees"])
    s.boite(20, 130, 200, 70, ["fichier .ptr", "où sont les pointeurs,", "et vers quelle zone"], TEINTE["donnees"])
    s.cadre(260, 15, 580, 200, "Jeu d'origine (Mac, 32 bits, gros-boutiste)")
    s.boite(290, 55, 240, 120, ["Zone lue d'un bloc", "", "chaque pointeur relogé :", "début de la zone + décalage"],
            TEINTE["orig"])
    s.boite(570, 55, 240, 120, ["Le jeu suit les pointeurs", "", "un petit répertoire lu au curseur,",
                                 "tout le reste utilisé en place"], TEINTE["orig"])
    s.fleche(220, 65, 290, 90)
    s.fleche(220, 165, 290, 140)
    s.fleche(530, 115, 570, 115)
    s.cadre(260, 240, 580, 215, "Portage natif (64 bits, ordre des octets de l'hôte)")
    s.boite(290, 280, 160, 150, ["Schéma de types", "123 zones décrites,", "chaque mot du .ptr", "réclamé par un",
                                  "champ pointeur"], TEINTE["recomp"])
    s.boite(480, 275, 160, 70, ["Tampon (vrac)", "sommets, index, clés :", "en place, retournés"], TEINTE["gris"])
    s.boite(480, 365, 160, 70, ["Arène", "structures à pointeurs", "recopiées champ par champ"], TEINTE["recomp"])
    s.boite(670, 300, 150, 110, ["Table", "décalage du fichier", "→ adresse native", "(recible tous", "les pointeurs)"],
            TEINTE["recomp"])
    s.fleche(220, 185, 290, 330, tirets=True)
    s.fleche(450, 330, 480, 310)
    s.fleche(450, 370, 480, 400)
    s.fleche(640, 310, 670, 340)
    s.fleche(640, 400, 670, 380)
    s.ecrire("fig03-chargement.svg")


def fig04_couches():
    """Chapitre 12 : les couches du portage. | EN: Chapter 12: the layers of the port."""
    s = Svg(860, 520)
    s.boite(30, 20, 800, 60, ["src/ : code de référence", "le moteur réécrit en C, vérifié au banc ; ne connaît que Win32, "
                              "Direct3D 8, DirectInput 8, usnd, QuickTime"], TEINTE["orig"])
    s.cadre(30, 105, 800, 120, "Colle et émulations (port/glue, port/win32_*, lecteur de films) : ce que le jeu croit appeler")
    colle = [("d3d8.c", "Direct3D 8"), ("snd.c", "usnd"), ("r3_zones.c", "zones .lvl/.ptr"),
             ("win32_*.c, dinput8.c", "Win32, DirectInput"), ("r3_movie.c", "QuickTime")]
    x = 45
    for nom, role in colle:
        s.boite(x, 140, 148, 66, [nom, role], TEINTE["recomp"], taille=11.5)
        x += 156
    s.cadre(30, 250, 800, 110, "Interfaces abstraites (une par service)")
    inter = ["r3_render.h", "r3_sound.h", "r3_loader.h", "r3_host.h · r3_sys.h", "r3_video.h"]
    x = 45
    for nom in inter:
        s.boite(x, 285, 148, 50, [nom], "#fff", taille=11.5)
        x += 156
    s.cadre(30, 385, 800, 120, "Dorsaux, choisis à la construction (tools/native/build.sh)")
    dors = [("vulkan · null", "MoltenVK sur Mac"), ("sdl3 · null", "mixeur logiciel"), ("C standard", "tables générées"),
            ("sdl3 · posix", "fenêtre, entrées, fils"), ("ffmpeg · null", "décodeurs")]
    x = 45
    for nom, role in dors:
        s.boite(x, 420, 148, 66, [nom, role], TEINTE["gris"], taille=11.5)
        x += 156
    for k in range(5):
        cx = 45 + 74 + k * 156
        s.fleche(cx, 206, cx, 285)
        s.fleche(cx, 335, cx, 420)
    s.fleche(430, 80, 430, 140)
    s.ecrire("fig04-couches.svg")


if __name__ == "__main__":
    fig01_banc()
    fig02_trame()
    fig03_chargement()
    fig04_couches()
