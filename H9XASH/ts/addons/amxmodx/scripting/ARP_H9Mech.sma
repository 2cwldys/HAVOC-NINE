#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <h9_mechpilot>
#include <hamsandwich>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <ApolloRP_Events>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Uniform>
#include <ApolloRP_VGui>
#include <tsx>
#include <tsfun>

// H9: ARP_H9Mech -- a pilotable mech, an item of the inventory (arp_h9_mech 1; the plugin's own default is 0; docs\ARP_MECH.txt).
//
// WHAT IT IS. The Mech of the match modes' classes (ts_matchmode's class with perk 7, Mech Warrior) as a vehicle: a mech stands in the world on its own, and a
// player who climbs in IS a Mech-class player until he climbs out. It works on every roleplay map and every adventure map (ARP_Core keeps this plugin running
// on an adventure map).
//
// THE ITEM. Three kinds: "Mech (Republic)" and "Mech (Insurrection)", which the recruiters of the two sides sell to their members for arp_h9_mech_price (100000),
// and "Mech", of no side, which a Black Market dealer (an NPC whose name holds a name of arp_h9_mech_dealers) sells to anybody for arp_h9_mech_price_bm (250000).
// ARP_NPCs puts the rows into those menus (H9Mech_Price, H9Mech_Buy, H9Mech_DealerPrice, H9Mech_DealerBuy). Using the item sets the mech down in front of the
// player, facing the way he faces, and makes him its owner. The owner packs it back into his inventory from its menu while it stands at full health.
// A side's item is set down only by a member of that side (anybody else: "You aren't trained in how to use this."); the plain Mech by anybody. A character whose
// mech was destroyed (standing or piloted) sets down no other for arp_h9_mech_cooldown seconds (180): kept by his character key in data\arp_h9_mech_cd.txt,
// over a reconnect and a map change; the item stays and he is told the time left.
//
// WHO MAY PILOT IT (may_pilot): its owner; a player of its side: the side of a recruiter's mech (the Republic or the Insurrection), for the Mech of no side the side
// its owner was last seen on when that is the Republic, the Insurrection or a player-made faction (never the Proletarians, who are no faction); a player in the
// owner's squad or tagged in one group with him (ARP_H9Tags, H9Tags_InSquad). Anybody else who tries is told, in red, "You aren't trained in how to use this."
//
// ABANDONED: when its owner's character is killed for good (ARP_H9Central's permanent death calls H9Mech_OwnerGone with his key), a mech has no owner and no
// side. Anybody climbs into it (no "not trained"), and whoever packs it into his inventory from its menu (at full health) claims it: the item of its kind is
// his, and setting it down makes him the owner. Climbing in alone claims nothing. The players near it are told "This mech has no owner now."; its menu says
// "Abandoned: pack it to claim it". The file keeps it so ("-" for the owner's key and name).
//
// AMMUNITION GOES WITH THE ITEM: a mech packed with less than full ammunition is an item with a key, "mech:<msr|ins|free>#<rounds>r<rockets>" (ARP_RegisterGear,
// as a used combat shielding is: ARP_H9_GearMake registers it when it is first wanted), named "<its name>, ammo <share>%"; a full one is the plain item. The rounds
// are the M60's clip, its spare and its bay together, in tens. Setting one down gives back exactly that: the M60's clip first (100), then its spare (up to
// arp_h9_mech_m60_reserve), the rest in the bay. A new mech from a shop is full. AMMUNITION IS REFILLED with special ammunition alone (the item
// "ammo_special#0"), from the standing mech's menu, "Load ammunition": each one taken from the inventory adds arp_h9_mech_ammo_rounds rounds (120) and
// arp_h9_mech_ammo_rockets rockets (4), up to full; refused when the mech is full or he has none.
//
// LASERS: a hit by the laser rifle (weapon 40) or the red laser MG42 (42) on a mech, standing or piloted, is multiplied by arp_h9_mech_laser_mult (1.15,
// ts_matchmode's tsm_mech_laser_mult) before the mech's share. The M60's muzzle flash and tracers are ts_matchmode's (fw_mech_shot, mech_gun_fx), which it
// draws for any player whose model is a mech's: the pilot's pev model names mech_msr_bot or mech_ins_bot.
//
// SOLD BACK: a Black Market dealer (arp_h9_mech_dealers) buys a packed mech item at half price: "Mech" for arp_h9_mech_buyback_bm (125000), a side's for
// arp_h9_mech_buyback (50000). ARP_NPCs puts the row "* Sell your mech" into his list (H9Mech_DealerOffer, H9Mech_DealerSell); a standing mech is packed first.
//
// A PILOT WHO GOES SILENT (a crash, a lost connection: the server keeps him until its time-out): his game sends the server no command for
// arp_h9_mech_silent seconds (5; every command passes FM_CmdStart, which is the sign used). The mech then parks where it stands, a standing mech again,
// and he is held out of it: hidden, not solid, not to be hurt, his place kept beside it. His commands back within arp_h9_mech_rejoin seconds (120) and
// the mech still standing: he is its pilot again as he was. Later, or the mech gone, hit to pieces or climbed into: he is put beside it with his own health,
// armour and weapons. Leaving while held, his character keeps that place; the same character back within the time, alive, and the mech still standing:
// he is put back into it.
//
// THE MENU. The use key (E) on a standing mech, within arp_h9_mech_reach units, opens it (an H9 VGUI panel, the text menu for every other game): its owner and
// its health, Climb in, Repair, Pack into your inventory (the owner, at full health). /mech or arp_mech opens it too. While he pilots, E on nothing that can be used
// (no door, NPC or player within reach) and /mech open the pilot's menu: his health, rockets and bay, and Climb out.
//
// THE MECH'S HEALTH is its own pool (arp_h9_mech_health full), kept with it standing or piloted and in the file: a hit on the standing mech lowers it, a pilot's
// health IS it (he gets in with what it has, it keeps what he has left as he gets out, and his own health comes back as it was). Nothing heals it but Repair.
//
// REPAIR, from the standing mech's menu, by anybody who may pilot it: arp_h9_mech_repair_time seconds (30) under a bar on his screen, with sparks and smoke on
// the mech and the sounds of the work (the welding sparks, a ratchet, the hammering), heard by all near. It ends with the mech at full health, and only then are
// arp_h9_mech_repair_price credits (10000) paid, from the wallet, then the bank; whether he can pay is asked as it starts and again at the end. It stops, and
// nothing is paid, when he moves away from where he stood (more than 32 units), attacks, is hurt by somebody or something, dies or leaves, or when the mech is
// hit, entered or gone. One repair of a mech at a time.
//
// CLIMBING IN. His weapons are put away into his inventory first: ARP_H9Guns' H9Guns_StowAll stores each as /store does (rounds and attachments stay with
// the item); the adventure's gear goes out of his hands through msscript (msscript_gear_free <id> 0, as cuffs do); a weapon nothing can store is held by this
// plugin and handed back when he climbs out. He stands where the mech stood and faces as it faced; the mech's entity goes away. Then he is the Mech:
//   - the mech's model (arp_h9_mech_model_msr, _ins, _free: mech_msr_bot, mech_ins_bot, and mech_bm_bot, the Insurrection's mech in gunmetal made by
//     modelling\mech-bm-rules.mjs), worn through ARP_ForceModel's uniform rule when that runs, else written into his userinfo; pev
//     model names it as well, so ts_matchmode's mech code (wears_mech) hears his steps and his hum and draws the minigun's view model;
//   - its health: the mech's own pool is his health (arp_h9_mech_health full), no armour, and nothing heals him while he pilots (Repair does);
//   - the damage he takes times arp_h9_mech_resist (0.25: the class's 75 percent off);
//   - arp_h9_mech_speed of the server's run speed (0.60), written every frame after the game's own;
//   - the mech's M60 (weapon 32) in his hands with what is left in it, its ammo bay (arp_h9_mech_bay rounds that refill the M60's reserve as it runs down)
//     and its rocket launcher (weapon 41, arp_h9_mech_rockets for a new mech);
//   - the mark the game library reads in pev fuser4 (reTS ts_gun.cpp, rets_api.cpp): no disarm, no drop and no death scatter (with tsm_mech_nodrop 1, which this
//     plugin registers when ts_matchmode does not), and no weapon taken or put through TSX. His weapons are drawn on his model only (no weapon model), he
//     takes nothing from the floor, and drop, /store (ARP_H9Guns asks H9Mech_Piloting), cuffs, jail and a search are refused while he pilots;
//   - his combat shielding (ARP_H9Shielding) goes off as he climbs in, keeping what it has left, and cannot be switched on while he pilots; he switches it on
//     again himself after he climbs out;
//   - no item is used while he pilots (ARP's Item_Use refused): no ammunition, no food, no kit;
//   - the Mech's effects: a thruster flame and the rocket sound while he stunts, a ring of dust where he lands from a stunt or a hard fall, the hydraulic
//     surge as a stunt starts and the stomp as it lands (ts_mechwarrior's and ts_matchmode's, which run only where the match mode plays). His footsteps, his
//     hum, his clang when hit and his explosion on death are ts_matchmode's on a roleplay map (its tsm_rp_sounds); elsewhere this plugin plays them;
//   - the power-on sequence (arp_h9_mech_sounds): the hatch clamps, the hydraulics, the systems beeping, the reactor spinning up, the stand and the ready tone,
//     heard by everybody near; a bar on his screen while it runs.
//   - his mech in the second HUD (EventHudRender): its name ("Mech (<kind>)", HUDK_MECH_HEAD) and its health ("Health: <hp> / <full>", HUDK_MECH_BAR). An H9
//     game draws them as a panel of their own, "MECH", with a health bar, the "^" and the "X" of the ARP HUD panels (cl_h9_arphud_mech); any other reads
//     the two lines as text (docs\ARP_MECH.txt, 9).
//
// CLIMBING OUT, on the ground and standing: a free place beside the mech (behind, the sides, in front) takes him; none free: he stays in. The mech stands where
// he stood, facing the way he faced, with the health he had left and what is left in its guns. His model, his health and armour as they were when he climbed in
// come back, and his weapons come back into his hands from the inventory. The power-down sequence plays from the mech: the reactor spinning down, the hiss,
// the hydraulics settling, the clunk and the hatch.
//
// A STANDING MECH is solid (a box of a standing player), drawn as the mech's model in its idle pose, and can be shot: every hit takes the damage times
// arp_h9_mech_resist from its health, with sparks and the metal clang of a mech's hit. At 0 it explodes as a mech does (the explosion sprite, the boom, the
// power-down and its metal debris) and is gone for good; its owner is told. A mech destroyed with its pilot in it kills him (his death is the explosion).
//
// HURT, IT LOOKS IT: under arp_h9_mech_wear percent of its full health a mech wears its damaged skin (1: scraped, dented, scorched), under half of that its
// wrecked one (2: burnt, torn open on its wiring), standing or piloted; at or over it, and after a repair, it is whole again (skin 0). The skins are the
// models' own families (modelling\make-mech-damage.mjs); a model without them draws whole. Under arp_h9_mech_smoke health it also sparks and smokes.
//
// KEPT: data\arp_h9_mech.txt, one line for each mech of every map: its number, map, place, facing, health, kind, side, the M60's state, the bay, the rockets,
// its owner's character key and name. Written at every change, with a pilot's place at every ARP save of him and every arp_h9_mech_save seconds, and at the
// map's end. A mech whose pilot leaves stands where he was. The file outlives restarts; a mech is gone only when it is packed or destroyed.
//
// For other plugins (callfunc, "ARP_H9Mech.amxx"): H9Mech_Piloting(id); the four sales above; H9Mech_ShipGoes (ARP_H9Ships: a ship leaves, and a mech that stood
// on its deck is set down on the pad).
// The server's console: arp_h9_mech_list (the mechs of this map), arp_h9_mech_remove <number> (takes a mech out of the world and the file, no item back).

#pragma dynamic 16384

#define MX_MAX         64            // the mechs of one map
#define MX_CLASS       "arp_h9_mech"
#define MX_FILE        "arp_h9_mech.txt"
#define MX_CD_FILE     "arp_h9_mech_cd.txt"
#define MX_MAGIC       730017        // pev iuser2 of a standing mech
#define MX_TASK_TICK   73901
#define MX_TASK_FX     73902
#define MX_TASK_HUM    73903
#define MX_TASK_SPAWN  73904
#define MX_TASK_SEQ    73910         // + a running number
#define MX_TASK_AFTER  74000         // + player id: after a pilot's death
#define MX_TICK        0.25
#define MX_FX          0.1
#define MX_HUM         2.2
#define MX_STAND       36.0          // a standing origin above the floor
#define MX_PLAYER_MDL  "models/player.mdl"
#define MX_M60         32
#define MX_ROCKET      41
#define MX_FLAG        29            // TS's briefcase: never put away
#define MX_LEAP_UP     250.0         // units a second upward as he leaves the ground that are a superjump (400), not a plain jump (237)
#define MX_RUN_MAX     330.0         // TS's own fastest run: msscript raises sv_maxspeed past it for its classes
#define MX_STUNT_MASK  0x10c10       // TS's own "is stunting" bits in pev iuser4 (reTS player.cpp)
#define MX_LAND_Z      -300.0
#define MX_LAND_Z_FULL -900.0
#define MX_KEEP        24            // weapons this plugin holds for one pilot
#define MX_STOW        24
#define MX_GEAR        10            // what a character can have equipped at a time (include\ApolloRP_H9Gear.inc, GEAR_MARKS)
#define MX_REP_MOVE    32.0          // how far the repairer may move from where he stood

#define KIND_FREE      0
#define KIND_MSR       1
#define KIND_INS       2
#define MX_KINDS       128           // the mech items: the three full ones and the ammunition each packed one had
#define MX_M60_CLIP    100           // the M60E3's clip (reTS ts_weapon_info.cpp)
#define MX_SPECIAL     "ammo_special#0"

// the effects' files: each is used only when it is installed
#define SND_THRUST     "weapons/rocketfire1.wav"
#define SND_LEAP       "ambience/loader_hydra1.wav"
#define SND_LAND       "garg/gar_step1.wav"
#define SND_LAND2      "ambience/loader_step1.wav"
#define SND_BOOM       "weapons/explode3.wav"
#define SND_DOWN       "death/droid_powerdown.wav"
#define SND_STEP1      "mechwalk.wav"
#define SND_STEP2      "mechwalk2.wav"
#define SND_LOOP       "mechloop.wav"
#define MDL_GIBS       "models/mechgibs.mdl"
#define MDL_MINIGUN    "models/h9/v_mechminigun.mdl"

new const g_HitSnd[][] = {"debris/metal1.wav","debris/metal2.wav","debris/metal3.wav","debris/metal4.wav","debris/metal5.wav"}

// THE POWER SEQUENCES: when (seconds), what, how loud, the pitch, the channel; a volume of 0 stops that sound on that channel (a long one is cut short).
enum _:STEP
{
	Float:ST_AT,
	ST_SND[40],
	Float:ST_VOL,
	ST_PITCH,
	ST_CHAN
}

new const g_PowerOn[][STEP] =
{
	{0.00,"h9/ship_clamp.wav",0.9,100,CHAN_ITEM},                // the hatch clamps shut
	{0.35,"ambience/loader_hydra1.wav",1.0,95,CHAN_BODY},        // the hydraulics take its weight
	{0.80,"buttons/button9.wav",0.6,100,CHAN_VOICE},             // the systems booting
	{1.00,"buttons/button9.wav",0.6,115,CHAN_VOICE},
	{1.10,"h9/ship_takeoff.wav",0.7,100,CHAN_STREAM},            // the reactor spinning up (the spool-up of a ship's take-off)
	{1.25,"buttons/button3.wav",0.6,125,CHAN_VOICE},
	{2.40,"ambience/loader_step1.wav",1.0,100,CHAN_AUTO},        // it stands
	{2.90,"items/suitchargeok1.wav",0.6,100,CHAN_VOICE},         // ready
	{3.20,"h9/ship_takeoff.wav",0.0,100,CHAN_STREAM}             // the spool-up ends before the take-off would
}

new const g_PowerOff[][STEP] =
{
	{0.00,"h9/ship_cutoff.wav",0.8,110,CHAN_STREAM},             // the reactor spinning down
	{0.40,"ambience/steamburst1.wav",0.7,100,CHAN_ITEM},         // the hiss
	{1.00,"ambience/loader_hydra1.wav",0.9,80,CHAN_BODY},        // the hydraulics settle
	{1.70,"ambience/loader_step1.wav",1.0,90,CHAN_AUTO},         // the clunk
	{2.20,"h9/ship_clamp.wav",0.8,85,CHAN_AUTO},                 // the hatch
	{2.60,"h9/ship_cutoff.wav",0.0,110,CHAN_STREAM}
}

// the sounds of a repair: the welding sparks, a ratchet, the hammer's blows; one every half second at random, and the hammering under them
new const g_RepSnd[][] = {"buttons/spark1.wav","buttons/spark3.wav","buttons/spark4.wav","buttons/spark5.wav","buttons/spark6.wav","items/9mmclip1.wav","buttons/lever1.wav","debris/metal2.wav","debris/metal4.wav"}
#define SND_HAMMER "ambience/hammer.wav"
new bool:g_RepOk[sizeof g_RepSnd]
// loading ammunition: the first as it begins, the last as it is done, the rest in between; from the mech, so everybody near hears them
new const g_LoadSnd[][] = {"weapons/m60/open.wav","weapons/m60/ammo_belt.wav","items/9mmclip1.wav","buttons/lever1.wav","weapons/m60/close.wav"}
new bool:g_LoadOk[sizeof g_LoadSnd]
new bool:g_SndHammer

new bool:g_OnOk[sizeof g_PowerOn]
new bool:g_OffOk[sizeof g_PowerOff]

new p_On
new p_Price
new p_PriceBm
new p_Dealers
new p_Health
new p_Resist
new p_Speed
new p_Rockets
new p_Reserve
new p_Bay
new p_Reach
new p_Repair
new p_RepairTime
new p_AmmoTime
new p_Sounds
new p_ModelMsr
new p_ModelIns
new p_ModelFree
new p_Save
new p_Fx
new p_Pilot
new p_Smoke
new p_Wear
new Float:g_SmokeAt[MX_MAX]                 // when a badly damaged mech next sparks and smokes (wreck_tick)
new p_Cooldown
new p_BuyBack
new p_BuyBackBm
new p_Silent
new p_Rejoin
new p_AmmoRounds
new p_AmmoRockets
new p_Laser

new g_Item[3]                                // the full items, by kind
new g_KN                                     // the mech items: g_Item's and the packed ones with less ammunition (gear by key)
new g_KItem[MX_KINDS]
new g_KKind[MX_KINDS]
new g_KRounds[MX_KINDS]                      // -1: full
new g_KRockets[MX_KINDS]
new g_SellItem                                // the item sell_kind found
new g_Map[64]

// the mechs of this map: a record each
new bool:g_Used[MX_MAX]
new g_Num[MX_MAX]                            // its number, for ever
new g_Ent[MX_MAX]                            // its entity while it stands, 0 while it is piloted
new g_Pilot[MX_MAX]                          // the player in it, 0 for none
new Float:g_Org[MX_MAX][3]
new Float:g_Yaw[MX_MAX]
new Float:g_Hp[MX_MAX]
new g_Kind[MX_MAX]
new g_FSide[MX_MAX]                          // a Mech of no side: the side its owner was last seen on, 0 none
new bool:g_GunSet[MX_MAX]                    // its M60 has been fired from: g_Gun is what is in it
new g_Gun[MX_MAX][TSWS_SIZE]
new g_Bay[MX_MAX]
new g_Rockets[MX_MAX]
new g_OKey[MX_MAX][36]
new g_OName[MX_MAX][33]
new Float:g_HurtAt[MX_MAX]
new g_RepBy[MX_MAX]                          // the player repairing it, 0 none
new bool:g_RepLoad[MX_MAX]                   // it is no repair: he loads ammunition into it, under the same bar and the same rules (arp_h9_mech_ammo_time)
new Float:g_LoadAt[MX_MAX]                   // when the next sound of the loading is heard
new Float:g_RepFrom[MX_MAX][3]               // where he stood as he began
new Float:g_RepStart[MX_MAX]
new Float:g_RepEnd[MX_MAX]
new Float:g_RepHp[MX_MAX]                    // his health, for a hurt the game's damage does not report
new g_RepLeft[MX_MAX]                        // the seconds the bar shows
new g_NextNum = 1
new Array:g_Other                            // the lines of the file for other maps, kept as they are
new Array:g_CdKey                            // the characters whose mech was destroyed, by key,
new Array:g_CdUntil                          // and until when they set down no other (get_systime)
new bool:g_Dirty
new Float:g_SavedAt

// the players
new g_MKey[MAX_PLAYERS + 1][36]
new g_In[MAX_PLAYERS + 1]                    // the record he pilots, plus one
new Float:g_OwnHp[MAX_PLAYERS + 1]
new g_OwnArmor[MAX_PLAYERS + 1]
new g_Slots[MAX_PLAYERS + 1]
new g_ModelWay[MAX_PLAYERS + 1]              // 1 through the uniform rule, 2 written into his userinfo
new g_ModelWas[MAX_PLAYERS + 1][32]          // his userinfo model before (way 2)
new g_UniWas[MAX_PLAYERS + 1][32]            // the uniform he wore before (way 1), "" none
new g_PevModel[MAX_PLAYERS + 1][64]          // pev model before
new g_MechModel[MAX_PLAYERS + 1][32]
new g_PilotWas[MAX_PLAYERS + 1][32]          // his own model as he climbed in: the dead pilot thrown out of the wreck wears it
new g_PevKind[MAX_PLAYERS + 1]                // the kind his pev model names
new g_Stowed[MAX_PLAYERS + 1][MX_STOW]       // the items his weapons became
new g_StowN[MAX_PLAYERS + 1]
new g_Kept[MAX_PLAYERS + 1][MX_KEEP][TSWS_SIZE + 1]   // the weapons this plugin holds for him: the weapon, then its state
new g_KeptN[MAX_PLAYERS + 1]
new g_GearOn[MAX_PLAYERS + 1][MX_GEAR]           // the adventure's gear he wielded and wore as he climbed in, equipped again as he climbs out: the one in his hands first
new g_GearOnN[MAX_PLAYERS + 1]
new bool:g_Bound[MAX_PLAYERS + 1]            // msscript has his gear out of his hands
new g_Debt[MAX_PLAYERS + 1]                  // rockets the launcher was given beyond what the mech had
new bool:g_GotRocket[MAX_PLAYERS + 1]        // the launcher was given to him with this mech
new g_Full60[MAX_PLAYERS + 1]                // the M60's reserve as it was armed: the level the bay keeps
new Float:g_LastHp[MAX_PLAYERS + 1]
new g_MenuRec[MAX_PLAYERS + 1]               // the record his menu is about, plus one
new g_MenuNum[MAX_PLAYERS + 1]
new Float:g_HintAt[MAX_PLAYERS + 1]
new g_HintRec[MAX_PLAYERS + 1]
new g_Step[MAX_PLAYERS + 1]
new g_HumMine[MAX_PLAYERS + 1]
new g_Repairing[MAX_PLAYERS + 1]             // the record he repairs, plus one
new Float:g_CmdAt[MAX_PLAYERS + 1]           // his game's last command (FM_CmdStart)
new g_Held[MAX_PLAYERS + 1]                  // a silent pilot held out of his parked mech: the record, plus one
new g_HeldNum[MAX_PLAYERS + 1]
new Float:g_HeldAt[MAX_PLAYERS + 1]
new Float:g_HeldSpot[MAX_PLAYERS + 1][3]     // where he would climb out, found as it parked
new bool:g_HeldOk[MAX_PLAYERS + 1]
new bool:g_Resume[MAX_PLAYERS + 1]           // his commands came back: the tick puts him back in
new Array:g_RjKey                            // a held pilot who left: his character's key,
new Array:g_RjNum                            // the mech's number,
new Array:g_RjUntil                          // and until when he is put back into it (get_systime)

// the effects
new g_SprFlash,g_SprSmoke,g_SprDust,g_SprBillow,g_SprBoom,g_MdlGibs,g_SprSpark
new bool:g_PilotOk[3]
new bool:g_SndThrust,bool:g_SndLeap,bool:g_SndLand,bool:g_SndLand2,bool:g_SndBoom,bool:g_SndDown,bool:g_SndSteps,bool:g_SndLoop
new bool:g_HitOk[sizeof g_HitSnd]
new bool:g_Leap[MAX_PLAYERS + 1]              // he is on his way up in a superjump: the thruster burns as it does in a stunt
new bool:g_WasStunt[MAX_PLAYERS + 1],bool:g_WasAir[MAX_PLAYERS + 1],bool:g_StuntAir[MAX_PLAYERS + 1],Float:g_FallZ[MAX_PLAYERS + 1],bool:g_Flip[MAX_PLAYERS + 1]
new g_IdxM60,g_IdxMinigun

new const g_MenuName[] = "ARP_H9Mech_Menu"
new g_SeqRun

public plugin_natives()
	set_native_filter("mx_native_filter")

// ARP_ForceModel's uniform natives are optional: without that plugin the model is written into the userinfo
public mx_native_filter(const name[],index,trap)
{
	if(!trap && equal(name,"ARP_H9_Uniform",14))
		return PLUGIN_HANDLED

	return PLUGIN_CONTINUE
}

public plugin_precache()
{
	arpvgui_precache()

	new model[32]
	h9_cfg_text("arp_h9_mech_model_msr",model,31)
	mx_precache_model(model[0] ? model : "mech_msr_bot")
	model[0] = 0
	h9_cfg_text("arp_h9_mech_model_ins",model,31)
	mx_precache_model(model[0] ? model : "mech_ins_bot")
	model[0] = 0
	h9_cfg_text("arp_h9_mech_model_free",model,31)
	mx_precache_model(model[0] ? model : "mech_bm_bot")

	g_SprFlash = mx_sprite("sprites/afire.spr")
	if(!g_SprFlash)
		g_SprFlash = mx_sprite("sprites/h9_rocket_flash.spr")
	g_SprSmoke = mx_sprite("sprites/h9_rocket_smoke.spr")
	g_SprDust = mx_sprite("sprites/taxi_dust.spr")
	g_SprBillow = mx_sprite("sprites/black_smoke1.spr")
	g_SprBoom = mx_sprite("sprites/zerogxplode.spr")
	g_SprSpark = mx_sprite("sprites/richo1.spr")
	if(file_exists(MDL_GIBS,true))
		g_MdlGibs = precache_model(MDL_GIBS)
	// the pilot thrown dead out of a mech destroyed with him in it (h9_mechpilot.inc): his faction's soldier
	g_PilotOk[0] = h9pilot_precache(H9PILOT_MSR)
	g_PilotOk[1] = h9pilot_precache(H9PILOT_INS)
	g_PilotOk[2] = h9pilot_precache(H9PILOT_FREE)
	if(file_exists(MDL_MINIGUN,true))
		g_IdxMinigun = precache_model(MDL_MINIGUN)
	if(file_exists("models/v_m60.mdl",true))
		g_IdxM60 = precache_model("models/v_m60.mdl")

	g_SndThrust = mx_sound(SND_THRUST)
	g_SndLeap = mx_sound(SND_LEAP)
	g_SndLand = mx_sound(SND_LAND)
	g_SndLand2 = mx_sound(SND_LAND2)
	g_SndBoom = mx_sound(SND_BOOM)
	g_SndDown = mx_sound(SND_DOWN)
	g_SndSteps = mx_sound(SND_STEP1) && mx_sound(SND_STEP2)
	g_SndLoop = mx_sound(SND_LOOP)
	for(new i;i < sizeof g_HitSnd;i++)
		g_HitOk[i] = mx_sound(g_HitSnd[i])
	for(new i;i < sizeof g_RepSnd;i++)
		g_RepOk[i] = mx_sound(g_RepSnd[i])
	for(new i;i < sizeof g_LoadSnd;i++)
		g_LoadOk[i] = mx_sound(g_LoadSnd[i])
	g_SndHammer = mx_sound(SND_HAMMER)
	for(new i;i < sizeof g_PowerOn;i++)
		g_OnOk[i] = mx_sound(g_PowerOn[i][ST_SND])
	for(new i;i < sizeof g_PowerOff;i++)
		g_OffOk[i] = mx_sound(g_PowerOff[i][ST_SND])
}

mx_precache_model(const name[])
{
	new path[96]
	formatex(path,95,"models/player/%s/%s.mdl",name,name)
	if(file_exists(path,true))
		precache_model(path)
}

mx_sprite(const path[])
	return file_exists(path,true) ? precache_model(path) : 0

bool:mx_sound(const sample[])
{
	new path[96]
	formatex(path,95,"sound/%s",sample)
	if(!file_exists(path,true))
		return false

	precache_sound(sample)
	return true
}

public plugin_init()
{
	register_plugin("ARP - H9 Mech","1.0","HAVOC 9")

	// 1: mechs are sold, set down and piloted. 0: none (stock Apollo RP)
	p_On = register_cvar("arp_h9_mech","0")
	p_Price = register_cvar("arp_h9_mech_price","100000")
	p_PriceBm = register_cvar("arp_h9_mech_price_bm","250000")
	p_Dealers = register_cvar("arp_h9_mech_dealers","Black Market")
	p_Health = register_cvar("arp_h9_mech_health","300")
	p_Resist = register_cvar("arp_h9_mech_resist","0.25")
	p_Speed = register_cvar("arp_h9_mech_speed","0.60")
	p_Rockets = register_cvar("arp_h9_mech_rockets","12")
	p_Reserve = register_cvar("arp_h9_mech_m60_reserve","120")
	p_Bay = register_cvar("arp_h9_mech_bay","240")
	p_Reach = register_cvar("arp_h9_mech_reach","120")
	p_Repair = register_cvar("arp_h9_mech_repair_price","10000")
	p_RepairTime = register_cvar("arp_h9_mech_repair_time","30")
	p_AmmoTime = register_cvar("arp_h9_mech_ammo_time","30")
	p_Sounds = register_cvar("arp_h9_mech_sounds","1")
	p_ModelMsr = register_cvar("arp_h9_mech_model_msr","mech_msr_bot")
	p_ModelIns = register_cvar("arp_h9_mech_model_ins","mech_ins_bot")
	p_ModelFree = register_cvar("arp_h9_mech_model_free","mech_bm_bot")
	p_Save = register_cvar("arp_h9_mech_save","30")
	p_Fx = register_cvar("arp_h9_mech_fx","1")
	p_Pilot = register_cvar("arp_h9_mech_pilot","30")
	p_Smoke = register_cvar("arp_h9_mech_smoke","100")
	p_Wear = register_cvar("arp_h9_mech_wear","0")
	p_Cooldown = register_cvar("arp_h9_mech_cooldown","180")
	p_BuyBack = register_cvar("arp_h9_mech_buyback","50000")
	p_BuyBackBm = register_cvar("arp_h9_mech_buyback_bm","125000")
	p_Silent = register_cvar("arp_h9_mech_silent","5")
	p_Rejoin = register_cvar("arp_h9_mech_rejoin","120")
	p_AmmoRounds = register_cvar("arp_h9_mech_ammo_rounds","120")
	p_AmmoRockets = register_cvar("arp_h9_mech_ammo_rockets","4")
	p_Laser = register_cvar("arp_h9_mech_laser_mult","1.15")
	register_forward(FM_CmdStart,"fw_cmdstart")

	// tsm_mech_nodrop 1: the game library lets a marked Mech (a pilot here) drop no weapon, by no route; ts_matchmode registers it where it runs
	if(!cvar_exists("tsm_mech_nodrop"))
		register_cvar("tsm_mech_nodrop","1")

	ARP_RegisterCmd("arp_mech","CmdMech","- the menu of the mech you pilot or look at")
	ARP_RegisterChat("/mech","CmdMech","- the menu of the mech you pilot or look at")
	register_srvcmd("arp_h9_mech_list","CmdList")
	register_srvcmd("arp_h9_mech_remove","CmdRemove")
	register_clcmd("drop","CmdDrop")
	register_menucmd(register_menuid(g_MenuName),1023,"MenuKey")

	RegisterHam(Ham_TakeDamage,"info_target","MechHurt")
	RegisterHam(Ham_TraceAttack,"info_target","MechTraced",1)
	RegisterHam(Ham_TakeDamage,"player","PilotHurt")
	register_forward(FM_PlayerPreThink,"fw_prethink_post",1)
	register_forward(FM_PlayerPostThink,"fw_postthink_post",1)
	register_forward(FM_Touch,"fw_touch")
	register_forward(FM_EmitSound,"fw_emit_sound")
	register_forward(FM_UpdateClientData,"fw_clientdata_post",1)
	register_event("DeathMsg","EvDeath","a")

	arpvgui_init("mech")

	g_Other = ArrayCreate(256)
	g_CdKey = ArrayCreate(36)
	g_CdUntil = ArrayCreate(1)
	g_RjKey = ArrayCreate(36)
	g_RjNum = ArrayCreate(1)
	g_RjUntil = ArrayCreate(1)
	get_mapname(g_Map,charsmax(g_Map))
	strtolower(g_Map)
}

public ARP_Init()
{
	ARP_RegisterPlugin("H9 Mech","1.0","HAVOC 9","Pilotable mechs")
	ARP_RegisterEvent("Player_Ready","EventReady")
	ARP_RegisterEvent("Player_Save","EventSave")
	ARP_RegisterEvent("Player_Cuffed","EventCuffed")
	ARP_RegisterEvent("Player_Jail","EventJail")
	ARP_RegisterEvent("Player_Search","EventSearch")
	ARP_RegisterEvent("HUD_Render","EventHudRender")
	ARP_RegisterEvent("Item_Use","EventItemUse")
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	remove_task(MX_TASK_TICK)
	remove_task(MX_TASK_FX)
	remove_task(MX_TASK_HUM)
	pause("d")
}

public plugin_cfg()
{
	file_load()
	cd_load()
	set_task(2.0,"SpawnAll",MX_TASK_SPAWN)
	set_task(MX_TICK,"Tick",MX_TASK_TICK,_,_,"b")
	set_task(MX_FX,"TaskFx",MX_TASK_FX,_,_,"b")
	set_task(MX_HUM,"TaskHum",MX_TASK_HUM,_,_,"b")
	g_SavedAt = get_gametime()
}

public plugin_end()
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_In[id] && is_user_connected(id))
			rec_from_pilot(g_In[id] - 1,id)
	if(g_Dirty || mx_any_pilot())
		file_save()
	ArrayDestroy(g_Other)
	ArrayDestroy(g_CdKey)
	ArrayDestroy(g_CdUntil)
	ArrayDestroy(g_RjKey)
	ArrayDestroy(g_RjNum)
	ArrayDestroy(g_RjUntil)
}

public ARP_RegisterItems()
{
	if(!h9_cfg_num("arp_h9_mech",0))
		return

	g_Item[KIND_MSR] = ARP_RegisterItem("Mech (Republic)","MechItem","A mech of the Republic. Use: set it down. E on it: its menu.",0)
	g_Item[KIND_INS] = ARP_RegisterItem("Mech (Insurrection)","MechItem","A mech of the Insurrection. Use: set it down. E on it: menu.",0)
	g_Item[KIND_FREE] = ARP_RegisterItem("Mech","MechItem","A mech of no side. Use: set it down. E on it: its menu.",0)
	for(new k;k < 3;k++)
		kn_add(g_Item[k],k,-1,-1)
}

kn_add(item,kind,rounds,rockets)
{
	if(item < 1 || g_KN >= MX_KINDS)
		return
	g_KItem[g_KN] = item
	g_KKind[g_KN] = kind
	g_KRounds[g_KN] = rounds
	g_KRockets[g_KN++] = rockets
}

kn_of(item)
{
	for(new k;k < g_KN;k++)
		if(g_KItem[k] == item)
			return k
	return -1
}

new const g_KeyKind[3][] = {"mech:free#","mech:msr#","mech:ins#"}

full_rounds()
	return MX_M60_CLIP + max(get_pcvar_num(p_Reserve),0) + max(get_pcvar_num(p_Bay),0)

full_rockets()
	return max(get_pcvar_num(p_Rockets),0)

// the share of a full load a mech has, both kinds of ammunition together, in percent
ammo_share(rounds,rockets)
{
	new fr = max(full_rounds(),1),fk = max(full_rockets(),1)
	return clamp((min(rounds,fr) * 50 / fr) + (min(rockets,fk) * 50 / fk),0,100)
}

// the core: an item of this key is wanted and not in the table yet (a packed mech with less than full ammunition)
public ARP_H9_GearMake(const key[])
{
	if(!g_Item[KIND_FREE] || g_KN >= MX_KINDS)
		return 0
	for(new kind;kind < 3;kind++)
	{
		new len = strlen(g_KeyKind[kind])
		if(!equali(key,g_KeyKind[kind],len))
			continue
		new rest[24],r[12]
		copy(rest,23,key[len])
		new at = contain(rest,"r")
		if(at < 1)
			return 0
		copy(r,min(at,11),rest)
		if(!is_str_num(r) || !is_str_num(rest[at + 1]))
			return 0
		new rounds = str_to_num(r),rockets = str_to_num(rest[at + 1])

		new name[33],full[33],desc[64]
		copy(full,32,kind == KIND_MSR ? "Mech (Republic)" : (kind == KIND_INS ? "Mech (Insurrection)" : "Mech"))
		formatex(name,32,"%s, ammo %d%%",full,ammo_share(rounds,rockets))
		formatex(desc,63,"A packed mech: %d rounds, %d rockets. Use: set it down.",rounds,rockets)
		new item = ARP_RegisterGear(key,name,full,"MechItem",desc,0)
		kn_add(item,kind,rounds,rockets)
		return max(item,0)
	}
	return 0
}

// the item a packed mech of this kind and ammunition is
item_for(kind,rounds,rockets)
{
	if(rounds >= full_rounds() && rockets >= full_rockets())
		return g_Item[kind]
	new key[40]
	formatex(key,39,"%s%dr%d",g_KeyKind[kind],max(rounds,0) / 10 * 10,max(rockets,0))
	return max(ARP_ItemByKey(key),0)
}

// the rounds of a standing mech: the M60's clip and spare (a full one while it has not been fired) and its bay
mech_rounds(r)
	return (g_GunSet[r] ? g_Gun[r][TSWS_CLIP] + g_Gun[r][TSWS_RESERVE] : MX_M60_CLIP + max(get_pcvar_num(p_Reserve),0)) + g_Bay[r]

// a mech set down with this ammunition: the M60's clip first, then its spare, the rest in the bay
mech_load(r,rounds,rockets)
{
	for(new i;i < TSWS_SIZE;i++)
		g_Gun[r][i] = 0
	if(rounds < 0)
	{
		g_GunSet[r] = false
		g_Bay[r] = max(get_pcvar_num(p_Bay),0)
		g_Rockets[r] = full_rockets()
		return
	}
	g_GunSet[r] = true
	g_Gun[r][TSWS_CLIP] = min(rounds,MX_M60_CLIP)
	g_Gun[r][TSWS_RESERVE] = min(rounds - g_Gun[r][TSWS_CLIP],max(get_pcvar_num(p_Reserve),0))
	g_Bay[r] = max(rounds - g_Gun[r][TSWS_CLIP] - g_Gun[r][TSWS_RESERVE],0)
	g_Rockets[r] = max(rockets,0)
}

public client_putinserver(id)
	forget(id)

// A pilot who leaves without climbing out (quit, a crash, a kick, a game without the leaving wait): the mech stands where he sat, and he is put
// where he would climb out with his own health and armour, so that the place his character keeps is free. His weapons stay items of his inventory.
// ARP_H9Gate asks H9Mech_LeaveSpot for that place whenever it keeps his place while he still pilots, whichever of ARP's saves runs first.
public client_disconnected(id)
{
	if(g_Repairing[id])
		rep_stop(g_Repairing[id] - 1,"")

	// held out of his parked mech: he leaves from beside it, and the same character back in time is put back into it
	if(g_Held[id])
	{
		new r = g_Held[id] - 1
		if(g_MKey[id][0] && r >= 0 && g_Used[r] && g_Num[r] == g_HeldNum[id])
		{
			ArrayPushString(g_RjKey,g_MKey[id])
			ArrayPushCell(g_RjNum,g_Num[r])
			ArrayPushCell(g_RjUntil,get_systime() + max(get_pcvar_num(p_Rejoin),0) - floatround(get_gametime() - g_HeldAt[id]))
		}
		held_release(id,false)
	}

	if(g_In[id])
	{
		new Float:spot[3]
		if(exit_spot(id,spot))
			pilot_leave(id,true,spot,false)
		else
		{
			set_pev(id,pev_health,floatmax(g_OwnHp[id],1.0))
			set_user_armor(id,g_OwnArmor[id])
			pilot_leave(id,false)
		}
	}
	forget(id)
}

// ARP_H9Gate (callfunc): where a pilot who is leaving is kept, the place beside the mech he would climb out at. 1 with at set; 0: no pilot, or no room
public H9Mech_LeaveSpot(id,Float:at[3])
{
	if(id >= 1 && id <= MAX_PLAYERS && g_Held[id] && g_HeldOk[id])
	{
		at[0] = g_HeldSpot[id][0]
		at[1] = g_HeldSpot[id][1]
		at[2] = g_HeldSpot[id][2]
		return 1
	}
	if(id < 1 || id > MAX_PLAYERS || !g_In[id])
		return 0
	new Float:spot[3]
	if(!exit_spot(id,spot))
		return 0
	at[0] = spot[0]
	at[1] = spot[1]
	at[2] = spot[2]
	return 1
}

// ARP_H9Logout (callfunc): a pilot who asks to leave climbs out first, as from the menu. 0 no pilot, 1 out, -1 he could not (told why)
public H9Mech_Eject(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_In[id])
		return 0
	climb_out(id)
	return g_In[id] ? -1 : 1
}

forget(id)
{
	g_MKey[id][0] = 0
	g_In[id] = 0
	g_StowN[id] = 0
	g_KeptN[id] = 0
	g_Bound[id] = false
	g_MenuRec[id] = 0
	g_HintRec[id] = 0
	g_WasStunt[id] = false
	g_WasAir[id] = false
	g_StuntAir[id] = false
	g_Flip[id] = false
	g_FallZ[id] = 0.0
	g_HumMine[id] = 0
	g_Repairing[id] = 0
	g_Held[id] = 0
	g_Resume[id] = false
	g_CmdAt[id] = get_gametime()
	remove_task(MX_TASK_AFTER + id)
}

public EventReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id >= 1 && id <= MAX_PLAYERS && is_user_connected(id) && !is_user_bot(id))
		ARP_GetUserKey(id,g_MKey[id],charsmax(g_MKey[]))

	return PLUGIN_CONTINUE
}

// ARP saves him: a pilot's mech is written where he is now
public EventSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id >= 1 && id <= MAX_PLAYERS && g_In[id] && is_user_connected(id))
	{
		rec_from_pilot(g_In[id] - 1,id)
		file_save()
	}

	return PLUGIN_CONTINUE
}

// a mech's pilot is no one to cuff, jail or search
public EventCuffed(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[0] >= 1 && Data[0] <= MAX_PLAYERS && g_In[Data[0]] && Data[2])
	{
		refuse_actor(Data[1],"Nobody cuffs a mech.")
		return PLUGIN_HANDLED
	}
	return PLUGIN_CONTINUE
}

public EventJail(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[1] >= 1 && Data[1] <= MAX_PLAYERS && g_In[Data[1]])
	{
		refuse_actor(Data[0],"A mech does not fit in a cell.")
		return PLUGIN_HANDLED
	}
	return PLUGIN_CONTINUE
}

public EventSearch(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[1] >= 1 && Data[1] <= MAX_PLAYERS && g_In[Data[1]])
	{
		refuse_actor(Data[0],"You cannot search a mech's pilot.")
		return PLUGIN_HANDLED
	}
	return PLUGIN_CONTINUE
}

// the pilot's mech in the second HUD: its name and its health, which an H9 game draws as the MECH panel with a health bar (green above half, yellow, red under a
// quarter); every other game reads the lines as text
public EventHudRender(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id < 1 || id > MAX_PLAYERS || Data[1] != HUD_SEC || !g_In[id] || !is_user_alive(id))
		return

	new r = g_In[id] - 1,kind[24],Float:hp
	kind_title(g_Kind[r],kind,23)
	pev(id,pev_health,hp)
	ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_MECH_HEAD,"%s",kind)
	ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_MECH_BAR,"Health: %d / %d",max(floatround(hp,floatround_ceil),0),floatround(full_hp()))
}

// a pilot uses no item: his hands are the mech's, and its ammunition comes from special ammunition loaded into the standing mech alone
public EventItemUse(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id >= 1 && id <= MAX_PLAYERS && g_In[id])
	{
		client_print(id,print_center,"Not while you pilot a mech.")
		return PLUGIN_HANDLED
	}
	return PLUGIN_CONTINUE
}

refuse_actor(id,const text[])
{
	if(id >= 1 && id <= MAX_PLAYERS && is_user_connected(id))
		ARP_ClientPrint(id,"%s",text)
}

// ---------------------------------------------------------------------------------------------------------------------- the other plugins

bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))

	return equal(status,"running") || equal(status,"debug")
}

bool:restrained(id)
{
	if(!runs("ARP_JailMod.amxx") || callfunc_begin("H9_Restrained","ARP_JailMod.amxx") != 1)
		return false
	callfunc_push_int(id)

	return callfunc_end() > 0
}

// in the owner's squad, or tagged in one group with him (ARP_H9Tags)
bool:in_squad(id,const key[])
{
	if(!key[0] || !runs("ARP_H9Tags.amxx") || callfunc_begin("H9Tags_InSquad","ARP_H9Tags.amxx") != 1)
		return false
	callfunc_push_int(id)
	callfunc_push_str(key,false)

	return callfunc_end() > 0
}

// the gear he has equipped, before it goes out of his hands: the one in them first
gear_note(id)
{
	g_GearOnN[id] = 0
	if(!runs("ARP_Inventory.amxx") || callfunc_begin("H9Inv_GearOn","ARP_Inventory.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_array(g_GearOn[id],MX_GEAR,true)
	callfunc_push_int(MX_GEAR)
	g_GearOnN[id] = clamp(callfunc_end(),0,MX_GEAR)

	new dummy,hand = ts_getuserwpn(id,dummy,dummy,dummy,dummy)
	for(new e = 1;e < g_GearOnN[id] && hand > 0;e++)
	{
		if(!runs("ARP_TS.amxx") || callfunc_begin("H9_WeaponOfItem","ARP_TS.amxx") != 1)
			return
		callfunc_push_int(g_GearOn[id][e])
		if(callfunc_end() != hand)
			continue
		new first = g_GearOn[id][0]
		g_GearOn[id][0] = g_GearOn[id][e]
		g_GearOn[id][e] = first
		return
	}
}

// msscript's gear: free 0 takes what is equipped out of his hands and lets nothing be equipped (and no weapon of his become gear); 1 lets go again
gear_free(id,free)
{
	if(!cvar_exists("msscript_gear_got") || !cvar_exists("arp_h9_gear_on") || !get_cvar_num("arp_h9_gear_on"))
		return

	server_cmd("msscript_gear_free %d %d",id,free)
	server_exec()
}

// ts_matchmode plays a machine's clang and its death on this map itself (its roleplay sounds)
bool:tsm_rp_sounds()
{
	if(!runs("ts_matchmode.amxx") || get_cvar_num("tsm_enabled") || !cvar_exists("tsm_rp_sounds") || !get_cvar_num("tsm_rp_sounds"))
		return false

	return equali(g_Map,"rp_",3) || equali(g_Map,"tsrp_",5) || containi(g_Map,"_rp_") != -1 || containi(g_Map,"_tsrp_") != -1
}

// The side a player stands on: ARP_H9_SideOf while team play runs; without it the rule of his job's letters, his faction, else the Proletarians' (ARP_H9Turrets')
side_of(id)
{
	new side = ARP_H9_SideOf(id)
	if(side)
		return side
	if(is_user_bot(id))
		return pev(id,pev_team)

	new letters[JOB_ACCESSES + 1],access = ARP_GetUserAccess(id),msr
	get_cvar_string(g_PoliceAccessCvar,letters,JOB_ACCESSES)
	msr = ARP_AccessToInt(letters)
	get_cvar_string("arp_medical_access",letters,JOB_ACCESSES)
	msr |= ARP_AccessToInt(letters)
	copy(letters,JOB_ACCESSES,"g")
	msr |= ARP_AccessToInt(letters)
	if(access & msr)
		return ARP_H9_TEAM_MSR

	get_cvar_string("arp_h9_insurgent_access",letters,JOB_ACCESSES)
	if(access & ARP_AccessToInt(letters))
		return ARP_H9_TEAM_INSURRECTION

	new faction = ARP_H9_FactionOf(id)

	return faction ? ARP_H9_SIDE_BASE + faction : ARP_H9_TEAM_PROLETARIAN
}

// a side that has members to pilot a mech: the Republic, the Insurrection, a player-made faction
bool:faction_side(side)
	return side == ARP_H9_TEAM_MSR || side == ARP_H9_TEAM_INSURRECTION || side > ARP_H9_SIDE_BASE

bool:may_pilot(id,r)
{
	if(is_user_bot(id))
		return false
	if(abandoned(r))
		return true
	if(g_MKey[id][0] && equal(g_MKey[id],g_OKey[r]))
		return true

	new side = g_Kind[r] != KIND_FREE ? g_Kind[r] : g_FSide[r]
	if(side && faction_side(side) && side_of(id) == side)
		return true

	return in_squad(id,g_OKey[r])
}

bool:is_owner(id,r)
	return g_MKey[id][0] && equal(g_MKey[id],g_OKey[r])

// its owner was killed for good: nobody's
bool:abandoned(r)
	return !g_OKey[r][0]

// ARP_H9Central (callfunc): the character of this key is dead for good, and his mechs are abandoned. The players near each are told. Returns how many
public H9Mech_OwnerGone(const key[])
{
	new n,Float:at[3],Float:p[3]
	for(new r;r < MX_MAX;r++)
	{
		if(!g_Used[r] || !key[0] || !equal(g_OKey[r],key))
			continue

		log_amx("[ARP] mech %d of %s is abandoned: its owner is dead for good",g_Num[r],g_OName[r])
		g_OKey[r][0] = 0
		g_OName[r][0] = 0
		g_FSide[r] = 0
		n++

		if(g_Pilot[r] && is_user_connected(g_Pilot[r]))
			pev(g_Pilot[r],pev_origin,at)
		else if(g_Ent[r] && pev_valid(g_Ent[r]))
			pev(g_Ent[r],pev_origin,at)
		else
			at = g_Org[r]
		for(new id = 1;id <= MAX_PLAYERS;id++)
		{
			if(!is_user_connected(id) || is_user_bot(id))
				continue
			pev(id,pev_origin,p)
			if(get_distance_f(p,at) <= 800.0)
				h9vgui_notice(id,"mech.note",H9V_NOTICE_BANNER,"This mech has no owner now.",4.0,0.5,255,190,120,-1.0,0.45)
		}
	}
	if(n)
	{
		g_Dirty = true
		file_save()
	}
	return n
}

// ---------------------------------------------------------------------------------------------------------------------- a ship that leaves (ARP_H9Ships)
//
// A mech belongs to no ship: it is kept by map and place. ARP_H9Ships calls H9Mech_ShipGoes as a ship leaves its bay or open space, whichever way (stashed,
// recalled, impounded, cleared, stashed for room or for an owner who is away, scuttled, gone to another server), with the ship's bounds, its entity and its bay:
// a mech that stands on its deck would be left where the deck was. It is set down on the bay's pad beside the ship, on the free spot nearest to it (as
// h9_subbsp.cpp's MoveOff puts players off a ship), else beside a spawn point, with all it has (owner, health, ammunition, its bay, its side), and its owner is
// told. A pilot is a player: no ship leaves with him aboard (h9_ship_launch), and a clear puts him onto the pad in his mech with everybody else.

#define MX_PAD_SPOTS 400

// a standing mech fits here, on a floor that is not the ship's (ship: its entity; what it placed has euser4 the ship). at: where it stands then
bool:pad_ok(ent,ship,Float:at[3])
{
	new tr = create_tr2(),bool:ok,Float:part,Float:down[3],Float:normal[3]
	engfunc(EngFunc_TraceHull,at,at,DONT_IGNORE_MONSTERS,HULL_HUMAN,ent,tr)
	ok = !get_tr2(tr,TR_StartSolid) && !get_tr2(tr,TR_AllSolid)
	if(ok)
	{
		down[0] = at[0]
		down[1] = at[1]
		down[2] = at[2] - 64.0
		engfunc(EngFunc_TraceHull,at,down,IGNORE_MONSTERS,HULL_HUMAN,ent,tr)
		get_tr2(tr,TR_flFraction,part)
		get_tr2(tr,TR_vecPlaneNormal,normal)
		new hit = get_tr2(tr,TR_pHit)
		ok = part < 1.0 && normal[2] >= 0.7
		if(ok && hit > 0 && pev_valid(hit))
			ok = !(pev(hit,pev_flags) & FL_KILLME) && (ship <= 0 || (hit != ship && pev(hit,pev_euser4) != ship))
		if(ok)
		{
			get_tr2(tr,TR_vecEndPos,at)
			at[2] += 1.0
		}
	}
	free_tr2(tr)

	return ok
}

// where a mech that stood aboard goes: the free spot of the pad, outside the ship, nearest to it (1), else beside a spawn point (2); 0 nowhere
ship_spot(r,const Float:lo[3],const Float:hi[3],ship,dock,Float:to[3])
{
	static Float:spot[MX_PAD_SPOTS][3],Float:dist[MX_PAD_SPOTS]
	new ent = g_Ent[r],Float:from[3],Float:mid[3],Float:size[3],Float:half[2],n
	pev(ent,pev_origin,from)
	if(dock > 0 && pev_valid(dock))
	{
		pev(dock,pev_origin,mid)
		pev(dock,pev_vuser1,size)
	}
	else
	{
		mid[0] = (lo[0] + hi[0]) * 0.5
		mid[1] = (lo[1] + hi[1]) * 0.5
		mid[2] = lo[2]
	}
	for(new k;k < 2;k++)
		half[k] = size[0] > 0.0 && size[1] > 0.0 ? size[k] * 0.5 : (hi[k] - lo[k]) * 0.5 + 256.0

	// the pad in steps of 48 units (wider on a pad too large for MX_PAD_SPOTS), and not within 40 units of the ship
	new Float:step = 48.0
	while(((half[0] * 2.0 - 48.0) / step + 1.0) * ((half[1] * 2.0 - 48.0) / step + 1.0) > float(MX_PAD_SPOTS))
		step += 16.0
	for(new Float:dx = 24.0 - half[0];dx <= half[0] - 24.0 && n < MX_PAD_SPOTS;dx += step)
		for(new Float:dy = 24.0 - half[1];dy <= half[1] - 24.0 && n < MX_PAD_SPOTS;dy += step)
		{
			new Float:x = mid[0] + dx,Float:y = mid[1] + dy
			if(x >= lo[0] - 40.0 && x <= hi[0] + 40.0 && y >= lo[1] - 40.0 && y <= hi[1] + 40.0)
				continue
			spot[n][0] = x
			spot[n][1] = y
			spot[n][2] = mid[2] + 37.0
			dist[n] = (x - from[0]) * (x - from[0]) + (y - from[1]) * (y - from[1])
			n++
		}
	for(new k;k < n;k++)
	{
		new best = -1
		for(new j;j < n;j++)
			if(dist[j] >= 0.0 && (best < 0 || dist[j] < dist[best]))
				best = j
		if(best < 0)
			break
		dist[best] = -1.0
		to[0] = spot[best][0]
		to[1] = spot[best][1]
		to[2] = spot[best][2]
		if(pad_ok(ent,ship,to))
			return 1
	}

	new const cls[][] = {"info_player_deathmatch","info_player_start"}
	new const Float:around[][2] = {{0.0,0.0},{40.0,0.0},{-40.0,0.0},{0.0,40.0},{0.0,-40.0},{40.0,40.0},{-40.0,-40.0},{40.0,-40.0},{-40.0,40.0}}
	for(new c;c < sizeof cls;c++)
	{
		new e = -1
		while((e = engfunc(EngFunc_FindEntityByString,e,"classname",cls[c])) > 0)
		{
			pev(e,pev_origin,mid)
			for(new k;k < sizeof around;k++)
			{
				to[0] = mid[0] + around[k][0]
				to[1] = mid[1] + around[k][1]
				to[2] = mid[2]
				if(pad_ok(ent,ship,to))
					return 2
			}
		}
	}

	return 0
}

// ARP_H9Ships (callfunc): a ship leaves (its bounds lo and hi, ship its entity, dock the entity of its bay, 0 none). The mechs that stand on it are set down beside it.
// Returns how many
public H9Mech_ShipGoes(Float:lx,Float:ly,Float:lz,Float:hx,Float:hy,Float:hz,ship,dock,bay,const name[])
{
	if(!get_pcvar_num(p_On))
		return 0

	new Float:lo[3],Float:hi[3],Float:o[3],Float:to[3],moved,text[192]
	lo[0] = lx
	lo[1] = ly
	lo[2] = lz
	hi[0] = hx
	hi[1] = hy
	hi[2] = hz
	for(new r;r < MX_MAX;r++)
	{
		new ent = g_Ent[r]
		if(!g_Used[r] || g_Pilot[r] || !ent || !is_mech_ent(ent))
			continue
		pev(ent,pev_origin,o)
		new on = pev(ent,pev_groundentity)
		new bool:aboard = o[0] >= lo[0] && o[0] <= hi[0] && o[1] >= lo[1] && o[1] <= hi[1] && o[2] >= lo[2] && o[2] <= hi[2]
		if(!aboard && ship > 0 && on > 0 && pev_valid(on))
			aboard = on == ship || pev(on,pev_euser4) == ship
		if(!aboard)
			continue

		new where = ship_spot(r,lo,hi,ship,dock,to)
		if(!where)
		{
			log_amx("[ARP] mech %d stood aboard %s as it left Bay %d, and no place was found for it: it stays at %.0f %.0f %.0f",g_Num[r],name,bay,o[0],o[1],o[2])
			formatex(text,charsmax(text),"%s has left, and your mech stood aboard: no place was found to set it down, so it stays where the deck was.",name)
			owner_tell(r,text)
			continue
		}

		set_pev(ent,pev_velocity,Float:{0.0,0.0,0.0})
		set_pev(ent,pev_flags,pev(ent,pev_flags) & ~FL_ONGROUND)
		set_pev(ent,pev_groundentity,0)
		engfunc(EngFunc_SetOrigin,ent,to)
		g_Org[r] = to
		if(g_RepBy[r])
			rep_stop(r,"The mech was moved^nNothing was paid")
		// a silent pilot held out of it is not put back where it stood
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(g_Held[id] == r + 1)
				g_HeldOk[id] = false
		g_Dirty = true
		moved++

		log_amx("[ARP] mech %d stood aboard %s as it left Bay %d: set down %s at %.0f %.0f %.0f",g_Num[r],name,bay,where == 1 ? "on the pad" : "beside a spawn point",to[0],to[1],to[2])
		if(where == 1)
			formatex(text,charsmax(text),"%s has left Bay %d. Your mech stood aboard: it stands on the pad beside the bay now.",name,bay)
		else
			formatex(text,charsmax(text),"%s has left. Your mech stood aboard: it was set down beside a spawn point of this map.",name)
		owner_tell(r,text)
	}
	if(moved)
		file_save()

	return moved
}

// ---------------------------------------------------------------------------------------------------------------------- the records

rec_new()
{
	for(new r;r < MX_MAX;r++)
		if(!g_Used[r])
			return r
	return -1
}

rec_free(r)
{
	if(g_RepBy[r])
		rep_stop(r,"The mech is gone^nNothing was paid")
	held_drop(r)
	if(g_Ent[r] && pev_valid(g_Ent[r]))
		ent_gone(g_Ent[r])
	g_Ent[r] = 0
	g_Pilot[r] = 0
	g_Used[r] = false
	g_Dirty = true
}

Float:full_hp()
	return floatmax(get_pcvar_float(p_Health),1.0)

kind_model(kind,out[],len)
{
	get_pcvar_string(kind == KIND_MSR ? p_ModelMsr : (kind == KIND_INS ? p_ModelIns : p_ModelFree),out,len)
	if(!out[0])
		copy(out,len,kind == KIND_MSR ? "mech_msr_bot" : (kind == KIND_INS ? "mech_ins_bot" : "mech_bm_bot"))
}

kind_name(kind,out[],len)
	copy(out,len,kind == KIND_MSR ? "Republic" : (kind == KIND_INS ? "Insurrection" : "no side"))

// what players read: the item's own name
kind_title(kind,out[],len)
	copy(out,len,kind == KIND_MSR ? "Mech (Republic)" : (kind == KIND_INS ? "Mech (Insurrection)" : "Mech"))

// a body's health: pev with two arguments gives a float field cut to a whole number, which Float: reads as a tiny float, so it is read by reference
Float:health_of(ent)
{
	new Float:hp
	pev(ent,pev_health,hp)
	return hp
}

hp_percent(r)
	return clamp(floatround(g_Hp[r] * 100.0 / full_hp(),floatround_ceil),0,100)

// a pilot's mech as he is now: his place and facing, his health, what is in its guns
rec_from_pilot(r,id)
{
	if(r < 0 || !g_Used[r])
		return

	pev(id,pev_origin,g_Org[r])
	new Float:ang[3]
	pev(id,pev_v_angle,ang)
	g_Yaw[r] = ang[1]
	if(is_user_alive(id))
		g_Hp[r] = floatmin(floatmax(health_of(id),1.0),full_hp())

	new info[TSWS_SIZE]
	if(ts_weaponstate(id,MX_M60,info))
	{
		g_GunSet[r] = true
		for(new i;i < TSWS_SIZE;i++)
			g_Gun[r][i] = info[i]
	}
	if(ts_weaponstate(id,MX_ROCKET,info))
		g_Rockets[r] = max(info[TSWS_CLIP] + info[TSWS_RESERVE] - g_Debt[id],0)
	else if(g_GotRocket[id])
		g_Rockets[r] = 0
	g_Dirty = true
}

// ---------------------------------------------------------------------------------------------------------------------- the file

file_path(out[],len)
{
	get_datadir(out,len)
	add(out,len,"/")
	add(out,len,MX_FILE)
}

file_load()
{
	new path[128]
	file_path(path,charsmax(path))
	new fp = fopen(path,"rt")
	if(!fp)
		return

	new line[256],p[22][40],r,num
	while(!feof(fp))
	{
		line[0] = 0
		fgets(fp,line,charsmax(line))
		trim(line)
		if(!line[0] || line[0] == ';' || line[0] == '/')
			continue

		for(new i;i < sizeof p;i++)
			p[i][0] = 0
		if(parse(line,p[0],39,p[1],39,p[2],39,p[3],39,p[4],39,p[5],39,p[6],39,p[7],39,p[8],39,p[9],39,p[10],39,p[11],39,p[12],39,p[13],39,p[14],39,p[15],39,p[16],39,p[17],39,p[18],39,p[19],39,p[20],39,p[21],39) < 21)
		{
			log_amx("[ARP] %s: ^"%s^" is no mech, left out",MX_FILE,line)
			continue
		}

		num = str_to_num(p[0])
		if(num >= g_NextNum)
			g_NextNum = num + 1

		if(!equali(p[1],g_Map))
		{
			ArrayPushString(g_Other,line)
			continue
		}

		r = rec_new()
		if(r < 0)
		{
			log_amx("[ARP] %s: more than %d mechs on %s; mech %d is kept in the file but not set up",MX_FILE,MX_MAX,g_Map,num)
			ArrayPushString(g_Other,line)
			continue
		}

		g_Used[r] = true
		g_Num[r] = num
		g_Ent[r] = 0
		g_Pilot[r] = 0
		g_Org[r][0] = str_to_float(p[2])
		g_Org[r][1] = str_to_float(p[3])
		g_Org[r][2] = str_to_float(p[4])
		g_Yaw[r] = str_to_float(p[5])
		g_Hp[r] = floatmin(floatmax(str_to_float(p[6]),1.0),full_hp())
		g_Kind[r] = clamp(str_to_num(p[7]),KIND_FREE,KIND_INS)
		g_FSide[r] = str_to_num(p[8])
		g_GunSet[r] = str_to_num(p[9]) != 0
		for(new i;i < TSWS_SIZE;i++)
			g_Gun[r][i] = str_to_num(p[10 + i])
		g_Bay[r] = max(str_to_num(p[18]),0)
		g_Rockets[r] = max(str_to_num(p[19]),0)
		copy(g_OKey[r],35,equal(p[20],"-") ? "" : p[20])
		copy(g_OName[r],32,equal(p[21],"-") ? "" : p[21])
		g_HurtAt[r] = 0.0
	}
	fclose(fp)
}

file_save()
{
	new path[128],tmp[136]
	file_path(path,charsmax(path))
	formatex(tmp,charsmax(tmp),"%s.tmp",path)

	new fp = fopen(tmp,"wt")
	if(!fp)
	{
		log_amx("[ARP] %s could not be written",tmp)
		return
	}

	fputs(fp,"; ARP_H9Mech (docs\ARP_MECH.txt): number map x y z yaw health kind side gunset m60[8] bay rockets ^"owner key^" ^"owner name^"^n")
	new line[256]
	for(new i;i < ArraySize(g_Other);i++)
	{
		ArrayGetString(g_Other,i,line,charsmax(line))
		fprintf(fp,"%s^n",line)
	}

	new name[33]
	for(new r;r < MX_MAX;r++)
	{
		if(!g_Used[r])
			continue

		copy(name,32,g_OName[r][0] ? g_OName[r] : "-")
		replace_all(name,32,"^"","'")
		fprintf(fp,"%d %s %.1f %.1f %.1f %.1f %.1f %d %d %d %d %d %d %d %d %d %d %d %d %d ^"%s^" ^"%s^"^n",g_Num[r],g_Map,g_Org[r][0],g_Org[r][1],g_Org[r][2],g_Yaw[r],g_Hp[r],
			g_Kind[r],g_FSide[r],g_GunSet[r] ? 1 : 0,g_Gun[r][0],g_Gun[r][1],g_Gun[r][2],g_Gun[r][3],g_Gun[r][4],g_Gun[r][5],g_Gun[r][6],g_Gun[r][7],
			g_Bay[r],g_Rockets[r],g_OKey[r][0] ? g_OKey[r] : "-",name)
	}
	fclose(fp)

	delete_file(path)
	if(!rename_file(tmp,path,1))
		log_amx("[ARP] %s could not take the place of %s",tmp,path)

	g_Dirty = false
	g_SavedAt = get_gametime()
}

bool:mx_any_pilot()
{
	for(new r;r < MX_MAX;r++)
		if(g_Used[r] && g_Pilot[r])
			return true
	return false
}

// ---------------------------------------------------------------------------------------------------------------------- the wait after a loss

cd_path(out[],len)
{
	get_datadir(out,len)
	add(out,len,"/")
	add(out,len,MX_CD_FILE)
}

// "<key>" <until>, a line each; what has run out is left out
cd_load()
{
	new path[128],line[96],key[40],num[16],now = get_systime()
	cd_path(path,charsmax(path))
	new fp = fopen(path,"rt")
	if(!fp)
		return
	while(!feof(fp))
	{
		line[0] = 0
		fgets(fp,line,charsmax(line))
		trim(line)
		key[0] = 0
		num[0] = 0
		if(parse(line,key,charsmax(key),num,charsmax(num)) < 2 || str_to_num(num) <= now)
			continue
		ArrayPushString(g_CdKey,key)
		ArrayPushCell(g_CdUntil,str_to_num(num))
	}
	fclose(fp)
}

cd_save()
{
	new path[128],key[36],now = get_systime()
	cd_path(path,charsmax(path))
	new fp = fopen(path,"wt")
	if(!fp)
		return
	for(new i;i < ArraySize(g_CdKey);i++)
	{
		if(ArrayGetCell(g_CdUntil,i) <= now)
			continue
		ArrayGetString(g_CdKey,i,key,charsmax(key))
		fprintf(fp,"^"%s^" %d^n",key,ArrayGetCell(g_CdUntil,i))
	}
	fclose(fp)
}

// his mech was destroyed: he waits arp_h9_mech_cooldown seconds
cd_set(const key[])
{
	new secs = max(get_pcvar_num(p_Cooldown),0)
	if(!key[0] || !secs)
		return

	new have[36],until = get_systime() + secs
	for(new i;i < ArraySize(g_CdKey);i++)
	{
		ArrayGetString(g_CdKey,i,have,charsmax(have))
		if(equal(have,key))
		{
			ArraySetCell(g_CdUntil,i,until)
			cd_save()
			return
		}
	}
	ArrayPushString(g_CdKey,key)
	ArrayPushCell(g_CdUntil,until)
	cd_save()
}

// the seconds he still waits, 0 none
cd_left(const key[])
{
	new have[36],now = get_systime()
	for(new i;i < ArraySize(g_CdKey);i++)
	{
		ArrayGetString(g_CdKey,i,have,charsmax(have))
		if(equal(have,key))
			return max(ArrayGetCell(g_CdUntil,i) - now,0)
	}
	return 0
}

// ---------------------------------------------------------------------------------------------------------------------- the standing mech

public SpawnAll()
{
	if(!get_pcvar_num(p_On))
		return

	for(new r;r < MX_MAX;r++)
		if(g_Used[r] && !g_Pilot[r] && !g_Ent[r])
			ent_make(r)
}

bool:is_mech_ent(ent)
	return ent > MAX_PLAYERS && pev_valid(ent) && pev(ent,pev_iuser2) == MX_MAGIC

rec_of_ent(ent)
{
	if(!is_mech_ent(ent))
		return -1
	new r = pev(ent,pev_iuser1)
	return r >= 0 && r < MX_MAX && g_Used[r] && g_Ent[r] == ent ? r : -1
}

ent_make(r)
{
	new model[32],path[96]
	kind_model(g_Kind[r],model,31)
	formatex(path,95,"models/player/%s/%s.mdl",model,model)
	if(!file_exists(path,true))
		return 0

	new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
	if(!pev_valid(ent))
		return 0

	set_pev(ent,pev_classname,MX_CLASS)
	engfunc(EngFunc_SetModel,ent,path)
	engfunc(EngFunc_SetSize,ent,Float:{-16.0,-16.0,-36.0},Float:{16.0,16.0,36.0})
	set_pev(ent,pev_solid,SOLID_BBOX)
	set_pev(ent,pev_movetype,MOVETYPE_TOSS)
	engfunc(EngFunc_SetOrigin,ent,g_Org[r])

	new Float:ang[3]
	ang[1] = g_Yaw[r]
	set_pev(ent,pev_angles,ang)

	set_pev(ent,pev_takedamage,DAMAGE_YES)
	set_pev(ent,pev_health,g_Hp[r])
	set_pev(ent,pev_skin,wear_skin(g_Hp[r]))
	set_pev(ent,pev_iuser1,r)
	set_pev(ent,pev_iuser2,MX_MAGIC)

	new seq = lookup_sequence(ent,"standard_idle")
	set_pev(ent,pev_sequence,seq > 0 ? seq : 1)
	set_pev(ent,pev_frame,0.0)
	set_pev(ent,pev_framerate,1.0)
	set_pev(ent,pev_animtime,get_gametime())

	g_Ent[r] = ent
	return ent
}

ent_gone(ent)
{
	set_pev(ent,pev_iuser2,0)
	set_pev(ent,pev_takedamage,DAMAGE_NO)
	set_pev(ent,pev_solid,SOLID_NOT)
	set_pev(ent,pev_effects,pev(ent,pev_effects) | EF_NODRAW)
	set_pev(ent,pev_flags,pev(ent,pev_flags) | FL_KILLME)
}

// a shot of the laser rifle (40) or the red laser MG42 (42): arp_h9_mech_laser_mult, as ts_matchmode's mech_laser_factor tells them (the weapon in the
// shooter's hands, else the model he holds); any other hit 1.0
Float:laser_factor(inflictor,attacker,bits)
{
	new Float:mult = get_pcvar_float(p_Laser)
	if(mult == 1.0 || mult <= 0.0 || !(bits & DMG_BULLET) || inflictor != attacker || attacker < 1 || attacker > MAX_PLAYERS || !is_user_connected(attacker))
		return 1.0
	new clip,spare,mode,extra,held = ts_getuserwpn(attacker,clip,spare,mode,extra)
	if(held == 40 || held == 42)
		return mult
	new model[48]
	pev(attacker,pev_weaponmodel2,model,charsmax(model))
	return containi(model,"laserrifle") != -1 || containi(model,"mg42") != -1 ? mult : 1.0
}

// a hit on a standing mech: its health, the sparks and the clang. At 0 it explodes
public MechHurt(ent,inflictor,attacker,Float:damage,bits)
{
	if(!is_mech_ent(ent))
		return HAM_IGNORED

	new r = rec_of_ent(ent)
	if(r < 0 || damage <= 0.0)
		return HAM_SUPERCEDE

	g_Hp[r] -= damage * laser_factor(inflictor,attacker,bits) * floatmax(get_pcvar_float(p_Resist),0.0)
	g_HurtAt[r] = get_gametime()
	if(g_RepBy[r])
		rep_stop(r,"The mech was hit^nNothing was paid")
	g_Dirty = true
	set_pev(ent,pev_health,floatmax(g_Hp[r],0.0))
	hit_sound(ent)

	if(g_Hp[r] <= 0.0)
	{
		new Float:at[3]
		pev(ent,pev_origin,at)
		boom(at)

		new by[33]
		if(attacker >= 1 && attacker <= MAX_PLAYERS && is_user_connected(attacker))
			get_user_name(attacker,by,32)
		log_amx("[ARP] mech %d of %s destroyed on %s%s%s",g_Num[r],g_OName[r],g_Map,by[0] ? " by " : "",by)
		owner_tell(r,"Your mech was destroyed.")
		cd_set(g_OKey[r])
		rec_free(r)
		file_save()
	}

	return HAM_SUPERCEDE
}

public MechTraced(ent,attacker,Float:damage,Float:dir[3],tr,bits)
{
	if(!is_mech_ent(ent) || !g_SprSpark)
		return HAM_IGNORED

	new Float:end[3]
	get_tr2(tr,TR_vecEndPos,end)
	message_begin_f(MSG_PVS,SVC_TEMPENTITY,end)
	write_byte(TE_SPARKS)
	write_coord_f(end[0])
	write_coord_f(end[1])
	write_coord_f(end[2])
	message_end()

	return HAM_IGNORED
}

hit_sound(ent)
{
	new pick[sizeof g_HitSnd],n
	for(new i;i < sizeof g_HitSnd;i++)
		if(g_HitOk[i])
			pick[n++] = i
	if(n)
		emit_sound(ent,CHAN_ITEM,g_HitSnd[pick[random(n)]],1.0,ATTN_NORM,0,random_num(90,110))
}

// a mech's explosion: the sprite, the boom with the power-down under it, and its metal debris
boom(const Float:at[3])
{
	if(g_SprBoom)
	{
		message_begin_f(MSG_BROADCAST,SVC_TEMPENTITY,at)
		write_byte(TE_EXPLOSION)
		write_coord_f(at[0])
		write_coord_f(at[1])
		write_coord_f(at[2] + 16.0)
		write_short(g_SprBoom)
		write_byte(25)
		write_byte(20)
		write_byte(TE_EXPLFLAG_NOSOUND)
		message_end()
	}
	if(g_MdlGibs)
	{
		message_begin_f(MSG_PVS,SVC_TEMPENTITY,at)
		write_byte(TE_BREAKMODEL)
		write_coord_f(at[0])
		write_coord_f(at[1])
		write_coord_f(at[2])
		write_coord(32)
		write_coord(32)
		write_coord(64)
		write_coord(0)
		write_coord(0)
		write_coord(120)
		write_byte(20)
		write_short(g_MdlGibs)
		write_byte(14)
		write_byte(40)
		write_byte(0x02)
		message_end()
	}

	// the sounds from a short-lived spot: the mech is gone, or its pilot is dead
	new spot = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
	if(pev_valid(spot))
	{
		engfunc(EngFunc_SetOrigin,spot,at)
		if(g_SndBoom)
			emit_sound(spot,CHAN_AUTO,SND_BOOM,1.0,ATTN_NORM,0,PITCH_NORM)
		if(g_SndDown)
			emit_sound(spot,CHAN_ITEM,SND_DOWN,1.0,ATTN_NORM,0,PITCH_NORM)
		set_pev(spot,pev_iuser2,MX_MAGIC + 1)
		set_task(4.0,"SpotGone",spot)
	}
}

// the spot the explosion was heard from goes once its sounds have played
public SpotGone(spot)
	if(pev_valid(spot) && pev(spot,pev_iuser2) == MX_MAGIC + 1)
		set_pev(spot,pev_flags,pev(spot,pev_flags) | FL_KILLME)

owner_tell(r,const text[])
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id) && is_owner(id,r) && g_In[id] != r + 1)
		{
			ARP_ClientPrint(id,"%s",text)
			h9vgui_notice(id,"mech.note",H9V_NOTICE_BANNER,text,4.0,0.5,255,90,90,-1.0,0.45)
		}
}

// ---------------------------------------------------------------------------------------------------------------------- the item and the sales

public MechItem(id,item)
{
	if(!get_pcvar_num(p_On) || !is_user_alive(id))
		return

	new kn = kn_of(item)
	if(kn < 0)
		return
	new kind = g_KKind[kn]
	if(g_In[id])
	{
		say_red(id,"You are in a mech already.")
		return
	}
	if(!g_MKey[id][0])
	{
		ARP_ClientPrint(id,"Your character is not loaded yet.")
		return
	}
	// a side's mech: its members alone set it down
	if(kind != KIND_FREE && side_of(id) != kind)
	{
		say_red(id,"You aren't trained in how to use this.")
		return
	}
	new left = cd_left(g_MKey[id])
	if(left > 0)
	{
		new text[96]
		formatex(text,95,"Your last mech was destroyed^nWait %d:%02d before you set down another",left / 60,left % 60)
		say_red(id,text)
		ARP_ClientPrint(id,"Your last mech was destroyed: wait %d:%02d before you set down another.",left / 60,left % 60)
		return
	}
	if(!(pev(id,pev_flags) & FL_ONGROUND))
	{
		ARP_ClientPrint(id,"Stand on the ground to set a mech down.")
		return
	}

	new r = rec_new()
	if(r < 0)
	{
		ARP_ClientPrint(id,"There is no room for another mech on this map.")
		return
	}

	new Float:spot[3]
	if(!deploy_spot(id,spot))
	{
		ARP_ClientPrint(id,"There is no room in front of you for a mech: it needs the space of a standing player, on the ground.")
		return
	}

	new Float:ang[3]
	pev(id,pev_v_angle,ang)

	g_Used[r] = true
	g_Num[r] = g_NextNum++
	g_Ent[r] = 0
	g_Pilot[r] = 0
	g_Org[r][0] = spot[0]
	g_Org[r][1] = spot[1]
	g_Org[r][2] = spot[2] + 1.0
	g_Yaw[r] = ang[1]
	g_Hp[r] = full_hp()
	g_Kind[r] = kind
	g_FSide[r] = 0
	if(kind == KIND_FREE)
	{
		new side = side_of(id)
		g_FSide[r] = faction_side(side) ? side : 0
	}
	mech_load(r,g_KRounds[kn],g_KRounds[kn] < 0 ? -1 : g_KRockets[kn])
	copy(g_OKey[r],35,g_MKey[id])
	get_user_name(id,g_OName[r],32)
	g_HurtAt[r] = 0.0

	if(!ent_make(r))
	{
		g_Used[r] = false
		ARP_ClientPrint(id,"The mech's model is not installed on this server.")
		return
	}

	ARP_SetUserItemNum(id,item,max(ARP_GetUserItemNum(id,item) - 1,0))
	g_Dirty = true
	file_save()
	ARP_SaveUser(id)

	ARP_ClientPrint(id,"Your mech stands. E on it opens its menu; it stays here until you pack it up again.")
	h9vgui_notice(id,"mech.note",H9V_NOTICE_BANNER,"Your mech stands^nE on it opens its menu",4.0,0.5,150,220,150,-1.0,0.45)
}

// the place in front of him where a standing player would fit, on the ground and in his sight
bool:deploy_spot(id,Float:out[3])
{
	new Float:from[3],Float:ang[3],Float:eye[3]
	pev(id,pev_origin,from)
	pev(id,pev_v_angle,ang)
	pev(id,pev_view_ofs,eye)
	eye[0] += from[0]
	eye[1] += from[1]
	eye[2] += from[2]

	for(new Float:dist = 72.0;dist <= 120.0;dist += 24.0)
	{
		out[0] = from[0] + floatcos(ang[1],degrees) * dist
		out[1] = from[1] + floatsin(ang[1],degrees) * dist
		out[2] = from[2]
		if(stand_ok(id,out,eye))
			return true
	}
	return false
}

// a standing player's hull fits there, there is ground under it, and it is in sight from `from`
bool:stand_ok(skip,Float:at[3],const Float:from[3])
{
	new tr = create_tr2(),bool:ok,Float:part,Float:down[3]
	engfunc(EngFunc_TraceHull,at,at,DONT_IGNORE_MONSTERS,HULL_HUMAN,skip,tr)
	ok = !get_tr2(tr,TR_StartSolid) && !get_tr2(tr,TR_AllSolid)
	if(ok)
	{
		engfunc(EngFunc_TraceLine,from,at,IGNORE_MONSTERS,skip,tr)
		get_tr2(tr,TR_flFraction,part)
		ok = part >= 1.0
	}
	if(ok)
	{
		down[0] = at[0]
		down[1] = at[1]
		down[2] = at[2] - 64.0
		engfunc(EngFunc_TraceHull,at,down,IGNORE_MONSTERS,HULL_HUMAN,skip,tr)
		get_tr2(tr,TR_flFraction,part)
		ok = part < 1.0
		if(ok)
			get_tr2(tr,TR_vecEndPos,at)
	}
	free_tr2(tr)

	return ok
}

// a sale: paid from the wallet, then the bank; the item is his. 1 when he has it
bool:sell(id,kind,cost)
{
	if(!g_Item[kind])
	{
		ARP_ClientPrint(id,"Mechs are not sold now.")
		return false
	}

	new wallet = ARP_GetUserWallet(id),bank = ARP_GetUserBank(id),cash = min(cost,max(wallet,0))
	if(cost - cash > max(bank,0))
	{
		ARP_ClientPrint(id,"You do not have the $%d that it costs.",cost)
		return false
	}
	if(ARP_InvRoom(id,g_Item[kind],1) < 1)
	{
		ARP_ClientPrint(id,"Your inventory is full.")
		return false
	}

	ARP_SetUserItemNum(id,g_Item[kind],ARP_GetUserItemNum(id,g_Item[kind]) + 1)
	if(cash)
		ARP_SetUserWallet(id,wallet - cash)
	if(cost > cash)
		ARP_SetUserBank(id,bank - (cost - cash))
	ARP_SaveUser(id)

	new name[33]
	ARP_GetItemName(g_Item[kind],name,32)
	ARP_ClientPrint(id,"You have purchased a %s. Use it to set it down; E on it opens its menu.",name)

	return true
}

// ARP_NPCs (callfunc): what a mech costs at a recruiter's; -1: none is sold
public H9Mech_Price()
	return get_pcvar_num(p_On) && g_Item[KIND_MSR] ? max(get_pcvar_num(p_Price),0) : -1

// ARP_NPCs (callfunc): a member asks the recruiter of a side (1 the Republic, 2 the Insurrection) for one
public H9Mech_Buy(id,office)
{
	if(H9Mech_Price() < 0 || (office != KIND_MSR && office != KIND_INS))
	{
		ARP_ClientPrint(id,"Mechs are not sold now.")
		return 0
	}
	if(side_of(id) != office)
	{
		ARP_ClientPrint(id,"Mechs are for members. Join first.")
		h9vgui_notice(id,"arp.recruit",H9V_NOTICE_BANNER,"Mechs are for members. Join first.",4.0,0.5,255,190,120,-1.0,0.45)
		return 0
	}

	return sell(id,office,H9Mech_Price()) ? 1 : 0
}

// ARP_NPCs (callfunc): what a Mech of no side costs at this NPC; -1 when he sells none (not one of arp_h9_mech_dealers)
public H9Mech_DealerPrice(id,ent)
{
	#pragma unused id

	if(!get_pcvar_num(p_On) || !g_Item[KIND_FREE] || !pev_valid(ent))
		return -1

	new name[33],dealers[64]
	get_pcvar_string(p_Dealers,dealers,63)
	pev(ent,pev_noise1,name,32)

	return dealers[0] && name[0] && containi(name,dealers) != -1 ? max(get_pcvar_num(p_PriceBm),0) : -1
}

public H9Mech_DealerBuy(id,ent)
{
	new cost = H9Mech_DealerPrice(id,ent)
	if(cost < 0)
	{
		ARP_ClientPrint(id,"Mechs are not sold here.")
		return 0
	}

	return sell(id,KIND_FREE,cost) ? 1 : 0
}

// ARP_NPCs (callfunc): what a dealer of arp_h9_mech_dealers pays for a packed mech of his: the plain Mech first, then a side's; -1 for none
public H9Mech_DealerOffer(id,ent)
{
	new kind = sell_kind(id,ent)
	return kind < 0 ? -1 : sell_price(kind)
}

public H9Mech_DealerSell(id,ent)
{
	new kind = sell_kind(id,ent)
	if(kind < 0)
	{
		ARP_ClientPrint(id,"You have no packed mech to sell here.")
		return 0
	}
	new price = sell_price(kind),name[33],item = g_SellItem
	ARP_GetItemName(item,name,32)
	ARP_SetUserItemNum(id,item,ARP_GetUserItemNum(id,item) - 1)
	ARP_SetUserWallet(id,ARP_GetUserWallet(id) + price)
	ARP_SaveUser(id)
	ARP_ClientPrint(id,"You sold your %s for $%d.",name,price)
	return 1
}

// the mech item he sells: any of his, full or packed with less, the plain Mech's first (the kind, -1 none); g_SellItem is the item
sell_kind(id,ent)
{
	g_SellItem = 0
	if(H9Mech_DealerPrice(id,ent) < 0)
		return -1
	static const order[] = {KIND_FREE,KIND_MSR,KIND_INS}
	for(new i;i < sizeof order;i++)
		for(new k;k < g_KN;k++)
			if(g_KKind[k] == order[i] && ARP_GetUserItemNum(id,g_KItem[k]) > 0)
			{
				g_SellItem = g_KItem[k]
				return order[i]
			}
	return -1
}

sell_price(kind)
	return max(get_pcvar_num(kind == KIND_FREE ? p_BuyBackBm : p_BuyBack),0)

// ARP_H9Guns (callfunc): he pilots a mech, and what he carries is the mech's
public H9Mech_Piloting(id)
	return id >= 1 && id <= MAX_PLAYERS && g_In[id] ? 1 : 0

// ---------------------------------------------------------------------------------------------------------------------- the menu

say_red(id,const text[])
	h9vgui_notice(id,"mech.note",H9V_NOTICE_BANNER,text,3.5,0.5,255,64,64,-1.0,0.45)

// he stands near the standing mech: within reach of its middle, and a little more
bool:near_mech(id,r)
{
	if(!g_Ent[r] || !pev_valid(g_Ent[r]))
		return false

	new Float:a[3],Float:b[3]
	pev(id,pev_origin,a)
	pev(g_Ent[r],pev_origin,b)

	return get_distance_f(a,b) <= float(max(get_pcvar_num(p_Reach),32)) + 32.0
}

bool:hp_full(r)
	return g_Hp[r] >= full_hp() - 0.5

// the mech he looks at within reach, -1 none
aimed_rec(id)
{
	new ent,body
	get_user_aiming(id,ent,body,max(get_pcvar_num(p_Reach),32))

	return rec_of_ent(ent)
}

public CmdMech(id)
{
	if(!is_user_alive(id) || !get_pcvar_num(p_On))
		return PLUGIN_HANDLED

	if(g_In[id])
		menu_pilot(id)
	else
	{
		new r = aimed_rec(id)
		if(r < 0)
			ARP_ClientPrint(id,"Look at a mech, close by, to open its menu.")
		else
			use_mech(id,r)
	}

	return PLUGIN_HANDLED
}

// E or /mech on a standing mech
use_mech(id,r)
{
	if(!may_pilot(id,r))
	{
		say_red(id,"You aren't trained in how to use this.")
		return
	}
	menu_parked(id,r)
}

menu_parked(id,r)
{
	new text[512],len,keys = MENU_KEY_0|MENU_KEY_1,kind[24],hp = hp_percent(r),bool:full = hp_full(r)
	kind_title(g_Kind[r],kind,23)
	if(abandoned(r))
		len = formatex(text,charsmax(text),"%s^n\rAbandoned: pack it to claim it^n\dHealth %d / %d (%d%%)^n^n",kind,floatround(g_Hp[r],floatround_ceil),floatround(full_hp()),hp)
	else
		len = formatex(text,charsmax(text),"%s^n\d%s's  Health %d / %d (%d%%)^n^n",kind,g_OName[r],floatround(g_Hp[r],floatround_ceil),floatround(full_hp()),hp)
	len += formatex(text[len],charsmax(text) - len,"%s1. Climb in%s^n",hp <= 25 ? "\r" : "\w",hp <= 25 ? "  badly damaged" : "")

	new price = max(get_pcvar_num(p_Repair),0)
	if(g_RepBy[r])
		len += formatex(text[len],charsmax(text) - len,"\d2. Repair  %s^n",g_RepLoad[r] ? "ammunition is being loaded" : "under way")
	else if(!full)
	{
		len += formatex(text[len],charsmax(text) - len,"\w2. Repair - $%d  %d s^n",price,max(get_pcvar_num(p_RepairTime),0))
		keys |= MENU_KEY_2
	}
	else
		len += formatex(text[len],charsmax(text) - len,"\d2. Repair  at full health^n")

	if(is_owner(id,r) || abandoned(r))
	{
		len += formatex(text[len],charsmax(text) - len,"%s3. %s%s^n",full ? "\w" : "\d",abandoned(r) ? "Pack it to claim it" : "Pack into your inventory",full ? "" : "  repair it first")
		keys |= MENU_KEY_3
	}
	else
		len += formatex(text[len],charsmax(text) - len,"\d3. Pack into your inventory  owner only^n")
	new rounds = mech_rounds(r),special = special_item(),have = special > 0 ? ARP_GetUserItemNum(id,special) : 0
	if(rounds >= full_rounds() && g_Rockets[r] >= full_rockets())
		len += formatex(text[len],charsmax(text) - len,"\d4. Load ammunition  full^n")
	else if(have < 1)
		len += formatex(text[len],charsmax(text) - len,"\d4. Load ammunition  no special ammo^n")
	else if(g_RepBy[r])
		len += formatex(text[len],charsmax(text) - len,"\d4. Load ammunition  %s^n",g_RepLoad[r] ? "under way" : "it is being repaired")
	else
	{
		len += formatex(text[len],charsmax(text) - len,"\w4. Load ammunition  %d special, %d s^n",have,max(get_pcvar_num(p_AmmoTime),0))
		keys |= MENU_KEY_4
	}
	len += formatex(text[len],charsmax(text) - len,"\d   Ammo %d / %d rounds, %d / %d rockets^n",rounds,full_rounds(),g_Rockets[r],full_rockets())
	len += formatex(text[len],charsmax(text) - len,"^n\w0. Close")

	g_MenuRec[id] = r + 1
	g_MenuNum[id] = g_Num[r]
	arpvgui_show_menu(id,keys,text,-1,g_MenuName,"mech.menu")
}

// the special ammunition of the inventory, -1 where there is none
special_item()
	return ARP_ItemByKey(MX_SPECIAL)

// "Load ammunition", its time over (rep_done): special ammunition from his inventory, one at a time, each adding its share, until the mech is full or he has none left
load_ammo(id,r)
{
	new special = special_item()
	new have = special > 0 ? ARP_GetUserItemNum(id,special) : 0
	new rounds = mech_rounds(r),room = full_rounds() - rounds,roomk = full_rockets() - g_Rockets[r]
	if(room <= 0 && roomk <= 0)
	{
		say_red(id,"The mech is full of ammunition.")
		return
	}
	if(have < 1)
	{
		say_red(id,"You have no special ammunition.")
		return
	}
	new used,addr,addk,per = max(get_pcvar_num(p_AmmoRounds),0),perk = max(get_pcvar_num(p_AmmoRockets),0)
	while(have > 0 && (room > 0 || roomk > 0) && (per > 0 || perk > 0))
	{
		new a = min(per,max(room,0)),k = min(perk,max(roomk,0))
		addr += a
		addk += k
		room -= a
		roomk -= k
		have--
		used++
	}
	ARP_SetUserItemNum(id,special,ARP_GetUserItemNum(id,special) - used)
	g_Bay[r] += addr
	g_Rockets[r] += addk
	g_Dirty = true
	file_save()
	ARP_SaveUser(id)
	ARP_ClientPrint(id,"You load the mech: %d special ammunition used, +%d rounds, +%d rockets.",used,addr,addk)
	h9vgui_notice_bar(id,"mech.repair","Ammunition loaded",1000,3.0,150,220,150,-1.0,0.3)
	if(g_LoadOk[sizeof g_LoadSnd - 1] && g_Ent[r])
		emit_sound(g_Ent[r],CHAN_ITEM,g_LoadSnd[sizeof g_LoadSnd - 1],0.9,ATTN_NORM,0,PITCH_NORM)
}

menu_pilot(id)
{
	new r = g_In[id] - 1,text[512],len,keys = MENU_KEY_0|MENU_KEY_1,info[TSWS_SIZE],rockets
	new hp = clamp(floatround(health_of(id) * 100.0 / full_hp(),floatround_ceil),0,100)
	if(ts_weaponstate(id,MX_ROCKET,info))
		rockets = max(info[TSWS_CLIP] + info[TSWS_RESERVE] - g_Debt[id],0)

	len = formatex(text,charsmax(text),"Mech: piloting^n\dHealth %d / %d (%d%%)  Rockets %d  Bay %d^n^n",floatround(health_of(id),floatround_ceil),floatround(full_hp()),hp,rockets,g_Bay[r])
	len += formatex(text[len],charsmax(text) - len,"\w1. Climb out^n")
	if(hp < 100)
		len += formatex(text[len],charsmax(text) - len,"\d   Repair: climb out, then from its menu^n")
	len += formatex(text[len],charsmax(text) - len,"^n\w0. Close")

	g_MenuRec[id] = r + 1
	g_MenuNum[id] = g_Num[r]
	arpvgui_show_menu(id,keys,text,-1,g_MenuName,"mech.menu")
}

public MenuKey(id,key)
{
	new r = g_MenuRec[id] - 1
	g_MenuRec[id] = 0
	if(key == 9 || r < 0 || !g_Used[r] || g_Num[r] != g_MenuNum[id] || !is_user_alive(id) || !get_pcvar_num(p_On))
		return PLUGIN_HANDLED

	// the pilot's menu
	if(g_In[id])
	{
		if(g_In[id] != r + 1)
			return PLUGIN_HANDLED
		if(key == 0)
			climb_out(id)
		return PLUGIN_HANDLED
	}

	// a standing mech's: still there, near him, and his to use
	if(!g_Ent[r] || g_Pilot[r] || !near_mech(id,r))
	{
		ARP_ClientPrint(id,"Stand close to the mech and look at it.")
		return PLUGIN_HANDLED
	}
	if(!may_pilot(id,r))
	{
		say_red(id,"You aren't trained in how to use this.")
		return PLUGIN_HANDLED
	}

	switch(key)
	{
		case 0: climb_in(id,r)
		case 1: rep_start(id,r)
		case 2: pack(id,r)
		case 3: rep_start(id,r,true)
	}

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- the repair

bool:can_pay(id,cost)
	return cost <= max(ARP_GetUserWallet(id),0) + max(ARP_GetUserBank(id),0)

// load: ammunition is loaded instead, and what it takes is taken when it is done
rep_start(id,r,bool:load = false)
{
	if(g_Repairing[id])
	{
		ARP_ClientPrint(id,"You are at work on a mech already.")
		return
	}
	if(g_RepBy[r])
	{
		say_red(id,"Somebody is at work on it already.")
		return
	}
	if(load)
	{
		new special = special_item()
		if(mech_rounds(r) >= full_rounds() && g_Rockets[r] >= full_rockets())
		{
			say_red(id,"The mech is full of ammunition.")
			return
		}
		if(special < 1 || ARP_GetUserItemNum(id,special) < 1)
		{
			say_red(id,"You have no special ammunition.")
			return
		}
	}
	else if(hp_full(r))
	{
		ARP_ClientPrint(id,"The mech is at full health.")
		return
	}

	new cost = max(get_pcvar_num(p_Repair),0)
	if(!load && !can_pay(id,cost))
	{
		ARP_ClientPrint(id,"Repairing the mech costs $%d, which you do not have.",cost)
		say_red(id,"You cannot pay for the repair.")
		return
	}

	new secs = clamp(get_pcvar_num(load ? p_AmmoTime : p_RepairTime),0,600)
	g_RepBy[r] = id
	g_RepLoad[r] = load
	g_Repairing[id] = r + 1
	pev(id,pev_origin,g_RepFrom[r])
	g_RepStart[r] = get_gametime()
	g_RepEnd[r] = g_RepStart[r] + float(secs)
	pev(id,pev_health,g_RepHp[r])
	g_RepLeft[r] = -1

	if(!secs)
	{
		rep_done(r)
		return
	}

	if(load)
	{
		if(g_LoadOk[0] && g_Ent[r])
			emit_sound(g_Ent[r],CHAN_ITEM,g_LoadSnd[0],0.9,ATTN_NORM,0,PITCH_NORM)
		g_LoadAt[r] = get_gametime() + 2.0
		ARP_ClientPrint(id,"You load the mech: %d seconds. The ammunition is used when it is done. Moving away, attacking or getting hurt stops it.",secs)
		rep_tick(r,get_gametime())
		return
	}

	if(g_SndHammer && g_Ent[r])
		emit_sound(g_Ent[r],CHAN_BODY,SND_HAMMER,0.6,ATTN_NORM,0,PITCH_NORM)
	ARP_ClientPrint(id,"You repair the mech: %d seconds. It costs $%d, paid when it is done. Moving away, attacking or getting hurt stops it.",secs,cost)
	rep_tick(r,get_gametime())
}

// every tick of a repair: what stops it, the bar, the sparks, the smoke and the sounds
rep_tick(r,Float:now)
{
	new id = g_RepBy[r]
	if(!is_user_alive(id))
	{
		rep_stop(r,"The work stopped^nNothing was paid")
		return
	}
	if(!g_Ent[r] || g_Pilot[r])
	{
		rep_stop(r,"The mech is not standing^nNothing was paid")
		return
	}

	new Float:at[3],Float:hp
	pev(id,pev_origin,at)
	if(get_distance_f(at,g_RepFrom[r]) > MX_REP_MOVE)
	{
		rep_stop(r,"You moved away^nNothing was paid")
		return
	}
	if(pev(id,pev_button) & (IN_ATTACK | IN_ATTACK2))
	{
		rep_stop(r,"You attacked^nNothing was paid")
		return
	}
	// msscript's monsters take health without the game's damage
	pev(id,pev_health,hp)
	if(hp < g_RepHp[r])
	{
		rep_stop(r,"You were hurt^nNothing was paid")
		return
	}
	g_RepHp[r] = hp

	if(now >= g_RepEnd[r])
	{
		rep_done(r)
		return
	}

	new left = floatround(g_RepEnd[r] - now,floatround_ceil),secs = max(floatround(g_RepEnd[r] - g_RepStart[r]),1)
	if(left != g_RepLeft[r])
	{
		g_RepLeft[r] = left
		new text[96]
		if(g_RepLoad[r])
			formatex(text,95,"Loading the mech: %d s^nAmmo %d / %d rounds, %d / %d rockets",left,mech_rounds(r),full_rounds(),g_Rockets[r],full_rockets())
		else
			formatex(text,95,"Repairing the mech: %d s^nHealth %d%%",left,hp_percent(r))
		h9vgui_notice_bar(id,"mech.repair",text,(secs - left) * 1000 / secs,1.6,200,200,120,-1.0,0.3)
	}

	// belts and clips going in, every two or three seconds: no sparks
	if(g_RepLoad[r])
	{
		if(now < g_LoadAt[r])
			return
		g_LoadAt[r] = now + random_float(1.8,3.2)
		new s = random_num(1,sizeof g_LoadSnd - 2)
		if(g_LoadOk[s])
			emit_sound(g_Ent[r],CHAN_ITEM,g_LoadSnd[s],0.9,ATTN_NORM,0,random_num(95,105))
		return
	}

	// the work on the mech: sparks at points of its body, now and then a little smoke and a sound
	new Float:org[3],Float:p[3]
	pev(g_Ent[r],pev_origin,org)
	p[0] = org[0] + random_float(-14.0,14.0)
	p[1] = org[1] + random_float(-14.0,14.0)
	p[2] = org[2] + random_float(-20.0,30.0)
	message_begin_f(MSG_PVS,SVC_TEMPENTITY,p)
	write_byte(TE_SPARKS)
	write_coord_f(p[0])
	write_coord_f(p[1])
	write_coord_f(p[2])
	message_end()
	if(!random(4))
		fx_sprite(p,g_SprSmoke,3,90)

	if(!random(2))
	{
		new pick[sizeof g_RepSnd],n
		for(new i;i < sizeof g_RepSnd;i++)
			if(g_RepOk[i])
				pick[n++] = i
		if(n)
			emit_sound(g_Ent[r],CHAN_ITEM,g_RepSnd[pick[random(n)]],0.8,ATTN_NORM,0,random_num(92,108))
	}
}

// a mech under arp_h9_mech_smoke health sparks and smokes as a badly damaged one does, standing or piloted, the more often and the thicker the less it
// has; a repair has sparks of its own and stops this while it lasts
wreck_tick(r,Float:now)
{
	new Float:under = get_pcvar_float(p_Smoke)
	if(under <= 0.0 || now < g_SmokeAt[r])
		return

	new id = g_Pilot[r],Float:hp,Float:org[3],src
	if(id)
	{
		if(!is_user_alive(id))
			return
		hp = health_of(id)
		pev(id,pev_origin,org)
		src = id
	}
	else
	{
		if(!g_Ent[r] || !pev_valid(g_Ent[r]))
			return
		hp = g_Hp[r]
		pev(g_Ent[r],pev_origin,org)
		src = g_Ent[r]
	}
	if(hp >= under || hp <= 0.0)
		return

	// from once in 0.9 seconds just under it to once in 0.3 near nothing
	new Float:hurt = 1.0 - hp / under
	g_SmokeAt[r] = now + 0.9 - 0.6 * hurt + random_float(0.0,0.2)

	new Float:p[3]
	p[0] = org[0] + random_float(-16.0,16.0)
	p[1] = org[1] + random_float(-16.0,16.0)
	p[2] = org[2] + random_float(-10.0,40.0)
	message_begin_f(MSG_PVS,SVC_TEMPENTITY,p)
	write_byte(TE_SPARKS)
	write_coord_f(p[0])
	write_coord_f(p[1])
	write_coord_f(p[2])
	message_end()
	if(!random(3))
		fx_sprite(p,g_SprSmoke,3,90)

	// black smoke rising off its back
	new Float:up[3]
	up[0] = org[0] + random_float(-8.0,8.0)
	up[1] = org[1] + random_float(-8.0,8.0)
	up[2] = org[2] + 48.0
	fx_sprite(up,g_SprBillow,6 + floatround(hurt * 6.0),120)

	// now and then the crackle of a short circuit: the welding sparks of the repair's sounds (the first five)
	if(!random(3))
	{
		new pick[5],n
		for(new i;i < 5 && i < sizeof g_RepSnd;i++)
			if(g_RepOk[i])
				pick[n++] = i
		if(n)
			emit_sound(src,CHAN_AUTO,g_RepSnd[pick[random(n)]],0.6,ATTN_NORM,0,random_num(90,110))
	}
}

// the skin for a mech's health: 0 whole, 1 damaged under arp_h9_mech_wear percent of its full health, 2 wrecked under half of that; 0 with the cvar at 0
wear_skin(Float:hp)
{
	new Float:share = get_pcvar_float(p_Wear)
	if(share <= 0.0)
		return 0
	new Float:pct = hp * 100.0 / floatmax(full_hp(),1.0)
	if(pct < share * 0.5)
		return 2
	return pct < share ? 1 : 0
}

// the skin of a mech, on the standing entity or on its pilot, when it is not the one its health asks for
wear_tick(r)
{
	new id = g_Pilot[r],ent
	new Float:hp
	if(id)
	{
		if(!is_user_alive(id))
			return
		ent = id
		hp = health_of(id)
	}
	else
	{
		if(!g_Ent[r] || !pev_valid(g_Ent[r]))
			return
		ent = g_Ent[r]
		hp = g_Hp[r]
	}
	new skin = wear_skin(hp)
	if(pev(ent,pev_skin) != skin)
		set_pev(ent,pev_skin,skin)
}

rep_quiet(r)
{
	if(g_SndHammer && g_Ent[r] && pev_valid(g_Ent[r]))
		emit_sound(g_Ent[r],CHAN_BODY,SND_HAMMER,0.0,ATTN_NORM,SND_STOP,PITCH_NORM)
}

// it stops: nothing is paid, and the mech's health is what it was
rep_stop(r,const why[])
{
	new id = g_RepBy[r]
	rep_quiet(r)
	g_RepBy[r] = 0
	if(id >= 1 && id <= MAX_PLAYERS)
	{
		g_Repairing[id] = 0
		if(why[0] && is_user_connected(id))
		{
			// the reasons are the repair's: of loading, nothing was used
			new text[96]
			copy(text,95,why)
			if(g_RepLoad[r])
				replace(text,95,"Nothing was paid","Nothing was used")
			h9vgui_notice_bar(id,"mech.repair",text,0,2.5,255,120,100,-1.0,0.3)
			ARP_ClientPrint(id,g_RepLoad[r] ? "The loading stopped. Nothing was used." : "The repair stopped. Nothing was paid.")
		}
	}
}

// done: paid now, or not done at all
rep_done(r)
{
	new id = g_RepBy[r],cost = max(get_pcvar_num(p_Repair),0)
	rep_quiet(r)
	g_RepBy[r] = 0
	g_Repairing[id] = 0

	if(g_RepLoad[r])
	{
		load_ammo(id,r)
		return
	}

	if(!can_pay(id,cost))
	{
		h9vgui_notice_bar(id,"mech.repair","You cannot pay for the repair^nIt is not done",0,3.0,255,120,100,-1.0,0.3)
		ARP_ClientPrint(id,"The repair costs $%d, which you do not have now: it is not done.",cost)
		return
	}

	new wallet = ARP_GetUserWallet(id),bank = ARP_GetUserBank(id),cash = min(cost,max(wallet,0))
	if(cash)
		ARP_SetUserWallet(id,wallet - cash)
	if(cost > cash)
		ARP_SetUserBank(id,bank - (cost - cash))

	g_Hp[r] = full_hp()
	if(g_Ent[r])
		set_pev(g_Ent[r],pev_health,g_Hp[r])
	g_Dirty = true
	file_save()
	ARP_SaveUser(id)

	ARP_ClientPrint(id,"The mech is repaired: %d health. It cost $%d.",floatround(g_Hp[r]),cost)
	h9vgui_notice_bar(id,"mech.repair","Mech repaired^nFull health",1000,3.0,150,220,150,-1.0,0.3)
	if(g_SndLand2 && g_Ent[r])
		emit_sound(g_Ent[r],CHAN_AUTO,SND_LAND2,0.8,ATTN_NORM,0,PITCH_NORM)
}

pack(id,r)
{
	new bool:claim = abandoned(r)
	if(!claim && !is_owner(id,r))
	{
		say_red(id,"Only its owner packs it up.")
		return
	}
	if(!hp_full(r))
	{
		say_red(id,"Repair it first: a damaged mech is not packed.")
		return
	}

	new item = item_for(g_Kind[r],mech_rounds(r),g_Rockets[r])
	if(!item || ARP_InvRoom(id,item,1) < 1)
	{
		ARP_ClientPrint(id,"Your inventory is full.")
		return
	}

	rec_free(r)
	file_save()
	ARP_SetUserItemNum(id,item,ARP_GetUserItemNum(id,item) + 1)
	ARP_SaveUser(id)

	if(claim)
	{
		new who[33]
		get_user_name(id,who,32)
		log_amx("[ARP] an abandoned mech on %s is claimed by %s",g_Map,who)
		ARP_ClientPrint(id,"You claim the abandoned mech: it is in your inventory, yours to set down.")
		h9vgui_notice(id,"mech.note",H9V_NOTICE_BANNER,"Mech claimed^nIt is in your inventory",3.0,0.5,150,220,150,-1.0,0.45)
		return
	}
	ARP_ClientPrint(id,"You pack up your mech: it is in your inventory.")
	h9vgui_notice(id,"mech.note",H9V_NOTICE_BANNER,"Mech packed into your inventory",3.0,0.5,150,220,150,-1.0,0.45)
}

// ---------------------------------------------------------------------------------------------------------------------- climbing in

climb_in(id,r)
{
	if(g_In[id])
		return
	if(!ARP_PlayerReady(id) || !g_MKey[id][0])
	{
		ARP_ClientPrint(id,"Your character is not loaded yet.")
		return
	}
	if(restrained(id))
	{
		say_red(id,"Not while you are cuffed or jailed.")
		return
	}

	// his combat shielding goes off: the mech has its own armour (ARP_H9Shielding refuses it while he pilots; he switches it on again himself)
	if(runs("ARP_H9Shielding.amxx") && callfunc_begin("H9Shield_Off","ARP_H9Shielding.amxx") == 1)
	{
		callfunc_push_int(id)
		if(callfunc_end() == 1)
			ARP_ClientPrint(id,"Your combat shielding goes off: the mech has its own armour.")
	}

	// his weapons into the inventory: the gear by msscript, the rest by ARP_H9Guns, what neither takes held here
	gear_note(id)
	gear_free(id,0)
	g_Bound[id] = true
	g_StowN[id] = 0
	g_KeptN[id] = 0
	if(runs("ARP_H9Guns.amxx") && callfunc_begin("H9Guns_StowAll","ARP_H9Guns.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_push_array(g_Stowed[id],MX_STOW,true)
		callfunc_push_int(MX_STOW)
		g_StowN[id] = max(callfunc_end(),0)
	}

	new info[TSWS_SIZE],taken
	for(new w = 1;w < TS_MAX_WEAPONS;w++)
	{
		if(w == MX_FLAG || !ts_weaponstate(id,w,info))
			continue
		if(g_KeptN[id] >= MX_KEEP || !(taken = ts_takeweapon(id,w,info)))
		{
			// a weapon nothing can put away: he does not get in
			weapons_back(id)
			gear_free(id,1)
			g_Bound[id] = false
			say_red(id,"Put your weapons away first: one of them cannot be stored.")
			return
		}
		g_Kept[id][g_KeptN[id]][0] = taken
		for(new i;i < TSWS_SIZE;i++)
			g_Kept[id][g_KeptN[id]][1 + i] = info[i]
		g_KeptN[id]++
	}

	if(g_RepBy[r])
		rep_stop(r,"The mech was entered^nNothing was paid")
	held_drop(r)

	// he stands where the mech stood, facing as it faced; the mech's entity goes
	if(g_Ent[r])
	{
		ent_gone(g_Ent[r])
		g_Ent[r] = 0
	}
	g_Pilot[r] = id
	g_In[id] = r + 1
	g_CmdAt[id] = get_gametime()

	new Float:ang[3]
	ang[1] = g_Yaw[r]
	engfunc(EngFunc_SetOrigin,id,g_Org[r])
	set_pev(id,pev_velocity,Float:{0.0,0.0,0.0})
	set_pev(id,pev_angles,ang)
	set_pev(id,pev_v_angle,ang)
	set_pev(id,pev_fixangle,1)

	// his own health and armour wait for him; the mech's pool is his health now
	g_OwnHp[id] = health_of(id)
	g_OwnArmor[id] = get_user_armor(id)
	set_pev(id,pev_health,g_Hp[r])
	set_user_armor(id,0)
	g_LastHp[id] = g_Hp[r]

	// the mech's guns: the launcher first, the M60 last, which TS then holds
	g_Slots[id] = ts_getuserslots(id)
	ts_setuserslots(id,999)
	g_Debt[id] = 0
	g_GotRocket[id] = false
	if(g_Rockets[r] > 0 && ts_giveweapon(id,MX_ROCKET,0,0) && ts_weaponstate(id,MX_ROCKET,info))
	{
		g_GotRocket[id] = true
		ts_setuserammo(id,MX_ROCKET,max(g_Rockets[r] - info[TSWS_CLIP],0))
		g_Debt[id] = max(info[TSWS_CLIP] - g_Rockets[r],0)
	}
	if(g_GunSet[r])
		ts_putweapon(id,MX_M60,g_Gun[r],TSPUT_ASWAS|TSPUT_HOLD)
	else if(ts_giveweapon(id,MX_M60,0,0))
		ts_setuserammo(id,MX_M60,max(get_pcvar_num(p_Reserve),0))
	engclient_cmd(id,"weapon_32")
	g_Full60[id] = max(get_pcvar_num(p_Reserve),1)
	if(ts_weaponstate(id,MX_M60,info))
		g_Full60[id] = max(g_Full60[id],info[TSWS_RESERVE])

	// the mark the game library reads: no drop, no disarm, no death scatter
	set_pev(id,pev_fuser4,1.0)

	model_on(id,r)
	g_Dirty = true
	file_save()

	power_seq(id,true)
	ARP_ClientPrint(id,"You climb into the mech: %d health. E on nothing, or /mech, opens its menu to climb out.",floatround(g_Hp[r],floatround_ceil))
	if(hp_percent(r) <= 25)
		say_red(id,"The mech is badly damaged.")
}

// ---------------------------------------------------------------------------------------------------------------------- climbing out

// a place beside him where a standing player fits, in his sight: behind, the sides, in front, the corners
bool:exit_spot(id,Float:out[3])
{
	static const Float:turns[] = {180.0,90.0,270.0,0.0,135.0,225.0,45.0,315.0}
	new Float:from[3],Float:ang[3]
	pev(id,pev_origin,from)
	pev(id,pev_v_angle,ang)

	for(new Float:dist = 48.0;dist <= 72.0;dist += 24.0)
		for(new i;i < sizeof turns;i++)
		{
			out[0] = from[0] + floatcos(ang[1] + turns[i],degrees) * dist
			out[1] = from[1] + floatsin(ang[1] + turns[i],degrees) * dist
			out[2] = from[2]
			if(stand_ok(id,out,from))
			{
				// stand_ok put it on the floor: a standing origin above it
				out[2] += 1.0
				return true
			}
		}
	return false
}

climb_out(id)
{
	new r = g_In[id] - 1
	if(r < 0)
		return

	if(!(pev(id,pev_flags) & FL_ONGROUND))
	{
		say_red(id,"Land first.")
		return
	}
	if(pev(id,pev_flags) & FL_DUCKING)
	{
		say_red(id,"Stand up first.")
		return
	}

	new Float:spot[3]
	if(!exit_spot(id,spot))
	{
		say_red(id,"There is no room to climb out here.")
		return
	}

	pilot_leave(id,true,spot)

	ARP_ClientPrint(id,"You climb out. The mech stands with %d health.",floatround(g_Hp[r],floatround_ceil))
}

// He leaves the mech, alive (out: he is put at spot, his own health, armour and model back, and with back his weapons) or gone from the server: the mech
// stands where he was, as he faced, with what it has left
pilot_leave(id,bool:out,const Float:spot[3] = {0.0,0.0,0.0},bool:back = true)
{
	new r = g_In[id] - 1
	if(r < 0)
		return

	rec_from_pilot(r,id)
	g_Pilot[r] = 0
	g_In[id] = 0

	// the mech's guns leave with it
	new info[TSWS_SIZE]
	set_pev(id,pev_fuser4,0.0)
	if(is_user_alive(id))
	{
		if(ts_weaponstate(id,MX_M60,info))
			ts_takeweapon(id,MX_M60,info)
		if(ts_weaponstate(id,MX_ROCKET,info))
			ts_takeweapon(id,MX_ROCKET,info)
	}
	ts_setuserslots(id,g_Slots[id])

	emit_sound(id,CHAN_STATIC,SND_LOOP,0.0,ATTN_NORM,SND_STOP,PITCH_NORM)

	if(out)
	{
		engfunc(EngFunc_SetOrigin,id,spot)
		set_pev(id,pev_velocity,Float:{0.0,0.0,0.0})
	}

	if(ent_make(r))
		power_seq(g_Ent[r],false)

	if(out)
	{
		set_pev(id,pev_health,floatmax(g_OwnHp[id],1.0))
		set_user_armor(id,g_OwnArmor[id])
		model_off(id)
		if(back)
		{
			weapons_back(id)
			if(g_Bound[id])
				gear_free(id,1)
			g_Bound[id] = false
		}
	}
	file_save()
}

// the weapons he had: those this plugin held, then the items ARP_H9Guns made of them, the first one he carried last, so that it is in his hands
weapons_back(id)
{
	// his hands are free first: msscript gives nothing into hands that are not, and every weapon stayed in the inventory
	if(g_Bound[id])
		gear_free(id,1)
	g_Bound[id] = false

	for(new k = g_KeptN[id] - 1;k >= 0;k--)
	{
		new info[TSWS_SIZE]
		for(new i;i < TSWS_SIZE;i++)
			info[i] = g_Kept[id][k][1 + i]
		ts_putweapon(id,g_Kept[id][k][0],info,k == 0 ? TSPUT_ASWAS|TSPUT_HOLD : TSPUT_ASWAS)
	}
	g_KeptN[id] = 0

	new missed
	for(new s = g_StowN[id] - 1;s >= 0;s--)
		if(ARP_GetUserItemNum(id,g_Stowed[id][s]) < 1 || ARP_UserUseItem(id,g_Stowed[id][s]) != ARP_ITEM_OK)
			missed++
	g_StowN[id] = 0

	// and what he had equipped of the adventure's gear: the first one last, so that it is in his hands
	for(new e = g_GearOnN[id] - 1;e >= 0;e--)
		if(ARP_GetUserItemNum(id,g_GearOn[id][e]) < 1 || ARP_UserUseItem(id,g_GearOn[id][e]) != ARP_ITEM_OK)
			missed++
	g_GearOnN[id] = 0

	if(missed)
		ARP_ClientPrint(id,"Some of your weapons stay in your inventory: use them to take them out.")
}

// ---------------------------------------------------------------------------------------------------------------------- the model

model_on(id,r)
{
	new model[32]
	kind_model(g_Kind[r],model,31)
	copy(g_MechModel[id],31,model)
	get_user_info(id,"model",g_PilotWas[id],31)
	g_UniWas[id][0] = 0
	g_ModelWas[id][0] = 0
	g_ModelWay[id] = 0

	if(LibraryExists("arp_forcemodel",LibType_Library) && ARP_H9_UniformRule())
	{
		if(runs("ARP_Uniforms.amxx") && callfunc_begin("H9Central_UniformGet","ARP_Uniforms.amxx") == 1)
		{
			new name[33]
			callfunc_push_int(id)
			callfunc_push_array(name,sizeof name,true)
			callfunc_push_int(32)
			callfunc_push_array(g_UniWas[id],sizeof g_UniWas[],true)
			callfunc_push_int(charsmax(g_UniWas[]))
			if(callfunc_end() != 1)
				g_UniWas[id][0] = 0
		}
		if(ARP_H9_UniformModelOn(id,model))
			g_ModelWay[id] = 1
	}
	if(!g_ModelWay[id])
	{
		get_user_info(id,"model",g_ModelWas[id],31)
		set_user_info(id,"model",model)
		g_ModelWay[id] = 2
	}

	// a mech's name in pev model too: ts_matchmode's wears_mech reads it (the steps, the hum, the minigun's view model, the M60's flash and tracers), and
	// knows mech_msr and mech_ins alone: the plain Mech, which is the Insurrection's mech re-skinned, is named as that one there
	pev(id,pev_model,g_PevModel[id],63)
	set_pev(id,pev_model,g_Kind[r] == KIND_MSR ? "models/player/mech_msr_bot/mech_msr_bot.mdl" : "models/player/mech_ins_bot/mech_ins_bot.mdl")
	g_PevKind[id] = g_Kind[r]
}

model_off(id)
{
	if(!is_user_connected(id))
		return

	if(g_ModelWay[id] == 1)
	{
		if(g_UniWas[id][0])
			ARP_H9_UniformModelOn(id,g_UniWas[id])
		else
			ARP_H9_UniformModelOff(id)
	}
	else if(g_ModelWay[id] == 2)
	{
		new live[32]
		get_user_info(id,"model",live,31)
		if(equali(live,g_MechModel[id]) && g_ModelWas[id][0])
			set_user_info(id,"model",g_ModelWas[id])
	}
	g_ModelWay[id] = 0
	set_pev(id,pev_model,g_PevModel[id][0] ? g_PevModel[id] : MX_PLAYER_MDL)
	// the mech's damaged skin (wear_tick) is not his own model's
	set_pev(id,pev_skin,0)
}

// once a tick: the mech's model is on its pilot
model_keep(id)
{
	new live[32]
	get_user_info(id,"model",live,31)
	if(!equali(live,g_MechModel[id]))
	{
		if(g_ModelWay[id] == 1)
			ARP_H9_UniformModelOn(id,g_MechModel[id])
		else
			set_user_info(id,"model",g_MechModel[id])
	}

	new have[64],path[64]
	pev(id,pev_model,have,63)
	copy(path,63,g_PevKind[id] == KIND_MSR ? "models/player/mech_msr_bot/mech_msr_bot.mdl" : "models/player/mech_ins_bot/mech_ins_bot.mdl")
	if(!equali(have,path))
		set_pev(id,pev_model,path)
}

// ---------------------------------------------------------------------------------------------------------------------- the power sequences

// in (true) from the pilot, out (false) from the standing mech; heard by all near. arp_h9_mech_sounds 0: none
power_seq(ent,bool:on)
{
	new data[3]
	if(on && ent >= 1 && ent <= MAX_PLAYERS)
	{
		h9vgui_notice_bar(ent,"mech.power","Powering up",0,1.2,200,160,255,-1.0,0.3)
		for(new k = 1;k <= 3;k++)
		{
			data[0] = ent
			data[1] = k
			data[2] = get_user_userid(ent)
			set_task(float(k),"SeqBar",MX_TASK_SEQ + (g_SeqRun++ % 200),data,3)
		}
	}
	if(!get_pcvar_num(p_Sounds) || !pev_valid(ent))
		return

	new n = on ? sizeof g_PowerOn : sizeof g_PowerOff
	for(new i;i < n;i++)
	{
		if(on ? !g_OnOk[i] : !g_OffOk[i])
			continue
		data[0] = ent
		data[1] = i
		data[2] = on ? 1 : 0
		set_task(on ? g_PowerOn[i][ST_AT] + 0.01 : g_PowerOff[i][ST_AT] + 0.01,"SeqStep",MX_TASK_SEQ + (g_SeqRun++ % 200),data,3)
	}
}

public SeqStep(const data[])
{
	new ent = data[0],i = data[1]
	if(!pev_valid(ent) || (ent <= MAX_PLAYERS && (!is_user_alive(ent) || !g_In[ent])))
		return

	new step[STEP]
	if(data[2])
		step = g_PowerOn[i]
	else
	{
		if(!is_mech_ent(ent))
			return
		step = g_PowerOff[i]
	}

	if(step[ST_VOL] <= 0.0)
		emit_sound(ent,step[ST_CHAN],step[ST_SND],0.0,ATTN_NORM,SND_STOP,step[ST_PITCH])
	else
		emit_sound(ent,step[ST_CHAN],step[ST_SND],step[ST_VOL],ATTN_NORM,0,step[ST_PITCH])
}

public SeqBar(const data[])
{
	new id = data[0]
	if(!is_user_connected(id) || get_user_userid(id) != data[2] || !g_In[id])
		return

	if(data[1] >= 3)
		h9vgui_notice_bar(id,"mech.power","Systems online",1000,1.5,150,220,150,-1.0,0.3)
	else
		h9vgui_notice_bar(id,"mech.power","Powering up",data[1] * 333,1.2,200,160,255,-1.0,0.3)
}

// ---------------------------------------------------------------------------------------------------------------------- the pilot

// what is done to him is done to the mech: its resistance
public PilotHurt(id,inflictor,attacker,Float:damage,bits)
{
	if(id >= 1 && id <= MAX_PLAYERS && g_Repairing[id] && damage > 0.0)
		rep_stop(g_Repairing[id] - 1,"You were hurt^nNothing was paid")

	if(id < 1 || id > MAX_PLAYERS || !g_In[id] || damage <= 0.0)
		return HAM_IGNORED

	new r = g_In[id] - 1
	g_HurtAt[r] = get_gametime()
	SetHamParamFloat(4,damage * laser_factor(inflictor,attacker,bits) * floatmax(get_pcvar_float(p_Resist),0.0))

	// ts_matchmode clangs a machine on a roleplay map; elsewhere this plugin does
	if(!tsm_rp_sounds())
		hit_sound(id)

	return HAM_HANDLED
}

// the mech dies with him: its explosion where ts_matchmode does not draw it
public EvDeath()
{
	new id = read_data(2)
	if(id < 1 || id > MAX_PLAYERS || !g_In[id])
		return

	new r = g_In[id] - 1,Float:at[3]
	pev(id,pev_origin,at)
	if(!tsm_rp_sounds())
		boom(at)
	emit_sound(id,CHAN_STATIC,SND_LOOP,0.0,ATTN_NORM,SND_STOP,PITCH_NORM)

	// the man inside: his faction's soldier, thrown out dead (a ragdoll in every game that has them), as the mech goes up
	// He wears his own model, the one he had as he climbed in, when the server has it and can load it now: H9's engine loads a model
	// in the middle of a map (a late precache), Valve's stops the server, so there only a model loaded as the map started will do.
	// Else his faction's soldier.
	new k = g_Kind[r] == KIND_MSR ? 0 : (g_Kind[r] == KIND_INS ? 1 : 2)
	if(get_pcvar_float(p_Pilot) > 0.0)
	{
		new Float:ang[3],own[96],pilot[32]
		pev(id,pev_angles,ang)
		formatex(own,charsmax(own),"models/player/%s/%s.mdl",g_PilotWas[id],g_PilotWas[id])
		if(g_PilotWas[id][0] && containi(g_PilotWas[id],"mech_") != 0 && file_exists(own,true) && cvar_exists("host_ver"))
			copy(pilot,charsmax(pilot),g_PilotWas[id])
		else if(g_PilotOk[k])
			copy(pilot,charsmax(pilot),k == 0 ? H9PILOT_MSR : (k == 1 ? H9PILOT_INS : H9PILOT_FREE))
		if(pilot[0])
			h9pilot_body(pilot,at,ang[1],get_pcvar_float(p_Pilot))
	}

	log_amx("[ARP] mech %d of %s destroyed on %s with its pilot",g_Num[r],g_OName[r],g_Map)
	owner_tell(r,"Your mech was destroyed.")
	ARP_ClientPrint(id,"Your mech was destroyed.")
	cd_set(g_OKey[r])

	g_Pilot[r] = 0
	g_In[id] = 0
	rec_free(r)
	file_save()

	set_pev(id,pev_fuser4,0.0)
	g_KeptN[id] = 0
	g_StowN[id] = 0

	// his body is the mech's; the rest comes back a moment later
	remove_task(MX_TASK_AFTER + id)
	set_task(1.5,"AfterDeath",MX_TASK_AFTER + id)
}

public AfterDeath(task)
{
	new id = task - MX_TASK_AFTER
	if(!is_user_connected(id))
		return

	ts_setuserslots(id,g_Slots[id])
	model_off(id)
	if(g_Bound[id])
		gear_free(id,1)
	g_Bound[id] = false
}

// after the game's own think: his speed
public fw_prethink_post(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_In[id] || !is_user_alive(id))
		return FMRES_IGNORED

	new Float:run = get_cvar_float("sv_maxspeed")
	if(run <= 1.0)
		run = 320.0
	// the match mode's Mech goes by a server at 330; msscript has sv_maxspeed at 490 on its maps, which made this one half as fast again
	run = floatmin(run,MX_RUN_MAX)
	set_pev(id,pev_maxspeed,run * floatclamp(get_pcvar_float(p_Speed),0.05,2.0))

	return FMRES_IGNORED
}

// his guns are part of his model: no weapon model in his hands
public fw_postthink_post(id)
{
	if(id >= 1 && id <= MAX_PLAYERS && g_In[id])
	{
		set_pev(id,pev_weaponmodel,0)
		set_pev(id,pev_weaponmodel2,"")
	}
	return FMRES_IGNORED
}

// he takes no weapon from the floor
public fw_touch(ent,other)
{
	new id = ent >= 1 && ent <= MAX_PLAYERS ? ent : (other >= 1 && other <= MAX_PLAYERS ? other : 0)
	if(!id || !g_In[id])
		return FMRES_IGNORED

	new thing = id == ent ? other : ent,cls[16]
	if(thing <= MAX_PLAYERS || !pev_valid(thing))
		return FMRES_IGNORED
	pev(thing,pev_classname,cls,15)

	return equal(cls,"WorldGun") ? FMRES_SUPERCEDE : FMRES_IGNORED
}

// the M60 drawn as the minigun in his view, where ts_matchmode does not do it
public fw_clientdata_post(id,sendweapons,cd)
{
	if(id < 1 || id > MAX_PLAYERS || !g_In[id] || !g_IdxMinigun || !g_IdxM60)
		return FMRES_IGNORED

	if(get_cd(cd,CD_ViewModel) == g_IdxM60)
		set_cd(cd,CD_ViewModel,g_IdxMinigun)

	return FMRES_IGNORED
}

public CmdDrop(id)
{
	if(id >= 1 && id <= MAX_PLAYERS && g_In[id])
	{
		client_print(id,print_center,"The mech's weapons stay with the mech.")
		return PLUGIN_HANDLED
	}
	return PLUGIN_CONTINUE
}

public client_command(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_In[id])
		return PLUGIN_CONTINUE

	new cmd[16]
	read_argv(0,cmd,15)
	if(equal(cmd,"drop_",5))
	{
		client_print(id,print_center,"The mech's weapons stay with the mech.")
		return PLUGIN_HANDLED
	}
	return PLUGIN_CONTINUE
}

// the use key: on a standing mech its menu; a pilot's on nothing that can be used, the pilot's menu
public client_PreThink(id)
{
	if(!is_user_alive(id) || is_user_bot(id) || !(pev(id,pev_button) & IN_USE) || (pev(id,pev_oldbuttons) & IN_USE) || !get_pcvar_num(p_On))
		return

	if(g_In[id])
	{
		new ent,body
		get_user_aiming(id,ent,body,100)
		if(!ent)
			menu_pilot(id)
		return
	}

	new r = aimed_rec(id)
	if(r >= 0)
		use_mech(id,r)
}

// ts_matchmode plays a mech's steps; where it does not run, this plugin does
public fw_emit_sound(id,channel,const sample[],Float:volume,Float:attn,flags,pitch)
{
	if(id < 1 || id > MAX_PLAYERS || !g_In[id] || !g_SndSteps || runs("ts_matchmode.amxx"))
		return FMRES_IGNORED
	if(!equali(sample,"player/pl_",10) || containi(sample,"pain") != -1 || containi(sample,"die") != -1 || containi(sample,"fall") != -1 || containi(sample,"wade") != -1
		|| containi(sample,"swim") != -1 || containi(sample,"ladder") != -1 || containi(sample,"drown") != -1 || containi(sample,"breathe") != -1 || containi(sample,"water") != -1)
		return FMRES_IGNORED

	emit_sound(id,channel,g_Step[id] ? SND_STEP2 : SND_STEP1,volume,attn,flags,pitch)
	g_Step[id] = !g_Step[id]

	return FMRES_SUPERCEDE
}

public TaskHum()
{
	if(!g_SndLoop || runs("ts_matchmode.amxx"))
		return

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_In[id] && is_user_alive(id))
			emit_sound(id,CHAN_STATIC,SND_LOOP,0.4,ATTN_NORM,0,PITCH_NORM)
}

// ---------------------------------------------------------------------------------------------------------------------- the tick

public Tick()
{
	if(!get_pcvar_num(p_On))
		return

	new Float:now = get_gametime(),bool:any
	silent_tick(now)
	for(new r;r < MX_MAX;r++)
	{
		any = any || g_Used[r]
		if(g_Used[r] && g_RepBy[r])
			rep_tick(r,now)
		else if(g_Used[r])
			wreck_tick(r,now)
		if(g_Used[r])
			wear_tick(r)
	}

	for(new id = 1;id <= MAX_PLAYERS && any;id++)
	{
		if(!is_user_connected(id))
			continue

		if(g_In[id] && is_user_alive(id))
		{
			pilot_tick(id)
			continue
		}

		// a hint on a standing mech he looks at (an H9 game only)
		if(!is_user_alive(id) || is_user_bot(id) || !h9vgui_supported(id))
			continue
		new r = aimed_rec(id)
		if(r < 0)
		{
			g_HintRec[id] = 0
			continue
		}
		if(g_HintRec[id] == r + 1 && now < g_HintAt[id])
			continue
		g_HintRec[id] = r + 1
		g_HintAt[id] = now + 0.5
		new text[96],kind[24]
		kind_title(g_Kind[r],kind,23)
		if(abandoned(r))
			formatex(text,95,"%s, abandoned^nHealth %d%%  E: its menu",kind,hp_percent(r))
		else
			formatex(text,95,"%s of %s^nHealth %d%%  E: its menu",kind,g_OName[r],hp_percent(r))
		h9vgui_notice(id,"mech.hint",H9V_NOTICE_BANNER,text,0.7,0.2,200,200,255,-1.0,0.62)
	}

	// the owners seen: their names, and the side of a Mech of no side
	for(new r;r < MX_MAX;r++)
	{
		if(!g_Used[r])
			continue

		// a standing mech the map took away (a reset) stands again
		if(!g_Pilot[r] && (!g_Ent[r] || !is_mech_ent(g_Ent[r]) || rec_of_ent(g_Ent[r]) != r))
		{
			g_Ent[r] = 0
			ent_make(r)
		}
		else if(g_Ent[r])
			pev(g_Ent[r],pev_origin,g_Org[r])

		for(new id = 1;id <= MAX_PLAYERS;id++)
		{
			if(!is_user_connected(id) || !is_owner(id,r))
				continue
			new name[33],side
			get_user_name(id,name,32)
			if(!equal(name,g_OName[r]))
			{
				copy(g_OName[r],32,name)
				g_Dirty = true
			}
			if(g_Kind[r] == KIND_FREE)
			{
				side = side_of(id)
				side = faction_side(side) ? side : 0
				if(side != g_FSide[r])
				{
					g_FSide[r] = side
					g_Dirty = true
				}
			}
		}
	}

	new every = get_pcvar_num(p_Save)
	if((g_Dirty || mx_any_pilot()) && every > 0 && now - g_SavedAt >= float(every))
	{
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(g_In[id] && is_user_alive(id))
				rec_from_pilot(g_In[id] - 1,id)
		file_save()
	}
}

// ---------------------------------------------------------------------------------------------------------------------- a silent pilot

// every command his game sends passes here: the sign that it is there
public fw_cmdstart(id,uc,seed)
{
	if(id >= 1 && id <= MAX_PLAYERS)
	{
		g_CmdAt[id] = get_gametime()
		if(g_Held[id])
			g_Resume[id] = true
	}
	return FMRES_IGNORED
}

// each tick: a pilot gone silent parks his mech; a held one whose game speaks again is put back, or released when it is too late; a held pilot who left
// and came back as the same character is put back into his mech
silent_tick(Float:now)
{
	new secs = get_pcvar_num(p_Silent),rejoin = max(get_pcvar_num(p_Rejoin),0)
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id) || is_user_bot(id))
			continue
		if(g_In[id] && secs > 0 && now - g_CmdAt[id] > float(secs) && is_user_alive(id))
			park_silent(id)
		else if(g_Held[id])
		{
			new r = g_Held[id] - 1
			new bool:there = r >= 0 && g_Used[r] && g_Num[r] == g_HeldNum[id] && g_Ent[r] && !g_Pilot[r]
			if(g_Resume[id] && there && now - g_HeldAt[id] <= float(rejoin) && is_user_alive(id))
				held_resume(id,r)
			else if(!there || now - g_HeldAt[id] > float(rejoin))
				held_release(id,true)
		}
	}

	for(new i = ArraySize(g_RjKey) - 1;i >= 0;i--)
	{
		if(ArrayGetCell(g_RjUntil,i) < get_systime())
		{
			rj_delete(i)
			continue
		}
		new key[36]
		ArrayGetString(g_RjKey,i,key,charsmax(key))
		for(new id = 1;id <= MAX_PLAYERS;id++)
		{
			if(!is_user_alive(id) || is_user_bot(id) || g_In[id] || !g_MKey[id][0] || !equal(g_MKey[id],key) || !ARP_PlayerReady(id))
				continue
			new num = ArrayGetCell(g_RjNum,i)
			rj_delete(i)
			for(new r;r < MX_MAX;r++)
				if(g_Used[r] && g_Num[r] == num && g_Ent[r] && !g_Pilot[r] && !g_RepBy[r])
				{
					ARP_ClientPrint(id,"You are back: you are put back into your mech.")
					climb_in(id,r)
					break
				}
			break
		}
	}
}

rj_delete(i)
{
	ArrayDeleteItem(g_RjKey,i)
	ArrayDeleteItem(g_RjNum,i)
	ArrayDeleteItem(g_RjUntil,i)
}

// he went silent: the mech stands where he is, and he is held out of it, hidden, as he was otherwise
park_silent(id)
{
	new r = g_In[id] - 1
	rec_from_pilot(r,id)
	g_HeldOk[id] = exit_spot(id,g_HeldSpot[id])
	g_Pilot[r] = 0
	g_In[id] = 0
	g_Held[id] = r + 1
	g_HeldNum[id] = g_Num[r]
	g_HeldAt[id] = get_gametime()
	g_Resume[id] = false

	set_pev(id,pev_effects,pev(id,pev_effects) | EF_NODRAW)
	set_pev(id,pev_solid,SOLID_NOT)
	set_pev(id,pev_takedamage,DAMAGE_NO)
	emit_sound(id,CHAN_STATIC,SND_LOOP,0.0,ATTN_NORM,SND_STOP,PITCH_NORM)

	ent_make(r)
	g_Dirty = true
	file_save()
	log_amx("[ARP] mech %d parks: its pilot's game has been silent for %d seconds",g_Num[r],get_pcvar_num(p_Silent))
}

// his game speaks again in time: he is its pilot again, as he was
held_resume(id,r)
{
	if(g_Ent[r])
	{
		ent_gone(g_Ent[r])
		g_Ent[r] = 0
	}
	g_Held[id] = 0
	g_Resume[id] = false
	g_Pilot[r] = id
	g_In[id] = r + 1

	set_pev(id,pev_effects,pev(id,pev_effects) & ~EF_NODRAW)
	set_pev(id,pev_solid,SOLID_SLIDEBOX)
	set_pev(id,pev_takedamage,DAMAGE_AIM)
	engfunc(EngFunc_SetOrigin,id,g_Org[r])
	set_pev(id,pev_velocity,Float:{0.0,0.0,0.0})
	set_pev(id,pev_health,g_Hp[r])
	g_LastHp[id] = g_Hp[r]
	g_CmdAt[id] = get_gametime()
	ARP_ClientPrint(id,"You are back in your mech: %d health.",floatround(g_Hp[r],floatround_ceil))
}

// held too long, or the mech is gone, hit, climbed into: he stands beside it as himself. live: he is still on the server (his weapons come back)
held_release(id,bool:live)
{
	g_Held[id] = 0
	g_Resume[id] = false
	set_pev(id,pev_effects,pev(id,pev_effects) & ~EF_NODRAW)
	set_pev(id,pev_solid,SOLID_SLIDEBOX)
	set_pev(id,pev_takedamage,DAMAGE_AIM)
	set_pev(id,pev_fuser4,0.0)

	new info[TSWS_SIZE]
	if(is_user_alive(id))
	{
		if(ts_weaponstate(id,MX_M60,info))
			ts_takeweapon(id,MX_M60,info)
		if(ts_weaponstate(id,MX_ROCKET,info))
			ts_takeweapon(id,MX_ROCKET,info)
		set_pev(id,pev_health,floatmax(g_OwnHp[id],1.0))
		set_user_armor(id,g_OwnArmor[id])
		if(g_HeldOk[id])
		{
			engfunc(EngFunc_SetOrigin,id,g_HeldSpot[id])
			set_pev(id,pev_velocity,Float:{0.0,0.0,0.0})
		}
	}
	ts_setuserslots(id,g_Slots[id])
	model_off(id)
	if(live)
	{
		weapons_back(id)
		if(g_Bound[id])
			gear_free(id,1)
		g_Bound[id] = false
		ARP_ClientPrint(id,"You were away too long: your mech stands without you.")
	}
}

// the mech a silent pilot is held out of goes, is climbed into or is claimed: he is released
held_drop(r)
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_Held[id] == r + 1 && is_user_connected(id))
			held_release(id,true)
}

pilot_tick(id)
{
	new r = g_In[id] - 1

	// nothing heals a mech but its repair
	new Float:hp = health_of(id)
	if(hp > g_LastHp[id] + 0.5)
		set_pev(id,pev_health,g_LastHp[id])
	else
		g_LastHp[id] = hp
	g_Hp[r] = floatmin(floatmax(g_LastHp[id],1.0),full_hp())

	model_keep(id)

	// the ammo bay: the M60's reserve topped up from it as it runs down
	new info[TSWS_SIZE]
	if(g_Bay[r] > 0 && ts_weaponstate(id,MX_M60,info) && info[TSWS_RESERVE] < g_Full60[id])
	{
		new moved = min(g_Full60[id] - info[TSWS_RESERVE],g_Bay[r])
		if(moved > 0 && ts_setuserammo(id,MX_M60,info[TSWS_RESERVE] + moved))
		{
			g_Bay[r] -= moved
			g_Dirty = true
			client_print(id,print_center,"Ammo bay: +%d rounds, %d left in the bay.",moved,g_Bay[r])
		}
	}

	// rockets the mech did not have go once the launcher is down to them
	if(g_Debt[id] > 0 && ts_weaponstate(id,MX_ROCKET,info) && info[TSWS_CLIP] + info[TSWS_RESERVE] <= g_Debt[id])
	{
		set_pev(id,pev_fuser4,0.0)
		ts_takeweapon(id,MX_ROCKET,info)
		set_pev(id,pev_fuser4,1.0)
		g_Debt[id] = 0
		g_Rockets[r] = 0
		engclient_cmd(id,"weapon_32")
		client_print(id,print_center,"Out of rockets.")
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the Mech's effects (ts_mechwarrior's)

public TaskFx()
{
	new bool:on = get_pcvar_num(p_Fx) != 0
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!g_In[id] || !is_user_alive(id) || !on)
		{
			g_WasStunt[id] = false
			g_Leap[id] = false
			g_WasAir[id] = false
			g_StuntAir[id] = false
			g_Flip[id] = false
			g_FallZ[id] = 0.0
			continue
		}

		new Float:origin[3],Float:vel[3]
		pev(id,pev_origin,origin)
		pev(id,pev_velocity,vel)
		new bool:ground = (pev(id,pev_flags) & FL_ONGROUND) != 0
		new bool:stunting = (pev(id,pev_iuser4) & MX_STUNT_MASK) != 0

		// a superjump is no stunt to TS: the thruster burns from the take-off until he stops rising
		new bool:off
		if(ground || stunting || vel[2] <= 0.0)
			g_Leap[id] = false
		else if(!g_WasAir[id] && vel[2] >= MX_LEAP_UP)
			g_Leap[id] = off = true

		if(stunting || g_Leap[id])
		{
			if(off || (stunting && !g_WasStunt[id]))
			{
				if(g_SndThrust)
					emit_sound(id,CHAN_AUTO,SND_THRUST,0.7,ATTN_NORM,0,70)
				if(g_SndLeap)
					emit_sound(id,CHAN_AUTO,SND_LEAP,1.0,ATTN_NORM,0,PITCH_NORM)
				fx_sprite(origin,g_SprSmoke,5,120)
			}
			if(!g_Flip[id])
				fx_thruster(id,origin)
			g_Flip[id] = !g_Flip[id]
		}
		else
			g_Flip[id] = false
		g_WasStunt[id] = stunting

		if(ground && g_WasAir[id] && (g_StuntAir[id] || g_FallZ[id] <= MX_LAND_Z))
		{
			fx_landdust(origin,g_FallZ[id])
			if(g_StuntAir[id])
			{
				if(g_SndLand)
					emit_sound(id,CHAN_AUTO,SND_LAND,1.0,ATTN_NORM,0,92)
				if(g_SndLand2)
					emit_sound(id,CHAN_AUTO,SND_LAND2,0.8,ATTN_NORM,0,PITCH_NORM)
			}
		}
		if(!ground)
		{
			g_FallZ[id] = vel[2]
			if(stunting)
				g_StuntAir[id] = true
		}
		else
			g_StuntAir[id] = false
		g_WasAir[id] = !ground
	}
}

fx_thruster(id,const Float:origin[3])
{
	if(!g_SprFlash)
		return

	new Float:ang[3]
	pev(id,pev_angles,ang)
	new Float:fx = floatcos(ang[1],degrees),Float:fy = floatsin(ang[1],degrees)
	for(new s = -1;s <= 1;s += 2)
	{
		new Float:pos[3]
		pos[0] = origin[0] - fx * 16.0 - fy * 13.0 * float(s)
		pos[1] = origin[1] - fy * 16.0 + fx * 13.0 * float(s)
		pos[2] = origin[2] - 10.0
		fx_sprite(pos,g_SprFlash,4,210)
	}
}

fx_sprite(const Float:p[3],sprite,scale,bright)
{
	if(!sprite)
		return

	message_begin_f(MSG_PVS,SVC_TEMPENTITY,p)
	write_byte(TE_SPRITE)
	write_coord_f(p[0])
	write_coord_f(p[1])
	write_coord_f(p[2])
	write_short(sprite)
	write_byte(scale)
	write_byte(bright)
	message_end()
}

fx_landdust(const Float:origin[3],Float:fall)
{
	new Float:pos[3]
	pos[0] = origin[0]
	pos[1] = origin[1]
	pos[2] = origin[2] - 30.0

	new Float:hard = floatclamp((fall - MX_LAND_Z) / (MX_LAND_Z_FULL - MX_LAND_Z),0.0,1.0)

	fx_sprite(pos,g_SprDust,14 + floatround(hard * 12.0),175)
	new Float:up[3]
	up[0] = pos[0]
	up[1] = pos[1]
	up[2] = pos[2] + 18.0
	fx_sprite(up,g_SprBillow,10 + floatround(hard * 8.0),150)

	new ring = 6 + floatround(hard * 4.0),Float:radius = 42.0 + hard * 54.0
	for(new k;k < ring;k++)
	{
		new Float:a = 360.0 * float(k) / float(ring) + float(random_num(-14,14)),Float:p[3]
		p[0] = pos[0] + floatcos(a,degrees) * radius
		p[1] = pos[1] + floatsin(a,degrees) * radius
		p[2] = pos[2] + float(random_num(0,14))
		fx_sprite(p,g_SprDust,9 + random_num(0,5),155)
		if(!(k % 2))
			fx_sprite(p,g_SprBillow,7 + random_num(0,4),135)
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the server's console

public CmdList()
{
	new n
	server_print("mech: arp_h9_mech %d on %s, %d other lines in %s",get_pcvar_num(p_On),g_Map,ArraySize(g_Other),MX_FILE)
	for(new r;r < MX_MAX;r++)
	{
		if(!g_Used[r])
			continue
		new kind[24]
		kind_name(g_Kind[r],kind,15)
		server_print("  mech %d (%s) of %s [%s]: %.0f %.0f %.0f yaw %.0f, health %.0f, side %d, rockets %d, bay %d, %s",g_Num[r],kind,g_OName[r],g_OKey[r],
			g_Org[r][0],g_Org[r][1],g_Org[r][2],g_Yaw[r],g_Hp[r],g_FSide[r],g_Rockets[r],g_Bay[r],g_Pilot[r] ? "piloted" : (g_Ent[r] ? "standing" : "not set up"))
		n++
	}
	server_print("mech: %d on this map",n)

	return PLUGIN_HANDLED
}

public CmdRemove()
{
	new arg[16]
	read_argv(1,arg,15)
	new num = str_to_num(arg)
	for(new r;r < MX_MAX;r++)
	{
		if(!g_Used[r] || g_Num[r] != num)
			continue
		if(g_Pilot[r])
		{
			server_print("mech %d is piloted: it is removed once its pilot climbs out",num)
			return PLUGIN_HANDLED
		}
		rec_free(r)
		file_save()
		server_print("mech %d removed",num)
		return PLUGIN_HANDLED
	}
	server_print("no mech %d on this map",num)

	return PLUGIN_HANDLED
}
