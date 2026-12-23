#!/usr/bin/env python3
"""Assemble le livre : chapters/*.md -> livre.md (un seul fichier, table des matières) -> livre.html.

Bibliothèque standard seulement. Le Markdown des chapitres est converti ici même, sans dépendance : titres
(# à ####), paragraphes, **gras**, *italique*, `code`, liens, images, blocs de code délimités, citations,
listes à puces et numérotées (imbriquées par l'indentation), tableaux à barres, filets (---), et lignes de
HTML brut passées telles quelles (une ligne qui commence par « < »).

Schémas : ceux du livre sont en ASCII (blocs ```text) ou en SVG (figures/, dessinés par
figures/make_figures.py). Un bloc ```mermaid est aussi accepté : il sort en <pre class="mermaid">, lisible
comme texte ; avec --mermaid, la page charge le script de Mermaid depuis un CDN et le dessine (il faut alors
un accès au réseau à la lecture).

    python3 -I book/build.py              # livre.md + livre.html
    python3 -I book/build.py --mermaid    # idem, avec le script de Mermaid dans la page
    python3 -I book/build.py --pdf        # idem, puis livre.pdf (Chrome ou Chromium sans interface)
    python3 -I book/build.py --en         # version anglaise : en/chapters/*.md -> en/book.md + en/book.html

PDF : livre.html imprimé par Chrome sans interface (--headless, profil jetable dans un dossier temporaire),
avec la mise en page d'impression de la feuille de style (A4, un chapitre par page). Voir README.md.

EN: Assembles the book: the .md files of chapters/ -> livre.md (a single file, table of contents) -> livre.html.

Standard library only. The chapters' Markdown is converted right here, with no dependency: headings
(# to ####), paragraphs, **bold**, *italic*, `code`, links, images, fenced code blocks, quotes,
bulleted and numbered lists (nested by indentation), pipe tables, rules (---), and raw HTML lines passed
through as is (a line that starts with "<").

Diagrams: those of the book are in ASCII (```text blocks) or SVG (figures/, drawn by
figures/make_figures.py). A ```mermaid block is also accepted: it comes out as <pre class="mermaid">, readable
as text; with --mermaid, the page loads the Mermaid script from a CDN and draws it (network access is then
needed when reading).

    python3 -I book/build.py              # livre.md + livre.html
    python3 -I book/build.py --mermaid    # same, with the Mermaid script in the page
    python3 -I book/build.py --pdf        # same, then livre.pdf (headless Chrome or Chromium)
    python3 -I book/build.py --en         # English version: en/chapters/*.md -> en/book.md + en/book.html

PDF: livre.html printed by headless Chrome (--headless, throwaway profile in a temporary directory),
with the style sheet's print layout (A4, one chapter per page). See README.md.
"""
import html
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unicodedata

ICI = os.path.dirname(os.path.abspath(__file__))
# --en : version anglaise, chapitres et sorties dans en/ | EN: --en: English version, chapters and outputs in en/
EN = "--en" in sys.argv
if EN:
    ICI = os.path.join(ICI, "en")
CHAPITRES = os.path.join(ICI, "chapters")
TITRE = "The Rayman 3 engine, read and rebuilt" if EN else "Le moteur de Rayman 3, lu et reconstruit"
TDM = "Table of contents" if EN else "Table des matières"
NOM = "book" if EN else "livre"
MERMAID_CDN = ("<script type=\"module\">import mermaid from "
               "'https://cdn.jsdelivr.net/npm/mermaid@11/dist/mermaid.esm.min.mjs';"
               "mermaid.initialize({startOnLoad: true});</script>")


def ancre(texte):
    """Identifiant d'ancre : minuscules sans accents, mots séparés par des tirets.
    EN: Anchor id: lowercase without accents, words separated by hyphens."""
    t = unicodedata.normalize("NFKD", texte)
    t = "".join(c for c in t if not unicodedata.combining(c))
    t = re.sub(r"[`*_]", "", t.lower())
    return re.sub(r"[^a-z0-9]+", "-", t).strip("-")


def esc(t):
    return html.escape(t, quote=False)


def en_ligne(t):
    """Balisage en ligne sur un texte déjà échappé ; le code est mis à l'abri d'abord.
    EN: Inline markup on already escaped text; code is set aside first."""
    codes = []

    def garde(m):
        codes.append("<code>" + m.group(1) + "</code>")
        return "\x00%d\x00" % (len(codes) - 1)

    t = re.sub(r"`([^`]+)`", garde, t)
    t = re.sub(r"!\[([^\]]*)\]\(([^)\s]+)\)", r'<img src="\2" alt="\1">', t)
    t = re.sub(r"\[([^\]]+)\]\(([^)\s]+)\)", r'<a href="\2">\1</a>', t)
    t = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", t)
    t = re.sub(r"(?<![*\w])\*([^*\s][^*]*?)\*(?![*\w])", r"<em>\1</em>", t)
    t = re.sub(r"\x00(\d+)\x00", lambda m: codes[int(m.group(1))], t)
    return t


RE_ELEMENT = re.compile(r"^(\s*)([-*]|\d+\.)\s+(.*)$")


def liste(lignes, i):
    """Lit une liste (imbriquée par l'indentation) à partir de la ligne i ; rend (html, ligne suivante).
    EN: Reads a list (nested by indentation) from line i; returns (html, next line)."""
    m = RE_ELEMENT.match(lignes[i])
    retrait = len(m.group(1))
    balise = "ol" if m.group(2)[0].isdigit() else "ul"
    elements = []
    while i < len(lignes):
        ln = lignes[i]
        m = RE_ELEMENT.match(ln)
        if m and len(m.group(1)) == retrait:
            elements.append([m.group(3), ""])
            i += 1
        elif m and len(m.group(1)) > retrait and elements:
            sous, i = liste(lignes, i)
            elements[-1][1] += sous
        elif ln.strip() and elements and len(ln) - len(ln.lstrip()) > retrait and not m:
            elements[-1][0] += " " + ln.strip()
            i += 1
        else:
            break
    corps = "".join("<li>%s%s</li>" % (en_ligne(esc(t)), s) for t, s in elements)
    return "<%s>%s</%s>" % (balise, corps, balise), i


def md_vers_html(md):
    lignes = md.split("\n")
    sortie, i, tdm = [], 0, []
    para = []

    def vider():
        if para:
            sortie.append("<p>" + en_ligne(esc(" ".join(para))) + "</p>")
            para.clear()

    while i < len(lignes):
        ln = lignes[i]
        s = ln.strip()
        if s.startswith("```"):
            vider()
            langue = s[3:].strip()
            j = i + 1
            tampon = []
            while j < len(lignes) and not lignes[j].strip().startswith("```"):
                tampon.append(lignes[j])
                j += 1
            if langue == "mermaid":
                sortie.append('<pre class="mermaid">' + esc("\n".join(tampon)) + "</pre>")
            else:
                sortie.append("<pre><code>" + esc("\n".join(tampon)) + "</code></pre>")
            i = j + 1
            continue
        if s.startswith("<"):
            vider()
            mp = re.match(r'<h1 class="part" id="([^"]+)">(.*)</h1>', s)
            if mp:
                tdm.append((0, mp.group(2), mp.group(1)))
            sortie.append(ln)
            i += 1
            continue
        m = re.match(r"^(#{1,4})\s+(.*)$", s)
        if m:
            vider()
            niveau, texte = len(m.group(1)), m.group(2)
            ident = ancre(texte)
            if niveau <= 2:
                tdm.append((niveau, texte, ident))
            sortie.append('<h%d id="%s">%s</h%d>' % (niveau, ident, en_ligne(esc(texte)), niveau))
            i += 1
            continue
        if re.match(r"^-{3,}$", s):
            vider()
            sortie.append("<hr>")
            i += 1
            continue
        if s.startswith(">"):
            vider()
            tampon = []
            while i < len(lignes) and lignes[i].strip().startswith(">"):
                tampon.append(lignes[i].strip()[1:].lstrip())
                i += 1
            dedans = md_vers_html("\n".join(tampon))[0]
            cls = ' class="encadre"' if tampon and tampon[0].startswith("**") else ""
            sortie.append("<blockquote%s>%s</blockquote>" % (cls, dedans))
            continue
        if s.startswith("|") and i + 1 < len(lignes) and re.match(r"^\|?\s*:?-{3,}", lignes[i + 1].strip()):
            vider()
            tete = [c.strip() for c in s.strip("|").split("|")]
            i += 2
            rangs = []
            while i < len(lignes) and lignes[i].strip().startswith("|"):
                rangs.append([c.strip() for c in lignes[i].strip().strip("|").split("|")])
                i += 1
            t = ["<table><thead><tr>"] + ["<th>%s</th>" % en_ligne(esc(c)) for c in tete] + ["</tr></thead><tbody>"]
            for r in rangs:
                t.append("<tr>" + "".join("<td>%s</td>" % en_ligne(esc(c)) for c in r) + "</tr>")
            t.append("</tbody></table>")
            sortie.append("".join(t))
            continue
        if RE_ELEMENT.match(ln) and not para:
            bloc, i = liste(lignes, i)
            sortie.append(bloc)
            continue
        if RE_ELEMENT.match(ln) and para and len(ln) - len(ln.lstrip()) == 0:
            vider()
            bloc, i = liste(lignes, i)
            sortie.append(bloc)
            continue
        if not s:
            vider()
            i += 1
            continue
        para.append(s)
        i += 1
    vider()
    return "\n".join(sortie), tdm


CSS = """
body { font-family: 'Iowan Old Style', 'Palatino', Georgia, serif; font-size: 11pt; line-height: 1.55;
       color: #1d1d1f; max-width: 46em; margin: 2em auto; padding: 0 1em; }
h1 { font-size: 21pt; margin: 2.2em 0 .6em; border-bottom: 2px solid #1d1d1f; padding-bottom: .2em; }
h1.part { text-align: center; border: none; font-size: 25pt; margin: 3em 0 1em; color: #3b3b3f; }
h2 { font-size: 14pt; margin: 1.6em 0 .5em; }
h3 { font-size: 12pt; margin: 1.3em 0 .4em; }
h4 { font-size: 11pt; margin: 1.1em 0 .3em; font-style: italic; }
p { margin: .5em 0 .7em; text-align: justify; hyphens: auto; }
code { font-family: Menlo, 'SF Mono', monospace; font-size: 9pt; background: #f2f2f4; padding: 0 .2em;
       border-radius: 2px; }
pre { background: #f5f5f7; border: 1px solid #e0e0e4; padding: .7em .9em; overflow-x: auto; font-size: 8.6pt;
      line-height: 1.38; }
pre code { background: none; padding: 0; font-size: inherit; }
pre.mermaid { background: #fff; font-family: Menlo, monospace; }
blockquote { margin: 1em 0; padding: .4em 1em; border-left: 3px solid #9aa0a6; color: #333; }
blockquote.encadre { background: #eef4fb; border-left: 4px solid #3b73b9; }
table { border-collapse: collapse; margin: .8em 0 1em; font-size: 9.5pt; width: 100%; }
th, td { border: 1px solid #d0d0d6; padding: .3em .5em; vertical-align: top; text-align: left; }
th { background: #f0f0f3; }
img { display: block; max-width: 100%; margin: 1em auto .3em; }
img[src$='.png'] { max-width: 80%; }
.legende { text-align: center; font-size: 9pt; color: #555; margin: 0 0 1.2em; font-style: italic; }
.titre { text-align: center; margin: 4em 0; }
.titre h1 { border: none; font-size: 28pt; }
.tdm a { color: inherit; text-decoration: none; }
.tdm ul { list-style: none; padding-left: 0; }
.tdm li.partie { font-weight: bold; margin: .9em 0 .2em; }
.tdm li.chap { margin: .12em 0 .12em 1.4em; }
a { color: #2a5ca8; }
hr { border: none; border-top: 1px solid #ccc; margin: 1.5em 0; }
@page { size: A4; margin: 2cm 1.8cm 2.2cm; }
@media print {
  body { max-width: none; margin: 0; padding: 0; font-size: 10.5pt; }
  h1, h1.part { break-before: page; }
  .titre h1, .tdm h1 { break-before: auto; }
  .tdm { break-before: page; }
  h1, h2, h3, h4 { break-after: avoid; }
  pre { white-space: pre-wrap; overflow: visible; break-inside: avoid; }
  table, img, blockquote { break-inside: avoid; }
  a { color: inherit; text-decoration: none; }
}
"""


def lire_chapitres():
    noms = sorted(f for f in os.listdir(CHAPITRES) if f.endswith(".md"))
    textes = []
    for nom in noms:
        with open(os.path.join(CHAPITRES, nom), encoding="utf-8") as f:
            textes.append((nom, f.read().rstrip("\n") + "\n"))
    return textes


def titres_un(md):
    """Titres de niveau 1 et parties, hors des blocs de code : [(niveau, texte, ancre)].
    EN: Level 1 headings and parts, outside code blocks: [(level, text, anchor)]."""
    res, dans_code = [], False
    for ln in md.split("\n"):
        s = ln.strip()
        if s.startswith("```"):
            dans_code = not dans_code
            continue
        if dans_code:
            continue
        mp = re.match(r'<h1 class="part" id="([^"]+)">(.*)</h1>', s)
        if mp:
            res.append((0, mp.group(2), mp.group(1)))
        m = re.match(r"^#\s+(.*)$", s)
        if m:
            res.append((1, m.group(1), ancre(m.group(1))))
    return res


def mots(md):
    sans_code = re.sub(r"```.*?```", " ", md, flags=re.S)
    return len(re.findall(r"[\wÀ-ÿ'’-]+", sans_code))


def main():
    mermaid = "--mermaid" in sys.argv
    chapitres = lire_chapitres()
    md = "\n".join(t for _, t in chapitres)
    entrees = [e for e in titres_un(md) if e[1] not in (TITRE, TDM)]

    # livre.md : table des matières en Markdown (liens vers les ancres des titres)
    # EN: livre.md: table of contents in Markdown (links to the heading anchors)
    tdm_md = ["# " + TDM, ""]
    dans_partie = False
    for niveau, texte, ident in entrees:
        if niveau == 0:
            dans_partie = True
            tdm_md.append("- **[%s](#%s)**" % (texte, ident))
        else:
            tdm_md.append("%s- [%s](#%s)" % ("  " if dans_partie else "", texte.replace("`", ""), ident))
    # une ancre explicite devant chaque titre de niveau 1 : les liens marchent quel que soit le lecteur de Markdown
    # EN: an explicit anchor before each level 1 heading: links work whatever the Markdown reader
    lignes, dans_code = [], False
    for ln in md.split("\n"):
        if ln.strip().startswith("```"):
            dans_code = not dans_code
        m = None if dans_code else re.match(r"^#\s+(.*)$", ln.strip())
        if m and m.group(1) != TITRE:
            lignes.append('<a id="%s"></a>' % ancre(m.group(1)))
            lignes.append("")
        lignes.append(ln)
    livre_md = "\n".join(lignes).replace("<!-- TDM -->", "\n".join(tdm_md), 1)
    with open(os.path.join(ICI, NOM + ".md"), "w", encoding="utf-8") as f:
        f.write(livre_md)
    print("écrit %s.md" % NOM)

    # livre.html : la table des matières est refaite en HTML
    # EN: livre.html: the table of contents is rebuilt in HTML
    corps, _ = md_vers_html(md)
    tdm = ['<div class="tdm"><h1 id="%s">%s</h1><ul>' % (ancre(TDM), TDM)]
    for niveau, texte, ident in entrees:
        cls = "partie" if niveau == 0 else "chap"
        tdm.append('<li class="%s"><a href="#%s">%s</a></li>' % (cls, ident, en_ligne(esc(texte))))
    tdm.append("</ul></div>")
    corps = corps.replace("<!-- TDM -->", "\n".join(tdm), 1)
    page = ("<!doctype html><html lang=\"%s\"><head><meta charset=\"utf-8\"><title>%s</title><style>%s</style>%s"
            "</head><body>%s</body></html>\n" % ("en" if EN else "fr", TITRE, CSS, MERMAID_CDN if mermaid else "", corps))
    with open(os.path.join(ICI, NOM + ".html"), "w", encoding="utf-8") as f:
        f.write(page)
    print("écrit %s.html" % NOM + (" (avec Mermaid)" if mermaid else ""))

    if "--pdf" in sys.argv:
        faire_pdf()

    total = 0
    for nom, texte in chapitres:
        n = mots(texte)
        total += n
        print("  %-28s %6d mots" % (nom, n))
    print("  %-28s %6d mots" % ("total", total))


NAVIGATEURS = ["/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
               "/Applications/Chromium.app/Contents/MacOS/Chromium",
               "google-chrome", "chromium", "chromium-browser"]


def faire_pdf():
    """livre.html -> livre.pdf par un Chrome sans interface, avec un profil jetable (le profil de l'utilisateur
    n'est jamais ouvert).

    EN: livre.html -> livre.pdf with headless Chrome, using a throwaway profile (the user's profile is never
    opened)."""
    exe = next((n for n in NAVIGATEURS if os.path.exists(n) or shutil.which(n)), None)
    if exe is None:
        sys.exit("pas de Chrome ni de Chromium : imprimer livre.html depuis un navigateur (voir README.md)")
    sortie = os.path.join(ICI, NOM + ".pdf")
    with tempfile.TemporaryDirectory() as profil:
        subprocess.run([exe, "--headless=new", "--disable-gpu", "--no-first-run", "--user-data-dir=" + profil,
                        "--no-pdf-header-footer", "--print-to-pdf=" + sortie,
                        "file://" + os.path.join(ICI, NOM + ".html")],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300)
    print("écrit %s.pdf (%d Ko)" % (NOM, os.path.getsize(sortie) // 1024))


if __name__ == "__main__":
    main()
