#!/usr/bin/env python3
# Generate valve/delta.lst for Xash3D-FWGS from the engine's own delta field
# tables (engine/common/net_encode.c) + the SDK struct member types.
# Integers -> raw lossless (DT_BYTE/SHORT/INTEGER, full width).
# Floats   -> DT_SIGNED|DT_FLOAT, 24 bits, x16 (1/16-unit precision, ample range).
# Strings  -> DT_STRING.
import os, sys

# Output path: arg1, else valve/delta.lst relative to the current directory.
OUT = sys.argv[1] if len(sys.argv) > 1 else "valve/delta.lst"
os.makedirs(os.path.dirname(OUT) or ".", exist_ok=True)

# type codes: f=float  i=int(4)  s=short(2)  b=byte(1)  S=string
def coords(base, t='f'): return [(f"{base}[{i}]", t) for i in range(3)]

usercmd = [("lerp_msec",'s'),("msec",'b'),
    *coords("viewangles"), ("forwardmove",'f'),("sidemove",'f'),("upmove",'f'),
    ("lightlevel",'b'),("buttons",'s'),("impulse",'b'),("weaponselect",'b'),
    ("impact_index",'i'), *[ (f"impact_position[{i}]",'i') for i in range(3)]]

movevars = [("gravity",'f'),("stopspeed",'f'),("maxspeed",'f'),("spectatormaxspeed",'f'),
    ("accelerate",'f'),("airaccelerate",'f'),("wateraccelerate",'f'),("friction",'f'),
    ("edgefriction",'f'),("waterfriction",'f'),("bounce",'f'),("stepsize",'f'),
    ("maxvelocity",'f'),("zmax",'f'),("waveHeight",'f'),("footsteps",'i'),("skyName",'S'),
    ("rollangle",'f'),("rollspeed",'f'),("skycolor_r",'f'),("skycolor_g",'f'),("skycolor_b",'f'),
    ("skyvec_x",'f'),("skyvec_y",'f'),("skyvec_z",'f'),("fog_settings",'i'),("wateralpha",'f'),
    ("skydir_x",'f'),("skydir_y",'f'),("skydir_z",'f'),("skyangle",'f')]

event_a = [("flags",'i'),("entindex",'i'), *coords("origin"), *coords("angles"),
    *coords("velocity"), ("ducking",'i'),("fparam1",'f'),("fparam2",'f'),
    ("iparam1",'i'),("iparam2",'i'),("bparam1",'i'),("bparam2",'i')]

weapon = [("m_iId",'i'),("m_iClip",'i'),("m_flNextPrimaryAttack",'f'),("m_flNextSecondaryAttack",'f'),
    ("m_flTimeWeaponIdle",'f'),("m_fInReload",'i'),("m_fInSpecialReload",'i'),("m_flNextReload",'f'),
    ("m_flPumpTime",'f'),("m_fReloadTime",'f'),("m_fAimedDamage",'f'),("m_fNextAimBonus",'f'),
    ("m_fInZoom",'i'),("m_iWeaponState",'i'),
    ("iuser1",'i'),("iuser2",'i'),("iuser3",'i'),("iuser4",'i'),
    ("fuser1",'f'),("fuser2",'f'),("fuser3",'f'),("fuser4",'f')]

clientdata = [*coords("origin"), *coords("velocity"), ("viewmodel",'i'), *coords("punchangle"),
    ("flags",'i'),("waterlevel",'i'),("watertype",'i'), *coords("view_ofs"),("health",'f'),
    ("bInDuck",'i'),("weapons",'i'),("flTimeStepSound",'i'),("flDuckTime",'i'),("flSwimTime",'i'),
    ("waterjumptime",'i'),("maxspeed",'f'),("fov",'f'),("weaponanim",'i'),("m_iId",'i'),
    ("ammo_shells",'i'),("ammo_nails",'i'),("ammo_cells",'i'),("ammo_rockets",'i'),
    ("m_flNextAttack",'f'),("tfstate",'i'),("pushmsec",'i'),("deadflag",'i'),("physinfo",'S'),
    ("iuser1",'i'),("iuser2",'i'),("iuser3",'i'),("iuser4",'i'),
    ("fuser1",'f'),("fuser2",'f'),("fuser3",'f'),("fuser4",'f'),
    *coords("vuser1"), *coords("vuser2"), *coords("vuser3"), *coords("vuser4")]

entity = [("entityType",'i'), *coords("origin"), *coords("angles"),("modelindex",'i'),
    ("sequence",'i'),("frame",'f'),("colormap",'i'),("skin",'s'),("solid",'s'),("effects",'i'),
    ("scale",'f'),("eflags",'b'),("rendermode",'i'),("renderamt",'i'),
    ("rendercolor.r",'b'),("rendercolor.g",'b'),("rendercolor.b",'b'),("renderfx",'i'),
    ("movetype",'i'),("animtime",'f'),("framerate",'f'),("body",'i'),
    *[(f"controller[{i}]",'b') for i in range(4)], *[(f"blending[{i}]",'b') for i in range(4)],
    *coords("velocity"), *coords("mins"), *coords("maxs"),("aiment",'i'),("owner",'i'),
    ("friction",'f'),("gravity",'f'),("team",'i'),("playerclass",'i'),("health",'i'),
    ("spectator",'i'),("weaponmodel",'i'),("gaitsequence",'i'), *coords("basevelocity"),
    ("usehull",'i'),("oldbuttons",'i'),("onground",'i'),("iStepLeft",'i'),("flFallVelocity",'f'),
    ("fov",'f'),("weaponanim",'i'), *coords("startpos"), *coords("endpos"),
    ("impacttime",'f'),("starttime",'f'),
    ("iuser1",'i'),("iuser2",'i'),("iuser3",'i'),("iuser4",'i'),
    ("fuser1",'f'),("fuser2",'f'),("fuser3",'f'),("fuser4",'f'),
    *coords("vuser1"), *coords("vuser2"), *coords("vuser3"), *coords("vuser4")]

ENC = {'f':("DT_SIGNED | DT_FLOAT",24,"16.0"),
       'i':("DT_INTEGER",32,"1.0"),
       's':("DT_SHORT",16,"1.0"),
       'b':("DT_BYTE",8,"1.0"),
       'S':("DT_STRING",1,"1.0")}

def emit(structname, fields):
    out=[f"{structname} none", "{"]
    for name,t in fields:
        flags,bits,mul = ENC[t]
        out.append(f"\tDEFINE_DELTA( {name}, {flags}, {bits}, {mul} )")
    out.append("}\n"); return "\n".join(out)

doc=[]
doc.append(emit("clientdata_t", clientdata))
doc.append(emit("entity_state_t", entity))
doc.append(emit("entity_state_player_t", entity))
doc.append(emit("custom_entity_state_t", entity))
doc.append(emit("usercmd_t", usercmd))
doc.append(emit("weapon_data_t", weapon))
doc.append(emit("event_t", event_a))
doc.append(emit("movevars_t", movevars))
open(OUT,"w").write("\n".join(doc))
n=sum(len(x) for x in (clientdata,entity,entity,entity,usercmd,weapon,event_a,movevars))
print(f"wrote {OUT}  ({n} field defs across 8 structs)")
