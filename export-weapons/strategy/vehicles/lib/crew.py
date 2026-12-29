# Where the crew holds and sits, for the vehicles made with vehlib.py: the key "crew_points" of each source/rig.json. The game's code
# puts players' hands and bodies there. vehlib.main adds it on every build; run by itself (plain Python, no Blender) this script
# writes it into the rig.json files that are already there:
#   python crew.py [truck supply apc buggy arty tank heli]
#
#   grips    a hand's place on a gun or a stick: bone; at (the vehicle's space, the pose at rest); local (the bone's own space: what
#            to turn with the bone); axis (the handle's direction, thumb end last); radius; length. modelled: false where the model
#            has no handle there, only the back of the gun (the hands then close on its rear corners)
#   guns     a gun somebody holds: name (its grips are <name>_left, <name>_right); yaw and pitch, the bones it turns with; pivot of each;
#            axis and sign: `sign` x the degrees DOWN about `axis` tilt the pitch bone; bore, a point on the barrel's line behind the
#            sight; muzzle. The seat's own bone is the yaw bone, so the whole man goes round with the gun; only the pitch moves his
#            upper body: he leans `lean` + `leanDown` x degrees down (from the hips, forward), his head looks along the barrel, his
#            hands stay on the grips (pitch bone). Hips, legs and feet stay with the yaw bone
#   wheels   a steering wheel: at its middle, normal (toward the driver), radius (the rim's middle); hands at 9 and 3 o'clock
#   seats    pose "sit", "stand" (the knees bent where the foot is less than about 36 under the hip) or "crouch"; hip (the pelvis), eye, foot (between the soles, on the floor); face in degrees
#            (0 = forward, 90 = to the left). hidden: true where the hull closes round the player (only a camera's place)
# x forward, y left, z up, in units; the gunship's own script writes the same key in the same form.
import json, os, sys

def grip(name, bone, at, axis=(0, 0, 1), radius=1.0, length=6.0, modelled=False):
    return {"name": name, "bone": bone, "at": at, "axis": axis, "radius": radius, "length": length, "modelled": modelled}

def pair(name, bone, x, y, z, **k):
    """The two spade grips of a gun that points forward: the gunner stands behind it, his left hand on the left (+y)."""
    return [grip(f"{name}_left", bone, (x, y[1], z), **k), grip(f"{name}_right", bone, (x, y[0], z), **k)]

def seat(name, pose, hip, eye, foot, face=0, bone="hull", hidden=False, **more):
    return {"name": name, "bone": bone, "pose": pose, "hip": hip, "eye": eye, "foot": foot, "face": face, "hidden": hidden, **more}

AIM = {"lean": 12, "leanDown": 0.1}      # a gunner's lean, level and per degree down
def gunner(name, gun, pose, hip, foot, face=0, bone="turret", **more):
    """A man at a gun: his eyes come from his lean, 10 ahead of his hips and 29 over them.
    What holds at every aim (worked out for a man of 72): the grips 17 ahead of his hips, the barrel's line 13 to 16 over them, and the
    gun tilting about a pin right under (or beside) its grips, so that they stay before his chest however it points."""
    d = {0: (1, 0), 90: (0, 1), -90: (0, -1)}[face]
    return seat(name, pose, hip, (hip[0] + 10 * d[0], hip[1] + 10 * d[1], hip[2] + 29), foot, face, bone, gun=gun, **{**AIM, **more})

def gun(name, yaw, pitch, pivot, bore, muzzle, axis="y", sign=1):
    return {"name": name, "yaw": yaw, "pitch": pitch, "axis": axis, "sign": sign, "pivot": pivot, "bore": bore, "muzzle": muzzle}

POINTS = {
    "st_truck": {
        "grips": pair("mg", "gun", 75.6, (-3.2, 3.2), 134.2, radius=0.9, modelled=True),
        "guns": [gun("mg", "turret", "gun", (74, 0, 134), 134.4, (120.5, 0, 134.4))],
        "wheels": [{"name": "driver", "bone": "hull", "at": (88, 26, 80), "normal": (-0.8, 0, 0.6), "radius": 8.5, "modelled": False}],
        "seats": [seat("driver", "sit", (70, 26, 64), (76, 26, 95), (94, 26, 46), hidden=True),
                  gunner("gunner", "mg", "stand", (58.5, 0, 120), (59, 0, 81)),
                  seat("passenger_1", "sit", (70, -26, 64), (76, -26, 95), (94, -26, 46), hidden=True),
                  seat("passenger_2", "sit", (20, -30, 54), (24, -30, 85), (45, -30, 50))]},
    "st_supply": {
        # the cab's windows are open: both men are seen from the chest up, the deck at the windows' foot (z 96) hides their legs
        "grips": [],
        "wheels": [{"name": "driver", "bone": "hull", "at": (167, 28, 103), "normal": (-0.62, 0, 0.78), "radius": 9.1, "modelled": True}],
        "seats": [seat("driver", "sit", (144, 28, 90), (150, 28, 121), (168, 28, 71)),
                  seat("passenger_1", "sit", (144, -28, 90), (150, -28, 121), (168, -28, 71))]},
    "st_apc": {
        "grips": pair("mg", "gun", 16.6, (-3.2, 3.2), 107.2, radius=0.9, modelled=True),
        "guns": [gun("mg", "turret", "gun", (18, 0, 107), 107.5, (70.5, 0, 107.5))],
        "wheels": [{"name": "driver", "bone": "hull", "at": (82, 30, 60), "normal": (-0.8, 0, 0.6), "radius": 8.0, "modelled": False}],
        "seats": [seat("driver", "sit", (62, 30, 44), (68, 30, 75), (86, 30, 28), hidden=True),
                  gunner("gunner", "mg", "stand", (-0.4, 0, 93), (0, 0, 54))]
                 + [seat(f"seat_{k + 1}", "sit", (x, y, 44), (x, y - (4 if y > 0 else -4), 75), (x, y - (22 if y > 0 else -22), 28), -90 if y > 0 else 90, hidden=True)
                    for k, (x, y) in enumerate(((-40, 30), (-75, 30), (-110, 30), (-40, -30), (-75, -30), (-110, -30)))]},
    "st_buggy": {
        "grips": pair("mg", "gun", -28.55, (-3.0, 3.0), 84.8, radius=0.75, length=6.0, modelled=True),
        "guns": [gun("mg", "turret", "gun", (-25, 0, 85), 85.4, (8, 0, 85.4))],
        "wheels": [{"name": "driver", "bone": "hull", "at": (25, 16, 47.5), "normal": (-0.741, 0, 0.671), "radius": 6.7, "modelled": True}],
        "seats": [seat("driver", "sit", (4, 16, 29), (9.5, 16, 59), (35, 16, 18.7), lean=-4),
                  gunner("gunner", "mg", "stand", (-44.2, 0, 69), (-43.8, 0, 30)),
                  seat("passenger", "sit", (4, -16, 29), (9.5, -16, 59), (35, -16, 18.7), lean=-4)]},
    "st_arty": {
        # no gun of his own: his palms rest on the front of his hatch's ring (its top is at z 130.1), the hands flat, pointing forward
        "grips": [grip("hatch_left", "turret", (-48.5, 30, 130.1), axis=(0, 1, 0), radius=0.6, length=4.0), grip("hatch_right", "turret", (-48.5, 20, 130.1), axis=(0, 1, 0), radius=0.6, length=4.0)],
        "wheels": [{"name": "driver", "bone": "hull", "at": (116, 24, 74), "normal": (-0.8, 0, 0.6), "radius": 8.0, "modelled": False}],
        "seats": [seat("driver", "sit", (96, 24, 62), (102, 24, 93), (120, 24, 44), hidden=True),
                  seat("gunner", "stand", (-61, 25, 121.6), (-54, 25, 150.5), (-60.5, 25, 83), bone="turret", rest="hatch", lean=4)]},
    "st_tank": {
        "grips": pair("commander_mg", "cmd_gun", -40.3, (21.8, 28.2), 113, radius=0.9, modelled=True),
        "guns": [gun("commander_mg", "cmd_ring", "cmd_gun", (-37.5, 25, 113), 113.4, (0, 25, 113.4))],
        "wheels": [],
        "seats": [seat("driver", "sit", (84, 22, 34), (90, 22, 62), (108, 22, 16), hidden=True),
                  gunner("commander", "commander_mg", "stand", (-57.3, 25, 99), (-57, 25, 60), bone="cmd_ring"),
                  seat("gunner", "sit", (-22, -24, 52), (-16, -24, 83), (2, -24, 36), bone="turret", hidden=True)]},
    "st_heli": {
        # each door gunner's seat hangs on his gun's column (door_*_yaw): seat, man and gun go round together
        "grips": [grip("door_l_left", "door_l_pitch", (16.8, 26.5, 57), radius=0.9, modelled=True), grip("door_l_right", "door_l_pitch", (23.2, 26.5, 57), radius=0.9, modelled=True),
                  grip("door_r_left", "door_r_pitch", (23.2, -26.5, 57), radius=0.9, modelled=True), grip("door_r_right", "door_r_pitch", (16.8, -26.5, 57), radius=0.9, modelled=True)]
                 + [grip(n, "hull", at, ax, modelled=True) for s, w in ((1, "pilot"), (-1, "copilot")) for n, at, ax in ((f"{w}_stick", (81.8, s * 14.5, 48.4), (-0.1, 0, 1)), (f"{w}_collective", (71, s * 14.5 + 10.5, 47.6), (0.53, 0, 0.85)))],
        "guns": [gun("door_l", "door_l_yaw", "door_l_pitch", (20, 26.5, 54), 57.4, (20, 68, 57.4), "x", -1), gun("door_r", "door_r_yaw", "door_r_pitch", (20, -26.5, 54), 57.4, (20, -68, 57.4), "x", 1)],
        "wheels": [],
        "seats": [seat("pilot", "sit", (68, 14.5, 43), (74, 14.5, 72), (89, 14.5, 25.5), hold="pilot", lean=-4, feet={"l": (0, 3, 0, -4), "r": (0, -5, 0, -4)}), seat("copilot", "sit", (68, -14.5, 43), (74, -14.5, 72), (89, -14.5, 25.5), hold="copilot", lean=-4, feet={"l": (0, 5, 0, 4), "r": (0, -3, 0, 4)}),
                  gunner("door_l", "door_l", "sit", (20, 10, 43), (20, 29.5, 26.7), 90, "door_l_yaw", splay=0.42, feet={"l": (0, 7, 0, 10), "r": (0, -7, 0, -10)}),
                  gunner("door_r", "door_r", "sit", (20, -10, 43), (20, -29.5, 26.7), -90, "door_r_yaw", splay=0.42, feet={"l": (0, 7, 0, 10), "r": (0, -7, 0, -10)}),
                  seat("passenger_l", "sit", (-26, 15, 43), (-20, 15, 72), (-3, 15, 25.5), lean=-4), seat("passenger_r", "sit", (-26, -15, 43), (-20, -15, 72), (-4, -15, 25.5), lean=6)]},
}

def add(rig, name):
    """Puts the vehicle's crew points into its rig, each with its place in its bone's own space (no bone is turned at rest)."""
    if name not in POINTS: return rig
    world = {b["name"]: b["at"] for b in rig["bones"]}
    loc = lambda bone, at: [round(a - w, 3) for a, w in zip(at, world[bone])]
    p = POINTS[name]
    rig["crew_points"] = {
        "grips": [dict(g, local=loc(g["bone"], g["at"])) for g in p["grips"]],
        "guns": p.get("guns", []),
        "wheels": [dict(w, local=loc(w["bone"], w["at"])) for w in p["wheels"]],
        "seats": [dict(s, local={k: loc(s["bone"], s[k]) for k in ("hip", "eye", "foot")}) for s in p["seats"]]}
    return rig

if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    for v in sys.argv[1:] or ("truck", "supply", "apc", "buggy", "arty", "tank", "heli"):
        path = os.path.join(here, "..", *(("heli", "new") if v == "heli" else (v,)), "source", "rig.json")
        with open(path, encoding="utf8") as fh: rig = json.load(fh)
        add(rig, rig["name"])
        with open(path, "w", encoding="utf8", newline="\n") as fh: json.dump(rig, fh, indent=1)
        print(f"{v}: {len(rig['crew_points']['grips'])} grips, {len(rig['crew_points']['wheels'])} wheels, {len(rig['crew_points']['seats'])} seats")
