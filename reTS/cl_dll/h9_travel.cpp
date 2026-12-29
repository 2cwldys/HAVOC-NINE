/*
h9_travel.cpp -- H9: a ship flies to another server, and the people aboard go there too

The server the ship leaves sends the user message H9Go (ARP_H9Ships): the other server's address and its name. This game then
connects to it by itself. What a server says is not enough for that: the address must be one that havoc9.org authenticates,
read from the site's own list (the engine's _h9srv, cl_h9auth.c), which is asked for again first. Any other address is
named in the console and nothing else happens, so a server cannot send its players wherever it likes.

A ship that goes to open space has no address: H9Go names "h9_tsrp_space" and the ship's number instead, also when a guest
presses Join on an invite. The engine's h9_ship_join then asks havoc9.org, as this game's own account, whether and how it gets
aboard (cl_h9ships.c), so a server can name any ship and opens none with it.

On the other side H9Go says "aboard": the player comes into play by himself, and the welcome window and the weapon menu that a
join puts up are shut.

A gate on a city map (ARP_H9Gate) sends "adv <map>": an adventure map that this game starts as its own, with the character kept
(h9_adv_start, cl_h9ships.c). A server names a map of the player's own game and never an address.

When the gate takes a leader into his own game, those tagged to him get "follow" and his name: the engine's h9_follow_join asks
havoc9.org, as this game's own account, whether the leader's game lets this player in, and comes in through the relay when it does.
The server names no game and no address.

RETURN TO THE HIVE. A gate's "Return to the hive" goes where the server finds an open hive server, else another open city, in the list
havoc9.org gives the server (ARP_H9Gate, hive_answer). A server whose list is empty (a map the site does not list as a port, or no answer)
and that names no home server (arp_h9_gate_home) sends this game H9Go "hive <n>", n the players who go together, when this game says
it reads it (the userinfo key _h9hive 1; an older game is sent nothing new and the server does as it always did). This game then looks
itself: it asks havoc9.org for its list again (h9_servers), asks each server the list authenticates (o and r of _h9srv, at most HIVE_MOST)
for its map and players through the engine's NetAPI, and picks as the server would (h9go::PickReturn): the h9_tsrp_hive server with
the most players that has room for n, else another city (h9_tsrp_, not open space, not a test map) with room, the busiest. It tells the
server with the client command "h9_gate_hive <address> <name>", or "h9_gate_nohive" when it found none; the server then holds the
player in the transporter's light as for any way back and sends H9Go with that address, which this game, and each follower's game,
follows only when havoc9.org's list authenticates it, as for a ship ("Beaming to <name>"). With h9_gate_nohive the server loads the hive
in the player's own game when he runs it, and tells him so; anywhere else it says that no hive server is open. The server names no
address with "hive": an address only ever comes from this game's own authenticated list. cl_h9_gatetravel 0 and the browser game say
so and answer nothing (the server gives up after a while); a second "hive" within AGAIN seconds is not followed.

THE BROWSER GAME (havoc9.org/webclient) never starts a game of its own: "adv", "hive", "follow" and a ship's number are refused here, on
the screen, whatever the server believes about the player. An address it follows, for a gate leads to adventures that run on a server: only
one that havoc9.org's list authenticates and that the page's relay reaches (Module.travel in havoc9.org\webclient\client.js, the servers
of servers.json). When that join fails with a reason (full, no answer, refused) it goes back once to the server it came from and says why;
when that fails too, the main menu has the reason. It never tries a third time.

cl_h9_shiptravel (1; 0 = my game stays on the server when the ship I am aboard leaves for another one)
cl_h9_gatetravel (1; 0 = my game stays on the server when a gate sends me out to an adventure map)
*/

#include "hud.h"
#include "h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "parsemsg.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_travel.h"
#include "h9_travel_calc.h"
#include "net_api.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace
{
const float ASK = 6.0f;   // seconds havoc9.org's list has to come in; after that the one that is there counts
const float AGAIN = 20.0f; // a second message this soon is not followed

cvar_t* s_cvTravel;
cvar_t* s_cvGate;
char s_address[64];
char s_name[64];
float s_until;
float s_last = -1000.0f;

// "Return to the hive", looked for by this game (H9Go "hive")
const int HIVE_MOST = 24;           // the most servers of havoc9.org's list asked
const float HIVE_FRESH = 2.0f;      // seconds a list read before has to change (h9_servers asks at most every 20 seconds)
const float HIVE_QUERY = 3.0f;      // seconds each server has to answer
const float HIVE_PICKED = 180.0f;   // seconds the server has to send this game to the server it picked
const int HIVE_CONTEXT = 0x48390000; // NetAPI contexts: this, the round (0 - 255) times 64, the index
enum
{
	HIVE_IDLE,
	HIVE_LIST, // havoc9.org's list is asked for
	HIVE_ASK   // the servers on it are asked for their map and players
};
int s_hive = HIVE_IDLE;
int s_hiveRoom;
int s_hiveRound;
int s_hiveLeft;                     // servers that have not answered yet
int s_hiveNum;
float s_hiveUntil;
float s_hiveLast = -1000.0f;
char s_hiveGen[16];                 // _h9srv_gen as the ask began
h9go::Srv s_hiveSrv[HIVE_MOST];
char s_hivePick[h9go::ADDRESS_SIZE]; // the server this game picked, and until when the H9Go to it is the gate's
float s_hivePickUntil;
bool s_beam;                        // the address followed is the gate's: "Beaming to"

const char* Cvar(const char* name)
{
	const char* s = gEngfuncs.pfnGetCvarString(name);
	return s ? s : "";
}

#ifdef __EMSCRIPTEN__
// A trip of the browser game to another server, and back when it fails
enum
{
	TRIP_NONE = 0,
	TRIP_OUT,  // on its way to the server the gate named
	TRIP_BACK  // that failed: on its way back to the one it came from
};
const float TRIP_BEGIN = 1.0f;    // seconds the engine has to begin the join
const float TRIP_SETTLED = 15.0f; // seconds in the new game after which the trip is over
int s_trip = TRIP_NONE;
char s_tripFrom[64];
char s_tripName[64];                // the server it went to: s_name is every H9Go's
char s_tripWhy[160];
float s_tripAt;
float s_tripIn;                   // when the new game came up, 0 not yet

// The page's relay reaches that server: 1 yes, 0 no, -1 its list has not come. The address is AddressOk: digits, points and a colon
int PageReaches(const char* address)
{
	char js[256];
	snprintf(js, sizeof(js), "(function(){try{var r=Module.travel.reachable('%s');return r===true?1:r===false?0:-1}catch(e){return 0}})()", address);
	return emscripten_run_script_int(js);
}

// Said in the middle of the screen as well as in the console: the player stays where they are
void WebStays(const char* why)
{
	char text[256];
	snprintf(text, sizeof(text), "%s\nYou stay here", why);
	CenterPrint(text);
	gEngfuncs.Con_Printf("%s. You stay here.\n", why);
}

// Once back to the server the trip began on
void TripBack(float now)
{
	s_trip = TRIP_BACK;
	s_tripAt = now;
	s_tripIn = 0.0f;
	gEngfuncs.Cvar_Set("_h9join_next", "Back to where you were");
	char cmd[96];
	snprintf(cmd, sizeof(cmd), "connect %s\n", s_tripFrom);
	gEngfuncs.pfnClientCmd(cmd);
}

void TripFrame()
{
	if (s_trip == TRIP_NONE)
		return;
	const float now = gEngfuncs.GetAbsoluteTime();
	if (now - s_tripAt < TRIP_BEGIN)
		return;

	if (!strcmp(Cvar("_h9_disconnected"), "1"))
	{
		const int was = s_trip;
		s_trip = TRIP_NONE;
		const char* why = Cvar("_h9_drop");
		// no reason: the player cancelled, or left
		if (was != TRIP_OUT || !why[0] || !s_tripFrom[0])
			return;
		snprintf(s_tripWhy, sizeof(s_tripWhy), "%s", why);
		gEngfuncs.Con_Printf("The way to %s is closed: %s Back to %s.\n", s_tripName, s_tripWhy, s_tripFrom);
		TripBack(now);
		return;
	}

	if (s_tripIn > 0.0f && now - s_tripIn > TRIP_SETTLED)
	{
		if (s_trip == TRIP_BACK)
		{
			char text[256];
			snprintf(text, sizeof(text), "%s could not take you: %s\nYou are back where you were", s_tripName, s_tripWhy);
			CenterPrint(text);
			gEngfuncs.Con_Printf("%s could not take you: %s You are back where you were.\n", s_tripName, s_tripWhy);
		}
		s_trip = TRIP_NONE;
	}
}

void TripBegin()
{
	net_status_t st;
	memset(&st, 0, sizeof(st));
	s_tripFrom[0] = 0;
	if (gEngfuncs.pNetAPI)
	{
		gEngfuncs.pNetAPI->Status(&st);
		const char* from = st.connected ? gEngfuncs.pNetAPI->AdrToString(&st.remote_address) : 0;
		if (from && h9go::AddressOk(from))
			snprintf(s_tripFrom, sizeof(s_tripFrom), "%s", from);
	}
	snprintf(s_tripName, sizeof(s_tripName), "%s", s_name);
	s_trip = TRIP_OUT;
	s_tripAt = gEngfuncs.GetAbsoluteTime();
	s_tripIn = 0.0f;
	s_tripWhy[0] = 0;
}
#endif

#ifdef __EMSCRIPTEN__
// A friend's own game (Module.friend in havoc9.org\webclient\client.js, h9web\lib\friendgames.js): the page asks the site and holds the
// way in; this only watches what it says, connects to the made-up address of that game, and goes back to where it was when it ends
enum
{
	FRIEND_NONE = 0,
	FRIEND_ASKED,
	FRIEND_IN
};
const char FRIEND_NET[] = "240.72.57."; // the site's made-up addresses for them (p2p\lib\service.js)
int s_friend = FRIEND_NONE;
float s_friendNext;
char s_friendAt[32];
char s_friendSaid[160];
bool s_friendPast; // was in one: the page shows no server's picture until this game is connected elsewhere

void FriendLeave()
{
	s_friend = FRIEND_NONE;
	s_friendAt[0] = 0;
	emscripten_run_script("try{Module.friend.leave()}catch(e){}");
}

void FriendWatch()
{
	s_friend = FRIEND_ASKED;
	s_friendNext = 0.0f;
	s_friendAt[0] = 0;
	s_friendSaid[0] = 0;
}

void FriendFollow()
{
	emscripten_run_script("try{Module.friend.follow()}catch(e){}");
	FriendWatch();
}

// this game talks to that server now
bool ConnectedTo(const char* address)
{
	net_status_t st;
	memset(&st, 0, sizeof(st));
	if (!gEngfuncs.pNetAPI)
		return false;
	gEngfuncs.pNetAPI->Status(&st);
	const char* at = st.connected ? gEngfuncs.pNetAPI->AdrToString(&st.remote_address) : 0;
	return at && !strcmp(at, address);
}

// connected, and not to a friend's game
bool ConnectedElsewhere()
{
	net_status_t st;
	memset(&st, 0, sizeof(st));
	if (!gEngfuncs.pNetAPI)
		return false;
	gEngfuncs.pNetAPI->Status(&st);
	const char* at = st.connected ? gEngfuncs.pNetAPI->AdrToString(&st.remote_address) : 0;
	return at && h9go::AddressOk(at) && strncmp(at, FRIEND_NET, sizeof(FRIEND_NET) - 1);
}

void FriendFrame()
{
	const float now = gEngfuncs.GetAbsoluteTime();
	if ((s_friend == FRIEND_NONE && !s_friendPast) || now < s_friendNext)
		return;
	s_friendNext = now + 0.5f;
	if (s_friend == FRIEND_NONE)
	{
		if (ConnectedElsewhere())
		{
			s_friendPast = false;
			emscripten_run_script("try{Module.friend.elsewhere()}catch(e){}");
		}
		return;
	}

	char state[256];
	const char* js = emscripten_run_script_string("(function(){try{return Module.friend.state()}catch(e){return 'no|This page cannot join a friend'}})()");
	snprintf(state, sizeof(state), "%s", js ? js : "");
	char* what = strchr(state, '|');
	if (what)
		*what++ = 0;
	else
		what = state + strlen(state);

	if (!strcmp(state, "wait"))
	{
		if (strcmp(s_friendSaid, what))
		{
			snprintf(s_friendSaid, sizeof(s_friendSaid), "%s", what);
			CenterPrint(what);
			gEngfuncs.Con_Printf("%s\n", what);
		}
	}
	else if (!strcmp(state, "no"))
	{
		FriendLeave();
		WebStays(what);
	}
	else if (!strcmp(state, "go") && s_friend == FRIEND_ASKED)
	{
		char* name = strchr(what, '|');
		if (name)
			*name++ = 0;
		// those addresses and no other
		if (!h9go::AddressOk(what) || strncmp(what, FRIEND_NET, sizeof(FRIEND_NET) - 1))
		{
			FriendLeave();
			return;
		}
		snprintf(s_friendAt, sizeof(s_friendAt), "%s", what);
		snprintf(s_name, sizeof(s_name), "%s", name && name[0] ? name : "your friend's game");
		s_friend = FRIEND_IN;
		s_friendPast = true;
		emscripten_run_script("try{Module.friend.taken()}catch(e){}");
		gEngfuncs.Con_Printf("Joining %s.\n", s_name);
		gEngfuncs.Cvar_Set("_h9join_next", "Joining a friend");
		TripBegin();
		char cmd[64];
		snprintf(cmd, sizeof(cmd), "connect %s\n", s_friendAt);
		gEngfuncs.pfnClientCmd(cmd);
	}
	else if (!strcmp(state, "over"))
	{
		// the way is closed: out of that game, and once back to where the player was
		const bool there = s_trip == TRIP_OUT || ConnectedTo(s_friendAt);
		char* again = strchr(what, '|');
		if (again)
			*again++ = 0;
		FriendLeave();
		if (!there)
			return;
		snprintf(s_tripWhy, sizeof(s_tripWhy), "%s.%s", what, again && again[0] == '1' ? " To go in again: cl_h9_webback in the console, within 5 minutes." : "");
		gEngfuncs.Con_Printf("%s: %s\n", s_tripName, s_tripWhy);
		if (s_tripFrom[0])
			TripBack(now);
		else
		{
			s_trip = TRIP_NONE;
			gEngfuncs.pfnClientCmd("disconnect\n");
			CenterPrint(s_tripWhy);
		}
	}
	else if (s_friend == FRIEND_IN && s_trip == TRIP_NONE && !ConnectedTo(s_friendAt))
		FriendLeave(); // the player went elsewhere, or to the menu
}

// The page's own command, once for each time it asks: a server that sends it finds nothing asked
void WebFriend_f()
{
	if (s_friend == FRIEND_NONE && emscripten_run_script_int("(function(){try{return Module.friend.asked()?1:0}catch(e){return 0}})()") == 1)
		FriendWatch();
}

// Back into the friend's game whose connection was lost: the site knows for how long that is open. The name begins with cl_, which the
// engine takes from no server (Cmd_ShouldAllowCommand)
void WebBack_f()
{
	if (s_friend != FRIEND_NONE)
		return;
	if (emscripten_run_script_int("(function(){try{return Module.friend.back()?1:0}catch(e){return 0}})()") == 1)
		FriendWatch();
	else
		gEngfuncs.Con_Printf("There is no friend's game to go back to.\n");
}
#endif

int __MsgFunc_H9Go(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	char address[64];
	h9go::CleanName(address, sizeof(address), READ_STRING());
	h9go::CleanName(s_name, sizeof(s_name), READ_STRING());

	if (!strcmp(address, "aboard"))
	{
		if (gViewPort)
			gViewPort->HideWelcome();
		if (gHUD.m_TSBuyMenu.IsUp())
			gHUD.m_TSBuyMenu.Close();
		return 1;
	}

	const float now = gEngfuncs.GetAbsoluteTime();

	// the gate of a city: an adventure map of this player's own game, never an address
	char adv[48];
	int advSlot = 0;
	if (h9go::AdvParse(address, adv, sizeof(adv), &advSlot))
	{
		if (now - s_last < AGAIN)
			return 1;
		if (!s_cvGate || s_cvGate->value == 0.0f)
		{
			gEngfuncs.pfnCenterPrint("The gate is open, but your game stays here: cl_h9_gatetravel is 0.");
			gEngfuncs.Con_Printf("The gate opens on %s. cl_h9_gatetravel is 0: this game stays here.\n", adv);
			return 1;
		}
#ifdef __EMSCRIPTEN__
		WebStays("The gate opens on a game of your own, and the browser game cannot run one");
		return 1;
#else
		s_last = now;
		char cmd[96];
		snprintf(cmd, sizeof(cmd), "h9_adv_start %s %d\n", adv, advSlot);
		gEngfuncs.Con_Printf("Through the gate, to %s.\n", adv);
		gEngfuncs.pfnClientCmd(cmd);
		return 1;
#endif
	}

	// the gate's "Return to the hive": this game looks for an open hive server in havoc9.org's list
	int room = 0;
	if (h9go::HiveParse(address, &room))
	{
		if (s_hive != HIVE_IDLE || now - s_hiveLast < AGAIN)
			return 1;
		if (!s_cvGate || s_cvGate->value == 0.0f)
		{
			gEngfuncs.Con_Printf("The gate looks for an open hive server. cl_h9_gatetravel is 0: this game stays here.\n");
			return 1;
		}
#ifdef __EMSCRIPTEN__
		WebStays("No hive server was found");
		return 1;
#else
		s_hiveLast = now;
		s_hive = HIVE_LIST;
		s_hiveRoom = room;
		snprintf(s_hiveGen, sizeof(s_hiveGen), "%s", Cvar("_h9srv_gen"));
		// no list read yet: it has the whole wait to come; else a fresh one is given a moment
		s_hiveUntil = now + (atoi(s_hiveGen) > 0 ? HIVE_FRESH : ASK);
		gEngfuncs.pfnClientCmd("h9_servers\n");
		gEngfuncs.Con_Printf("Looking for an open hive server...\n");
		return 1;
#endif
	}

	// the leader went through the gate into his own game: follow him, if havoc9.org lets this player in
	if (h9go::IsFollow(address))
	{
		if (now - s_last < AGAIN)
			return 1;
		if (!s_cvGate || s_cvGate->value == 0.0f)
		{
			gEngfuncs.Con_Printf("%s went through the gate into their own game. cl_h9_gatetravel is 0: this game stays here.\n", s_name);
			return 1;
		}
#ifdef __EMSCRIPTEN__
		// the page asks the site: it knows whether that game takes browser players, and says so when not
		s_last = now;
		gEngfuncs.Con_Printf("%s goes through the gate into their own game. Following them.\n", s_name);
		FriendFollow();
		return 1;
#else
		s_last = now;
		gEngfuncs.Con_Printf("Following %s through the gate.\n", s_name);
		gEngfuncs.pfnClientCmd("h9_follow_join\n");
		return 1;
#endif
	}

	const int ship = h9go::ShipOf(address);
	if ((!ship && !h9go::AddressOk(address)) || now - s_last < AGAIN)
		return 1;
#ifdef __EMSCRIPTEN__
	if (ship)
	{
		WebStays("Ships need the downloaded game: havoc9.org/downloads");
		return 1;
	}
	if (!s_cvGate || s_cvGate->value == 0.0f)
	{
		gEngfuncs.Con_Printf("The gate leads to %s (%s). cl_h9_gatetravel is 0: this game stays here.\n", s_name, address);
		return 1;
	}
	s_last = now;
	strcpy(s_address, address);
	s_until = now + ASK;
	s_beam = true;
	gEngfuncs.Con_Printf("Beaming to %s (%s).\n", s_name, s_address);
	return 1;
#else
	// the server this game picked for the gate's "Return to the hive": the gate's cvar, and the gate's words
	const bool beam = !ship && s_hivePick[0] && now < s_hivePickUntil && !strcmp(address, s_hivePick);
	if (beam)
	{
		if (!s_cvGate || s_cvGate->value == 0.0f)
		{
			gEngfuncs.Con_Printf("The gate beams you to %s (%s). cl_h9_gatetravel is 0: this game stays here.\n", s_name, address);
			return 1;
		}
	}
	else if (!s_cvTravel || s_cvTravel->value == 0.0f)
	{
		gEngfuncs.Con_Printf("The ship leaves for %s (%s). cl_h9_shiptravel is 0: this game stays here.\n", s_name, address);
		return 1;
	}

	s_last = now;
	if (ship)
	{
		char cmd[48];
		snprintf(cmd, sizeof(cmd), "h9_ship_join %d\n", ship);
		gEngfuncs.Con_Printf("The way to %s, aboard ship %d.\n", s_name, ship);
		gEngfuncs.pfnClientCmd(cmd);
		return 1;
	}
	strcpy(s_address, address);
	s_until = now + ASK;
	s_beam = beam;
	s_hivePick[0] = 0;
	gEngfuncs.pfnClientCmd("h9_servers\n");
	if (beam)
		gEngfuncs.Con_Printf("Beaming to %s (%s).\n", s_name, s_address);
	else
		gEngfuncs.Con_Printf("The ship leaves for %s (%s).\n", s_name, s_address);
	return 1;
#endif
}

// A server of the list answers with its details (map, players, slots), or does not in time
void HiveAnswer(struct net_response_s* r)
{
	if (!r || s_hive != HIVE_ASK)
		return;
	const int at = r->context - HIVE_CONTEXT;
	const int i = at % 64;
	if (at < 0 || at / 64 != (s_hiveRound & 255) || i >= s_hiveNum)
		return;
	h9go::Srv& s = s_hiveSrv[i];
	if (s.up || s.max < 0)
		return; // answered already
	if (r->error != NET_SUCCESS || !r->response)
	{
		s.max = -1; // no answer: it does not count
		s_hiveLeft--;
		return;
	}
	char v[64];
	const char* info = (const char*)r->response;
	h9go::InfoValue(info, "map", s.map, sizeof(s.map));
	h9go::InfoValue(info, "current", v, sizeof(v));
	s.players = atoi(v);
	h9go::InfoValue(info, "max", v, sizeof(v));
	s.max = atoi(v);
	if (s.max < 0)
		s.max = 0;
	h9go::InfoValue(info, "hostname", v, sizeof(v));
	h9go::CleanName(s.name, sizeof(s.name), v);
	if (!s.name[0])
		snprintf(s.name, sizeof(s.name), "%s", s.address);
	s.up = true;
	s_hiveLeft--;
}

// havoc9.org's list is in, or the wait is over: each server it authenticates is asked for its map and players
void HiveAsk(float now)
{
	char list[HIVE_MOST][h9go::ADDRESS_SIZE];
	s_hiveNum = h9go::ListAuthenticated(Cvar("_h9srv"), list, HIVE_MOST);
	s_hiveLeft = s_hiveNum;
	s_hiveRound = (s_hiveRound + 1) & 255;
	s_hive = HIVE_ASK;
	s_hiveUntil = now + HIVE_QUERY + 0.5f;
	if (!s_hiveNum || !gEngfuncs.pNetAPI)
	{
		s_hiveNum = s_hiveLeft = 0;
		return;
	}
	gEngfuncs.pNetAPI->InitNetworking();
	for (int i = 0; i < s_hiveNum; i++)
	{
		h9go::Srv& s = s_hiveSrv[i];
		memset(&s, 0, sizeof(s));
		snprintf(s.address, sizeof(s.address), "%s", list[i]);
		netadr_t adr;
		memset(&adr, 0, sizeof(adr));
		if (!gEngfuncs.pNetAPI->StringToAdr(list[i], &adr))
		{
			s.max = -1;
			s_hiveLeft--;
			continue;
		}
		gEngfuncs.pNetAPI->SendRequest(HIVE_CONTEXT + s_hiveRound * 64 + i, NETAPI_REQUEST_DETAILS, 0, HIVE_QUERY, &adr, HiveAnswer);
	}
}

// Every server has answered, or the wait is over: the pick, told to the server
void HivePick(float now)
{
	int which = -1;
	const int kind = h9go::PickReturn(s_hiveSrv, s_hiveNum, s_hiveRoom, &which);
	s_hive = HIVE_IDLE;
	if (kind == h9go::PICK_NONE || which < 0)
	{
		gEngfuncs.Con_Printf("No hive server is open (%d server(s) of havoc9.org's list asked).\n", s_hiveNum);
		gEngfuncs.pfnClientCmd("h9_gate_nohive\n");
		return;
	}
	const h9go::Srv& s = s_hiveSrv[which];
	snprintf(s_hivePick, sizeof(s_hivePick), "%s", s.address);
	s_hivePickUntil = now + HIVE_PICKED;
	gEngfuncs.Con_Printf("%s: %s (%s, %s, %d/%d)\n", kind == h9go::PICK_HIVE ? "An open hive server" : "No hive server is open; an open city",
		s.name, s.address, s.map, s.players, s.max);
	char cmd[128];
	snprintf(cmd, sizeof(cmd), "h9_gate_hive \"%s\" \"%s\"\n", s.address, s.name); // in quotes: a tokenizer may split at the colon
	gEngfuncs.pfnClientCmd(cmd);
}

void HiveFrame()
{
	if (s_hive == HIVE_IDLE)
		return;
	const float now = gEngfuncs.GetAbsoluteTime();
	if (s_hive == HIVE_LIST)
	{
		if (now >= s_hiveUntil || strcmp(Cvar("_h9srv_gen"), s_hiveGen))
			HiveAsk(now);
		return;
	}
	if (s_hiveLeft <= 0 || now >= s_hiveUntil)
		HivePick(now);
}
}

void H9Travel_Init()
{
	s_cvTravel = CVAR_CREATE("cl_h9_shiptravel", "1", FCVAR_ARCHIVE);
	s_cvGate = CVAR_CREATE("cl_h9_gatetravel", "1", FCVAR_ARCHIVE);
	CVAR_CREATE("_h9hive", "1", 0); // the server sends H9Go "hive" only to a game that says it reads it (ARP_H9Gate)
	gEngfuncs.pfnHookUserMsg("H9Go", __MsgFunc_H9Go);
#ifdef __EMSCRIPTEN__
	gEngfuncs.pfnAddCommand("h9_web_friend", WebFriend_f); // the page asked for a friend's game: watch for its answer
	gEngfuncs.pfnAddCommand("cl_h9_webback", WebBack_f);
#endif
}

void H9Travel_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_address[0] = 0;
	s_hive = HIVE_IDLE;
	s_hivePick[0] = 0;
#ifdef __EMSCRIPTEN__
	if (s_trip != TRIP_NONE && !s_tripIn && gEngfuncs.GetAbsoluteTime() - s_tripAt >= TRIP_BEGIN)
		s_tripIn = gEngfuncs.GetAbsoluteTime();
#endif
}

void H9Travel_Frame()
{
	HiveFrame();
#ifdef __EMSCRIPTEN__
	TripFrame();
	FriendFrame();
#endif
	if (!s_address[0])
		return;

#ifdef __EMSCRIPTEN__
	const bool known = h9go::Authenticated(Cvar("_h9srv"), s_address) && PageReaches(s_address) == 1;
#else
	const bool known = h9go::Authenticated(Cvar("_h9srv"), s_address);
#endif
	if (!known && gEngfuncs.GetAbsoluteTime() < s_until)
		return; // the list may still come

	if (known)
	{
		char cmd[96];
		snprintf(cmd, sizeof(cmd), "connect %s\n", s_address);
		gEngfuncs.Con_Printf("%s %s.\n", s_beam ? "Beaming to" : "Docking with", s_name);
		char say[96];
		snprintf(say, sizeof(say), "%s %s", s_beam ? "Beaming to" : "Docking with", s_name);
		gEngfuncs.Cvar_Set("_h9join_next", say); // the head of the engine's join screen (cl_h9join.c)
#ifdef __EMSCRIPTEN__
		TripBegin();
#endif
		gEngfuncs.pfnClientCmd(cmd);
	}
	else
	{
		gEngfuncs.Con_Printf("%s (%s) is not a server that HAVOC 9 authenticates: this game does not %s there.\n", s_name, s_address,
			s_beam ? "beam" : "follow the ship");
		char text[160];
		snprintf(text, sizeof(text), "%s %s\nHAVOC 9 does not know that server, so you stay here", s_beam ? "The gate would beam you to" : "The ship went to", s_name);
		CenterPrint(text);
	}
	s_address[0] = 0;
}
