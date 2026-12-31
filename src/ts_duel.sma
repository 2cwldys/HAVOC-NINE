/*
 * ts_duel -- DUEL, a game mode: nobody can attack or hurt anybody until the two of them have agreed to a duel.
 *
 * On by itself on every map called ts_duel_<name> (duel_enabled 1). TS's own deathmatch rules underneath, no ts_matchmode.
 *   - whoever fights no duel has the lobby's menu open: everybody on the server with his duels won and lost and whether he is free. A name
 *     asks him for a duel. A bot says yes at once, a player gets the question in a window of its own;
 *   - everything is in instances of the one map, on the one server: each duel, each player by himself, and the group room, where those who
 *     chose it in the menu see each other. Who is in one neither sees, touches nor hears another. An instance is a bit of pev_groupinfo,
 *     the engine's own groups; the game library takes sounds, sparks and blood along (reTS dlls/h9_instance.cpp);
 *   - picked with the name: a duel with katanas, hand to hand, or with combat knives; and as specialists, which is any of those three with
 *     The Specialists' kung fu powerup from the start;
 *   - "Watch a duel" makes a player a spectator inside that duel's instance until it is over;
 *   - both duellists are put on their marks (the info_targets h9_dojo_a and h9_dojo_b, else where they stand), healed, and held there for
 *     the duel_countdown seconds; then they fight until one of them falls. Afterwards each is back where he was, menu and all;
 *   - duellists may go anywhere. With duel_bounds 1 a duel is fought in its square (the info_targets h9_ring_a and h9_ring_b, two of its
 *     corners, any height): who steps out of it brings both back to their marks, with "Stay in the battle" on their screens; their health
 *     stays as it is. A map without them has no square;
 *   - in the group room anybody may fight anybody, for practice: nothing of it is counted, not on the scoreboard, not in a career
 *     (h9_compete reads duel_brawl). A bot there walks about and fights only who has struck it;
 *   - the scoreboard has the duels won and lost. A duel between two players with havoc9.org accounts counts for their careers, by the kill
 *     h9_compete reports (h9web: duelXp to the winner, duelLossXp to the loser);
 *   - blades and fists only: every other weapon is taken away, nothing can be bought, and there are no powerups (duel_powerups 1: the players'
 *     own again). A katana comes with a spawn and with a duel; who drops his has dropped it;
 *   - duel_bots bots are kept on the server, by RCBot, while somebody plays, in the group room.
 *     They wear the seven player models of The Specialists 3.0 itself;
 *   - duel_auto N: bots keep N duels going among themselves, each in an instance of its own.
 *
 * How the katana itself fights is the game library's (h9_blade); that it rests in the hands of who is in no duel is too, by the physics
 * key h9rest, which his own game reads as well (reTS common/h9_blade.h). Whom a bot fights is the key h9foe; "h9_duel" makes a spectator.
 */
#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <fun>
#include <tsfun>
#include <h9_vgui>

#define PLUGIN "TS Duel"
#define VERSION "1.0"
#define AUTHOR "H9"

#define KATANA 34
#define KNIFE 25 // the combat knife
#define KUNGFU 36
#define ASK_PANEL "duel.ask"
#define STAY_PANEL "duel.stay"
#define KEY_PANEL "duel.key"	// says which key opens the menu, once, to who comes in
#define TASK_KEY 4200
#define ASK_MENU "Duel Ask"
#define LOBBY_PANEL "duel.lobby"
#define LOBBY_MENU "Duel Lobby"
#define ON_A_PAGE 5
#define SAY_PANEL "duel.say"	// a line in the middle of the screen
#define COUNT_PANEL "duel.count"
#define BRAWL_FOR 12.0	// seconds after the last blow that a bot of the group room fights back
#define OUT_BY 8.0	// units his middle may be over the line
#define ROOM 0	// the bit of the group room; 1 to 29 are duels
#define DUELS 29
#define KEEP_FREE 9	// of them the bots leave to the players
#define ALONE 30	// no group of the engine's: whoever has it is by himself, however many do (reTS dlls/h9_instance.h)
#define ASK_FOR 12.0	// seconds a question to a player stands
#define TASK_TICK 4100
#define HURRY 5	// the last seconds of the countdown are heard
#define OVER_FOR 3	// seconds the two are still by themselves after it

enum { FREE = 0, COUNTING, FIGHTING, OVER }
enum { KATANAS = 0, HANDS, KNIVES, KINDS } // what a duel is fought with
#define SPECIAL 4	// and this added to it: as specialists, with the kung fu powerup
enum { LIST = 0, PEOPLE, PICK, PICK_SPECIAL, SETTINGS } // what his menu shows
#define TAG_DUEL 12	// the scoreboard's word beside a name (reTS cl_dll/vgui_ScorePanel.cpp)
#define TAG_WATCH 13
// What a bot is there for, and what stands before its name
enum { DUELIST = 0, BRAWLER, SPARRER } // duels anybody; fights in the group room and takes a duel only there; duels players only, no bots
new const TAGS[][] = { "", "[No Duel] ", "[Players Only] " }
#define PICKS_AT 700.0	// units: whom such a bot goes for
#define COMES_AFTER 0.3	// seconds from his place in an instance to the light he arrives in: he is put on his mark meanwhile
#define COMES_FOR 2.6	// seconds the light stays on him
#define COMES_AGAIN 4.0	// seconds before the same one arrives in it again
#define LIGHT_FRAMES 12
#define USE_AT 110.0	// units: who may be asked with the use key

new bool:g_on
new g_cBotScores // duel_bot_scores
new g_cOn, g_cBots, g_cCountdown, g_cAuto, g_cLimit, g_cBounds, g_cBrawl, g_cSpar
new g_type[MAX_PLAYERS + 1], Float:g_calm[MAX_PLAYERS + 1] // DUELIST and so on; nobody of the group room picks a fight with him until then
new bool:g_asks[MAX_PLAYERS + 1] // the use key brought up his hidden menu
new bool:g_face[MAX_PLAYERS + 1] // whom he picked he stands before: a [No Duel] bot says yes to that
// a duel is its two players: each has the other in g_foe, and both the same state
new g_state[MAX_PLAYERS + 1], g_foe[MAX_PLAYERS + 1], g_left[MAX_PLAYERS + 1], Float:g_ends[MAX_PLAYERS + 1]
new g_kind[MAX_PLAYERS + 1] // of his duel: KATANAS and so on, and SPECIAL
new g_watch[MAX_PLAYERS + 1] // whose duel he looks on at
new g_angry[MAX_PLAYERS + 1], Float:g_angryTill[MAX_PLAYERS + 1] // in the group room: whom he trades blows with
new g_wantKind[MAX_PLAYERS + 1], g_view[MAX_PLAYERS + 1], g_pick[MAX_PLAYERS + 1], g_foeTold[MAX_PLAYERS + 1]
new g_set[MAX_PLAYERS + 1][4], Float:g_hint[MAX_PLAYERS + 1] // his own game's settings, -1 not known; when he was last told of the menu
public duel_brawl // 1 while somebody of the group room dies: h9_compete leaves that kill out
new g_wantBy[MAX_PLAYERS + 1], Float:g_wantUntil[MAX_PLAYERS + 1]
new g_health[MAX_PLAYERS + 1] // as his last frame began
new const LIGHT[] = "sprites/h9_beam.spr", LIGHT_HEARD[] = "h9/beam/go.wav" // the Adventure gate's (ARP_H9Beam)
new bool:g_light
new g_wasIn[MAX_PLAYERS + 1], Float:g_comes[MAX_PLAYERS + 1], Float:g_came[MAX_PLAYERS + 1], g_glow[MAX_PLAYERS + 1] // the instance he was last seen in alive, -1 none; his light
new g_wins[MAX_PLAYERS + 1], g_losses[MAX_PLAYERS + 1]
new g_bit[MAX_PLAYERS + 1], g_lastBit // his instance
new bool:g_room[MAX_PLAYERS + 1] // he chose the group room
new bool:g_hidden[MAX_PLAYERS + 1], g_page[MAX_PLAYERS + 1], g_row[MAX_PLAYERS + 1][ON_A_PAGE], g_drawn[MAX_PLAYERS + 1][512] // his menu
new g_idAsk, g_idLobby, bool:g_wrist[MAX_PLAYERS + 1]
new g_rests[MAX_PLAYERS + 1]
new bool:g_up[MAX_PLAYERS + 1] // he opened the menu in the middle of his duel
new bool:g_board[MAX_PLAYERS + 1] // the scoreboard is up for him to pick from
new g_tag[MAX_PLAYERS + 1], g_award[MAX_PLAYERS + 1] // the word beside his name, and TS's own for him
new bool:g_told[MAX_PLAYERS + 1] // of /duel <name>
new Float:g_nextBot, bool:g_botsOurs
new g_hud
new bool:g_ring, Float:g_ringLow[2], Float:g_ringHigh[2] // the square a duel is fought in

public plugin_precache()
{
	register_plugin(PLUGIN, VERSION, AUTHOR)
	g_cOn = register_cvar("duel_enabled", "1")		// 1: Duel on the maps called ts_duel_<name>, 2: on every map, 0: never
	new map[32]
	get_mapname(map, charsmax(map))
	h9vgui_precache()
	g_on = get_pcvar_num(g_cOn) == 2 || (get_pcvar_num(g_cOn) == 1 && equali(map, "ts_duel_", 8))
	arrayset(g_wasIn, -1, sizeof g_wasIn)
	if (g_on && file_exists(LIGHT, true) && file_exists("sound/h9/beam/go.wav", true))
	{
		precache_model(LIGHT)
		precache_sound(LIGHT_HEARD)
		g_light = true
	}
}

public plugin_init()
{
	g_cBots = register_cvar("duel_bots", "1")	// how many bots are kept on a Duel map while somebody plays
	g_cCountdown = register_cvar("duel_countdown", "10")	// seconds from the yes to the fight
	g_cAuto = register_cvar("duel_auto", "0")	// how many duels the bots keep going among themselves (each needs two of duel_bots)
	g_cBrawl = register_cvar("duel_brawlers", "0")	// how many more bots refuse duels and fight each other, and the players, in the group room
	g_cSpar = register_cvar("duel_sparring", "0")	// how many more bots duel players only, never each other: always one free
	g_cLimit = register_cvar("duel_limit", "180")	// seconds after which a duel is a draw, 0 never
	g_cBotScores = register_cvar("duel_bot_scores", "0")	// 1: a duel with a bot in it goes on the scoreboard too, 0: only one between two players
	g_cBounds = register_cvar("duel_bounds", "0")	// 1: who leaves the duel's square brings both back to their marks, 0: duellists may go anywhere
	register_cvar("duel_powerups", "0")	// 1: the players have The Specialists' powerups and slow motion on a Duel map; bots never
	if (!g_on)
		return
	h9vgui_init("duel")
	register_clcmd("tkw", "cmd_nothing") // nothing is bought here
	register_clcmd("tki", "cmd_nothing")
	register_clcmd("tka", "cmd_nothing")
	register_message(get_user_msgid("ScoreInfo"), "msg_ScoreInfo")
	register_message(get_user_msgid("TSPAward"), "msg_Award")
	register_clcmd("duel_pick", "cmd_pick") // the answer of his scoreboard
	register_clcmd("h9_duel_pick", "cmd_no_board") // a game that does not know it hands it back
	g_idAsk = register_menuid(ASK_MENU)
	g_idLobby = register_menuid(LOBBY_MENU)
	register_menucmd(g_idAsk, 1023, "key_ask")
	register_menucmd(g_idLobby, 1023, "key_lobby")
	register_clcmd("arp_menu", "cmd_menu") // the menu key, M
	register_clcmd("say", "cmd_say")
	register_clcmd("say /duel", "cmd_lobby")
	register_clcmd("say .duel", "cmd_lobby")
	register_forward(FM_CmdStart, "fw_CmdStart")
	register_forward(FM_PlayerPreThink, "fw_PreThink")
	register_forward(FM_GetGameDescription, "fw_Description")
	RegisterHam(Ham_TakeDamage, "player", "ham_TakeDamage")
	RegisterHam(Ham_TakeHealth, "player", "ham_TakeHealth")
	RegisterHam(Ham_Killed, "player", "ham_KilledPre")
	RegisterHam(Ham_Killed, "player", "ham_Killed", 1)
	RegisterHam(Ham_Spawn, "player", "ham_Spawn", 1)
	g_hud = CreateHudSyncObj()
	set_task(1.0, "tick", TASK_TICK, _, _, "b")
	server_cmd("h9_anim on 1") // a map starts with the contextual animations off
	set_task(0.1, "ring", TASK_TICK + 1, _, _, "b")
	if (g_light)
		set_task(0.1, "arrivals", TASK_TICK + 2, _, _, "b")
	new low = engfunc(EngFunc_FindEntityByString, -1, "targetname", "h9_ring_a"), high = engfunc(EngFunc_FindEntityByString, -1, "targetname", "h9_ring_b")
	if (low > 0 && high > 0)
	{
		new Float:a[3], Float:b[3]
		pev(low, pev_origin, a)
		pev(high, pev_origin, b)
		for (new k = 0; k < 2; k++)
		{
			g_ringLow[k] = floatmin(a[k], b[k]) - OUT_BY
			g_ringHigh[k] = floatmax(a[k], b[k]) + OUT_BY
		}
		g_ring = true
	}
}

public plugin_end()
{
	if (g_botsOurs) // as ts_matchmode leaves them on a map it does not play
	{
		server_cmd("rcbot config min_bots 0")
		server_cmd("rcbot config max_bots 0")
	}
}

public cmd_nothing()
	return PLUGIN_HANDLED

public fw_Description()
{
	forward_return(FMV_STRING, "Duel")
	return FMRES_SUPERCEDE
}

public client_putinserver(id)
{
	if (!g_on) // whatever a Duel map before this one left him with: here his blade is his own
	{
		engfunc(EngFunc_SetPhysicsKeyValue, id, "h9rest", "")
		engfunc(EngFunc_SetPhysicsKeyValue, id, "h9foe", "")
		return
	}
	g_type[id] = DUELIST
	g_told[id] = g_asks[id] = false
	g_calm[id] = get_gametime() + 5.0
	g_rests[id] = 0
	g_wins[id] = g_losses[id] = 0
	g_room[id] = false // a bot for duels is by itself between them; one for the group room goes there in brawlers()
	g_hidden[id] = false
	g_page[id] = 0
	g_drawn[id][0] = 0
	g_wrist[id] = false
	g_watch[id] = g_angry[id] = g_view[id] = 0
	g_foeTold[id] = -1
	g_set[id] = { -1, -1, -1, -1 }
	g_hint[id] = 0.0
	g_board[id] = false
	remove_task(TASK_KEY + id)
	if (!is_user_bot(id))
		set_task(6.0, "tell_key", TASK_KEY + id)
	g_tag[id] = g_award[id] = 0
	clear(id)
	rest(id, 1) // his own game knows the Duel mode by it, from the first moment on
}

public client_disconnected(id)
{
	if (!g_on)
		return
	if (g_state[id] == COUNTING || g_state[id] == FIGHTING)
		finish(g_foe[id], id, "left")
	if (g_foe[id])
		clear(g_foe[id])
	clear(id)
	g_wantBy[id] = g_watch[id] = 0
	for (new i = 1; i <= MaxClients; i++)
	{
		if (g_wantBy[i] == id)
			unask(i)
		if (g_angry[i] == id)
			g_angry[i] = 0
	}
	light_off(id)
	g_wasIn[id] = -1
	g_comes[id] = g_came[id] = 0.0
	g_bit[id] = -1
}

clear(id)
{
	new bool:over = g_state[id] == OVER
	g_state[id] = FREE
	g_foe[id] = 0
	g_up[id] = false
	sweep(g_bit[id])
	g_bit[id] = g_room[id] ? ROOM : ALONE
	for (new i = 1; i <= MaxClients; i++) // what they looked on at is over
		if (g_watch[i] == id)
			unwatch(i)
	if (over && is_user_connected(id) && is_user_alive(id))
		blade(id)
}

// "Knife", or "Specialist knife"
kind_name(kind, name[], len)
{
	static const NAMES[KINDS][] = { "Katana", "Hand to hand", "Knife" }
	static const SPECIALS[KINDS][] = { "Specialist katana", "Specialist bare hands", "Specialist knife" }
	copy(name, len, kind & SPECIAL ? SPECIALS[kind & ~SPECIAL] : NAMES[kind])
}

// A line for him in the middle of the screen, in the new look (h9_vgui.inc) or as TS prints it there
tell(id, const fmt[], any:...)
{
	new text[128]
	vformat(text, charsmax(text), fmt, 3)
	h9vgui_center(id, SAY_PANEL, 255, 210, 120, 2.5, "%s", text)
}

// An instance for a duel, -1 when all are in use. In turn, so that what is left of a duel is gone before its bit comes round again
free_bit()
{
	for (new n = 0; n < DUELS; n++)
	{
		g_lastBit = g_lastBit % DUELS + 1
		new i = 1
		while (i <= MaxClients && !(is_user_connected(i) && g_bit[i] == g_lastBit))
			i++
		if (i > MaxClients)
			return g_lastBit
	}
	return -1
}

// What lies on the floor of a duel's instance goes with the duel. The instances are used again, and a knife duel was fought among the katanas of
// all who had lost theirs there: he picked one up at every step
sweep(bit)
{
	if (bit < 0 || bit == ROOM || bit == ALONE)
		return
	new e = -1
	while ((e = engfunc(EngFunc_FindEntityByString, e, "classname", "WorldGun")) > 0)
		if (pev(e, pev_groupinfo) == 1 << bit)
			set_pev(e, pev_flags, pev(e, pev_flags) | FL_KILLME)
}

// In the group room, where there is no end to clear up after, what somebody lost is gone a while later
#define LIES_FOR 15.0
sweep_room()
{
	static Float:since[4096]
	new e = -1, Float:now = get_gametime()
	while ((e = engfunc(EngFunc_FindEntityByString, e, "classname", "WorldGun")) > 0)
	{
		if (e >= sizeof since || pev(e, pev_groupinfo) != 1 << ROOM)
			continue
		if (since[e] <= 0.0 || now - since[e] > LIES_FOR + 3.0 || now < since[e]) // another one with that number
			since[e] = now
		else if (now - since[e] > LIES_FOR)
		{
			since[e] = 0.0
			set_pev(e, pev_flags, pev(e, pev_flags) | FL_KILLME)
		}
	}
}

// ---- once a second: the countdowns, the bots, the katanas ---------------------------------------------------------------------------

public tick()
{
	bots()
	brawl()
	sweep_room()
	new players[MAX_PLAYERS], num
	get_players(players, num, "a")
	for (new i = 0; i < num; i++)
		arm(players[i])
	for (new a = 1; a <= MaxClients; a++)
		if (g_state[a] != FREE && a < g_foe[a]) // each duel once
			step(a, g_foe[a])
	if (get_pcvar_num(g_cAuto))
		two_bots()
	if (!get_cvar_num("duel_powerups")) // TS puts one somewhere on a deathmatch map now and then
	{
		new e = -1
		while ((e = engfunc(EngFunc_FindEntityByString, e, "classname", "ts_powerup")) > 0)
			set_pev(e, pev_flags, pev(e, pev_flags) | FL_KILLME)
	}
	for (new i = 1; i <= MaxClients; i++)
	{
		if (!is_user_connected(i))
			continue
		if (!is_user_alive(i) && !g_watch[i]) // there is nothing to buy and nothing to wait for: straight in, and back in after a lost duel
			engclient_cmd(i, "respawn")
		dress(i)
		tag(i)
		if (!is_user_bot(i))
			lobby(i)
	}
}

// Who leaves the square (the info_targets h9_ring_a and h9_ring_b, two of its corners) brings both back to their marks
public ring()
{
	if (!g_ring || !get_pcvar_num(g_cBounds))
		return
	for (new a = 1; a <= MaxClients; a++)
	{
		new b = g_foe[a]
		if ((g_state[a] != FIGHTING && g_state[a] != COUNTING) || a > b || !is_user_alive(a) || !is_user_alive(b))
			continue
		if (!outside(a) && !outside(b))
			continue
		to_marks(a, b)
		stay(a)
		stay(b)
	}
}

// Who comes into the group room, by a respawn, out of his own instance or out of a duel, and who is put into a duel, arrives in the light of
// the Adventure gate. It is of that instance: nobody of another one sees or hears it, and who is by himself has none
public arrivals()
{
	new Float:now = get_gametime(), sounds
	for (new id = 1; id <= MaxClients; id++)
	{
		new in = is_user_connected(id) && is_user_alive(id) && !pev(id, pev_iuser1) ? g_bit[id] : -1
		if (in != g_wasIn[id])
		{
			g_wasIn[id] = in
			g_comes[id] = in >= 0 && in != ALONE ? now + COMES_AFTER : 0.0
			light_off(id)
		}
		if (g_comes[id] > 0.0 && now >= g_comes[id])
		{
			g_comes[id] = 0.0
			if (in == ROOM && g_came[id] > 0.0 && now - g_came[id] < COMES_AGAIN)
				continue
			light_on(id, in, now, (sounds & (1 << in)) == 0) // two who are put on their marks together are heard once
			sounds |= 1 << in
		}
		if (g_glow[id])
			light_run(id, now)
	}
}

light_on(id, in, Float:now, bool:heard)
{
	light_off(id)
	g_came[id] = now
	new Float:at[3]
	pev(id, pev_origin, at)
	for (new i = 1; i <= MaxClients; i++)
	{
		if (!is_user_connected(i) || is_user_bot(i) || pev(i, pev_groupinfo) != 1 << in)
			continue
		message_begin(MSG_ONE_UNRELIABLE, SVC_TEMPENTITY, _, i)
		write_byte(TE_DLIGHT)
		engfunc(EngFunc_WriteCoord, at[0])
		engfunc(EngFunc_WriteCoord, at[1])
		engfunc(EngFunc_WriteCoord, at[2])
		write_byte(30)
		write_byte(150)
		write_byte(80)
		write_byte(255)
		write_byte(10)
		write_byte(30)
		message_end()
		if (heard) // SVC_NOP: the engine writes the sound itself behind it, as the game library has it do (reTS dlls/h9_instance.cpp)
			engfunc(EngFunc_BuildSoundMsg, id, CHAN_STATIC, LIGHT_HEARD, 0.9, ATTN_NORM, 0, PITCH_NORM, MSG_ONE, 1, at, i)
	}
	new e = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"))
	if (!pev_valid(e))
		return
	engfunc(EngFunc_SetModel, e, LIGHT)
	engfunc(EngFunc_SetSize, e, Float:{-1.0, -1.0, -1.0}, Float:{1.0, 1.0, 1.0})
	set_pev(e, pev_classname, "h9_duel_light")
	set_pev(e, pev_movetype, MOVETYPE_NOCLIP)
	set_pev(e, pev_solid, SOLID_NOT)
	set_pev(e, pev_rendermode, kRenderTransAdd)
	set_pev(e, pev_rendercolor, Float:{255.0, 255.0, 255.0})
	set_pev(e, pev_groupinfo, 1 << in)
	g_glow[id] = e
}

// On him wherever he goes, fainter and fainter
light_run(id, Float:now)
{
	new Float:part = (now - g_came[id]) / COMES_FOR, e = g_glow[id], Float:at[3]
	if (part >= 1.0 || !pev_valid(e))
	{
		light_off(id)
		return
	}
	pev(id, pev_origin, at)
	set_pev(e, pev_renderamt, 255.0 * (1.0 - part) * (1.0 - part))
	set_pev(e, pev_scale, 0.48 - 0.1 * part)
	set_pev(e, pev_frame, float(floatround(now * 10.0, floatround_floor) % LIGHT_FRAMES))
	engfunc(EngFunc_SetOrigin, e, at)
}

light_off(id)
{
	new e = g_glow[id]
	g_glow[id] = 0
	if (!e || !pev_valid(e))
		return
	new class[16]
	pev(e, pev_classname, class, charsmax(class))
	if (equal(class, "h9_duel_light"))
		engfunc(EngFunc_RemoveEntity, e)
}

bool:outside(id)
{
	new Float:at[3]
	pev(id, pev_origin, at)
	return at[0] < g_ringLow[0] || at[0] > g_ringHigh[0] || at[1] < g_ringLow[1] || at[1] > g_ringHigh[1]
}

public tell_key(id)
{
	id -= TASK_KEY
	if (!is_user_connected(id))
		return
	if (!h9vgui_supported(id))
	{
		client_print(id, print_chat, "[Duel] Press M to open the duel menu")
		return
	}
	h9vgui_close(id, KEY_PANEL)
	h9vgui_panel(id, KEY_PANEL, 0, H9V_T, 0, 56, 300, 44, "#panel", 8)
	h9vgui_label(id, KEY_PANEL, 1, H9V_T, 0, 9, 284, 26, "Press M to open the duel menu", H9V_FONT_TITLE, H9V_CENTRE)
	h9vgui_commit(id, KEY_PANEL)
}

stay(id)
{
	if (is_user_bot(id))
		return
	client_cmd(id, "spk buttons/blip2")
	if (!h9vgui_supported(id))
	{
		client_print(id, print_center, "Stay in the battle")
		return
	}
	h9vgui_close(id, STAY_PANEL)
	h9vgui_panel(id, STAY_PANEL, 0, H9V_T, 0, 56, 240, 44, "#panel", 3)
	h9vgui_label(id, STAY_PANEL, 1, H9V_T, 0, 9, 224, 26, "Stay in the battle", H9V_FONT_TITLE, H9V_CENTRE)
	h9vgui_commit(id, STAY_PANEL)
}

step(a, b)
{
	if (g_state[a] == OVER)
	{
		if (--g_left[a] <= 0)
			clear(a), clear(b)
		return
	}
	if (g_state[a] == FIGHTING)
	{
		if (get_pcvar_num(g_cLimit) > 0 && get_gametime() >= g_ends[a])
			finish(0, a, "time")
		return
	}
	if (!is_user_alive(a) || !is_user_alive(b))
	{
		finish(0, a, "")
		return
	}
	if (g_left[a] > 0)
	{
		new an[32], bn[32]
		get_user_name(a, an, charsmax(an))
		get_user_name(b, bn, charsmax(bn))
		count(a, an, bn)
		count(b, an, bn)
		for (new i = 1; i <= MaxClients; i++)
			if (g_watch[i] == a || g_watch[i] == b)
				g_left[i] = g_left[a], g_kind[i] = g_kind[a], count(i, an, bn)
		if (g_left[a] <= HURRY)
			sound_to(a, b, "spk buttons/blip1")
		g_left[b] = --g_left[a]
		return
	}
	g_state[a] = g_state[b] = FIGHTING
	g_ends[a] = g_ends[b] = get_gametime() + get_pcvar_float(g_cLimit)
	ready(a)
	ready(b)
	rest(a, false)
	rest(b, false)
	big(a, "FIGHT", "", 2, 255, 70, 40)
	big(b, "FIGHT", "", 2, 255, 70, 40)
	for (new i = 1; i <= MaxClients; i++)
		if (g_watch[i] == a || g_watch[i] == b) // or their countdown stays at 1
			big(i, "FIGHT", "", 2, 255, 70, 40)
	sound_to(a, b, "spk buttons/bell1")
}

// "Sam vs Ann", what they fight with, and the seconds: a window of the new look, or TS's own text
count(id, const an[], const bn[])
{
	if (is_user_bot(id))
		return
	new who[80], what[24], left[8]
	formatex(who, charsmax(who), "%s  vs  %s", an, bn)
	kind_name(g_kind[id], what, charsmax(what))
	num_to_str(g_left[id], left, charsmax(left))
	if (!h9vgui_supported(id))
	{
		set_hudmessage(255, 210, 120, -1.0, 0.28, 0, 0.0, 1.1, 0.0, 0.1)
		ShowSyncHudMsg(id, g_hud, "%s^n%s^n^n%s", who, what, left)
		return
	}
	new all = max(1, get_pcvar_num(g_cCountdown)) // its time runs from when it was first shown
	h9vgui_panel(id, COUNT_PANEL, H9V_KEEP, H9V_T, 0, 56, 280, 122, "#panel", all + 2)
	h9vgui_label(id, COUNT_PANEL, 1, H9V_T, 0, 8, 264, 24, who, H9V_FONT_TITLE, H9V_CENTRE)
	h9vgui_label(id, COUNT_PANEL, 2, H9V_T, 0, 33, 264, 16, what, H9V_FONT_DETAIL, H9V_CENTRE)
	h9vgui_label(id, COUNT_PANEL, 3, H9V_T, 0, 52, 264, 40, left, H9V_FONT_FLASH, H9V_CENTRE)
	h9vgui_progress(id, COUNT_PANEL, 4, H9V_B, 0, -14, 240, 7)
	h9vgui_commit(id, COUNT_PANEL)
	h9vgui_set_value(id, COUNT_PANEL, 4, g_left[id] * 1000 / all)
}

// FIGHT, and how it ended
big(id, const text[], const under[], seconds, r, g, b)
{
	if (is_user_bot(id) || !is_user_connected(id))
		return
	if (!h9vgui_supported(id))
	{
		set_hudmessage(r, g, b, -1.0, 0.28, 0, 0.0, float(seconds), 0.0, 0.4)
		ShowSyncHudMsg(id, g_hud, "%s^n%s", text, under)
		return
	}
	h9vgui_close(id, COUNT_PANEL)
	h9vgui_panel(id, COUNT_PANEL, H9V_KEEP, H9V_T, 0, 56, 260, under[0] ? 64 : 48, "#panel", seconds)
	h9vgui_label(id, COUNT_PANEL, 1, H9V_T, 0, 8, 244, 30, text, H9V_FONT_FLASH, H9V_CENTRE)
	if (under[0])
		h9vgui_label(id, COUNT_PANEL, 2, H9V_T, 0, 40, 244, 14, under, H9V_FONT_DETAIL, H9V_CENTRE)
	h9vgui_commit(id, COUNT_PANEL)
}

sound_to(a, b, const what[])
{
	if (!is_user_bot(a))
		client_cmd(a, "%s", what)
	if (!is_user_bot(b))
		client_cmd(b, "%s", what)
}

// ---- the lobby's menu ----------------------------------------------------------------------------------------------------------------------

// His scoreboard as a list to pick from: a click on a name answers with duel_pick <slot>
board(id, bool:up)
{
	if (g_board[id] == up)
		return
	g_board[id] = up
	client_cmd(id, "h9_duel_pick %d", up ? 1 : 0)
}

public cmd_pick(id)
{
	new arg[8]
	read_argv(1, arg, charsmax(arg))
	if (equal(arg, "list"))
		return cmd_no_board(id)
	if (!g_board[id])
		return PLUGIN_HANDLED
	g_board[id] = false // it is down by now
	new who = str_to_num(arg)
	if (who >= 1 && who <= MaxClients && who != id && is_user_connected(who) && g_state[id] == FREE && !g_watch[id])
		pick(id, who)
	g_drawn[id][0] = 0
	lobby(id)
	return PLUGIN_HANDLED
}

// An older game, or the old scoreboard (h9_customvgui 0 or 2): the names are in the menu itself, a page at a time
public cmd_no_board(id)
{
	if (!g_board[id])
		return PLUGIN_HANDLED
	g_board[id] = false
	g_view[id] = PEOPLE
	g_page[id] = 0
	g_drawn[id][0] = 0
	lobby(id)
	return PLUGIN_HANDLED
}

refuses(id, who)
{
	new name[32]
	get_user_name(who, name, charsmax(name))
	tell(id, "%s takes duels in the group room only: walk up and press E", name[tag_of(name)])
}

// Somebody chosen: his duel is watched, or he is asked for one
pick(id, who, bool:face = false)
{
	g_face[id] = face
	if (going(who))
		watch(id, who)
	else if (g_type[who] == BRAWLER && !face)
		refuses(id, who)
	else if (g_state[who] != FREE || g_watch[who])
	{
		new name[32]
		get_user_name(who, name, charsmax(name))
		tell(id, "%s cannot answer now", name)
	}
	else
	{
		g_view[id] = PICK
		g_pick[id] = get_user_userid(who)
	}
}

public cmd_menu(id)
{
	if (g_board[id])
	{
		board(id, false)
		return PLUGIN_HANDLED
	}
	if (g_drawn[id][0]) // it is open
		return key_lobby(id, 9)
	return cmd_lobby(id)
}

public cmd_lobby(id)
{
	if (g_state[id] == FREE)
		g_hidden[id] = false
	else
		g_up[id] = true
	g_drawn[id][0] = 0
	g_view[id] = LIST
	lobby(id)
	return PLUGIN_HANDLED
}

// Open whenever he fights no duel and has not hidden it. Sent again when something in it changed or another menu has gone
lobby(id)
{
	new menu, keys, open
	open = get_user_menu(id, menu, keys) && menu != 0
	if (g_wantBy[id] && !wants(g_wantBy[id], id)) // the time to answer is over
		unask(id)
	if (g_wantBy[id] || (g_state[id] == FREE ? g_hidden[id] : !g_up[id]))
	{
		board(id, false)
		if (open && menu == g_idLobby)
			shut(id, LOBBY_PANEL)
		g_drawn[id][0] = 0
		wrist(id, false)
		return
	}
	if (open && menu != g_idLobby) // a vote, an admin's menu
		return
	new text[512]
	if (g_watch[id])
		watching(id, text, charsmax(text), keys)
	else if (g_view[id] == PICK || g_view[id] == PICK_SPECIAL)
		picking(id, text, charsmax(text), keys)
	else if (g_view[id] == SETTINGS)
		settings(id, text, charsmax(text), keys)
	else if (g_view[id] == PEOPLE)
		people(id, text, charsmax(text), keys)
	else
		front(id, text, charsmax(text), keys)
	if (open && equal(text, g_drawn[id]))
		return
	copy(g_drawn[id], charsmax(g_drawn[]), text)
	h9vgui_menu_send(id, keys, text, -1, LOBBY_MENU)
	wrist(id, !g_watch[id])
}

// A row for both looks of the menu
row(text[], size, key, flags, const label[], const detail[])
{
	new line[96]
	if (key)
		formatex(line, charsmax(line), "%s%s%d. %s  \d%s^n", flags & H9V_GAP ? "^n" : "", flags & H9V_OFF ? "\d" : "\w", key % 10, label, detail)
	else
		formatex(line, charsmax(line), "\d%s  %s^n", label, detail)
	add(text, size, line)
	h9vgui_menu_row(key, flags, label, detail)
}

// What there is to do
front(id, text[], size, &keys)
{
	new free = 0, duels = 0, inside = 0, here[32]
	for (new i = 1; i <= MaxClients; i++)
	{
		if (!is_user_connected(i) || i == id)
			continue
		if (going(i))
			duels += i < g_foe[i] ? 1 : 0
		else if (g_state[i] == FREE && !g_watch[i] && g_type[i] != BRAWLER)
			free++
		if (g_bit[i] == ROOM)
			inside++
	}
	h9vgui_menu_begin(LOBBY_PANEL, "Duel")
	copy(text, size, "\yDuel^n^n")
	new bool:fights = g_state[id] != FREE, off = fights ? H9V_OFF : 0 // in his duel only how he aims is left to choose
	keys = 1 << 3 | 1 << 9
	if (!fights)
		keys |= 1 << 0 | 1 << 2
	formatex(here, charsmax(here), "%d free", free)
	row(text, size, 1, off, "Begin a duel", here)
	formatex(here, charsmax(here), "%d going on", duels)
	if (duels && !fights)
		keys |= 1 << 1
	row(text, size, 2, duels && !fights ? 0 : H9V_OFF, "Watch a duel", here)
	formatex(here, charsmax(here), "%d here", inside)
	row(text, size, 3, off, g_room[id] ? "Leave the group room" : "Group room", here)
	row(text, size, 4, 0, "Attack and block", "how you aim them")
	row(text, size, 10, H9V_GAP, "Hide", "M shows it")
}

// Everybody else on the server
people(id, text[], size, &keys)
{
	new players[MAX_PLAYERS], num, others = 0
	get_players(players, num, "h")
	for (new i = 0; i < num; i++)
	{
		if (players[i] != id)
			players[others++] = players[i]
	}
	sort_people(players, others)
	new pages = max(1, (others + ON_A_PAGE - 1) / ON_A_PAGE)
	g_page[id] = g_page[id] % pages
	h9vgui_menu_begin(LOBBY_PANEL, "Begin a duel")
	copy(text, size, "\yBegin a duel^n^n")
	keys = 1 << 9
	for (new k = 0; k < ON_A_PAGE; k++)
	{
		new n = g_page[id] * ON_A_PAGE + k
		g_row[id][k] = 0
		if (n >= others)
			continue
		new who = players[n], name[32], says[32]
		get_user_name(who, name, charsmax(name))
		if (going(who))
			formatex(says, charsmax(says), "%d-%d  fights: watch", g_wins[who], g_losses[who])
		else if (g_watch[who])
			formatex(says, charsmax(says), "%d-%d  watches", g_wins[who], g_losses[who])
		else if (g_type[who] == BRAWLER)
			copy(says, charsmax(says), "group room only")
		else if (wants(id, who))
			formatex(says, charsmax(says), "%d-%d  asked", g_wins[who], g_losses[who])
		else
			formatex(says, charsmax(says), "%d-%d", g_wins[who], g_losses[who])
		new bool:can = going(who) || (g_state[who] == FREE && !g_watch[who] && g_type[who] != BRAWLER && !wants(id, who))
		if (can)
		{
			keys |= 1 << k
			g_row[id][k] = get_user_userid(who)
		}
		row(text, size, k + 1, can ? 0 : H9V_OFF, name, says)
	}
	if (!others)
		row(text, size, 0, H9V_DIM, "Nobody else is here", "")
	new here[32]
	if (pages > 1)
	{
		keys |= 1 << 8
		formatex(here, charsmax(here), "%d/%d", g_page[id] + 1, pages)
		row(text, size, 9, H9V_GAP, "More", here)
	}
	row(text, size, 10, pages > 1 ? 0 : H9V_GAP, "Back", "")
}

// What the two shall fight with
picking(id, text[], size, &keys)
{
	new who = find_player("k", g_pick[id]), name[32], title[64]
	if (!who || g_state[who] != FREE)
	{
		g_view[id] = LIST
		front(id, text, size, keys)
		return
	}
	get_user_name(who, name, charsmax(name))
	formatex(title, charsmax(title), g_view[id] == PICK_SPECIAL ? "Specialist: %s" : "Duel %s", name)
	h9vgui_menu_begin(LOBBY_PANEL, title)
	formatex(text, size, "\y%s^n^n", title)
	keys = 1 << 0 | 1 << 1 | 1 << 2 | 1 << 9
	if (g_view[id] == PICK_SPECIAL)
	{
		row(text, size, 0, H9V_DIM, "With the kung fu powerup", "")
		row(text, size, 1, 0, "Katana", "blades")
		row(text, size, 2, 0, "Knife", "combat knives")
		row(text, size, 3, 0, "Bare hands", "fists and feet")
	}
	else
	{
		keys |= 1 << 3
		row(text, size, 1, 0, "Katana", "blades")
		row(text, size, 2, 0, "Hand to hand", "fists and feet")
		row(text, size, 3, 0, "Specialist", "with the kung fu powerup")
		row(text, size, 4, 0, "Knife", "combat knives")
	}
	row(text, size, 10, H9V_GAP, "Back", "")
}

watching(id, text[], size, &keys)
{
	new a[32], b[32], line[72]
	get_user_name(g_watch[id], a, charsmax(a))
	get_user_name(g_foe[g_watch[id]], b, charsmax(b))
	formatex(line, charsmax(line), "%s  vs  %s", a, b)
	h9vgui_menu_begin(LOBBY_PANEL, "Watching")
	copy(text, size, "\yWatching^n^n")
	keys = 1 << 0 | 1 << 1 | 1 << 9
	row(text, size, 0, 0, line, "")
	row(text, size, 1, H9V_GAP, "Stop watching", "")
	row(text, size, 2, 0, "Another duel", "")
	row(text, size, 10, 0, "Hide", "M shows it")
}

// His own game's settings of the katana. They are saved there; h9_katana is its command for them (reTS cl_dll/h9_blade_hud.cpp)
new const SET_CVAR[4][] = { "cl_h9_blade_dir", "cl_h9_blade_block", "cl_h9_blade_marker", "cl_h9_blade_enemymarker" }
new const SET_SAYS[4][4][] = {
	{ "flick the mouse", "movement keys", "", "" },
	{ "as the attack", "flick the mouse", "movement keys", "by itself, costs more" },
	{ "off", "on", "", "" },
	{ "off", "on", "", "" }
}
new const SET_MANY[4] = { 2, 4, 2, 2 }

settings(id, text[], size, &keys)
{
	static const LABELS[4][] = { "Attack direction", "Block direction", "My direction", "Enemy's direction" }
	h9vgui_menu_begin(LOBBY_PANEL, "Attack and block")
	copy(text, size, "\yAttack and block^n^n")
	keys = 1 << 9
	for (new k = 0; k < 4; k++)
	{
		new now = g_set[id][k]
		if (now >= 0)
			keys |= 1 << k
		row(text, size, k + 1, now >= 0 ? 0 : H9V_OFF, LABELS[k], now >= 0 ? SET_SAYS[k][now] : "not in your game")
	}
	row(text, size, 10, H9V_GAP, "Back", "")
}

public got_setting(id, const cvar[], const value[])
{
	for (new k = 0; k < 4; k++)
		if (equal(cvar, SET_CVAR[k]))
			g_set[id][k] = isdigit(value[0]) ? min(str_to_num(value), SET_MANY[k] - 1) : -1
	if (g_view[id] == SETTINGS)
		lobby(id)
}

// A duel that can be watched
bool:going(id) return (g_state[id] == COUNTING || g_state[id] == FIGHTING) && g_foe[id] != 0

watch(id, who)
{
	if (!going(who) || g_state[id] != FREE)
		return
	g_watch[id] = who
	g_bit[id] = g_bit[who]
	server_cmd("h9_duel watch %d %d", id, who)
}

unwatch(id)
{
	g_watch[id] = 0
	if (!is_user_connected(id))
		return
	g_bit[id] = g_room[id] ? ROOM : ALONE
	g_drawn[id][0] = 0
	h9vgui_close(id, COUNT_PANEL) // of the duel he looked on at
	server_cmd("h9_duel back %d", id)
}

// The next duel after the one he looks on at
watch_next(id)
{
	new from = g_watch[id]
	for (new n = 1; n <= MaxClients; n++)
	{
		new who = (from + n - 1) % MaxClients + 1
		if (going(who) && who != from && who != g_foe[from] && who < g_foe[who])
		{
			watch(id, who)
			return
		}
	}
}

// His left wrist is up while the menu is open, in his duel too, in his own view and to who sees him (docs/CONTEXT_ANIMATIONS.txt); a cut or a guard takes it down
wrist(id, bool:up)
{
	if (g_wrist[id] == up)
		return
	g_wrist[id] = up
	server_cmd("h9_anim menu %d %d", id, up ? 1 : 0)
}

// Who can be asked first, people before bots, then the bots, and last who is in a duel; else as they are
sort_people(players[], num)
{
	new sorted[MAX_PLAYERS], n
	for (new rank = 0; rank < 3; rank++)
		for (new i = 0; i < num; i++)
			if ((g_state[players[i]] != FREE ? 2 : (is_user_bot(players[i]) ? 1 : 0)) == rank)
				sorted[n++] = players[i]
	for (new i = 0; i < num; i++)
		players[i] = sorted[i]
}

// "/duel sam": asks whose name has that in it, a whole name first
public cmd_say(id)
{
	new said[64], name[32], who
	read_args(said, charsmax(said))
	remove_quotes(said)
	trim(said)
	if (!equali(said, "/duel ", 6) && !equali(said, ".duel ", 6))
		return PLUGIN_CONTINUE
	for (new i = 1; i <= MaxClients; i++)
	{
		if (i == id || !is_user_connected(i))
			continue
		get_user_name(i, name, charsmax(name))
		if (equali(name, said[6]))
		{
			who = i
			break
		}
		if (containi(name, said[6]) >= 0 && (!who || g_state[who] != FREE))
			who = i
	}
	if (!who)
		client_print(id, print_chat, "[Duel] Nobody here is called %s", said[6])
	else if (g_state[id] == FREE && !g_watch[id])
	{
		cmd_lobby(id)
		g_view[id] = PICK
		g_pick[id] = get_user_userid(who)
		lobby(id)
	}
	return PLUGIN_HANDLED
}

public key_lobby(id, key)
{
	g_drawn[id][0] = 0
	if (key == 9 && g_view[id] != LIST && !g_watch[id])
		g_view[id] = g_view[id] == PICK_SPECIAL ? PICK : LIST
	else if (key == 9)
	{
		if (g_state[id] == FREE)
			g_hidden[id] = true
		else
			g_up[id] = false
	}
	else if (g_state[id] != FREE && g_view[id] != SETTINGS && (g_view[id] != LIST || key != 3))
	{
		lobby(id)
		return PLUGIN_HANDLED
	}
	else if (g_watch[id])
	{
		if (key == 0)
			unwatch(id)
		else
			watch_next(id)
	}
	else if (g_view[id] == PICK && key == 2)
		g_view[id] = PICK_SPECIAL
	else if (g_view[id] == PICK || g_view[id] == PICK_SPECIAL)
	{
		static const KEYS[4] = { KATANAS, HANDS, -1, KNIVES }, SPECIAL_KEYS[4] = { KATANAS, KNIVES, HANDS, -1 }
		new who = find_player("k", g_pick[id]), kind = -1
		if (key >= 0 && key < 4)
			kind = g_view[id] == PICK ? KEYS[key] : SPECIAL_KEYS[key]
		if (kind >= 0 && g_view[id] == PICK_SPECIAL)
			kind |= SPECIAL
		g_view[id] = LIST
		if (g_asks[id])
			g_asks[id] = false, g_hidden[id] = true
		if (who && kind >= 0)
			ask(id, who, kind, g_face[id])
	}
	else if (g_view[id] == SETTINGS)
	{
		if (key < 4 && g_set[id][key] >= 0)
		{
			g_set[id][key] = (g_set[id][key] + 1) % SET_MANY[key]
			client_cmd(id, "h9_katana %s %d", SET_CVAR[key][12], g_set[id][key]) // after "cl_h9_blade_"
		}
	}
	else if (g_view[id] == LIST)
	{
		if (key == 0)
		{
			board(id, true)
			return PLUGIN_HANDLED
		}
		if (key == 1)
			watch_next(id)
		else if (key == 2)
		{
			g_room[id] = !g_room[id]
			g_calm[id] = get_gametime() + 4.0
			g_angry[id] = 0
			clear(id)
			if (g_room[id])
				tell(id, "Fight anybody here: nothing is counted")
		}
		else if (key == 3)
		{
			g_view[id] = SETTINGS
			for (new k = 0; k < 4; k++)
				query_client_cvar(id, SET_CVAR[k], "got_setting")
		}
	}
	else if (key == 8)
	{
		g_page[id]++
		if (!g_told[id])
			client_print(id, print_chat, "[Duel] Quicker with many people: say /duel and a part of the name")
		g_told[id] = true
	}
	else if (key < ON_A_PAGE && g_row[id][key])
	{
		new who = find_player("k", g_row[id][key])
		if (who)
			pick(id, who)
	}
	lobby(id)
	return PLUGIN_HANDLED
}

// Takes a menu or window of ours off his screen
shut(id, const panel[])
{
	if (h9vgui_supported(id))
		h9vgui_close(id, panel)
	new menu, keys
	if (get_user_menu(id, menu, keys) && (menu == g_idAsk || menu == g_idLobby))
		show_menu(id, 0, "^n", 1)
}

bots()
{
	new players[MAX_PLAYERS], humans, num
	get_players(players, humans, "ch")
	get_players(players, num, "dh")
	new Float:now = get_gametime()
	if (now < g_nextBot)
		return
	new duelists = get_pcvar_num(g_cBots), want = humans > 0 || get_pcvar_num(g_cAuto) ? duelists + max(get_pcvar_num(g_cBrawl), 0) + max(get_pcvar_num(g_cSpar), 0) : 0
	kinds(players, num, duelists)
	want = min(want, max(MaxClients - humans - 1, 1)) // a place stays open for the next player
	if (num < want)
	{
		// its own fill would take ours away again (min_bots 0) or bring more. Said with each bot: ts_matchmode sets 0 and 0 some seconds into the map,
		// and with max_bots 0 none could be added
		server_cmd("rcbot config min_bots -1")
		server_cmd("rcbot config max_bots -1")
		g_botsOurs = true
		server_cmd("rcbot addbot")
		g_nextBot = now + 3.0
	}
	else if (num > want && g_state[players[num - 1]] == FREE)
	{
		server_cmd("kick #%d", get_user_userid(players[num - 1]))
		g_nextBot = now + 2.0
	}
}

// Which bot is what: those beyond duel_bots, up to duel_brawlers and duel_sparring; on a small server two of four or more and one of three or more all the same
kinds(const players[], num, duelists)
{
	new want[3], have[3]
	want[BRAWLER] = clamp(max(num - duelists, num >= 4 ? 2 : 0), 0, max(get_pcvar_num(g_cBrawl), 0))
	want[SPARRER] = clamp(max(num - duelists - want[BRAWLER], num >= 3 ? 1 : 0), 0, max(get_pcvar_num(g_cSpar), 0))
	want[DUELIST] = num - want[BRAWLER] - want[SPARRER]
	for (new i = 0; i < num; i++)
		have[g_type[players[i]]]++
	for (new i = num - 1; i >= 0; i--)
	{
		new id = players[i], was = g_type[id], now = was
		if (g_state[id] != FREE || have[was] <= want[was])
			continue
		for (new t = 0; t < 3; t++)
			if (have[t] < want[t])
				now = t
		if (now == was)
			continue
		have[was]--
		have[now]++
		g_type[id] = now
		g_angry[id] = 0
		g_room[id] = now == BRAWLER
		clear(id)
		new name[32], bare[32]
		get_user_name(id, name, charsmax(name))
		copy(bare, charsmax(bare), name[tag_of(name)])
		formatex(name, charsmax(name), "%s%s", TAGS[now], bare)
		set_user_info(id, "name", name)
	}
}

// How long the tag before a bot's name is
tag_of(const name[])
{
	for (new t = 1; t < 3; t++)
		if (equal(name, TAGS[t], strlen(TAGS[t])))
			return strlen(TAGS[t])
	return 0
}

// One of them with nothing to do goes for somebody of the group room he sees: another of them or a player, whom nobody else is at
brawl()
{
	new Float:now = get_gametime()
	for (new id = 1; id <= MaxClients; id++)
	{
		if (g_type[id] != BRAWLER || !is_user_alive(id) || !in_room(id) || g_angry[id] || now < g_calm[id])
			continue
		new best = 0, Float:least = PICKS_AT, Float:at[3], Float:his[3]
		pev(id, pev_origin, at)
		for (new i = 1; i <= MaxClients; i++)
		{
			if (i == id || !is_user_connected(i) || !is_user_alive(i) || !in_room(i) || now < g_calm[i] || g_angry[i] || (is_user_bot(i) && g_type[i] != BRAWLER))
				continue
			pev(i, pev_origin, his)
			new Float:far = get_distance_f(at, his) * random_float(0.7, 1.3)
			if (far < least && ExecuteHam(Ham_FVisible, id, i))
				least = far, best = i
		}
		if (best)
		{
			g_angry[id] = best, g_angry[best] = id
			g_angryTill[id] = g_angryTill[best] = now + 15.0
		}
	}
}

// Whom a player of the group room stands before
before(id)
{
	new Float:at[3], Float:look[3], Float:way[3], Float:his[3], best = 0, Float:least = 0.5
	pev(id, pev_origin, at)
	pev(id, pev_v_angle, look)
	look[0] = 0.0
	angle_vector(look, ANGLEVECTOR_FORWARD, way)
	for (new i = 1; i <= MaxClients; i++)
	{
		if (i == id || !is_user_connected(i) || !is_user_alive(i) || !in_room(i))
			continue
		pev(i, pev_origin, his)
		new Float:far = get_distance_f(at, his), Float:x = his[0] - at[0], Float:y = his[1] - at[1], Float:flat = floatsqroot(x * x + y * y)
		if (far > USE_AT || flat < 1.0)
			continue
		new Float:ahead = (x * way[0] + y * way[1]) / flat
		if (ahead > least)
			least = ahead, best = i
	}
	return best
}

// A bot looks like one of The Specialists 3.0's own characters, and so does a player whose model is a machine or nothing at all
dress(id)
{
	static const NOT_HERE[][] = { "sentry", "ed209_ts", "MCPDgunship", "Invisible" }
	static const OWN[][] = { "agent", "castor", "gordon", "hitman", "laurence", "merc", "seal" }
	new model[32]
	get_user_info(id, "model", model, charsmax(model))
	if (!is_user_bot(id))
	{
		new bool:swordsman = !equali(model, "mech_", 5)
		for (new i = 0; i < sizeof NOT_HERE; i++)
			if (equali(model, NOT_HERE[i]))
				swordsman = false
		if (swordsman)
			return
	}
	for (new i = 0; i < sizeof OWN; i++)
		if (equali(model, OWN[i]))
			return
	set_user_info(id, "model", OWN[random(sizeof OWN)])
	if (!is_user_bot(id))
		client_print(id, print_chat, "[Duel] No mechs here: the others see you as a swordsman of The Specialists")
}

public client_infochanged(id)
{
	if (g_on && is_user_connected(id))
		dress(id)
}

// The blade he may have now, 0 for none: a duel's own, a katana out of one
blade_of(id)
{
	if (g_state[id] != COUNTING && g_state[id] != FIGHTING)
		return KATANA
	new with = g_kind[id] & ~SPECIAL
	return with == HANDS ? 0 : (with == KNIVES ? KNIFE : KATANA)
}

// That blade and fists: whatever else he has got hold of is taken away, once a second
arm(id)
{
	new info[TSWS_SIZE], own = blade_of(id)
	for (new w = 1; w <= 52; w++)
		if (w != KUNGFU && w != own && ts_weaponstate(id, w, info))
			ts_takeweapon(id, w, info)
	if (is_user_bot(id) && g_state[id] == FREE && (g_type[id] != BRAWLER || ts_weaponstate(id, own, info))) // for its next duel; one of the group room has lost his until he falls
		blade(id)
}

// Into his hands
blade(id)
{
	new info[TSWS_SIZE], clip, ammo, own = blade_of(id), name[12]
	if (!own)
		return
	if (!ts_weaponstate(id, own, info))
		ts_giveweapon(id, own, 1, 0)
	formatex(name, charsmax(name), "weapon_%d", own)
	if (get_user_weapon(id, clip, ammo) != own)
		engclient_cmd(id, name)
}

// His katana rests: the game library and his own game's prediction both read it
// 0 he fights, 1 his weapon rests, 2 he is alone and may swing at the air
rest(id, how)
{
	if (g_rests[id] == how)
		return
	g_rests[id] = how
	new text[4]
	num_to_str(how, text, charsmax(text))
	engfunc(EngFunc_SetPhysicsKeyValue, id, "h9rest", text)
}

// The one he fights, 0 for nobody (a bot's feet and hands are the game library's, h9_blade.cpp)
foe_of(id, who)
{
	if (g_foeTold[id] == who)
		return
	g_foeTold[id] = who
	new text[8]
	num_to_str(who, text, charsmax(text))
	engfunc(EngFunc_SetPhysicsKeyValue, id, "h9foe", text)
}

// In the group room, on his feet
bool:in_room(id) return id >= 1 && id <= MaxClients && g_state[id] == FREE && g_bit[id] == ROOM && !g_watch[id]

// ---- asking ---------------------------------------------------------------------------------------------------------------------------

bool:wants(who, whom) return g_wantBy[whom] == who && get_gametime() < g_wantUntil[whom]

public fw_CmdStart(id, handle)
{
	if (!is_user_alive(id))
		return FMRES_IGNORED
	new foe = g_state[id] == FIGHTING ? g_foe[id] : 0
	if (in_room(id) && g_angry[id])
	{
		if (get_gametime() < g_angryTill[id] && in_room(g_angry[id]) && is_user_alive(g_angry[id]))
			foe = g_angry[id]
		else
		{
			g_angry[id] = 0
			g_calm[id] = get_gametime() + random_float(2.0, 6.0)
		}
	}
	foe_of(id, foe) // a bot fights him; a player's game shows him that one's cuts and guards, nobody else's
	if (is_user_bot(id))
	{
		rest(id, foe == 0 ? 1 : 0)
		if (!foe) // RCBot's own mind is on whoever it sees: the library walks it about instead
		{
			set_uc(handle, UC_Buttons, 0)
			set_uc(handle, UC_ForwardMove, 0.0)
			set_uc(handle, UC_SideMove, 0.0)
			set_uc(handle, UC_UpMove, 0.0)
		}
		return FMRES_IGNORED
	}
	new buttons = get_uc(handle, UC_Buttons)
	if ((buttons & IN_USE) && !(pev(id, pev_oldbuttons) & IN_USE) && in_room(id) && !g_wantBy[id] && !g_board[id])
	{
		new who = before(id)
		if (who)
		{
			pick(id, who, true)
			if (g_view[id] == PICK)
			{
				g_asks[id] = g_asks[id] || g_hidden[id]
				g_hidden[id] = false
				g_drawn[id][0] = 0
				lobby(id)
			}
		}
	}
	new bool:still = g_state[id] != FIGHTING && !in_room(id), bool:alone = g_state[id] == FREE && !g_watch[id]
	rest(id, !still ? 0 : (alone ? 2 : 1))
	if (still)
	{
		if (!alone)
			set_uc(handle, UC_Buttons, buttons & ~(IN_ATTACK | IN_ATTACK2 | IN_RELOAD))
		if (g_state[id] == FREE && (buttons & IN_ATTACK) && get_gametime() > g_hint[id])
		{
			g_hint[id] = get_gametime() + 6.0
			tell(id, g_hidden[id] ? "Press M to begin a duel" : "Begin a duel, or go to the group room")
		}
	}
	return FMRES_IGNORED
}

ask(id, who, kind, bool:face = false)
{
	new name[32], his[32]
	get_user_name(id, name, charsmax(name))
	get_user_name(who, his, charsmax(his))
	if (wants(who, id))
	{
		start(id, who, g_wantKind[id]) // as he was asked
		return
	}
	if (!is_user_alive(id) || !is_user_alive(who) || g_state[who] != FREE || g_wantBy[who])
	{
		tell(id, g_state[who] != FREE ? "%s is in a duel" : "%s cannot answer now", his)
		return
	}
	if (g_type[who] == BRAWLER && !face)
	{
		refuses(id, who)
		return
	}
	if (is_user_bot(who))
	{
		start(id, who, kind)
		return
	}
	g_wantBy[who] = id
	g_wantKind[who] = kind
	g_wantUntil[who] = get_gametime() + ASK_FOR
	lobby(who) // its menu makes room for the question
	if (h9vgui_supported(who))
		ask_panel(who, name)
	else
		ask_text(who)
	tell(id, "You asked %s for a duel", his)
	client_cmd(who, "spk buttons/blip2")
}

unask(id)
{
	g_wantBy[id] = 0
	shut(id, ASK_PANEL)
}

// The question as a window of its own at the top of the screen, on the 1 and 2 keys
ask_panel(who, const name[])
{
	new line[64], what[24]
	kind_name(g_wantKind[who], what, charsmax(what))
	formatex(line, charsmax(line), "Asks you for a duel: %s", what)
	h9vgui_close(who, ASK_PANEL)
	h9vgui_panel(who, ASK_PANEL, 0, H9V_T, 0, 40, 250, 98, "#panel", floatround(ASK_FOR))
	h9vgui_label(who, ASK_PANEL, 1, H9V_T, 0, 8, 234, 16, line, H9V_FONT_DETAIL, H9V_CENTRE)
	h9vgui_label(who, ASK_PANEL, 2, H9V_T, 0, 26, 234, 26, name, H9V_FONT_TITLE, H9V_CENTRE)
	h9vgui_button(who, ASK_PANEL, 3, H9V_BL, 10, -8, 100, 20, "1. Accept", 1)
	h9vgui_button(who, ASK_PANEL, 4, H9V_BR, -10, -8, 100, 20, "2. Decline", 2)
	h9vgui_commit(who, ASK_PANEL)
}

// and as a plain menu, for who has those windows off (cl_h9_vgui 0, h9_customvgui 0) or plays another client
ask_text(who)
{
	new name[32], text[128], what[24]
	get_user_name(g_wantBy[who], name, charsmax(name))
	kind_name(g_wantKind[who], what, charsmax(what))
	formatex(text, charsmax(text), "\y%s asks you for a duel^n\d%s^n^n\w1. Accept^n2. Decline", name, what)
	show_menu(who, 1 << 0 | 1 << 1, text, floatround(ASK_FOR), ASK_MENU)
}

public key_ask(id, key)
{
	answer(id, key == 0)
	return PLUGIN_HANDLED
}

public h9vgui_event(id, const panel[], ctl, const value[])
{
	if (!equal(panel, ASK_PANEL) || !g_wantBy[id])
		return
	if (ctl == 9) // his game draws no such window (h9_customvgui 0)
		ask_text(id)
	else if (ctl == 3 || ctl == 4)
		answer(id, ctl == 3)
}

answer(id, bool:yes)
{
	new by = g_wantBy[id], bool:stands = by && wants(by, id) && is_user_connected(by)
	unask(id)
	if (!stands)
		return
	if (yes && g_state[id] == FREE && g_state[by] == FREE && is_user_alive(id) && is_user_alive(by))
	{
		start(by, id, g_wantKind[id])
		return
	}
	new name[32]
	get_user_name(id, name, charsmax(name))
	if (yes)
		tell(id, "Not now")
	else
		tell(by, "%s declines", name)
	lobby(id)
}

// duel_auto duels between bots are kept going, each in an instance of its own; the bots left over are free for the players
two_bots()
{
	new players[MAX_PLAYERS], num, idle = 0, duels = 0
	get_players(players, num, "dh")
	for (new i = 0; i < num; i++)
	{
		if (g_state[players[i]] != FREE)
		{
			if (is_user_bot(g_foe[players[i]]) && players[i] < g_foe[players[i]])
				duels++
		}
		else if (is_user_alive(players[i]) && g_type[players[i]] == DUELIST)
			players[idle++] = players[i]
	}
	for (new want = min(get_pcvar_num(g_cAuto), DUELS - KEEP_FREE); duels < want && idle >= 2; duels++)
	{
		new pair[2]
		for (new k = 0; k < 2; k++) // not always the same two
		{
			new n = random(idle)
			pair[k] = players[n]
			players[n] = players[--idle]
		}
		start(pair[0], pair[1], KATANAS)
	}
}

start(a, b, kind)
{
	new bit = free_bit()
	if (bit < 0)
	{
		tell(a, "%d duels are being fought: wait for one to end", DUELS)
		tell(b, "%d duels are being fought: wait for one to end", DUELS)
		return
	}
	g_foe[a] = b
	g_foe[b] = a
	g_state[a] = g_state[b] = COUNTING
	g_up[a] = g_up[b] = false
	g_kind[a] = g_kind[b] = kind
	g_angry[a] = g_angry[b] = 0
	g_left[a] = g_left[b] = max(1, get_pcvar_num(g_cCountdown))
	for (new i = 1; i <= MaxClients; i++) // what was asked of them, and what they asked of others
		if (g_wantBy[i] && (i == a || i == b || g_wantBy[i] == a || g_wantBy[i] == b))
			unask(i)
	sweep(bit)
	g_bit[a] = g_bit[b] = bit
	if (!is_user_bot(a))
		lobby(a)
	if (!is_user_bot(b))
		lobby(b)
	ready(a)
	ready(b)
	to_marks(a, b)
}

// Healed, and what this kind of duel is fought with
ready(id)
{
	set_user_health(id, 100)
	arm(id)
	if ((g_kind[id] & ~SPECIAL) == HANDS)
		engclient_cmd(id, "weapon_36")
	else
		blade(id)
	server_cmd("h9_duel kungfu %d %d", id, g_kind[id] & SPECIAL ? 1 : 0)
}

to_marks(a, b)
{
	for (new i = 0; i < 2; i++)
	{
		new id = i == 0 ? a : b
		new spot = engfunc(EngFunc_FindEntityByString, -1, "targetname", i == 0 ? "h9_dojo_a" : "h9_dojo_b")
		if (!pev_valid(spot))
			return
		new Float:at[3], Float:look[3]
		pev(spot, pev_origin, at)
		pev(spot, pev_angles, look)
		engfunc(EngFunc_SetOrigin, id, at)
		set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0})
		set_pev(id, pev_angles, look)
		set_pev(id, pev_v_angle, look)
		set_pev(id, pev_fixangle, 1)
	}
}

// The duel of `one` and his foe is done. `winner` 0: nobody's
finish(winner, one, const why[])
{
	new two = g_foe[one], bool:fought = g_state[one] == FIGHTING
	g_state[one] = g_state[two] = OVER
	g_left[one] = g_left[two] = OVER_FOR
	new text[96], under[64]
	if (winner && fought)
	{
		new name[32], loser[32]
		get_user_name(winner, name, charsmax(name))
		get_user_name(winner == one ? two : one, loser, charsmax(loser))
		formatex(text, charsmax(text), "%s wins", name)
		if (get_pcvar_num(g_cBotScores) || (!is_user_bot(one) && !is_user_bot(two)))
		{
			g_wins[winner]++
			g_losses[winner == one ? two : one]++
			formatex(under, charsmax(under), "%d won, %d lost", g_wins[winner], g_losses[winner])
		}
		else
			copy(under, charsmax(under), "Against a bot: not counted")
		for (new i = 1; i <= MaxClients; i++) // news for the lobby; who fights hears of nobody else
			if (is_user_connected(i) && !is_user_bot(i) && (g_state[i] != FIGHTING || i == one || i == two))
				client_print(i, print_chat, "[Duel] %s beats %s", name, loser)
	}
	else
		copy(text, charsmax(text), equal(why, "time") ? "Time: a draw" : "The duel is off")
	for (new i = 0; i < 2; i++)
	{
		new id = i == 0 ? one : two
		if (!is_user_connected(id))
			continue
		big(id, text, under, 4, 255, 210, 120)
		server_cmd("h9_duel kungfu %d 0", id)
		if (is_user_alive(id)) // who lost his katana has it back when he leaves this place, in clear()
			set_user_health(id, 100)
	}
	for (new i = 1; i <= MaxClients; i++)
		if (g_watch[i] == one || g_watch[i] == two)
			big(i, text, under, 4, 255, 210, 120)
	score(one)
	score(two)
	if (winner && fought && is_user_connected(one) && is_user_connected(two))
		sound_to(one, two, "spk buttons/bell1")
}

// The scoreboard has his duels, won and lost, whatever TS made of them
score(id)
{
	if (!is_user_connected(id))
		return
	set_user_frags(id, g_wins[id])
	message_begin(MSG_ALL, get_user_msgid("ScoreInfo"))
	write_byte(id)
	write_short(g_wins[id])
	write_short(g_losses[id])
	write_short(0)
	write_short(get_user_team(id))
	message_end()
}

public msg_ScoreInfo()
{
	new id = get_msg_arg_int(1)
	if (id < 1 || id > MaxClients)
		return
	set_msg_arg_int(2, ARG_SHORT, g_wins[id])
	set_msg_arg_int(3, ARG_SHORT, g_losses[id])
}

// DUEL and WATCH beside a name on the scoreboard, unless TS has a word of its own for him
tag(id)
{
	new now = g_state[id] != FREE ? TAG_DUEL : (g_watch[id] ? TAG_WATCH : 0)
	if (now == g_tag[id])
		return
	g_tag[id] = now
	message_begin(MSG_ALL, get_user_msgid("TSPAward"))
	write_byte(id)
	write_byte(g_award[id] ? g_award[id] : now)
	message_end()
}

public msg_Award()
{
	new id = get_msg_arg_int(1)
	if (id < 1 || id > MaxClients)
		return
	g_award[id] = get_msg_arg_int(2)
	if (!g_award[id] && g_tag[id])
		set_msg_arg_int(2, ARG_BYTE, g_tag[id])
}

// ---- the rules of the hall --------------------------------------------------------------------------------------------------------------

public ham_TakeDamage(victim, inflictor, attacker, Float:damage, bits)
{
	if (g_state[victim] == FIGHTING && (attacker == victim || attacker < 1 || attacker > MaxClients || attacker == g_foe[victim]))
		return HAM_IGNORED
	if (victim != attacker && in_room(victim) && in_room(attacker))
	{
		if (is_user_bot(victim))
		{
			g_angry[victim] = attacker
			g_angryTill[victim] = get_gametime() + BRAWL_FOR
		}
		else if (!g_angry[victim] || g_angry[victim] == attacker || get_gametime() > g_angryTill[victim])
		{
			g_angry[victim] = attacker
			g_angryTill[victim] = get_gametime() + BRAWL_FOR
		}
		if (!is_user_bot(attacker) || g_angry[attacker] == victim)
		{
			g_angry[attacker] = victim
			g_angryTill[attacker] = get_gametime() + BRAWL_FOR
		}
		return HAM_IGNORED
	}
	return HAM_SUPERCEDE
}

// No hot spring in the middle of a duel
public ham_TakeHealth(id, Float:health, bits)
{
	if (g_state[id] != COUNTING && g_state[id] != FIGHTING)
		return HAM_IGNORED
	SetHamReturnInteger(0)
	return HAM_SUPERCEDE
}

// RCBot kills a bot of its own that has not moved for eight seconds (bot.cpp, "Stuck"), and here one stands and waits. The game's
// kill command has set his health to 0 by now
public ham_KilledPre(victim, killer, gib)
{
	duel_brawl = g_state[victim] == FREE ? 1 : 0
	if (killer != victim || !is_user_bot(victim))
		return HAM_IGNORED
	set_user_health(victim, max(1, g_health[victim]))
	return HAM_SUPERCEDE
}

public ham_Killed(victim, killer, gib)
{
	duel_brawl = 0
	if (is_user_alive(victim)) // the line above kept him
		return HAM_IGNORED
	if (g_state[victim] == COUNTING || g_state[victim] == FIGHTING)
		finish(g_foe[victim], victim, "killed")
	else // in the group room: what TS made of it is taken back
	{
		g_angry[victim] = 0
		g_calm[victim] = get_gametime() + 6.0
		score(victim)
		if (killer >= 1 && killer <= MaxClients)
			score(killer)
	}
	return HAM_IGNORED
}

public ham_Spawn(id)
{
	if (is_user_alive(id))
	{
		arm(id)
		if (g_state[id] == FREE || g_state[id] == OVER)
			blade(id)
	}
	return HAM_IGNORED
}

// Both duellists wait out the countdown on their marks
public fw_PreThink(id)
{
	static bool:held[MAX_PLAYERS + 1]
	if (g_bit[id] >= 0)
		set_pev(id, pev_groupinfo, 1 << g_bit[id])
	g_health[id] = get_user_health(id)
	new bool:hold = is_user_alive(id) && (g_state[id] == COUNTING || (g_state[id] == OVER && is_user_bot(id)))
	if (hold)
	{
		set_pev(id, pev_flags, pev(id, pev_flags) | FL_FROZEN)
		held[id] = true
	}
	else if (held[id])
	{
		set_pev(id, pev_flags, pev(id, pev_flags) & ~FL_FROZEN)
		held[id] = false
	}
	return FMRES_IGNORED
}
