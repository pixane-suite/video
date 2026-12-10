# Fabrique les modèles « Repères » (flèche, cercle, encadré, clic) pour montrer quelque chose à l'écran dans un tutoriel :
# python outils/reperes.py -> ressources/modeles/r-*.json. Mesures pour une image de 1080 lignes, temps en 25es de seconde.
import json, os

DOSSIER = os.path.join(os.path.dirname(__file__), '..', 'ressources', 'modeles')
FAMILLE = {'fr': 'Repères (tutoriels)', 'en': 'Markers (tutorials)'}


def anim(e=None, s=None):
    o = {}
    if e:
        o['e'] = e
    if s:
        o['s'] = s
    return o


def champs(texte_fr, texte_en):
    return [
        {'cle': 'texte', 'genre': 'texte', 'nom': {'fr': 'Texte (peut rester vide)', 'en': 'Text (may stay empty)'},
         'valeur': {'fr': texte_fr, 'en': texte_en}},
        {'cle': 'accent', 'genre': 'couleur', 'nom': {'fr': 'Couleur du repère', 'en': 'Marker colour'}, 'valeur': '#ffd23f'},
        {'cle': 'c_texte', 'genre': 'couleur', 'nom': {'fr': 'Couleur du texte', 'en': 'Text colour'}, 'valeur': '#ffffff'},
        {'cle': 'plaque', 'genre': 'couleur', 'nom': {'fr': 'Fond du texte', 'en': 'Text background'}, 'valeur': '#c8101014'},
    ]


def texte(x, y, taille=40, centre=None):
    t = {'id': 't', 'type': 'texte', 'si': ['texte'], 'texte': '{texte}', 'x': x, 'y': y, 'taille': taille,
         'graisse': 'titre', 'couleur': '{c_texte}', 'sans_dessin': True}
    if centre:
        t['centre'] = centre
    return [
        t,
        {'id': 'fond', 'type': 'rect', 'si': ['texte'], 'suit': ['t'], 'marge': [18, 10, 18, 10], 'rayon': 14,
         'couleur': '{plaque}', 'opacite': anim([[8, 0], [18, 1]], [[0, 1], [10, 0]])},
        {'type': 'copie', 'de': 't', 'opacite': anim([[10, 0], [20, 1]], [[0, 1], [10, 0]])},
    ]


def modele(id_, ordre, fr, en, position, calques, tfr, ten):
    return {'format': 1, 'ordre': ordre, 'famille': FAMILLE, 'id': 'pixane.' + id_, 'nom': {'fr': fr, 'en': en},
            'position': position, 'duree': 4, 'entree': 25, 'sortie': 14, 'champs': champs(tfr, ten), 'calques': calques}


# (les animations partent de l'image 1 : l'image 0 reste vide, même calculée un peu après le début)
# flèche pleine vers la droite, le texte à sa gauche ; elle glisse vers sa pointe puis va et vient doucement
FLECHE = [[0, 0.36], [0.6, 0.36], [0.6, 0.06], [1, 0.5], [0.6, 0.94], [0.6, 0.64], [0, 0.64]]
fleche = modele('r-fleche', 301, 'Flèche', 'Arrow', 4, texte(0, 24) + [
    {'id': 'f', 'type': 'rect', 'apres': 't', 'ecart': 34, 'x': 0, 'y': 0, 'l': 230, 'h': 110, 'points': FLECHE,
     'couleur': '{accent}', 'lumiere': '#80000000', 'taille_lumiere': 18,
     'dx': anim([[1, -90], [15, 0, 'rebond'], [40, 0], [52, 18, 'doux'], [64, 0, 'doux'], [76, 18, 'doux'], [88, 0, 'doux']]),
     'opacite': anim([[1, 0], [7, 1]], [[0, 1], [12, 0]])},
], 'Cliquez ici', 'Click here')

# cercle qui se trace autour de la chose à montrer, puis bat doucement
cercle = modele('r-cercle', 302, "Cercle d'attention", 'Attention circle', 4, [
    {'id': 'c', 'type': 'ellipse', 'x': 0, 'y': 0, 'l': 300, 'h': 300, 'trait': 12, 'couleur': '{accent}',
     'lumiere': '#80000000', 'taille_lumiere': 16, 'pivot': [0.5, 0.5],
     'trace': anim([[1, 0], [21, 1, 'doux']]),
     'ex': anim([[30, 1], [42, 1.06, 'doux'], [54, 1, 'doux'], [66, 1.06, 'doux'], [78, 1, 'doux']]),
     'ey': anim([[30, 1], [42, 1.06, 'doux'], [54, 1, 'doux'], [66, 1.06, 'doux'], [78, 1, 'doux']]),
     'opacite': anim(None, [[0, 1], [12, 0]])},
] + texte(0, 330, 36, 'c'), 'Ici', 'Here')

# encadré arrondi qui se trace (un bouton, un menu, une zone de l'écran)
encadre = modele('r-encadre', 303, 'Encadré', 'Box', 4, [
    {'id': 'r', 'type': 'rect', 'x': 0, 'y': 0, 'l': 520, 'h': 200, 'rayon': 22, 'trait': 10, 'couleur': '{accent}',
     'lumiere': '#80000000', 'taille_lumiere': 16, 'trace': anim([[1, 0], [23, 1, 'doux']]),
     'opacite': anim(None, [[0, 1], [12, 0]])},
] + texte(0, 230, 36, 'r'), 'Ce réglage', 'This setting')

# clic : un point et deux ondes qui s'élargissent et s'effacent (à poser sur l'endroit cliqué)
def onde(t0):
    return {'type': 'ellipse', 'x': 0, 'y': 0, 'l': 160, 'h': 160, 'trait': 11, 'couleur': '{accent}', 'pivot': [0.5, 0.5],
            'lumiere': '#80000000', 'taille_lumiere': 10,
            'ex': anim([[t0, 0.2], [t0 + 20, 1.25, 'doux']]), 'ey': anim([[t0, 0.2], [t0 + 20, 1.25, 'doux']]),
            'opacite': anim([[t0, 0], [t0 + 2, 1], [t0 + 10, 1], [t0 + 20, 0]])}
clic = modele('r-clic', 304, 'Clic', 'Click', 4, [
    {'id': 'p', 'type': 'ellipse', 'x': 56, 'y': 56, 'l': 48, 'h': 48, 'couleur': '{accent}', 'pivot': [0.5, 0.5],
     'lumiere': '#80000000', 'taille_lumiere': 12,
     'ex': anim([[1, 0], [7, 1.3, 'doux'], [11, 1, 'doux']]), 'ey': anim([[1, 0], [7, 1.3, 'doux'], [11, 1, 'doux']]),
     'opacite': anim(None, [[0, 1], [10, 0]])},
    onde(2), onde(14),
], '', '')
clic['champs'] = [c for c in clic['champs'] if c['cle'] == 'accent']
clic['duree'] = 2

for m in (fleche, cercle, encadre, clic):
    with open(os.path.join(DOSSIER, m['id'].split('.', 1)[1] + '.json'), 'w', encoding='utf-8', newline='\n') as f:
        json.dump(m, f, ensure_ascii=False, indent=1)
        f.write('\n')
print('4 modèles écrits')
