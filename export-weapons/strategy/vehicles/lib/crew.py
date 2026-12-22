# Where the crew holds and sits, for the vehicles made with vehlib.py: the key "crew_points" of each source/rig.json. The game's code
# puts players' hands and bodies there. vehlib.main adds it on every build; run by itself (plain Python, no Blender) this script
# writes it into the rig.json files that are already there:
#   python crew.py [truck apc buggy arty tank heli]
#
#   grips    a hand's place on a gun or a stick: bone; at (the vehicle's space, the pose at rest); local (the bone's own space: what
#            to turn with the bone); axis (the handle's direction, thumb end last); radius; length. modelled: false where the model
#            has no handle there, only the back of the gun (the hands then close on its rear corners)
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

def seat(name, pose, hip, eye, foot, face=0, bone="hull", hidden=False):
    return {"name": name, "bone": bone, "pose": pose, "hip": hip, "eye": eye, "foot": foot, "face": face, "hidden": hidden}

POINTS = {
    "st_truck": {
        "grips": pair("mg", "gun", 73.6, (-3.2, 3.2), 134.2, radius=0.9, modelled=True),
        "wheels": [{"name": "driver", "bone": "hull", "at": (88, 26, 80), "normal": (-0.8, 0, 0.6), "radius": 8.5, "modelled": False}],
        "seats": [seat("driver", "sit", (70, 26, 64), (76, 26, 95), (94, 26, 46), hidden=True),
                  seat("gunner", "stand", (61, 0, 117), (64, 0, 146), (61, 0, 81), bone="turret"),
                  seat("passenger_1", "sit", (70, -26, 64), (76, -26, 95), (94, -26, 46), hidden=True),
                  seat("passenger_2", "sit", (20, -30, 54), (24, -30, 85), (45, -30, 50))]},
    "st_apc": {
        "grips": pair("mg", "gun", 16.6, (-3.2, 3.2), 104.2, radius=0.9, modelled=True),
        "wheels": [{"name": "driver", "bone": "hull", "at": (82, 30, 60), "normal": (-0.8, 0, 0.6), "radius": 8.0, "modelled": False}],
        "seats": [seat("driver", "sit", (62, 30, 44), (68, 30, 75), (86, 30, 28), hidden=True),
                  seat("gunner", "stand", (3, 0, 87), (6, 0, 116), (3, 0, 51), bone="turret")]
                 + [seat(f"seat_{k + 1}", "sit", (x, y, 44), (x, y - (4 if y > 0 else -4), 75), (x, y - (22 if y > 0 else -22), 28), -90 if y > 0 else 90, hidden=True)
                    for k, (x, y) in enumerate(((-40, 30), (-75, 30), (-110, 30), (-40, -30), (-75, -30), (-110, -30)))]},
    "st_buggy": {
        "grips": pair("mg", "gun", -36.8, (-2.4, 2.4), 84.35, radius=0.75, length=5.7, modelled=True),
        "wheels": [{"name": "driver", "bone": "hull", "at": (25, 16, 47.5), "normal": (-0.741, 0, 0.671), "radius": 6.7, "modelled": True}],
        "seats": [seat("driver", "sit", (1, 16, 28), (5, 16, 60.4), (33, 16, 18.7)),
                  seat("gunner", "stand", (-44.5, 0, 63), (-35, 0, 94), (-43, 0, 30), bone="turret")]},
    "st_arty": {
        # no gun of his own: his hands rest on the front of his hatch's ring
        "grips": [grip("hatch_left", "turret", (-47.4, 30, 131.8), radius=0.6, length=4.0), grip("hatch_right", "turret", (-47.4, 20, 131.8), radius=0.6, length=4.0)],
        "wheels": [{"name": "driver", "bone": "hull", "at": (116, 24, 74), "normal": (-0.8, 0, 0.6), "radius": 8.0, "modelled": False}],
        "seats": [seat("driver", "sit", (96, 24, 62), (102, 24, 93), (120, 24, 44), hidden=True),
                  seat("gunner", "stand", (-61, 25, 114), (-58, 25, 143), (-61, 25, 83), bone="turret")]},
    "st_tank": {
        "grips": pair("commander_mg", "turret", -42.5, (21.8, 28.2), 110, radius=0.9, modelled=True),
        "wheels": [],
        "seats": [seat("driver", "sit", (84, 22, 34), (90, 22, 62), (108, 22, 16), hidden=True),
                  seat("commander", "stand", (-57, 25, 93), (-54, 25, 122), (-58, 25, 69), bone="turret"),
                  seat("gunner", "sit", (-22, -24, 52), (-16, -24, 83), (2, -24, 36), bone="turret", hidden=True)]},
    "st_heli": {
        # each door gun is a part of the hull (it does not turn) and points straight out; the gunner crouches behind it, facing out
        "grips": [grip("door_l_left", "hull", (16.8, 20.6, 72), radius=0.9, modelled=True), grip("door_l_right", "hull", (23.2, 20.6, 72), radius=0.9, modelled=True),
                  grip("door_r_left", "hull", (23.2, -20.6, 72), radius=0.9, modelled=True), grip("door_r_right", "hull", (16.8, -20.6, 72), radius=0.9, modelled=True),
                  grip("pilot_stick", "hull", (98, 17, 56), (-0.1, 0, 1)), grip("copilot_stick", "hull", (98, -17, 56), (-0.1, 0, 1))],
        "wheels": [],
        "seats": [seat("pilot", "sit", (82, 17, 52), (88, 17, 82), (100, 11, 32)), seat("copilot", "sit", (82, -17, 52), (88, -17, 82), (100, -11, 32)),
                  seat("door_l", "crouch", (20, 6.5, 42), (20, 11, 73.5), (20, 8, 25.5), 90), seat("door_r", "crouch", (20, -6.5, 42), (20, -11, 73.5), (20, -8, 25.5), -90)]},
}

def add(rig, name):
    """Puts the vehicle's crew points into its rig, each with its place in its bone's own space (no bone is turned at rest)."""
    if name not in POINTS: return rig
    world = {b["name"]: b["at"] for b in rig["bones"]}
    loc = lambda bone, at: [round(a - w, 3) for a, w in zip(at, world[bone])]
    p = POINTS[name]
    rig["crew_points"] = {
        "grips": [dict(g, local=loc(g["bone"], g["at"])) for g in p["grips"]],
        "wheels": [dict(w, local=loc(w["bone"], w["at"])) for w in p["wheels"]],
        "seats": [dict(s, local={k: loc(s["bone"], s[k]) for k in ("hip", "eye", "foot")}) for s in p["seats"]]}
    return rig

if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    for v in sys.argv[1:] or ("truck", "apc", "buggy", "arty", "tank", "heli"):
        path = os.path.join(here, "..", *(("heli", "new") if v == "heli" else (v,)), "source", "rig.json")
        with open(path, encoding="utf8") as fh: rig = json.load(fh)
        add(rig, rig["name"])
        with open(path, "w", encoding="utf8", newline="\n") as fh: json.dump(rig, fh, indent=1)
        print(f"{v}: {len(rig['crew_points']['grips'])} grips, {len(rig['crew_points']['wheels'])} wheels, {len(rig['crew_points']['seats'])} seats")
