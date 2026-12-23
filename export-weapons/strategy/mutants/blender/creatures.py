"""The three new mutants of Rustwater: their volumes, plates and bones. x forward, y left, z up; a player is 72 high."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mut import *


def hound():
    """Rust Hound: low and quick, hunts in packs, leaps"""
    c = Creature('hound'); B = c.bone
    B('root', None, (-4, 0, 38)); B('pelvis', 'root', (-14, 0, 38)); B('chest', 'root', (-2, 0, 40)); B('neck', 'chest', (22, 0, 42)); B('head', 'neck', (36, 0, 41)); B('jawL', 'head', (38, 3, 36))
    B('tail1', 'pelvis', (-29, 0, 36)); B('tail2', 'tail1', (-46, 0, 34)); B('tail3', 'tail2', (-62, 0, 28))
    B('armL', 'chest', (14, 8, 41)); B('foreL', 'armL', (7, 13, 25)); B('handL', 'foreL', (17, 14, 9)); B('thighL', 'pelvis', (-20, 6, 36)); B('shinL', 'thighL', (-9, 11, 23)); B('metaL', 'shinL', (-29, 12, 14)); B('footL', 'metaL', (-22, 12.5, 3))
    # trunk: a deep narrow keel, a pinched waist
    c.ell((9, 0, 36.5), (16, 6.6, 12.5), 'chest', 'raw', 5, (0, 8, 0)); c.cap((8, 0, 28), (19, 0, 30.5), 4, 3.4, 'chest', 'raw', 5); c.cap((-14, 0, 38), (0, 0, 39), 3.9, 5.2, 'root', 'raw', 4); c.ell((-20, 0, 37), (9, 5.6, 6.4), 'pelvis', 'hide', 5, (0, -10, 0))
    c.ell((14, 0, 43.5), (12, 7.4, 6), 'chest', 'hide', 4)
    c.path([(-24, 0, 41), (-10, 0, 42.5), (6, 0, 46.5), (18, 0, 47), (30, 0, 45)], [2.6, 2.2, 3, 3.2, 2.6], ['pelvis', 'root', 'chest', 'neck'], 'hide', 3)
    for i in range(5): # ribs
        x = -5.5 + i * 4.3; r = 7.6 + (i > 0) * .5 + (i > 1) * .3
        for f in (1, -1): c.path([(x + 1, 2.4 * f, 46.2), (x - 1, r * f, 41), (x - .5, (r - .1) * f, 34.5 - i * .4), (x + 3, (r - 3.4) * f, 29 - i * .9)], [1.1, 1.35, 1.25, .9], 'chest', 'bone', .8)
    # neck and head: a long skull without eyes, the lower jaw split in two
    c.path([(20, 0, 42), (29, 0, 42.5), (37, 0, 41.5)], [6.2, 4.6, 4.2], 'neck', 'hide', 4, (0, 1, 0, .85)); c.cap((22, 2.4, 37), (35, 2, 37.5), 2, 1.5, 'neck', 'raw', 2); c.cap((22, -2.4, 37), (35, -2, 37.5), 2, 1.5, 'neck', 'raw', 2)
    c.ell((42, 0, 41.5), (9, 5.4, 4.8), 'head', 'chitin', 3, (0, 10, 0)); c.cap((46, 0, 40.5), (59, 0, 37), 3.6, 2.1, 'head', 'chitin', 3, (0, 1, 0, 1.15)); c.cap((40, 0, 36.6), (54, 0, 35.8), 2.6, 1.6, 'head', 'raw', 1.5)
    c.cap((38, 3.4, 37), (43, 5.6, 34), 2.4, 1.9, 'jawL', 'raw', 1.5); c.cap((43, 5.6, 34), (57, 3.4, 30.5), 1.9, 1.1, 'jawL', 'chitin', 1.5)
    for i in range(3): c.ell((41 + i * 4, 4.9 - i * .7, 42.2 - i * .9), (1.15 - i * .12,) * 3, 'head', 'glow', .5); c.ell((41 + i * 4, -4.9 + i * .7, 42.2 - i * .9), (1.15 - i * .12,) * 3, 'head', 'glow', .5)
    # fore legs, long; hind legs folded for the jump
    c.cap((9, 5.5, 47), (15, 9, 37), 3.4, 4.8, 'armL', 'hide', 4); c.path([(15, 9.4, 38), (8, 13, 25)], [5.2, 3.1], 'armL', 'hide', 3); c.path([(7.4, 13.2, 25), (11, 13.8, 18), (17, 14, 9)], [2.9, 3.0, 1.9], 'foreL', 'raw', 2); c.cap((17, 14, 8.6), (21.5, 14, 3), 2.1, 2.3, 'handL', 'chitin', 2)
    c.ell((-17, 7.6, 31), (7.4, 4.6, 9), 'thighL', 'hide', 4, (0, -38, 0)); c.cap((-14, 9.6, 27), (-9, 11, 23), 4, 2.8, 'thighL', 'hide', 3); c.path([(-9, 11, 23), (-18, 11.8, 19.5), (-29, 12, 14)], [2.6, 3.1, 1.6], 'shinL', 'raw', 2); c.cap((-29, 12, 14), (-23, 12.4, 4.2), 1.7, 1.9, 'metaL', 'chitin', 1.6); c.cap((-23, 12.4, 3), (-17, 12.8, 2.2), 2.1, 1.6, 'footL', 'chitin', 1.6)
    c.path([(-27, 0, 37), (-37, 0, 36.5), (-46, 0, 34), (-62, 0, 28)], [4.2, 3.1, 2.3, 1.4], ['tail1', 'tail1', 'tail2'], 'hide', 3)
    # claws, teeth, barb
    for f, x in ((-1, 1), (0, 2.6), (1, 1)): c.horn([(18.5 + x, 14 + f * 1.1, 4.2), (25 + x, 14 + f * 3, 4.4), (29 + x, 14 + f * 3.6, .2)], [1.4, 1.1, .1], 'handL', 'claw', 4); c.horn([(-20 + x, 12.7 + f * .8, 2.7), (-14.5 + x, 12.7 + f * 2.5, 3), (-12 + x, 12.7 + f * 3, .2)], [1.15, .9, .1], 'footL', 'claw', 4)
    for x, z, h in ((58, 35.6, 4.2), (53.5, 36.2, 3.2), (49.5, 36.6, 2.4)): c.horn([(x, 1.9, z), (x + .6, 2.4, z - h)], [.75, .08], 'head', 'bone', 3)
    c.horn([(55.5, 3.6, 31), (58.5, 2.6, 32.2), (59, 1.4, 35.5)], [1, .8, .08], 'jawL', 'bone', 4); c.horn([(50, 4.6, 33), (51, 4.0, 36.4)], [.8, .08], 'jawL', 'bone', 3)
    c.horn([(-60, 0, 28.8), (-68, 0, 30), (-78, 0, 38)], [1.6, 1.7, .1], 'tail3', 'claw', 5, ((0, 1, 0), .5))
    # the back: overlapping plates, and quills that stand up from the shoulders
    for i, (x, z, w) in enumerate(((27, 47.6, 4.6), (17, 50.4, 6.2), (6, 50, 6.4), (-5, 46, 5.4), (-15, 45, 5.8))): c.plate((x + 5, 0, z - 1.6 + (i < 1) * .8), (x - 8, 0, z + .8), (w * .72, w, w * .62), (.12, 0, 1), ['neck', 'chest', 'chest', 'root', 'pelvis'][i], 'chitin', .55, .06, 1.2, 2, 4, point=.25)
    for x, y, z, h, a, b_ in ((16, 3.6, 50, 14, .75, 'chest'), (9, 2.6, 51, 22, .9, 'chest'), (3, 4.0, 49.5, 13, 1.25, 'chest'), (-4, 2.2, 47, 16, 1.05, 'root'), (23, 2.4, 49, 9, .7, 'neck'), (-13, 2.6, 45, 8, 1.3, 'pelvis')): c.horn([(x, y, z - 2), (x - h * .35 * a, y * 1.7, z + h * .5), (x - h * a, y * 2.5, z + h * .82)], [1.9, 1.35, .08], b_, 'claw', 4)
    c.plate((12.5, 13.2, 41), (7, 16.6, 27), (3.6, 4.2, 2.2), (.25, 1, .25), 'armL', 'chitin', .4, .05, 1.1, 2, 2)
    # what it ran through: a bent rod of rebar in its flank
    c.horn([(-12, 5, 36), (-20, 11, 44), (-27, 12, 57), (-24, 11, 63)], [.75, .75, .75, .7], 'root', 'iron', 4, solo=True)
    return c


def breaker():
    """Gatecrusher: big, slow, armoured, breaks buildings with its head plate and its fists"""
    c = Creature('breaker'); B = c.bone
    B('root', None, (-16, 0, 48)); B('pelvis', 'root', (-24, 0, 44)); B('chest', 'root', (-8, 0, 56)); B('neck', 'chest', (26, 0, 66)); B('head', 'neck', (38, 0, 60)); B('jaw', 'head', (38, 0, 50))
    B('armL', 'chest', (12, 25, 70)); B('foreL', 'armL', (12, 42, 42)); B('handL', 'foreL', (24, 40, 18)); B('thighL', 'pelvis', (-26, 12, 40)); B('shinL', 'thighL', (-12, 19, 24)); B('footL', 'shinL', (-25, 20, 8))
    c.ell((6, 0, 62), (31, 27, 24), 'chest', 'hide', 8, (0, -14, 0)); c.ell((4, 0, 79), (25, 21, 14), 'chest', 'hide', 8, (0, -8, 0)); c.ell((8, 0, 47), (22, 18, 11), 'chest', 'raw', 7, (0, -20, 0)); c.ell((-21, 0, 46), (18, 17, 15), 'pelvis', 'hide', 8)
    for y in (8, -8): c.ell((21, y, 56), (9, 9, 11), 'chest', 'raw', 3)
    c.ell((-8, 0, 40), (17, 13, 8), 'root', 'raw', 6)
    c.cap((22, 0, 68), (38, 0, 60), 14, 10.5, 'neck', 'hide', 6); c.ell((42, 0, 57), (11, 10, 10), 'head', 'hide', 4); c.ell((44, 0, 47), (12, 10.5, 4.6), 'jaw', 'hide', 3, (0, 8, 0)); c.ell((49, 0, 50.5), (8, 7.4, 3), 'head', 'dark', 1.5)
    c.horn([(50.4, 5.2, 60.2), (53.2, 7.6, 63.4), (51.6, 11, 65.4)], [1.1, 2.0, .1], 'head', 'glow', 4) # two slits burn in the plate
    # arms like pillars, thicker towards the fist
    c.ell((12, 28, 68), (14.5, 12.5, 14.5), 'armL', 'hide', 6); c.path([(12, 31, 66), (12, 42, 44)], [11.5, 8.5], 'armL', 'hide', 5); c.path([(12, 42, 42), (17, 42.5, 32), (24, 40, 18)], [9, 12.2, 9], 'foreL', 'flesh', 4); c.ell((23, 39.5, 14), (10.5, 11.5, 10), 'handL', 'chitin', 3)
    for i, y in enumerate((31.5, 40, 48)): c.horn([(25 - i, y, 19), (35.5 - i, y, 16), (36 - i, y, 6), (27 - i, y, 1.5)], [4.6, 5.2, 4.8, 3.4], 'handL', 'claw', 5) # three fingers, each a hammer
    c.path([(-25, 13, 42), (-12, 19, 25)], [11.5, 7.6], 'thighL', 'hide', 5); c.path([(-12, 19, 24), (-25, 20, 9)], [6.8, 5.4], 'shinL', 'flesh', 3); c.ell((-20, 20.5, 4.6), (9.5, 7.2, 4.8), 'footL', 'chitin', 2.5)
    for y in (16, 20.5, 25): c.cap((-13, y, 3.4), (-9.5, y * 1.01, 2.6), 2.7, 2.2, 'footL', 'claw', 1)
    # the ram: a broad plate of grown iron over the brow, with two stubs of horn
    c.plate((34, 0, 78), (57, 0, 50), (15, 19.5, 17, 9), (.78, 0, .62), 'head', 'iron', .22, .13, 3.2, 4, 6, rough=1.2); c.horn([(43, 15, 72), (50, 21, 76), (60, 23, 73)], [4.4, 3.2, .1], 'head', 'bone', 6); c.horn([(52, 9.5, 58), (58, 12.5, 57), (64, 13, 62)], [2.6, 1.9, .1], 'head', 'bone', 5)
    c.horn([(48, 6, 48), (55, 8.4, 47.5), (57, 9.4, 55)], [2.3, 1.8, .1], 'jaw', 'bone', 5)
    for y in (3.2,): c.horn([(53, y, 47.5), (54.5, y, 51.5)], [1.3, .1], 'jaw', 'bone', 4)
    # the carapace: three rows, the side plates under the middle ones
    for i, (x0, z0, x1, z1, w) in enumerate(((31, 84, 6, 99, (12, 16, 14)), (12, 97.5, -18, 92.5, (15, 18.5, 16)), (-10, 93, -38, 71, (16, 17, 11)), (-31, 76, -47, 48, (12, 11, 5)))): c.plate((x0, 0, z0), (x1, 0, z1), w, ((.35, 0, 1), (0, 0, 1), (-.5, 0, 1), (-1, 0, .5))[i], ('chest', 'chest', 'root', 'pelvis')[i], 'chitin', .42, .09, 3, 2, 4, point=.12)
    for x0, z0, x1, z1, y, w, b_ in ((22, 82, -14, 83, 18.5, (8, 11, 9), 'chest'), (-8, 81, -38, 58, 17, (9.5, 9.5, 5), 'root')): c.plate((x0, y, z0), (x1, y * 1.02, z1), w, (.0 - (x1 < -30) * .6, .85, .62), b_, 'chitin', .3, .08, 2.6, 2, 3, point=.15)
    # shoulders and forearms
    c.plate((25, 31, 83), (-6, 37, 79), (12, 17, 12), (.1, .75, .66), 'armL', 'chitin', .42, .12, 3, 2, 4, point=.15); c.plate((9, 53, 47), (29, 52, 22), (6.5, 10.5, 7.5), (.1, 1, .12), 'foreL', 'iron', .35, .1, 2.6, 2, 3)
    for x, y, z, h in ((8, 38, 86, 11), (-2, 38, 82, 9), (16, 36, 86, 8)): c.horn([(x, y - 3, z - 3), (x - 1, y + h * .3, z + h * .45), (x - 5, y + h * .5, z + h)], [2.6, 1.9, .1], 'armL', 'bone', 5)
    c.horn([(-11, 17.5, 28), (-5, 20, 29.5), (-2, 20.5, 34)], [4, 2.4, .1], 'thighL', 'bone', 5)
    # growths between the plates, and scrap that grew in
    for x, y, z, r in ((-6, 13.5, 92.5, 3.0), (-13.5, 14, 89.5, 2.2)): c.horn([(x, y, z - 2), (x - .5, y + .8, z + r * .9), (x - 1, y + 1.2, z + r * 1.9)], [r, r * 1.05, .1], 'chest', 'glow', 5)
    c.horn([(-14, 7, 86), (-24, 13, 106), (-27, 15, 114)], [2.4, 2.4, 2.3], 'chest', 'iron', 4, ((1, 0, 0), .35), solo=True); c.horn([(-4, 11, 88), (-10, 19, 102), (-7, 22, 111)], [.9, .9, .85], 'chest', 'iron', 4, solo=True)
    return c


def reaper():
    """Sand Reaper: lies buried under its flat back plates, bursts out, stands up and cuts with two scythes"""
    c = Creature('reaper'); B = c.bone
    B('root', None, (-10, 0, 12)); B('tail1', 'root', (-30, 0, 9)); B('tail2', 'tail1', (-52, 0, 7)); B('tail3', 'tail2', (-72, 0, 5)); B('waist', 'root', (0, 0, 16)); B('chest', 'waist', (9, 0, 38)); B('neck', 'chest', (6, 0, 72)); B('head', 'neck', (13, 0, 87))
    B('petal1L', 'head', (22, 3, 93)); B('petal2L', 'head', (22, 3, 85)); B('armL', 'chest', (6, 11, 68)); B('foreL', 'armL', (12, 29, 84)); B('bladeL', 'foreL', (37, 27, 72)); B('digL', 'chest', (13, 7, 50)); B('spadeL', 'digL', (26, 14, 42))
    LEG = ((-12, 14, 'root'), (-23, 15.5, 'root'), (-34, 15.5, 'tail1'), (-45, 13.5, 'tail1'), (-56, 11, 'tail2'))
    for i, (x, y, p) in enumerate(LEG): B(f'leg{i + 1}L', p, (x, y - 3, 8))
    # the low half: broad and flat, like a flounder
    fl = lambda f: (0, 0, 1, f)
    c.cap((-8, 0, 11), (-34, 0, 9), 15, 16, 'root', 'hide', 8, fl(.5)); c.cap((-34, 0, 8.5), (-56, 0, 7), 15.5, 11, 'tail1', 'hide', 6, fl(.45)); c.cap((-56, 0, 6.6), (-76, 0, 5), 10, 5.5, 'tail2', 'hide', 5, fl(.5)); c.cap((-76, 0, 5), (-98, 0, 4), 4.6, 1.8, 'tail3', 'hide', 4)
    # the upright trunk
    c.path([(-6, 0, 11), (7, 0, 22), (10, 0, 38)], [11, 10, 8.4], 'waist', 'hide', 8, (0, 1, 0, 1.1)); c.path([(10, 0, 38), (8, 0, 54), (4, 0, 70)], [8.4, 9.8, 10.8], 'chest', 'hide', 7, (0, 1, 0, 1.22)); c.path([(3, 0, 70), (6, 0, 82), (14, 0, 89)], [8.6, 6, 5.8], 'neck', 'flesh', 5); c.ell((17, 0, 90), (8.5, 6.4, 6.6), 'head', 'hide', 4)
    for i in range(6): # belly rings
        t = i / 5; z = 31 + 38 * t; x = 15.4 - 2.8 * t * t; c.cap((x, -5 - 2 * t, z), (x, 5 + 2 * t, z), 3.8, 3.8, 'waist' if z < 38 else 'chest', 'raw', .9)
    # the mouth: four petals about a red throat
    c.cap((20, 0, 89.5), (27, 0, 89), 5.2, 5.6, 'head', 'raw', 2); c.cap((22, 0, 89), (34, 0, 88.6), 3.0, 4.4, 'head', 'dark', 1, op=-1)
    c.path([(23, 3.4, 93), (32, 6.4, 98), (42, 7.4, 98.5)], [2.8, 2.5, 1.1], 'petal1L', 'raw', 1.6, (.2, -.6, .75, 1.35)); c.path([(23, 3.4, 85.5), (31, 6.2, 80), (40, 6.8, 77.5)], [2.8, 2.5, 1.1], 'petal2L', 'raw', 1.6, (.2, .6, .75, 1.35))
    for b_, pts in (('petal1L', ((29, 3.8, 95), (34, 4.6, 96.4), (39, 5.4, 97))), ('petal2L', ((28.5, 3.6, 83.2), (33, 4.4, 81), (38, 5, 79.4)))):
        for x, y, z in pts: s_ = -1 if b_ == 'petal1L' else 1; c.horn([(x, y, z), (x + 1.4, y - 2.8, z + s_ * 3)], [.85, .08], b_, 'bone', 3)
    c.horn([(41, 7.2, 98.6), (47, 6.4, 97.4), (50, 4.6, 94)], [1.2, .9, .08], 'petal1L', 'claw', 4); c.horn([(39.4, 6.8, 77.6), (45, 6, 79.4), (47.6, 4.4, 83)], [1.2, .9, .08], 'petal2L', 'claw', 4)
    for y in (5.6, -5.6): c.ell((18.5, y, 92.5), (1.5, 1, 1.5), 'head', 'glow', .5); c.ell((14.5, y * 1.02, 92), (1.1, .8, 1.1), 'head', 'glow', .5)
    # scythe arms
    c.ell((5, 13, 68), (7, 6.5, 8), 'armL', 'hide', 5); c.path([(6, 15, 69), (12, 29, 84)], [5.6, 3.6], 'armL', 'hide', 3); c.path([(12, 29, 84), (24, 28.6, 80), (37, 27, 72)], [3.6, 4.2, 3], 'foreL', 'hide', 2.4)
    c.horn([(33, 27.3, 76), (45, 26.6, 71), (54, 25, 56), (57, 23, 38), (52, 21, 18)], [3.3, 5.4, 5, 3.4, .1], 'bladeL', 'claw', 6, ((0, 1, .1), .3)); c.horn([(12, 29, 84), (6, 33, 92), (0, 34, 101)], [2.6, 1.8, .1], 'foreL', 'bone', 5)
    # digging hands
    c.path([(12, 7, 51), (26, 14, 43)], [3.6, 2.5], 'digL', 'hide', 3); c.plate((25, 14, 45), (39, 15, 31), (2.6, 5.6, 6.4, 4), (.72, .1, .7), 'spadeL', 'claw', -.35, -.05, 1.5, 3, 2)
    # small legs along the flat half
    for i, (x, y, b_) in enumerate(LEG):
        c.horn([(x, y - 3, 8), (x + 1.5, y + 7, 13 - i * .6), (x + 5, y + 14 - i, 0)], [2.1, 1.7, .1], f'leg{i + 1}L', 'claw', 4)
    # the back plates that lie level with the sand: broad, sand-coloured, edges like stones
    for i, (x0, x1, z0, z1, w) in enumerate(((2, -20, 24, 17.5, (12, 17, 16)), (-14, -36, 18.6, 16, (15, 18.5, 17)), (-31, -52, 17, 13.4, (16, 17, 13)), (-47, -67, 14.2, 10.4, (12.5, 12.5, 9)), (-62, -84, 11, 7.4, (8.5, 8, 4)))): c.plate((x0, 0, z0), (x1, 0, z1), w, (0, 0, 1), ('root', 'root', 'tail1', 'tail2', 'tail3')[i], 'sand', .34, .05, 2.4, 2, 4, point=.12, rough=1.4)
    # the hood: plates that spread behind the head, and those down its back
    c.plate((-9, 0, 60), (-3, 0, 104), (11, 15, 11, 3), (-1, 0, .1), 'neck', 'sand', .10, .10, 2.2, 3, 4, rough=1.3); c.plate((-5, 9, 62), (0, 24, 99), (5, 10, 9, 2), (-1, .22, .1), 'neck', 'sand', -.12, .06, 1.8, 3, 2, rough=1.3)
    c.plate((-1.5, 0, 34), (-9, 0, 64), (9, 13, 12), (-1, 0, .1), 'chest', 'sand', .4, .08, 2.2, 2, 4, rough=1.3); c.plate((-13, 0, 15), (-1.5, 0, 39), (11, 11, 8), (-1, 0, .2), 'waist', 'sand', .4, .10, 2.2, 2, 4, rough=1.3)
    c.horn([(-96, 0, 4), (-104, 0, 6), (-114, 0, 14)], [1.9, 1.6, .1], 'tail3', 'claw', 5)
    return c


KINDS = {'hound': (hound, 760), 'breaker': (breaker, 560), 'reaper': (reaper, 640)}
if __name__ == '__main__':
    for n in sys.argv[sys.argv.index('--') + 1].split(','):
        bpy.ops.wm.read_factory_settings(use_empty=True); f, t = KINDS[n]; build(f(), t, vox=float(os.environ.get('VOX', '.8')), samples=int(os.environ.get('SPP', '24')))
