// msscript: the strike's systems, on an adventure map (design/strike-mars.md). A mapper places them as entities; the plugin
// reads them from the BSP's entity text (as death.cpp reads its checkpoints: the game links each class to a plain point so the
// engine keeps it, and a plugin never sees it spawn). Every key is optional unless it says otherwise.
//
//   func_ms_arena (a brush volume, best in AAATRIGGER) or info_ms_arena (a point and a radius): an arena. When a living player
//   enters it, its doors close and its waves come; when the last wave is cleared its doors and exits open.
//       targetname  its name; required, the waves name it
//       radius      info_ms_arena only: how far it reaches, flat (default ST_ARENA_RADIUS)
//       height      info_ms_arena only: how far above or below it still counts (default ST_ARENA_HEIGHT)
//       doors       target names of func_door, func_door_rotating or func_wall_toggle entities: closed while the fight runs,
//                   open before it and after it (spaces or commas between names)
//       exits       the same, closed until the arena is cleared, open after
//       target      fired (used) once when the arena is cleared
//       wavegap     seconds between a cleared wave and the next (default ST_WAVE_GAP)
//       message     what players read when it locks (default none)
//       music       its fight's track (below, The music)
//   info_ms_wave: monsters of one wave, at this spot (their spread around it).
//       arena       the arena's targetname (required)
//       wave        which wave, 1 first (default 1); the arena has as many waves as its highest number
//       monster     the monster script (required): monsters/skeleton ...
//       count       how many (default 1)
//       delay       seconds after the wave starts (default 0)
//       spread      how far apart they stand, around the spot (default ST_SPREAD)
//       angles      the way they face
//   info_ms_boss: the boss's spot and its arena (a point and a radius). When a living player enters, the boss comes, and its
//   health bar shows on the HUD of the players inside.
//       targetname  its name (the end chest names it)
//       monster     the boss's monster script (required): monsters/boss_mech
//       name        the name on the bar (default the script's name)
//       radius, height  how far the boss arena reaches (default ST_BOSS_RADIUS, ST_BOSS_HEIGHT)
//       doors, exits, target  as an arena's (exits open, and target fires, when the boss dies)
//       health      the boss's health, over its script's (default 0: the script's own)
//       final       1 (default): its death completes the strike; 0: a mini-boss, the bar and its chests only
//       music       its fight's track (below, The music)
//       carry       what lies in its body when it dies, as a wave's monster's (below)
//   info_ms_strike_chest: where the end chest appears when its boss dies. Each player in the strike at that moment has
//   ST_CHEST_ROLLS rolls in it, rolled better than a kill's old drop (s_ChestWeights). USE opens the search window on that
//   player's own share (a store of his alone, chests.cpp's MSChests_OfferPlain: take-only); what he leaves stays his while the
//   chest stands. A game with no search window is given all that fits, at once.
//       boss        the boss's targetname (default: any boss)
//       angles      the way it faces
//       rolls       the rolls of gear in it for each player (default ST_CHEST_ROLLS; 0: none, its items only)
//       items       what each player takes from it besides the rolls, rolled for each player as it appears: a list as carry's
//                   (crystal_voidstone 1-2, crystal_pyrope 2 50%); Apollo RP's items (BELONGING) go into the player's own
//   carry (info_ms_wave, info_ms_spawn, info_ms_monster, info_ms_boss): what each of its monsters carries, found in its body
//   when it dies (as a script's giveitem): items separated by commas, each "item [count|least-most] [chance%]", rolled for
//   each monster as it comes (carry_calc.h): crystal_verdite 1 30%, spice 1-2 35%. Adventure maps only.
//
// Encounters in the manner of the co-op maps (design/coop-maps-study.md). Every one of them, and the arenas, bosses and
// checkpoints, can be fired by name: by a game entity that targets it (reTS links the classes to CMSSignal, whose Use
// counts into iuser4, polled here every frame), by a strike entity's target (Fire() signals the strike's own entities
// of that name), or from the console (msscript_strike fire <name>). Their shared keys:
//       targetname  its name, by which it is fired
//       when        what starts it besides a fire: enter (a living player within radius and height of it), fired (a fire
//                   only), start (the first player in the strike), seen (a living player looking at it with a clear line,
//                   within radius)
//       radius, height  the reach of enter and seen (default ST_ENTER_RADIUS, ST_ENTER_HEIGHT; seen ST_SEEN_RANGE)
//       target      fired when it is done
//   info_ms_spawn: monsters that come when it starts, as a monstermaker (default when: fired).
//       monster     the monster script (required)
//       count       how many come at the first burst (default 1), ST_BURST_MOST at most: the rest come one at a time
//       maxlive     at most this many of its monsters alive at once; it refills (default count)
//       interval    seconds between refills (default ST_SPAWN_INTERVAL)
//       total       how many in all before it stops (default count); its target fires when all of them are dead
//       delay       seconds from its start to the first burst (default 0)
//       spread      how far around the spot they come (default ST_SPREAD); angles, the way they face
//       until       a name that stops it early: when an msscript entity of that name is done (a hold, an objective, a
//                   spawn, an arena), or when that name is fired, if it is no msscript entity's
//       hidden      1 (default): a monster comes only at a spot no living player has a clear line to; it waits until
//                   one is free. 0: anywhere
//     count, maxlive and total go through the difficulty (MSDifficulty_Count). A wipe keeps its kills; a strike reset
//     (an empty server, msscript_strike reset) starts it over, and so does the failure of the hold its until names.
//   info_ms_monster: a placed monster the strike owns (a reset brings it back).
//       monster     the monster script (required); angles, the way it faces
//       wake        sight (default): it comes when a living player is within ST_MONSTER_NEAR, its own AI does the rest;
//                   fired: it comes only when fired (or by when enter or seen)
//       target      fired when it dies
//     Do not use the msscript_monster key on it: pickups.cpp would place a second monster.
//   info_ms_objective: a line for every player and a counter (default when: start).
//       message     what players read when it starts
//       need        how many fires complete it (default 1; 2 is the two-switch door). A fire counts whatever its state,
//                   except the one that starts a "when fired" objective. Buttons that feed it want wait -1
//       done        what players read when it completes (default "Objective complete")
//       step        its number: the objective line's order
//     The running ones are a line on every player's HUD, top left (ObjectiveLine): sent when it changes, a second after
//     a join or a spawn, and every ST_LINE_EVERY seconds; the player command objective (or /objective in chat) prints it.
//     A game that says so (userinfo _msobj) gets them as H9's panel and popups in place of the text (MSObj, ObjTell).
//     One with no message that feeds (target) one with a message reads as that one, with its count ("1 of 2 done") and
//     the done words of the complete ones feeding it.
//   info_ms_hold (a point and a radius) or func_ms_hold (a volume): a timed defence (default when: fired).
//       seconds     how long to hold (default ST_HOLD_SECONDS)
//       doors       closed while it runs
//       message     what players read when it starts; the time left is said at 30, 10 and 5 seconds
//       music       its track while it runs (below, The music)
//     With no living player inside for ST_WIPE_GRACE seconds it fails and waits to be fired again; the info_ms_spawn
//     entities whose until names it start over with it.
//   info_ms_cache: a supply cache, opened with USE (default when: start; fired: it appears when fired). A use tops up the
//   player's guns at once and opens the search window on his own share of its health items, which stays his while it stands.
//       health      an item script (health_lpotion...) or a number of ST_CACHE_HEALTH (default 1 of it; 0 none)
//       ammo        1 (default): each of the player's guns of the classes ammo.cpp gives gets a pickup's share; 0 none
//       uses        player (default): once for each character; or a number of uses in all
//       target      fired when it is first opened
//   info_ms_checkpoint (death.cpp) and arenas and bosses also take when fired: a checkpoint then counts only after it
//   is fired, an arena or a boss starts only when fired.
//
// The genre's rules:
//   - A fight (a running arena, a boss alive) resets when no living player is inside it for ST_WIPE_GRACE seconds (everyone
//     died, or everyone left): its monsters go, its doors open, it waits for the next entry. Cleared arenas stay cleared, and
//     checkpoints stay (death.cpp). Inside is the zone and ST_ZONE_MARGIN, or ST_FIGHT_REACH with a clear line to the zone
//     (InFight): a box inset from its room's walls still holds a player by a wall.
//   - With no player in the strike on the server for ST_EMPTY_RESET seconds, and no human connected at all, the whole strike starts
//     over (arenas, bosses, chests, the clock). A human who is connected but has no character loaded for a while (dead, in the
//     character window, a character changing or loading) does not start it over: what was killed stays dead (the owner, 2026-12-15:
//     the monsters kept coming back after all were killed). When the map's own entities were fired as well and no human is connected, the map reloads
//     (changelevel to itself: EmptyReset, ReloadDue); msscript_strike reset never reloads.
//   - The clock runs from the first fight. The final boss's death says "Strike complete", the time, and gives ST_CREDITS.
// A player in the strike: a human whose character is loaded (bots are left alone).
// Doors are found by target name once the map is up. A func_door needs its Toggle flag (32) to close again after it opened;
// whether a door is open is read from where it stands (its start, and its Starts Open flag), so it is never toggled twice.
//
// The music (design/music-elements.md): one looped track for every human in the strike, sent as the Xash client command
// "mp3 loop sound/music/<file>" ("mp3 stop" to end it), as ts_matchmode's ambient queue sends its own (which never plays on
// an adventure map: music_wanted_here). A file is an mp3 in sound/music, named with or without .mp3 (letters, digits,
// _ - . only). worldspawn's ms_music is the exploring track, from a player's first moment in the strike; a fight's music
// key (an arena's, a boss's, a hold's) plays while it runs, a boss's over an arena's over a hold's. When a fight with a
// track of its own ends well, its success sound plays in ST_MUSIC_AFTER seconds of quiet, then the exploring track; a
// fight that resets goes straight back to it; the strike's completion stops the music. Each player's last command is kept,
// so a track playing is never started again, and a player who joins or comes back mid-fight gets the one playing. Bots are
// never sent anything (the log says what they would get), nor a player whose userinfo says tsm_music 0 (ts_matchmode's
// music command, which also stops the player's mp3).
//
// HUD: the user message MSBoss (below) to a game that says _msboss 1 or more in its userinfo (reTS/cl_dll/ms/bossbar*; an
// unknown user message drops an old TS client).
//
// The numbers are the table just below: the owner's to change.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Script.h"
#include "../character/character.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "in_buttons.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "eventlog.h" // MSEventLog_Notice: the strike's words in the event log
#include "carry_calc.h" // the carry and items keys
#include "stores.h"		// the end chest's and the caches' shares, shown in the search window
#include "h9_uinfo.h" // the one-flag userinfo keys, packed in _h9f or not
extern void (*g_pfnMSGiveItem)(CMSMonster *pMonster, const char *pszItem, int Count); // npcscript.cpp: giveitem (chests.cpp's Carry)
bool MSNote_Banner(edict_t *pEdict, const char *pszSlot, const char *pszText, int Colour, float Hold, int y); // statsheet.cpp

extern gamedll_funcs_t *gpGamedllFuncs;
extern DLL_GLOBAL bool g_fInPrecache;
CBaseEntity *MSHost_Entity(int idx);
void *MSHost_Private(edict_t *pent);
bool ReadBSP(const char *pszMap, char **ppText, int *pLen, byte **ppFile); // spawngate.cpp
const char *Quoted(const char *p, const char *End, char *Out, int Size);	// spawngate.cpp
void MSPickups_AnnounceRolled(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll); // pickups.cpp
void MSAmmo_WaveCleared(const Vector &Center, float Reach, bool Last); // ammo.cpp: a fight's ammo
void MSAmmo_BossPhase(int Boss, void *pMonster, int Phase, const Vector &Center, float Reach);
int MSDifficulty_Count(int Count); // difficulty.cpp: a wave spot's count, by msscript_difficulty and the players
void MSDeath_Signal(const char *pszName);								   // death.cpp: a "when fired" checkpoint of this name counts from now
void MSDeath_StrikeReset();												   // death.cpp: the fired checkpoints wait again
void MSTravel_Signal(const char *pszName);								   // travel.cpp: an exit that waits for this name is open
void MSTravel_StrikeReset();											   // travel.cpp: the opened exits are shut again
void MSBeam_Arrive(CBaseEntity *pEnt);									   // charwindow.cpp: a monster arrives in the transporter's light (the owner,
																		   // 2026-12-15: every strike monster, as the town's NPCs do; arp_h9_beamfx_npc)
int MSAmmo_Topup(CBasePlayer *pPlayer);									   // ammo.cpp: a cache's ammo, one pickup's share for each class
bool MSPickups_Place(const char *pszKind, int Count, const Vector &Origin); // pickups.cpp: an item lying here
bool MSProbe_Bots(); // monprobe.cpp: msscript_probe_bots 1 lets bots count as players, for tests
bool MSChests_OfferPlain(msstore_t *pStore, CBasePlayer *pPlayer, edict_t *pChest, const char *pszTitle, mschesttaken_f pfnTaken); // chests.cpp
bool MSChests_UseClosedNow(CBasePlayer *pPlayer); // chests.cpp: this frame's use key closed the player's search window

//
// The numbers
//
#define ST_ARENA_RADIUS 384.0f // an info_ms_arena's reach when the map gives none (flat)
#define ST_ARENA_HEIGHT 192.0f // and how far above or below it
#define ST_BOSS_RADIUS 640.0f  // a boss arena's
#define ST_BOSS_HEIGHT 256.0f
#define ST_ZONE_MARGIN 32.0f   // a player this far outside a running fight still counts as in it
#define ST_FIGHT_REACH 192.0f  // and this far, with a clear line to the zone: a map's arena box stands inset from its room's
							   // walls (adv_mars's core hall by 64, sheet.mjs's by 128), and a player by a wall, on a catwalk or
							   // behind a crate there is still in the fight; a closed door or a wall between ends it
#define ST_FIRST_WAVE 2.0f	   // seconds from an arena's lock to its first wave
#define ST_WAVE_GAP 4.0f	   // seconds between a cleared wave and the next (an arena's wavegap)
#define ST_SPREAD 48.0f		   // how far apart a wave spot's monsters stand
#define ST_WIPE_GRACE 3.0f	   // seconds a fight waits with no living player inside before it resets
#define ST_EMPTY_RESET 15.0f   // seconds with no player in the strike before the whole strike starts over
#define ST_CREDITS 150		   // the reward for a completed strike, to each player in it
#define ST_CHEST_REACH 112.0f  // the use key reaches the chest this far from the eyes
#define ST_CHEST_ROLLS 2	   // rolls in the end chest for each player (a kill drops no gear: difficulty.cpp)
#define ST_DOOR_RETRY 1.0f	   // seconds before a door that did not move is used again
#define ST_ENTER_RADIUS 256.0f // an encounter's "when enter" reach when the map gives none (flat)
#define ST_ENTER_HEIGHT 128.0f // and how far above or below it
#define ST_SEEN_RANGE 1536.0f  // "when seen": how far a look reaches when the map gives no radius
#define ST_SEEN_CONE 0.5f	   // and how near the middle of the view (the cosine: 60 degrees each side)
#define ST_SPAWN_INTERVAL 6.0f // seconds between an info_ms_spawn's refills (2 was a flood: the owner, 2026-12-15)
#define ST_BURST_MOST 2		   // an info_ms_spawn's first burst never brings more than this at once; the rest come one at a time
#define ST_HIDDEN_RETRY 0.5f   // seconds before a hidden spawn that found every spot in sight looks again
#define ST_HIDDEN_REACH 4096.0f // a player farther than this from a spot does not see it
#define ST_MONSTER_NEAR 1500.0f // a placed monster comes when a living player is this near
#define ST_HOLD_RADIUS 384.0f  // an info_ms_hold's reach when the map gives none
#define ST_HOLD_HEIGHT 192.0f
#define ST_HOLD_SECONDS 60.0f  // and how long it lasts
#define ST_CACHE_HEALTH "health_lpotion" // a cache's health item when its health key is a number (the Field Medkit)
#define ST_SIGNAL_DEPTH 8	   // fires that fire others: at most this deep (a loop in a map stops here)
#define ST_MUSIC_AFTER 4.0f	   // seconds of quiet after a fight with its own track ends well (its success sound), before the exploring track
#define ST_MUSIC_EVERY 0.25f   // how often the players' tracks are compared with the strike's
#define ST_MUSIC_SIZE 64	   // a track's file name, at most
// The objective line (HUD text, top left; ObjectiveLine below). Two channels, used in turn: a HUD message sent again on
// its own channel keeps its first start time in the client (message.cpp finds the same text and returns), so it would
// vanish at the first send's hold time; one on the other channel at the same place replaces it and starts afresh.
// msscript's other HUD text is on channels 0 (auto: skill gains), 3 (the stats) and 4 (pickups, the strike's end);
// AMX Mod X plugins use 1 to 4. Xash has 8 channels (0 auto, 1 to 7).
#define ST_LINE_CHAN_A 5
#define ST_LINE_CHAN_B 6
#define ST_LINE_X 0.02f
#define ST_LINE_Y 0.12f
#define ST_LINE_HOLD 45.0f	// seconds one send stays on the screen
#define ST_LINE_EVERY 30.0f // sent again this often while an objective runs (before the hold ends)
#define ST_LINE_SPAWN 1.0f	// seconds after a join or a spawn before it is sent (the spawn's HUD reset comes first)
#define ST_LINE_WRAP 48		// characters at most on one line of it
#define ST_LINE_SIZE 512
#define OBJ_PROTOCOL 1	// _msobj at least this: the client reads MSObj (its ms/objpanel_calc.h says the message)
#define OBJ_PART 170	// a part of the list in one message, at most (a user message holds 192 bytes)
#define ST_LINE_FALLBACK "Find a way forward" // a running objective with no message of its own or of the one it feeds
// The end chest's tier odds, by weight (Worn, Sound, Fine, Prized, Singular); a kill's drop is 40, 32, 18, 8, 2 (rolls.cpp).
// The player's power shifts them as it shifts a drop's
static const int s_ChestWeights[MSTIERS] = {0, 25, 40, 27, 8};
#define ST_POWER_SHIFT 150.0f // as rolls.cpp's MSROLL_POWER_SHIFT
// The sounds (files the game has)
static const char *s_SndLock = "bloblarm.wav";		   // an arena locks
static const char *s_SndWave = "misc/beep2.wav";	   // a wave starts
static const char *s_SndClear = "misc/successful.wav"; // an arena is cleared, a boss dies
static const char *s_SndWipe = "misc/failed.wav";	   // a fight resets
static const char *s_SndBoss = "bigwarning.wav";	   // a boss comes
static const char *s_SndDone = "misc/successful.wav";  // the strike is complete
static const char *s_ChestModel = "models/misc/treasure.mdl", *s_ChestFallback = "models/ammopack.mdl";
// The boss bar's message (the client's bossbar_calc.h reads it)
#define ST_PROTOCOL 1		// _msboss at least this: the client reads MSBoss
#define ST_BAR_EVERY 0.1f	// at most this often a player's bar is sent
#define ST_BAR_RESEND 5.0f	// and this often when nothing changed
enum
{
	ST_MSG_SHOW = 1, // short health in thousandths (0..1000), byte phase (0: none; the script's NPC_BOSS_PHASE), string name
	ST_MSG_HIDE = 2, // nothing
};
#define ST_BOSS_PHASE_VAR "NPC_BOSS_PHASE"

// The limits
#define ST_ARENAS 16
#define ST_WAVESPOTS 128
#define ST_BOSSES 8
#define ST_CHESTS 8
#define ST_DOORS 64
#define ST_LIVE 128
#define ST_NAME 48
#define ST_LIST 160
#define ST_SPAWNS 96
#define ST_MONSTERS 96
#define ST_OBJECTIVES 32
#define ST_HOLDS 4
#define ST_CACHES 16
#define ST_WATCH 256 // the map's named strike entities whose fires are counted

enum
{
	ST_IDLE,	// waiting for a player
	ST_RUNNING, // locked, its waves or its boss alive
	ST_CLEARED, // done
};

// What starts an entity besides a fire by its name
enum
{
	ST_WHEN_ENTER,
	ST_WHEN_FIRED,
	ST_WHEN_START,
	ST_WHEN_SEEN,
};
static const char *s_WhenName[] = {"enter", "fired", "start", "seen"};

struct zone_t
{
	bool Box; // a brush's box; else a point and a radius
	Vector Mins, Maxs, Origin;
	float Radius, Height;
};

struct arena_t
{
	char Name[ST_NAME], Message[96], Music[ST_MUSIC_SIZE];
	zone_t Zone;
	char Doors[ST_LIST], Exits[ST_LIST], Target[ST_NAME];
	float WaveGap;
	int When;		// ST_WHEN_ENTER or ST_WHEN_FIRED
	int Waves;		// its highest wave number
	int State;
	int Wave;		// the wave running (1..Waves)
	float WaveAt;	// when it starts (its spots' delays count from here)
	bool Said;		// its "Wave N of M" said
	float EmptySince;
};
static arena_t s_Arenas[ST_ARENAS];
static int s_nArenas;

struct wavespot_t
{
	char ArenaName[ST_NAME], Monster[64];
	int Arena; // resolved
	int Wave, Count;
	float Delay, Spread;
	Vector Origin, Angles;
	bool Done; // spawned in this run of its wave
	mscarry_t Carry[MSCARRY_MAX];
	int nCarry;
};
static wavespot_t s_Spots[ST_WAVESPOTS];
static int s_nSpots;

struct boss_t
{
	char Name[ST_NAME], Monster[64], Title[ST_NAME], Music[ST_MUSIC_SIZE];
	zone_t Zone;
	Vector Origin, Angles;
	char Doors[ST_LIST], Exits[ST_LIST], Target[ST_NAME];
	float Health;
	bool Final;
	int When; // ST_WHEN_ENTER or ST_WHEN_FIRED
	int State;
	edict_t *pEdict;
	void *pMonster;
	float MaxSeen; // the most health seen: the bar's whole
	float EmptySince;
	mscarry_t Carry[MSCARRY_MAX];
	int nCarry;
};
static boss_t s_Bosses[ST_BOSSES];
static int s_nBosses;

struct share_t
{
	char Id[64];
	bool Stocked; // its store (ChestStore) was filled, at the player's first USE: the rolls rolled for him, then the items
	int Left; // rolls that go into it (the chest's Rolls)
	int ItemLeft[MSCARRY_MAX]; // of each of the chest's items, how many go into it (rolled as the chest appears)
};
struct chest_t
{
	char BossName[ST_NAME];
	Vector Origin, Angles;
	edict_t *pEdict;
	void *pPrivate;
	share_t Shares[MAXPLAYERS];
	int nShares;
	int Rolls; // the rolls of gear for each player
	mscarry_t Items[MSCARRY_MAX]; // and the items
	int nItems;
};
static chest_t s_Chests[ST_CHESTS];
static int s_nChests;

struct live_t // a monster a fight spawned
{
	int Arena; // the arena's index; -1 for none
	int Spawn; // the info_ms_spawn's index; -1 for none
	edict_t *pEdict;
	void *pMonster;
};
static live_t s_Live[ST_LIVE];

struct spawn_t // info_ms_spawn
{
	char Name[ST_NAME], Monster[64], Target[ST_NAME], Until[ST_NAME];
	Vector Origin, Angles;
	zone_t Zone;
	int When, Count, MaxLive, Total;
	float Delay, Spread, Interval;
	bool Hidden;
	int State;
	float NextAt;					// the next burst or refill
	int Made, Killed;				// in this run
	int TotalNow, MaxNow, BurstNow; // this run's, through the difficulty
	bool Stopped;					// its until came
	bool UntilFired;				// its until's name was fired (a name no msscript entity has)
	mscarry_t Carry[MSCARRY_MAX];
	int nCarry;
};
static spawn_t s_Spawns[ST_SPAWNS];
static int s_nSpawns;

struct placed_t // info_ms_monster
{
	char Name[ST_NAME], Monster[64], Target[ST_NAME];
	Vector Origin, Angles;
	zone_t Zone;
	int When;
	bool WakeFired; // wake fired: not there until fired
	bool Woken;		// fired
	int State;		// ST_IDLE not there yet, ST_RUNNING there, ST_CLEARED dead
	edict_t *pEdict;
	void *pMonster;
	mscarry_t Carry[MSCARRY_MAX];
	int nCarry;
};
static placed_t s_Placed[ST_MONSTERS];
static int s_nPlaced;

struct objective_t // info_ms_objective
{
	char Name[ST_NAME], Message[128], Done[128], Target[ST_NAME];
	zone_t Zone;
	int When, Need, Step;
	int State, Have;
};
static objective_t s_Objectives[ST_OBJECTIVES];
static int s_nObjectives;

struct objline_t // a player's objective line
{
	float SentAt, DueAt; // last sent; when it is due again (0: at the next ST_LINE_EVERY)
	int Chan;			 // the channel it was last sent on
	bool Shown;			 // the player has a line on the screen
	bool WasMember, WasAlive;
	const char *pszWhy; // why it is due (the log's word)
};
static objline_t s_Line[MAXPLAYERS + 1];
static char s_LineText[ST_LINE_SIZE]; // the line now (empty: no objective runs)
static char s_ListText[ST_LINE_SIZE]; // the same for H9's panel: a row for each, its kind first (LineAdd)
static int s_MsgObj;				  // MSObj
static int s_LineSends;				  // lines sent since the map started (msscript_strike status)

struct hold_t // info_ms_hold, func_ms_hold
{
	char Name[ST_NAME], Message[96], Doors[ST_LIST], Target[ST_NAME], Music[ST_MUSIC_SIZE];
	zone_t Zone;
	int When;
	float Seconds;
	int State;
	float EndAt, EmptySince;
	int Said; // the last mark of the time left said
};
static hold_t s_Holds[ST_HOLDS];
static int s_nHolds;

struct cache_t // info_ms_cache
{
	char Name[ST_NAME], Health[64], Target[ST_NAME];
	Vector Origin, Angles;
	zone_t Zone;
	int When, HealthCount, Uses; // Uses 0: once for each character
	bool Ammo;
	int State; // ST_IDLE not there, ST_RUNNING there, ST_CLEARED emptied
	int Used;
	char Ids[MAXPLAYERS][64];
	int nIds;
	edict_t *pEdict;
	void *pPrivate;
};
static cache_t s_Caches[ST_CACHES];
static int s_nCaches;
static float s_CacheLook[ST_CACHES]; // when a used-up cache next looks whether its shares are empty

struct watch_t // a named strike entity of the map's: its fires as reTS's CMSSignal counts them
{
	edict_t *pEdict;
	char Name[ST_NAME];
	int Seen;
};
static watch_t s_Watch[ST_WATCH];
static int s_nWatch;
static bool s_WatchFound;
static int s_Members; // players in the strike this frame
static int s_SignalDepth;

struct door_t
{
	char Name[ST_NAME];
	edict_t *pEdict;
	void *pPrivate;
	Vector StartOrigin, StartAngles;
	bool Wall;		 // func_wall_toggle: open while it is off
	bool StartsOpen; // the state it stood in when the map came up
	float NextTry;
};
static door_t s_Doors[ST_DOORS];
static int s_nDoors;
static bool s_DoorsFound;

struct barstate_t
{
	void *pBound;
	bool Shown;
	int Sent; // what was last sent: health thousandths * 256 + phase
	char SentName[ST_NAME];
	float SentAt;
};
static barstate_t s_Bar[MAXPLAYERS + 1];
static bool s_UseWasDown[MAXPLAYERS + 1];

static int s_FiredCps;	  // the map's checkpoints that wait for a fire (death.cpp keeps them; the strike's bus fires them)
static bool s_Loaded;	  // the map's entities were read
static float s_ClockAt;	  // the strike's clock started (0: not yet)
static bool s_Complete;
static bool s_Dirty;	  // anything moved from its start
static float s_EmptySince;
// The empty-server reset reloads the map (changelevel) when the map's own entities moved (a door, a lamp, a trigger_once
// a relay killed), which ResetAll cannot put back: only with no human connected at all, once a member played since the
// map started (a server of bots never reloads, so a reload cannot loop), and once (ReloadDue)
static bool s_MapFired;	  // a game entity of the map's was used by the strike, or fired one of the strike's (since the map start)
static bool s_HadMember;  // a member was in the strike since the map start
static bool s_Reloading;  // the changelevel is sent
static int s_MsgBoss;
static const char *s_ChestModelUsed;
// The music (The music, above)
static char s_MusicExplore[ST_MUSIC_SIZE];	   // worldspawn's ms_music
static float s_MusicQuietUntil;				   // a fight with its own track ended well: quiet until then
static char s_MusicSent[MAXPLAYERS + 1][ST_MUSIC_SIZE];	   // each player's last command: the track looping, or empty (stopped, or nothing yet)
static float s_MusicNext;					   // the next comparison
static int s_MusicSends;					   // commands since the map started (msscript_strike status)

//
// Small things
//
static void Copy(char *pDest, const char *pszSrc, int Size)
{
	strncpy(pDest, pszSrc ? pszSrc : "", Size - 1);
	pDest[Size - 1] = 0;
}

// A map's music key as the file name sent to the client: letters, digits, _ - . only (it goes into a client command), an mp3,
// ".mp3" added when the key has no extension. False (Out empty) for an empty key or one that is no plain mp3 name
static bool MusicName(const char *pszKey, char *Out, int Size)
{
	Out[0] = 0;
	if (!pszKey || !pszKey[0])
		return false;
	for (const char *p = pszKey; *p; p++)
		if (!isalnum((unsigned char)*p) && *p != '_' && *p != '-' && *p != '.')
			return false;
	const char *pszDot = strrchr(pszKey, '.');
	if (pszDot && stricmp(pszDot, ".mp3"))
		return false;
	int Len = (int)strlen(pszKey) + (pszDot ? 0 : 4);
	if (Len >= Size || pszKey[0] == '.')
		return false;
	_snprintf(Out, Size - 1, "%s%s", pszKey, pszDot ? "" : ".mp3");
	Out[Size - 1] = 0;
	return true;
}

// Whether a list of names ("door1 door2", "door1,door2") holds a name
static bool ListHas(const char *pszList, const char *pszName)
{
	if (!pszList || !pszName || !pszName[0])
		return false;
	size_t Len = strlen(pszName);
	const char *p = pszList;
	while (*p)
	{
		while (*p == ' ' || *p == ',' || *p == ';' || *p == '\t')
			p++;
		const char *s = p;
		while (*p && *p != ' ' && *p != ',' && *p != ';' && *p != '\t')
			p++;
		if ((size_t)(p - s) == Len && !strnicmp(s, pszName, Len))
			return true;
	}
	return false;
}

// Calls Fn for each name of a list
static void ForNames(const char *pszList, void (*Fn)(const char *))
{
	char Name[ST_NAME];
	const char *p = pszList;
	while (p && *p)
	{
		while (*p == ' ' || *p == ',' || *p == ';' || *p == '\t')
			p++;
		int n = 0;
		while (*p && *p != ' ' && *p != ',' && *p != ';' && *p != '\t')
		{
			if (n < ST_NAME - 1)
				Name[n++] = *p;
			p++;
		}
		Name[n] = 0;
		if (n)
			Fn(Name);
	}
}

static int ParseWhen(const char *psz, int Default)
{
	for (int w = 0; w < (int)(sizeof(s_WhenName) / sizeof(s_WhenName[0])); w++)
		if (psz && !stricmp(psz, s_WhenName[w]))
			return w;
	return Default;
}

static bool InZone(const zone_t &Z, const Vector &P, float Margin)
{
	if (Z.Box)
		return P.x >= Z.Mins.x - Margin && P.x <= Z.Maxs.x + Margin && P.y >= Z.Mins.y - Margin && P.y <= Z.Maxs.y + Margin &&
			   P.z >= Z.Mins.z - Margin - 36 && P.z <= Z.Maxs.z + Margin + 36; // the hull's middle is 36 above the feet
	float dx = P.x - Z.Origin.x, dy = P.y - Z.Origin.y, dz = P.z - Z.Origin.z, R = Z.Radius + Margin;
	return dx * dx + dy * dy <= R * R && dz <= Z.Height + Margin && dz >= -Z.Height - Margin;
}

// A player in the strike: a human whose character is loaded, on an adventure map
static CBasePlayer *Member(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	if (!pEnt || !pEnt->IsPlayer())
		return NULL;
	CBasePlayer *pPlayer = (CBasePlayer *)pEnt;
	if (FBitSet(pPlayer->pev->flags, FL_FAKECLIENT) ? !MSProbe_Bots() : pPlayer->m_CharacterState != CHARSTATE_LOADED) // bots: only in a test (msscript_probe_bots)
		return NULL;
	return pPlayer;
}

static bool Alive(CBasePlayer *pPlayer)
{
	entvars_t *pev = pPlayer->pev;
	return pev->deadflag == DEAD_NO && pev->health > 0 && !pev->iuser1 && !(pev->effects & EF_NODRAW);
}

// Whether a living member stands in the zone
static bool AnyoneIn(const zone_t &Z, float Margin)
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = Member(idx);
		if (pPlayer && Alive(pPlayer) && InZone(Z, pPlayer->pev->origin, Margin))
			return true;
	}
	return false;
}

// The zone's point nearest to P (P itself when inside; a radius zone flat, its height kept within Height)
static Vector ZoneNearest(const zone_t &Z, const Vector &P)
{
	if (Z.Box)
		return Vector(max(Z.Mins.x, min(P.x, Z.Maxs.x)), max(Z.Mins.y, min(P.y, Z.Maxs.y)), max(Z.Mins.z, min(P.z, Z.Maxs.z)));
	Vector Flat(P.x - Z.Origin.x, P.y - Z.Origin.y, 0);
	float d = Flat.Length();
	Vector Out = d > Z.Radius && d > 0 ? Z.Origin + Flat * (Z.Radius / d) : Vector(P.x, P.y, Z.Origin.z);
	Out.z = max(Z.Origin.z - Z.Height, min(P.z, Z.Origin.z + Z.Height));
	return Out;
}

// Whether a player is still in a running fight: within ST_ZONE_MARGIN of its zone, or within ST_FIGHT_REACH with a clear
// line (no wall, no closed door) to the zone's nearest point. The zone's own edge stays the way in (AnyoneIn, margin 0)
static bool InFight(const zone_t &Z, CBasePlayer *pPlayer)
{
	const Vector &P = pPlayer->pev->origin;
	if (InZone(Z, P, ST_ZONE_MARGIN))
		return true;
	if (!InZone(Z, P, ST_FIGHT_REACH))
		return false;
	TraceResult tr;
	UTIL_TraceLine(P, ZoneNearest(Z, P), ignore_monsters, pPlayer->edict(), &tr);
	return !tr.fStartSolid && !tr.fAllSolid && tr.flFraction >= 1.0f;
}

// Whether a living member is still in a running fight (InFight)
static bool AnyoneInFight(const zone_t &Z)
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = Member(idx);
		if (pPlayer && Alive(pPlayer) && InFight(Z, pPlayer))
			return true;
	}
	return false;
}

// Whether any member is alive, anywhere (a fight that resets says why)
static bool AnyoneAlive()
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = Member(idx);
		if (pPlayer && Alive(pPlayer))
			return true;
	}
	return false;
}

// Words to the members: in the zone only (pZone), or all
// A sound of the strike, for one player: it ends the alarms still sounding first (a second boss, a reset), so they never stack,
// and it plays once whatever the file says (bigwarning.wav has a loop mark: played plainly it sounded until the map changed)
#define ST_SND_ONCE (1 << 10) // the engine's SND_STOP_LOOPING (host/sounds.cpp's SND_PLAY_ONCE)
static void StrikeSound(edict_t *pEdict, const char *pszSound)
{
	EMIT_SOUND_DYN2(pEdict, CHAN_STATIC, s_SndLock, 0, ATTN_NONE, SND_STOP, PITCH_NORM);
	EMIT_SOUND_DYN2(pEdict, CHAN_STATIC, s_SndBoss, 0, ATTN_NONE, SND_STOP, PITCH_NORM);
	EMIT_SOUND_DYN2(pEdict, CHAN_STATIC, pszSound, 1.0f, ATTN_NONE, ST_SND_ONCE, PITCH_NORM);
}

static void Say(const zone_t *pZone, const char *pszText, const char *pszSound, bool Urgent = false)
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = Member(idx);
		if (!pPlayer || (pZone && !InZone(*pZone, pPlayer->pev->origin, ST_ZONE_MARGIN + 256)))
			continue;
		if (pszText && pszText[0])
			MSEventLog_Notice(pPlayer->edict(), MSLOG_OBJECTIVE, pszText, Urgent);
		if (pszSound && pszSound[0])
			StrikeSound(pPlayer->edict(), pszSound);
	}
}

static CMSMonster *LiveMonster(edict_t *pEdict, void *pMonster)
{
	if (!pEdict || pEdict->free || (pEdict->v.flags & FL_KILLME))
		return NULL;
	CBaseEntity *pNow = (CBaseEntity *)MSHost_Private(pEdict);
	if (!pNow || (void *)pNow != pMonster || !pNow->IsMSMonster() || !pNow->IsAlive())
		return NULL;
	return (CMSMonster *)pNow;
}

static void Remove(edict_t *pEdict, void *pMonster)
{
	if (pEdict && !pEdict->free && MSHost_Private(pEdict) == pMonster)
		UTIL_Remove((CBaseEntity *)pMonster);
}

// The game's own Use on its entities with this target name (a door, a wall, a mapper's target)
static void UseGame(edict_t *pEdict)
{
	if (gpGamedllFuncs && gpGamedllFuncs->dllapi_table && gpGamedllFuncs->dllapi_table->pfnUse && pEdict && !pEdict->free && pEdict->pvPrivateData)
		gpGamedllFuncs->dllapi_table->pfnUse(pEdict, INDEXENT(0));
}
// The strike's own classes (and the checkpoints): read from the map, fired through Signal, never used as game entities
static bool OurClass(edict_t *pEnt)
{
	const char *psz = STRING(pEnt->v.classname);
	return psz && (!strnicmp(psz, "info_ms_", 8) || !strnicmp(psz, "func_ms_", 8));
}
static void Signal(const char *pszName, const char *pszFrom);
static void Fire(const char *pszTarget)
{
	if (!pszTarget || !pszTarget[0])
		return;
	for (edict_t *pEnt = FIND_ENTITY_BY_STRING(NULL, "targetname", pszTarget); !FNullEnt(pEnt); pEnt = FIND_ENTITY_BY_STRING(pEnt, "targetname", pszTarget))
		if (!OurClass(pEnt))
		{
			UseGame(pEnt);
			s_MapFired = true;
		}
	ALERT(at_console, "msscript: strike fires %s\n", pszTarget);
	Signal(pszTarget, "the strike");
}

static void StartClock()
{
	if (!s_ClockAt)
		s_ClockAt = gpGlobals->time;
	s_Dirty = true;
}

//
// What monsters carry and chests hold besides their rolls (carry_calc.h)
//
// A carry or items key's list; an item that has no script is left out with a console line
static int CarryList(const char *pszText, mscarry_t *pOut, const char *pszClass, const Vector &Origin)
{
	mscarry_t All[MSCARRY_MAX];
	int n = MSCarry_Parse(pszText, All, MSCARRY_MAX), Kept = 0;
	for (int i = 0; i < n; i++)
		if (MSItem_Kind(All[i].Item))
			pOut[Kept++] = All[i];
		else
			ALERT(at_console, "msscript: a %s at %.0f %.0f %.0f names %s, which is no item script; left out\n", pszClass, Origin.x, Origin.y, Origin.z, All[i].Item);
	return Kept;
}
// A monster that came: what it carries goes into its body (chests.cpp's Carry, as a script's giveitem)
static void GiveCarry(CMSMonster *pMonster, const mscarry_t *pList, int n)
{
	for (int i = 0; pMonster && g_pfnMSGiveItem && i < n; i++)
	{
		int Count = MSCarry_Count(pList[i], RANDOM_FLOAT(0, 100), RANDOM_FLOAT(0, 1));
		if (Count > 0)
		{
			g_pfnMSGiveItem(pMonster, pList[i].Item, Count);
			ALERT(at_aiconsole, "msscript: %s carries %d %s\n", pMonster->DisplayName(), Count, pList[i].Item);
		}
	}
}

//
// Reading the map
//
// A brush entity's box: its model's bounds (the BSP's models lump, the 15th; 64 bytes a model, mins and maxs first)
static bool ModelBox(const byte *pFile, int Model, const Vector &Origin, Vector &Mins, Vector &Maxs)
{
	const int *pHeader = (const int *)pFile;
	int Ofs = pHeader[1 + 14 * 2], Len = pHeader[2 + 14 * 2];
	if (Model <= 0 || Ofs <= 0 || (Model + 1) * 64 > Len)
		return false;
	const float *f = (const float *)(pFile + Ofs + Model * 64);
	Mins = Vector(f[0], f[1], f[2]) + Origin;
	Maxs = Vector(f[3], f[4], f[5]) + Origin;
	return true;
}

// An entity's music key: a plain mp3 name of a file the game has, else none (said in the log)
static bool FileThere(const char *pszPath);
static void MapMusic(const char *pszKey, char *Out, const char *pszClass, const char *pszName)
{
	if (!MusicName(pszKey, Out, ST_MUSIC_SIZE))
		ALERT(at_console, "msscript: %s %s has music \"%s\", which is no plain mp3 name (letters, digits, _ - .); no music\n", pszClass, pszName, pszKey);
	else if (!FileThere(UTIL_VarArgs("sound/music/%s", Out)))
	{
		ALERT(at_console, "msscript: %s %s has music %s, which is not in sound/music; no music\n", pszClass, pszName, Out);
		Out[0] = 0;
	}
}

static void ReadMap(const char *pszMap)
{
	char *pText;
	int Len;
	byte *pFile;
	if (!ReadBSP(pszMap, &pText, &Len, &pFile))
		return;
	const char *p = pText, *End = pText + Len;
	while (p < End)
	{
		while (p < End && *p != '{')
			p++;
		if (p >= End)
			break;
		p++;
		char Class[64] = "", Name[ST_NAME] = "", Monster[64] = "", Title[ST_NAME] = "", Message[128] = "";
		char Until[ST_NAME] = "", Done[128] = "", HealthText[64] = "", Uses[16] = "", WhenText[16] = "", Wake[16] = "";
		char MusicKey[ST_MUSIC_SIZE] = "", CarryText[256] = "", ItemsText[256] = "";
		int Rolls = ST_CHEST_ROLLS;
		int MaxLive = -1, Total = -1, Need = 1, Step = 0, Hidden = 1, Ammo = 1;
		float Interval = ST_SPAWN_INTERVAL, Seconds = ST_HOLD_SECONDS;
		char Doors[ST_LIST] = "", Exits[ST_LIST] = "", Target[ST_NAME] = "", ArenaName[ST_NAME] = "", BossName[ST_NAME] = "";
		Vector Origin(0, 0, 0), Angles(0, 0, 0);
		float Radius = -1, Height = -1, WaveGap = ST_WAVE_GAP, Delay = 0, Spread = ST_SPREAD, Health = 0;
		int Model = 0, Wave = 1, Count = 1;
		bool Final = true;
		char Key[64], Value[256];
		while (p < End)
		{
			const char *q = Quoted(p, End, Key, sizeof(Key));
			if (!q)
			{
				while (p < End && *p != '}')
					p++;
				p++;
				break;
			}
			q = Quoted(q, End, Value, sizeof(Value));
			if (!q)
				break;
			p = q;
			if (!stricmp(Key, "classname"))
				Copy(Class, Value, sizeof(Class));
			else if (!stricmp(Key, "origin"))
				sscanf(Value, "%f %f %f", &Origin.x, &Origin.y, &Origin.z);
			else if (!stricmp(Key, "angles"))
				sscanf(Value, "%f %f %f", &Angles.x, &Angles.y, &Angles.z);
			else if (!stricmp(Key, "angle"))
				Angles.y = (float)atof(Value);
			else if (!stricmp(Key, "model") && Value[0] == '*')
				Model = atoi(Value + 1);
			else if (!stricmp(Key, "targetname"))
				Copy(Name, Value, sizeof(Name));
			else if (!stricmp(Key, "radius"))
				Radius = (float)atof(Value);
			else if (!stricmp(Key, "height"))
				Height = (float)atof(Value);
			else if (!stricmp(Key, "doors"))
				Copy(Doors, Value, sizeof(Doors));
			else if (!stricmp(Key, "exits"))
				Copy(Exits, Value, sizeof(Exits));
			else if (!stricmp(Key, "target"))
				Copy(Target, Value, sizeof(Target));
			else if (!stricmp(Key, "wavegap"))
				WaveGap = max(0.0f, (float)atof(Value));
			else if (!stricmp(Key, "message"))
				Copy(Message, Value, sizeof(Message));
			else if (!stricmp(Key, "arena"))
				Copy(ArenaName, Value, sizeof(ArenaName));
			else if (!stricmp(Key, "boss"))
				Copy(BossName, Value, sizeof(BossName));
			else if (!stricmp(Key, "wave"))
				Wave = max(1, atoi(Value));
			else if (!stricmp(Key, "monster"))
				Copy(Monster, Value, sizeof(Monster));
			else if (!stricmp(Key, "count"))
				Count = max(1, min(16, atoi(Value)));
			else if (!stricmp(Key, "delay"))
				Delay = max(0.0f, (float)atof(Value));
			else if (!stricmp(Key, "spread"))
				Spread = max(0.0f, (float)atof(Value));
			else if (!stricmp(Key, "name"))
				Copy(Title, Value, sizeof(Title));
			else if (!stricmp(Key, "health"))
			{
				Health = max(0.0f, (float)atof(Value));
				Copy(HealthText, Value, sizeof(HealthText));
			}
			else if (!stricmp(Key, "final"))
				Final = atoi(Value) != 0;
			else if (!stricmp(Key, "when"))
				Copy(WhenText, Value, sizeof(WhenText));
			else if (!stricmp(Key, "maxlive"))
				MaxLive = max(1, min(16, atoi(Value)));
			else if (!stricmp(Key, "interval"))
				Interval = max(0.1f, (float)atof(Value));
			else if (!stricmp(Key, "total"))
				Total = max(1, min(500, atoi(Value)));
			else if (!stricmp(Key, "until"))
				Copy(Until, Value, sizeof(Until));
			else if (!stricmp(Key, "hidden"))
				Hidden = atoi(Value);
			else if (!stricmp(Key, "need"))
				Need = max(1, min(64, atoi(Value)));
			else if (!stricmp(Key, "done"))
				Copy(Done, Value, sizeof(Done));
			else if (!stricmp(Key, "step"))
				Step = atoi(Value);
			else if (!stricmp(Key, "seconds"))
				Seconds = max(1.0f, (float)atof(Value));
			else if (!stricmp(Key, "wake"))
				Copy(Wake, Value, sizeof(Wake));
			else if (!stricmp(Key, "ammo"))
				Ammo = atoi(Value);
			else if (!stricmp(Key, "uses"))
				Copy(Uses, Value, sizeof(Uses));
			else if (!stricmp(Key, "music") || !stricmp(Key, "ms_music"))
				Copy(MusicKey, Value, sizeof(MusicKey));
			else if (!stricmp(Key, "carry"))
				Copy(CarryText, Value, sizeof(CarryText));
			else if (!stricmp(Key, "items"))
				Copy(ItemsText, Value, sizeof(ItemsText));
			else if (!stricmp(Key, "rolls"))
				Rolls = max(0, min(8, atoi(Value)));
		}
		char Music[ST_MUSIC_SIZE] = "";
		if (MusicKey[0])
			MapMusic(MusicKey, Music, Class, Name);
		if (!stricmp(Class, "worldspawn"))
		{
			Copy(s_MusicExplore, Music, sizeof(s_MusicExplore));
			continue;
		}
		if (WhenText[0] && ParseWhen(WhenText, -1) < 0)
			ALERT(at_console, "msscript: a %s at %.0f %.0f %.0f has when \"%s\", which is none of enter, fired, start, seen; its default is used\n", Class, Origin.x, Origin.y, Origin.z, WhenText);
		// an encounter's zone for when enter and when seen: a point and a radius
		zone_t Near;
		memset(&Near, 0, sizeof(Near));
		Near.Origin = Origin;
		Near.Radius = Radius > 8 ? Radius : ST_ENTER_RADIUS;
		Near.Height = Height > 8 ? Height : ST_ENTER_HEIGHT;
		bool BrushArena = !stricmp(Class, "func_ms_arena"), PointArena = !stricmp(Class, "info_ms_arena");
		if ((BrushArena || PointArena) && s_nArenas < ST_ARENAS)
		{
			if (!Name[0])
			{
				ALERT(at_console, "msscript: an arena at %.0f %.0f %.0f has no targetname, its waves cannot name it; left out\n", Origin.x, Origin.y, Origin.z);
				continue;
			}
			arena_t &A = s_Arenas[s_nArenas];
			memset(&A, 0, sizeof(A));
			Copy(A.Name, Name, sizeof(A.Name));
			Copy(A.Message, Message, sizeof(A.Message));
			Copy(A.Music, Music, sizeof(A.Music));
			Copy(A.Doors, Doors, sizeof(A.Doors));
			Copy(A.Exits, Exits, sizeof(A.Exits));
			Copy(A.Target, Target, sizeof(A.Target));
			A.WaveGap = WaveGap;
			A.When = ParseWhen(WhenText, ST_WHEN_ENTER) == ST_WHEN_FIRED ? ST_WHEN_FIRED : ST_WHEN_ENTER;
			A.Zone.Origin = Origin;
			if (BrushArena)
			{
				A.Zone.Box = ModelBox(pFile, Model, Origin, A.Zone.Mins, A.Zone.Maxs);
				if (!A.Zone.Box)
				{
					ALERT(at_console, "msscript: arena %s is a brush entity whose model *%d is not in the map; left out\n", Name, Model);
					continue;
				}
				A.Zone.Origin = (A.Zone.Mins + A.Zone.Maxs) * 0.5f;
			}
			A.Zone.Radius = Radius > 8 ? Radius : ST_ARENA_RADIUS;
			A.Zone.Height = Height > 8 ? Height : ST_ARENA_HEIGHT;
			s_nArenas++;
		}
		else if (!stricmp(Class, "info_ms_wave") && s_nSpots < ST_WAVESPOTS)
		{
			if (!ArenaName[0] || !Monster[0])
			{
				ALERT(at_console, "msscript: an info_ms_wave at %.0f %.0f %.0f lacks its arena or its monster; left out\n", Origin.x, Origin.y, Origin.z);
				continue;
			}
			wavespot_t &W = s_Spots[s_nSpots++];
			memset(&W, 0, sizeof(W));
			Copy(W.ArenaName, ArenaName, sizeof(W.ArenaName));
			Copy(W.Monster, Monster, sizeof(W.Monster));
			W.Arena = -1;
			W.Wave = Wave;
			W.Count = Count;
			W.Delay = Delay;
			W.Spread = Spread;
			W.Origin = Origin;
			W.Angles = Vector(0, Angles.y, 0);
			W.nCarry = CarryList(CarryText, W.Carry, Class, Origin);
		}
		else if (!stricmp(Class, "info_ms_boss") && s_nBosses < ST_BOSSES)
		{
			if (!Monster[0])
			{
				ALERT(at_console, "msscript: an info_ms_boss at %.0f %.0f %.0f names no monster; left out\n", Origin.x, Origin.y, Origin.z);
				continue;
			}
			boss_t &B = s_Bosses[s_nBosses++];
			memset(&B, 0, sizeof(B));
			Copy(B.Name, Name, sizeof(B.Name));
			Copy(B.Monster, Monster, sizeof(B.Monster));
			Copy(B.Title, Title, sizeof(B.Title));
			Copy(B.Music, Music, sizeof(B.Music));
			Copy(B.Doors, Doors, sizeof(B.Doors));
			Copy(B.Exits, Exits, sizeof(B.Exits));
			Copy(B.Target, Target, sizeof(B.Target));
			B.Origin = Origin;
			B.Angles = Vector(0, Angles.y, 0);
			B.Zone.Origin = Origin;
			B.Zone.Radius = Radius > 8 ? Radius : ST_BOSS_RADIUS;
			B.Zone.Height = Height > 8 ? Height : ST_BOSS_HEIGHT;
			B.Health = Health;
			B.Final = Final;
			B.When = ParseWhen(WhenText, ST_WHEN_ENTER) == ST_WHEN_FIRED ? ST_WHEN_FIRED : ST_WHEN_ENTER;
			B.nCarry = CarryList(CarryText, B.Carry, Class, Origin);
		}
		else if (!stricmp(Class, "info_ms_spawn") && s_nSpawns < ST_SPAWNS)
		{
			if (!Monster[0])
			{
				ALERT(at_console, "msscript: an info_ms_spawn at %.0f %.0f %.0f names no monster; left out\n", Origin.x, Origin.y, Origin.z);
				continue;
			}
			spawn_t &S = s_Spawns[s_nSpawns++];
			memset(&S, 0, sizeof(S));
			Copy(S.Name, Name, sizeof(S.Name));
			Copy(S.Monster, Monster, sizeof(S.Monster));
			Copy(S.Target, Target, sizeof(S.Target));
			Copy(S.Until, Until, sizeof(S.Until));
			S.Origin = Origin;
			S.Angles = Vector(0, Angles.y, 0);
			S.Zone = Near;
			S.When = ParseWhen(WhenText, ST_WHEN_FIRED);
			if (S.When == ST_WHEN_SEEN && Radius <= 8)
				S.Zone.Radius = ST_SEEN_RANGE;
			S.Count = Count;
			S.MaxLive = MaxLive > 0 ? MaxLive : Count;
			S.Total = Total > 0 ? Total : Count;
			S.Delay = Delay;
			S.Spread = Spread;
			S.Interval = Interval;
			S.Hidden = Hidden != 0;
			S.nCarry = CarryList(CarryText, S.Carry, Class, Origin);
			if (S.When == ST_WHEN_FIRED && !S.Name[0])
				ALERT(at_console, "msscript: info_ms_spawn at %.0f %.0f %.0f waits for a fire but has no targetname: only the console can start it\n", Origin.x, Origin.y, Origin.z);
		}
		else if (!stricmp(Class, "info_ms_monster") && s_nPlaced < ST_MONSTERS)
		{
			if (!Monster[0])
			{
				ALERT(at_console, "msscript: an info_ms_monster at %.0f %.0f %.0f names no monster; left out\n", Origin.x, Origin.y, Origin.z);
				continue;
			}
			placed_t &M = s_Placed[s_nPlaced++];
			memset(&M, 0, sizeof(M));
			Copy(M.Name, Name, sizeof(M.Name));
			Copy(M.Monster, Monster, sizeof(M.Monster));
			Copy(M.Target, Target, sizeof(M.Target));
			M.Origin = Origin;
			M.Angles = Vector(0, Angles.y, 0);
			M.Zone = Near;
			M.WakeFired = !stricmp(Wake, "fired");
			M.nCarry = CarryList(CarryText, M.Carry, Class, Origin);
			M.When = ParseWhen(WhenText, M.WakeFired ? ST_WHEN_FIRED : ST_WHEN_ENTER);
			if (M.When == ST_WHEN_SEEN && Radius <= 8)
				M.Zone.Radius = ST_SEEN_RANGE;
			if (Wake[0] && stricmp(Wake, "fired") && stricmp(Wake, "sight"))
				ALERT(at_console, "msscript: info_ms_monster %s has wake \"%s\", which is neither sight nor fired; sight is used\n", Name, Wake);
		}
		else if (!stricmp(Class, "info_ms_objective") && s_nObjectives < ST_OBJECTIVES)
		{
			objective_t &O = s_Objectives[s_nObjectives++];
			memset(&O, 0, sizeof(O));
			Copy(O.Name, Name, sizeof(O.Name));
			Copy(O.Message, Message, sizeof(O.Message));
			Copy(O.Done, Done, sizeof(O.Done));
			Copy(O.Target, Target, sizeof(O.Target));
			O.Zone = Near;
			O.When = ParseWhen(WhenText, ST_WHEN_START);
			if (O.When == ST_WHEN_SEEN && Radius <= 8)
				O.Zone.Radius = ST_SEEN_RANGE;
			O.Need = Need;
			O.Step = Step;
		}
		else if ((!stricmp(Class, "info_ms_hold") || !stricmp(Class, "func_ms_hold")) && s_nHolds < ST_HOLDS)
		{
			hold_t &H = s_Holds[s_nHolds];
			memset(&H, 0, sizeof(H));
			Copy(H.Name, Name, sizeof(H.Name));
			Copy(H.Message, Message, sizeof(H.Message));
			Copy(H.Music, Music, sizeof(H.Music));
			Copy(H.Doors, Doors, sizeof(H.Doors));
			Copy(H.Target, Target, sizeof(H.Target));
			H.Zone.Origin = Origin;
			H.Zone.Radius = Radius > 8 ? Radius : ST_HOLD_RADIUS;
			H.Zone.Height = Height > 8 ? Height : ST_HOLD_HEIGHT;
			if (!stricmp(Class, "func_ms_hold"))
			{
				H.Zone.Box = ModelBox(pFile, Model, Origin, H.Zone.Mins, H.Zone.Maxs);
				if (!H.Zone.Box)
				{
					ALERT(at_console, "msscript: hold %s is a brush entity whose model *%d is not in the map; left out\n", Name, Model);
					continue;
				}
				H.Zone.Origin = (H.Zone.Mins + H.Zone.Maxs) * 0.5f;
			}
			H.When = ParseWhen(WhenText, ST_WHEN_FIRED);
			H.Seconds = Seconds;
			s_nHolds++;
		}
		else if (!stricmp(Class, "info_ms_cache") && s_nCaches < ST_CACHES)
		{
			cache_t &C = s_Caches[s_nCaches++];
			memset(&C, 0, sizeof(C));
			Copy(C.Name, Name, sizeof(C.Name));
			Copy(C.Target, Target, sizeof(C.Target));
			C.Origin = Origin;
			C.Angles = Vector(0, Angles.y, 0);
			C.Zone = Near;
			C.When = ParseWhen(WhenText, ST_WHEN_START);
			if (C.When == ST_WHEN_SEEN && Radius <= 8)
				C.Zone.Radius = ST_SEEN_RANGE;
			// health: an item script, or a number of the cache's health item (default one)
			if (!HealthText[0] || isdigit((unsigned char)HealthText[0]))
			{
				Copy(C.Health, ST_CACHE_HEALTH, sizeof(C.Health));
				C.HealthCount = HealthText[0] ? max(0, min(10, atoi(HealthText))) : 1;
			}
			else
			{
				Copy(C.Health, HealthText, sizeof(C.Health));
				C.HealthCount = 1;
			}
			if (C.HealthCount && !MSItem_Kind(C.Health))
			{
				ALERT(at_console, "msscript: cache %s gives %s, which is no item script; it gives no health\n", Name, C.Health);
				C.HealthCount = 0;
			}
			C.Ammo = Ammo != 0;
			C.Uses = isdigit((unsigned char)Uses[0]) ? max(1, atoi(Uses)) : 0;
		}
		else if (!stricmp(Class, "info_ms_checkpoint") && ParseWhen(WhenText, ST_WHEN_ENTER) == ST_WHEN_FIRED)
			s_FiredCps++; // death.cpp keeps it; the strike's name bus must run to fire it
		else if (!stricmp(Class, "info_ms_strike_chest") && s_nChests < ST_CHESTS)
		{
			chest_t &C = s_Chests[s_nChests++];
			memset(&C, 0, sizeof(C));
			Copy(C.BossName, BossName, sizeof(C.BossName));
			C.Origin = Origin;
			C.Angles = Vector(0, Angles.y, 0);
			C.Rolls = Rolls;
			C.nItems = CarryList(ItemsText, C.Items, Class, Origin);
		}
	}
	g_engfuncs.pfnFreeFile(pFile);

	// The waves to their arenas, and each arena's count of waves
	for (int i = 0; i < s_nSpots; i++)
	{
		wavespot_t &W = s_Spots[i];
		for (int a = 0; a < s_nArenas && W.Arena < 0; a++)
			if (!stricmp(s_Arenas[a].Name, W.ArenaName))
				W.Arena = a;
		if (W.Arena < 0)
			ALERT(at_console, "msscript: info_ms_wave names arena %s, which the map does not have\n", W.ArenaName);
		else
			s_Arenas[W.Arena].Waves = max(s_Arenas[W.Arena].Waves, W.Wave);
	}
	for (int a = 0; a < s_nArenas; a++)
	{
		arena_t &A = s_Arenas[a];
		int Monsters = 0;
		for (int i = 0; i < s_nSpots; i++)
			if (s_Spots[i].Arena == a)
				Monsters += s_Spots[i].Count;
		if (A.Zone.Box)
			ALERT(at_console, "msscript: arena %s, box %.0f %.0f %.0f to %.0f %.0f %.0f, %d waves, %d monsters, doors \"%s\", exits \"%s\"\n", A.Name, A.Zone.Mins.x,
				  A.Zone.Mins.y, A.Zone.Mins.z, A.Zone.Maxs.x, A.Zone.Maxs.y, A.Zone.Maxs.z, A.Waves, Monsters, A.Doors, A.Exits);
		else
			ALERT(at_console, "msscript: arena %s at %.0f %.0f %.0f, radius %.0f, %d waves, %d monsters, doors \"%s\", exits \"%s\"\n", A.Name, A.Zone.Origin.x, A.Zone.Origin.y,
				  A.Zone.Origin.z, A.Zone.Radius, A.Waves, Monsters, A.Doors, A.Exits);
	}
	for (int b = 0; b < s_nBosses; b++)
	{
		boss_t &B = s_Bosses[b];
		ALERT(at_console, "msscript: boss spot %s (%s%s%s) at %.0f %.0f %.0f, radius %.0f, %s, doors \"%s\", exits \"%s\"\n", B.Name[0] ? B.Name : "(no name)", B.Monster,
			  B.Title[0] ? ", shown as " : "", B.Title, B.Origin.x, B.Origin.y, B.Origin.z, B.Zone.Radius, B.Final ? "final" : "not final", B.Doors, B.Exits);
	}
	for (int c = 0; c < s_nChests; c++)
		ALERT(at_console, "msscript: strike chest spot at %.0f %.0f %.0f, for boss %s\n", s_Chests[c].Origin.x, s_Chests[c].Origin.y, s_Chests[c].Origin.z,
			  s_Chests[c].BossName[0] ? s_Chests[c].BossName : "(any)");
	for (int s = 0; s < s_nSpawns; s++)
	{
		spawn_t &S = s_Spawns[s];
		ALERT(at_console, "msscript: spawn %s (%s) at %.0f %.0f %.0f, when %s, count %d, maxlive %d, total %d, every %.1f s, %s%s%s\n", S.Name[0] ? S.Name : "(no name)",
			  S.Monster, S.Origin.x, S.Origin.y, S.Origin.z, s_WhenName[S.When], S.Count, S.MaxLive, S.Total, S.Interval, S.Hidden ? "hidden" : "anywhere",
			  S.Until[0] ? ", until " : "", S.Until);
	}
	for (int m = 0; m < s_nPlaced; m++)
		ALERT(at_console, "msscript: placed monster %s (%s) at %.0f %.0f %.0f, wake %s, when %s\n", s_Placed[m].Name[0] ? s_Placed[m].Name : "(no name)", s_Placed[m].Monster,
			  s_Placed[m].Origin.x, s_Placed[m].Origin.y, s_Placed[m].Origin.z, s_Placed[m].WakeFired ? "fired" : "sight", s_WhenName[s_Placed[m].When]);
	for (int o = 0; o < s_nObjectives; o++)
		ALERT(at_console, "msscript: objective %s (step %d), when %s, need %d, target %s\n", s_Objectives[o].Name[0] ? s_Objectives[o].Name : "(no name)", s_Objectives[o].Step,
			  s_WhenName[s_Objectives[o].When], s_Objectives[o].Need, s_Objectives[o].Target[0] ? s_Objectives[o].Target : "(none)");
	ALERT(at_console, "msscript: music: exploring %s\n", s_MusicExplore[0] ? s_MusicExplore : "(none)");
	for (int a = 0; a < s_nArenas; a++)
		if (s_Arenas[a].Music[0])
			ALERT(at_console, "msscript: music: arena %s %s\n", s_Arenas[a].Name, s_Arenas[a].Music);
	for (int b = 0; b < s_nBosses; b++)
		if (s_Bosses[b].Music[0])
			ALERT(at_console, "msscript: music: boss %s %s\n", s_Bosses[b].Name, s_Bosses[b].Music);
	for (int h = 0; h < s_nHolds; h++)
		if (s_Holds[h].Music[0])
			ALERT(at_console, "msscript: music: hold %s %s\n", s_Holds[h].Name, s_Holds[h].Music);
	for (int h = 0; h < s_nHolds; h++)
		ALERT(at_console, "msscript: hold %s at %.0f %.0f %.0f, %.0f s, when %s, doors \"%s\"\n", s_Holds[h].Name[0] ? s_Holds[h].Name : "(no name)", s_Holds[h].Zone.Origin.x,
			  s_Holds[h].Zone.Origin.y, s_Holds[h].Zone.Origin.z, s_Holds[h].Seconds, s_WhenName[s_Holds[h].When], s_Holds[h].Doors);
	for (int c = 0; c < s_nCaches; c++)
	{
		cache_t &C = s_Caches[c];
		char Uses[16] = "each player";
		if (C.Uses)
			_snprintf(Uses, sizeof(Uses) - 1, "%d uses", C.Uses);
		ALERT(at_console, "msscript: cache %s at %.0f %.0f %.0f, when %s, %d %s, %s, %s\n", C.Name[0] ? C.Name : "(no name)", C.Origin.x, C.Origin.y, C.Origin.z,
			  s_WhenName[C.When], C.HealthCount, C.Health, C.Ammo ? "ammo" : "no ammo", Uses);
	}
}

// The models and sounds, while the engine takes precaches
static bool FileThere(const char *pszPath)
{
	int Size = 0;
	byte *p = g_engfuncs.pfnLoadFileForMe((char *)pszPath, &Size);
	if (p)
		g_engfuncs.pfnFreeFile(p);
	return p && Size > 0;
}
static void PrecacheMonster(const char *pszScript)
{
	g_fInPrecache = true; // as the map's start precaches each monster (world.cpp)
	MSHost_SpawnMonster(pszScript, g_vecZero, g_vecZero);
	g_fInPrecache = false;
}
static void Precache()
{
	const char *Sounds[] = {s_SndLock, s_SndWave, s_SndClear, s_SndWipe, s_SndBoss, s_SndDone};
	for (int i = 0; i < (int)(sizeof(Sounds) / sizeof(Sounds[0])); i++)
		PRECACHE_SOUND((char *)Sounds[i]);
	s_ChestModelUsed = NULL;
	if (s_nChests || s_nCaches) // a cache stands as the end chest does
	{
		s_ChestModelUsed = FileThere(s_ChestModel) ? s_ChestModel : s_ChestFallback;
		PRECACHE_MODEL((char *)s_ChestModelUsed);
	}
	for (int i = 0; i < s_nSpots; i++)
		if (s_Spots[i].Arena >= 0)
			PrecacheMonster(s_Spots[i].Monster);
	for (int b = 0; b < s_nBosses; b++)
		PrecacheMonster(s_Bosses[b].Monster);
	for (int s = 0; s < s_nSpawns; s++)
		PrecacheMonster(s_Spawns[s].Monster);
	for (int m = 0; m < s_nPlaced; m++)
		PrecacheMonster(s_Placed[m].Monster);
}

//
// Doors
//
static void FindDoor(const char *pszName)
{
	bool Any = false;
	for (edict_t *pEnt = FIND_ENTITY_BY_STRING(NULL, "targetname", pszName); !FNullEnt(pEnt); pEnt = FIND_ENTITY_BY_STRING(pEnt, "targetname", pszName))
	{
		Any = true;
		bool Known = false;
		for (int d = 0; d < s_nDoors && !Known; d++)
			Known = s_Doors[d].pEdict == pEnt;
		if (Known || s_nDoors >= ST_DOORS)
			continue;
		const char *pszClass = STRING(pEnt->v.classname);
		door_t &D = s_Doors[s_nDoors++];
		memset(&D, 0, sizeof(D));
		Copy(D.Name, pszName, sizeof(D.Name));
		D.pEdict = pEnt;
		D.pPrivate = pEnt->pvPrivateData;
		D.StartOrigin = pEnt->v.origin;
		D.StartAngles = pEnt->v.angles;
		D.Wall = !stricmp(pszClass, "func_wall_toggle");
		D.StartsOpen = D.Wall ? pEnt->v.solid == SOLID_NOT : FBitSet(pEnt->v.spawnflags, 1); // Starts Open; Starts Invisible
		bool Door = !strnicmp(pszClass, "func_door", 9);
		ALERT(at_console, "msscript: strike door %s (%s), %s at the start\n", pszName, pszClass, D.StartsOpen ? "open" : "closed");
		if (Door && !FBitSet(pEnt->v.spawnflags, 32))
			ALERT(at_console, "msscript: door %s has no Toggle flag (32): once open it will not close again\n", pszName);
		if (!D.Wall && !Door)
			ALERT(at_console, "msscript: %s is a %s, neither a func_door nor a func_wall_toggle; it is used as a door is\n", pszName, pszClass);
	}
	if (!Any)
		ALERT(at_console, "msscript: the strike names door %s, which the map does not have\n", pszName);
}
static void FindDoors()
{
	s_nDoors = 0;
	for (int a = 0; a < s_nArenas; a++)
	{
		ForNames(s_Arenas[a].Doors, FindDoor);
		ForNames(s_Arenas[a].Exits, FindDoor);
	}
	for (int b = 0; b < s_nBosses; b++)
	{
		ForNames(s_Bosses[b].Doors, FindDoor);
		ForNames(s_Bosses[b].Exits, FindDoor);
	}
	for (int h = 0; h < s_nHolds; h++)
		ForNames(s_Holds[h].Doors, FindDoor);
	s_DoorsFound = true;
}

// Closed when a running fight names it a door, or a fight not yet won names it an exit
static bool WantClosed(const char *pszName)
{
	for (int a = 0; a < s_nArenas; a++)
	{
		const arena_t &A = s_Arenas[a];
		if ((A.State == ST_RUNNING && ListHas(A.Doors, pszName)) || (A.State != ST_CLEARED && ListHas(A.Exits, pszName)))
			return true;
	}
	for (int b = 0; b < s_nBosses; b++)
	{
		const boss_t &B = s_Bosses[b];
		if ((B.State == ST_RUNNING && ListHas(B.Doors, pszName)) || (B.State != ST_CLEARED && ListHas(B.Exits, pszName)))
			return true;
	}
	for (int h = 0; h < s_nHolds; h++)
		if (s_Holds[h].State == ST_RUNNING && ListHas(s_Holds[h].Doors, pszName))
			return true;
	return false;
}

static void DoorsThink()
{
	for (int d = 0; d < s_nDoors; d++)
	{
		door_t &D = s_Doors[d];
		edict_t *pEnt = D.pEdict;
		if (!pEnt || pEnt->free || pEnt->pvPrivateData != D.pPrivate || gpGlobals->time < D.NextTry)
			continue;
		entvars_t &v = pEnt->v;
		bool Open;
		if (D.Wall)
			Open = v.solid == SOLID_NOT;
		else
		{
			if (v.velocity.Length() > 0.1f || v.avelocity.Length() > 0.1f)
				continue; // moving: wait until it stands
			bool AtStart = (v.origin - D.StartOrigin).Length() < 1.0f && (v.angles - D.StartAngles).Length() < 1.0f;
			Open = AtStart ? D.StartsOpen : !D.StartsOpen;
		}
		bool WantOpen = !WantClosed(D.Name);
		if (Open == WantOpen)
			continue;
		UseGame(pEnt);
		D.NextTry = gpGlobals->time + ST_DOOR_RETRY;
		ALERT(at_console, "msscript: strike %s door %s\n", WantOpen ? "opens" : "closes", D.Name);
	}
}

//
// Arenas
//
// A monster of the list that is no more: dead (or gone some other way), counted to its info_ms_spawn
static void LiveGone(live_t &L)
{
	if (L.Spawn >= 0 && L.Spawn < s_nSpawns)
		s_Spawns[L.Spawn].Killed++;
	L.pEdict = NULL;
}

static int LiveCount(int Arena)
{
	int n = 0;
	for (int i = 0; i < ST_LIVE; i++)
	{
		live_t &L = s_Live[i];
		if (!L.pEdict)
			continue;
		if (!LiveMonster(L.pEdict, L.pMonster))
		{
			LiveGone(L);
			continue;
		}
		if (L.Arena == Arena)
			n++;
	}
	return n;
}

// MN: whether a spot round a spawn takes a monster. A body must fit on the way out from the centre (a 32 by 32 by 36
// hull, the engine's own for small monsters, 2 to 38 units over the origin, which is 16 over the floor): a line alone let
// a ring spot touch a wall and the body stood in it. And no live monster may stand there: two bodies that overlap cannot
// move (MoveExecute's hull trace starts inside the other), and ring neighbours of a 40-unit spread are 31 apart.
static bool SpotFree(const Vector &From, const Vector &Spot, bool Walls)
{
	if (Walls)
	{
		TraceResult tr;
		UTIL_TraceHull(From + Vector(0, 0, 20), Spot + Vector(0, 0, 20), ignore_monsters, head_hull, NULL, &tr);
		if (tr.fStartSolid || tr.fAllSolid || tr.flFraction < 1.0f)
			return false;
	}
	CBaseEntity *pList[16];
	int n = UTIL_EntitiesInBox(pList, 16, Spot - Vector(18, 18, 24), Spot + Vector(18, 18, 72), FL_MONSTER);
	for (int i = 0; i < n; i++)
		if (pList[i] && pList[i]->pev->solid != SOLID_NOT && pList[i]->pev->health > 0 && pList[i]->pev->deadflag == DEAD_NO)
			return false;
	return true;
}

// MN: a monster that walks is put on the floor as it comes (strike origins are 16 units over it; it hung there, not on
// the ground, until its first step). A flyer (fly 1 in its npc_spawn) is taken out of anything its body starts in (the
// engine gives a small box a 32-unit hull from its mins, so a drone's box reaches 29 units to one side) and lifted to
// hover ST_HOVER over its spot: from the floor it could not fly at all.
#define ST_HOVER 40.0f
static void Settle(CMSMonster *pMonster)
{
	if (!pMonster)
		return;
	edict_t *pEdict = pMonster->edict();
	if (!pMonster->IsFlying())
	{
		DROP_TO_FLOOR(pEdict);
		return;
	}
	Vector At = pEdict->v.origin;
	TraceResult tr;
	for (int i = 0; i < 16; i++) // up to 128 units: over a crate or a console
	{
		TRACE_MONSTER_HULL(pEdict, At, At, ignore_monsters, pEdict, &tr);
		if (!tr.fStartSolid && !tr.fAllSolid)
			break;
		At.z += 8;
	}
	TRACE_MONSTER_HULL(pEdict, At, At + Vector(0, 0, ST_HOVER), ignore_monsters, pEdict, &tr);
	if (!tr.fStartSolid && !tr.fAllSolid)
		At = tr.vecEndPos;
	SET_ORIGIN(pEdict, At);
}

static void SpawnAt(int Arena, wavespot_t &W)
{
	int Made = 0;
	int Count = MSDifficulty_Count(W.Count); // the map's count, by the difficulty and the players (difficulty.cpp)
	for (int i = 0; i < Count; i++)
	{
		Vector Origin = W.Origin;
		if (Count > 1 && W.Spread > 0)
		{
			float Yaw = (360.0f / Count) * i * (M_PI / 180.0f);
			float R = W.Spread * (Count > 6 && (i & 1) ? 2 : 1);
			Vector Want = W.Origin + Vector(cos(Yaw) * R, sin(Yaw) * R, 0);
			TraceResult tr; // not into a wall
			UTIL_TraceLine(W.Origin + Vector(0, 0, 16), Want + Vector(0, 0, 16), ignore_monsters, NULL, &tr);
			Origin = tr.flFraction >= 1.0f ? Want : W.Origin + (Want - W.Origin) * max(0.0f, tr.flFraction - 0.25f);
		}
		CMSMonster *pMonster = MSHost_SpawnMonster(W.Monster, Origin, W.Angles);
		if (!pMonster)
			continue;
		Settle(pMonster); // MN
		MSBeam_Arrive(pMonster);
		GiveCarry(pMonster, W.Carry, W.nCarry);
		Made++;
		for (int l = 0; l < ST_LIVE; l++)
			if (!s_Live[l].pEdict)
			{
				s_Live[l].Arena = Arena;
				s_Live[l].Spawn = -1;
				s_Live[l].pEdict = pMonster->edict();
				s_Live[l].pMonster = pMonster;
				break;
			}
	}
	if (Made < Count)
		ALERT(at_console, "msscript: arena %s wave %d: %d of %d %s came (a script missing, or not precached)\n", s_Arenas[Arena].Name, W.Wave, Made, Count, W.Monster);
}

static void ArenaReset(int a, bool Wiped)
{
	arena_t &A = s_Arenas[a];
	for (int i = 0; i < ST_LIVE; i++)
		if (s_Live[i].pEdict && s_Live[i].Arena == a)
		{
			Remove(s_Live[i].pEdict, s_Live[i].pMonster);
			s_Live[i].pEdict = NULL;
		}
	for (int i = 0; i < s_nSpots; i++)
		if (s_Spots[i].Arena == a)
			s_Spots[i].Done = false;
	A.State = ST_IDLE;
	A.Wave = 0;
	A.Said = false;
	A.EmptySince = 0;
	if (Wiped)
	{
		bool Left = AnyoneAlive();
		Say(&A.Zone, Left ? "Nobody is left in the fight. It starts over" : "Everyone fell. The fight starts over", s_SndWipe, true);
		ALERT(at_console, "msscript: arena %s reset, no living player inside (%s)\n", A.Name, Left ? "the living are elsewhere" : "everyone is dead");
	}
}

static void ArenaStart(int a)
{
	arena_t &A = s_Arenas[a];
	A.State = ST_RUNNING;
	A.Wave = 1;
	A.WaveAt = gpGlobals->time + ST_FIRST_WAVE;
	A.Said = false;
	A.EmptySince = 0;
	for (int i = 0; i < s_nSpots; i++)
		if (s_Spots[i].Arena == a)
			s_Spots[i].Done = false;
	StartClock();
	Say(&A.Zone, A.Message[0] ? A.Message : "The doors lock", s_SndLock);
	ALERT(at_console, "msscript: arena %s locks, %d waves\n", A.Name, A.Waves);
}

static void ArenaThink(int a)
{
	arena_t &A = s_Arenas[a];
	if (A.State == ST_IDLE)
	{
		if (A.When == ST_WHEN_ENTER && AnyoneIn(A.Zone, 0))
			ArenaStart(a);
		return;
	}
	if (A.State != ST_RUNNING)
		return;
	// Nobody living inside: wait a little, then start over
	if (!AnyoneInFight(A.Zone))
	{
		if (!A.EmptySince)
			A.EmptySince = gpGlobals->time;
		else if (gpGlobals->time - A.EmptySince >= ST_WIPE_GRACE)
		{
			ArenaReset(a, true);
			return;
		}
	}
	else
		A.EmptySince = 0;
	if (gpGlobals->time < A.WaveAt)
		return;
	if (!A.Said)
	{
		A.Said = true;
		Say(&A.Zone, A.Waves > 1 ? UTIL_VarArgs("Wave %d of %d", A.Wave, A.Waves) : "Here they come", s_SndWave, true);
		ALERT(at_console, "msscript: arena %s wave %d of %d\n", A.Name, A.Wave, A.Waves);
	}
	bool AllOut = true;
	for (int i = 0; i < s_nSpots; i++)
	{
		wavespot_t &W = s_Spots[i];
		if (W.Arena != a || W.Wave != A.Wave || W.Done)
			continue;
		if (gpGlobals->time >= A.WaveAt + W.Delay)
		{
			W.Done = true;
			SpawnAt(a, W);
		}
		else
			AllOut = false;
	}
	if (!AllOut || LiveCount(a) > 0)
		return;
	// The wave is cleared
	MSAmmo_WaveCleared(A.Zone.Box ? (A.Zone.Mins + A.Zone.Maxs) * 0.5f : A.Zone.Origin, A.Zone.Box ? (A.Zone.Maxs - A.Zone.Mins).Make2D().Length() * 0.5f : A.Zone.Radius, A.Wave >= A.Waves);
	if (A.Wave < A.Waves)
	{
		A.Wave++;
		A.WaveAt = gpGlobals->time + A.WaveGap;
		A.Said = false;
		return;
	}
	A.State = ST_CLEARED;
	if (A.Music[0])
		s_MusicQuietUntil = gpGlobals->time + ST_MUSIC_AFTER; // the success sound alone, then the exploring track
	Say(&A.Zone, "Area clear", s_SndClear);
	Fire(A.Target);
	ALERT(at_console, "msscript: arena %s cleared at %.0f s of the strike\n", A.Name, gpGlobals->time - s_ClockAt);
}

//
// Bosses, the bar and the end chest
//
static CMSMonster *BossMonster(boss_t &B) { return B.State == ST_RUNNING ? LiveMonster(B.pEdict, B.pMonster) : NULL; }

// pickups.cpp's question as a monster dies (its gear drop): 1 the strike's final boss, 0 a mini-boss (final 0), -1 neither
int MSStrike_BossKind(void *pMonster)
{
	for (int b = 0; b < s_nBosses && pMonster; b++)
		if (s_Bosses[b].State == ST_RUNNING && s_Bosses[b].pMonster == pMonster)
			return s_Bosses[b].Final ? 1 : 0;
	return -1;
}

// A script variable of a monster's, "" when its scripts have none
static const char *ScriptVar(CMSMonster *pMonster, const char *pszName)
{
	IScripted *pScripted = pMonster ? pMonster->GetScripted() : NULL;
	for (int s = 0; pScripted && s < pScripted->m_Scripts.size(); s++)
	{
		scriptvar_t *pVar = pScripted->m_Scripts[s]->FindVar(pszName);
		if (pVar)
			return pVar->Value.c_str();
	}
	return "";
}

static bool BarSupported(edict_t *pEdict)
{
	if (s_MsgBoss <= 0 || !pEdict || FBitSet(pEdict->v.flags, FL_FAKECLIENT))
		return false;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? H9UInfo_Get(pInfo, "_msboss") : "";
	return psz && atoi(psz) >= ST_PROTOCOL;
}

static void BarHide(int idx, CBasePlayer *pPlayer)
{
	barstate_t &S = s_Bar[idx];
	if (!S.Shown)
		return;
	S.Shown = false;
	if (!pPlayer || !BarSupported(pPlayer->edict()))
		return;
	MESSAGE_BEGIN(MSG_ONE, s_MsgBoss, NULL, pPlayer->edict());
	WRITE_BYTE(ST_MSG_HIDE);
	MESSAGE_END();
}

// The name a bar shows: the protocol's strings have no '%' and no '^'
static void BarName(boss_t &B, CMSMonster *pMonster, char *Out, int Size)
{
	Copy(Out, B.Title[0] ? B.Title : pMonster->DisplayName(), Size);
	for (char *c = Out; *c; c++)
		if (*c == '%' || *c == '^' || (unsigned char)*c < 32)
			*c = ' ';
}

static void BarsThink()
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBaseEntity *pEnt = MSHost_Entity(idx);
		CBasePlayer *pPlayer = pEnt && pEnt->IsPlayer() ? (CBasePlayer *)pEnt : NULL;
		barstate_t &S = s_Bar[idx];
		if (S.pBound != (void *)pPlayer)
		{
			memset(&S, 0, sizeof(S)); // a new player: their HUD shows nothing yet
			S.pBound = pPlayer;
		}
		if (!pPlayer || !BarSupported(pPlayer->edict()))
			continue;
		// The fight this player stands in (the first, when two overlap)
		boss_t *pBoss = NULL;
		CMSMonster *pMonster = NULL;
		for (int b = 0; b < s_nBosses && !pBoss; b++)
			if ((pMonster = BossMonster(s_Bosses[b])) && InZone(s_Bosses[b].Zone, pPlayer->pev->origin, ST_ZONE_MARGIN))
				pBoss = &s_Bosses[b];
		if (!pBoss)
		{
			BarHide(idx, pPlayer);
			continue;
		}
		pBoss->MaxSeen = max(pBoss->MaxSeen, max(pMonster->pev->health, pMonster->MaxHP()));
		int Thousandths = pBoss->MaxSeen > 0 ? (int)(pMonster->pev->health * 1000.0f / pBoss->MaxSeen + 0.999f) : 0;
		Thousandths = max(0, min(1000, Thousandths));
		int Phase = max(0, min(255, atoi(ScriptVar(pMonster, ST_BOSS_PHASE_VAR))));
		char Name[ST_NAME];
		BarName(*pBoss, pMonster, Name, sizeof(Name));
		int Sig = Thousandths * 256 + Phase;
		bool Changed = !S.Shown || Sig != S.Sent || strcmp(Name, S.SentName);
		float Since = gpGlobals->time - S.SentAt;
		if (S.Shown && Since >= 0 && (Changed ? Since < ST_BAR_EVERY : Since < ST_BAR_RESEND))
			continue;
		MESSAGE_BEGIN(MSG_ONE, s_MsgBoss, NULL, pPlayer->edict());
		WRITE_BYTE(ST_MSG_SHOW);
		WRITE_SHORT(Thousandths);
		WRITE_BYTE(Phase);
		WRITE_STRING(Name);
		MESSAGE_END();
		S.Shown = true;
		S.Sent = Sig;
		Copy(S.SentName, Name, sizeof(S.SentName));
		S.SentAt = gpGlobals->time;
	}
}

// A share's store, and a cache user's: what is in it for that player alone while the chest stands (chests.cpp shows it in the
// search window). A store lives for the map at most (chests.cpp clears them all at its start)
static msstring ChestStore(int Chest, int Share) { return msstring(UTIL_VarArgs("strikechest %d %d", Chest, Share)); }
static msstring CacheStore(int Cache, int User) { return msstring(UTIL_VarArgs("strikecache %d %d", Cache, User)); }
// How many entries of a store still hold something (and its gold): 0 when it is empty, or there is none
static int StoreLeft(msstore_t *pStore)
{
	int n = pStore && pStore->Gold > 0 ? 1 : 0;
	for (int i = 0; pStore && i < pStore->Items.size(); i++)
		n += pStore->Items[i].Count > 0 ? 1 : 0;
	return n;
}
// Each take out of a share (chests.cpp): the console's line, and the character saved with it
static void ShareTaken(CBasePlayer *pPlayer, msstore_t *pStore, const msstoreitem_t &Item, int Got)
{
	const char *pszKind = const_cast<msstring &>(Item.Kind).c_str();
	const msitemkind_t *pKind = MSItem_Kind(pszKind);
	int Cache = -1;
	if (sscanf(pStore->Name.c_str(), "strikecache %d", &Cache) == 1 && Cache >= 0 && Cache < s_nCaches)
		ALERT(at_console, "msscript: %s takes %d %s from cache %s\n", STRING(pPlayer->pev->netname), Got, pszKind,
			  s_Caches[Cache].Name[0] ? s_Caches[Cache].Name : "(no name)");
	else if (Item.Roll && pKind)
		ALERT(at_console, "msscript: %s takes a strike chest's %s (roll 0x%08x)\n", STRING(pPlayer->pev->netname), MSRoll_Name(pKind, Item.Roll).c_str(), Item.Roll);
	else
		ALERT(at_console, "msscript: %s takes %d %s from a strike chest\n", STRING(pPlayer->pev->netname), Got, pszKind);
	MSHost_CharacterSave(pPlayer);
}

static void ChestRemove(chest_t &C)
{
	for (int i = 0; i < MAXPLAYERS; i++) // its shares go with it (a window on one closes: chests.cpp finds no store)
		MSStore_Deactivate(ChestStore((int)(&C - s_Chests), i));
	if (C.pEdict && !C.pEdict->free && C.pEdict->pvPrivateData == C.pPrivate)
		C.pEdict->v.flags |= FL_KILLME;
	C.pEdict = NULL;
	C.pPrivate = NULL;
	C.nShares = 0;
}

// The chest appears; each player in the strike now has one roll in it
static void ChestAppear(chest_t &C)
{
	if (!s_ChestModelUsed)
		return;
	ChestRemove(C);
	edict_t *pEdict = CREATE_NAMED_ENTITY(ALLOC_STRING("info_target"));
	if (FNullEnt(pEdict))
		return;
	pEdict->v.classname = ALLOC_STRING("msscript_strikechest");
	SET_MODEL(pEdict, s_ChestModelUsed);
	pEdict->v.solid = SOLID_NOT;
	pEdict->v.movetype = MOVETYPE_TOSS;
	pEdict->v.takedamage = DAMAGE_NO;
	pEdict->v.angles = C.Angles;
	// a gold shell, as a Singular item's on the ground (rolls.cpp)
	pEdict->v.renderfx = kRenderFxGlowShell;
	pEdict->v.rendercolor = Vector(g_MSTiers[MSTIER_SINGULAR].R, g_MSTiers[MSTIER_SINGULAR].G, g_MSTiers[MSTIER_SINGULAR].B);
	pEdict->v.renderamt = 8;
	SET_SIZE(pEdict, Vector(-16, -16, 0), Vector(16, 16, 24));
	SET_ORIGIN(pEdict, C.Origin + Vector(0, 0, 4));
	C.pEdict = pEdict;
	C.pPrivate = pEdict->pvPrivateData;
	C.nShares = 0;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS && C.nShares < MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = Member(idx);
		if (!pPlayer)
			continue;
		msstring Id = MSHost_CharacterID(pPlayer);
		if (!Id.len())
			continue;
		share_t &Sh = C.Shares[C.nShares++];
		Copy(Sh.Id, Id.c_str(), sizeof(Sh.Id));
		Sh.Stocked = false;
		Sh.Left = C.Rolls;
		for (int i = 0; i < C.nItems; i++)
			Sh.ItemLeft[i] = MSCarry_Count(C.Items[i], RANDOM_FLOAT(0, 100), RANDOM_FLOAT(0, 1));
	}
	ALERT(at_console, "msscript: the strike chest appears at %.0f %.0f %.0f with %d shares\n", C.Origin.x, C.Origin.y, C.Origin.z, C.nShares);
}

// A roll of the chest's: a kind from the drop table, its tier by the chest's weights shifted by the power
static unsigned ChestRoll(CBasePlayer *pPlayer, const char *&pszKind)
{
	int Kinds[32], nKinds = 0;
	for (int i = 0; i < MSRoll_DropKinds() && nKinds < 32; i++)
		if (MSRoll_Rollable(MSItem_Kind(MSRoll_DropKind(i))))
			Kinds[nKinds++] = i;
	if (!nKinds)
		return 0;
	pszKind = MSRoll_DropKind(Kinds[RANDOM_LONG(0, nKinds - 1)]);
	int Power = MSRoll_Power(pPlayer);
	float Weights[MSTIERS], Total = 0;
	for (int t = 0; t < MSTIERS; t++)
	{
		Weights[t] = s_ChestWeights[t] * max(0.1f, 1.0f + (t - 1) * Power / ST_POWER_SHIFT);
		Total += Weights[t];
	}
	float Pick = RANDOM_FLOAT(0, Total);
	int Tier = MSTIERS - 1;
	for (int t = 0; t < MSTIERS; t++)
	{
		if (Pick < Weights[t])
		{
			Tier = t;
			break;
		}
		Pick -= Weights[t];
	}
	return MSRoll_New(MSItem_Kind(pszKind), Power, Tier);
}

// USE on the chest: the search window on the player's own share. The first time, the share is filled: its rolls rolled for him
// (his power, as he opens it), then its items. What he leaves stays in it for him while the chest stands
static void ChestUse(chest_t &C, CBasePlayer *pPlayer)
{
	edict_t *pEdict = pPlayer->edict();
	msstring Id = MSHost_CharacterID(pPlayer);
	int Share = -1;
	for (int i = 0; i < C.nShares && Share < 0; i++)
		if (!strcmp(C.Shares[i].Id, Id.c_str()))
			Share = i;
	if (Share < 0)
	{
		MSEventLog_Notice(pEdict, MSLOG_UNABLE, "This chest holds nothing for you");
		return;
	}
	share_t &Sh = C.Shares[Share];
	msstring Name = ChestStore((int)(&C - s_Chests), Share);
	bool Fresh = !Sh.Stocked;
	if (Fresh)
	{
		Sh.Stocked = true;
		msstore_t *pStore = MSStore_Create(Name);
		msstring Why;
		for (; Sh.Left > 0; Sh.Left--) // each roll of the share (DL: ST_CHEST_ROLLS), a cell of its own
		{
			const char *pszKind = NULL;
			unsigned Roll = ChestRoll(pPlayer, pszKind);
			if (Roll && pszKind && !MSStore_AddRolled(pStore, pszKind, Roll, 0, Why))
				ALERT(at_console, "msscript: a strike chest's roll %s: %s\n", pszKind, Why.c_str());
		}
		for (int i = 0; i < C.nItems; i++) // its items besides the rolls (the key items); Apollo RP's where Apollo RP is not: none (stores.cpp)
		{
			if (Sh.ItemLeft[i] > 0 && !MSStore_AddItem(pStore, C.Items[i].Item, Sh.ItemLeft[i], Why))
				ALERT(at_console, "msscript: a strike chest's %s: %s\n", C.Items[i].Item, Why.c_str());
			Sh.ItemLeft[i] = 0;
		}
	}
	msstore_t *pStore = MSStore_Get(Name);
	if (!StoreLeft(pStore))
	{
		MSEventLog_Notice(pEdict, MSLOG_UNABLE, Fresh ? "The chest is empty" : "You took your share");
		return;
	}
	MSChests_OfferPlain(pStore, pPlayer, C.pEdict, "Strike chest", ShareTaken);
}

static bool CachesUse(CBasePlayer *pPlayer, const Vector &Eyes); // the supply caches, below
static void ChestsThink()
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		edict_t *pEdict = INDEXENT(idx);
		bool Down = pEdict && !pEdict->free && (pEdict->v.button & IN_USE);
		bool Pressed = Down && !s_UseWasDown[idx];
		s_UseWasDown[idx] = Down;
		CBasePlayer *pPlayer = Pressed ? Member(idx) : NULL;
		if (!pPlayer || !Alive(pPlayer))
			continue;
		if (MSChests_UseClosedNow(pPlayer)) // this press closed the search window (pickups.cpp): it opens nothing
			continue;
		UTIL_MakeVectors(pEdict->v.v_angle);
		Vector Eyes = pEdict->v.origin + pEdict->v.view_ofs;
		if (CachesUse(pPlayer, Eyes))
			continue;
		for (int c = 0; c < s_nChests; c++)
		{
			chest_t &C = s_Chests[c];
			if (!C.pEdict || C.pEdict->free || C.pEdict->pvPrivateData != C.pPrivate)
				continue;
			Vector To = C.pEdict->v.origin + Vector(0, 0, 12) - Eyes;
			float Dist = To.Length();
			bool AtFeet = (C.pEdict->v.origin - pEdict->v.origin).Make2D().Length() < 48;
			if (Dist > ST_CHEST_REACH || (!AtFeet && Dist > 1 && DotProduct(To / Dist, gpGlobals->v_forward) < 0.7f))
				continue;
			ChestUse(C, pPlayer);
			break;
		}
	}
}

static void Complete(boss_t &B)
{
	s_Complete = true;
	float Took = s_ClockAt ? gpGlobals->time - s_ClockAt : 0;
	int Minutes = (int)(Took / 60), Seconds = (int)Took % 60;
	hudtextparms_t htp;
	memset(&htp, 0, sizeof(htp));
	htp.x = -1;
	htp.y = 0.3f;
	htp.channel = 4;
	htp.r1 = g_MSTiers[MSTIER_SINGULAR].R, htp.g1 = g_MSTiers[MSTIER_SINGULAR].G, htp.b1 = g_MSTiers[MSTIER_SINGULAR].B, htp.a1 = 255;
	htp.fadeinTime = 0.3f;
	htp.fadeoutTime = 1.5f;
	htp.holdTime = 8.0f;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = Member(idx);
		if (!pPlayer)
			continue;
		pPlayer->GiveGold(ST_CREDITS, false);
		if (!MSNote_Banner(pPlayer->edict(), "ms.strike", UTIL_VarArgs("Strike complete\nTime %d:%02d\nYou get %d credits", Minutes, Seconds, ST_CREDITS),
						   (g_MSTiers[MSTIER_SINGULAR].R << 16) | (g_MSTiers[MSTIER_SINGULAR].G << 8) | g_MSTiers[MSTIER_SINGULAR].B, 8.0f, 300))
			UTIL_HudMessage(pPlayer, htp, UTIL_VarArgs("Strike complete\nTime %d:%02d\nYou get %d credits", Minutes, Seconds, ST_CREDITS));
		CLIENT_PRINTF(pPlayer->edict(), print_console, UTIL_VarArgs("Strike complete. Time %d:%02d. You get %d credits.\n", Minutes, Seconds, ST_CREDITS));
		EMIT_SOUND_DYN2(pPlayer->edict(), CHAN_STATIC, s_SndDone, 1.0f, ATTN_NONE, 0, PITCH_NORM);
		MSHost_CharacterSave(pPlayer);
	}
	ALERT(at_console, "msscript: strike complete in %d:%02d (boss %s)\n", Minutes, Seconds, B.Name);
}

static void BossReset(int b, bool Wiped)
{
	boss_t &B = s_Bosses[b];
	if (B.pEdict)
		Remove(B.pEdict, B.pMonster);
	B.pEdict = NULL;
	B.pMonster = NULL;
	B.State = ST_IDLE;
	B.MaxSeen = 0;
	B.EmptySince = 0;
	if (Wiped)
	{
		bool Left = AnyoneAlive();
		Say(&B.Zone, Left ? "Nobody is left in the fight. It starts over" : "Everyone fell. The fight starts over", s_SndWipe, true);
		ALERT(at_console, "msscript: boss %s reset, no living player inside (%s)\n", B.Name, Left ? "the living are elsewhere" : "everyone is dead");
	}
}

static void BossStart(int b)
{
	boss_t &B = s_Bosses[b];
	{
		CMSMonster *pMonster = MSHost_SpawnMonster(B.Monster, B.Origin, B.Angles);
		if (!pMonster)
		{
			ALERT(at_console, "msscript: boss %s did not come (no script %s, or not precached)\n", B.Name, B.Monster);
			B.State = ST_CLEARED;
			return;
		}
		MSBeam_Arrive(pMonster);
		GiveCarry(pMonster, B.Carry, B.nCarry);
		if (B.Health > 0)
		{
			pMonster->pev->health = B.Health;
			pMonster->m_HP = B.Health;
			pMonster->m_MaxHP = B.Health;
		}
		B.pEdict = pMonster->edict();
		B.pMonster = pMonster;
		B.MaxSeen = max(pMonster->pev->health, pMonster->MaxHP());
		B.State = ST_RUNNING;
		B.EmptySince = 0;
		StartClock();
		char Name[ST_NAME];
		BarName(B, pMonster, Name, sizeof(Name));
		Say(&B.Zone, Name, s_SndBoss, true);
		ALERT(at_console, "msscript: boss %s comes: %s, %.0f hp\n", B.Name, Name, pMonster->pev->health);
	}
}

static void BossThink(int b)
{
	boss_t &B = s_Bosses[b];
	if (B.State == ST_IDLE)
	{
		if (B.When == ST_WHEN_ENTER && AnyoneIn(B.Zone, 0))
			BossStart(b);
		return;
	}
	if (B.State != ST_RUNNING)
		return;
	if (!BossMonster(B))
	{
		// Dead (or gone)
		B.State = ST_CLEARED;
		B.pEdict = NULL;
		B.pMonster = NULL;
		if (B.Music[0])
			s_MusicQuietUntil = gpGlobals->time + ST_MUSIC_AFTER; // (a final boss's death completes the strike: the music stops)
		Say(&B.Zone, B.Final ? NULL : "The way is open", s_SndClear);
		Fire(B.Target);
		ALERT(at_console, "msscript: boss %s is dead at %.0f s of the strike\n", B.Name, gpGlobals->time - s_ClockAt);
		for (int c = 0; c < s_nChests; c++)
			if (!s_Chests[c].BossName[0] || !stricmp(s_Chests[c].BossName, B.Name))
				ChestAppear(s_Chests[c]);
		if (B.Final && !s_Complete)
			Complete(B);
		return;
	}
	if (!AnyoneInFight(B.Zone))
	{
		if (!B.EmptySince)
			B.EmptySince = gpGlobals->time;
		else if (gpGlobals->time - B.EmptySince >= ST_WIPE_GRACE)
			BossReset(b, true);
	}
	else
		B.EmptySince = 0;
	MSAmmo_BossPhase(b, B.pMonster, atoi(ScriptVar(BossMonster(B), ST_BOSS_PHASE_VAR)), B.Origin, B.Zone.Radius); // a phase change's ammo (ammo.cpp)
}

//
// Encounters: spawns, placed monsters, objectives, holds and caches (design/coop-maps-study.md)
//
// Whether a living player has a clear line from the eyes to this point, within Reach; with Cone above -1, only one who
// looks that way (the cosine of the angle off the middle of the view)
static bool PlayerSees(const Vector &Point, float Reach, float Cone)
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = Member(idx);
		if (!pPlayer || !Alive(pPlayer))
			continue;
		Vector Eyes = pPlayer->pev->origin + pPlayer->pev->view_ofs, To = Point - Eyes;
		float Dist = To.Length();
		if (Dist > Reach)
			continue;
		if (Cone > -1 && Dist > 1)
		{
			UTIL_MakeVectors(pPlayer->pev->v_angle);
			if (DotProduct(To / Dist, gpGlobals->v_forward) < Cone)
				continue;
		}
		TraceResult tr;
		UTIL_TraceLine(Eyes, Point, ignore_monsters, pPlayer->edict(), &tr);
		if (tr.flFraction >= 1.0f)
			return true;
	}
	return false;
}

static bool AnyoneNear(const Vector &P, float Reach)
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = Member(idx);
		if (pPlayer && Alive(pPlayer) && (pPlayer->pev->origin - P).Length() <= Reach)
			return true;
	}
	return false;
}

// Whether an entity's when is met now (a fire is Signal's)
static bool WhenMet(int When, const zone_t &Z)
{
	switch (When)
	{
	case ST_WHEN_ENTER:
		return AnyoneIn(Z, 0);
	case ST_WHEN_START:
		return s_Members > 0;
	case ST_WHEN_SEEN:
		return PlayerSees(Z.Origin + Vector(0, 0, 32), Z.Radius, ST_SEEN_CONE);
	}
	return false;
}

// The rules as pure functions (msscript_strike test checks them)
// How many of a spawn's monsters come now: never past Total, never more alive than MaxLive, at most Burst at once
static int SpawnDue(int Made, int Total, int Live, int MaxLive, int Burst)
{
	if (Made >= Total || Live >= MaxLive || Burst < 1)
		return 0;
	return min(Burst, min(MaxLive - Live, Total - Made));
}
// A number of the map's through the difficulty's ratio, at least one
static int Scaled(int n, float Ratio)
{
	return max(1, (int)(n * Ratio + 0.5f));
}
// A fire on an objective. A "when fired" one that waits is started by it, and that fire does not count; any other fire
// counts, and starts it if it waits. The events, OBJ_STARTED and OBJ_DONE
enum
{
	OBJ_STARTED = 1,
	OBJ_DONE = 2,
};
static int ObjectiveFire(int When, int &State, int &Have, int Need)
{
	if (State == ST_CLEARED)
		return 0;
	int Ev = 0;
	if (State == ST_IDLE)
	{
		State = ST_RUNNING;
		Ev |= OBJ_STARTED;
		if (When == ST_WHEN_FIRED)
			return Ev;
	}
	if (++Have >= Need)
	{
		State = ST_CLEARED;
		Ev |= OBJ_DONE;
	}
	return Ev;
}
// The time left a hold says now: the last of 30, 10 and 5 that Left has come down to and that is under the last said
// (Said), or 0
static int HoldMark(float Left, int Said)
{
	static const int Marks[] = {30, 10, 5};
	int Mark = 0;
	for (int i = 0; i < 3; i++)
		if (Left <= Marks[i] && Marks[i] < Said)
			Mark = Marks[i];
	return Mark;
}

// Whether a name is an msscript entity's, and whether that entity is done
static bool NameIsEntity(const char *pszName, bool *pDone)
{
	bool Is = false, Done = false;
#define ST_NAMED(n, count, arr)                              \
	for (int i = 0; i < count; i++)                          \
		if (!stricmp(arr[i].Name, pszName))                  \
		{                                                    \
			Is = true;                                       \
			Done = Done || arr[i].State == ST_CLEARED;       \
		}
	ST_NAMED(0, s_nSpawns, s_Spawns)
	ST_NAMED(0, s_nPlaced, s_Placed)
	ST_NAMED(0, s_nObjectives, s_Objectives)
	ST_NAMED(0, s_nHolds, s_Holds)
	ST_NAMED(0, s_nArenas, s_Arenas)
	ST_NAMED(0, s_nBosses, s_Bosses)
#undef ST_NAMED
	if (pDone)
		*pDone = Done;
	return Is;
}

// Spawns
static int SpawnLive(int s)
{
	int n = 0;
	for (int i = 0; i < ST_LIVE; i++)
	{
		live_t &L = s_Live[i];
		if (!L.pEdict || L.Spawn != s)
			continue;
		if (!LiveMonster(L.pEdict, L.pMonster))
			LiveGone(L);
		else
			n++;
	}
	return n;
}

static void SpawnReset(int s)
{
	spawn_t &S = s_Spawns[s];
	for (int i = 0; i < ST_LIVE; i++)
		if (s_Live[i].pEdict && s_Live[i].Spawn == s)
		{
			Remove(s_Live[i].pEdict, s_Live[i].pMonster);
			s_Live[i].pEdict = NULL;
		}
	S.State = ST_IDLE;
	S.Made = S.Killed = 0;
	S.Stopped = S.UntilFired = false;
}

static void SpawnStart(int s, const char *pszWhy)
{
	spawn_t &S = s_Spawns[s];
	int Base = min(S.Total, 32);
	float Ratio = (float)MSDifficulty_Count(Base) / Base; // the total through the difficulty; maxlive and count as much
	S.TotalNow = Scaled(S.Total, Ratio);
	S.MaxNow = min(16, Scaled(S.MaxLive, Ratio));
	S.BurstNow = min(ST_BURST_MOST, min(S.MaxNow, Scaled(S.Count, Ratio)));
	S.State = ST_RUNNING;
	S.NextAt = gpGlobals->time + S.Delay;
	S.Made = S.Killed = 0;
	S.Stopped = S.UntilFired = false;
	StartClock();
	ALERT(at_console, "msscript: spawn %s starts (%s): %d %s in all, %d alive at most, %d at first\n", S.Name, pszWhy, S.TotalNow, S.Monster, S.MaxNow, S.BurstNow);
}

// One of a spawn's monsters, at the next spot round it that is free of walls and, when hidden, out of every living
// player's sight. 1: it came; 0: every spot is in sight (it waits); -1: it could not come (no script, not precached)
static int SpawnOne(int s)
{
	spawn_t &S = s_Spawns[s];
	int Spots = S.Spread > 0 ? 9 : 1;
	for (int j = 0; j < Spots; j++)
	{
		int k = (S.Made + j) % Spots; // round the ring as they come
		Vector Want = S.Origin;
		if (k > 0)
		{
			float Yaw = (k - 1) * 45.0f * (M_PI / 180.0f);
			Want = S.Origin + Vector(cos(Yaw) * S.Spread, sin(Yaw) * S.Spread, 0);
			TraceResult tr; // not into a wall
			UTIL_TraceLine(S.Origin + Vector(0, 0, 16), Want + Vector(0, 0, 16), ignore_monsters, NULL, &tr);
			if (tr.flFraction < 1.0f)
				continue;
		}
		if (!SpotFree(S.Origin, Want, k > 0)) // MN: room for a body, and no monster standing there
			continue;
		if (S.Hidden && (PlayerSees(Want + Vector(0, 0, 16), ST_HIDDEN_REACH, -2) || PlayerSees(Want + Vector(0, 0, 56), ST_HIDDEN_REACH, -2)))
			continue;
		CMSMonster *pMonster = MSHost_SpawnMonster(S.Monster, Want, S.Angles);
		if (!pMonster)
			return -1;
		Settle(pMonster); // MN
		MSBeam_Arrive(pMonster);
		GiveCarry(pMonster, S.Carry, S.nCarry);
		bool Kept = false;
		for (int l = 0; l < ST_LIVE && !Kept; l++)
			if (!s_Live[l].pEdict)
			{
				s_Live[l].Arena = -1;
				s_Live[l].Spawn = s;
				s_Live[l].pEdict = pMonster->edict();
				s_Live[l].pMonster = pMonster;
				Kept = true;
			}
		if (!Kept)
			ALERT(at_console, "msscript: spawn %s: the strike's list of %d live monsters is full, this one is not counted\n", S.Name, ST_LIVE);
		return 1;
	}
	return 0;
}

static void SpawnThink(int s)
{
	spawn_t &S = s_Spawns[s];
	if (S.State == ST_IDLE)
	{
		if (S.When != ST_WHEN_FIRED && WhenMet(S.When, S.Zone))
			SpawnStart(s, s_WhenName[S.When]);
		return;
	}
	if (S.State != ST_RUNNING)
		return;
	if (!S.Stopped && S.Until[0])
	{
		bool Done = false;
		if (NameIsEntity(S.Until, &Done) ? Done : S.UntilFired)
		{
			S.Stopped = true;
			ALERT(at_console, "msscript: spawn %s stops: %s came, %d of %d made\n", S.Name, S.Until, S.Made, S.TotalNow);
		}
	}
	int Live = SpawnLive(s);
	if (!S.Stopped && gpGlobals->time >= S.NextAt)
	{
		int Due = SpawnDue(S.Made, S.TotalNow, Live, S.MaxNow, S.Made ? 1 : S.BurstNow);
		int Came = 0;
		bool Waits = false;
		for (int i = 0; i < Due; i++)
		{
			int r = SpawnOne(s);
			if (r == 0)
			{
				Waits = true;
				break;
			}
			S.Made++;
			if (r > 0)
				Came++;
			else
			{
				S.Killed++; // it never came: counted as gone, so the spawn still ends
				ALERT(at_console, "msscript: spawn %s: %s did not come (a script missing, or not precached)\n", S.Name, S.Monster);
			}
		}
		if (Came)
			ALERT(at_console, "msscript: spawn %s: %d came (%d of %d, %d alive)\n", S.Name, Came, S.Made, S.TotalNow, Live + Came);
		if (Due)
			S.NextAt = gpGlobals->time + (Waits && !Came ? ST_HIDDEN_RETRY : S.Interval);
		if (Waits && !Came)
			ALERT(at_aiconsole, "msscript: spawn %s waits: every spot is in a player's sight\n", S.Name);
		Live = SpawnLive(s);
	}
	if ((S.Made >= S.TotalNow || S.Stopped) && Live == 0)
	{
		S.State = ST_CLEARED;
		bool All = S.Killed >= S.TotalNow;
		ALERT(at_console, "msscript: spawn %s is done, %d of %d killed\n", S.Name, S.Killed, S.TotalNow);
		if (All)
			Fire(S.Target);
	}
}

// Placed monsters
static void PlacedCome(int m, const char *pszWhy)
{
	placed_t &M = s_Placed[m];
	CMSMonster *pMonster = MSHost_SpawnMonster(M.Monster, M.Origin, M.Angles);
	Settle(pMonster); // MN
	if (!pMonster)
	{
		ALERT(at_console, "msscript: placed monster %s did not come (no script %s, or not precached)\n", M.Name, M.Monster);
		M.State = ST_CLEARED;
		return;
	}
	MSBeam_Arrive(pMonster);
	GiveCarry(pMonster, M.Carry, M.nCarry);
	M.pEdict = pMonster->edict();
	M.pMonster = pMonster;
	M.State = ST_RUNNING;
	s_Dirty = true;
	ALERT(at_console, "msscript: placed monster %s (%s) comes (%s)\n", M.Name[0] ? M.Name : "(no name)", M.Monster, pszWhy);
}

static void PlacedReset(int m)
{
	placed_t &M = s_Placed[m];
	if (M.pEdict)
		Remove(M.pEdict, M.pMonster);
	M.pEdict = NULL;
	M.pMonster = NULL;
	M.State = ST_IDLE;
	M.Woken = false;
}

static void PlacedThink(int m)
{
	placed_t &M = s_Placed[m];
	if (M.State == ST_IDLE)
	{
		if (M.Woken)
			PlacedCome(m, "fired");
		else if (M.WakeFired ? M.When != ST_WHEN_FIRED && WhenMet(M.When, M.Zone) : AnyoneNear(M.Origin, ST_MONSTER_NEAR))
			PlacedCome(m, M.WakeFired ? s_WhenName[M.When] : "a player came near");
		return;
	}
	if (M.State == ST_RUNNING && !LiveMonster(M.pEdict, M.pMonster))
	{
		M.State = ST_CLEARED;
		M.pEdict = NULL;
		M.pMonster = NULL;
		ALERT(at_console, "msscript: placed monster %s is dead\n", M.Name[0] ? M.Name : "(no name)");
		Fire(M.Target);
	}
}

// Objectives
enum // MSObj (the client's ms/objpanel_calc.h)
{
	OBJ_MSG_LIST = 1,  // byte part, string text
	OBJ_MSG_POPUP = 2, // byte kind, byte have, byte need, string text
	OBJ_POP_NEW = 1,
	OBJ_POP_PROGRESS = 2,
	OBJ_POP_DONE = 3,
	OBJ_PART_ASKED = 0x40,
	OBJ_PART_LAST = 0x80,
};

// The game draws H9's objective panel
static bool ObjPanel(edict_t *pEdict)
{
	if (s_MsgObj <= 0 || !pEdict || pEdict->free || FBitSet(pEdict->v.flags, FL_FAKECLIENT))
		return false;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? H9UInfo_Get(pInfo, "_msobj") : "";
	return psz && atoi(psz) >= OBJ_PROTOCOL;
}

// An objective's news to every member: a popup where the game draws it, else the words as before (a count alone has none: the
// line shows it)
static void ObjTell(int Kind, const char *pszText, const char *pszSound, int Have = 0, int Need = 0)
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = Member(idx);
		if (!pPlayer)
			continue;
		if (ObjPanel(pPlayer->edict()))
		{
			MESSAGE_BEGIN(MSG_ONE, s_MsgObj, NULL, pPlayer->edict());
			WRITE_BYTE(OBJ_MSG_POPUP);
			WRITE_BYTE(Kind);
			WRITE_BYTE(min(Have, 255));
			WRITE_BYTE(min(Need, 255));
			WRITE_STRING(pszText);
			MESSAGE_END();
		}
		else if (Kind != OBJ_POP_PROGRESS)
			MSEventLog_Notice(pPlayer->edict(), MSLOG_OBJECTIVE, pszText);
		if (pszSound && pszSound[0])
			StrikeSound(pPlayer->edict(), pszSound);
	}
}

static void ObjectiveStep(int o, int Ev, const char *pszWhy)
{
	objective_t &O = s_Objectives[o];
	if (Ev & OBJ_STARTED)
	{
		s_Dirty = true;
		if (O.Message[0])
			ObjTell(OBJ_POP_NEW, O.Message, s_SndWave, O.Have, O.Need);
		ALERT(at_console, "msscript: objective %s starts (%s), %d of %d\n", O.Name, pszWhy, O.Have, O.Need);
	}
	if (Ev & OBJ_DONE)
	{
		ObjTell(OBJ_POP_DONE, O.Done[0] ? O.Done : "Objective complete", s_SndClear);
		ALERT(at_console, "msscript: objective %s complete (%d of %d)\n", O.Name, O.Have, O.Need);
		Fire(O.Target);
	}
	else if (!(Ev & OBJ_STARTED) && O.State == ST_RUNNING)
	{
		if (O.Message[0])
			ObjTell(OBJ_POP_PROGRESS, O.Message, NULL, O.Have, O.Need);
		ALERT(at_console, "msscript: objective %s, %d of %d (%s)\n", O.Name, O.Have, O.Need, pszWhy);
	}
}

static void ObjectiveThink(int o)
{
	objective_t &O = s_Objectives[o];
	if (O.State == ST_IDLE && O.When != ST_WHEN_FIRED && WhenMet(O.When, O.Zone))
	{
		O.State = ST_RUNNING;
		ObjectiveStep(o, OBJ_STARTED, s_WhenName[O.When]);
	}
}

// The objective line: the running objectives in words, on every member's HUD (top left), at a join, a spawn and a
// respawn at a checkpoint, and by the objective command.
static int ObjectiveByName(const objective_t *pObj, int n, const char *pszName, int Not)
{
	if (!pszName || !pszName[0])
		return -1;
	for (int i = 0; i < n; i++)
		if (i != Not && !stricmp(pObj[i].Name, pszName))
			return i;
	return -1;
}

// Text added to the line on a line of its own: each sentence (". ") on its own line, and a line longer than
// ST_LINE_WRAP broken at its last space. With a Kind it is a row of the panel's list instead: the kind, then the text whole
static void LineAdd(char *Out, int Size, const char *pszText, char Kind = 0)
{
	int Len = (int)strlen(Out);
	if (Kind)
	{
		if (Len + (int)strlen(pszText) + 3 <= Size) // a row that does not fit is left out
			sprintf(Out + Len, "%s%c%s", Len ? "\n" : "", Kind, pszText);
		return;
	}
	if (Len && Len < Size - 1)
		Out[Len++] = '\n';
	int Col = 0, Space = -1;
	for (const char *p = pszText; *p && Len < Size - 1; p++)
	{
		char c = *p;
		if (c == ' ' && p > pszText && p[-1] == '.')
			c = '\n';
		Out[Len] = c;
		if (c == '\n')
			Col = 0, Space = -1;
		else
		{
			if (c == ' ')
				Space = Len;
			Col++;
		}
		Len++;
		if (Col > ST_LINE_WRAP && Space >= 0)
		{
			Out[Space] = '\n';
			Col = Len - Space - 1;
			Space = -1;
		}
	}
	Out[Len] = 0;
}

// The line's text from the objectives (pObj, n): how many objectives it shows; empty when none runs. An objective with
// no message that feeds (its target) one with a message that is not complete is shown as that one: the map's
// sub-objectives (the two breakers feeding "power") read as their parent's line, whether the parent has started or not.
// Each one once, by step (those with none last), then in the map's order. Under it, "1 of 2 done" when it needs more
// than one fire, and the done words of the ones feeding it that are complete. A running objective with no message of its
// own or of a parent reads ST_LINE_FALLBACK (once). List: the rows of the client's panel (O an objective, C its count "1/2",
// D a complete one feeding it).
static int ObjectiveLine(const objective_t *pObj, int n, char *Out, int Size, bool List = false)
{
	Out[0] = 0;
	int Shown[ST_OBJECTIVES], nShown = 0;
	for (int o = 0; o < n && o < ST_OBJECTIVES; o++)
	{
		if (pObj[o].State != ST_RUNNING)
			continue;
		int Show = o;
		if (!pObj[o].Message[0])
		{
			int p = ObjectiveByName(pObj, n, pObj[o].Target, o);
			if (p >= 0 && pObj[p].State != ST_CLEARED && pObj[p].Message[0])
				Show = p;
		}
		bool Already = false;
		for (int i = 0; i < nShown; i++)
			Already |= Shown[i] == Show;
		if (!Already)
			Shown[nShown++] = Show;
	}
	for (int i = 1; i < nShown; i++) // by step, then the map's order
		for (int j = i; j > 0; j--)
		{
			int a = Shown[j - 1], b = Shown[j];
			int Sa = pObj[a].Step > 0 ? pObj[a].Step : 1 << 30, Sb = pObj[b].Step > 0 ? pObj[b].Step : 1 << 30;
			if (Sa < Sb || (Sa == Sb && a < b))
				break;
			Shown[j - 1] = b, Shown[j] = a;
		}
	bool Fallback = false;
	for (int i = 0; i < nShown; i++)
	{
		const objective_t &O = pObj[Shown[i]];
		if (!O.Message[0])
		{
			if (!Fallback)
				LineAdd(Out, Size, ST_LINE_FALLBACK, List ? 'O' : 0);
			Fallback = true;
			continue;
		}
		LineAdd(Out, Size, O.Message, List ? 'O' : 0);
		if (O.Need > 1)
		{
			char Count[32];
			_snprintf(Count, sizeof(Count) - 1, List ? "%d/%d" : "%d of %d done", min(O.Have, O.Need), O.Need), Count[sizeof(Count) - 1] = 0;
			LineAdd(Out, Size, Count, List ? 'C' : 0);
		}
		for (int c = 0; c < n && O.Name[0]; c++)
			if (c != Shown[i] && pObj[c].State == ST_CLEARED && pObj[c].Done[0] && !stricmp(pObj[c].Target, O.Name))
				LineAdd(Out, Size, pObj[c].Done, List ? 'D' : 0);
	}
	return nShown;
}

// The line's next send for a player: Delay seconds from now, or later if one is already due later
static void LineDue(objline_t &L, float Delay, const char *pszWhy)
{
	float At = gpGlobals->time + Delay;
	if (!L.DueAt || At > L.DueAt)
		L.DueAt = At;
	L.pszWhy = pszWhy;
}

// The list to a game that draws the panel, in parts; empty when no objective runs
const char *MSQuests_List(edict_t *pEdict, const char *pszObjectives); // quests.cpp: with the player's own quests below them
static void ListSend(edict_t *pEdict, bool Asked)
{
	const char *p = MSQuests_List(pEdict, s_ListText);
	for (int Part = 0;; Part++)
	{
		char Text[OBJ_PART + 1];
		strncpy(Text, p, OBJ_PART);
		Text[OBJ_PART] = 0;
		p += strlen(Text);
		MESSAGE_BEGIN(MSG_ONE, s_MsgObj, NULL, pEdict);
		WRITE_BYTE(OBJ_MSG_LIST);
		WRITE_BYTE(Part | (Asked ? OBJ_PART_ASKED : 0) | (*p ? 0 : OBJ_PART_LAST));
		WRITE_STRING(Text);
		MESSAGE_END();
		if (!*p)
			break;
	}
}

// For a player's own quests (quests.cpp): the panel's list again, and a pop-up. False: the game draws no panel
void MSStrike_ListTo(edict_t *pEdict)
{
	if (ObjPanel(pEdict))
		ListSend(pEdict, false);
}
bool MSStrike_PopupTo(edict_t *pEdict, int Kind, const char *pszText, int Have, int Need)
{
	if (!ObjPanel(pEdict))
		return false;
	char Text[151];
	Copy(Text, pszText, sizeof(Text));
	MESSAGE_BEGIN(MSG_ONE, s_MsgObj, NULL, pEdict);
	WRITE_BYTE(OBJ_MSG_POPUP);
	WRITE_BYTE(Kind);
	WRITE_BYTE(min(Have, 255));
	WRITE_BYTE(min(Need, 255));
	WRITE_STRING(Text);
	MESSAGE_END();
	return true;
}

// The line to one player, on the other channel than last time (see ST_LINE_CHAN_A); with no objective running, a blank
// one that takes the old line's place and is gone at once
static void LineSend(CBasePlayer *pPlayer, objline_t &L, bool Fade)
{
	bool Panel = ObjPanel(pPlayer->edict());
	if (Panel)
		ListSend(pPlayer->edict(), L.pszWhy && !strcmp(L.pszWhy, "command"));
	hudtextparms_t htp;
	memset(&htp, 0, sizeof(htp));
	htp.x = ST_LINE_X;
	htp.y = ST_LINE_Y;
	htp.channel = L.Chan == ST_LINE_CHAN_A ? ST_LINE_CHAN_B : ST_LINE_CHAN_A;
	htp.r1 = 190, htp.g1 = 225, htp.b1 = 255, htp.a1 = 255;
	htp.fadeinTime = Fade ? 0.3f : 0.0f;
	htp.fadeoutTime = s_LineText[0] ? 0.5f : 0.0f;
	htp.holdTime = s_LineText[0] ? ST_LINE_HOLD : 0.0f;
	if (!Panel)
		UTIL_HudMessage(pPlayer, htp, s_LineText[0] ? s_LineText : " ");
	L.Chan = htp.channel;
	L.SentAt = gpGlobals->time;
	L.DueAt = 0;
	L.Shown = s_LineText[0] != 0;
	s_LineSends++;
	ALERT(at_console, "msscript: objective line to %s (%s, channel %d)%s\n", STRING(pPlayer->pev->netname), L.pszWhy ? L.pszWhy : "again", htp.channel,
		  L.Shown ? "" : ", cleared");
	L.pszWhy = NULL;
}

// Every frame: the line built again; sent to all when it changed, to a player ST_LINE_SPAWN after their join or spawn
// (a respawn at a checkpoint is a spawn), and every ST_LINE_EVERY while an objective runs
static void LineThink()
{
	char Now[ST_LINE_SIZE];
	ObjectiveLine(s_Objectives, s_nObjectives, Now, sizeof(Now));
	bool Changed = strcmp(Now, s_LineText) != 0;
	if (Changed)
	{
		strcpy(s_LineText, Now);
		ObjectiveLine(s_Objectives, s_nObjectives, s_ListText, sizeof(s_ListText), true);
		char Log[ST_LINE_SIZE];
		strcpy(Log, Now);
		for (char *p = Log; *p; p++)
			if (*p == '\n')
				*p = '|';
		ALERT(at_console, "msscript: objective line now \"%s\"\n", Log);
	}
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		objline_t &L = s_Line[idx];
		CBasePlayer *pPlayer = Member(idx);
		if (!pPlayer)
		{
			if (L.WasMember)
				memset(&L, 0, sizeof(L));
			continue;
		}
		bool Living = Alive(pPlayer);
		if (!L.WasMember)
			LineDue(L, ST_LINE_SPAWN, "join");
		else if (!L.WasAlive && Living)
			LineDue(L, ST_LINE_SPAWN, "spawn");
		L.WasMember = true;
		L.WasAlive = Living;
		if (Changed)
			LineDue(L, 0, "changed");
		bool Due = L.DueAt && gpGlobals->time >= L.DueAt;
		if (!s_LineText[0])
		{
			if (L.Shown && Due)
				LineSend(pPlayer, L, false);
			else if (!L.Shown)
				L.DueAt = 0;
			continue;
		}
		if (Due || gpGlobals->time - L.SentAt >= ST_LINE_EVERY || L.SentAt > gpGlobals->time)
			LineSend(pPlayer, L, !L.Shown || L.pszWhy); // a fade-in when it is new to them; none on the periodic sends
	}
}

// The objective command (plugin.cpp): the line to the player's console and the centre of their screen, and on their HUD
// again
void MSStrike_ShowObjective(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (!s_Loaded || !s_nObjectives)
	{
		MSEventLog_Notice(pEdict, MSLOG_NORMAL, "This map has no objectives");
		return;
	}
	if (!s_LineText[0])
	{
		MSEventLog_Notice(pEdict, MSLOG_NORMAL, "No objective is running right now");
		CLIENT_PRINTF(pEdict, print_console, "No objective is running right now.\n");
		return;
	}
	CLIENT_PRINTF(pEdict, print_console, UTIL_VarArgs("%s\n", s_LineText));
	if (!ObjPanel(pEdict))
		MSEventLog_Notice(pEdict, MSLOG_OBJECTIVE, s_LineText);
	if (idx >= 1 && idx <= MAXPLAYERS && s_Line[idx].WasMember)
		LineDue(s_Line[idx], 0, "command");
}

// Holds
static void HoldStart(int h, const char *pszWhy)
{
	hold_t &H = s_Holds[h];
	H.State = ST_RUNNING;
	H.EndAt = gpGlobals->time + H.Seconds;
	H.EmptySince = 0;
	H.Said = (int)H.Seconds + 1;
	StartClock();
	char Line[128];
	if (H.Message[0])
		Copy(Line, H.Message, sizeof(Line));
	else
		_snprintf(Line, sizeof(Line) - 1, "Hold this position for %d seconds", (int)H.Seconds), Line[sizeof(Line) - 1] = 0;
	Say(&H.Zone, Line, s_SndLock);
	ALERT(at_console, "msscript: hold %s starts (%s), %.0f s\n", H.Name, pszWhy, H.Seconds);
}

static void HoldFail(int h)
{
	hold_t &H = s_Holds[h];
	H.State = ST_IDLE;
	H.EmptySince = 0;
	Say(&H.Zone, "The position is lost. Start the defence again", s_SndWipe, true);
	ALERT(at_console, "msscript: hold %s failed, no living player inside; its spawns start over\n", H.Name);
	for (int s = 0; s < s_nSpawns; s++)
		if (H.Name[0] && !stricmp(s_Spawns[s].Until, H.Name))
			SpawnReset(s);
}

static void HoldThink(int h)
{
	hold_t &H = s_Holds[h];
	if (H.State == ST_IDLE)
	{
		if (H.When != ST_WHEN_FIRED && WhenMet(H.When, H.Zone))
			HoldStart(h, s_WhenName[H.When]);
		return;
	}
	if (H.State != ST_RUNNING)
		return;
	if (!AnyoneInFight(H.Zone))
	{
		if (!H.EmptySince)
			H.EmptySince = gpGlobals->time;
		else if (gpGlobals->time - H.EmptySince >= ST_WIPE_GRACE)
		{
			HoldFail(h);
			return;
		}
	}
	else
		H.EmptySince = 0;
	float Left = H.EndAt - gpGlobals->time;
	if (Left <= 0)
	{
		H.State = ST_CLEARED;
		if (H.Music[0])
			s_MusicQuietUntil = gpGlobals->time + ST_MUSIC_AFTER;
		Say(&H.Zone, "The position is held", s_SndClear);
		MSAmmo_WaveCleared(H.Zone.Origin, H.Zone.Box ? (H.Zone.Maxs - H.Zone.Mins).Make2D().Length() * 0.5f : H.Zone.Radius, true);
		ALERT(at_console, "msscript: hold %s is held at %.0f s of the strike\n", H.Name, gpGlobals->time - s_ClockAt);
		Fire(H.Target);
		return;
	}
	int Mark = HoldMark(Left, H.Said);
	if (Mark)
	{
		H.Said = Mark;
		Say(&H.Zone, UTIL_VarArgs("%d seconds to hold", Mark), s_SndWave, true);
		ALERT(at_console, "msscript: hold %s, %d s left\n", H.Name, Mark);
	}
}

// Caches
static void CacheRemove(cache_t &C)
{
	for (int i = 0; i < MAXPLAYERS; i++) // its shares go with it
		MSStore_Deactivate(CacheStore((int)(&C - s_Caches), i));
	if (C.pEdict && !C.pEdict->free && C.pEdict->pvPrivateData == C.pPrivate)
		C.pEdict->v.flags |= FL_KILLME;
	C.pEdict = NULL;
	C.pPrivate = NULL;
}

static void CacheAppear(cache_t &C, const char *pszWhy)
{
	C.State = ST_RUNNING;
	C.Used = C.nIds = 0;
	if (!s_ChestModelUsed)
		return;
	CacheRemove(C);
	edict_t *pEdict = CREATE_NAMED_ENTITY(ALLOC_STRING("info_target"));
	if (FNullEnt(pEdict))
		return;
	pEdict->v.classname = ALLOC_STRING("msscript_cache");
	SET_MODEL(pEdict, s_ChestModelUsed);
	pEdict->v.solid = SOLID_NOT;
	pEdict->v.movetype = MOVETYPE_TOSS;
	pEdict->v.takedamage = DAMAGE_NO;
	pEdict->v.angles = C.Angles;
	pEdict->v.renderfx = kRenderFxGlowShell; // a green shell: supplies
	pEdict->v.rendercolor = Vector(80, 220, 120);
	pEdict->v.renderamt = 6;
	SET_SIZE(pEdict, Vector(-16, -16, 0), Vector(16, 16, 24));
	SET_ORIGIN(pEdict, C.Origin + Vector(0, 0, 4));
	C.pEdict = pEdict;
	C.pPrivate = pEdict->pvPrivateData;
	ALERT(at_console, "msscript: cache %s is there (%s) at %.0f %.0f %.0f\n", C.Name[0] ? C.Name : "(no name)", pszWhy, C.Origin.x, C.Origin.y, C.Origin.z);
}

// Whether a player still has something in the cache's shares
static bool CacheLeft(cache_t &C)
{
	for (int i = 0; i < C.nIds; i++)
		if (StoreLeft(MSStore_Get(CacheStore((int)(&C - s_Caches), i))))
			return true;
	return false;
}

// USE on a cache. What is left of the player's share first: the search window on it. Else a new use: his guns topped up at once,
// and the health items in his share (a store of his alone), shown in the search window
#define ST_CACHE_TITLE "Supply cache"
static void CacheUse(cache_t &C, CBasePlayer *pPlayer)
{
	edict_t *pEdict = pPlayer->edict();
	const int Cache = (int)(&C - s_Caches);
	msstring Id = MSHost_CharacterID(pPlayer);
	int User = -1;
	for (int i = 0; i < C.nIds && User < 0; i++)
		if (!strcmp(C.Ids[i], Id.c_str()))
			User = i;
	msstore_t *pStore = User >= 0 ? MSStore_Get(CacheStore(Cache, User)) : NULL;
	if (StoreLeft(pStore))
	{
		MSChests_OfferPlain(pStore, pPlayer, C.pEdict, ST_CACHE_TITLE, ShareTaken);
		return;
	}
	if (User >= 0 && !C.Uses)
	{
		MSEventLog_Notice(pEdict, MSLOG_UNABLE, "You took your share of these supplies");
		return;
	}
	if (C.State != ST_RUNNING) // used up: it stands only for the shares still in it
	{
		MSEventLog_Notice(pEdict, MSLOG_UNABLE, "The cache is empty");
		return;
	}
	if (User < 0 && C.nIds < MAXPLAYERS)
	{
		User = C.nIds++;
		Copy(C.Ids[User], Id.c_str(), sizeof(C.Ids[0]));
	}
	int Given = 0, Rounds = 0;
	pStore = NULL;
	if (C.HealthCount > 0 && User >= 0)
	{
		msstring Why;
		pStore = MSStore_Create(CacheStore(Cache, User));
		if (!MSStore_AddItem(pStore, C.Health, C.HealthCount, Why))
			ALERT(at_console, "msscript: cache %s's %s: %s\n", C.Name[0] ? C.Name : "(no name)", C.Health, Why.c_str());
	}
	else if (C.HealthCount > 0) // no room left to keep his share (MAXPLAYERS characters used it): given at once, the rest at his feet
	{
		Given = MSInv_Give(pPlayer, C.Health, C.HealthCount);
		if (Given < C.HealthCount)
			MSPickups_Place(C.Health, C.HealthCount - Given, pPlayer->pev->origin + Vector(0, 0, 16));
	}
	if (C.Ammo)
		Rounds = MSAmmo_Topup(pPlayer);
	bool Window = StoreLeft(pStore) > 0;
	if (!Window || Rounds > 0)
		MSEventLog_Notice(pEdict, MSLOG_NORMAL, Window ? "You take the ammunition" : "You take the supplies");
	C.Used++;
	s_Dirty = true;
	MSHost_CharacterSave(pPlayer);
	ALERT(at_console, "msscript: %s opens cache %s: %d %s in the search window, %d in the inventory, %d rounds\n", STRING(pPlayer->pev->netname),
		  C.Name[0] ? C.Name : "(no name)", Window ? C.HealthCount : 0, C.Health, Given, Rounds);
	if (C.Used == 1)
		Fire(C.Target);
	if (C.Uses && C.Used >= C.Uses)
	{
		C.State = ST_CLEARED; // it stands while a share holds something (CacheThink)
		if (!Window && !CacheLeft(C))
		{
			CacheRemove(C);
			ALERT(at_console, "msscript: cache %s is empty\n", C.Name[0] ? C.Name : "(no name)");
		}
	}
	if (Window)
		MSChests_OfferPlain(pStore, pPlayer, C.pEdict, ST_CACHE_TITLE, ShareTaken);
}

// A use key pressed (ChestsThink): the cache in front of the player, if any
static bool CachesUse(CBasePlayer *pPlayer, const Vector &Eyes)
{
	edict_t *pEdict = pPlayer->edict();
	for (int c = 0; c < s_nCaches; c++)
	{
		cache_t &C = s_Caches[c];
		if ((C.State != ST_RUNNING && C.State != ST_CLEARED) || !C.pEdict || C.pEdict->free || C.pEdict->pvPrivateData != C.pPrivate)
			continue;
		Vector To = C.pEdict->v.origin + Vector(0, 0, 12) - Eyes;
		float Dist = To.Length();
		bool AtFeet = (C.pEdict->v.origin - pEdict->v.origin).Make2D().Length() < 48;
		if (Dist > ST_CHEST_REACH || (!AtFeet && Dist > 1 && DotProduct(To / Dist, gpGlobals->v_forward) < 0.7f))
			continue;
		CacheUse(C, pPlayer);
		return true;
	}
	return false;
}

static void CacheThink(int c)
{
	cache_t &C = s_Caches[c];
	if (C.State == ST_IDLE && C.When != ST_WHEN_FIRED && (C.When == ST_WHEN_START || WhenMet(C.When, C.Zone)))
		CacheAppear(C, s_WhenName[C.When]); // start: from the map's start, no player needed
	// used up, it stands while a share holds something: then it goes
	if (C.State == ST_CLEARED && C.pEdict && gpGlobals->time >= s_CacheLook[c])
	{
		s_CacheLook[c] = gpGlobals->time + 0.5f;
		if (!CacheLeft(C))
		{
			CacheRemove(C);
			ALERT(at_console, "msscript: cache %s is empty\n", C.Name[0] ? C.Name : "(no name)");
		}
	}
}

// For travel.cpp: whether the strike has an entity of this name ("strike": the strike itself), and whether that is done
bool MSStrike_Named(const char *pszName, bool *pDone)
{
	if (!s_Loaded || !pszName || !pszName[0])
		return false;
	if (stricmp(pszName, "strike"))
		return NameIsEntity(pszName, pDone);
	if (pDone)
		*pDone = s_Complete;
	return true;
}

// The bridge: the map's named strike entities, and the fires reTS's CMSSignal counts on them (iuser4)
static void FindWatches()
{
	s_nWatch = 0;
	for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities && s_nWatch < ST_WATCH; i++)
	{
		edict_t *pEnt = INDEXENT(i);
		if (!pEnt || pEnt->free || !pEnt->pvPrivateData || !OurClass(pEnt) || !pEnt->v.targetname)
			continue;
		const char *pszName = STRING(pEnt->v.targetname);
		if (!pszName || !pszName[0])
			continue;
		watch_t &W = s_Watch[s_nWatch++];
		W.pEdict = pEnt;
		Copy(W.Name, pszName, sizeof(W.Name));
		W.Seen = pEnt->v.iuser4;
	}
	s_WatchFound = true;
	ALERT(at_console, "msscript: the strike watches %d named entities for the map's fires\n", s_nWatch);
}

static void PollWatches()
{
	int Moved[ST_WATCH];
	for (int i = 0; i < s_nWatch; i++)
	{
		watch_t &W = s_Watch[i];
		Moved[i] = 0;
		if (!W.pEdict || W.pEdict->free)
			continue;
		Moved[i] = W.pEdict->v.iuser4 - W.Seen;
		W.Seen = W.pEdict->v.iuser4;
	}
	// a name on several entities: a fire reaches each of them, and counts once (the most any of them moved)
	for (int i = 0; i < s_nWatch; i++)
	{
		if (Moved[i] <= 0)
			continue;
		int n = Moved[i];
		bool Earlier = false;
		for (int j = 0; j < s_nWatch; j++)
			if (j != i && Moved[j] > 0 && !stricmp(s_Watch[j].Name, s_Watch[i].Name))
			{
				if (j < i)
					Earlier = true;
				n = max(n, Moved[j]);
			}
		if (Earlier)
			continue;
		s_MapFired = true; // the map's own entities fired it (a button, a relay): they stay as they are now
		for (int k = 0; k < n && k < 16; k++)
			Signal(s_Watch[i].Name, "the map");
	}
}

// The name bus: every strike entity of this name (and every checkpoint) is fired
static void Signal(const char *pszName, const char *pszFrom)
{
	if (!pszName || !pszName[0] || !s_Loaded)
		return;
	if (s_SignalDepth >= ST_SIGNAL_DEPTH)
	{
		ALERT(at_console, "msscript: strike signal %s from %s is %d fires deep; the map's targets make a loop, it stops here\n", pszName, pszFrom, s_SignalDepth);
		return;
	}
	s_SignalDepth++;
	ALERT(at_console, "msscript: strike signal %s (from %s)\n", pszName, pszFrom);
	for (int a = 0; a < s_nArenas; a++)
		if (s_Arenas[a].State == ST_IDLE && !stricmp(s_Arenas[a].Name, pszName))
			ArenaStart(a);
	for (int b = 0; b < s_nBosses; b++)
		if (s_Bosses[b].State == ST_IDLE && !stricmp(s_Bosses[b].Name, pszName))
			BossStart(b);
	bool Entity = NameIsEntity(pszName, NULL);
	for (int s = 0; s < s_nSpawns; s++)
	{
		spawn_t &S = s_Spawns[s];
		if (S.State == ST_IDLE && !stricmp(S.Name, pszName))
			SpawnStart(s, "fired");
		else if (S.State == ST_RUNNING && !Entity && S.Until[0] && !stricmp(S.Until, pszName))
			S.UntilFired = true;
	}
	for (int m = 0; m < s_nPlaced; m++)
		if (s_Placed[m].State == ST_IDLE && !stricmp(s_Placed[m].Name, pszName))
			s_Placed[m].Woken = true;
	for (int o = 0; o < s_nObjectives; o++)
		if (!stricmp(s_Objectives[o].Name, pszName))
		{
			objective_t &O = s_Objectives[o];
			ObjectiveStep(o, ObjectiveFire(O.When, O.State, O.Have, O.Need), "fired");
		}
	for (int h = 0; h < s_nHolds; h++)
		if (s_Holds[h].State == ST_IDLE && !stricmp(s_Holds[h].Name, pszName))
			HoldStart(h, "fired");
	for (int c = 0; c < s_nCaches; c++)
		if (s_Caches[c].State == ST_IDLE && !stricmp(s_Caches[c].Name, pszName))
			CacheAppear(s_Caches[c], "fired");
	MSDeath_Signal(pszName);
	MSTravel_Signal(pszName);
	s_SignalDepth--;
}

// The whole strike back to its start
static void ResetAll(const char *pszWhy)
{
	for (int s = 0; s < s_nSpawns; s++)
		SpawnReset(s);
	for (int m = 0; m < s_nPlaced; m++)
		PlacedReset(m);
	for (int o = 0; o < s_nObjectives; o++)
		s_Objectives[o].State = ST_IDLE, s_Objectives[o].Have = 0;
	for (int h = 0; h < s_nHolds; h++)
		s_Holds[h].State = ST_IDLE, s_Holds[h].EmptySince = 0;
	for (int c = 0; c < s_nCaches; c++)
	{
		CacheRemove(s_Caches[c]);
		s_Caches[c].State = ST_IDLE;
		s_Caches[c].Used = s_Caches[c].nIds = 0;
	}
	MSDeath_StrikeReset();
	MSTravel_StrikeReset();
	for (int a = 0; a < s_nArenas; a++)
		ArenaReset(a, false);
	for (int b = 0; b < s_nBosses; b++)
		BossReset(b, false);
	for (int c = 0; c < s_nChests; c++)
		ChestRemove(s_Chests[c]);
	for (int i = 0; i < ST_LIVE; i++)
		if (s_Live[i].pEdict)
		{
			Remove(s_Live[i].pEdict, s_Live[i].pMonster);
			s_Live[i].pEdict = NULL;
		}
	s_ClockAt = 0;
	s_Complete = false;
	s_Dirty = false;
	s_EmptySince = 0;
	s_MusicQuietUntil = 0;
	ALERT(at_console, "msscript: the strike starts over (%s)\n", pszWhy);
}

// Humans connected, in any state (loading, on the character screen, playing): a slot whose userinfo has a name (the engine
// empties it as a client drops) and that is no bot
static int Humans()
{
	int n = 0;
	for (int idx = 1; idx <= gpGlobals->maxClients; idx++)
	{
		edict_t *pEdict = INDEXENT(idx);
		if (!pEdict || pEdict->free || FBitSet(pEdict->v.flags, FL_FAKECLIENT))
			continue;
		char *pInfo = GET_INFOKEYBUFFER(pEdict);
		const char *pszName = pInfo ? INFOKEY_VALUE(pInfo, "name") : NULL;
		if (pszName && pszName[0])
			n++;
	}
	return n;
}

// Whether the empty-server reset reloads the map: its entities moved, a member played since the map started, no human is
// connected, and no reload is on its way
static bool ReloadDue(bool MapFired, bool HadMember, int Humans, bool Reloading)
{
	return MapFired && HadMember && Humans == 0 && !Reloading;
}

// The empty-server reset: the strike's state, and the map itself when ReloadDue
static void EmptyReset()
{
	int nHumans = Humans();
	bool Reload = ReloadDue(s_MapFired, s_HadMember, nHumans, s_Reloading);
	ResetAll(Reload ? "no player in it; the map reloads" : "no player in it");
	if (!Reload)
	{
		if (s_MapFired)
			ALERT(at_console, "msscript: the map's entities stay as they are (%d humans connected, %s)\n", nHumans, s_HadMember ? "a member played" : "no member played");
		return;
	}
	s_Reloading = true;
	const char *pszMap = STRING(gpGlobals->mapname);
	ALERT(at_console, "msscript: the strike reloads %s: the map's entities were fired and nobody is connected\n", pszMap);
	SERVER_COMMAND(UTIL_VarArgs("changelevel %s\n", pszMap));
}

//
// The music (The music, at the top)
//
// The strike's track from its state: none once it is complete; else a running boss's, arena's or hold's own (in that order);
// else none in the quiet after a fight; else the exploring track. Empty strings for what is not there
static const char *MusicChoose(bool Complete, const char *pszBoss, const char *pszArena, const char *pszHold, bool Quiet, const char *pszExplore)
{
	if (Complete)
		return "";
	if (pszBoss && pszBoss[0])
		return pszBoss;
	if (pszArena && pszArena[0])
		return pszArena;
	if (pszHold && pszHold[0])
		return pszHold;
	return Quiet ? "" : (pszExplore ? pszExplore : "");
}

// The strike's track now, and why (for the log and status)
static const char *MusicNow(char *Why, int Size)
{
	const char *pszBoss = "", *pszArena = "", *pszHold = "", *pszWhy = "exploring";
	const char *pszBossName = "", *pszArenaName = "", *pszHoldName = "";
	for (int b = 0; b < s_nBosses && !pszBoss[0]; b++)
		if (s_Bosses[b].State == ST_RUNNING && s_Bosses[b].Music[0])
			pszBoss = s_Bosses[b].Music, pszBossName = s_Bosses[b].Name;
	for (int a = 0; a < s_nArenas && !pszArena[0]; a++)
		if (s_Arenas[a].State == ST_RUNNING && s_Arenas[a].Music[0])
			pszArena = s_Arenas[a].Music, pszArenaName = s_Arenas[a].Name;
	for (int h = 0; h < s_nHolds && !pszHold[0]; h++)
		if (s_Holds[h].State == ST_RUNNING && s_Holds[h].Music[0])
			pszHold = s_Holds[h].Music, pszHoldName = s_Holds[h].Name;
	bool Quiet = s_MusicQuietUntil > gpGlobals->time;
	const char *pszTrack = MusicChoose(s_Complete, pszBoss, pszArena, pszHold, Quiet, s_MusicExplore);
	if (s_Complete)
		pszWhy = "the strike is complete";
	else if (pszBoss[0])
		pszWhy = UTIL_VarArgs("boss %s", pszBossName);
	else if (pszArena[0])
		pszWhy = UTIL_VarArgs("arena %s", pszArenaName);
	else if (pszHold[0])
		pszWhy = UTIL_VarArgs("hold %s", pszHoldName);
	else if (Quiet)
		pszWhy = "quiet after a fight";
	Copy(Why, pszWhy, Size);
	return pszTrack;
}

// Whether this player said no to music: userinfo tsm_music 0 (ts_matchmode's music command mirrors its choice there)
static bool MusicOff(edict_t *pEdict)
{
	char *pInfo = GET_INFOKEYBUFFER(pEdict);
	const char *psz = pInfo ? INFOKEY_VALUE(pInfo, "tsm_music") : NULL;
	return psz && psz[0] && atoi(psz) == 0;
}

// One player's track (empty: stop), if it is not the one sent last; a bot only in the log
static void MusicSend(int idx, const char *pszTrack, const char *pszWhy)
{
	if (!strcmp(s_MusicSent[idx], pszTrack))
		return;
	edict_t *pEdict = INDEXENT(idx);
	bool Bot = FBitSet(pEdict->v.flags, FL_FAKECLIENT);
	if (!Bot)
		CLIENT_COMMAND(pEdict, pszTrack[0] ? UTIL_VarArgs("mp3 loop sound/music/%s\n", pszTrack) : (char *)"mp3 stop\n");
	ALERT(at_console, "msscript: music to %s: %s%s (%s)%s\n", STRING(pEdict->v.netname), pszTrack[0] ? "loop " : "stop", pszTrack, pszWhy,
		  Bot ? ", a bot: not sent" : "");
	Copy(s_MusicSent[idx], pszTrack, ST_MUSIC_SIZE);
	s_MusicSends++;
}

// Every member's track as the strike's; anyone else's stopped (a player back on the character screen)
static void MusicThink()
{
	if (gpGlobals->time < s_MusicNext)
		return;
	s_MusicNext = gpGlobals->time + ST_MUSIC_EVERY;
	char Why[ST_NAME + 16];
	const char *pszTrack = MusicNow(Why, sizeof(Why)), *pszWhy = Why;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		edict_t *pEdict = INDEXENT(idx);
		if (!pEdict || pEdict->free || !pEdict->pvPrivateData)
			continue;
		if (!Member(idx))
		{
			if (s_MusicSent[idx][0])
				MusicSend(idx, "", "not in the strike");
			continue;
		}
		bool Off = !FBitSet(pEdict->v.flags, FL_FAKECLIENT) && MusicOff(pEdict);
		MusicSend(idx, Off ? "" : pszTrack, Off ? "tsm_music 0" : pszWhy);
	}
}

// The map ends: a looping track would go on into the next map (the client keeps its mp3 through a changelevel)
static void MusicStopAll()
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		edict_t *pEdict = INDEXENT(idx);
		if (s_MusicSent[idx][0] && pEdict && !pEdict->free && pEdict->pvPrivateData)
			MusicSend(idx, "", "the map ends");
		s_MusicSent[idx][0] = 0;
	}
}

//
// The plugin's calls (plugin.cpp)
//
// The worldspawn, while the engine takes registrations and precaches (after the map's mode is decided and the host's map start)
void MSStrike_MapStart()
{
	s_MsgBoss = REG_USER_MSG("MSBoss", -1);
	s_MsgObj = REG_USER_MSG("MSObj", -1);
	s_nArenas = s_nSpots = s_nBosses = s_nChests = s_nDoors = 0;
	s_nSpawns = s_nPlaced = s_nObjectives = s_nHolds = s_nCaches = s_nWatch = s_FiredCps = 0;
	s_WatchFound = false;
	s_Members = s_SignalDepth = 0;
	s_DoorsFound = false;
	s_Loaded = false;
	s_ClockAt = 0;
	s_Complete = s_Dirty = false;
	s_EmptySince = 0;
	s_MapFired = s_HadMember = s_Reloading = false;
	memset(s_Live, 0, sizeof(s_Live));
	memset(s_Bar, 0, sizeof(s_Bar));
	memset(s_UseWasDown, 0, sizeof(s_UseWasDown));
	memset(s_CacheLook, 0, sizeof(s_CacheLook));
	memset(s_Line, 0, sizeof(s_Line));
	s_LineText[0] = s_ListText[0] = 0;
	s_LineSends = 0;
	s_MusicExplore[0] = 0;
	s_MusicQuietUntil = s_MusicNext = 0;
	s_MusicSends = 0;
	memset(s_MusicSent, 0, sizeof(s_MusicSent));
	if (!MSHost_Adventure())
		return;
	ReadMap(STRING(gpGlobals->mapname));
	if (!s_nArenas && !s_nBosses && !s_nChests && !s_nSpawns && !s_nPlaced && !s_nObjectives && !s_nHolds && !s_nCaches && !s_FiredCps)
		return;
	Precache();
	s_Loaded = true;
}

// Every frame
void MSStrike_Think()
{
	if (!s_Loaded || !MSHost_Adventure())
		return;
	if (!s_DoorsFound)
		FindDoors();
	int Members = 0;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
		Members += Member(idx) ? 1 : 0;
	if (!Members && !Humans())
	{
		if (s_Dirty)
		{
			if (!s_EmptySince)
				s_EmptySince = gpGlobals->time;
			else if (gpGlobals->time - s_EmptySince >= ST_EMPTY_RESET)
				EmptyReset();
		}
	}
	else
	{
		s_EmptySince = 0;
		if (Members)
			s_HadMember = true;
	}
	s_Members = Members;
	if (!s_WatchFound)
		FindWatches();
	PollWatches(); // the map's fires on the strike's entities (reTS's CMSSignal)
	for (int a = 0; a < s_nArenas; a++)
		ArenaThink(a);
	for (int b = 0; b < s_nBosses; b++)
		BossThink(b);
	for (int s = 0; s < s_nSpawns; s++)
		SpawnThink(s);
	for (int m = 0; m < s_nPlaced; m++)
		PlacedThink(m);
	for (int o = 0; o < s_nObjectives; o++)
		ObjectiveThink(o);
	for (int h = 0; h < s_nHolds; h++)
		HoldThink(h);
	for (int c = 0; c < s_nCaches; c++)
		CacheThink(c);
	DoorsThink();
	BarsThink();
	ChestsThink();
	LineThink();
	MusicThink();
}

void MSStrike_MapEnd()
{
	MusicStopAll();
	s_Loaded = false;
	s_nDoors = 0;
	s_nWatch = 0;
	s_WatchFound = false;
	memset(s_Live, 0, sizeof(s_Live));
}

void MSStrike_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx >= 1 && idx <= MAXPLAYERS)
	{
		memset(&s_Bar[idx], 0, sizeof(barstate_t));
		s_UseWasDown[idx] = false;
		memset(&s_Line[idx], 0, sizeof(objline_t));
		s_MusicSent[idx][0] = 0;
	}
}

// One check's line of msscript_strike test (the text is copied first: it may be UTIL_VarArgs's own buffer)
static void Report(bool Ok, const char *pszWhat, int &Pass, int &Fail)
{
	char Line[200];
	_snprintf(Line, sizeof(Line) - 1, "msscript_strike test: %s %s\n", Ok ? "PASS" : "FAIL", pszWhat);
	Line[sizeof(Line) - 1] = 0;
	(Ok ? Pass : Fail)++;
	SERVER_PRINT(Line);
}

// The encounters' rules without the game: PASS or FAIL for each
static void SelfTest()
{
	int Pass = 0, Fail = 0;
#define CHECK(cond, what) Report((cond), (what), Pass, Fail)
	CHECK(ParseWhen("fired", -1) == ST_WHEN_FIRED && ParseWhen("SEEN", -1) == ST_WHEN_SEEN && ParseWhen("start", -1) == ST_WHEN_START &&
			  ParseWhen("enter", -1) == ST_WHEN_ENTER && ParseWhen("soon", 7) == 7 && ParseWhen(NULL, 3) == 3,
		  "when reads enter, fired, start, seen, and keeps the default for anything else");
	// a spawn's schedule
	CHECK(SpawnDue(0, 6, 0, 2, 2) == 2, "total 6 maxlive 2: the first burst brings 2");
	CHECK(SpawnDue(0, 6, 0, 2, 5) == 2, "a burst never past maxlive");
	CHECK(SpawnDue(2, 6, 2, 2, 1) == 0, "none while maxlive are alive");
	CHECK(SpawnDue(2, 6, 1, 2, 1) == 1, "one refill when one died");
	CHECK(SpawnDue(5, 6, 0, 2, 1) == 1 && SpawnDue(5, 6, 0, 2, 4) == 1, "never past the total");
	CHECK(SpawnDue(6, 6, 0, 2, 1) == 0, "none once the total came");
	CHECK(SpawnDue(0, 6, 0, 2, 0) == 0, "no burst, none");
	{
		// a whole run: total 6, maxlive 2, one killed each step; never more than 2 alive, 6 in all, then none
		int Made = 0, Live = 0, Most = 0, Steps = 0;
		for (; Steps < 50 && (Made < 6 || Live > 0); Steps++)
		{
			int Due = SpawnDue(Made, 6, Live, 2, Made ? 1 : 2);
			Made += Due;
			Live += Due;
			Most = max(Most, Live);
			if (Live > 0)
				Live--; // one killed
		}
		CHECK(Made == 6 && Most == 2 && Live == 0, UTIL_VarArgs("a run of total 6 maxlive 2 makes %d, at most %d alive, in %d steps", Made, Most, Steps));
	}
	CHECK(Scaled(6, 1.0f) == 6 && Scaled(6, 1.5f) == 9 && Scaled(1, 0.2f) == 1 && Scaled(4, 0.5f) == 2, "a count through the difficulty's ratio, at least one");
	// an objective's counter
	{
		int State = ST_IDLE, Have = 0;
		int a = ObjectiveFire(ST_WHEN_START, State, Have, 2);
		int b = ObjectiveFire(ST_WHEN_START, State, Have, 2);
		int c = ObjectiveFire(ST_WHEN_START, State, Have, 2);
		CHECK(a == OBJ_STARTED && b == OBJ_DONE && c == 0 && Have == 2 && State == ST_CLEARED, "need 2: the first fire counts one, the second completes it, a third does nothing");
	}
	{
		int State = ST_RUNNING, Have = 0;
		int a = ObjectiveFire(ST_WHEN_START, State, Have, 1);
		CHECK(a == OBJ_DONE && State == ST_CLEARED, "need 1, running: one fire completes it");
	}
	{
		int State = ST_IDLE, Have = 0;
		int a = ObjectiveFire(ST_WHEN_FIRED, State, Have, 1);
		int b = ObjectiveFire(ST_WHEN_FIRED, State, Have, 1);
		CHECK(a == OBJ_STARTED && Have == 1 && b == OBJ_DONE, "when fired: the first fire starts it without counting, the next completes it");
	}
	// the objective line, on adv_mars's objectives
	{
		objective_t T[4];
		memset(T, 0, sizeof(T));
		Copy(T[0].Name, "power", ST_NAME);
		Copy(T[0].Message, "Restore power to the core hall. Throw the breakers in the west and east wings", sizeof(T[0].Message));
		T[0].Need = 2, T[0].Step = 1, T[0].When = ST_WHEN_ENTER;
		Copy(T[1].Name, "brk_w", ST_NAME);
		Copy(T[1].Done, "The west breaker is on", sizeof(T[1].Done));
		Copy(T[1].Target, "power", ST_NAME);
		Copy(T[2].Name, "brk_e", ST_NAME);
		Copy(T[2].Done, "The east breaker is on", sizeof(T[2].Done));
		Copy(T[2].Target, "power", ST_NAME);
		T[1].Need = T[2].Need = 1, T[1].When = T[2].When = ST_WHEN_START;
		Copy(T[3].Name, "a1_done", ST_NAME);
		Copy(T[3].Message, "The stair gate is open. Go down to the lower works", sizeof(T[3].Message));
		T[3].Need = 1, T[3].Step = 2, T[3].When = ST_WHEN_FIRED;
		char L[ST_LINE_SIZE];
		int n = ObjectiveLine(T, 4, L, sizeof(L));
		CHECK(n == 0 && !L[0], "objective line: empty when no objective runs");
		T[1].State = T[2].State = ST_RUNNING; // the breakers run from the start; power waits for its enter
		n = ObjectiveLine(T, 4, L, sizeof(L));
		CHECK(n == 1 && strstr(L, "Restore power to the core hall.\n") && strstr(L, "0 of 2 done") && !strstr(L, ST_LINE_FALLBACK) && !strstr(L, "breaker is on"),
			  "objective line: two running breakers with no message read once as the power objective they feed, 0 of 2 done");
		int Longest = 0, Col = 0;
		for (const char *p = L; *p; p++)
			Col = *p == '\n' ? 0 : Col + 1, Longest = max(Longest, Col);
		CHECK(Longest <= ST_LINE_WRAP, UTIL_VarArgs("objective line: its longest line is %d characters, at most %d", Longest, ST_LINE_WRAP));
		T[1].State = ST_CLEARED, T[1].Have = 1, T[0].State = ST_RUNNING, T[0].Have = 1; // the west breaker thrown
		n = ObjectiveLine(T, 4, L, sizeof(L));
		CHECK(n == 1 && strstr(L, "1 of 2 done") && strstr(L, "The west breaker is on") && !strstr(L, "east breaker"),
			  "objective line: one breaker thrown reads 1 of 2 done and the west breaker's done words");
		T[3].State = ST_RUNNING;
		n = ObjectiveLine(T, 4, L, sizeof(L));
		const char *pPower = strstr(L, "Restore"), *pNext = strstr(L, "Go down");
		CHECK(n == 2 && pPower && pNext && pPower < pNext, "objective line: two running, by step");
		T[2].State = ST_CLEARED, T[2].Have = 1, T[0].State = ST_CLEARED, T[0].Have = 2;
		n = ObjectiveLine(T, 4, L, sizeof(L));
		CHECK(n == 1 && !strcmp(L, "The stair gate is open.\nGo down to the lower works"), "objective line: power complete, the next one alone, no count for a single fire");
		T[3].State = ST_CLEARED;
		n = ObjectiveLine(T, 4, L, sizeof(L));
		CHECK(n == 0 && !L[0], "objective line: empty again when all are complete");
		objective_t U[2];
		memset(U, 0, sizeof(U));
		Copy(U[0].Name, "x", ST_NAME), Copy(U[1].Name, "y", ST_NAME);
		U[0].State = U[1].State = ST_RUNNING, U[0].Need = U[1].Need = 1;
		n = ObjectiveLine(U, 2, L, sizeof(L));
		CHECK(n == 2 && !strcmp(L, ST_LINE_FALLBACK), "objective line: running objectives with no message anywhere read the fallback once");
	}
	// a hold's time left
	CHECK(HoldMark(60, 61) == 0 && HoldMark(30, 61) == 30 && HoldMark(29, 30) == 0 && HoldMark(10, 30) == 10 && HoldMark(4.5f, 10) == 5 && HoldMark(4, 5) == 0,
		  "a hold says 30, 10 and 5 seconds once each");
	CHECK(HoldMark(20, 21) == 0 && HoldMark(9, 21) == 10 && HoldMark(3, 31) == 5, "a short hold starts below 30; a late look says the last mark passed");
	// a running fight's reach, on adv_mars's core hall: its arena box stands 64 inside the hall's walls (896 by 768)
	{
		zone_t Z;
		memset(&Z, 0, sizeof(Z));
		Z.Box = true;
		Z.Mins = Vector(-384, -256, 0), Z.Maxs = Vector(384, 384, 384);
		Vector Wall(430, -150, 40), Catwalk(0, 430, 228), Corner(-430, 430, 40), Works(0, -664, -220), Pad(-48, -1400, 36);
		CHECK(!InZone(Z, Wall, ST_ZONE_MARGIN) && InZone(Z, Wall, ST_FIGHT_REACH) && (ZoneNearest(Z, Wall) - Vector(384, -150, 40)).Length() < 0.01f,
			  "fight reach: a player by the core hall's east wall is past the zone's margin (the old rule reset the waves) and within reach, nearest the box's edge");
		CHECK(InZone(Z, Catwalk, ST_FIGHT_REACH) && InZone(Z, Corner, ST_FIGHT_REACH), "fight reach: the north catwalk and a corner of the hall are within reach");
		CHECK(InZone(Z, Vector(384 + 128 - 16, 0, 40), ST_FIGHT_REACH), "fight reach: a box inset 128 from its walls (sheet.mjs) reaches a player against the wall");
		CHECK(!InZone(Z, Works, ST_FIGHT_REACH) && !InZone(Z, Pad, ST_FIGHT_REACH), "fight reach: the checkpoints a fallen player comes back at (the works, the pad) are out of the fight");
		CHECK((ZoneNearest(Z, Vector(0, 0, 40)) - Vector(0, 0, 40)).Length() < 0.01f, "fight reach: a point inside the box is its own nearest");
		zone_t R;
		memset(&R, 0, sizeof(R));
		R.Origin = Vector(100, 0, 0), R.Radius = 200, R.Height = 64;
		CHECK((ZoneNearest(R, Vector(500, 0, 300)) - Vector(300, 0, 64)).Length() < 0.01f, "fight reach: a radius zone's nearest point is on its rim, its height held");
	}
	// the empty-server reset's map reload
	CHECK(ReloadDue(true, true, 0, false), "reload: the map's entities fired, a member played, nobody connected: the map reloads");
	CHECK(!ReloadDue(true, true, 1, false), "reload: never while a human is connected (on the character screen too)");
	CHECK(!ReloadDue(false, true, 0, false), "reload: nothing of the map's fired, the strike's own reset is enough");
	CHECK(!ReloadDue(true, false, 0, false), "reload: no member since the map started (a server of bots) never reloads, so a reload cannot loop");
	CHECK(!ReloadDue(true, true, 0, true), "reload: once, while the changelevel is on its way");
	// the music's choice by the strike's state (MusicChoose: complete, boss, arena, hold, quiet, exploring)
	{
		const char *X = "rachels_song.mp3", *A = "clubbedtodeath_ii.mp3", *B = "grammaton_cleric.mp3", *H = "supression.mp3";
		CHECK(!strcmp(MusicChoose(false, "", "", "", false, X), X), "music: no fight running, the exploring track");
		CHECK(!strcmp(MusicChoose(false, "", A, "", false, X), A), "music: an arena running, its track");
		CHECK(!strcmp(MusicChoose(false, B, A, H, false, X), B) && !strcmp(MusicChoose(false, "", A, H, false, X), A),
			  "music: a boss's track over an arena's, an arena's over a hold's");
		CHECK(!strcmp(MusicChoose(false, "", "", H, false, X), H), "music: a hold running, its track");
		CHECK(!strcmp(MusicChoose(false, "", "", "", true, X), "") && !strcmp(MusicChoose(false, "", A, "", true, X), A),
			  "music: quiet after a fight ends well (its success sound); a fight that starts in the quiet has its track");
		CHECK(!strcmp(MusicChoose(true, B, A, H, false, X), "") && !strcmp(MusicChoose(true, "", "", "", false, X), ""), "music: the strike complete, none");
		CHECK(!strcmp(MusicChoose(false, "", "", "", false, ""), ""), "music: a map with no exploring track plays none outside its fights");
		char N[ST_MUSIC_SIZE];
		CHECK(MusicName("rachels_song", N, sizeof(N)) && !strcmp(N, "rachels_song.mp3") && MusicName("supression.MP3", N, sizeof(N)) && !strcmp(N, "supression.MP3"),
			  "music: a key with or without .mp3 names the mp3");
		CHECK(!MusicName("vangelis.wav", N, sizeof(N)) && !MusicName("a;quit", N, sizeof(N)) && !MusicName("../x", N, sizeof(N)) && !MusicName("a b", N, sizeof(N)) &&
				  !MusicName("", N, sizeof(N)) && !N[0],
			  "music: no wav, no path, no command, no space (the name goes into a client command)");
	}
	SERVER_PRINT(UTIL_VarArgs("msscript_strike test: %d of %d pass\n", Pass, Pass + Fail));
#undef CHECK
}

// msscript_strike status|start [<name>]|fire <name>|clear|kill|reset|test: for tests. start begins a waiting arena or boss, fire
// fires a name as a map's trigger would (the game's entities of that name and the strike's), clear kills the monsters the
// strike spawned and placed, kill the bosses, reset puts the whole strike back, test checks the encounters' rules
static void Cmd_Strike()
{
	const char *pszOp = CMD_ARGC() >= 2 ? CMD_ARGV(1) : "status";
	if (!stricmp(pszOp, "test"))
	{
		SelfTest();
		return;
	}
	if (!s_Loaded)
	{
		SERVER_PRINT(UTIL_VarArgs("msscript_strike: %s has no strike entities\n", STRING(gpGlobals->mapname)));
		return;
	}
	static const char *States[] = {"waiting", "running", "cleared"};
	if (!stricmp(pszOp, "reset"))
		ResetAll("msscript_strike reset");
	else if (!stricmp(pszOp, "start"))
	{
		// the named waiting arena or boss (all waiting ones without a name) starts as if a player had come in; with nobody
		// inside it resets ST_WIPE_GRACE seconds later
		const char *pszName = CMD_ARGC() >= 3 ? CMD_ARGV(2) : "";
		for (int a = 0; a < s_nArenas; a++)
			if (s_Arenas[a].State == ST_IDLE && (!pszName[0] || !stricmp(pszName, s_Arenas[a].Name)))
				ArenaStart(a);
		for (int b = 0; b < s_nBosses; b++)
			if (s_Bosses[b].State == ST_IDLE && (!pszName[0] || !stricmp(pszName, s_Bosses[b].Name)))
				BossStart(b);
	}
	else if (!stricmp(pszOp, "fire"))
	{
		if (CMD_ARGC() < 3)
			SERVER_PRINT("usage: msscript_strike fire <name>\n");
		else
		{
			char Name[ST_NAME];
			Copy(Name, CMD_ARGV(2), sizeof(Name));
			Fire(Name);
		}
	}
	else if (!stricmp(pszOp, "clear") || !stricmp(pszOp, "kill"))
	{
		bool Bosses = !stricmp(pszOp, "kill");
		if (!Bosses)
		{
			for (int i = 0; i < ST_LIVE; i++)
				if (s_Live[i].pEdict)
				{
					CMSMonster *pMonster = LiveMonster(s_Live[i].pEdict, s_Live[i].pMonster);
					if (pMonster)
						pMonster->TakeDamage(VARS(INDEXENT(0)), VARS(INDEXENT(0)), pMonster->pev->health + 1000, DMG_GENERIC);
				}
			for (int m = 0; m < s_nPlaced; m++)
				if (CMSMonster *pMonster = s_Placed[m].State == ST_RUNNING ? LiveMonster(s_Placed[m].pEdict, s_Placed[m].pMonster) : NULL)
					pMonster->TakeDamage(VARS(INDEXENT(0)), VARS(INDEXENT(0)), pMonster->pev->health + 1000, DMG_GENERIC);
		}
		for (int b = 0; b < s_nBosses && Bosses; b++)
			if (CMSMonster *pMonster = BossMonster(s_Bosses[b]))
				pMonster->TakeDamage(VARS(INDEXENT(0)), VARS(INDEXENT(0)), pMonster->pev->health + 1000, DMG_GENERIC);
	}
	SERVER_PRINT(UTIL_VarArgs("msscript: strike clock %.0f s%s\n", s_ClockAt ? gpGlobals->time - s_ClockAt : 0.0f, s_Complete ? ", complete" : ""));
	SERVER_PRINT(UTIL_VarArgs("msscript:   empty-server reset: map entities %s, %s, %d humans connected%s\n", s_MapFired ? "fired" : "untouched",
							  s_HadMember ? "a member played" : "no member yet", Humans(), s_Reloading ? ", reload sent" : ""));
	for (int a = 0; a < s_nArenas; a++)
		SERVER_PRINT(UTIL_VarArgs("msscript:   arena %s: %s, wave %d of %d, %d monsters alive\n", s_Arenas[a].Name, States[s_Arenas[a].State], s_Arenas[a].Wave,
								  s_Arenas[a].Waves, LiveCount(a)));
	for (int b = 0; b < s_nBosses; b++)
	{
		CMSMonster *pMonster = BossMonster(s_Bosses[b]);
		char Hp[48] = ""; // UTIL_VarArgs has one buffer: not twice in one line
		if (pMonster)
			_snprintf(Hp, sizeof(Hp) - 1, ", %.0f of %.0f hp", pMonster->pev->health, s_Bosses[b].MaxSeen);
		SERVER_PRINT(UTIL_VarArgs("msscript:   boss %s (%s): %s%s\n", s_Bosses[b].Name, s_Bosses[b].Monster, States[s_Bosses[b].State], Hp));
	}
	for (int c = 0; c < s_nChests; c++)
	{
		int Taken = 0;
		for (int i = 0; i < s_Chests[c].nShares; i++)
			Taken += s_Chests[c].Shares[i].Stocked && !StoreLeft(MSStore_Get(ChestStore(c, i))) ? 1 : 0;
		SERVER_PRINT(UTIL_VarArgs("msscript:   chest %d: %s, %d of %d shares taken\n", c, s_Chests[c].pEdict ? "there" : "not yet", Taken, s_Chests[c].nShares));
	}
	for (int d = 0; d < s_nDoors; d++)
		SERVER_PRINT(UTIL_VarArgs("msscript:   door %s: wants %s\n", s_Doors[d].Name, WantClosed(s_Doors[d].Name) ? "closed" : "open"));
	for (int s = 0; s < s_nSpawns; s++)
	{
		spawn_t &S = s_Spawns[s];
		int Live = S.State == ST_RUNNING ? SpawnLive(s) : 0;
		SERVER_PRINT(UTIL_VarArgs("msscript:   spawn %s (%s, when %s): %s%s, %d of %d made, %d alive, %d killed\n", S.Name, S.Monster, s_WhenName[S.When], States[S.State],
								  S.Stopped ? " (stopped)" : "", S.Made, S.State == ST_IDLE ? S.Total : S.TotalNow, Live, S.Killed));
	}
	static const char *PlacedStates[] = {"not there yet", "there", "dead"};
	for (int m = 0; m < s_nPlaced; m++)
		SERVER_PRINT(UTIL_VarArgs("msscript:   placed monster %s (%s, wake %s): %s\n", s_Placed[m].Name, s_Placed[m].Monster, s_Placed[m].WakeFired ? "fired" : "sight",
								  PlacedStates[s_Placed[m].State]));
	for (int o = 0; o < s_nObjectives; o++)
		SERVER_PRINT(UTIL_VarArgs("msscript:   objective %s (when %s): %s, %d of %d\n", s_Objectives[o].Name, s_WhenName[s_Objectives[o].When],
								  s_Objectives[o].State == ST_CLEARED ? "complete" : States[s_Objectives[o].State], s_Objectives[o].Have, s_Objectives[o].Need));
	if (s_nObjectives)
	{
		char Log[ST_LINE_SIZE];
		strcpy(Log, s_LineText);
		for (char *p = Log; *p; p++)
			if (*p == '\n')
				*p = '|';
		SERVER_PRINT(UTIL_VarArgs("msscript:   objective line \"%s\", sent %d times\n", Log, s_LineSends));
	}
	for (int h = 0; h < s_nHolds; h++)
	{
		hold_t &H = s_Holds[h];
		SERVER_PRINT(UTIL_VarArgs("msscript:   hold %s (when %s): %s, %.0f s left\n", H.Name, s_WhenName[H.When], H.State == ST_CLEARED ? "held" : States[H.State],
								  H.State == ST_RUNNING ? H.EndAt - gpGlobals->time : H.State == ST_IDLE ? H.Seconds : 0.0f));
	}
	for (int c = 0; c < s_nCaches; c++)
		SERVER_PRINT(UTIL_VarArgs("msscript:   cache %s (when %s): %s, %d uses\n", s_Caches[c].Name, s_WhenName[s_Caches[c].When],
								  s_Caches[c].State == ST_IDLE ? "not there yet" : s_Caches[c].State == ST_RUNNING ? "there" : "empty", s_Caches[c].Used));
	SERVER_PRINT(UTIL_VarArgs("msscript:   %d named entities watched for the map's fires\n", s_nWatch));
	{
		char Why[ST_NAME + 16];
		const char *pszTrack = MusicNow(Why, sizeof(Why));
		SERVER_PRINT(UTIL_VarArgs("msscript:   music: %s (%s), exploring %s, %d commands sent\n", pszTrack[0] ? pszTrack : "none", Why,
								  s_MusicExplore[0] ? s_MusicExplore : "(none)", s_MusicSends));
		for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
			if (s_MusicSent[idx][0])
				SERVER_PRINT(UTIL_VarArgs("msscript:     %s hears %s\n", STRING(INDEXENT(idx)->v.netname), s_MusicSent[idx]));
	}
}

// Once, as the plugin attaches
void MSStrike_Register()
{
	REG_SVR_COMMAND("msscript_strike", Cmd_Strike);
}
