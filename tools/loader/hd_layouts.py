"""Dispositions des structures des niveaux de Rayman 3 HD (Xbox 360 / PS3, 2012) : écarts aux dispositions Mac
(loader_layouts.json), établis par les tailles des types du .dbg HD (docs/plan_ameliorations.md §4.5,
tools/hd/tailles_hd.py) et le contenu des zones. Prototype (2026-12-14).

Formes d'écart :
  - préfixe : un tampon de nom de mise au point de P octets AVANT la structure Mac ; les pointeurs HD désignent le
    début du tampon (docs/format_dbg_hd.md §2), donc tous les champs sont décalés de P ;
  - insertion : un champ remplacé ou agrandi au décalage o ; les champs qui suivent sont décalés de d.
"""

# Tailles de PLD_g_stBinaryInfo qui diffèrent (relevées dans le répertoire du fixe HD) :
#   0x350 GAM_g_a_hDebugInputEntries : 66 emplacements au lieu de 64 (mots relogés identiques jusque-là) ;
#   0x728 TXT_tdstFont : 4 836 (type eST_TxtFont du .dbg).
#   0x730 VID_tdstVideoList : 264 (les 24 octets Mac, puis 240 octets nuls).
# Le répertoire du fixe HD a aussi un second jeu de polices après le premier (deux octets, puis les polices) :
# voir fix_roots de walk.py.
# Fin du répertoire du fixe : poignées de textes du menu 2D (Mac 131) et matériaux du menu (Mac 4 + 35) ; la HD
# en a plus (menus HD : classements, succès, galerie…). Relevé : mots relogés vers des eST_Material jusqu'au mot
# qui précède le pointeur des banques d'animations (eST_ArrayPtr).
TEXTES_MENU = 207
# Correspondance pour une table de forme Mac (conversion hd_to_mac.py) : indice Mac → indice HD.
# Textes : alignement des numéros de texte (HD = Mac + 7 à 14, entrées HD insérées) ; Mac 106 à 108 sans
# correspondant sûr (pris sur le précédent) ; la HD a retiré des entrées (-1, pages d'options PC) : celles du Mac qui
# y tombaient prennent une entrée voisine. Approché : textes du menu possiblement faux, jamais de poignée -1.
TEXTES_MENU_MAC = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 49, 50, 51, 52, 53, 58, 59, 60, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 113, 113, 113, 115, 116, 117, 119, 120, 136, 137, 138, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 156, 157]
# Matériaux : appariés par le nom de la texture du premier étage (mnu_gen, mnu_fix, mnu_film, mnu_bouc, mondes…,
# mnu_opti, mnu_arca, mnu_flms, mnu_phts) ; la HD insère manettes, classements, essais, galerie d'art.
MATERIAUX_MENU_MAC = [1, 2, 3, 4, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56]
MATERIAUX_MENU = 100
BINARY_INFO = {0x350: 264, 0x728: 4836, 0x730: 264}

PREFIXE = {
    'struct tdstState': 80,
    'struct tdstComport': 256,
    'struct tdstAnim3d': 80,
}

# (type, décalage du champ remplacé, nom du champ, nouveau type du champ, ancienne fin du champ, décalage ajouté)
INSERTION = [
    # nom de secteur char[255] à +133 à la place de aAlign85[3] (164 → 416)
    ('struct SECT_tdstSector', 133, 'szNameHD', 'char[255]', 136, 252),
    # szName char[32] → char[256] (64 → 288)
    ('struct CINE_tdstCine_', 32, 'szName', 'char[256]', 64, 224),
    # nom de fichier _MAX_PATH du compilateur Xbox : char[128] → char[260] (204 → 336, alignement 4)
    ('struct GLI_tdstTexture_', 74, 'a128_cFileName', 'char[260]', 202, 132),
    # 4 octets ajoutés en fin (u16 : 9 sur un élément de 9 arêtes ?, puis 0) : 32 → 36 (eST_ColIndexedTriangles)
    ('struct COL_tdstElementIndexedTriangles', 32, 'a4_ucFinHD', 'unsigned char[4]', 32, 4),
]


def appliquer(L):
    """Modifie en place le dictionnaire des dispositions (clé : type, valeur : [taille, [[décalage, type, nom]]])."""
    for t, p in PREFIXE.items():
        sz, f = L[t]
        L[t] = [sz + p, [[0, f'char[{p}]', 'szNameHD']] + [[o + p, ft, fn] for o, ft, fn in f]]
    for t, o0, nom, nt, fin, d in INSERTION:
        sz, f = L[t]
        nf = []
        if o0 == sz:                           # ajout en fin de structure
            L[t] = [sz + d, f + [[o0, nt, nom]]]
            continue
        for o, ft, fn in f:
            if o < o0:
                nf.append([o, ft, fn])
            elif o == o0:
                nf.append([o, nt, nom])
            elif o >= fin:
                nf.append([o + d, ft, fn])
            # champs entre o0 et fin : absorbés par le nouveau champ
        L[t] = [sz + d, nf]
    return L
