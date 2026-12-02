# Fabrique les descriptions des bandeaux (ressources/modeles/b-*.json) : python outils/bandeaux.py
# Mesures pour une image de 1080 lignes, temps en 25es de seconde (voir src/modeles_titres.h).
import json, math, os, random

DOSSIER = os.path.join(os.path.dirname(__file__), '..', 'ressources', 'modeles')
FAMILLES = {
    'plaques': {'fr': 'Bandeaux : plaques', 'en': 'Lower thirds: plates'},
    'lignes': {'fr': 'Bandeaux : lignes', 'en': 'Lower thirds: lines'},
    'formes': {'fr': 'Bandeaux : formes', 'en': 'Lower thirds: shapes'},
    'lumiere': {'fr': 'Bandeaux : dégradés et lumière', 'en': 'Lower thirds: gradients and light'},
    'styles': {'fr': 'Bandeaux : styles', 'en': 'Lower thirds: styles'},
}


def anim(e=None, s=None):
    o = {}
    if e:
        o['e'] = e
    if s:
        o['s'] = s
    return o


def ouvre(t0, t1, s0=20, s1=36, allure='doux'):  # 0 -> 1 à l'entrée, 1 -> 0 à la sortie
    return anim([[t0, 0], [t1, 1, allure]], [[s0, 1], [s1, 0, 'accel']])


def couleur(cle, fr, en, valeur):
    return {'cle': cle, 'genre': 'couleur', 'nom': {'fr': fr, 'en': en}, 'valeur': valeur}


def champs(accent='#4f7cff', accent2='#a78bfa', plaque='#d8161a24', c_titre='#ffffff', c_sous='#dfe5f5', titre=None, sous=None, plus=()):
    l = [{'cle': 'titre', 'genre': 'texte', 'nom': {'fr': 'Titre', 'en': 'Title'},
          'valeur': titre or {'fr': 'Camille Martin', 'en': 'Camille Martin'}},
         {'cle': 'sous', 'genre': 'texte', 'nom': {'fr': 'Sous-titre', 'en': 'Subtitle'},
          'valeur': sous or {'fr': 'Photographe', 'en': 'Photographer'}}]
    l += list(plus)
    l += [couleur('accent', 'Accent', 'Accent', accent), couleur('accent2', 'Deuxième couleur', 'Second colour', accent2),
          couleur('plaque', 'Plaque', 'Plate', plaque), couleur('c_titre', 'Titre', 'Title', c_titre),
          couleur('c_sous', 'Sous-titre', 'Subtitle', c_sous)]
    return l


def textes(x=0, y=0, ts=54, ss=32, ecart=78, apres=None, ecart_apres=28, maj=False, inter=0, centre=None, graisse_sous='normal',
           maj_sous=False, inter_sous=0):
    t = {'id': 't_titre', 'type': 'texte', 'si': ['titre'], 'texte': '{titre}', 'x': x, 'y': y, 'taille': ts, 'graisse': 'titre',
         'couleur': '{c_titre}', 'sans_dessin': True}
    s = {'id': 't_sous', 'type': 'texte', 'si': ['sous'], 'texte': '{sous}', 'x': x + 2, 'y': y + ecart, 'taille': ss,
         'graisse': graisse_sous, 'couleur': '{c_sous}', 'sans_dessin': True}
    if apres:
        t['apres'] = s['apres'] = apres
        t['ecart'], s['ecart'] = ecart_apres, ecart_apres + 2
    if maj:
        t['majuscules'] = True
    if inter:
        t['interlettre'] = inter
    if maj_sous:
        s['majuscules'] = True
    if inter_sous:
        s['interlettre'] = inter_sous
    if centre:
        t['centre'] = centre
        s['centre'] = 't_titre' if centre != 't_titre' else None
    if centre == 'x':  # centrés l'un sous l'autre
        del t['centre']
        s['centre'] = 't_titre'
    return [t, s]


def copies(mode='glisse', cache=None, t0=14, d=8, sortie=(0, 18)):
    """Les deux textes : « glisse » (de la gauche), « monte » (du bas), « fondu », « zoom »."""
    o = []
    for i, de in enumerate(('t_titre', 't_sous')):
        a, b = t0 + i * d, t0 + i * d + 20
        s0, s1 = sortie[0] + (1 - i) * 4, sortie[1] + (1 - i) * 4
        c = {'type': 'copie', 'de': de, 'arrivee_texte': [a, a + 32], 'sortie_texte': [s0, s1 + 6],
             'opacite': anim([[a, 0], [a + 10, 1]], [[s0 + 6, 1], [s1, 0]])}
        if cache:
            c['cache'] = cache
        if mode == 'glisse':
            c['dxp'] = anim([[a, -0.3], [b, 0, 'doux']], [[s0, 0], [s1, -0.3, 'accel']])
        elif mode == 'monte':
            c['dyp'] = anim([[a, 0.9], [b, 0, 'doux']], [[s0, 0], [s1, 0.9, 'accel']])
        elif mode == 'zoom':
            c['pivot'] = [0.5, 0.5]
            c['ex'] = c['ey'] = anim([[a, 0.6], [b, 1, 'rebond']], [[s0, 1], [s1, 0.7, 'accel']])
        o.append(c)
    return o


def plaque(id='plaque', suit=('t_titre', 't_sous'), marge=(28, 14, 40, 14), couleur_='{plaque}', **k):
    p = {'id': id, 'type': 'rect', 'si': ['titre', 'sous'], 'suit': list(suit), 'marge': list(marge), 'couleur': couleur_}
    p.update(k)
    return p


BANDEAUX = []


def bandeau(cle, famille, fr, en, calques, ch=None, position=6, entree=56, sortie=44, duree=6):
    BANDEAUX.append((cle, famille, fr, en, calques, ch or champs(), position, entree, sortie, duree))


# ---------- plaques ----------
bandeau('plaque', 'plaques', 'Plaque simple', 'Simple plate',
        textes() + [plaque(rayon=4, pivot=[0, 0.5], ex=ouvre(2, 20, 22, 40)),
                    {'type': 'copie', 'de': 'plaque', 'couleur': '{accent}'}] + copies('glisse', 'plaque') +
        [{'id': 'bord', 'type': 'rect', 'si': ['titre', 'sous'], 'suit': ['plaque'], 'marge': [0, 0, -1, 0], 'l': 6, 'couleur': '{accent}'}])
# (le bord : un calque fixe de 6 de large au début de la plaque)
BANDEAUX[-1][4][-1] = {'id': 'bord', 'type': 'rect', 'si': ['titre', 'sous'], 'suit': ['t_titre', 't_sous'], 'marge': [28, 14, 0, 14],
                       'points': [[0, 0], [0.012, 0], [0.012, 1], [0, 1]], 'couleur': '{accent}', 'pivot': [0, 1], 'ey': ouvre(0, 12, 30, 44)}
del BANDEAUX[-1][4][3]

bandeau('deux-plaques', 'plaques', 'Deux plaques décalées', 'Two offset plates',
        textes(ecart=84) + [plaque('p1', ['t_titre'], (24, 8, 30, 8), '{accent}', pivot=[0, 0.5], ex=ouvre(2, 20, 24, 40)),
                            plaque('p2', ['t_sous'], (24, 6, 30, 6), '{plaque}', pivot=[0, 0.5], ex=ouvre(10, 28, 16, 34), dx=40)] +
        [dict(c, cache='p1') if c['de'] == 't_titre' else dict(c, cache='p2', dx=40) for c in copies('glisse', None, 16, 10)])

bandeau('biseau', 'plaques', 'Plaque biseautée', 'Bevelled plate',
        textes(x=40) + [plaque('ombre', marge=(40, 14, 56, 14), couleur_='{accent}', biais=0.28, dx=14, pivot=[0, 0.5], ex=ouvre(0, 18, 26, 44)),
                        plaque(marge=(40, 14, 52, 14), biais=0.28, pivot=[0, 0.5], ex=ouvre(6, 24, 20, 38))] + copies('glisse', 'plaque', 18))

bandeau('pilule', 'plaques', 'Plaque arrondie', 'Rounded plate',
        textes(apres='rond', ecart_apres=24) +
        [{'id': 'rond', 'type': 'ellipse', 'si': ['titre', 'sous'], 'x': 0, 'y': 22, 'l': 72, 'h': 72, 'couleur': '{accent}', 'sans_dessin': True},
         plaque(suit=['rond', 't_titre', 't_sous'], marge=(16, 12, 48, 12), rayon=200, pivot=[0, 0.5], ex=ouvre(6, 26, 22, 40)),
         {'type': 'copie', 'de': 'rond', 'pivot': [0.5, 0.5], 'ex': ouvre(0, 16, 30, 44, 'rebond'), 'ey': ouvre(0, 16, 30, 44, 'rebond')},
         {'id': 'point', 'type': 'ellipse', 'si': ['titre', 'sous'], 'x': 22, 'y': 44, 'l': 28, 'h': 28, 'couleur': '{c_titre}', 'pivot': [0.5, 0.5],
          'ex': ouvre(10, 22, 24, 36, 'rebond'), 'ey': ouvre(10, 22, 24, 36, 'rebond')}] + copies('glisse', 'plaque', 16))

bandeau('coin-coupe', 'plaques', 'Plaque à coin coupé', 'Cut-corner plate',
        textes() + [plaque(points=[[0, 0], [0.9, 0], [1, 0.42], [1, 1], [0, 1]], pivot=[0, 0.5], ex=ouvre(2, 22, 22, 40)),
                    plaque('coin', marge=(28, 14, 40, 14), couleur_='{accent}', points=[[0.92, 0], [0.97, 0], [1, 0.14], [1, 0.3]],
                           opacite=anim([[20, 0], [26, 1]], [[14, 1], [20, 0]]))] + copies('glisse', 'plaque', 14))

bandeau('ombre-portee', 'plaques', 'Plaque et son ombre de couleur', 'Plate with a coloured shadow',
        textes() + [plaque('ombre', couleur_='{accent}', rayon=6, dx=12, dy=12, pivot=[0, 0.5], ex=ouvre(8, 26, 14, 32)),
                    plaque(rayon=6, pivot=[0, 0.5], ex=ouvre(0, 20, 22, 40))] + copies('monte', 'plaque', 14),
        ch=champs(plaque='#f0f3f7fa', c_titre='#141820', c_sous='#4a5468'))

# ---------- lignes ----------
bandeau('ligne-tracee', 'lignes', 'Ligne qui se trace', 'Line drawing itself',
        textes(ecart=92) + [{'id': 'zh', 'type': 'rect', 'si': ['titre'], 'suit': ['t_titre'], 'marge': [6, 10, 6, 6], 'couleur': '#00000000'},
                            {'id': 'zb', 'type': 'rect', 'si': ['sous'], 'suit': ['t_sous'], 'marge': [6, 6, 6, 10], 'couleur': '#00000000'},
                            {'id': 'ligne', 'type': 'rect', 'si': ['titre', 'sous'], 'suit': ['t_titre', 't_sous'], 'marge': [6, 0, 24, 0],
                             'points': [[0, 0.555], [1, 0.555], [1, 0.585], [0, 0.585]], 'couleur': '{accent}', 'pivot': [0, 0.5], 'ex': ouvre(0, 20, 24, 42)}] +
        [dict(copies('monte', None, 14)[0], cache='zh'), dict(copies('monte', None, 18)[1], cache='zb', dyp=anim([[18, -0.9], [38, 0, 'doux']], [[0, 0], [18, -0.9, 'accel']]))])

bandeau('double-ligne', 'lignes', 'Double ligne', 'Double line',
        textes() + [{'id': 'haut', 'type': 'rect', 'si': ['titre', 'sous'], 'suit': ['t_titre', 't_sous'], 'marge': [16, 18, 30, 18],
                     'points': [[0, 0], [1, 0], [1, 0.03], [0, 0.03]], 'couleur': '{accent}', 'pivot': [0.5, 0.5], 'ex': ouvre(0, 20, 24, 42)},
                    {'id': 'bas', 'type': 'rect', 'si': ['titre', 'sous'], 'suit': ['t_titre', 't_sous'], 'marge': [16, 18, 30, 18],
                     'points': [[0, 0.97], [1, 0.97], [1, 1], [0, 1]], 'couleur': '{accent}', 'pivot': [0.5, 0.5], 'ex': ouvre(4, 24, 20, 38)}] +
        copies('fondu', None, 16))

bandeau('crochets', 'lignes', 'Crochets qui s\'ouvrent', 'Opening brackets',
        textes() + [{'id': 'g', 'type': 'rect', 'si': ['titre', 'sous'], 'suit': ['t_titre', 't_sous'], 'marge': [30, 16, 40, 16],
                     'points': [[0.06, 0], [0, 0], [0, 1], [0.06, 1]], 'ouvert': True, 'trait': 6, 'couleur': '{accent}',
                     'trace': ouvre(0, 18, 26, 42), 'dxp': anim([[0, 0.45], [26, 0, 'doux']], [[24, 0], [44, 0.45, 'accel']])},
                    {'id': 'd', 'type': 'rect', 'si': ['titre', 'sous'], 'suit': ['t_titre', 't_sous'], 'marge': [30, 16, 40, 16],
                     'points': [[0.94, 0], [1, 0], [1, 1], [0.94, 1]], 'ouvert': True, 'trait': 6, 'couleur': '{accent}',
                     'trace': ouvre(0, 18, 26, 42), 'dxp': anim([[0, -0.45], [26, 0, 'doux']], [[24, 0], [44, -0.45, 'accel']])}] +
        copies('zoom', None, 18))

bandeau('cadre', 'lignes', 'Cadre qui se dessine', 'Frame drawing itself',
        textes() + [plaque('fond', marge=(30, 16, 40, 16), couleur_='{plaque}', opacite=anim([[22, 0], [34, 1]], [[10, 1], [24, 0]])),
                    plaque('trait', marge=(30, 16, 40, 16), couleur_='{accent}', trait=4, trace=ouvre(0, 26, 20, 44))] + copies('fondu', None, 20),
        ch=champs(plaque='#99101420'))

bandeau('trait-vertical', 'lignes', 'Trait vertical', 'Vertical stroke',
        textes(apres='barre', ecart_apres=26) +
        [{'id': 'barre', 'type': 'rect', 'si': ['titre', 'sous'], 'x': 0, 'y': -6, 'l': 6, 'h': 134, 'couleur': '{accent}', 'pivot': [0.5, 0.5],
          'ey': ouvre(0, 14, 30, 44)},
         {'id': 'z', 'type': 'rect', 'si': ['titre', 'sous'], 'suit': ['t_titre', 't_sous'], 'marge': [8, 30, 400, 30], 'couleur': '#00000000'}] +
        [dict(c, dxp=anim([[c['arrivee_texte'][0], -1.05], [c['arrivee_texte'][0] + 22, 0, 'doux']], [[c['sortie_texte'][0], 0], [c['sortie_texte'][0] + 20, -1.05, 'accel']]))
         for c in copies('glisse', 'z', 12, 6)])

bandeau('surligne', 'lignes', 'Soulignement épais', 'Thick underline',
        textes(ecart=82) + [{'id': 'marque', 'type': 'rect', 'si': ['titre'], 'suit': ['t_titre'], 'marge': [10, -30, 14, -6], 'couleur': '{accent}',
                             'pivot': [0, 0.5], 'ex': ouvre(4, 22, 22, 40)}] + copies('monte', None, 12),
        ch=champs(accent='#c84f7cff'))

# ---------- formes ----------
bandeau('bandes', 'formes', 'Bandes obliques', 'Slanted stripes',
        textes(apres='bandes', ecart_apres=78) +
        [{'id': 'bandes', 'type': 'rect', 'si': ['titre', 'sous'], 'x': 0, 'y': -8, 'l': 22, 'h': 136, 'biais': 0.25, 'couleur': '{accent}',
          'copies': {'n': 3, 'dx': 26, 'retard': 3}, 'pivot': [0.5, 1], 'ey': ouvre(0, 14, 26, 38)},
         plaque(marge=(26, 14, 40, 14), biais=0.25, pivot=[0, 0.5], ex=ouvre(10, 28, 14, 32))] + copies('glisse', 'plaque', 18),
        ch=champs(accent='#ffb02e'))

bandeau('triangles', 'formes', 'Triangles', 'Triangles',
        textes(apres='tri', ecart_apres=48) +
        [{'id': 'tri', 'type': 'rect', 'si': ['titre', 'sous'], 'x': 0, 'y': 24, 'l': 40, 'h': 72, 'points': [[0, 0], [1, 0.5], [0, 1]],
          'couleur': '{accent}', 'copies': {'n': 3, 'dx': 22, 'retard': 4}, 'opacite': anim([[0, 0], [8, 1]], [[20, 1], [30, 0]]),
          'dx': anim([[0, -40], [16, 0, 'doux']], [[18, 0], [34, 40, 'accel']])}] + copies('glisse', None, 14))

bandeau('cercles', 'formes', 'Cercles qui s\'agrandissent', 'Growing circles',
        textes(apres='c', ecart_apres=40) +
        [{'id': 'c', 'type': 'ellipse', 'si': ['titre', 'sous'], 'x': 0, 'y': 4, 'l': 112, 'h': 112, 'trait': 4, 'couleur': '{accent}',
          'pivot': [0.5, 0.5], 'ex': ouvre(0, 20, 24, 40, 'rebond'), 'ey': ouvre(0, 20, 24, 40, 'rebond')},
         {'id': 'c2', 'type': 'ellipse', 'si': ['titre', 'sous'], 'x': 20, 'y': 24, 'l': 72, 'h': 72, 'trait': 3, 'couleur': '{accent2}',
          'pivot': [0.5, 0.5], 'ex': ouvre(6, 24, 20, 36, 'rebond'), 'ey': ouvre(6, 24, 20, 36, 'rebond')},
         {'id': 'c3', 'type': 'ellipse', 'si': ['titre', 'sous'], 'x': 42, 'y': 46, 'l': 28, 'h': 28, 'couleur': '{accent}',
          'pivot': [0.5, 0.5], 'ex': ouvre(12, 26, 16, 30, 'rebond'), 'ey': ouvre(12, 26, 16, 30, 'rebond')}] + copies('glisse', None, 16))


def hexagone():
    return [[0.5 + 0.5 * math.cos(math.radians(60 * i + 30)), 0.5 + 0.5 * math.sin(math.radians(60 * i + 30))] for i in range(6)]


bandeau('hexagones', 'formes', 'Hexagones', 'Hexagons',
        textes(apres='h1', ecart_apres=36) +
        [{'id': 'h1', 'type': 'rect', 'si': ['titre', 'sous'], 'x': 0, 'y': 4, 'l': 104, 'h': 116, 'points': hexagone(), 'couleur': '{accent}',
          'pivot': [0.5, 0.5], 'rotation': anim([[0, -90], [22, 0, 'doux']], [[18, 0], [36, 90, 'accel']]), 'ex': ouvre(0, 20, 20, 36), 'ey': ouvre(0, 20, 20, 36)},
         {'id': 'h2', 'type': 'rect', 'si': ['titre', 'sous'], 'x': 64, 'y': -20, 'l': 60, 'h': 68, 'points': hexagone(), 'trait': 4, 'couleur': '{accent2}',
          'pivot': [0.5, 0.5], 'ex': ouvre(10, 26, 14, 30, 'rebond'), 'ey': ouvre(10, 26, 14, 30, 'rebond')}] + copies('glisse', None, 16))


def vague(n=40):
    pts = [[i / n, 0.1 + 0.08 * math.sin(i / n * math.pi * 3)] for i in range(n + 1)]
    return pts + [[1, 1], [0, 1]]


bandeau('vague', 'formes', 'Vague', 'Wave',
        textes(y=10) + [plaque('v2', marge=(30, 40, 50, 14), couleur_='{accent}', points=[[p[0], p[1] - 0.06] for p in vague()[:-2]] + [[1, 1], [0, 1]],
                               pivot=[0, 1], ey=ouvre(0, 20, 24, 42)),
                        plaque(marge=(30, 30, 50, 14), points=vague(), pivot=[0, 1], ey=ouvre(6, 26, 18, 36))] + copies('monte', 'plaque', 16))


def pinceau(graine=3):
    r = random.Random(graine)
    haut = [[i / 24, 0.08 + r.uniform(-0.06, 0.06)] for i in range(25)]
    bas = [[1 - i / 24, 0.92 + r.uniform(-0.06, 0.06)] for i in range(25)]
    return [[-0.02, 0.5]] + haut + [[1.03, 0.45]] + bas


bandeau('pinceau', 'formes', 'Coup de pinceau', 'Brush stroke',
        textes() + [plaque(marge=(40, 20, 56, 20), couleur_='{accent}', points=pinceau(), pivot=[0, 0.5], ex=ouvre(0, 18, 22, 38, 'souple'))] +
        copies('fondu', None, 16),
        ch=champs(accent='#ff5a5f', c_sous='#ffffff'))

# ---------- dégradés et lumière ----------
bandeau('degrade', 'lumiere', 'Dégradé', 'Gradient',
        textes() + [plaque(rayon=4, couleur_='{accent}', couleur2='{accent2}', angle=0, pivot=[0, 0.5], ex=ouvre(0, 22, 22, 40))] + copies('glisse', 'plaque', 14))

bandeau('neon-plaque', 'lumiere', 'Cadre néon', 'Neon frame',
        textes() + [plaque('fond', marge=(32, 18, 44, 18), rayon=14, couleur_='{plaque}', opacite=anim([[10, 0], [26, 1]], [[14, 1], [30, 0]])),
                    plaque('tube', marge=(32, 18, 44, 18), rayon=14, couleur_='{accent}', trait=5, lumiere='{accent}', taille_lumiere=70,
                           trace=ouvre(0, 24, 22, 42), force=anim([[0, 0.6], [24, 1], [27, 0.3], [30, 1]], [[20, 1], [36, 0]]))] + copies('fondu', None, 20),
        ch=champs(accent='#ff3ca8', plaque='#b0100c18'))

bandeau('reflet', 'lumiere', 'Reflet qui traverse', 'Light sweep',
        textes() + [plaque(rayon=4, pivot=[0, 0.5], ex=ouvre(0, 20, 24, 42)),
                    plaque('bord', marge=(28, 14, 40, 14), couleur_='{accent}', points=[[0, 0.92], [1, 0.92], [1, 1], [0, 1]], pivot=[0, 0.5], ex=ouvre(6, 24, 20, 38)),
                    plaque('eclat', marge=(28, 14, 40, 14), couleur_='#66ffffff', biais=0.4, cache='plaque', points=[[0, 0], [0.12, 0], [0.08, 1], [-0.04, 1]],
                           dxp=anim([[24, -0.2], [48, 1.1, 'souple']], [[0, 1.2]]))] + copies('glisse', 'plaque', 14))

bandeau('halo', 'lumiere', 'Halo doux', 'Soft halo',
        textes() + [plaque('lum', marge=(10, 0, 10, 0), rayon=40, couleur_='#00000000', lumiere='{accent}', taille_lumiere=140,
                           force=anim([[4, 0], [30, 0.9, 'doux']], [[16, 0.9], [36, 0]]))] + copies('zoom', None, 14),
        ch=champs(accent='#c84f7cff'))

bandeau('duo', 'lumiere', 'Duo de couleurs', 'Two colours',
        textes(ecart=84) + [plaque('p1', ['t_titre'], (24, 8, 30, 8), '{accent}', pivot=[0, 0.5], ex=ouvre(0, 20, 22, 40)),
                            plaque('p2', ['t_sous'], (24, 6, 30, 6), '{accent2}', pivot=[1, 0.5], ex=ouvre(8, 28, 16, 34))] +
        [dict(c, cache='p1' if c['de'] == 't_titre' else 'p2') for c in copies('glisse', None, 16, 10)],
        ch=champs(accent='#ff3b5c', accent2='#2e1a47'))

bandeau('balayage', 'lumiere', 'Lumière qui balaie', 'Sweeping light',
        textes() + [plaque(rayon=6, pivot=[0, 0.5], ex=ouvre(0, 20, 24, 42)),
                    plaque('lum', marge=(28, 14, 40, 14), couleur_='#55ffffff', cache='plaque', points=[[0, -0.2], [0.03, -0.2], [0.03, 1.2], [0, 1.2]],
                           lumiere='{accent2}', taille_lumiere=110, dxp=anim([[18, -0.1], [52, 1.05, 'souple']], [[0, 1.2]]))] + copies('glisse', 'plaque', 14))

# ---------- styles ----------
bandeau('journal', 'styles', 'Journal télévisé', 'TV news',
        textes(y=56, ecart=80, x=24) +
        [{'id': 't_etiq', 'type': 'texte', 'si': ['etiquette'], 'texte': '{etiquette}', 'x': 24, 'y': 0, 'taille': 30, 'graisse': 'gras',
          'majuscules': True, 'interlettre': 8, 'couleur': '#ffffff', 'sans_dessin': True},
         plaque('blanc', ['t_titre'], (24, 6, 60, 6), '{plaque}', pivot=[0, 0.5], ex=ouvre(6, 22, 22, 38)),
         plaque('bas', ['t_sous'], (22, 6, 60, 8), '#e6141820', pivot=[0, 0.5], ex=ouvre(12, 28, 16, 32)),
         {'id': 'etiq', 'type': 'rect', 'si': ['etiquette'], 'suit': ['t_etiq'], 'marge': [24, 4, 24, 4], 'couleur': '{accent}', 'pivot': [0, 1], 'ey': ouvre(0, 12, 28, 42)},
         {'type': 'copie', 'de': 't_etiq', 'cache': 'etiq', 'dyp': anim([[6, 1], [16, 0, 'doux']], [[18, 0], [28, 1, 'accel']])}] +
        [dict(c, cache='blanc' if c['de'] == 't_titre' else 'bas') for c in copies('glisse', None, 14, 8)],
        ch=champs(accent='#e0242c', plaque='#f7f7f9', c_titre='#12151c', c_sous='#ffffff',
                  plus=[{'cle': 'etiquette', 'genre': 'texte', 'nom': {'fr': 'Étiquette', 'en': 'Label'}, 'valeur': {'fr': 'En direct', 'en': 'Live'}}]))

bandeau('urgent', 'styles', 'Info urgente', 'Breaking news',
        textes(apres='t_etiq', ecart_apres=40, y=10) +
        [{'id': 't_etiq', 'type': 'texte', 'si': ['etiquette'], 'texte': '{etiquette}', 'x': 0, 'y': 30, 'taille': 46, 'graisse': 'gras',
          'majuscules': True, 'couleur': '#ffffff', 'sans_dessin': True},
         plaque(marge=(20, 10, 40, 10), pivot=[0, 0.5], ex=ouvre(8, 22, 18, 34)),
         {'id': 'etiq', 'type': 'rect', 'si': ['etiquette'], 'suit': ['t_etiq'], 'marge': [24, 24, 24, 30], 'couleur': '{accent}', 'biais': 0.0,
          'pivot': [0, 0.5], 'ex': ouvre(0, 12, 26, 40)},
         {'type': 'copie', 'de': 't_etiq', 'cache': 'etiq', 'opacite': anim([[6, 0], [10, 1], [14, 0.2], [18, 1]], [[18, 1], [26, 0]])}] +
        copies('glisse', 'plaque', 16),
        ch=champs(accent='#e0242c', plaque='#ee12141c',
                  plus=[{'cle': 'etiquette', 'genre': 'texte', 'nom': {'fr': 'Étiquette', 'en': 'Label'}, 'valeur': {'fr': 'Urgent', 'en': 'Breaking'}}]))


def losange():
    return [[0.5, 0], [1, 0.5], [0.5, 1], [0, 0.5]]


bandeau('mariage', 'styles', 'Mariage', 'Wedding',
        textes(ts=64, ss=30, ecart=112, centre='x', inter_sous=10, maj_sous=True) +
        [{'id': 'ligne', 'type': 'rect', 'si': ['titre'], 'centre': 't_titre', 'y': 94, 'l': 380, 'h': 2, 'couleur': '{accent}', 'pivot': [0.5, 0.5],
          'ex': ouvre(8, 34, 20, 40)},
         {'id': 'los', 'type': 'rect', 'si': ['titre'], 'centre': 't_titre', 'y': 85, 'l': 20, 'h': 20, 'points': losange(), 'couleur': '{accent}',
          'pivot': [0.5, 0.5], 'rotation': anim([[0, -180], [24, 0, 'doux']], [[20, 0], [38, 180, 'accel']]), 'ex': ouvre(0, 20, 24, 40), 'ey': ouvre(0, 20, 24, 40)}] +
        copies('fondu', None, 14, 12),
        ch=champs(accent='#d9b46a', c_titre='#ffffff', c_sous='#f1e3c2', titre={'fr': 'Léa & Thomas', 'en': 'Lea & Thomas'},
                  sous={'fr': '14 juin 2026', 'en': 'June 14, 2026'}), position=7)

bandeau('enfants', 'styles', 'Enfants', 'Kids',
        textes(x=30) + [plaque(marge=(40, 18, 50, 18), rayon=60, couleur_='{plaque}', pivot=[0.1, 0.5], ex=ouvre(0, 18, 20, 36, 'rebond'), ey=ouvre(0, 18, 20, 36, 'rebond')),
                        {'id': 'b1', 'type': 'ellipse', 'si': ['titre'], 'x': -26, 'y': -40, 'l': 64, 'h': 64, 'couleur': '{accent}', 'pivot': [0.5, 0.5],
                         'ex': ouvre(10, 22, 14, 26, 'rebond'), 'ey': ouvre(10, 22, 14, 26, 'rebond')},
                        {'id': 'b2', 'type': 'ellipse', 'si': ['titre'], 'apres': 't_titre', 'ecart': 10, 'y': -36, 'l': 44, 'h': 44, 'couleur': '{accent2}', 'pivot': [0.5, 0.5],
                         'ex': ouvre(14, 26, 10, 22, 'rebond'), 'ey': ouvre(14, 26, 10, 22, 'rebond')}] +
        copies('zoom', None, 12),
        ch=champs(accent='#ff5a5f', accent2='#3ccfcf', plaque='#ffd23f', c_titre='#2a1a4a', c_sous='#4a3366', titre={'fr': 'Anniversaire de Jules', 'en': 'Jules\'s birthday'},
                  sous={'fr': '6 ans', 'en': '6 years old'}))

bandeau('jeux', 'styles', 'Jeux vidéo (pixels)', 'Video games (pixels)',
        textes(apres='pix', ecart_apres=40) +
        [{'id': 'pix', 'type': 'rect', 'si': ['titre', 'sous'], 'x': 0, 'y': 0, 'l': 22, 'h': 22, 'couleur': '{accent}',
          'copies': {'n': 5, 'dy': 26, 'retard': 2}, 'opacite': anim([[0, 0], [1, 1]], [[20, 1], [21, 0]])},
         {'id': 'pix2', 'type': 'rect', 'si': ['titre', 'sous'], 'x': 26, 'y': 52, 'l': 22, 'h': 22, 'couleur': '{accent2}',
          'copies': {'n': 3, 'dy': 26, 'retard': 2}, 'opacite': anim([[6, 0], [7, 1]], [[16, 1], [17, 0]])},
         plaque(marge=(14, 10, 30, 10), pivot=[0, 0.5], ex=anim([[8, 0], [10, 0.25], [12, 0.5], [14, 0.75], [16, 1]], [[22, 1], [24, 0.66], [26, 0.33], [28, 0]]))] +
        [dict(c, opacite=anim([[c['arrivee_texte'][0], 0], [c['arrivee_texte'][0] + 1, 1]], [[14, 1], [15, 0]])) for c in copies('aucun', None, 18, 6)],
        ch=champs(accent='#38e07b', accent2='#ffd23f', plaque='#e00a0e14'))

bandeau('cinema', 'styles', 'Cinéma', 'Cinema',
        textes(ts=48, ss=26, ecart=78, centre='x', maj=True, inter=40, maj_sous=True, inter_sous=20) +
        [{'id': 'trait', 'type': 'rect', 'si': ['titre'], 'centre': 't_titre', 'y': 68, 'l': 120, 'h': 2,
          'couleur': '{accent}', 'pivot': [0.5, 0.5], 'ex': ouvre(16, 40, 14, 30)}] + copies('fondu', None, 0, 18, (0, 24)),
        ch=champs(accent='#c9d2e6', c_sous='#c9d2e6', titre={'fr': 'Le dernier été', 'en': 'The last summer'}, sous={'fr': 'Un film de Camille Martin', 'en': 'A film by Camille Martin'}),
        position=7, entree=64)

bandeau('retro', 'styles', 'Rétro années 80', '1980s retro',
        textes(x=30) + [plaque(marge=(40, 16, 50, 16), couleur_='{accent}', couleur2='{accent2}', couleur3='#ff8a3c', angle=90, biais=-0.2,
                               pivot=[0, 0.5], ex=ouvre(0, 20, 22, 40)),
                        {'id': 'lignes', 'type': 'rect', 'si': ['titre', 'sous'], 'suit': ['t_titre', 't_sous'], 'marge': [40, -100, 50, 30],
                         'points': [[0, 0.9], [1, 0.9], [1, 0.93], [0, 0.93]], 'couleur': '{accent}', 'copies': {'n': 4, 'dy': 9, 'retard': 2},
                         'pivot': [0, 0.5], 'ex': ouvre(10, 26, 16, 32)}] + copies('glisse', 'plaque', 14),
        ch=champs(accent='#ff3ca8', accent2='#5b2bd6', c_sous='#ffe7f4'))


def dechire(graine=7):
    r = random.Random(graine)
    haut = [[i / 30, r.uniform(0, 0.07)] for i in range(31)]
    droite = [[1 - r.uniform(0, 0.02), i / 6] for i in range(1, 6)]
    bas = [[1 - i / 30, 1 - r.uniform(0, 0.07)] for i in range(31)]
    return haut + droite + bas


bandeau('papier', 'styles', 'Papier déchiré', 'Torn paper',
        textes() + [plaque('ombre', marge=(34, 18, 46, 18), couleur_='#55000000', points=dechire(), dx=6, dy=8, pivot=[0, 0.5], ex=ouvre(0, 18, 24, 40)),
                    plaque(marge=(34, 18, 46, 18), points=dechire(), pivot=[0, 0.5], ex=ouvre(0, 18, 24, 40), rotation=-1.5)] + copies('fondu', None, 14),
        ch=champs(plaque='#fbf7ee', c_titre='#1c1a17', c_sous='#5a5246', accent='#e0242c'))

bandeau('ruban', 'styles', 'Ruban', 'Ribbon',
        textes(x=40) + [plaque('bout_g', marge=(96, 2, 0, -26), couleur_='{accent2}', points=[[0, 0.3], [0.08, 0.3], [0.08, 1.15], [0, 1.15], [0.03, 0.72]],
                               dy=18, opacite=anim([[14, 0], [18, 1]], [[18, 1], [22, 0]])),
                        plaque(marge=(40, 12, 50, 12), couleur_='{accent}', pivot=[0.5, 0.5], ex=ouvre(0, 18, 22, 40, 'souple'))] + copies('zoom', 'plaque', 14),
        ch=champs(accent='#e0242c', accent2='#8a1018'))

bandeau('bulle', 'styles', 'Bulle de discussion', 'Speech bubble',
        textes() + [plaque(marge=(30, 16, 40, 30), couleur_='{plaque}', rayon=0,
                           points=[[0.04, 0], [0.96, 0], [1, 0.1], [1, 0.72], [0.96, 0.82], [0.16, 0.82], [0.06, 1], [0.08, 0.82], [0.04, 0.82], [0, 0.72], [0, 0.1]],
                           pivot=[0.1, 1], ex=ouvre(0, 18, 20, 36, 'rebond'), ey=ouvre(0, 18, 20, 36, 'rebond'))] + copies('fondu', None, 14),
        ch=champs(plaque='#ffffff', c_titre='#141820', c_sous='#4a5468', titre={'fr': 'Bonjour à tous !', 'en': 'Hello everyone!'}, sous={'fr': 'Camille', 'en': 'Camille'}))

bandeau('etiquette', 'styles', 'Étiquette', 'Tag',
        textes(x=60) + [plaque(marge=(80, 14, 40, 14), couleur_='{accent}', points=[[0, 0.5], [0.12, 0], [1, 0], [1, 1], [0.12, 1]],
                               pivot=[0, 0.5], rotation=anim([[0, -12], [24, 0, 'rebond']], [[20, 0], [36, 10, 'accel']]), ex=ouvre(0, 16, 20, 36)),
                        {'id': 'trou', 'type': 'ellipse', 'si': ['titre', 'sous'], 'x': 6, 'y': 52, 'l': 18, 'h': 18, 'couleur': '#ffffff',
                         'opacite': anim([[12, 0], [16, 1]], [[16, 1], [20, 0]])}] + copies('fondu', None, 14),
        ch=champs(accent='#ffb02e', c_titre='#1c1a17', c_sous='#3a2e12', titre={'fr': 'Promotion -30 %', 'en': 'Sale -30%'}, sous={'fr': 'Jusqu\'à dimanche', 'en': 'Until Sunday'}))


def coin(x, y):  # coin en L, ouvert, dans un carré (x, y : 0 ou 1)
    a, b = (0.08 if x == 0 else 0.92), (0.3 if y == 0 else 0.7)
    return [[a, y], [x, y], [x, b]]


bandeau('techno', 'styles', 'Écran techno', 'Tech screen',
        textes() +
        [plaque('fond', marge=(30, 18, 42, 18), couleur_='{plaque}', opacite=anim([[14, 0], [26, 1]], [[14, 1], [26, 0]]))] +
        [plaque(f'coin{i}', marge=(30, 18, 42, 18), couleur_='{accent}', points=coin(x, y), ouvert=True, trait=4, trace=ouvre(0, 14, 24, 38))
         for i, (x, y) in enumerate(((0, 0), (1, 0), (0, 1), (1, 1)))] +
        [plaque('scan', marge=(30, 18, 42, 18), couleur_='{accent}', cache='fond', points=[[0, 0], [1, 0], [1, 0.03], [0, 0.03]],
                lumiere='{accent}', taille_lumiere=40, dyp=anim([[16, 0], [44, 1, 'souple']], [[0, 1]]),
                opacite=anim([[14, 0], [20, 1]], [[8, 1], [18, 0]]))] +
        copies('decode', None, 16),
        ch=champs(accent='#3cf0ff', plaque='#a0081420', c_titre='#e8fbff', c_sous='#3cf0ff'))


def ecrire():
    os.makedirs(DOSSIER, exist_ok=True)
    noms = []
    for i, (cle, famille, fr, en, calques, ch, position, entree, sortie, duree) in enumerate(BANDEAUX):
        calques = [{k: v for k, v in c.items() if v is not None} for c in calques]
        # rien à la toute première image ni à la dernière : entrées décalées un peu, sortie assez longue
        fin = [0.0]

        def decaler(o):
            for k, v in list(o.items()):
                if isinstance(v, dict) and ('e' in v or 's' in v):
                    if 'e' in v:
                        v['e'] = [[x[0] + 3] + x[1:] for x in v['e']]
                    if 's' in v:
                        fin[0] = max(fin[0], max(x[0] for x in v['s']))
                elif k == 'arrivee_texte':
                    o[k] = [v[0] + 3, v[1] + 3]
                elif k == 'sortie_texte':
                    fin[0] = max(fin[0], v[1])
        for c in calques:
            avant = fin[0]
            fin[0] = 0
            decaler(c)
            cp = c.get('copies', {})
            fin[0] = max(avant, fin[0] + cp.get('retard', 0) * (cp.get('n', 1) - 1))
        entree += 3
        sortie = max(sortie, int(fin[0]) + 4)
        d = {'format': 1, 'ordre': 100 + i, 'famille': FAMILLES[famille], 'id': 'pixane.b-' + cle, 'nom': {'fr': fr, 'en': en},
             'position': position, 'duree': duree, 'entree': entree, 'sortie': sortie, 'champs': ch, 'calques': calques}
        nom = f'b-{cle}.json'
        with open(os.path.join(DOSSIER, nom), 'w', encoding='utf-8', newline='\n') as f:
            json.dump(d, f, ensure_ascii=False, indent=1)
            f.write('\n')
        noms.append(nom)
    print(len(noms), 'bandeaux')
    return noms


if __name__ == '__main__':
    noms = ecrire()
    qrc = os.path.join(DOSSIER, '..', 'modeles.qrc')
    s = open(qrc, encoding='utf-8').read()
    import re
    s = re.sub(r'\s*<file>modeles/b-[^<]*</file>', '', s)
    s = s.replace('</qresource>', ''.join(f'    <file>modeles/{n}</file>\n' for n in noms) + '    </qresource>', 1)
    open(qrc, 'w', encoding='utf-8', newline='\n').write(s)
