#include <amxmodx>
#include <amxmisc>
#include <engine>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Vacuum>
#include <ApolloRP_H9Web>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Wanted>
#include <ApolloRP_VGui>
#include <ApolloRP_Chat>
#include <h9_presence>
#include <ApolloRP_H9ShipStore>
#include <ApolloRP_H9Ships>
#include <ApolloRP_H9Box>
#include <ApolloRP_H9Treasury>
#include <h9_uinfo> // h9_look_on: his game has h9_customvgui on

// H9: ARP_H9Ships -- ships that players own (docs\ARP_SHIPS.txt). A ship is bought from a port's NPC, stands in a bay of the map, is stashed, and comes back from
// the NPC of any port. The game DLL places, lands and launches the ship itself (reTS\dlls\h9_subbsp.cpp) on the server commands h9_ship_*; this plugin decides who may
// and keeps the books.
//
// THE DEED is an item, one kind for each number ("Ship Deed KXA-0012"), so it is dropped on death, given, traded and stored like every item. Whoever holds it may rename
// the ship and write another name on it; the person it names is the owner. A lost deed is replaced by one with a new number, and the old number is void.
//
// THE CREW are people the owner names, each with rights of his own (RIGHT_* in ApolloRP_H9Ships.inc), by character key, xashid or HAVOC 9 account, here or away.
// A player-made faction can be in the crew too (ARP_H9Factions): its entry is fac:<number>, and its rights are those of every member whose rank has FACTION_SHIPS.
//
// THE FILES: configs\arp\ships.ini has the kinds of ship, configs\arp\maps\<map>\ports.ini the NPCs of a map. The bays are the map's info_h9_dock entities.
//
// THE BOOKS are in ApolloRP_H9ShipStore.inc and ApolloRP_H9Store.inc. Every change is one st_begin ... st_commit, made before the players' items and money are set.
// On a server whose characters are HAVOC 9's central ones (ARP_H9Central) the books are central too, and a ship is the same on every such server: the last part of this
// file. There the people in the books are c<character> and a<account>.
//
// THE ENGINES are the game DLL's: h9_ship_engines for a ship that stands, and its own sound while a ship lands and takes off, heard about 3,300 units
// away. arp_h9_ships_sound_reach (units, 0: the DLL's own) carries the engines and the thrusters' cut-out further, and arp_h9_ships_shake (percent of
// the DLL's, 100: the DLL's own) sets how hard the ship shakes for the engines this plugin runs: the countdown of a take-off, the cruise, the slow-down
// after it, and the jolt at the end of a cruise. arp_h9_ships_flight_sounds 1: a take-off and a landing that fly play their own sound once, from the ship, as far as
// the engines are heard. arp_h9_ships_stash_space 1: the Dock Master stashes a ship in open space or in orbit at once.
// arp_h9_ships_own_game 1: the terminal says when a port is a map of the player's own game. arp_h9_ships_keep_course 1: the central books keep where a
// ship in open space waits or is going, and the ship is back there when it is boarded again. arp_h9_ships_password 1: a player's own game that
// runs his ship in open space has a password of its own, which havoc9.org gives only to those it lets in through its relay.

#pragma dynamic 65536

#define SH_TASK 73811
#define SH_STARS 8
#define SLOW_SECONDS 7       // a ship that has come slows down this long
#define SLOW_AGAIN 120
#define NOSHIP_WAIT 15       // seconds the books have to name a ship of the host in open space
#define SH_KINDS 24
#define SH_PORTS 24
#define SH_BAYS 32
#define SH_LIST 128
#define SH_PAGE 6
#define SH_CRATES 16         // the most crates of one ship
#define PARK 1000            // cells from here up are not shown: items this map does not have
#define PORT_REACH 200.0     // how far the use key reaches a port's NPC, who stands behind a counter
#define SH_GIVE 250.0        // how near a new owner stands to be handed the deed itself

#define SH_SPACE "h9_tsrp_space"
#define BOARD_HOST "-host"     // a rider without a key: whoever runs this game
#define GUEST_SECONDS 21600  // how long a guest pass is good
#define SH_DBAYS 16          // the most bays of another map that are known here
#define BEAM_SECONDS 5       // how long he stands still at a spacedock before the transporter takes him up
#define BEAM_SOUND "tsm_tpad/hum.wav"
#define NO_SOUND "buttons/button10.wav"      // a ship's console, port or hold that he may not use
#define CUT_SOUND "h9/ship_cutoff.wav"      // the thrusters cut out at the end of a cruise (modelling\make-ship-sounds.py)
#define THRUST_SOUND "h9/ship_thrust.wav"   // the engines' loop, which the game DLL plays too (the same script)
#define TAKEOFF_SOUND "h9/ship_takeoff.wav" // a take-off once: the spool-up, the lift-off and the climb away (arp_h9_ships_flight_sounds)
#define LANDING_SOUND "h9/ship_landing.wav" // a landing once: it comes in, brakes, touches down and winds down (the same)
#define SHAKE_FULL 500.0     // the engines shake the hull in full this near the ship, as the game DLL does
#define SHAKE_REACH 2600.0   // and not at all this far
#define AMB_SOUND "h9/space_ambience.wav"   // the quiet air of open space aboard, everywhere on that map (the same script)
#define CRUISE_POWER 60      // the engines through a cruise: their sound and the ship's shake (h9_ship_engines 0-100)
#define COURSE_WAIT 180      // seconds the course a take-off brought into open space waits for its pilot to be aboard
#define COURSE_PORT 1        // the course: a port of this game, where it lands
#define COURSE_ADV 2         // an adventure map of this game, over which it waits
#define COURSE_RANDOM 3      // an adventure server Join random found, over which it waits
#define COURSE_NET_LAND 4    // a port of another server, where it lands (the course a dedicated server's port sends with the ship)
#define COURSE_NET_ORBIT 5   // the orbit of another server
#define COURSE_NET_DOWN 6    // the orbit of another server, the transporter taking everybody down from there
#define OVER_ADV 1           // the ship waits over an adventure map of this game
#define OVER_SRV 2           // over an adventure server, by its address

#define DOES_SELL 1
#define DOES_DOCK 2
#define DOES_FUEL 4
#define DOES_SUIT 8          // space suits and oxygen tanks (ARP_Uniforms' items)
#define DOES_MINING 16       // the Mining Laser and its Mining Cells (ARP_TS' items)

enum
{
	WHY_PAD = 1,             // a landing waits for the pad
	WHY_STASH,
	WHY_RECALL,
	WHY_SCUTTLE,
	WHY_FLY,                 // it leaves on a trip
	WHY_IMPOUND
}

new p_On
new p_RecallFee
new p_RecallWait
new p_AutoStash
new p_Room
new p_DeedFee
new p_ScuttlePay
new p_ScuttleShare
new p_ScuttleScrap
new p_Clear
new p_Flight
new p_Announce
new p_Near
new p_FuelPrice
new p_FuelUnit
new p_LaserPrice
new p_CellPrice
new p_Travel
new p_TripFuel
new p_SpaceFuel
new p_TripWait
new p_Return
new p_Cruise                                     // arp_h9_ships_cruise: the seconds of a flight through open space, 0 none
new p_Smuggle
new p_Impound
new p_Reach                                      // arp_h9_ships_sound_reach: how far a ship's engines are heard, in units, 0 the game DLL's own
new p_Shake                                      // arp_h9_ships_shake: how hard the engines this plugin runs shake the ship, in percent of the DLL's
new p_StashSpace                                 // arp_h9_ships_stash_space
new p_OwnGame                                    // arp_h9_ships_own_game
new p_KeepCourse                                 // arp_h9_ships_keep_course
new g_ShipPw[24]                                 // the password of this game while it runs a ship (arp_h9_ships_password), empty: none

enum
{
	BOOKS_WAIT = 0,          // whether the central database is used here is not known yet
	BOOKS_LOCAL,
	BOOKS_CENTRAL
}

new bool:g_Up                                    // there are ships on this server
new g_Books
new bool:g_Bays                                  // the bays of the map are known
new bool:g_Placed                                // the docked ships of this map stand in their bays
new bool:g_Presence
new g_Map[32]
new g_Scrap                                      // the items
new g_Fuel
new bool:g_HaveBox                               // ARP_Inventory has the containers
new g_NoModel[] = ""
new const g_FuelCounts[] = {1,5,10,20}
new g_WaitSeq                                    // the last place given in the line for a bay
new bool:g_LandQuiet                             // a stashed ship brought out: only who brought it is told it is coming in
new bool:g_InLine                                // the ship that is landing now is the next in that line

// ships.ini
new g_KNum
new g_KName[SH_KINDS][24]
new g_KBsp[SH_KINDS][64]
new g_KClass[SH_KINDS]                           // 1 S, 2 M, 3 L, 4 XL
new g_KPrice[SH_KINDS]
new g_KDesc[SH_KINDS][64]
new g_KSell[SH_KINDS]
new g_KTank[SH_KINDS]
new g_KHold[SH_KINDS]                            // cells
new g_KCrate[SH_KINDS]
new g_KCrateModel[SH_KINDS][64]
new g_KSize[SH_KINDS][3]                         // length, width, height; 0: this map does not load it

// ports.ini
new g_PNum
new g_PName[SH_PORTS][33]
new g_PModel[SH_PORTS][64]
new Float:g_POrigin[SH_PORTS][3]
new Float:g_PAngle[SH_PORTS]
new g_PDoes[SH_PORTS]
new g_PKinds[SH_PORTS][256]
new g_PBays[SH_PORTS][64]
new g_PEnt[SH_PORTS]

// the bays of this map
new g_BNum
new g_BBay[SH_BAYS]
new g_BEnt[SH_BAYS]
new g_BClass[SH_BAYS]
new g_BSize[SH_BAYS][3]                          // 0: any size

enum _:CARGO
{
	G_SHIP,
	G_BOX,                   // 0 the hold, then the crates by the number of their marker
	G_CELL,
	G_ITEM[33],
	G_NUM
}

new Array:g_Cargo            // CARGO: what is in every ship
new Array:g_Boxes            // the containers of the ships that stand here: entities, iuser2 the ship's number and iuser3 the box

new g_DeedItem                                   // the item of the number g_NextDeed: registered ahead, so that room for it can be asked before a sale

// the players
new g_Acct[MAX_PLAYERS + 1]
new g_Authid[MAX_PLAYERS + 1][36]
new g_MAct[MAX_PLAYERS + 1][10]                  // what each key of his menu does
new g_MArg[MAX_PLAYERS + 1][10]
new g_MShip[MAX_PLAYERS + 1]                     // the ship his menu is about, by number
new g_MPort[MAX_PLAYERS + 1]                     // the NPC he talks to, -1 for the deed in his hand
new g_MKind[MAX_PLAYERS + 1]
new g_MMember[MAX_PLAYERS + 1][40]
new g_MKey[MAX_PLAYERS + 1][40]                  // the person a transfer is for
new g_MWho[MAX_PLAYERS + 1][32]
new g_LType[MAX_PLAYERS + 1]
new g_LPage[MAX_PLAYERS + 1]
new g_LNum[MAX_PLAYERS + 1]
new g_L[MAX_PLAYERS + 1][SH_LIST]
new g_Ask[MAX_PLAYERS + 1]                       // what he was asked to type (A_*)
new g_AskShip[MAX_PLAYERS + 1]
new Float:g_NextTouch[MAX_PLAYERS + 1]
new g_MBox[MAX_PLAYERS + 1]                      // the container his menu is about
new p_Central                                    // arp_h9_central, 0 without ARP_H9Central
new g_CentralAt[MAX_PLAYERS + 1]                 // when he is saved ahead of ARP's own time (central_soon)
new bool:g_Ready[MAX_PLAYERS + 1]                // ARP has loaded him
new g_AcctKey[MAX_PLAYERS + 1][24]               // central: a<account>
new g_CharName[MAX_PLAYERS + 1][32]              // central: his character's name
new g_Fetch[MAX_PLAYERS + 1]                     // the ship he waits for from another server, by number
new g_FetchFee[MAX_PLAYERS + 1]                  // he pays for its recall
new g_FetchNext[MAX_PLAYERS + 1]
new g_FetchEnd[MAX_PLAYERS + 1]
new bool:g_FetchStash[MAX_PLAYERS + 1]           // the ship he fetches is stashed as soon as it is here (arp_h9_ships_stash_space)
// A recall that was paid for, by the ship's number: "<fee> <the payer's key>", until the ship has left, or the recall is called off and the fee paid back.
// A ship that is recalled is never offered or charged a recall again (docs\ARP_SHIPS.txt, RECALL).
new Trie:g_RecallPaid
new Trie:g_RecallWhy                             // by the ship's number: why a recalled ship that is due has not left yet (RW_*)
new Trie:g_RecallTell                            // and when its owner may be told that again (unix time)
new Trie:g_RecallOwed                            // by the payer's key: a fee to pay back as soon as he is here
#define RECALL_RETRY 5       // seconds between the tries of a recalled ship that could not leave yet
#define RECALL_TELL 120      // its owner hears why it waits at once, then at most this often
enum
{
	RW_ABOARD = 1,           // somebody is aboard or beside it
	RW_LANDING,              // it is still landing, or waits for its bay's doors
	RW_BAY                   // the bay does not let it go yet
}
new g_DeedAsked[MAX_PLAYERS + 1]                 // the deed whose ship he had looked up last
new g_ListAt[MAX_PLAYERS + 1]
new g_ClaimAt[MAX_PLAYERS + 1]                   // when he is told of the ships he can claim
new bool:g_OwnBooks                              // the server's own ships have been read
new Array:g_PoolShip                             // central: numbers reserved for new ships and deeds
new Array:g_PoolDeed
new g_LastShip                                   // the last ones used
new g_LastDeed
new g_NumbersAt                                  // not asked for before then

// travelling (the last part of this file)
enum _:DEST
{
	D_MAP[32],
	D_TITLE[32],
	D_ADV,                   // an adventure: no ship lands there
	D_KINDS[256],            // the ships it loads
	D_NUM,
	D_BAY[SH_DBAYS],
	D_CLASS[SH_DBAYS],
	D_SIZE[SH_DBAYS * 3]
}

enum _:GUEST
{
	U_SHIP,
	U_MEMBER[40],            // as in a crew
	U_NAME[32],
	U_UNTIL                  // unix time
}

enum _:RIDER
{
	R_KEY[40],
	R_PLACE,                 // he was aboard: his place follows
	R_AT[5]                  // from the ship's origin to his feet, then where he looks
}

enum _:NETPORT
{
	N_ADDRESS[32],
	N_NAME[32],
	N_MAP[32],
	N_HUMANS,
	N_MAX,
	N_FREE                   // bays; -1: none of them takes this ship
}

// how a ship goes to another server
enum
{
	NET_LAND = 0,
	NET_DOWN,                // into its orbit, and everybody aboard goes down: the ship waits there
	NET_HOLD                 // into its orbit, with everybody aboard
}

new Array:g_Guests                               // GUEST: who has a pass to come aboard
new bool:g_AtTerm[MAX_PLAYERS + 1]               // his guest list was opened at the ship's terminal
new g_AtPad[MAX_PLAYERS + 1]                     // the transporter pad's console he last pressed E on (0: the terminal, or none)
new Array:g_Pads                                 // the consoles of the transporter pads of the ships that stand here: iuser2 the ship's number
new g_IShip[MAX_PLAYERS + 1]                     // the ship he was invited to, until he is asked
new g_IName[MAX_PLAYERS + 1][32]
new g_IBy[MAX_PLAYERS + 1][32]
new g_IEnd[MAX_PLAYERS + 1]
new bool:g_LeaveSaid                             // who is still aboard a ship that has left has been told how to follow
new bool:g_HostGo                                // this game's own player has been told to follow the ship
new bool:g_Relay                                 // this game is open to havoc9.org's relay
new g_RelayAt
new bool:g_RelaySaid
new g_FollowUntil                                // players who follow the player of this game are expected until then (ARP_H9Gate, h9web arpfollow.js)
new bool:g_Followed                              // the relay was opened for them: it stays while anybody besides the player of this game is here
new Array:g_Dests
new Array:g_Net[MAX_PLAYERS + 1]                 // NETPORT: the ports of other servers he was shown
new g_NetAsk[MAX_PLAYERS + 1]                    // not asked for again before then
new bool:g_FNet                                  // the ship that leaves goes to another server
new g_NetTo[32]                                  // its address
new g_NetName[32]
new g_NetWay
new g_BShip[MAX_PLAYERS + 1]                     // the ship the transporter takes him up to
new g_BAt[MAX_PLAYERS + 1]                       // when
new g_BWait[MAX_PLAYERS + 1]                     // after how many seconds
new Float:g_BFrom[MAX_PLAYERS + 1][3]
new bool:g_Pad                                   // ports.ini has a [transporter]
new Float:g_PadAt[3]
new Float:g_PadAngle
new bool:g_BeamSound
new bool:g_CutSound                              // the thrusters' cut-out sound is precached
new bool:g_ThrustSound                           // the engines' loop is precached for this plugin
new bool:g_TakeoffSound                          // the sound of a take-off is precached (arp_h9_ships_flight_sounds)
new bool:g_LandingSound                          // and the one of a landing
new g_MsgShake
new g_NetOut                                     // since when an answer is waited for
new g_NetNext
new g_NetTries
new g_NetCheck                                   // since when the list of our ships is waited for
new bool:g_NetSeen                               // it has come
new g_FEnt                                       // the ship has left in the books: what still stands here
new g_PortAt                                     // when the register is told of this map again
new g_MsgGo

// Join random (the terminal's "Join random adventure"): what havoc9.org said is open, and the server picked
new bool:g_RAsk[MAX_PLAYERS + 1]
new Array:g_ROpen[MAX_PLAYERS + 1]                // "address|name|map" of dedicated servers
new Array:g_ROwn[MAX_PLAYERS + 1]                 // and of games players run on their own PCs
new g_RAddr[MAX_PLAYERS + 1][32]
new g_RName[MAX_PLAYERS + 1][40]
new g_RMap[MAX_PLAYERS + 1][33]
new Array:g_Coming                               // the ships that bring people
new Array:g_ComeLeft                             // how many of them have not arrived yet, and until when they can
new Array:g_ComeEnd
new g_SShip[MAX_PLAYERS + 1]                     // the ship his character came here with, until he is aboard
new g_SRider[MAX_PLAYERS + 1][RIDER]
new g_SEnd[MAX_PLAYERS + 1]
new g_SNext[MAX_PLAYERS + 1]
new bool:g_SAsked[MAX_PLAYERS + 1]
new Array:g_Riders                               // who is still to be put aboard on this map
new g_TripFile[128]
new bool:g_Space                                 // this map is open space
new bool:g_Adv                                   // this map is an adventure
new bool:g_SpaceLeft                             // and the ship has left it: the game follows, and takes no other by itself
new g_Alive[MAX_PLAYERS + 1]                     // seconds he has been alive
new g_WakeAt[MAX_PLAYERS + 1]                    // when he is brought into play again (wake)
new g_MDest[MAX_PLAYERS + 1]
new g_MWay[MAX_PLAYERS + 1]                      // 0 to a port, 1 to an adventure, 2 towed to a port
new g_FShip                                      // the ship that is leaving, by number
new g_FPilot                                     // the user id of the player who asked for it
new g_FAt                                        // when it leaves (unix time)
new bool:g_XGo                                   // everybody leaves this map by an exit
new g_FGo                                        // since when the books are being written
new g_FLeft                                      // since when the map should change
new bool:g_FUp                                   // the ship is in space already, and everybody goes there
new bool:g_FTow
new g_FDest
new g_FTo[32]                                    // the next map
new g_FMap[32]                                   // where the ship is then
new g_FBay
new g_FOldMap[32]
new g_FOldBay
new g_FFuel
new g_FFee
new g_FCruise                                    // the cruise through open space ends then (unix time), 0: none
new g_CruiseLen                                  // and lasts so long
new bool:g_FPaid                                 // the trip's fuel was paid when the ship took off (a course flown on in open space)
new bool:g_FRandom                               // the trip is Join random's: over that adventure server at its end
new g_FRandAddr[32]
new g_FRandName[40]
new bool:g_FOverDown                             // the "trip" is the transporter down to the place the ship waits over
new g_FCourseKind                                // from a port of this game: COURSE_*, flown on once the ship is in open space
new g_FCourse[32]
// over a place it cannot land at, in this game's open space, after a cruise
new g_OverShip
new g_OverKind
new g_OverTo[32]
new g_OverName[40]
new g_OverHostAt                                 // the player whose game this is goes down then, after the others
// the course a take-off brought into open space (the trip file), until its pilot is aboard
new g_CShip
new g_CKind
new g_CTo[32]
new g_CPilot[36]
new g_CAddr[32]
new g_CName[40]
new g_CEnd
new g_CLeft                                      // a course the central books kept: the seconds its cruise still takes (arp_h9_ships_keep_course)
new bool:g_CPaid = true                          // and whether its fuel is paid
new g_FShorter                                   // the cruise of this trip takes only so many seconds, 0: arp_h9_ships_cruise
new g_AShip                                      // the ship that came to this map with people aboard; in open space, the one that is placed
new g_AEnd
new bool:g_ASaid
new g_Slow                                       // seconds the engines of the ship that has just come still run
new g_SlowShip
new g_SlowAt
new g_StarEnt[SH_STARS]                          // open space: the streaks that pass by outside, how bright the map has them, and how bright they are now
new Float:g_StarFull[SH_STARS]
new g_StarNum
new g_StarNow
new g_StarTo
new g_NoShip                                     // since when the host is in open space with no ship there

// the menu being built
new g_MText[1024]
new g_MLen
new g_MKeys
new g_MRow
new bool:g_MWeb                                  // a row of this menu is dim because the player is in the browser game
new const g_MName[] = "ARP_H9Ships"

enum
{
	A_NONE = 0,
	A_EXIT,
	A_PREV,
	A_NEXT,
	A_PICK,
	A_PORT,
	A_SHOP,
	A_SHIPS,
	A_SHIP,
	A_BUY,
	A_RENAME,
	A_TRANSFER,
	A_TO_ME,
	A_TO_TEXT,
	A_TO_YES,
	A_CREW,
	A_CREW_HERE,
	A_CREW_TEXT,
	A_CREW_FAC,
	A_RIGHT,
	A_CREW_OFF,
	A_OUT,
	A_NOWAIT,
	A_STASH,
	A_CLEAR,
	A_RECALL,
	A_RECALL_YES,
	A_FETCH,
	A_DEED,
	A_DEED_YES,
	A_SCUTTLE,
	A_FUEL,
	A_TANK,
	A_BOX,
	A_BOX_TAKE,
	A_BOX_PUT,
	A_FLY,
	A_FLY_LIST,
	A_FLY_SPACE,
	A_FLY_YES,
	A_FLY_STOP,
	A_UP_YES,
	A_NET,
	A_NET_YES,
	A_NET_SPACE,
	A_NET_SPACE_YES,
	A_NET_HOLD,
	A_NET_DOWN,
	A_DOWN,
	A_DOWN_YES,
	A_BEAM,
	A_GUESTS,
	A_GUEST_HERE,
	A_GUEST_TEXT,
	A_GUESTS_OFF,
	A_GUESTS_OFF_YES,
	A_JOIN,
	A_CLAIM,
	A_CLAIM_YES,
	A_FIT,
	A_QUIET,
	A_INSPECT,
	A_SEIZE,
	A_IMPOUND,
	A_RELEASE,
	A_FAROFF,
	A_FAROFF_YES,
	A_FLY_RANDOM,
	A_RANDOM_YES,
	A_OVER_DOWN,
	A_OVER_DOWN_YES,
	A_FAR_STASH,
	A_SUIT_BUY,
	A_PAD,
	A_BUYS,
	A_QTY,
	A_GEAR,
	A_SOFT_BUY
}

// what menu_qty asks how many of
enum
{
	Q_FUEL = 1,
	Q_TANK,
	Q_CELLS
}

enum
{
	L_KINDS = 1,
	L_SHIPS,
	L_TO,
	L_CREW,
	L_HIRE,
	L_TAKE,
	L_PUT,
	L_DEST,
	L_SPACE,
	L_NET,
	L_GUESTS,
	L_INVITE,
	L_FIT,
	L_INSPECT,
	L_FAROFF
}

new g_Trans                                      // the item of a smuggler's transponder
new g_LawSaid[MAX_PLAYERS + 1]                   // the ship whose crew knows that he inspects it

// ---------------------------------------------------------------------------------------------------------------------- the plugin

public plugin_natives()
{
	set_native_filter("sh_native_filter")
	register_library("arp_h9ships")
	register_native("ARP_ShipRight","_ARP_ShipRight")
	register_native("ARP_ShipName","_ARP_ShipName")
}

// h9_presence's natives: without it nobody has an account here, and keys and xashids are all there is. ARP_Inventory's: without it a ship has no hold.
public sh_native_filter(const name[],index,trap)
{
	#pragma unused index

	if(!trap && (equal(name,"h9p_",4) || equal(name,"ARP_Box",7)))
		return PLUGIN_HANDLED

	return PLUGIN_CONTINUE
}

// Open space has its quiet air everywhere on the map (arp_h9_ships_ambience: its volume in percent, 0 none). It is an ambient sound
// given out while the map loads, so every game that joins later hears it too, looped by the sound's own cue point.
ambience_make()
{
	new map[32],vol = h9_cfg_num("arp_h9_ships_ambience",0)
	get_mapname(map,charsmax(map))
	if(vol <= 0 || !equali(map,SH_SPACE) || !file_exists("sound/" + AMB_SOUND,true))
		return
	precache_sound(AMB_SOUND)
	new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
	if(!ent)
		return
	set_pev(ent,pev_classname,"arp_space_ambience")
	engfunc(EngFunc_EmitAmbientSound,ent,Float:{0.0,0.0,0.0},AMB_SOUND,floatclamp(float(vol) / 100.0,0.01,1.0),ATTN_NONE,SND_SPAWNING,PITCH_NORM)
}

public plugin_precache()
{
	arpvgui_precache()

	if(!h9_cfg_num("arp_h9_ships",1))
		return

	ports_load()
	precache_sound(NO_SOUND)
	g_BeamSound = file_exists("sound/" + BEAM_SOUND,true) != 0
	if(g_BeamSound)
		precache_sound(BEAM_SOUND)
	if(h9_cfg_num("arp_h9_ships_cruise",0) > 0 && file_exists("sound/" + CUT_SOUND,true))
	{
		precache_sound(CUT_SOUND)
		g_CutSound = true
	}
	if((h9_cfg_num("arp_h9_ships_sound_reach",0) > 0 || h9_cfg_num("arp_h9_ships_shake",100) < 100) && file_exists("sound/" + THRUST_SOUND,true))
	{
		precache_sound(THRUST_SOUND)
		g_ThrustSound = true
	}
	if(h9_cfg_num("arp_h9_ships_flight_sounds",0) > 0)
	{
		g_TakeoffSound = file_exists("sound/" + TAKEOFF_SOUND,true) != 0
		if(g_TakeoffSound)
			precache_sound(TAKEOFF_SOUND)
		g_LandingSound = file_exists("sound/" + LANDING_SOUND,true) != 0
		if(g_LandingSound)
			precache_sound(LANDING_SOUND)
	}
	ambience_make()
	for(new p;p < g_PNum;p++)
		if(g_PModel[p][0])
		{
			if(file_exists(g_PModel[p],true))
				precache_model(g_PModel[p])
			else
			{
				log_amx("[ARP] ships: ports.ini: %s is not there: %s is a place to use, with no body",g_PModel[p],g_PName[p])
				g_PModel[p][0] = 0
			}
		}
}

// Before any plugin's ARP_Init: ARP_NPCs looks up there what the salesmen of npcs.ini trade in
public ARP_RegisterItems()
{
	if(!h9_cfg_num("arp_h9_ships",1))
		return

	g_Fuel = ARP_RegisterItem("Ship Fuel","_Fuel","A canister of fuel for a ship. Load it at the fuel port.",0)
	if(h9_cfg_num("arp_h9_ships_smuggle",1))
		g_Trans = ARP_RegisterItem("Smuggler's Transponder","_Transponder","Hides a ship's landings and departures. The Dock Master of a spaceport installs it. Highly illegal.",1)
	g_Scrap = ARP_RegisterItem("Ship Scrap","_Scrap","Metal and parts cut out of a scuttled ship",0)
}

public ARP_Init()
{
	ARP_RegisterPlugin("Ships",ARP_VERSION,"H9","Ships that players own, with docks, crew and cargo")

	p_On = register_cvar("arp_h9_ships","1")
	p_RecallFee = register_cvar("arp_h9_ships_recall_fee","5000")
	p_RecallWait = register_cvar("arp_h9_ships_recall_wait","180")
	p_AutoStash = register_cvar("arp_h9_ships_autostash","30")
	p_Room = register_cvar("arp_h9_ships_room_wait","300")
	p_DeedFee = register_cvar("arp_h9_ships_deed_fee","5000")
	p_ScuttlePay = register_cvar("arp_h9_ships_scuttle","1")
	p_ScuttleShare = register_cvar("arp_h9_ships_scuttle_pct","10")
	p_ScuttleScrap = register_cvar("arp_h9_ships_scuttle_scrap","20")
	p_Clear = register_cvar("arp_h9_ships_clear","10")
	p_Flight = register_cvar("arp_h9_ships_flight","12")
	p_Announce = register_cvar("arp_h9_ships_announce","1")
	p_Near = register_cvar("arp_h9_ships_near","3000")
	p_FuelPrice = register_cvar("arp_h9_ships_fuel_price","250")
	p_FuelUnit = register_cvar("arp_h9_ships_fuel_unit","10")
	p_LaserPrice = register_cvar("arp_h9_ships_laser_price","15000")
	p_CellPrice = register_cvar("arp_h9_ships_cells_price","750")
	p_Travel = register_cvar("arp_h9_ships_travel","1")
	p_TripFuel = register_cvar("arp_h9_ships_trip_fuel","20")
	// the fuel of a trip to open space alone (no course on from there), as landing from orbit takes none; -1: what any trip takes
	p_SpaceFuel = register_cvar("arp_h9_ships_space_fuel","-1")
	p_TripWait = register_cvar("arp_h9_ships_trip_wait","10")
	p_Return = register_cvar("arp_h9_ships_return","30")
	p_Cruise = register_cvar("arp_h9_ships_cruise","0")
	register_cvar("arp_h9_ships_ambience","0")
	// 1: a take-off and a landing that fly play their sound once (read when the map loads)
	register_cvar("arp_h9_ships_flight_sounds","0")
	p_Smuggle = register_cvar("arp_h9_ships_smuggle","1")
	p_Impound = register_cvar("arp_h9_ships_impound","25000")
	p_Reach = register_cvar("arp_h9_ships_sound_reach","0")
	p_Shake = register_cvar("arp_h9_ships_shake","100")
	// 1: a landing comes down through the sky and a take-off goes up into it, where the bay is under the sky (the game DLL reads it)
	register_cvar("arp_h9_ships_from_sky","0")
	register_cvar("arp_h9_ships_ramp","0") // the game DLL reads it: seconds the ramp of a ship that has come down takes to slide out of its hull, 0 at once
	p_StashSpace = register_cvar("arp_h9_ships_stash_space","0")
	p_OwnGame = register_cvar("arp_h9_ships_own_game","0")
	p_KeepCourse = register_cvar("arp_h9_ships_keep_course","0")
	register_cvar("arp_h9_ships_password","0")
	ship_password()

	// arp.cfg is executed only after this: the switch is read from the file
	if(!h9_cfg_num("arp_h9_ships",1))
		return

	get_mapname(g_Map,charsmax(g_Map))
	kinds_load()

	for(new k;k < g_KNum;k++)
		if(g_KCrateModel[k][0])
		{
			if(file_exists(g_KCrateModel[k],true))
				precache_model(g_KCrateModel[k])
			else
			{
				log_amx("[ARP] ships: ships.ini: [%s]: %s is not there: its crates have no model",g_KName[k],g_KCrateModel[k])
				g_KCrateModel[k][0] = 0
			}
		}

	g_Ships = ArrayCreate(SHIP)
	g_RecallPaid = TrieCreate()
	g_RecallWhy = TrieCreate()
	g_RecallTell = TrieCreate()
	g_RecallOwed = TrieCreate()
	g_Crew = ArrayCreate(CREW)
	g_Cargo = ArrayCreate(CARGO)
	g_SBenches = ArrayCreate(SBENCH)
	g_Boxes = ArrayCreate()
	g_Pads = ArrayCreate()

	g_Books = h9_cfg_num("arp_h9_central",1) && is_plugin_loaded("ARP_H9Central.amxx",true) >= 0 ? BOOKS_WAIT : BOOKS_LOCAL
	// its own are read in any case: if they turn out to count, their deeds must be items before the first player is loaded
	g_OwnBooks = books_local()
	if(!g_OwnBooks && g_Books == BOOKS_LOCAL)
		return

	ARP_RegisterEvent("Player_Ready","EventReady")
	ARP_RegisterEvent("Player_Save","EventSave")
	ARP_RegisterEvent("Menu_Display","EventMenu")
	new map[8]
	get_mapname(map,charsmax(map))
	g_Adv = equali(map,"adv_",4) != 0
	trip_init()

	g_Up = true
}

// The books of this server's own database
bool:books_local()
{
	new Handle:conn
	if(!st_ships(conn))
	{
		log_amx("[ARP] ships: there are no ships on this server: %s",g_StErr)
		return false
	}

	new bool:read = st_load(conn) && cargo_load(conn)
	SQL_FreeHandle(conn)
	if(!read)
	{
		log_amx("[ARP] ships: the ships could not be read, so there are none until the next map: %s",g_StErr)
		return false
	}

	for(new i,num = ArraySize(g_Ships);i < num;i++)
	{
		new sh[SHIP]
		ArrayGetArray(g_Ships,i,sh)
		sh[S_KIND] = kind_find(sh[S_KINDNAME])
		sh[S_ITEM] = deed_register(sh[S_DEED])
		ArraySetArray(g_Ships,i,sh)
		if(sh[S_KIND] < 0)
			log_amx("[ARP] ships: ships.ini has no kind ^"%s^": ship %d (%s) stays where it is",sh[S_KINDNAME],sh[S_NUM],sh[S_NAME])
	}
	g_DeedItem = deed_register(g_NextDeed)

	return true
}

public plugin_init()
{
	arpvgui_init("arpship")

	if(!g_Up)
		return

	g_Presence = LibraryExists("h9_presence",LibType_Library) ? true : false
	g_HaveBox = LibraryExists("arp_inventory",LibType_Library) ? true : false
	if(!g_HaveBox)
		log_amx("[ARP] ships: ARP_Inventory is not loaded: holds and crates stay shut")

	st_order()

	register_menucmd(register_menuid(g_MName),1023,"MenuKey")
	register_clcmd("arp_ship_name","CmdText")
	register_clcmd("arp_ship_to","CmdText")
	register_clcmd("arp_ship_crew","CmdText")
	register_clcmd("arp_ship_guest","CmdText")
	register_clcmd("arp_ship_scuttle","CmdText")
	register_srvcmd("arp_h9_ships_list","CmdList")
	g_MsgGo = engfunc(EngFunc_RegUserMsg,"H9Go",-1)
	g_MsgShake = get_user_msgid("ScreenShake")
	for(new r = 1;r <= MAX_PLAYERS;r++)
	{
		g_ROpen[r] = ArrayCreate(112)
		g_ROwn[r] = ArrayCreate(112)
	}

	register_touch("func_door","player","TouchDoor")
	register_touch("func_door_rotating","player","TouchDoor")

	for(new p;p < g_PNum;p++)
	{
		g_PEnt[p] = ARP_RegisterNpc(g_PName[p],g_POrigin[p],g_PAngle[p],g_PModel[p],"_Port",g_PModel[p][0] ? 0 : 1)
		if(g_PModel[p][0] && pev_valid(g_PEnt[p]))
		{
			set_pev(g_PEnt[p],pev_fuser4,PORT_REACH)   // ARP_Core: the use key reaches him over a counter
			// the facing that ports.ini gives
			new Float:angles[3]
			angles[1] = g_PAngle[p]
			set_pev(g_PEnt[p],pev_angles,angles)
		}
	}

	// the docks are all there, and nobody is on the map yet
	set_task(0.5,"sh_place",SH_TASK)
	set_task(2.0,"TripScan",SH_TASK + 2)
	set_task(1.0,"sh_tick",SH_TASK + 1,_,_,"b")
	set_task(0.2,"ArriveFast",SH_TASK + 4,_,_,"b")
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	remove_task(SH_TASK)
	remove_task(SH_TASK + 1)
	remove_task(SH_TASK + 2)
	pause("d")
}

public client_putinserver(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return

	st_gone(id)
	g_Acct[id] = 0
	g_Authid[id][0] = 0
	g_Ask[id] = A_NONE
	g_MShip[id] = 0
	g_MPort[id] = -1
	g_MBox[id] = 0
	g_IShip[id] = 0
	g_BShip[id] = 0
	g_AtTerm[id] = false
	g_AtPad[id] = 0
	g_CentralAt[id] = 0
	g_Ready[id] = false
	central_forget(id)
	arrayset(g_MAct[id],A_NONE,10)
}

// ARP has loaded him
public EventReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return PLUGIN_CONTINUE

	// a central character comes from ARP_H9Central instead (H9Ships_Ready)
	g_Ready[id] = true
	if(g_Books == BOOKS_LOCAL)
		player_local(id)

	return PLUGIN_CONTINUE
}

player_local(id)
{
	st_loaded(id)
	// the books may name a player's authid: that is the player's first character, and none of the others (ARP_H9Chars)
	if(equal(g_StKey[id],"CH_",3))
		g_Authid[id][0] = 0
	else
		get_user_authid(id,g_Authid[id],35)
	g_Acct[id] = 0
	sh_account(id)
	if(!g_Acct[id])
		st_person(id,0,"")
}

public EventSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[0] >= 1 && Data[0] <= MAX_PLAYERS)
		st_saving(Data[0])

	return PLUGIN_CONTINUE
}

// His HAVOC 9 account, once it is proven: a ship or a place in a crew that was given to the account is his
sh_account(id)
{
	if(g_StCentral || g_Acct[id] || !g_Presence || !g_StKnown[id])
		return

	g_Acct[id] = h9p_account(id)
	if(!g_Acct[id])
		return

	new name[64],acct[40]
	h9p_account_name(id,name,charsmax(name))
	st_person(id,g_Acct[id],name)

	formatex(acct,charsmax(acct),"acct:%d",g_Acct[id])
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		new sh[SHIP]
		ArrayGetArray(g_Ships,i,sh)
		if(sh[S_STATE] == STATE_GONE || !equal(sh[S_OWNER],acct))
			continue

		copy(sh[S_OWNER],charsmax(sh[S_OWNER]),g_StKey[id])
		get_user_name(id,sh[S_OWNERNAME],charsmax(sh[S_OWNERNAME]))
		clean_text(sh[S_OWNERNAME])
		ArraySetArray(g_Ships,i,sh)
		st_begin()
		st_ship(i)
		st_commit()
	}
}

// ---------------------------------------------------------------------------------------------------------------------- small things

// Text that goes into a client's print or menu: the game reads % in a print as a format, and \ in a menu as a colour
clean_text(text[])
{
	for(new i;text[i];i++)
		if(text[i] == '%' || text[i] == '\' || text[i] == '"' || text[i] == '|' || (text[i] > 0 && text[i] < 32))
			text[i] = '?'
}

// He may not use that: a buzz, heard at the thing's side of him too, at most once in half a second
no_sound(id)
{
	static Float:last[MAX_PLAYERS + 1]
	new Float:now = get_gametime()
	if(id < 1 || id > MAX_PLAYERS || !is_user_alive(id) || (now >= last[id] && now - last[id] < 0.5))
		return
	last[id] = now
	emit_sound(id,CHAN_ITEM,NO_SOUND,0.7,ATTN_STATIC,0,PITCH_NORM)
}

say(id,const fmt[],any:...)
{
	static text[192]
	new len = copy(text,charsmax(text),"[ARP] ")
	vformat(text[len],charsmax(text) - len,fmt,3)
	for(new i;text[i];i++)
		if(text[i] == '%')
			text[i] = '?'
	client_print(id,print_chat,"%s",text)
}

// A name for a ship as typed: letters, digits and a few signs, 3 to 24 characters. False: it is not one.
bool:ship_name_ok(const typed[],out[],len)
{
	new n,bool:space
	for(new i;typed[i];i++)
	{
		new c = typed[i]
		if((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == 39 || c == '.' || c == '&')
		{
			if(space && n && n < len)
				out[n++] = ' '
			space = false
			if(n >= len)
				return false
			out[n++] = c
		}
		else if(c == ' ')
			space = true
		else
			return false
	}
	out[n] = 0

	return n >= 3 && n <= 24
}

ship_find(num)
{
	if(num < 1 || !g_Up)
		return -1

	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
		if(ArrayGetCell(g_Ships,i,S_NUM) == num && ArrayGetCell(g_Ships,i,S_STATE) != STATE_GONE)
			return i

	return -1
}

kind_find(const name[])
{
	for(new k;k < g_KNum;k++)
		if(equali(g_KName[k],name))
			return k

	return -1
}

player_by_key(const key[])
{
	if(key[0])
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(g_StKnown[id] && is_user_connected(id) && same_person(id,key))
				return id

	return 0
}

// The name the books have for him: with central characters that of the one he plays
who_name(id,out[],len)
{
	if(g_StCentral)
		copy(out,len,g_CharName[id])
	else
		get_user_name(id,out,len)
}

// Whether a name in the books (a character key, an authid, or acct:<n>) is this player
bool:same_person(id,const key[])
{
	if(!g_StKnown[id] || !key[0])
		return false

	if(g_StCentral)
		return equal(key,g_StKey[id]) || equal(key,g_AcctKey[id])

	if(equali(key,"acct:",5))
		return g_Acct[id] > 0 && str_to_num(key[5]) == g_Acct[id]

	return equali(key,g_StKey[id]) || (g_Authid[id][0] && equali(key,g_Authid[id]))
}

// Whether an entry of a crew is about him: himself, or his faction while his rank may use its ships
bool:same_member(id,const member[])
{
	if(!equali(member,"fac:",4))
		return same_person(id,member)

	new f = str_to_num(member[4])
	return f > 0 && g_StKnown[id] && is_user_connected(id) && ARP_H9_FactionOf(id) == f && (ARP_H9_FactionRights(id) & FACTION_SHIPS)
}

// A ship in a list: its name, with the number of its deed when another ship there has the same name
ship_label(id,const sh[SHIP],out[],len)
{
	copy(out,len,sh[S_NAME])

	new o[SHIP]
	for(new n;n < g_LNum[id];n++)
	{
		if(g_L[id][n] == sh[S_NUM])
			continue
		new i = ship_find(g_L[id][n])
		if(i < 0)
			continue
		ArrayGetArray(g_Ships,i,o)
		if(equali(o[S_NAME],sh[S_NAME]))
		{
			formatex(out,len,"%s (%s-%04d)",sh[S_NAME],g_Tag,sh[S_DEED])
			return
		}
	}
}

// The name of an entry: a faction's is its title of today
crew_name(const cr[CREW],out[],len)
{
	if(!equali(cr[C_MEMBER],"fac:",4) || !ARP_H9_FactionTitle(str_to_num(cr[C_MEMBER][4]),out,len))
		copy(out,len,cr[C_NAME])
	clean_text(out)
}

// How many ships belong to the character with this key (callfunc, ARP_H9Chars)
public H9Ships_OfKey(const key[])
{
	new sh[SHIP],num
	for(new i = g_Ships ? ArraySize(g_Ships) - 1 : -1;i >= 0;i--)
	{
		ArrayGetArray(g_Ships,i,sh)
		if(sh[S_STATE] != STATE_GONE && equali(sh[S_OWNER],key))
			num++
	}
	return num
}

bool:is_owner(id,const sh[SHIP])
	return same_person(id,sh[S_OWNER])

bool:has_deed(id,const sh[SHIP])
	return g_StKnown[id] && sh[S_ITEM] && ARP_GetUserItemNum(id,sh[S_ITEM]) > 0

rights_of(id,const sh[SHIP])
	return crew_rights(id,sh) | (guest_has(id,sh[S_NUM]) || squad_guest(id,sh) ? RIGHT_BOARD | RIGHT_CARGO : 0)

// In the same squad as the ship's owner (ARP_H9Tags): a guest, as with a pass. The crew are on the deed
bool:squad_guest(id,const sh[SHIP])
{
	if(!sh[S_OWNER][0] || id < 1 || id > MAX_PLAYERS || is_plugin_loaded("ARP_H9Tags.amxx",true) < 0 || callfunc_begin("H9Tags_InSquad","ARP_H9Tags.amxx") != 1)
		return false
	callfunc_push_int(id)
	callfunc_push_str(sh[S_OWNER],false)
	return callfunc_end() > 0
}

// Without what a guest pass gives him
crew_rights(id,const sh[SHIP])
{
	if(is_owner(id,sh))
		return RIGHT_ALL

	new rights
	for(new c = ArraySize(g_Crew) - 1;c >= 0;c--)
	{
		if(ArrayGetCell(g_Crew,c,C_SHIP) != sh[S_NUM])
			continue
		new cr[CREW]
		ArrayGetArray(g_Crew,c,cr)
		if(same_member(id,cr[C_MEMBER]))
			rights |= cr[C_RIGHTS]
	}

	return rights
}

crew_find(ship,const member[])
{
	for(new c = ArraySize(g_Crew) - 1;c >= 0;c--)
	{
		if(ArrayGetCell(g_Crew,c,C_SHIP) != ship)
			continue
		new cr[CREW]
		ArrayGetArray(g_Crew,c,cr)
		if(equali(cr[C_MEMBER],member))
			return c
	}

	return -1
}

// What a payment of amount leaves him: the bank account first, then the wallet. False: he has not got it.
bool:can_pay(id,amount,&bank,&wallet)
{
	bank = ARP_GetUserBank(id)
	wallet = ARP_GetUserWallet(id)

	if(amount < 0 || max(bank,0) + max(wallet,0) < amount || max(bank,0) + max(wallet,0) < 0)
		return false

	new part = min(max(bank,0),amount)
	bank -= part
	wallet -= amount - part

	return true
}

set_money(id,bank,wallet)
{
	ARP_SetUserBank(id,bank)
	ARP_SetUserWallet(id,wallet)
}

// A command of the game DLL: its answer is one word and then the details
ship_cmd(answer[],len,const fmt[],any:...)
{
	new cmd[160]
	vformat(cmd,charsmax(cmd),fmt,4)
	set_cvar_string("h9_ship_answer","")
	server_cmd("%s",cmd)
	server_exec()
	get_cvar_string("h9_ship_answer",answer,len)
}

// The ship with this number on the map: parked, landing or taking off
ship_entity(num)
{
	new e = -1
	while((e = find_ent_by_class(e,"info_h9_subbsp")))
		if(pev(e,pev_iuser1) == num)
			return e

	return 0
}

// Whether somebody alive is inside the ship's bounds; his index
aboard(ent)
{
	if(!ent || !pev_valid(ent))
		return 0

	new Float:lo[3],Float:hi[3]
	pev(ent,pev_absmin,lo)
	pev(ent,pev_absmax,hi)

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_alive(id) && inside(id,lo,hi))
			return id

	return 0
}

// Whether its crew uses the ship: one of them is alive in it, or on the way here with it. In open space everybody in the game is.
bool:crew_uses(const sh[SHIP])
{
	if(sh[S_STATE] != STATE_DOCKED || sh[S_AWAY])
		return false
	if(g_Space && in_space(sh))
		return get_playersnum() > 0
	if(net_due(sh[S_NUM]))
		return true
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_SShip[id] == sh[S_NUM] && is_user_connected(id))
			return true
	if(!sh[S_ENT] || !pev_valid(sh[S_ENT]))
		return false

	new Float:lo[3],Float:hi[3]
	pev(sh[S_ENT],pev_absmin,lo)
	pev(sh[S_ENT],pev_absmax,hi)
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_alive(id) && g_StKnown[id] && inside(id,lo,hi) && crew_rights(id,sh))
			return true

	return false
}

// The crew hears who needs a pickup, and where
pickup_tell(i,const who[],const where[])
{
	new sh[SHIP],now = get_systime()
	ArrayGetArray(g_Ships,i,sh)
	if(now < sh[S_CALLED])
		return

	ArraySetCell(g_Ships,i,now + 120,S_CALLED)
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!g_StKnown[id] || !is_user_connected(id) || !rights_of(id,sh))
			continue
		client_print(id,h9vgui_supported(id) && h9_look_on(id) ? print_console : print_chat,"[ARP] %s needs a pickup at %s.",who[0] ? who : "Your crew",where)
		say(id,"%s stays with you. It goes there by itself once its crew has left it.",sh[S_NAME])
		h9vgui_center(id,"ship.say",255,200,120,5.0,"%s needs a pickup^n%s",who[0] ? who : "Your crew",where)
	}
}

// whether he pilots a mech (ARP_H9Mech's H9Mech_Piloting; false without that plugin)
bool:mech_piloting(id)
{
	if(callfunc_begin("H9Mech_Piloting","ARP_H9Mech.amxx") != 1)
		return false
	callfunc_push_int(id)
	return callfunc_end() == 1
}

// what keeps a ship from leaving with a mech (ARP_H9Mech) aboard: 1 a pilot in his mech (who), 2 a mech standing in it, 0 none
mech_aboard(const Float:lo[3],const Float:hi[3],&who)
{
	who = 0
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_alive(id) && inside(id,lo,hi) && mech_piloting(id))
		{
			who = id
			return 1
		}
	new ent = -1,Float:o[3]
	while((ent = engfunc(EngFunc_FindEntityByString,ent,"classname","arp_h9_mech")) > 0)
	{
		pev(ent,pev_origin,o)
		if(o[0] >= lo[0] && o[0] <= hi[0] && o[1] >= lo[1] && o[1] <= hi[1] && o[2] >= lo[2] && o[2] <= hi[2])
			return 2
	}
	return 0
}

new Float:g_MechSaid[MAX_PLAYERS + 1]             // when a mech's pilot who keeps a ship in its bay was last told so

// h9_ship_launch for the ship in this bay (ent: its entity, name: what it is called). A ship goes only empty (h9_subbsp.cpp): a mech's pilot aboard keeps it,
// as anybody aboard does ("blocked"), and is told what mech_aboard tells him before a trip. A mech that stands on its deck is no player and would be left where
// the deck was: as the ship goes it is set down on the pad of its bay, else at a spawn point, with all it has (ARP_H9Mech, H9Mech_ShipGoes; docs\ARP_MECH.txt, 8c).
launch_cmd(answer[],len,ent,bay,seconds,const name[])
{
	new Float:lo[3],Float:hi[3],bool:have = ent > 0 && pev_valid(ent)
	if(have)
	{
		pev(ent,pev_absmin,lo)
		pev(ent,pev_absmax,hi)
	}
	ship_cmd(answer,len,"h9_ship_launch %d %d",bay,seconds)
	if(!have)
		return
	if(equal(answer,"blocked",7))
	{
		new who,Float:now = get_gametime()
		if(mech_aboard(lo,hi,who) == 1 && who && now >= g_MechSaid[who])
		{
			g_MechSaid[who] = now + 30.0
			say(who,"%s does not leave with a mech aboard. Climb out, pack your mech up and leave the ship.",name)
		}
		return
	}
	if(!equal(answer,"ok",2) || callfunc_begin("H9Mech_ShipGoes","ARP_H9Mech.amxx") != 1)
		return
	new b = bay_index(bay)
	for(new k;k < 3;k++)
		callfunc_push_float(lo[k])
	for(new k;k < 3;k++)
		callfunc_push_float(hi[k])
	callfunc_push_int(ent)
	callfunc_push_int(b >= 0 ? g_BEnt[b] : 0)
	callfunc_push_int(bay)
	callfunc_push_str(name,false)
	callfunc_end()
}

bool:inside(id,const Float:lo[3],const Float:hi[3])
{
	new Float:a[3],Float:b[3]
	pev(id,pev_absmin,a)
	pev(id,pev_absmax,b)

	return a[0] <= hi[0] && b[0] >= lo[0] && a[1] <= hi[1] && b[1] >= lo[1] && a[2] <= hi[2] && b[2] >= lo[2]
}

bay_index(bay)
{
	for(new b;b < g_BNum;b++)
		if(g_BBay[b] == bay)
			return b

	return -1
}

bool:in_list(const list[],const word[])
{
	if(!list[0] || equali(list,"all"))
		return true

	new rest[256],part[64]
	copy(rest,charsmax(rest),list)
	while(rest[0])
	{
		strtok(rest,part,charsmax(part),rest,charsmax(rest),',')
		trim(part)
		trim(rest)
		if(equali(part,word))
			return true
	}

	return false
}

bool:port_reaches(port,bay)
{
	new word[8]
	num_to_str(bay,word,charsmax(word))

	return port >= 0 && port < g_PNum && in_list(g_PBays[port],word)
}

// He still stands at the NPC his menu came from, and it does this
bool:at_port(id,does)
{
	new p = g_MPort[id]
	if(p < 0 || p >= g_PNum || !pev_valid(g_PEnt[p]) || !(g_PDoes[p] & does) || !is_user_alive(id))
		return false

	if(!get_pcvar_num(p_On))
	{
		say(id,"The spaceport is closed.")
		return false
	}

	if(g_PModel[p][0] && entity_range(id,g_PEnt[p]) <= PORT_REACH)
		return true

	return ARP_NpcDistance(id,g_PEnt[p]) ? true : false
}

// What happens to ships that everybody is told: arp_h9_ships_announce 0 nobody, 1 everybody, 2 the people near a port or a bay
announce(const fmt[],any:...)
{
	static text[180]
	vformat(text,charsmax(text),fmt,2)

	new mode = get_pcvar_num(p_Announce)
	if(mode < 1)
		return

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id) && (mode == 1 || near_port(id)))
			say(id,"%s",text)
}

// A departure, told to those who are not aboard it (the people aboard see the countdown's bar, trip_leave): as ship_news, without them
ship_news_away(const sh[SHIP],const fmt[],any:...)
{
	static text[180]
	vformat(text,charsmax(text),fmt,3)
	new Float:lo[3],Float:hi[3],bool:here = sh[S_ENT] && pev_valid(sh[S_ENT])
	if(here)
	{
		pev(sh[S_ENT],pev_absmin,lo)
		pev(sh[S_ENT],pev_absmax,hi)
	}
	new mode = get_pcvar_num(p_Announce),bool:quiet = law_quiet(sh)
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id) || is_user_bot(id) || (here && is_user_alive(id) && inside(id,lo,hi)))
			continue
		if(quiet ? (g_StKnown[id] && rights_of(id,sh)) : (mode == 1 || (mode > 1 && near_port(id))))
			say(id,"%s",text)
	}
}

// What a ship does. With a transponder switched on only its crew and the people aboard are told
ship_news(const sh[SHIP],const fmt[],any:...)
{
	static text[180]
	vformat(text,charsmax(text),fmt,3)
	if(!law_quiet(sh))
	{
		announce("%s",text)
		return
	}

	new Float:lo[3],Float:hi[3],bool:here = sh[S_ENT] && pev_valid(sh[S_ENT])
	if(here)
	{
		pev(sh[S_ENT],pev_absmin,lo)
		pev(sh[S_ENT],pev_absmax,hi)
	}
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id) && ((g_StKnown[id] && rights_of(id,sh)) || (here && is_user_alive(id) && inside(id,lo,hi))))
			say(id,"%s",text)
}

bool:near_port(id)
{
	new Float:far = get_pcvar_float(p_Near)
	for(new p;p < g_PNum;p++)
		if(pev_valid(g_PEnt[p]) && entity_range(id,g_PEnt[p]) <= far)
			return true
	for(new b;b < g_BNum;b++)
		if(pev_valid(g_BEnt[b]) && entity_range(id,g_BEnt[b]) <= far)
			return true

	return false
}

// ---------------------------------------------------------------------------------------------------------------------- the files

// The next line "key = value" or "[section]" of an ini file: 1 a section (its name in key), 2 a key, 0 the end
ini_next(file,key[],klen,value[],vlen)
{
	static line[512]
	while(!feof(file))
	{
		line[0] = 0
		fgets(file,line,charsmax(line))
		trim(line)
		if(!line[0] || line[0] == ';' || line[0] == '#' || (line[0] == '/' && line[1] == '/'))
			continue

		if(line[0] == '[')
		{
			new end = contain(line,"]")
			if(end > 1)
				line[end] = 0
			copy(key,klen,line[1])
			trim(key)
			return 1
		}

		new pos = contain(line,"=")
		if(pos < 1)
			continue
		copy(value,vlen,line[pos + 1])
		trim(value)
		line[pos] = 0
		copy(key,klen,line)
		trim(key)
		return 2
	}

	return 0
}

ini_class(const value[])
{
	switch(value[0])
	{
		case 's','S': return 1
		case 'm','M': return 2
		case 'l','L': return 3
		case 'x','X': return 4
	}

	return 0
}

ini_vector(const value[],Float:out[3])
{
	new part[3][16]
	parse(value,part[0],15,part[1],15,part[2],15)
	for(new i;i < 3;i++)
		out[i] = str_to_float(part[i])
}

kinds_load()
{
	new file = ARP_FileOpen("ships.ini","r")
	if(!file)
	{
		log_amx("[ARP] ships: configs/arp/ships.ini is not there: there is no ship to sell")
		return
	}

	new key[64],value[256],k = -1,what
	while((what = ini_next(file,key,charsmax(key),value,charsmax(value))))
	{
		if(what == 1)
		{
			k = -1
			if(g_KNum >= SH_KINDS)
				log_amx("[ARP] ships: ships.ini has more than %d kinds: [%s] is left out",SH_KINDS,key)
			else if(strlen(key) > charsmax(g_KName[]) || !key[0] || kind_find(key) != -1)
				log_amx("[ARP] ships: ships.ini: [%s] is empty, longer than %d characters or there twice: it is left out",key,charsmax(g_KName[]))
			else
			{
				k = g_KNum++
				copy(g_KName[k],charsmax(g_KName[]),key)
				g_KSell[k] = 1
				g_KTank[k] = 100
				g_KHold[k] = 32
				g_KCrate[k] = 16
			}
			continue
		}
		if(k < 0)
			continue

		if(equali(key,"bsp"))
			copy(g_KBsp[k],charsmax(g_KBsp[]),value)
		else if(equali(key,"class"))
			g_KClass[k] = ini_class(value)
		else if(equali(key,"price"))
			g_KPrice[k] = max(0,str_to_num(value))
		else if(equali(key,"description"))
			copy(g_KDesc[k],charsmax(g_KDesc[]),value)
		else if(equali(key,"sell"))
			g_KSell[k] = str_to_num(value)
		else if(equali(key,"tank"))
			g_KTank[k] = max(0,str_to_num(value))
		else if(equali(key,"hold"))
			g_KHold[k] = clamp(str_to_num(value),0,256)
		else if(equali(key,"crate"))
			g_KCrate[k] = clamp(str_to_num(value),0,256)
		else if(equali(key,"crate_model"))
			copy(g_KCrateModel[k],charsmax(g_KCrateModel[]),value)
		else
			log_amx("[ARP] ships: ships.ini: [%s]: no such key as %s",g_KName[k],key)
	}
	fclose(file)

	for(k = 0;k < g_KNum;k++)
	{
		clean_text(g_KDesc[k])
		clean_text(g_KName[k])
		if(g_KSell[k] && g_KPrice[k] < 1)
		{
			g_KSell[k] = 0
			log_amx("[ARP] ships: ships.ini: [%s] has no price: it is not sold",g_KName[k])
		}
	}
}

// configs\arp\maps\<map>\ports.ini: [bay <n>] makes a bay on a map that has none of its own, [transporter] is where people from a ship in orbit arrive, any other section is an NPC
ports_load()
{
	new file = ARP_FileOpen("ports.ini","r")
	if(!file)
		return

	new key[64],value[256],p = -1,bay,what,bool:pad
	while((what = ini_next(file,key,charsmax(key),value,charsmax(value))))
	{
		if(what == 1)
		{
			if(bay)
				DispatchSpawn(bay)
			p = -1
			bay = 0
			pad = bool:equali(key,"transporter")
			if(pad)
				continue
			if(equali(key,"bay ",4))
			{
				bay = create_entity("info_h9_dock")
				if(bay)
					DispatchKeyValue(bay,"bay",key[4])
				else
					log_amx("[ARP] ships: ports.ini: [%s] could not be made",key)
			}
			else if(g_PNum >= SH_PORTS)
				log_amx("[ARP] ships: ports.ini has more than %d NPCs: [%s] is left out",SH_PORTS,key)
			else
			{
				p = g_PNum++
				copy(g_PName[p],charsmax(g_PName[]),key)
				g_PDoes[p] = DOES_SELL | DOES_DOCK | DOES_FUEL
			}
			continue
		}

		if(pad)
		{
			if(equali(key,"origin"))
			{
				ini_vector(value,g_PadAt)
				g_Pad = true
			}
			else if(equali(key,"angle"))
				g_PadAngle = str_to_float(value)
			continue
		}
		if(bay)
		{
			if(equali(key,"origin"))
			{
				new Float:at[3]
				ini_vector(value,at)
				entity_set_origin(bay,at)
			}
			else
				DispatchKeyValue(bay,key,value)
			continue
		}
		if(p < 0)
			continue

		if(equali(key,"model"))
			copy(g_PModel[p],charsmax(g_PModel[]),value)
		else if(equali(key,"origin"))
			ini_vector(value,g_POrigin[p])
		else if(equali(key,"angle"))
			g_PAngle[p] = str_to_float(value)
		else if(equali(key,"does"))
		{
			g_PDoes[p] = 0
			if(in_list(value,"sell"))
				g_PDoes[p] |= DOES_SELL
			if(in_list(value,"dock"))
				g_PDoes[p] |= DOES_DOCK
			if(in_list(value,"fuel"))
				g_PDoes[p] |= DOES_FUEL
			if(in_list(value,"suit"))
				g_PDoes[p] |= DOES_SUIT
			if(in_list(value,"mining"))
				g_PDoes[p] |= DOES_MINING
		}
		else if(equali(key,"kinds"))
			copy(g_PKinds[p],charsmax(g_PKinds[]),value)
		else if(equali(key,"bays"))
			copy(g_PBays[p],charsmax(g_PBays[]),value)
		else
			log_amx("[ARP] ships: ports.ini: [%s]: no such key as %s",g_PName[p],key)
	}
	if(bay)
		DispatchSpawn(bay)
	fclose(file)
}

// ---------------------------------------------------------------------------------------------------------------------- deeds

deed_name(num,out[],len)
	formatex(out,len,"Ship Deed %s-%04d",g_Tag,num)

deed_register(num)
{
	new name[33],item
	deed_name(num,name,32)
	if((item = item_find(name)))
		return item

	return ARP_RegisterItem(name,"_Deed","The title to a ship. Use it to rename or transfer the ship.",0)
}

// The number that the next sale or replacement takes, and its item; another is made ready
deed_take(&item)
{
	new num = g_NextDeed
	item = g_DeedItem
	if(g_StCentral)
	{
		g_LastDeed = num
		g_NextDeed = 0
		pool_next()
	}
	else
		g_DeedItem = deed_register(++g_NextDeed)

	return num
}

// The number of a new ship
ship_take()
{
	new num = g_NextShip
	if(g_StCentral)
	{
		g_LastShip = num
		g_NextShip = 0
		pool_next()
	}
	else
		g_NextShip++

	return num
}

public _Scrap(id,ItemId)
{
	#pragma unused ItemId

	say(id,"Metal and parts of a ship that is no more.")
}

public _Deed(id,ItemId)
{
	if(!g_Up || !g_StKnown[id] || web_refuse(id))
		return

	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
		if(ArrayGetCell(g_Ships,i,S_ITEM) == ItemId && ArrayGetCell(g_Ships,i,S_STATE) != STATE_GONE)
		{
			g_MPort[id] = -1
			g_MShip[id] = ArrayGetCell(g_Ships,i,S_NUM)
			menu_ship(id)
			return
		}

	// a deed that came to him from somebody else: its ship is looked up once he has been saved with it
	if(g_StCentral && g_DeedAsked[id] != ItemId)
	{
		g_DeedAsked[id] = ItemId
		st_central(id)
		remove_task(SH_TASK + 100 + id)
		set_task(2.0,"TaskList",SH_TASK + 100 + id)
		say(id,"The register looks this deed up. Use it again in a moment.")
		return
	}

	say(id,"This deed is void: there is a newer one, or the ship is gone.")
}

// What was in the ships
bool:cargo_load(Handle:conn)
{
	new Handle:q = st_now(conn,"SELECT ship,box,cell,item,num FROM arp_h9_ship_cargo WHERE num>0 ORDER BY ship,box,cell")
	if(q == Empty_Handle)
		return false
	while(SQL_MoreResults(q))
	{
		new ca[CARGO]
		ca[G_SHIP] = SQL_ReadResult(q,0)
		ca[G_BOX] = SQL_ReadResult(q,1)
		ca[G_CELL] = SQL_ReadResult(q,2)
		SQL_ReadResult(q,3,ca[G_ITEM],charsmax(ca[G_ITEM]))
		ca[G_NUM] = SQL_ReadResult(q,4)
		ArrayPushArray(g_Cargo,ca)
		SQL_NextRow(q)
	}
	SQL_FreeHandle(q)

	return true
}

// ---------------------------------------------------------------------------------------------------------------------- docks

// Map start: the bays and the kinds this map has
public sh_place()
{
	new e = -1
	while(g_BNum < SH_BAYS && (e = find_ent_by_class(e,"info_h9_dock")))
	{
		new Float:size[3]
		pev(e,pev_vuser1,size)
		g_BBay[g_BNum] = pev(e,pev_iuser1)
		g_BEnt[g_BNum] = e
		g_BClass[g_BNum] = pev(e,pev_iuser2)
		if(pev(e,pev_iuser4))
			g_Space = true
		for(new i;i < 3;i++)
			g_BSize[g_BNum][i] = floatround(size[i])
		g_BNum++
	}

	if(g_Space)
		stars_init()

	new answer[128]
	for(new k;k < g_KNum;k++)
	{
		ship_cmd(answer,charsmax(answer),"h9_ship_size ^"%s^"",g_KBsp[k])
		if(equal(answer,"ok ",3))
		{
			new part[3][12]
			parse(answer[3],part[0],11,part[1],11,part[2],11)
			for(new i;i < 3;i++)
				g_KSize[k][i] = str_to_num(part[i])
		}
		else if(!answer[0])
		{
			log_amx("[ARP] ships: this server's game DLL has no ships (h9_ship_size gives no answer): none can be brought out")
			break
		}
	}

	p_Central = cvar_exists("arp_h9_central") ? get_cvar_pointer("arp_h9_central") : 0

	g_Bays = true
	if(g_Books == BOOKS_LOCAL)
		ships_place()
}

// Every ship that was docked here goes back into its bay
ships_place()
{
	new docked,lost
	for(new i,num = ArraySize(g_Ships);i < num;i++)
		ship_place(i,docked,lost)
	exit_after()

	g_Placed = true
	log_amx("[ARP] ships: %d kinds, %d bays, %d NPCs, %d ships, %d of them docked here%s%s",g_KNum,g_BNum,g_PNum,ArraySize(g_Ships),docked,lost ? " (some were stashed)" : "",
		g_StCentral ? ", in the central database" : "")
}

ship_place(i,&docked,&lost)
{
	new sh[SHIP],answer[128]
	ArrayGetArray(g_Ships,i,sh)
	if((sh[S_STATE] != STATE_DOCKED && sh[S_STATE] != STATE_RECALLED) || sh[S_AWAY] || !equali(sh[S_MAP],g_Map))
		return
	// one at a time is placed in open space, the others stay in the books
	if(g_Space && sh[S_NUM] != g_AShip)
		return

	if(sh[S_STATE] == STATE_RECALLED && sh[S_DUE] <= get_systime())
	{
		ship_stashed(i,"","recalled")
		recall_left(sh)
		return
	}

	// in open space a ship is there at once, it does not come down
	new bool:coming = !g_Space && net_coming(sh[S_NUM]),bay = sh[S_BAY]
	new seconds = coming ? max(1,get_pcvar_num(p_Flight)) : 0
	if(sh[S_KIND] >= 0)
		ship_cmd(answer,charsmax(answer),"h9_ship_land %d %d ^"%s^" %d 1",bay,seconds,g_KBsp[sh[S_KIND]],sh[S_NUM])
	else
		copy(answer,charsmax(answer),"nokind")
	for(new b;b < g_BNum && coming && sh[S_KIND] >= 0 && !equal(answer,"ok",2);b++)
		if(g_BBay[b] != sh[S_BAY] && kind_fits(sh[S_KIND],b) && !bay_taken(g_BBay[b]))
		{
			bay = g_BBay[b]
			ship_cmd(answer,charsmax(answer),"h9_ship_land %d %d ^"%s^" %d 1",bay,seconds,g_KBsp[sh[S_KIND]],sh[S_NUM])
		}

	if(equal(answer,"ok",2))
	{
		docked++
		ArraySetCell(g_Ships,i,ship_entity(sh[S_NUM]),S_ENT)
		if(g_Space)
			way_restore(i)
		if(coming)
		{
			flight_roar(ship_entity(sh[S_NUM]),false)
			ship_news(sh,"%s (owner: %s) is landing at Bay %d.",sh[S_NAME],sh[S_OWNERNAME],bay)
		}
		if(bay != sh[S_BAY])
		{
			ArraySetCell(g_Ships,i,bay,S_BAY)
			st_begin()
			st_ship(i)
			st_commit()
		}
		return
	}

	lost++
	log_amx("[ARP] ships: ship %d (%s) could not be put back into bay %d (%s): it is stashed",sh[S_NUM],sh[S_NAME],sh[S_BAY],answer[0] ? answer : "no answer")
	ship_stashed(i,"","its bay could not take it")
}

// The ship is off the map: the books say so
ship_stashed(i,const who[],const what[])
{
	new sh[SHIP]
	ArrayGetArray(g_Ships,i,sh)
	sh[S_STATE] = STATE_STASHED
	sh[S_MAP][0] = 0
	sh[S_BAY] = 0
	sh[S_DUE] = 0
	sh[S_ENT] = 0
	sh[S_COUNT] = 0
	sh[S_WHY] = 0
	sh[S_PAD] = 0
	sh[S_IDLE] = 0
	sh[S_EMPTY] = 0
	sh[S_ROOM] = 0
	sh[S_AWAY] = 0
	sh[S_WOVER] = 0
	sh[S_WCOURSE] = 0
	sh[S_USED] = get_systime()
	if(sh[S_GIVE])
	{
		sh[S_GIVE] = 0
		sh[S_LETGO] = 1
	}
	ArraySetArray(g_Ships,i,sh)

	new text[96]
	formatex(text,charsmax(text),"stashed (%s)",what)
	st_begin()
	st_ship(i)
	ship_cargo_rows(i)
	st_log(sh[S_NUM],who,text)
	st_commit()

	ship_cargo_drop(i)
	recall_check(i)
}

// A ship has come to rest in its bay: its doors take no damage, its hold, its crates and its fuel port are made
ship_arrived(i)
{
	new num = ArrayGetCell(g_Ships,i,S_NUM),ent = ArrayGetCell(g_Ships,i,S_ENT),e = -1
	while((e = find_ent_by_class(e,"func_door")))
		if(pev(e,pev_euser4) == ent)
			set_pev(e,pev_takedamage,0.0)

	ArraySetCell(g_Ships,i,1,S_OPEN)
	ship_open_up(i,num)
}

bool:kind_fits(k,b)
{
	if(g_BClass[b] && g_KClass[k] > g_BClass[b])
		return false

	for(new i;i < 3;i++)
		if(g_BSize[b][i] && g_KSize[k][i] > g_BSize[b][i])
			return false

	return true
}

// Whether a landing waits for this bay
bool:bay_promised(bay,except)
{
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
		if(i != except && ArrayGetCell(g_Ships,i,S_COUNT) && ArrayGetCell(g_Ships,i,S_WHY) == WHY_PAD && ArrayGetCell(g_Ships,i,S_PAD) == bay)
			return true

	return false
}

bool:bay_taken(bay)
{
	new e = -1
	while((e = find_ent_by_class(e,"info_h9_subbsp")))
		if(pev(e,pev_iuser3) == bay)
			return true

	return bay_promised(bay,-1)
}

// The smallest free bay of a port that a kind fits into; with_taken: free or not. -1: none.
bay_for(k,port,bool:with_taken,const skip[SH_BAYS])
{
	new best = -1,least
	for(new b;b < g_BNum;b++)
	{
		if(skip[b] || !port_reaches(port,g_BBay[b]) || !kind_fits(k,b) || (!with_taken && (bay_taken(g_BBay[b]) || (!g_InLine && bay_waited(b)))))
			continue

		// a bay without a size of its own takes everything: it is the last choice
		new area = g_BSize[b][0] && g_BSize[b][1] ? g_BSize[b][0] / 8 * (g_BSize[b][1] / 8) : 0x7FFFFFFF
		if(best < 0 || area < least)
		{
			best = b
			least = area
		}
	}

	return best
}

// Why a kind cannot come to this port now, as the NPC says it; "" when it can. True: only because every bay is taken.
bool:port_refuses(k,port,out[],len)
{
	new skip[SH_BAYS]
	out[0] = 0
	if(k < 0 || !g_KSize[k][0])
		copy(out,len,"This port cannot take that kind of ship")
	else if(bay_for(k,port,true,skip) < 0)
		copy(out,len,"That ship is too large for every bay here")
	else if(bay_for(k,port,false,skip) < 0)
	{
		copy(out,len,"No bay is free here right now")
		return true
	}

	return false
}

// A stashed ship comes into the smallest bay that takes it
bring_out(id,i)
{
	new sh[SHIP],why[96]
	ArrayGetArray(g_Ships,i,sh)

	if(sh[S_STATE] != STATE_STASHED)
	{
		say(id,"%s is not stashed.",sh[S_NAME])
		return
	}
	if(sh[S_LAW] & LAW_HELD)
	{
		say(id,"The police have impounded %s. Its release costs $%d.",sh[S_NAME],law_fee())
		return
	}
	if(sh[S_COUNT] || sh[S_WAIT])
	{
		say(id,sh[S_WAIT] ? "%s waits for a bay already." : "%s is on its way already.",sh[S_NAME])
		return
	}
	if(ship_entity(sh[S_NUM]))
	{
		say(id,"%s is still taking off. Ask again when it is gone.",sh[S_NAME])
		return
	}

	new bool:full = port_refuses(sh[S_KIND],g_MPort[id],why,charsmax(why))
	if(full && get_pcvar_num(p_Room) > 0)
	{
		room_begin(id,i,g_MPort[id])
		return
	}
	if(why[0])
	{
		say(id,"%s. %s stays stashed.",why,sh[S_NAME])
		return
	}

	new answer[128]
	g_LandQuiet = true
	new bool:landed = try_land(id,i,g_MPort[id],answer,charsmax(answer))
	g_LandQuiet = false
	if(landed)
		return

	log_amx("[ARP] ships: ship %d could not land: %s",sh[S_NUM],answer)
	say(id,"The tower has no bay for %s right now. It stays stashed.",sh[S_NAME])
}

// A stashed ship lands in a free bay of the port, or waits until the people on the pad have left. False: there is no bay for it.
bool:try_land(id,i,port,answer[],len)
{
	new sh[SHIP],skip[SH_BAYS],b,blocked = -1
	ArrayGetArray(g_Ships,i,sh)
	while((b = bay_for(sh[S_KIND],port,false,skip)) >= 0)
	{
		skip[b] = 1
		if(land(i,id,g_BBay[b],0,answer,len))
			return true
		if(blocked < 0 && equal(answer,"blocked",7))
			blocked = b
	}

	if(blocked < 0)
		return false

	sh[S_PAD] = g_BBay[blocked]
	sh[S_WHY] = WHY_PAD
	sh[S_COUNT] = get_systime() + max(1,get_pcvar_num(p_Clear))
	sh[S_ASKER] = get_user_userid(id)
	ArraySetArray(g_Ships,i,sh)
	say(id,"Somebody stands in Bay %d. %s lands when the pad is clear.",sh[S_PAD],sh[S_NAME])

	return true
}

// Lands a stashed ship. The books say docked as soon as the landing has begun.
bool:land(i,id,bay,clear,answer[],len)
{
	new sh[SHIP]
	ArrayGetArray(g_Ships,i,sh)
	ship_cmd(answer,len,"h9_ship_land %d %d ^"%s^" %d %d",bay,max(1,get_pcvar_num(p_Flight)),g_KBsp[sh[S_KIND]],sh[S_NUM],clear)
	if(!equal(answer,"ok",2))
		return false

	sh[S_STATE] = STATE_DOCKED
	copy(sh[S_MAP],charsmax(sh[S_MAP]),g_Map)
	sh[S_BAY] = bay
	sh[S_DUE] = 0
	sh[S_COUNT] = 0
	sh[S_WHY] = 0
	sh[S_PAD] = 0
	sh[S_IDLE] = 0
	sh[S_EMPTY] = 0
	sh[S_WAIT] = 0
	sh[S_AWAY] = 0
	sh[S_ENT] = ship_entity(sh[S_NUM])
	ArraySetArray(g_Ships,i,sh)
	flight_roar(sh[S_ENT],false)

	new text[96]
	formatex(text,charsmax(text),"brought out to %s bay %d",g_Map,bay)
	st_begin()
	st_ship(i)
	st_log(sh[S_NUM],id ? g_StKey[id] : "",text)
	st_commit()

	if(g_LandQuiet && id)
		say(id,"%s is brought out to Bay %d.",sh[S_NAME],bay)
	else
		ship_news(sh,"%s (owner: %s) is landing at Bay %d.",sh[S_NAME],sh[S_OWNERNAME],bay)

	return true
}

// Takes a docked ship off the map and stashes it. False: it stays, and answer says why.
bool:launch(i,const who[],const what[],seconds,answer[],len)
{
	new sh[SHIP]
	ArrayGetArray(g_Ships,i,sh)

	new bool:here = sh[S_ENT] && pev_valid(sh[S_ENT])
	if(here)
	{
		launch_cmd(answer,len,sh[S_ENT],sh[S_BAY],g_Space ? 0 : seconds,sh[S_NAME])
		if(!equal(answer,"ok",2) && !equal(answer,"noship"))
			return false
		if(!g_Space && seconds > 0 && equal(answer,"ok",2))
			flight_roar(sh[S_ENT],true)
	}

	ship_stashed(i,who,what)
	if(here)
		ship_news(sh,"%s (owner: %s) has left Bay %d.",sh[S_NAME],sh[S_OWNERNAME],sh[S_BAY])

	return true
}

// A countdown before everybody aboard is put out onto the pad
clear_begin(i,id,why)
{
	new sh[SHIP]
	ArrayGetArray(g_Ships,i,sh)
	sh[S_WHY] = why
	sh[S_COUNT] = get_systime() + max(1,get_pcvar_num(p_Clear))
	sh[S_ASKER] = id ? get_user_userid(id) : 0
	ArraySetArray(g_Ships,i,sh)
}

clear_end(i)
{
	new sh[SHIP],answer[128]
	ArrayGetArray(g_Ships,i,sh)
	new id = sh[S_ASKER] ? find_player("k",sh[S_ASKER]) : 0
	new why = sh[S_WHY]
	sh[S_COUNT] = 0
	sh[S_WHY] = 0
	ArraySetArray(g_Ships,i,sh)

	if(why == WHY_PAD)
	{
		if(land(i,id,sh[S_PAD],1,answer,charsmax(answer)))
			return
		ArraySetCell(g_Ships,i,0,S_PAD)
		if(id)
			say(id,"Bay %d could not be cleared. %s stays stashed.",sh[S_PAD],sh[S_NAME])
		return
	}

	if(sh[S_STATE] != STATE_DOCKED && sh[S_STATE] != STATE_RECALLED)
		return

	ship_cmd(answer,charsmax(answer),"h9_ship_clear %d",sh[S_BAY])
	if(why == WHY_IMPOUND)
		ArraySetCell(g_Ships,i,sh[S_LAW] | LAW_HELD,S_LAW)
	if(launch(i,id ? g_StKey[id] : "",why == WHY_RECALL ? "recalled" : why == WHY_IMPOUND ? "impounded" : "cleared",max(1,get_pcvar_num(p_Flight)),answer,charsmax(answer)))
	{
		if(why == WHY_IMPOUND)
		{
			room_tell(sh,"The police have impounded %s. A spaceport gives it back for $%d.",sh[S_NAME],law_fee())
			if(id)
				say(id,"%s is impounded.",sh[S_NAME])
		}
		else if(why == WHY_RECALL && sh[S_STATE] == STATE_RECALLED)
			recall_left(sh)
		else if(id)
			say(id,"%s is cleared and stashed.",sh[S_NAME])
		return
	}
	ArraySetCell(g_Ships,i,sh[S_LAW],S_LAW)

	// somebody is aboard still, or it has not finished landing: a recalled ship stays recalled, paid, and is tried again; its owner hears why
	if(why == WHY_RECALL)
	{
		ArraySetCell(g_Ships,i,get_systime() + 15,S_DUE)
		if(sh[S_STATE] == STATE_RECALLED)
			recall_wait(sh,equal(answer,"blocked",7) ? RW_ABOARD : equal(answer,"moving") ? RW_LANDING : RW_BAY,get_systime())
	}
	else if(id)
		say(id,"%s could not be cleared (%s). It stays in Bay %d.",sh[S_NAME],answer,sh[S_BAY])
}

// ---- a recall (docs\ARP_SHIPS.txt, RECALL). The fee is paid once. The ship stays recalled until it has really left its bay: what keeps it there is
// tried again every RECALL_RETRY seconds, and its owner hears why at once, then at most every RECALL_TELL seconds. A recall that is called off pays
// the fee back.

new const g_RWShort[][] = { "", "somebody aboard", "still landing", "its bay is busy" }
new const g_RWLong[][] =
{
	"",
	"somebody is aboard or beside it, and is put off first",
	"it is still landing, or its bay's doors are not open yet",
	"its bay does not let it go yet"
}

// It is due: it leaves now, or waits and is tried again
recall_go(i,const sh[SHIP],bool:people,now)
{
	new answer[128],owner = player_by_key(sh[S_OWNER])
	if(people)
	{
		recall_wait(sh,RW_ABOARD,now)
		clear_begin(i,owner,WHY_RECALL)
		return
	}

	// a ship that waits for its bay's doors (h9_subbsp.cpp) is let go only at once, with 0 seconds: then it does not fly out, it is taken away
	if(launch(i,"","recalled",max(1,get_pcvar_num(p_Flight)),answer,charsmax(answer))
	|| (equal(answer,"moving") && launch(i,"","recalled",0,answer,charsmax(answer))))
	{
		recall_left(sh)
		return
	}

	ArraySetCell(g_Ships,i,now + RECALL_RETRY,S_DUE)
	if(equal(answer,"blocked",7))
	{
		// the game counts whoever stands beside the ship as aboard, which aboard() does not: the countdown puts him off the pad too
		new name[33],p
		copy(name,charsmax(name),answer[8])
		if(name[0] && (p = find_player("a",name)) && is_user_alive(p))
			say(p,"%s is leaving: step off it and out of its bay.",sh[S_NAME])
		recall_wait(sh,RW_ABOARD,now)
		clear_begin(i,owner,WHY_RECALL)
		return
	}
	recall_wait(sh,equal(answer,"moving") ? RW_LANDING : RW_BAY,now)
}

// It could not leave yet: why, for its papers, and for its owner once, then rarely
recall_wait(const sh[SHIP],why,now)
{
	new key[12],next,owner
	num_to_str(sh[S_NUM],key,charsmax(key))
	TrieSetCell(g_RecallWhy,key,why)
	if(TrieGetCell(g_RecallTell,key,next) && now < next)
		return

	TrieSetCell(g_RecallTell,key,now + RECALL_TELL)
	if((owner = player_by_key(sh[S_OWNER])))
		say(owner,"%s is waiting to leave: %s. It goes by itself as soon as it can; the recall is paid.",sh[S_NAME],g_RWLong[why])
}

// It has left and is stashed
recall_left(const sh[SHIP])
{
	new owner = player_by_key(sh[S_OWNER])
	recall_forget(sh[S_NUM])
	if(owner)
		say(owner,"%s has left and is stashed: the recall is done. Any spaceport can bring it out.",sh[S_NAME])
}

recall_forget(num)
{
	new key[12]
	num_to_str(num,key,charsmax(key))
	TrieDeleteKey(g_RecallWhy,key)
	TrieDeleteKey(g_RecallTell,key)
}

// He paid fee for its recall
recall_paid(num,const payer[],fee)
{
	new key[12],what[64]
	if(fee <= 0 || !payer[0])
		return
	num_to_str(num,key,charsmax(key))
	formatex(what,charsmax(what),"%d %s",fee,payer)
	TrieSetString(g_RecallPaid,key,what)
}

// After its state changed: a recall that was paid for is done when the ship is stashed, called off when it is anything else but recalled (docked again,
// impounded, gone). Called outside of st_begin ... st_commit.
recall_check(i)
{
	new sh[SHIP],key[12]
	ArrayGetArray(g_Ships,i,sh)
	new what = sh[S_STATE] == STATE_FAR ? sh[S_FSTATE] : sh[S_STATE]
	if(what == STATE_RECALLED)
		return

	recall_forget(sh[S_NUM])
	num_to_str(sh[S_NUM],key,charsmax(key))
	if(!TrieKeyExists(g_RecallPaid,key))
		return
	if(what == STATE_STASHED && !(sh[S_LAW] & LAW_HELD))
	{
		TrieDeleteKey(g_RecallPaid,key)
		return
	}
	recall_refund(sh,what == STATE_GONE ? "the ship is gone" : what == STATE_STASHED ? "the ship was impounded" : "the ship is docked, not recalled")
}

// The recall is called off: whoever paid for it has the fee back, now or as soon as he is here
recall_refund(const sh[SHIP],const why[])
{
	new key[12],what[64],fee[12],payer[48],owed,id
	num_to_str(sh[S_NUM],key,charsmax(key))
	if(!TrieGetString(g_RecallPaid,key,what,charsmax(what)))
		return
	TrieDeleteKey(g_RecallPaid,key)
	strtok(what,fee,charsmax(fee),payer,charsmax(payer),' ')
	new amount = str_to_num(fee)
	if(amount <= 0 || !payer[0])
		return

	log_amx("[ARP] ships: the recall of ship %d (%s) is called off (%s): its fee of $%d is paid back",sh[S_NUM],sh[S_NAME],why,amount)
	TrieGetCell(g_RecallOwed,payer,owed)
	TrieSetCell(g_RecallOwed,payer,owed + amount)
	for(id = 1;id <= MAX_PLAYERS;id++)
		if(g_StKnown[id] && is_user_connected(id) && equal(g_StKey[id],payer))
		{
			say(id,"The recall of %s is called off: %s.",sh[S_NAME],why)
			recall_owed(id)
			break
		}
}

// A fee of a recall that was called off goes back into his bank account
recall_owed(id)
{
	new owed
	if(!g_StKey[id][0] || !TrieGetCell(g_RecallOwed,g_StKey[id],owed))
		return
	TrieDeleteKey(g_RecallOwed,g_StKey[id])
	if(owed <= 0)
		return

	new bank = ARP_GetUserBank(id) + owed,wallet = ARP_GetUserWallet(id)
	st_begin()
	st_money(id,bank,wallet)
	st_commit()
	set_money(id,bank,wallet)
	central_soon(id)
	say(id,"$%d, the fee of a recall that was called off, is paid back into your bank account.",owed)
}

// Where a recalled ship is, for its papers and the menus: the time until it leaves, or why it waits
recall_where(const sh[SHIP],const head[],out[],len)
{
	new key[12],why,left = sh[S_DUE] - get_systime()
	num_to_str(sh[S_NUM],key,charsmax(key))
	if(sh[S_STATE] == STATE_RECALLED && TrieGetCell(g_RecallWhy,key,why) && why > 0 && why < sizeof(g_RWShort))
		formatex(out,len,"%s, waiting: %s",head,g_RWShort[why])
	else if(left > 0)
		formatex(out,len,"%s, leaves in %d:%02d",head,left / 60,left % 60)
	else
		formatex(out,len,sh[S_STATE] == STATE_RECALLED ? "%s, leaving now" : "%s, due to leave",head)
}

// The room a countdown is about: the pad a ship lands on, else the ship itself. False: there is none
bool:clear_room(const sh[SHIP],Float:lo[3],Float:hi[3])
{
	if(sh[S_WHY] == WHY_PAD)
	{
		new b = bay_index(sh[S_PAD])
		if(b < 0)
			return false
		new Float:at[3]
		pev(g_BEnt[b],pev_origin,at)
		for(new i;i < 3;i++)
		{
			new Float:half = float(sh[S_KIND] >= 0 ? g_KSize[sh[S_KIND]][i] : 512) * 0.5
			lo[i] = i == 2 ? at[2] - 16.0 : at[i] - half
			hi[i] = i == 2 ? at[2] + half * 2.0 : at[i] + half
		}

		return true
	}
	if(!pev_valid(sh[S_ENT]))
		return false
	pev(sh[S_ENT],pev_absmin,lo)
	pev(sh[S_ENT],pev_absmax,hi)

	return true
}

// tsrp_roambots (callfunc): whether a player stands where a countdown is about to put everybody out: on a pad a ship waits for, or in a ship that leaves
public H9Ships_Clearing(id)
{
	new sh[SHIP],Float:lo[3],Float:hi[3]
	if(!g_Placed || id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return 0
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		if(!ArrayGetCell(g_Ships,i,S_COUNT))
			continue
		ArrayGetArray(g_Ships,i,sh)
		if(clear_room(sh,lo,hi) && inside(id,lo,hi))
			return 1
	}

	return 0
}

// The words of a countdown to the people it is for
clear_say(const sh[SHIP],left)
{
	new Float:lo[3],Float:hi[3],text[96]
	if(!clear_room(sh,lo,hi))
		return
	if(sh[S_WHY] == WHY_PAD)
		formatex(text,charsmax(text),"Bay %d: clear the pad^nA ship lands in %d",sh[S_PAD],left)
	else
		formatex(text,charsmax(text),"Leave the ship^nIt takes off in %d",left)

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_alive(id) && inside(id,lo,hi))
			h9vgui_center(id,"ship.bay",255,200,120,1.2,"%s",text)
}

public sh_tick()
{
	if(g_ShipPw[0])
		ship_password_keep()
	if(g_Books == BOOKS_WAIT)
		books_wait()
	if(!g_Placed)
		return
	benches_tick()

	new now = get_systime(),idle = get_pcvar_num(p_AutoStash) * 60,answer[128]

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_StKnown[id] && !g_Acct[id] && is_user_connected(id))
			sh_account(id)
	if(TrieGetSize(g_RecallOwed))
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(g_StKnown[id] && is_user_connected(id))
				recall_owed(id)

	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		new sh[SHIP]
		ArrayGetArray(g_Ships,i,sh)
		if(sh[S_STATE] == STATE_GONE || sh[S_STATE] == STATE_FAR)
			continue

		new bool:here = sh[S_ENT] && pev_valid(sh[S_ENT])
		if(here && !sh[S_OPEN] && sh[S_STATE] != STATE_STASHED && !pev(sh[S_ENT],pev_iuser2) && !net_leaves(sh[S_NUM]))
			ship_arrived(i)

		new bool:people = here && aboard(sh[S_ENT])
		if(here && sh[S_OPEN] && sh[S_STATE] != STATE_STASHED)
			empty_watch(i,people,now)

		if(sh[S_COUNT] && sh[S_WHY] == WHY_FLY)
			continue
		if(sh[S_COUNT])
		{
			if(now >= sh[S_COUNT])
				clear_end(i)
			else
				clear_say(sh,sh[S_COUNT] - now)
			continue
		}
		if(sh[S_CLAIM] && now >= sh[S_CLAIM] && claim_over(i,sh,here,people))
			continue

		if(sh[S_STATE] == STATE_RECALLED && now >= sh[S_DUE])
		{
			recall_go(i,sh,people,now)
			continue
		}

		if(sh[S_STATE] != STATE_DOCKED || !here || idle < 1)
			continue

		if(people || player_by_key(sh[S_OWNER]))
		{
			if(sh[S_IDLE])
				ArraySetCell(g_Ships,i,0,S_IDLE)
		}
		else if(!sh[S_IDLE])
			ArraySetCell(g_Ships,i,now,S_IDLE)
		else if(now - sh[S_IDLE] >= idle)
			launch(i,"","its owner is away",max(1,get_pcvar_num(p_Flight)),answer,charsmax(answer))
	}

	trip_tick(now)
	room_tick(now)
	invite_tick(now)
	relay_tick(now)
	if(g_StCentral)
	{
		central_tick(now)
		net_port(now)
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(g_SShip[id])
				net_arrive(id,now)
	}
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_BShip[id])
			beam_tick(id,now)

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_ClaimAt[id] && now >= g_ClaimAt[id])
		{
			g_ClaimAt[id] = 0
			if(is_user_connected(id) && g_StKnown[id])
				claim_say(id)
		}

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_CentralAt[id] && now >= g_CentralAt[id])
		{
			g_CentralAt[id] = 0
			if(is_user_connected(id) && g_StKnown[id])
				ARP_SaveUser(id)
		}

	sh_retry()
}

// What a failed commit left unwritten, one ship or player at a time
sh_retry()
{
	static next
	new now = get_systime()
	if(g_StCentral || g_StOut || now < next)
		return

	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		if(!ArrayGetCell(g_Ships,i,S_RESAVE))
			continue

		new num = ArrayGetCell(g_Ships,i,S_NUM)
		next = now + 5
		ArraySetCell(g_Ships,i,0,S_RESAVE)
		st_begin()
		st_ship(i)
		st_deed(ArrayGetCell(g_Ships,i,S_DEED),num,ArrayGetCell(g_Ships,i,S_STATE) != STATE_GONE)
		st_crew_clear(num)
		for(new c = ArraySize(g_Crew) - 1;c >= 0;c--)
			if(ArrayGetCell(g_Crew,c,C_SHIP) == num)
			{
				new cr[CREW]
				ArrayGetArray(g_Crew,c,cr)
				st_crew(cr)
			}
		ship_cargo_rows(i)
		st_commit()
		return
	}

	if(st_retry())
		next = now + 5
}

// The door between a ship and its pad: from outside it opens for the owner, crew who may board and holders of a guest pass, from inside for everyone.
// Being in the owner's squad (squad_guest) does not open it: the squad still comes aboard from the menu and uses the hold (rights_of).
public TouchDoor(door,id)
{
	if(!g_Up || pev(door,pev_iuser4) != 1 || id < 1 || id > MAX_PLAYERS)
		return PLUGIN_CONTINUE

	new ent = pev(door,pev_euser4)
	if(!pev_valid(ent))
		return PLUGIN_CONTINUE

	new i = ship_find(pev(ent,pev_iuser1))
	if(i < 0 || leaves(door,ent,id))
		return PLUGIN_CONTINUE

	new sh[SHIP],bool:web = h9_is_web(id)
	ArrayGetArray(g_Ships,i,sh)
	if(!web && ((crew_rights(id,sh) & RIGHT_BOARD) || guest_has(id,sh[S_NUM])))
		return PLUGIN_CONTINUE

	if(get_gametime() >= g_NextTouch[id])
	{
		g_NextTouch[id] = get_gametime() + 3.0
		if(web)
			say(id,H9_WEB_SHIPS)
		else
			say(id,"%s is locked. Only its owner, crew and guest-pass holders come aboard.",sh[S_NAME])
	}

	return PLUGIN_HANDLED
}

// Whether he stands on the ship's side of its door: the door is thin along one axis, and the ship's middle lies to one side of it
bool:leaves(door,ent,id)
{
	new Float:lo[3],Float:hi[3],Float:slo[3],Float:shi[3],Float:at[3]
	pev(door,pev_absmin,lo)
	pev(door,pev_absmax,hi)
	pev(ent,pev_absmin,slo)
	pev(ent,pev_absmax,shi)
	pev(id,pev_origin,at)

	new a = hi[0] - lo[0] < hi[1] - lo[1] ? 0 : 1
	new Float:middle = (lo[a] + hi[a]) * 0.5

	return ((slo[a] + shi[a]) * 0.5 > middle) == (at[a] > middle)
}

// ---------------------------------------------------------------------------------------------------------------------- menus

new const g_RightName[RIGHT_NUM][] = {"Come aboard","Hold and crates","Load fuel","Stash and recall","Launch","Scuttle","Manage the crew"}

menu_begin(id,const head[])
{
	g_MLen = formatex(g_MText,charsmax(g_MText),"\y%s^n",head)
	g_MKeys = 0
	g_MRow = 0
	g_MWeb = false
	g_Ask[id] = A_NONE
	for(new k;k < 10;k++)
	{
		g_MAct[id][k] = A_NONE
		g_MArg[id][k] = 0
	}
}

menu_line(const fmt[],any:...)
{
	static text[160]
	vformat(text,charsmax(text),fmt,2)
	g_MLen += formatex(g_MText[g_MLen],charsmax(g_MText) - g_MLen,"\w%s^n",text)
}

menu_gap()
	g_MLen += copy(g_MText[g_MLen],charsmax(g_MText) - g_MLen,"^n")

// Ships are not for a player of the browser game (ApolloRP_H9Web.inc): of these menus they have a port's goods alone, and every other row is a ship's.
// Whatever is added here later is refused to them until it is named below
bool:web_cannot(id,act)
{
	switch(act)
	{
		case A_NONE,A_EXIT,A_PORT,A_BUYS,A_QTY,A_FUEL,A_SUIT_BUY,A_GEAR: return false
	}
	return h9_is_web(id)
}

// The same for what comes by another way than a menu's row: true, and told why
bool:web_refuse(id)
{
	if(!h9_is_web(id))
		return false

	say(id,H9_WEB_SHIPS)
	no_sound(id)
	return true
}

// A row on the next free key, 1 to 9. A row that cannot be chosen now (act A_NONE) is dim. So is one that is not for the browser game, and it says why when pressed.
menu_row(id,act,arg,const fmt[],any:...)
{
	static text[128]
	vformat(text,charsmax(text),fmt,5)
	if(g_MRow >= 9)
		return
	new bool:web = web_cannot(id,act)
	if(web)
		g_MWeb = true

	new k = g_MRow++
	if(act != A_NONE)
	{
		g_MKeys |= 1 << k
		g_MAct[id][k] = act
		g_MArg[id][k] = arg
	}
	g_MLen += formatex(g_MText[g_MLen],charsmax(g_MText) - g_MLen,act == A_NONE || web ? "\d%d. %s^n" : "\y%d. \w%s^n",k + 1,text)
}

// the head of menu_begin is the panel's title: none is given here, or the panel would show it twice (h9vgui_menu_from_text)
menu_show(id,const panel[])
{
	g_MKeys |= MENU_KEY_0
	g_MAct[id][9] = A_EXIT
	if(g_MWeb)
	{
		menu_gap()
		menu_line(H9_WEB_SHIPS)
	}
	formatex(g_MText[g_MLen],charsmax(g_MText) - g_MLen,"^n\y0. \wClose")
	arpvgui_show_menu(id,g_MKeys,g_MText,-1,g_MName,panel)
}

public MenuKey(id,key)
{
	if(id < 1 || id > MAX_PLAYERS || key < 0 || key > 9 || !g_Up || !g_StKnown[id])
		return PLUGIN_HANDLED

	new act = g_MAct[id][key],arg = g_MArg[id][key]
	for(new k;k < 10;k++)
		g_MAct[id][k] = A_NONE

	if(act == A_NONE || act == A_EXIT || !is_user_alive(id))
		return PLUGIN_HANDLED

	menu_act(id,act,arg)

	return PLUGIN_HANDLED
}

menu_act(id,act,arg)
{
	if(web_cannot(id,act))
	{
		say(id,H9_WEB_SHIPS)
		return
	}
	switch(act)
	{
		case A_PREV,A_NEXT:
		{
			g_LPage[id] += act == A_NEXT ? 1 : -1
			list_page(id)
		}
		case A_PICK: list_pick(id,arg)
		case A_PORT: menu_port(id)
		case A_SHOP: list_open(id,L_KINDS)
		case A_SHIPS: list_open(id,L_SHIPS)
		case A_SHIP: menu_ship(id)
		case A_BUY: do_buy(id)
		case A_RENAME: ask(id,A_RENAME,"arp_ship_name","Type the new name: 3 to 24 letters, digits, spaces and - ' . &")
		case A_TRANSFER: list_open(id,L_TO)
		case A_TO_ME:
		{
			copy(g_MKey[id],charsmax(g_MKey[]),g_StKey[id])
			who_name(id,g_MWho[id],charsmax(g_MWho[]))
			menu_transfer(id)
		}
		case A_TO_TEXT: ask(id,A_TO_TEXT,"arp_ship_to",g_StCentral ? "Type the name of the new owner's HAVOC 9 account." : "Type the new owner's HAVOC 9 account (name or number) or xashid.")
		case A_TO_YES: do_transfer(id)
		case A_CREW: list_open(id,L_CREW)
		case A_CREW_HERE: list_open(id,L_HIRE)
		case A_CREW_TEXT: ask(id,A_CREW_TEXT,"arp_ship_crew",g_StCentral ? "Type the name of the HAVOC 9 account." : "Type the HAVOC 9 account (name or number) or xashid.")
		case A_CREW_FAC:
		{
			new title[32],member[40],f = ARP_H9_FactionOf(id)
			formatex(member,charsmax(member),"fac:%d",f)
			if(f && ARP_H9_FactionTitle(f,title,charsmax(title)))
				crew_add(id,member,title)
		}
		case A_RIGHT: do_right(id,arg)
		case A_CREW_OFF: do_crew_off(id)
		case A_OUT: do_out(id)
		case A_NOWAIT: do_nowait(id)
		case A_STASH: do_stash(id)
		case A_CLEAR: do_clear(id)
		case A_RECALL: menu_recall(id)
		case A_RECALL_YES: do_recall(id)
		case A_FETCH: do_fetch(id)
		case A_FAROFF: list_open(id,L_FAROFF)
		case A_FAROFF_YES: do_faroff(id)
		case A_DEED: menu_deed(id)
		case A_DEED_YES: do_deed(id)
		case A_SCUTTLE: do_scuttle_ask(id)
		case A_FUEL: do_fuel(id,arg)
		case A_SUIT_BUY: do_suit(id,arg)
		case A_SOFT_BUY: do_suit(id,0,true)
		case A_BUYS: menu_buys(id)
		case A_QTY: menu_qty(id,arg)
		case A_GEAR: do_gear(id,arg)
		case A_TANK: do_tank(id,arg)
		case A_BOX: menu_box(id)
		case A_BOX_TAKE: list_open(id,L_TAKE)
		case A_BOX_PUT: list_open(id,L_PUT)
		case A_FLY: menu_fly(id)
		case A_FLY_LIST:
		{
			g_MWay[id] = arg
			list_open(id,L_DEST)
		}
		case A_FLY_SPACE:
		{
			g_MWay[id] = 0
			g_MDest[id] = -1
			menu_fly_yes(id)
		}
		case A_FLY_YES: do_fly(id)
		case A_FLY_RANDOM: do_random(id)
		case A_RANDOM_YES: do_random_go(id)
		case A_OVER_DOWN: menu_over_down(id)
		case A_OVER_DOWN_YES: over_down_begin(id)
		case A_FAR_STASH: do_far_stash(id)
		case A_FLY_STOP: do_fly_stop(id)
		case A_UP_YES: beam_begin(id)
		case A_NET: net_ask(id)
		case A_NET_YES: do_net(id,NET_LAND)
		case A_NET_SPACE: menu_net_space(id)
		case A_NET_SPACE_YES: net_begin(id,SH_SPACE,"open space",NET_LAND)
		case A_NET_HOLD: do_net(id,NET_HOLD)
		case A_NET_DOWN: do_net(id,NET_DOWN)
		case A_DOWN: menu_down(id)
		case A_DOWN_YES: do_down(id)
		case A_PAD: menu_pad(id)
		case A_BEAM: beam_begin(id)
		case A_GUESTS:
		{
			if(arg)
				g_AtTerm[id] = arg == 2
			list_open(id,L_GUESTS)
		}
		case A_GUEST_HERE: list_open(id,L_INVITE)
		case A_GUEST_TEXT: ask(id,A_GUEST_TEXT,"arp_ship_guest",g_StCentral ? "Type the name of the HAVOC 9 account." : "Type the HAVOC 9 account (name or number) or xashid.")
		case A_GUESTS_OFF: menu_guests_off(id)
		case A_GUESTS_OFF_YES: do_guests_off(id)
		case A_JOIN: do_join(id,arg)
		case A_CLAIM: menu_claim(id)
		case A_CLAIM_YES: do_claim(id)
		case A_FIT: list_open(id,L_FIT)
		case A_QUIET: do_quiet(id)
		case A_INSPECT: list_open(id,L_INSPECT)
		case A_SEIZE: do_seize(id)
		case A_IMPOUND: do_impound(id)
		case A_RELEASE: do_release(id)
	}
}

ask(id,what,const cmd[],const text[])
{
	g_Ask[id] = what
	g_AskShip[id] = g_MShip[id]
	say(id,"%s",text)
	client_cmd(id,"messagemode %s",cmd)
}

// The ship of his menu, checked again: its place in memory, or -1 after telling him
menu_ship_of(id,sh[SHIP])
{
	new i = ship_find(g_MShip[id])
	if(i < 0)
	{
		say(id,"That ship is gone.")
		return -1
	}
	ArrayGetArray(g_Ships,i,sh)
	if(!g_StCentral)
		return i
	if(net_leaves(sh[S_NUM]))
	{
		say(id,"%s is leaving.",sh[S_NAME])
		return -1
	}

	// its papers are elsewhere, or on their way there
	if(sh[S_STATE] == STATE_FAR || sh[S_LETGO] == 2 || (sh[S_AWAY] && sh[S_STATE] == STATE_DOCKED))
	{
		say(id,"The papers of %s are not here now. Ask for the ship again in a moment.",sh[S_NAME])
		return -1
	}
	sh[S_LETGO] = 0
	sh[S_USED] = get_systime()
	ArraySetArray(g_Ships,i,sh)

	return i
}

// The NPC of a port
public _Port(id,ent)
{
	if(!g_Up || !is_user_alive(id))
		return PLUGIN_HANDLED

	for(new p;p < g_PNum;p++)
		if(g_PEnt[p] == ent)
		{
			if(!g_StKnown[id] || !g_Placed)
			{
				say(id,"Your papers are not here yet. Ask again in a moment.")
				return PLUGIN_HANDLED
			}
			g_MPort[id] = p
			list_fresh(id)
			menu_port(id)
			break
		}

	return PLUGIN_HANDLED
}

menu_port(id)
{
	new p = g_MPort[id]
	if(!at_port(id,DOES_SELL | DOES_DOCK | DOES_FUEL | DOES_SUIT | DOES_MINING))
		return

	menu_begin(id,g_PName[p])
	if(g_PDoes[p] & DOES_DOCK)
	{
		new free
		for(new b;b < g_BNum;b++)
			if(port_reaches(p,g_BBay[b]) && !bay_taken(g_BBay[b]))
				free++
		menu_line("Free bays: %d",free)
	}
	menu_gap()
	if(port_buys(p))
		menu_row(id,A_BUYS,0,"Buy")
	if(g_PDoes[p] & DOES_DOCK)
		menu_row(id,A_SHIPS,0,"My ships")
	if((g_PDoes[p] & DOES_DOCK) && law_on())
	{
		if(g_Trans && ARP_GetUserItemNum(id,g_Trans) > 0)
			menu_row(id,A_FIT,0,"Install a smuggler's transponder")
		if(h9_is_law(id))
			menu_row(id,A_INSPECT,0,h9_town_law(id) ? "The law here: inspect a ship" : "Police: inspect a ship")
	}
	menu_show(id,"arpship.port")
}

// ---- lists: one page of SH_PAGE rows, 7 to 9 for what else the list offers

// The guest list has four rows a page: under them "Remove every guest pass" and the invites still fit beside Back a page and More
list_per(type)
	return type == L_GUESTS ? 4 : SH_PAGE

list_add(id,what)
{
	if(g_LNum[id] < SH_LIST)
		g_L[id][g_LNum[id]++] = what
}

list_open(id,type)
{
	g_LType[id] = type
	g_LPage[id] = 0
	list_page(id)
}

list_page(id)
{
	new sh[SHIP],type = g_LType[id],i = -1
	g_LNum[id] = 0

	if(type == L_KINDS)
	{
		if(!at_port(id,DOES_SELL))
			return
		for(new k;k < g_KNum;k++)
			if(g_KSell[k] && in_list(g_PKinds[g_MPort[id]],g_KName[k]))
				list_add(id,k)
		if(!g_LNum[id])
		{
			say(id,"There is no ship for sale here.")
			return
		}
	}
	else if(type == L_SHIPS)
	{
		if(!at_port(id,DOES_DOCK))
			return
		for(new s,num = ArraySize(g_Ships);s < num;s++)
		{
			ArrayGetArray(g_Ships,s,sh)
			if(sh[S_STATE] != STATE_GONE && (has_deed(id,sh) || (rights_of(id,sh) & (RIGHT_STASH | RIGHT_SCUTTLE | RIGHT_CREW)) || claimable(id,sh) || orbit_waits(id,sh)))
				list_add(id,sh[S_NUM])
		}
		if(!g_LNum[id])
		{
			say(id,"You have no ship, and no crew lets you move theirs.")
			return
		}
	}
	else if(type == L_FIT || type == L_INSPECT)
	{
		if(!at_port(id,DOES_DOCK) || !law_on() || (type == L_INSPECT && !h9_is_law(id)))
			return
		for(new s,num = ArraySize(g_Ships);s < num;s++)
		{
			ArrayGetArray(g_Ships,s,sh)
			if(law_here(id,sh) && (type == L_INSPECT || (!(sh[S_LAW] & LAW_FITTED) && (rights_of(id,sh) & RIGHT_LAUNCH))))
				list_add(id,sh[S_NUM])
		}
		if(!g_LNum[id])
		{
			say(id,type == L_FIT ? "No ship that you may fly and that has none yet is docked here." : "No ship is docked here.")
			return
		}
	}
	else if(type == L_DEST)
	{
		if(at_terminal(id,sh) < 0)
			return
		for(new n,num = ArraySize(g_Dests);n < num;n++)
		{
			new d[DEST]
			ArrayGetArray(g_Dests,n,d)
			if(g_MWay[id] == 1 ? d[D_ADV] != 0 : !d[D_ADV] && dest_bay(d,sh[S_KIND]) >= 0)
				list_add(id,n)
		}
	}
	else if(type == L_NET)
	{
		if(at_terminal(id,sh) < 0 || !g_Net[id])
			return
		for(new n,num = ArraySize(g_Net[id]);n < num;n++)
			list_add(id,n)
	}
	else if(type == L_SPACE)
	{
		for(new s,num = ArraySize(g_Ships);s < num;s++)
		{
			ArrayGetArray(g_Ships,s,sh)
			if((sh[S_STATE] == STATE_DOCKED && in_space(sh) && (rights_of(id,sh) & RIGHT_LAUNCH)) || space_waits(id,sh) || orbit_waits(id,sh))
				list_add(id,sh[S_NUM])
		}
	}
	else if(type == L_FAROFF)
	{
		if(faroff_ship(id,sh) < 0)
			return
		for(new c,num = ArraySize(g_Crew);c < num;c++)
			if(ArrayGetCell(g_Crew,c,C_SHIP) == sh[S_NUM])
				list_add(id,c)
	}
	else if(type == L_TAKE || type == L_PUT)
	{
		if(box_ship(g_MBox[id]) < 1)
		{
			say(id,"It is gone.")
			return
		}
		box_list(id,type)
	}
	else
	{
		i = menu_ship_of(id,sh)
		if(i < 0)
			return
		if(type == L_TO ? !has_deed(id,sh) : !(rights_of(id,sh) & RIGHT_CREW))
		{
			say(id,type == L_TO ? "You need the deed in your hands for that." : "You may not say who comes aboard this ship.")
			return
		}

		if(type == L_CREW)
		{
			for(new c,num = ArraySize(g_Crew);c < num;c++)
				if(ArrayGetCell(g_Crew,c,C_SHIP) == sh[S_NUM])
					list_add(id,c)
		}
		else if(type == L_GUESTS)
		{
			guests_old()
			for(new c,num = ArraySize(g_Guests);c < num;c++)
				if(ArrayGetCell(g_Guests,c,U_SHIP) == sh[S_NUM])
					list_add(id,c)
		}
		else
			for(new p = 1;p <= MAX_PLAYERS;p++)
				if(p != id && g_StKnown[p] && is_user_connected(p) && !(type == L_HIRE && crew_rights(p,sh)) && !(type == L_INVITE && rights_of(p,sh)))
					list_add(id,get_user_userid(p))
	}

	new per = list_per(type),pages = max(1,(g_LNum[id] + per - 1) / per)
	g_LPage[id] = clamp(g_LPage[id],0,pages - 1)

	new title[48]
	switch(type)
	{
		case L_KINDS: copy(title,charsmax(title),"Ships for sale")
		case L_SHIPS: copy(title,charsmax(title),"Your ships")
		case L_TO: formatex(title,charsmax(title),"%s: new owner",sh[S_NAME])
		case L_CREW,L_FAROFF: formatex(title,charsmax(title),"%s: crew",sh[S_NAME])
		case L_HIRE: copy(title,charsmax(title),"Who joins the crew?")
		case L_TAKE: copy(title,charsmax(title),"Take out")
		case L_PUT: copy(title,charsmax(title),"Put in")
		case L_DEST: copy(title,charsmax(title),g_MWay[id] == 1 ? "Adventures" : own_game() ? "Ports in your own game" : "Ports")
		case L_SPACE: copy(title,charsmax(title),"In open space")
		case L_NET: copy(title,charsmax(title),"Other servers")
		case L_GUESTS: formatex(title,charsmax(title),"%s: guests",sh[S_NAME])
		case L_INVITE: copy(title,charsmax(title),"Who is invited?")
		case L_FIT: copy(title,charsmax(title),"Install it in which ship?")
		case L_INSPECT: copy(title,charsmax(title),"Docked ships")
	}
	if(pages > 1)
		format(title,charsmax(title),"%s  %d/%d",title,g_LPage[id] + 1,pages)

	menu_begin(id,title)
	if((type == L_CREW || type == L_FAROFF) && !g_LNum[id])
		menu_line("Nobody is in the crew.")
	else if(type == L_FAROFF)
		menu_line("Who is taken off the crew?")
	if(type == L_GUESTS)
	{
		menu_line("A guest pass lets its holder through the door and into the hold, for %d hours.",GUEST_SECONDS / 3600)
		menu_line(g_LNum[id] ? "Pick one to take it back at once." : "Nobody has a guest pass.")
	}
	if(type == L_INVITE && !g_LNum[id])
		menu_line("There is nobody else here.")
	if((type == L_TAKE || type == L_PUT) && !g_LNum[id])
		menu_line("There is nothing.")
	if(type == L_DEST && !g_LNum[id])
		menu_line(g_MWay[id] == 1 ? "There is no adventure map here." : "No other port takes this ship.")
	if(type == L_NET && !g_LNum[id])
		menu_line("No other server is open to ships now.")
	menu_gap()

	for(new n = g_LPage[id] * per;n < g_LNum[id] && n < (g_LPage[id] + 1) * per;n++)
	{
		new what = g_L[id][n]
		switch(type)
		{
			case L_KINDS: menu_row(id,A_PICK,what,"%s  $%d",g_KName[what],g_KPrice[what])
			case L_SHIPS:
			{
				new place[48],name[48]
				ArrayGetArray(g_Ships,ship_find(what),sh)
				ship_where(sh,place,charsmax(place))
				ship_label(id,sh,name,charsmax(name))
				menu_row(id,A_PICK,what,"%s  %s",name,place)
			}
			case L_CREW:
			{
				new cr[CREW],count,name[32]
				ArrayGetArray(g_Crew,what,cr)
				crew_name(cr,name,charsmax(name))
				for(new r;r < RIGHT_NUM;r++)
					if(cr[C_RIGHTS] & (1 << r))
						count++
				menu_row(id,A_PICK,what,"%s  %d of %d rights",name,count,RIGHT_NUM)
			}
			case L_FAROFF:
			{
				new cr[CREW],name[32]
				ArrayGetArray(g_Crew,what,cr)
				crew_name(cr,name,charsmax(name))
				menu_row(id,A_PICK,what,"%s",name)
			}
			case L_GUESTS:
			{
				new u[GUEST]
				ArrayGetArray(g_Guests,what,u)
				new left = max(0,u[U_UNTIL] - get_systime())
				menu_row(id,A_PICK,what,"Remove %s's guest pass  (%d:%02d h left)",u[U_NAME],left / 3600,left / 60 % 60)
			}
			case L_FIT,L_INSPECT:
			{
				ArrayGetArray(g_Ships,ship_find(what),sh)
				menu_row(id,A_PICK,what,"%s  Bay %d, owner: %s",sh[S_NAME],sh[S_BAY],sh[S_OWNERNAME])
			}
			case L_TAKE,L_PUT: box_row(id,type,what)
			case L_DEST:
			{
				new d[DEST]
				ArrayGetArray(g_Dests,what,d)
				new bool:full = !d[D_ADV] && dest_bay(d,sh[S_KIND]) < 1
				menu_row(id,full ? A_NONE : A_PICK,what,"%s%s%s",d[D_TITLE],h9_vacuum_map(d[D_MAP]) ? " (vacuum)" : "",full ? "  every bay is taken" : "")
			}
			case L_NET:
			{
				new p[NETPORT]
				ArrayGetArray(g_Net[id],what,p)
				menu_row(id,A_PICK,what,"%s  %s%s  %d/%d%s",p[N_NAME],p[N_MAP],h9_vacuum_map(p[N_MAP]) ? " (vacuum)" : "",p[N_HUMANS],p[N_MAX],p[N_FREE] > 0 ? "" : p[N_FREE] ? "  orbit only" : "  bays full, orbit only")
			}
			case L_SPACE:
			{
				new name[48]
				ArrayGetArray(g_Ships,ship_find(what),sh)
				ship_label(id,sh,name,charsmax(name))
				menu_row(id,A_PICK,what,"%s  fuel %d",name,sh[S_FUEL])
			}
			default:
			{
				new name[32]
				who_name(find_player("k",what),name,charsmax(name))
				clean_text(name)
				menu_row(id,A_PICK,what,"%s",name)
			}
		}
	}

	menu_gap()
	if(g_LPage[id] > 0)
		menu_row(id,A_PREV,0,"Back a page")
	if(g_LPage[id] < pages - 1)
		menu_row(id,A_NEXT,0,"More")
	switch(type)
	{
		case L_KINDS: menu_row(id,A_BUYS,0,"Back")
		case L_SHIPS,L_FIT,L_INSPECT: menu_row(id,A_PORT,0,"Back")
		case L_TO:
		{
			if(!is_owner(id,sh) && g_LPage[id] == 0)
				menu_row(id,A_TO_ME,0,"Put my name on it")
			if(g_MRow < 9)
				menu_row(id,A_TO_TEXT,0,g_StCentral ? "By account" : "By account or xashid")
		}
		case L_CREW:
		{
			menu_row(id,A_CREW_HERE,0,"Add somebody here")
			if(g_MRow < 9)
				menu_row(id,A_CREW_TEXT,0,g_StCentral ? "Add by account" : "Add by account or xashid")
		}
		case L_HIRE:
		{
			new title2[32],f = ARP_H9_FactionOf(id),member[40]
			formatex(member,charsmax(member),"fac:%d",f)
			if(f && g_MRow < 8 && crew_find(sh[S_NUM],member) < 0 && ARP_H9_FactionTitle(f,title2,charsmax(title2)))
			{
				clean_text(title2)
				menu_row(id,A_CREW_FAC,0,"My faction, %s",title2)
			}
			menu_row(id,A_CREW,0,"Back")
		}
		case L_FAROFF: menu_row(id,A_SHIP,0,"Back")
		case L_GUESTS:
		{
			if(g_LNum[id])
				menu_row(id,A_GUESTS_OFF,0,"Remove every guest pass")
			menu_row(id,A_GUEST_HERE,0,"Invite somebody here")
			if(g_MRow < 9)
				menu_row(id,A_GUEST_TEXT,0,g_StCentral ? "Invite by account" : "Invite by account or xashid")
			if(g_MRow < 9)
				menu_row(id,g_AtTerm[id] ? A_FLY : A_SHIP,0,"Back")
		}
		case L_INVITE: menu_row(id,A_GUESTS,0,"Back")
		case L_TAKE,L_PUT: menu_row(id,A_BOX,0,"Back")
		case L_DEST,L_NET: menu_row(id,A_FLY,0,"Back")
	}
	menu_show(id,"arpship.list")
}

list_pick(id,what)
{
	switch(g_LType[id])
	{
		case L_KINDS:
		{
			g_MKind[id] = what
			menu_buy(id)
		}
		case L_SHIPS:
		{
			g_MShip[id] = what
			menu_ship(id)
		}
		case L_TO:
		{
			new to = find_player("k",what)
			if(!to || !g_StKnown[to])
			{
				say(id,"He has left.")
				return
			}
			copy(g_MKey[id],charsmax(g_MKey[]),g_StKey[to])
			who_name(to,g_MWho[id],charsmax(g_MWho[]))
			menu_transfer(id)
		}
		case L_FAROFF:
		{
			if(what < 0 || what >= ArraySize(g_Crew) || ArrayGetCell(g_Crew,what,C_SHIP) != g_MShip[id])
			{
				list_open(id,L_FAROFF)
				return
			}
			new cr[CREW]
			ArrayGetArray(g_Crew,what,cr)
			copy(g_MMember[id],charsmax(g_MMember[]),cr[C_MEMBER])
			menu_faroff(id)
		}
		case L_CREW:
		{
			if(what < 0 || what >= ArraySize(g_Crew) || ArrayGetCell(g_Crew,what,C_SHIP) != g_MShip[id])
			{
				list_page(id)
				return
			}
			new cr[CREW]
			ArrayGetArray(g_Crew,what,cr)
			copy(g_MMember[id],charsmax(g_MMember[]),cr[C_MEMBER])
			menu_member(id)
		}
		case L_HIRE:
		{
			new who = find_player("k",what)
			if(!who || !g_StKnown[who])
			{
				say(id,"He has left.")
				return
			}
			new name[32]
			who_name(who,name,charsmax(name))
			crew_add(id,g_StKey[who],name)
		}
		case L_FIT,L_INSPECT:
		{
			g_MShip[id] = what
			if(g_LType[id] == L_FIT)
				do_fit(id)
			else
				menu_inspect(id)
		}
		case L_GUESTS:
		{
			if(what < 0 || what >= ArraySize(g_Guests) || ArrayGetCell(g_Guests,what,U_SHIP) != g_MShip[id])
			{
				list_page(id)
				return
			}
			new u[GUEST]
			ArrayGetArray(g_Guests,what,u)
			guest_off(id,u[U_MEMBER])
		}
		case L_INVITE:
		{
			new who = find_player("k",what)
			if(!who || !g_StKnown[who])
				say(id,"That player has left.")
			else
				guest_invite(id,who,"")
		}
		case L_TAKE,L_PUT: box_pick(id,g_LType[id],what)
		case L_DEST:
		{
			g_MDest[id] = what
			menu_fly_yes(id)
		}
		case L_NET:
		{
			g_MDest[id] = what
			menu_net(id)
		}
		case L_SPACE:
		{
			if(g_Space)
			{
				g_MShip[id] = what
				space_pick(id,what)
			}
			else
				up_pick(id,what)
		}
	}
}

ship_where(const sh[SHIP],out[],len)
{
	if(sh[S_STATE] == STATE_FAR)
	{
		if(sh[S_FSTATE] == STATE_STASHED)
			copy(out,len,sh[S_LAW] & LAW_HELD ? "impounded" : "stashed")
		else if(sh[S_FSTATE] == STATE_DOCKED && sh[S_ORBIT][0] && equali(sh[S_MAP],SH_SPACE))
			orbit_where(sh,out,len)
		else if(sh[S_FSTATE] == STATE_RECALLED)
		{
			new head[48]
			formatex(head,charsmax(head),sh[S_FNAME][0] ? "recalled from %s" : "recalled",sh[S_FNAME])
			recall_where(sh,head,out,len)
		}
		else
			formatex(out,len,equali(sh[S_MAP],SH_SPACE) ? "in open space" : "on %s",sh[S_FNAME])
	}
	else if(sh[S_STATE] == STATE_RECALLED)
		recall_where(sh,"recalled",out,len)
	else if(sh[S_STATE] == STATE_STASHED)
		copy(out,len,sh[S_COUNT] ? "arriving" : sh[S_WAIT] ? "waits for a bay" : sh[S_LAW] & LAW_HELD ? "impounded" : "stashed")
	else if(in_space(sh) && sh[S_ORBIT][0])
		orbit_where(sh,out,len)
	else if(in_space(sh))
		copy(out,len,"in open space")
	else if(equali(sh[S_MAP],g_Map))
		formatex(out,len,"Bay %d",sh[S_BAY])
	else
		formatex(out,len,"%s, Bay %d",sh[S_MAP],sh[S_BAY])
}

orbit_where(const sh[SHIP],out[],len)
{
	if(sh[S_OHERE])
		copy(out,len,"in orbit here")
	else
		formatex(out,len,"in orbit of %s",sh[S_ONAME])
}

// ---- one ship

menu_ship(id)
{
	new sh[SHIP],place[48],i = ship_find(g_MShip[id])
	if(i >= 0 && ArrayGetCell(g_Ships,i,S_STATE) == STATE_FAR)
	{
		menu_far(id,i)
		return
	}
	i = menu_ship_of(id,sh)
	if(i < 0)
		return

	new port = g_MPort[id],bool:deed = has_deed(id,sh),bool:owner = is_owner(id,sh),rights = rights_of(id,sh)
	if(port >= 0 ? !at_port(id,DOES_DOCK) : !deed)
		return

	ship_where(sh,place,charsmax(place))
	menu_begin(id,sh[S_NAME])
	menu_line("%s, owner: %s",sh[S_KINDNAME],sh[S_OWNERNAME])
	menu_line("Now: %s",place)
	if(sh[S_KIND] >= 0)
		menu_line("Fuel: %d of %d, cargo: %d items",sh[S_FUEL],g_KTank[sh[S_KIND]],cargo_count(sh[S_NUM]))
	if(sh[S_ROOM])
	{
		new left = max(0,sh[S_ROOM] - get_systime())
		menu_line("\rStashed in %d:%02d to make room, unless somebody boards it.",left / 60,left % 60)
	}
	claim_line(sh)
	menu_gap()
	if(port >= 0 && claimable(id,sh))
		menu_row(id,A_CLAIM,0,"Claim this ship")

	menu_row(id,deed ? A_RENAME : A_NONE,0,"Rename%s",deed ? "" : "  needs the deed")
	menu_row(id,deed ? A_TRANSFER : A_NONE,0,"Transfer%s",deed ? "" : "  needs the deed")
	if(rights & RIGHT_CREW)
	{
		menu_row(id,A_CREW,0,"Crew")
		menu_row(id,A_GUESTS,1,"Guests")
	}

	if(port >= 0)
	{
		new bool:here = sh[S_STATE] == STATE_DOCKED && equali(sh[S_MAP],g_Map) && port_reaches(port,sh[S_BAY])
		if(rights & RIGHT_STASH)
		{
			if(sh[S_STATE] == STATE_STASHED && sh[S_WAIT])
				menu_row(id,A_NOWAIT,0,"Stop waiting for a bay")
			else if(sh[S_STATE] == STATE_STASHED && (sh[S_LAW] & LAW_HELD))
				menu_row(id,A_RELEASE,0,"Pay the police for its release  $%d",law_fee())
			else if(sh[S_STATE] == STATE_STASHED)
				menu_row(id,sh[S_COUNT] ? A_NONE : A_OUT,0,"Bring it out")
			else if(here || stash_space(sh))
				menu_row(id,A_STASH,0,"Stash it")
			else if(sh[S_STATE] == STATE_RECALLED)
			{
				// paid already: the row says when it leaves, and is never a second recall
				recall_where(sh,"Recalled",place,charsmax(place))
				menu_row(id,A_NONE,0,"%s",place)
			}
			else
				menu_row(id,A_RECALL,0,"Recall it  $%d",max(0,get_pcvar_num(p_RecallFee)))
		}
		if(owner && !deed)
			menu_row(id,A_DEED,0,"Replace the lost deed  $%d",max(0,get_pcvar_num(p_DeedFee)))
		if(rights & RIGHT_SCUTTLE)
			menu_row(id,here || sh[S_STATE] == STATE_STASHED ? A_SCUTTLE : A_NONE,0,"Scuttle")
		menu_row(id,A_SHIPS,0,"Back")
	}
	menu_show(id,"arpship.ship")
}

menu_buy(id)
{
	new k = g_MKind[id],why[96]
	if(!at_port(id,DOES_SELL) || !kind_sold(id,k))
		return

	new bank,wallet
	new bool:rich = can_pay(id,g_KPrice[k],bank,wallet)
	new bool:full = port_refuses(k,g_MPort[id],why,charsmax(why))

	menu_begin(id,g_KName[k])
	if(g_KDesc[k][0])
		menu_line("%s",g_KDesc[k])
	menu_line("Price: $%d, from your bank account and wallet",g_KPrice[k])
	menu_line("Cargo: %d slots, fuel tank: %d",g_KHold[k],g_KTank[k])
	if(why[0])
		menu_line(full && get_pcvar_num(p_Room) > 0 ? "\r%s: it waits for one." : "\r%s: it is stashed for you.",why)
	if(!rich)
		menu_line("\rYou do not have the money.")
	menu_gap()
	menu_row(id,rich ? A_BUY : A_NONE,0,"Buy it  $%d",g_KPrice[k])
	menu_row(id,A_SHOP,0,"Back")
	menu_show(id,"arpship.buy")
}

bool:kind_sold(id,k)
	return k >= 0 && k < g_KNum && g_KSell[k] && in_list(g_PKinds[g_MPort[id]],g_KName[k])

do_buy(id)
{
	new k = g_MKind[id],bank,wallet
	if(!at_port(id,DOES_SELL) || !kind_sold(id,k))
		return
	if(!can_pay(id,g_KPrice[k],bank,wallet))
	{
		say(id,"A %s costs $%d. You do not have the money.",g_KName[k],g_KPrice[k])
		return
	}
	if(!numbers_ready(id,true))
		return
	if(!g_DeedItem || ARP_InvRoom(id,g_DeedItem,1) < 1)
	{
		say(id,"Your inventory has no room for the deed.")
		return
	}

	new sh[SHIP]
	sh[S_NUM] = ship_take()
	sh[S_KIND] = k
	copy(sh[S_KINDNAME],charsmax(sh[S_KINDNAME]),g_KName[k])
	formatex(sh[S_NAME],24,"%s %d",g_KName[k],sh[S_NUM])
	copy(sh[S_OWNER],charsmax(sh[S_OWNER]),g_StKey[id])
	who_name(id,sh[S_OWNERNAME],charsmax(sh[S_OWNERNAME]))
	clean_text(sh[S_OWNERNAME])
	sh[S_PRICE] = g_KPrice[k]
	sh[S_STATE] = STATE_STASHED
	sh[S_DEED] = deed_take(sh[S_ITEM])
	ArrayPushArray(g_Ships,sh)

	new i = ArraySize(g_Ships) - 1,have = ARP_GetUserItemNum(id,sh[S_ITEM]),text[64]
	formatex(text,charsmax(text),"bought for %d",g_KPrice[k])
	st_begin()
	st_ship(i)
	st_deed(sh[S_DEED],sh[S_NUM],1)
	st_item(id,sh[S_ITEM],have + 1)
	st_money(id,bank,wallet)
	st_log(sh[S_NUM],g_StKey[id],text)
	st_commit()

	set_money(id,bank,wallet)
	ARP_SetUserItemNum(id,sh[S_ITEM],have + 1)
	central_soon(id)

	g_MShip[id] = sh[S_NUM]
	say(id,"%s is yours. The deed is in your inventory: use it to give the ship a name.",sh[S_NAME])

	bring_out(id,i)
}

do_out(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh)
	if(i < 0 || !at_port(id,DOES_DOCK) || !may(id,sh,RIGHT_STASH))
		return

	bring_out(id,i)
}

bool:may(id,const sh[SHIP],right)
{
	if(rights_of(id,sh) & right)
		return true

	say(id,"You may not do that with %s.",sh[S_NAME])
	no_sound(id)

	return false
}

// A ship that is docked where this NPC can reach it
bool:docked_here(id,const sh[SHIP])
{
	if(sh[S_STATE] == STATE_DOCKED && sh[S_ENT] && equali(sh[S_MAP],g_Map) && port_reaches(g_MPort[id],sh[S_BAY]))
		return true

	say(id,"%s is not docked here.",sh[S_NAME])

	return false
}

// arp_h9_ships_stash_space: a ship in open space or in orbit, which nobody plays in while this map runs, is stashed by the Dock Master at once
bool:stash_space(const sh[SHIP])
	return p_StashSpace && get_pcvar_num(p_StashSpace) != 0 && !g_Space && in_space(sh)

space_stash(id,i)
{
	new sh[SHIP]
	ArrayGetArray(g_Ships,i,sh)
	if(sh[S_COUNT] || g_FShip == sh[S_NUM] || crew_uses(sh))
	{
		say(id,"The crew of %s is using it. It stays in open space.",sh[S_NAME])
		return
	}
	ship_stashed(i,g_StKey[id],"from open space at the port")
	say(id,"%s is stashed. Any spaceport can bring it out.",sh[S_NAME])
}

// The same for a ship of the central books that this server does not have: its papers are fetched first, and it is stashed when they are here
bool:far_stash(id,const sh[SHIP])
	return p_StashSpace && get_pcvar_num(p_StashSpace) != 0 && !g_Space && sh[S_STATE] == STATE_FAR && sh[S_FSTATE] == STATE_DOCKED && !sh[S_FHELD]
		&& equali(sh[S_MAP],SH_SPACE) && (rights_of(id,sh) & RIGHT_STASH)

do_far_stash(id)
{
	new sh[SHIP],i = ship_find(g_MShip[id])
	if(i < 0 || g_Fetch[id] || g_MPort[id] < 0 || !at_port(id,DOES_DOCK))
		return
	ArrayGetArray(g_Ships,i,sh)
	if(!far_stash(id,sh))
		return

	say(id,"The papers of %s are fetched. It is stashed as soon as they are here.",sh[S_NAME])
	fetch_begin(id,sh[S_NUM],0)
	g_FetchStash[id] = true
}

do_stash(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh),answer[128]
	if(i < 0 || !at_port(id,DOES_DOCK) || !may(id,sh,RIGHT_STASH))
		return
	if(stash_space(sh))
	{
		space_stash(id,i)
		return
	}
	if(!docked_here(id,sh))
		return
	if(sh[S_COUNT])
	{
		say(id,"%s is being cleared already.",sh[S_NAME])
		return
	}

	if(launch(i,g_StKey[id],"at the port",max(1,get_pcvar_num(p_Flight)),answer,charsmax(answer)))
	{
		say(id,"%s is stashed. Any spaceport can bring it out.",sh[S_NAME])
		return
	}

	if(!equal(answer,"blocked",7))
	{
		say(id,equal(answer,"moving") ? "%s is still moving. Wait until it has landed." : "%s cannot take off right now.",sh[S_NAME])
		return
	}

	new who[40]
	copy(who,charsmax(who),answer[8])
	clean_text(who)
	menu_begin(id,sh[S_NAME])
	menu_line("%s is aboard.",who)
	menu_line("The ship can only be stashed empty.")
	menu_gap()
	menu_row(id,A_CLEAR,0,"Clear the ship and stash it")
	menu_row(id,A_SHIP,0,"Back")
	menu_show(id,"arpship.clear")
}

do_clear(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh)
	if(i < 0 || !at_port(id,DOES_DOCK) || !may(id,sh,RIGHT_STASH) || !docked_here(id,sh) || sh[S_COUNT])
		return

	clear_begin(i,id,WHY_STASH)
	say(id,"Everybody aboard %s has %d seconds to leave.",sh[S_NAME],max(1,get_pcvar_num(p_Clear)))
}

menu_recall(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh)
	if(i < 0 || !at_port(id,DOES_DOCK) || !may(id,sh,RIGHT_STASH))
		return
	// recalled already, maybe since the menu was opened: its papers say when it leaves
	if(sh[S_STATE] == STATE_RECALLED)
	{
		menu_ship(id)
		return
	}

	new fee = max(0,get_pcvar_num(p_RecallFee)),wait = max(0,get_pcvar_num(p_RecallWait))
	menu_begin(id,sh[S_NAME])
	if(in_space(sh))
		menu_line("It is in open space.")
	else
		menu_line("Docked at %s, Bay %d.",sh[S_MAP],sh[S_BAY])
	menu_line("A pilot brings it back for $%d.",fee)
	menu_line("It leaves in %d:%02d and is stashed. Whoever is aboard then is put off.",wait / 60,wait % 60)
	menu_line("You pay once, even if it has to wait to leave.")
	menu_gap()
	menu_row(id,A_RECALL_YES,0,"Recall it  $%d",fee)
	menu_row(id,A_SHIP,0,"Back")
	menu_show(id,"arpship.recall")
}

do_recall(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh),bank,wallet
	if(i < 0 || !at_port(id,DOES_DOCK) || !may(id,sh,RIGHT_STASH))
		return
	if(sh[S_STATE] == STATE_RECALLED)
	{
		new where[64]
		recall_where(sh,"It is recalled already",where,charsmax(where))
		say(id,"%s: %s. You do not pay again.",sh[S_NAME],where)
		return
	}
	if(sh[S_STATE] != STATE_DOCKED || sh[S_COUNT])
	{
		say(id,"%s cannot be recalled now.",sh[S_NAME])
		return
	}
	if(crew_uses(sh))
	{
		new name[33]
		get_user_name(id,name,charsmax(name))
		pickup_tell(i,name,"the spacedock")
		say(id,"The crew of %s is using it. They are told that you need a pickup.",sh[S_NAME])
		return
	}

	new fee = max(0,get_pcvar_num(p_RecallFee)),wait = max(0,get_pcvar_num(p_RecallWait))
	if(!can_pay(id,fee,bank,wallet))
	{
		say(id,"A recall costs $%d. You do not have the money.",fee)
		return
	}

	sh[S_STATE] = STATE_RECALLED
	sh[S_DUE] = get_systime() + wait
	ArraySetArray(g_Ships,i,sh)

	new text[64]
	formatex(text,charsmax(text),"recalled from %s bay %d for %d",sh[S_MAP],sh[S_BAY],fee)
	st_begin()
	st_ship(i)
	st_money(id,bank,wallet)
	st_log(sh[S_NUM],g_StKey[id],text)
	st_commit()
	set_money(id,bank,wallet)
	central_soon(id)
	recall_paid(sh[S_NUM],g_StKey[id],fee)

	say(id,"%s is recalled for $%d. It leaves in %d:%02d and is stashed then: any spaceport can bring it out.",sh[S_NAME],fee,wait / 60,wait % 60)
}

menu_deed(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh)
	if(i < 0 || !at_port(id,DOES_DOCK))
		return

	new fee = max(0,get_pcvar_num(p_DeedFee))
	menu_begin(id,sh[S_NAME])
	menu_line("A new deed costs $%d.",fee)
	menu_line("The old one is void at once, whoever has it.")
	menu_gap()
	menu_row(id,A_DEED_YES,0,"Replace the deed  $%d",fee)
	menu_row(id,A_SHIP,0,"Back")
	menu_show(id,"arpship.deed")
}

do_deed(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh),bank,wallet
	if(i < 0 || !at_port(id,DOES_DOCK))
		return
	if(!is_owner(id,sh))
	{
		say(id,"Only the person named on the deed can replace it.")
		return
	}
	if(has_deed(id,sh))
	{
		say(id,"You have the deed with you.")
		return
	}

	new fee = max(0,get_pcvar_num(p_DeedFee))
	if(!can_pay(id,fee,bank,wallet))
	{
		say(id,"A new deed costs $%d. You do not have the money.",fee)
		return
	}
	if(!numbers_ready(id,false))
		return
	if(!g_DeedItem || ARP_InvRoom(id,g_DeedItem,1) < 1)
	{
		say(id,"Your inventory has no room for the deed.")
		return
	}

	deed_new(id,i,bank,wallet,"replaced the deed","")
	say(id,"Here is the new deed of %s. The old one is void.",sh[S_NAME])
}

// A new deed for this player, and the old one void, whoever has it. off: who leaves the crew with it
deed_new(id,i,bank,wallet,const text[],const off[])
{
	new sh[SHIP],name[33]
	ArrayGetArray(g_Ships,i,sh)

	new old = sh[S_DEED],olditem = sh[S_ITEM]
	sh[S_DEED] = deed_take(sh[S_ITEM])
	ArraySetArray(g_Ships,i,sh)
	deed_name(old,name,32)
	cargo_void(name,olditem)

	st_begin()
	st_ship(i)
	if(off[0])
		st_crew_off(sh[S_NUM],off)
	st_deed_void(old,name)
	st_deed(sh[S_DEED],sh[S_NUM],1)
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_StKnown[p] && is_user_connected(p) && olditem && ARP_GetUserItemNum(p,olditem) > 0)
			st_item(p,olditem,0)
	st_item(id,sh[S_ITEM],1)
	st_money(id,bank,wallet)
	st_log(sh[S_NUM],g_StKey[id],text)
	st_commit()

	set_money(id,bank,wallet)
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_StKnown[p] && is_user_connected(p) && olditem && ARP_GetUserItemNum(p,olditem) > 0)
		{
			ARP_SetUserItemNum(p,olditem,0)
			central_soon(p)
			say(p,"The deed of %s that you carried is void.",sh[S_NAME])
		}
	ARP_SetUserItemNum(id,sh[S_ITEM],1)
	central_soon(id)
}

// ---- the ship of somebody who is dead for good (central, h9web arpdeaths.js): the first of its crew who claims it is the owner

// Whether he is of the crew of such a ship, and the time is not over
bool:claimable(id,const sh[SHIP])
	return sh[S_CLAIM] > get_systime() && !is_owner(id,sh) && rights_of(id,sh) != 0

claim_line(const sh[SHIP])
{
	new left = sh[S_CLAIM] - get_systime()
	if(sh[S_CLAIM] && left > 0)
		menu_line("\rIts owner is dead. The crew can claim it for %d:%02d hours.",left / 3600,left / 60 % 60)
	else if(sh[S_CLAIM])
		menu_line("\rIts owner is dead and nobody claimed it: it is removed.")
}

// At the NPC of a port, or at the terminal aboard
claim_at(id,sh[SHIP])
{
	new i = menu_ship_of(id,sh)
	if(i < 0)
		return -1
	if(!claimable(id,sh))
	{
		say(id,"%s cannot be claimed any more.",sh[S_NAME])
		return -1
	}
	if(sh[S_TERM] && pev_valid(sh[S_TERM]) && ARP_NpcDistance(id,sh[S_TERM]))
		return i

	return at_port(id,DOES_DOCK) ? i : -1
}

menu_claim(id)
{
	new sh[SHIP]
	if(claim_at(id,sh) < 0)
		return

	menu_begin(id,sh[S_NAME])
	menu_line("%s is dead. You become the owner, with everything in the ship.",sh[S_OWNERNAME])
	menu_line("You get a new deed. The old one is void, whoever has it. The crew stays.")
	menu_gap()
	menu_row(id,A_CLAIM_YES,0,"Claim this ship")
	menu_show(id,"arpship.claim")
}

do_claim(id)
{
	new sh[SHIP],i = claim_at(id,sh)
	if(i < 0 || !numbers_ready(id,false))
		return
	if(g_FShip == sh[S_NUM])
	{
		say(id,"%s is leaving. Claim it when it has arrived.",sh[S_NAME])
		return
	}
	if(!g_DeedItem || ARP_InvRoom(id,g_DeedItem,1) < 1)
	{
		say(id,"Your inventory has no room for the deed.")
		return
	}

	new was[32],text[96],off[40]
	copy(was,charsmax(was),sh[S_OWNERNAME])
	formatex(text,charsmax(text),"claimed it, %s being dead",was)
	copy(sh[S_OWNER],charsmax(sh[S_OWNER]),g_StKey[id])
	who_name(id,sh[S_OWNERNAME],charsmax(sh[S_OWNERNAME]))
	clean_text(sh[S_OWNERNAME])
	sh[S_IDLE] = 0
	sh[S_CLAIM] = 0
	ArraySetArray(g_Ships,i,sh)

	// the owner is not in his own crew
	new c = crew_find(sh[S_NUM],g_StKey[id])
	if(c >= 0)
	{
		copy(off,charsmax(off),g_StKey[id])
		ArrayDeleteItem(g_Crew,c)
	}
	deed_new(id,i,ARP_GetUserBank(id),ARP_GetUserWallet(id),text,off)

	say(id,"%s is yours now. The new deed is in your inventory.",sh[S_NAME])
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(p != id && g_StKnown[p] && is_user_connected(p) && rights_of(p,sh))
			say(p,"%s has claimed %s.",sh[S_OWNERNAME],sh[S_NAME])
}

// Nobody claimed it in time: whoever is aboard is put off, then it is removed with what is in it. True: nothing else is done with it now
bool:claim_over(i,const sh[SHIP],bool:here,bool:people)
{
	new answer[128]
	if(sh[S_AWAY] || sh[S_STATE] == STATE_RECALLED || net_leaves(sh[S_NUM]))
		return false
	// in open space there is no place to put people off at: the register removes it once nobody has it
	if(here && in_space(sh))
		return false

	if(here && sh[S_STATE] == STATE_DOCKED)
	{
		if(people)
		{
			room_tell(sh,"Nobody claimed %s. Everybody aboard has %d seconds to leave, then it is removed.",sh[S_NAME],max(1,get_pcvar_num(p_Clear)))
			clear_begin(i,0,WHY_RECALL)
		}
		else
			launch(i,"","nobody claimed it",max(1,get_pcvar_num(p_Flight)),answer,charsmax(answer))
		return true
	}
	if(ship_entity(sh[S_NUM]))
		return true

	room_tell(sh,"Nobody claimed %s in time: it is gone, with what was in it.",sh[S_NAME])
	ship_gone(i,0,0,0,"removed: its owner is dead and nobody claimed it")

	return true
}

claim_say(id)
{
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		new sh[SHIP]
		ArrayGetArray(g_Ships,i,sh)
		if(sh[S_STATE] != STATE_GONE && claimable(id,sh))
			claim_tell(id,sh)
	}
}

claim_tell(id,const sh[SHIP])
{
	new left = max(0,sh[S_CLAIM] - get_systime())
	say(id,"%s, the owner of %s, is dead. You are of its crew: claim it at a spaceport or at its terminal. %d:%02d hours are left, then it is removed.",sh[S_OWNERNAME],sh[S_NAME],left / 3600,left / 60 % 60)
}

// ARP_H9Central, with every renewal: the ships of the dead that this server has. A ship that is in no list is nobody's to claim
public H9Ships_ClaimsBegin()
	for(new i = ArraySize(g_Ships) - 1;g_StCentral && i >= 0;i--)
		ArraySetCell(g_Ships,i,0,S_CLAIMIN)

public H9Ships_Claim(num,left,const owner[])
{
	new i = g_StCentral ? ship_any(num) : -1,sh[SHIP]
	if(i < 0)
		return
	ArrayGetArray(g_Ships,i,sh)
	// claimed here meanwhile
	if(equali(sh[S_OWNER],owner))
		ArraySetCell(g_Ships,i,get_systime() + left,S_CLAIMIN)
}

public H9Ships_ClaimsEnd()
{
	for(new i = ArraySize(g_Ships) - 1;g_StCentral && i >= 0;i--)
	{
		if(!ship_ours(i))
			continue
		new sh[SHIP]
		ArrayGetArray(g_Ships,i,sh)
		new bool:fresh = !sh[S_CLAIM] && sh[S_CLAIMIN] > get_systime()
		sh[S_CLAIM] = sh[S_CLAIMIN]
		ArraySetCell(g_Ships,i,sh[S_CLAIM],S_CLAIM)
		for(new id = 1;fresh && id <= MAX_PLAYERS;id++)
			if(g_StKnown[id] && !g_ClaimAt[id] && is_user_connected(id) && claimable(id,sh))
				claim_tell(id,sh)
	}
}

// ---- transfer

menu_transfer(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh)
	if(i < 0)
		return

	clean_text(g_MWho[id])
	new to = player_by_key(g_MKey[id])
	menu_begin(id,sh[S_NAME])
	menu_line("New owner: %s",g_MWho[id])
	menu_line("The crew list is emptied.")
	if(to != id)
	{
		if(to && hands_over(id,to,sh))
			menu_line("You hand over the deed as well.")
		else
			menu_line("\rYou keep the paper. Whoever holds it can transfer the ship again.")
	}
	menu_gap()
	menu_row(id,A_TO_YES,0,"Write this name on the deed")
	menu_row(id,A_TRANSFER,0,"Back")
	menu_show(id,"arpship.to")
}

// The new owner is close enough to take the deed, and has room for it
bool:hands_over(id,to,const sh[SHIP])
	return to && to != id && is_user_alive(to) && entity_range(id,to) <= SH_GIVE && ARP_InvRoom(to,sh[S_ITEM],1) > 0

do_transfer(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh)
	if(i < 0 || !g_MKey[id][0])
		return
	if(!has_deed(id,sh))
	{
		say(id,"You need the deed in your hands for that.")
		return
	}
	if(equali(sh[S_OWNER],g_MKey[id]))
	{
		say(id,"That name is on the deed already.")
		return
	}

	new to = player_by_key(g_MKey[id]),bool:give = hands_over(id,to,sh),old = player_by_key(sh[S_OWNER]),text[96]
	copy(sh[S_OWNER],charsmax(sh[S_OWNER]),to ? g_StKey[to] : g_MKey[id])
	copy(sh[S_OWNERNAME],charsmax(sh[S_OWNERNAME]),g_MWho[id])
	clean_text(sh[S_OWNERNAME])
	sh[S_IDLE] = 0
	sh[S_CLAIM] = 0
	ArraySetArray(g_Ships,i,sh)
	for(new c = ArraySize(g_Crew) - 1;c >= 0;c--)
		if(ArrayGetCell(g_Crew,c,C_SHIP) == sh[S_NUM])
			ArrayDeleteItem(g_Crew,c)

	new mine = ARP_GetUserItemNum(id,sh[S_ITEM]),his = give ? ARP_GetUserItemNum(to,sh[S_ITEM]) : 0
	formatex(text,charsmax(text),"transferred to %s",sh[S_OWNER])
	guests_drop(sh[S_NUM])
	st_begin()
	st_ship(i)
	st_crew_clear(sh[S_NUM])
	if(give)
	{
		st_item(id,sh[S_ITEM],mine - 1)
		st_item(to,sh[S_ITEM],his + 1)
	}
	st_log(sh[S_NUM],g_StKey[id],text)
	st_commit()

	if(give)
	{
		ARP_SetUserItemNum(id,sh[S_ITEM],mine - 1)
		ARP_SetUserItemNum(to,sh[S_ITEM],his + 1)
		central_soon(id)
		central_soon(to)
	}

	say(id,"The deed of %s now names %s.",sh[S_NAME],sh[S_OWNERNAME])
	if(to && to != id)
		say(to,"%s is yours now%s.",sh[S_NAME],give ? ", and you have the deed" : "")
	if(old && old != id && old != to)
		say(old,"%s is no longer yours: the deed names %s.",sh[S_NAME],sh[S_OWNERNAME])
}

// ---- crew

menu_member(id)
{
	new sh[SHIP],cr[CREW],i = menu_ship_of(id,sh)
	if(i < 0 || !may(id,sh,RIGHT_CREW))
		return
	new c = crew_find(sh[S_NUM],g_MMember[id])
	if(c < 0)
	{
		list_open(id,L_CREW)
		return
	}
	ArrayGetArray(g_Crew,c,cr)
	new name[32]
	crew_name(cr,name,charsmax(name))

	menu_begin(id,name)
	menu_line("Crew of %s",sh[S_NAME])
	if(equali(cr[C_MEMBER],"fac:",4))
		menu_line("Its members whose rank may use the faction's ships")
	menu_gap()
	new mine = rights_of(id,sh)
	for(new r;r < RIGHT_NUM;r++)
		menu_row(id,mine & (1 << r) ? A_RIGHT : A_NONE,1 << r,"%s  %s",g_RightName[r],cr[C_RIGHTS] & (1 << r) ? "yes" : "no")
	menu_gap()
	menu_row(id,A_CREW_OFF,0,"Take off the crew")
	menu_row(id,A_CREW,0,"Back")
	menu_show(id,"arpship.member")
}

do_right(id,right)
{
	new sh[SHIP],cr[CREW],i = menu_ship_of(id,sh)
	if(i < 0 || !may(id,sh,RIGHT_CREW) || !may(id,sh,right))
		return
	new c = crew_find(sh[S_NUM],g_MMember[id])
	if(c < 0)
		return

	ArrayGetArray(g_Crew,c,cr)
	cr[C_RIGHTS] ^= right
	ArraySetArray(g_Crew,c,cr)
	st_begin()
	st_crew(cr)
	st_commit()
	menu_member(id)
}

do_crew_off(id)
{
	new sh[SHIP],cr[CREW],i = menu_ship_of(id,sh)
	if(i < 0 || !may(id,sh,RIGHT_CREW))
		return
	new c = crew_find(sh[S_NUM],g_MMember[id])
	if(c < 0)
		return

	ArrayGetArray(g_Crew,c,cr)
	ArrayDeleteItem(g_Crew,c)
	new text[96]
	formatex(text,charsmax(text),"took %s off the crew",cr[C_MEMBER])
	st_begin()
	st_crew_off(sh[S_NUM],cr[C_MEMBER])
	st_log(sh[S_NUM],g_StKey[id],text)
	st_commit()

	say(id,"%s is off the crew of %s.",cr[C_NAME],sh[S_NAME])
	new who = player_by_key(cr[C_MEMBER])
	if(who && who != id)
		say(who,"You are off the crew of %s.",sh[S_NAME])
	if(rights_of(id,sh) & RIGHT_CREW)
		list_open(id,L_CREW)
}

crew_add(id,const key[],const name[])
{
	new sh[SHIP],i = menu_ship_of(id,sh)
	if(i < 0 || !may(id,sh,RIGHT_CREW))
		return

	new who = player_by_key(key)
	if(equali(key,sh[S_OWNER]) || (who && is_owner(who,sh)))
	{
		say(id,"That is the owner.")
		return
	}
	if(crew_find(sh[S_NUM],key) >= 0 || (who && crew_rights(who,sh)))
	{
		say(id,"That one is in the crew already.")
		return
	}

	new cr[CREW],text[96]
	cr[C_SHIP] = sh[S_NUM]
	copy(cr[C_MEMBER],charsmax(cr[C_MEMBER]),key)
	copy(cr[C_NAME],charsmax(cr[C_NAME]),name)
	clean_text(cr[C_NAME])
	cr[C_RIGHTS] = RIGHT_BOARD
	ArrayPushArray(g_Crew,cr)

	formatex(text,charsmax(text),"took %s into the crew",key)
	st_begin()
	st_crew(cr)
	st_log(sh[S_NUM],g_StKey[id],text)
	st_commit()

	say(id,"%s is in the crew of %s and may come aboard. Choose what else is allowed.",cr[C_NAME],sh[S_NAME])
	if(who && who != id)
		say(who,"You are in the crew of %s now.",sh[S_NAME])
	copy(g_MMember[id],charsmax(g_MMember[]),key)
	menu_member(id)
}

// ---- what he typed

public CmdText(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_Up || !g_StKnown[id])
		return PLUGIN_HANDLED

	new cmd[24],text[64],what = g_Ask[id]
	read_argv(0,cmd,charsmax(cmd))
	read_args(text,charsmax(text))
	remove_quotes(text)
	trim(text)

	// only the answer to the question he was asked last, about the ship it was asked for
	g_Ask[id] = A_NONE
	if(what == A_NONE || !text[0] || !is_user_alive(id) || g_AskShip[id] != g_MShip[id] || web_refuse(id))
		return PLUGIN_HANDLED

	if(what == A_RENAME && equal(cmd,"arp_ship_name"))
		do_rename(id,text)
	else if(what == A_SCUTTLE && equal(cmd,"arp_ship_scuttle"))
		do_scuttle(id,text)
	else if((what == A_TO_TEXT && equal(cmd,"arp_ship_to")) || (what == A_CREW_TEXT && equal(cmd,"arp_ship_crew")) || (what == A_GUEST_TEXT && equal(cmd,"arp_ship_guest")))
	{
		for(new i;text[i];i++)
			if(text[i] == '%' || text[i] == '\' || text[i] == '"' || text[i] == '|' || (text[i] > 0 && text[i] < 32))
			{
				say(id,"That is not an account or a xashid.")
				return PLUGIN_HANDLED
			}

		if(g_StCentral)
		{
			if(what == A_GUEST_TEXT)
				guest_invite(id,0,text)
			else
				central_find(id,what,text)
			return PLUGIN_HANDLED
		}

		new data[72]
		data[0] = get_user_userid(id)
		data[1] = what
		data[2] = g_MShip[id]
		copy(data[3],64,text)
		st_find(text,data,sizeof(data))
	}

	return PLUGIN_HANDLED
}

// The answer to st_find: somebody who has played here, or an account or xashid that has not yet
public StFound(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = find_player("k",data[0]),key[40],name[32],text[64]
	if(!id || !g_StKnown[id] || g_MShip[id] != data[2])
		return

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		log_amx("[ARP] ships: a name could not be looked up: %s",error)
		say(id,"The register does not answer. Try again.")
		return
	}

	copy(text,charsmax(text),data[3])
	if(SQL_NumResults(query) > 0)
	{
		SQL_ReadResult(query,0,key,charsmax(key))
		SQL_ReadResult(query,1,name,charsmax(name))
	}
	else if(is_str_num(text) && strlen(text) < 10 && str_to_num(text) > 0)
	{
		formatex(key,charsmax(key),"acct:%d",str_to_num(text))
		formatex(name,charsmax(name),"account %d",str_to_num(text))
	}
	else if((equali(text,"ID_",3) || equali(text,"STEAM_",6) || equali(text,"VALVE_",6)) && strlen(text) > 9 && strlen(text) < 36)
		copy(key,charsmax(key),text)
	else if(strlen(text) == 32 && is_hex(text))
		formatex(key,charsmax(key),"ID_%s",text)
	else
	{
		say(id,"Nobody called %s has played here. The account's number or the xashid works for anybody.",text)
		return
	}
	if(!name[0])
		copy(name,24,key)

	person_found(id,data[1],key,name)
}

person_found(id,what,const key[],const name[])
{
	if(what == A_CREW_TEXT)
		crew_add(id,key,name)
	else if(what == A_GUEST_TEXT)
		guest_local(id,key,name)
	else if(what == A_TO_TEXT)
	{
		copy(g_MKey[id],charsmax(g_MKey[]),key)
		copy(g_MWho[id],charsmax(g_MWho[]),name)
		menu_transfer(id)
	}
}

bool:is_hex(const text[])
{
	for(new i;text[i];i++)
		if(!((text[i] >= '0' && text[i] <= '9') || (text[i] >= 'a' && text[i] <= 'f') || (text[i] >= 'A' && text[i] <= 'F')))
			return false

	return true
}

do_rename(id,const typed[])
{
	new sh[SHIP],i = menu_ship_of(id,sh),name[32],text[96]
	if(i < 0)
		return
	if(!has_deed(id,sh))
	{
		say(id,"You need the deed in your hands for that.")
		return
	}
	if(!ship_name_ok(typed,name,26))
	{
		say(id,"A ship's name has 3 to 24 letters, digits, spaces and - ' . &")
		return
	}

	formatex(text,charsmax(text),"renamed from %s to %s",sh[S_NAME],name)
	copy(sh[S_NAME],charsmax(sh[S_NAME]),name)
	ArraySetArray(g_Ships,i,sh)
	st_begin()
	st_ship(i)
	st_log(sh[S_NUM],g_StKey[id],text)
	st_commit()
	say(id,"The ship is called %s now.",name)
}

// ---- scuttle

do_scuttle_ask(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh)
	if(i < 0 || !scuttle_ok(id,sh))
		return

	new what[96]
	switch(get_pcvar_num(p_ScuttlePay))
	{
		case 1: formatex(what,charsmax(what)," Its owner gets $%d.",scuttle_money(sh))
		case 2: formatex(what,charsmax(what)," %d Ship Scrap is left.",max(0,get_pcvar_num(p_ScuttleScrap)))
	}
	say(id,"%s is cut up, with everything in it.%s Type its name to do it.",sh[S_NAME],what)
	g_Ask[id] = A_SCUTTLE
	g_AskShip[id] = g_MShip[id]
	client_cmd(id,"messagemode arp_ship_scuttle")
}

scuttle_money(const sh[SHIP])
	return floatround(float(sh[S_PRICE]) * float(clamp(get_pcvar_num(p_ScuttleShare),0,100)) / 100.0)

bool:scuttle_ok(id,const sh[SHIP])
{
	if(!at_port(id,DOES_DOCK) || !may(id,sh,RIGHT_SCUTTLE))
		return false
	if(sh[S_LAW] & LAW_HELD)
	{
		say(id,"The police have impounded %s. It cannot be scuttled.",sh[S_NAME])
		return false
	}
	if(sh[S_COUNT] || (sh[S_STATE] == STATE_STASHED && ship_entity(sh[S_NUM])))
	{
		say(id,"%s is still moving.",sh[S_NAME])
		return false
	}

	return sh[S_STATE] == STATE_STASHED || docked_here(id,sh)
}

do_scuttle(id,const typed[])
{
	new sh[SHIP],i = menu_ship_of(id,sh),answer[128]
	if(i < 0 || !scuttle_ok(id,sh))
		return
	if(!equali(typed,sh[S_NAME]))
	{
		say(id,"That is not its name. %s stays as it is.",sh[S_NAME])
		return
	}

	new pay = get_pcvar_num(p_ScuttlePay) == 1 ? scuttle_money(sh) : 0,owner = player_by_key(sh[S_OWNER])
	if(pay && !owner && !g_StCentral)
	{
		// money for somebody who is being loaded right now would be overwritten when he is saved
		for(new p = 1;p <= MAX_PLAYERS;p++)
			if(is_user_connected(p) && !is_user_bot(p) && !g_StKnown[p])
			{
				say(id,"The register is busy. Try again in a moment.")
				return
			}
	}

	new Float:at[3],bool:docked = sh[S_STATE] == STATE_DOCKED
	if(docked)
	{
		new b = bay_index(sh[S_BAY])
		if(b >= 0)
			pev(g_BEnt[b],pev_origin,at)
		launch_cmd(answer,charsmax(answer),sh[S_ENT],sh[S_BAY],0,sh[S_NAME])
		if(!equal(answer,"ok",2))
		{
			say(id,equal(answer,"blocked",7) ? "Somebody is aboard. A ship is only scuttled empty." : "%s cannot be scuttled right now.",sh[S_NAME])
			return
		}
	}

	new text[64]
	formatex(text,charsmax(text),"scuttled, %d paid to the owner",pay)
	ship_gone(i,id,pay,owner,text)

	new scrap = get_pcvar_num(p_ScuttlePay) == 2 ? max(0,get_pcvar_num(p_ScuttleScrap)) : 0
	if(scrap && g_Scrap)
	{
		new pack = ARP_DropPack(id,g_Scrap,scrap)
		if(docked && pack && pev_valid(pack))
		{
			at[2] += 8.0
			entity_set_origin(pack,at)
			drop_to_floor(pack)
		}
	}

	announce("%s has been scuttled.",sh[S_NAME])
	if(pay && owner)
		say(owner,"$%d for what was left of %s is in your bank account.",pay,sh[S_NAME])
	else if(scrap)
		say(id,docked ? "The scrap lies in the bay." : "The scrap lies at your feet.")
}

// The ship is no more, with its crew list, its deed and what is in it. id: who did it, 0 nobody
ship_gone(i,id,pay,owner,const text[])
{
	new sh[SHIP],name[33]
	ArrayGetArray(g_Ships,i,sh)
	new olditem = sh[S_ITEM]
	deed_name(sh[S_DEED],name,32)
	sh[S_STATE] = STATE_GONE
	sh[S_CLAIM] = 0
	sh[S_MAP][0] = 0
	sh[S_BAY] = 0
	sh[S_FUEL] = 0
	sh[S_ENT] = 0
	ArraySetArray(g_Ships,i,sh)
	ship_cargo_lose(i)
	cargo_void(name,olditem)
	for(new c = ArraySize(g_Crew) - 1;c >= 0;c--)
		if(ArrayGetCell(g_Crew,c,C_SHIP) == sh[S_NUM])
			ArrayDeleteItem(g_Crew,c)

	st_begin()
	st_ship(i)
	st_deed_void(sh[S_DEED],name)
	st_crew_clear(sh[S_NUM])
	st_box_clear(sh[S_NUM],-1,0x7FFFFFFF)
	st_benches(sh[S_NUM])
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_StKnown[p] && is_user_connected(p) && olditem && ARP_GetUserItemNum(p,olditem) > 0)
			st_item(p,olditem,0)
	if(pay && owner)
		st_money(owner,ARP_GetUserBank(owner) + pay,ARP_GetUserWallet(owner))
	else if(pay)
	{
		ArraySetCell(g_Ships,i,pay,S_CREDIT)
		st_credit(sh[S_OWNER],pay)
	}
	st_log(sh[S_NUM],id ? g_StKey[id] : "",text)
	st_commit()

	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_StKnown[p] && is_user_connected(p) && olditem && ARP_GetUserItemNum(p,olditem) > 0)
		{
			ARP_SetUserItemNum(p,olditem,0)
			central_soon(p)
		}
	if(pay && owner)
	{
		ARP_SetUserBank(owner,ARP_GetUserBank(owner) + pay)
		central_soon(owner)
	}
	recall_check(i)
}

// ---------------------------------------------------------------------------------------------------------------------- the console, other plugins

public CmdList()
{
	if(!g_Up)
	{
		server_print("ships: off")
		return PLUGIN_HANDLED
	}

	for(new k;k < g_KNum;k++)
		server_print("kind %s: %s, class %d, $%d, %d x %d x %d%s",g_KName[k],g_KBsp[k],g_KClass[k],g_KPrice[k],g_KSize[k][0],g_KSize[k][1],g_KSize[k][2],
			g_KSize[k][0] ? "" : " (not on this map)")
	for(new b;b < g_BNum;b++)
		server_print("bay %d: class %d, %d x %d x %d%s",g_BBay[b],g_BClass[b],g_BSize[b][0],g_BSize[b][1],g_BSize[b][2],bay_taken(g_BBay[b]) ? ", taken" : "")
	for(new i,num = ArraySize(g_Ships);i < num;i++)
	{
		new sh[SHIP],place[48]
		ArrayGetArray(g_Ships,i,sh)
		if(sh[S_STATE] == STATE_GONE)
			continue
		ship_where(sh,place,charsmax(place))
		server_print("ship %d: %s, %s, owner %s (%s), deed %d, %s, fuel %d, cargo %d",sh[S_NUM],sh[S_NAME],sh[S_KINDNAME],sh[S_OWNERNAME],sh[S_OWNER],sh[S_DEED],place,
			sh[S_FUEL],cargo_count(sh[S_NUM]))
	}

	return PLUGIN_HANDLED
}

public _ARP_ShipRight(plugin,params)
{
	new id = get_param(1),i = ship_find(get_param(2)),sh[SHIP]
	if(i < 0 || id < 1 || id > MAX_PLAYERS)
		return 0
	ArrayGetArray(g_Ships,i,sh)

	return rights_of(id,sh)
}

public _ARP_ShipName(plugin,params)
{
	new i = ship_find(get_param(1)),sh[SHIP]
	if(i < 0)
		return 0
	ArrayGetArray(g_Ships,i,sh)
	set_string(2,sh[S_NAME],get_param(3))

	return 1
}

// ---------------------------------------------------------------------------------------------------------------------- the hold, the crates, the tank
//
// What is in a ship is in g_Cargo, for every ship, docked or stashed, and each change of it goes into the books at once, in one step with the player who made it. While a ship
// stands in its bay, ARP_Inventory has a container for its hold and one for each crate (ApolloRP_H9Box.inc), filled from g_Cargo. Those hold nothing of their own: they go when
// the ship goes, or when the server dies, and nothing is lost with them.
//
// An item that this map does not have (a kind of a plugin that is not loaded) is kept on a cell from PARK up, where no window shows it, until a map has it again.

public ARP_BoxAsk(id,ent,what,cell,item,boxnum,idnum)
{
	new num = box_ship(ent),i = ship_find(num),sh[SHIP],name[33]
	if(i < 0)
		return 0
	if(web_refuse(id))
		return 1

	ArrayGetArray(g_Ships,i,sh)
	if(!g_StKnown[id] || !(rights_of(id,sh) & RIGHT_CARGO))
	{
		say(id,"You may not use the hold and the crates of %s.",sh[S_NAME])
		no_sound(id)
		return 1
	}
	if(what == BOX_OPEN)
		return 0

	new box = pev(ent,pev_iuser3)
	ARP_GetItemKey(item,name,32)
	cargo_set(num,box,cell,name,boxnum)

	st_begin()
	st_cell(num,box,cell,name,boxnum)
	st_item(id,item,idnum)
	st_commit()
	central_soon(id)

	return 0
}

// From one of the cells of the hold or a crate to another: both cells are written in one step
public ARP_BoxMove(id,ent,from,to,num)
{
	new ship = box_ship(ent),i = ship_find(ship),sh[SHIP]
	if(i < 0)
		return 0
	if(web_refuse(id))
		return 1

	ArrayGetArray(g_Ships,i,sh)
	if(!g_StKnown[id] || !(rights_of(id,sh) & RIGHT_CARGO))
	{
		say(id,"You may not use the hold and the crates of %s.",sh[S_NAME])
		no_sound(id)
		return 1
	}

	new box = pev(ent,pev_iuser3),fitem,fnum,titem,tnum,fname[33],tname[33]
	box_moved(ent,from,to,num,fitem,fnum,titem,tnum)
	if(fnum > 0)
		ARP_GetItemKey(fitem,fname,32)
	if(tnum > 0)
		ARP_GetItemKey(titem,tname,32)
	cargo_set(ship,box,from,fname,fnum)
	cargo_set(ship,box,to,tname,tnum)

	st_begin()
	st_cell(ship,box,from,fname,fnum)
	st_cell(ship,box,to,tname,tnum)
	st_commit()

	return 0
}

// A game without the inventory window gets menus
public ARP_BoxMenu(id,ent)
{
	if(box_ship(ent) < 1 || !g_StKnown[id] || web_refuse(id))
		return

	g_MBox[id] = ent
	menu_box(id)
}

// The number of the ship a container belongs to, 0 for none of ours
box_ship(ent)
{
	if(!g_Up || ent < 1 || !pev_valid(ent))
		return 0

	for(new b = ArraySize(g_Boxes) - 1;b >= 0;b--)
		if(ArrayGetCell(g_Boxes,b) == ent)
			return pev(ent,pev_iuser2)

	return 0
}

cargo_set(ship,box,cell,const item[],num)
{
	new ca[CARGO],at = -1
	for(new c = ArraySize(g_Cargo) - 1;c >= 0 && at < 0;c--)
		if(ArrayGetCell(g_Cargo,c,G_SHIP) == ship && ArrayGetCell(g_Cargo,c,G_BOX) == box && ArrayGetCell(g_Cargo,c,G_CELL) == cell)
			at = c

	if(num < 1)
	{
		if(at >= 0)
			ArrayDeleteItem(g_Cargo,at)
		return
	}

	ca[G_SHIP] = ship
	ca[G_BOX] = box
	ca[G_CELL] = cell
	copy(ca[G_ITEM],charsmax(ca[G_ITEM]),item)
	ca[G_NUM] = num
	if(at >= 0)
		ArraySetArray(g_Cargo,at,ca)
	else
		ArrayPushArray(g_Cargo,ca)
}

bool:cargo_used(ship,box,cell)
{
	for(new c = ArraySize(g_Cargo) - 1;c >= 0;c--)
		if(ArrayGetCell(g_Cargo,c,G_SHIP) == ship && ArrayGetCell(g_Cargo,c,G_BOX) == box && ArrayGetCell(g_Cargo,c,G_CELL) == cell)
			return true

	return false
}

// Everything in a ship, written whole: part of the change that is being made
ship_cargo_rows(i)
{
	new num = ArrayGetCell(g_Ships,i,S_NUM),ca[CARGO],name[68],bool:first = true
	st_box_clear(num,-1,0x7FFFFFFF)
	st_benches(num)
	if(ArrayGetCell(g_Ships,i,S_STATE) == STATE_GONE)
		return

	for(new c = ArraySize(g_Cargo) - 1;c >= 0;c--)
	{
		if(ArrayGetCell(g_Cargo,c,G_SHIP) != num)
			continue
		ArrayGetArray(g_Cargo,c,ca)
		st_quote(name,charsmax(name),ca[G_ITEM])
		if(first)
			st_add("INSERT INTO arp_h9_ship_cargo (ship,box,cell,item,num) VALUES ")
		st_add("%s(%d,%d,%d,'%s',%d)",first ? "" : ",",num,ca[G_BOX],ca[G_CELL],name,ca[G_NUM])
		first = false
	}
	if(!first)
		st_add(";")
}

// The items this map has go into cells, the others onto parked ones
cargo_sort(num)
{
	new ca[CARGO],bool:any
	for(new c,total = ArraySize(g_Cargo);c < total;c++)
	{
		if(ArrayGetCell(g_Cargo,c,G_SHIP) != num)
			continue
		ArrayGetArray(g_Cargo,c,ca)

		new bool:known = item_find(ca[G_ITEM]) > 0,to = -1
		if(known == (ca[G_CELL] < PARK))
			continue

		if(!known)
			for(to = PARK;cargo_used(num,ca[G_BOX],to);)
				to++
		else
			for(new cell,cells = box_cells(num,ca[G_BOX]);cell < cells && to < 0;cell++)
				if(!cargo_used(num,ca[G_BOX],cell))
					to = cell

		if(to >= 0)
		{
			ArraySetCell(g_Cargo,c,to,G_CELL)
			any = true
		}
	}

	if(any)
	{
		st_begin()
		st_touch(num)
		ship_cargo_rows(ship_find(num))
		st_commit()
	}
}

box_cells(num,box)
{
	new i = ship_find(num),k = i < 0 ? -1 : ArrayGetCell(g_Ships,i,S_KIND)

	return k < 0 ? 0 : box ? g_KCrate[k] : g_KHold[k]
}

item_find(const name[])
	return max(0,ARP_ItemByKey(name))

// A deed that is void leaves every hold
cargo_void(const name[],item)
{
	if(item && g_HaveBox)
		ARP_BoxVoid(item)
	for(new c = ArraySize(g_Cargo) - 1;c >= 0;c--)
	{
		new ca[CARGO]
		ArrayGetArray(g_Cargo,c,ca)
		if(!equali(ca[G_ITEM],name))
			continue

		ArrayDeleteItem(g_Cargo,c)
		for(new b = ArraySize(g_Boxes) - 1;b >= 0;b--)
		{
			new ent = ArrayGetCell(g_Boxes,b)
			if(pev_valid(ent) && pev(ent,pev_iuser2) == ca[G_SHIP] && pev(ent,pev_iuser3) == ca[G_BOX] && ca[G_CELL] < PARK)
				ARP_BoxSet(ent,ca[G_CELL],item,0)
		}
	}
}

// The ship stands in its bay: its hold and its crates can be opened, and its tank can be filled
ship_open_up(i,num)
{
	new k = ArrayGetCell(g_Ships,i,S_KIND),Float:at[3],name[33],sh[SHIP]
	if(k < 0)
		return
	ArrayGetArray(g_Ships,i,sh)

	if(marker(num,"ship_fuel",0,at))
	{
		in_reach(at)
		copy(name,32,"Fuel port")
		new port = ARP_RegisterNpc(name,at,0.0,g_NoModel,"_FuelPort",1)
		if(pev_valid(port))
		{
			set_pev(port,pev_iuser2,num)
			ArraySetCell(g_Ships,i,port,S_PORT)
		}
	}

	// the hold opens there in a ship that has no marker of its own for it
	new Float:hold[3]
	if(marker(num,"ship_terminal",0,at) && (!g_KHold[k] || marker(num,"ship_cargo",0,hold)))
	{
		copy(name,32,"Ship terminal")
		new term = ARP_RegisterNpc(name,at,0.0,g_NoModel,"_Terminal",1)
		if(pev_valid(term))
		{
			set_pev(term,pev_iuser2,num)
			ArraySetCell(g_Ships,i,term,S_TERM)
		}
	}

	// the transporter pad (its marker ship_transporter: the console beside it): beams down to what the ship is in orbit of
	if(marker(num,"ship_transporter",0,at))
	{
		copy(name,32,"Transporter pad")
		new pad = ARP_RegisterNpc(name,at,0.0,g_NoModel,"_Pad",1)
		if(pev_valid(pad))
		{
			set_pev(pad,pev_iuser2,num)
			ArrayPushCell(g_Pads,pad)
		}
	}

	// the crafting benches that were set down aboard stand where they were in it (ARP_H9Craft)
	benches_show(num)

	if(!g_HaveBox)
		return

	cargo_sort(num)
	if(g_KHold[k] && (marker(num,"ship_cargo",0,at) || marker(num,"ship_terminal",0,at)))
	{
		formatex(name,32,"Hold of %s",sh[S_NAME])
		box_make(num,0,name,at,g_KHold[k],"")
	}
	if(g_KCrate[k])
		for(new c = 1;c <= SH_CRATES;c++)
			if(marker(num,"ship_crate",c,at))
			{
				formatex(name,32,"Crate %d",c)
				box_make(num,c,name,at,g_KCrate[k],g_KCrateModel[k])
			}
}

// Where a ship has one of its markers (an info_target of its BSP)
bool:marker(num,const name[],which,Float:at[3])
{
	new full[64]
	if(which)
		formatex(full,charsmax(full),"h9ship%d_%s_%d",num,name,which)
	else
		formatex(full,charsmax(full),"h9ship%d_%s",num,name)

	new e = find_ent_by_tname(-1,full)
	if(!e)
		return false
	pev(e,pev_origin,at)

	return true
}

// ARP's use key reaches 100 units from the middle of a player: a marker that hangs high on a wall is taken down to his height, over the same spot of the deck
in_reach(Float:at[3])
{
	new Float:down[3],Float:part
	down = at
	down[2] -= 512.0
	engfunc(EngFunc_TraceLine,at,down,IGNORE_MONSTERS,0,0)
	get_tr2(0,TR_flFraction,part)
	if(part < 1.0 && part * 512.0 > 80.0)
		at[2] += 48.0 - part * 512.0
}

box_make(num,box,const name[],const Float:at[3],cells,const model[])
{
	new Float:spot[3]
	spot = at

	// a crate with a model stands on the deck under its marker
	if(model[0])
	{
		new Float:down[3],Float:part
		down = at
		down[2] -= 128.0
		engfunc(EngFunc_TraceLine,at,down,IGNORE_MONSTERS,0,0)
		get_tr2(0,TR_flFraction,part)
		if(part < 1.0)
			get_tr2(0,TR_vecEndPos,spot)
	}

	new key[32]
	formatex(key,charsmax(key),g_StCentral ? "cship:%d:%d" : "ship:%d:%d",num,box)
	new ent = ARP_BoxMake(name,spot,cells,model,key)
	if(!ent)
	{
		log_amx("[ARP] ships: no container could be made for ship %d, %s: what is in it stays in the books",num,name)
		return
	}
	set_pev(ent,pev_iuser2,num)
	set_pev(ent,pev_iuser3,box)
	if(model[0])
	{
		set_pev(ent,pev_solid,SOLID_BBOX)
		engfunc(EngFunc_SetSize,ent,Float:{-20.0,-20.0,0.0},Float:{20.0,20.0,40.0})
	}
	ArrayPushCell(g_Boxes,ent)

	for(new c = ArraySize(g_Cargo) - 1;c >= 0;c--)
	{
		new ca[CARGO]
		ArrayGetArray(g_Cargo,c,ca)
		if(ca[G_SHIP] == num && ca[G_BOX] == box && ca[G_CELL] < PARK)
			ARP_BoxSet(ent,ca[G_CELL],item_find(ca[G_ITEM]),ca[G_NUM])
	}
}

// The ship goes: the windows that show its hold are closed, and the containers go. What was in them is in g_Cargo and in the books. Its benches go
// with it, and stand again where it comes to rest next.
ship_cargo_drop(i)
{
	new num = ArrayGetCell(g_Ships,i,S_NUM),port = ArrayGetCell(g_Ships,i,S_PORT)
	benches_hide(num)
	for(new b = ArraySize(g_Boxes) - 1;b >= 0;b--)
	{
		new ent = ArrayGetCell(g_Boxes,b)
		if(pev_valid(ent) && pev(ent,pev_iuser2) != num)
			continue
		ArrayDeleteItem(g_Boxes,b)
		ARP_BoxFree(ent)
	}

	if(port && pev_valid(port))
		remove_entity(port)
	port = ArrayGetCell(g_Ships,i,S_TERM)
	if(port && pev_valid(port))
		remove_entity(port)
	for(new p = ArraySize(g_Pads) - 1;p >= 0;p--)
	{
		new pad = ArrayGetCell(g_Pads,p)
		if(pev_valid(pad) && pev(pad,pev_iuser2) != num)
			continue
		ArrayDeleteItem(g_Pads,p)
		if(pev_valid(pad))
			remove_entity(pad)
	}
	ArraySetCell(g_Ships,i,0,S_TERM)
	ArraySetCell(g_Ships,i,0,S_PORT)
	ArraySetCell(g_Ships,i,0,S_OPEN)
}

ship_cargo_lose(i)
{
	new num = ArrayGetCell(g_Ships,i,S_NUM)
	ship_cargo_drop(i)
	benches_drop(num)
	for(new c = ArraySize(g_Cargo) - 1;c >= 0;c--)
		if(ArrayGetCell(g_Cargo,c,G_SHIP) == num)
			ArrayDeleteItem(g_Cargo,c)
}

cargo_count(num)
{
	new items
	for(new c = ArraySize(g_Cargo) - 1;c >= 0;c--)
		if(ArrayGetCell(g_Cargo,c,G_SHIP) == num)
			items += ArrayGetCell(g_Cargo,c,G_NUM)

	return items
}

// ---- menus for a game without the window

menu_box(id)
{
	new ent = g_MBox[id],num = box_ship(ent),name[33]
	if(num < 1)
		return

	pev(ent,pev_noise,name,32)
	menu_begin(id,name)
	menu_gap()
	menu_row(id,A_BOX_TAKE,0,"Take out")
	menu_row(id,A_BOX_PUT,0,"Put in")
	menu_show(id,"arpship.box")
}

// What the two lists hold: the cells of the container, the items he has
box_list(id,type)
{
	new ent = g_MBox[id],item,num
	if(type == L_TAKE)
	{
		for(new c;ARP_BoxGet(ent,c,item,num);c++)
			if(item)
				list_add(id,c)
	}
	else
		for(new k = 1;ARP_ValidItemId(k);k++)
			if(ARP_GetUserItemNum(id,k) > 0)
				list_add(id,k)
}

box_row(id,type,what)
{
	new item = what,num,name[33]
	if(type == L_TAKE)
		ARP_BoxGet(g_MBox[id],what,item,num)
	else
		num = ARP_GetUserItemNum(id,what)

	if(!item)
		return
	ARP_GetItemName(item,name,32)
	menu_row(id,A_PICK,what,"%s  x %d",name,num)
}

box_pick(id,type,what)
{
	new ent = g_MBox[id],item,num,moved,name[33]
	if(box_ship(ent) < 1)
	{
		say(id,"It is gone.")
		return
	}

	if(type == L_TAKE)
	{
		if(!ARP_BoxGet(ent,what,item,num) || !item)
		{
			list_page(id)
			return
		}
		ARP_GetItemName(item,name,32)
		moved = ARP_BoxTake(id,ent,what,num)
	}
	else
	{
		if(!ARP_ValidItemId(what))
			return
		num = ARP_GetUserItemNum(id,what)
		ARP_GetItemName(what,name,32)
		moved = ARP_BoxPut(id,ent,what,num)
	}

	if(moved < 1)
		say(id,type == L_TAKE ? "%s: you have no room, or you stand too far away." : "%s: there is no room in there, or you stand too far away.",name)
	else
	{
		say(id,type == L_TAKE ? "You took %d %s." : "You put in %d %s.",moved,name)
		list_page(id)
	}
}

// ---- fuel

public _Fuel(id,ItemId)
{
	#pragma unused ItemId

	say(id,"A canister of ship fuel. Pour it into a ship at its fuel port.")
}

// The fuel port of a ship in its bay
public _FuelPort(id,ent)
{
	if(!is_user_alive(id) || !pev_valid(ent))
		return PLUGIN_HANDLED
	if(!g_Up || !g_StKnown[id])
	{
		say(id,"The ship's computer does not answer yet. Try it again in a moment.")
		no_sound(id)
		return PLUGIN_HANDLED
	}

	if(web_refuse(id))
		return PLUGIN_HANDLED
	g_MShip[id] = pev(ent,pev_iuser2)
	menu_tank(id)

	return PLUGIN_HANDLED
}

// He stands at the fuel port of this ship and may use it
bool:at_tank(id,const sh[SHIP])
{
	if(!sh[S_PORT] || !pev_valid(sh[S_PORT]) || !is_user_alive(id) || !ARP_NpcDistance(id,sh[S_PORT]))
		return false

	return may(id,sh,RIGHT_FUEL)
}

// How many of his canisters fit into the tank, whole
tank_takes(id,const sh[SHIP])
{
	new unit = max(1,get_pcvar_num(p_FuelUnit)),tank = sh[S_KIND] < 0 ? 0 : g_KTank[sh[S_KIND]]

	return min(ARP_GetUserItemNum(id,g_Fuel),max(0,tank - sh[S_FUEL]) / unit)
}

menu_tank(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh)
	if(i < 0 || !at_tank(id,sh))
		return

	new have = ARP_GetUserItemNum(id,g_Fuel),fits = tank_takes(id,sh)
	menu_begin(id,"Fuel port")
	menu_line("%s: %d of %d in the tank",sh[S_NAME],sh[S_FUEL],g_KTank[sh[S_KIND]])
	menu_line("You have %d canister%s of %d.",have,have == 1 ? "" : "s",max(1,get_pcvar_num(p_FuelUnit)))
	menu_gap()
	menu_row(id,fits > 0 ? A_TANK : A_NONE,1,"Load one")
	menu_row(id,fits > 1 ? A_TANK : A_NONE,fits,"Load %d",max(fits,0))
	menu_show(id,"arpship.tank")
}

do_tank(id,count)
{
	new sh[SHIP],i = menu_ship_of(id,sh)
	if(i < 0 || !at_tank(id,sh))
		return

	new n = min(count,tank_takes(id,sh)),have = ARP_GetUserItemNum(id,g_Fuel)
	if(n < 1)
	{
		say(id,"Nothing more fits into the tank, or you have no fuel.")
		return
	}

	sh[S_FUEL] += n * max(1,get_pcvar_num(p_FuelUnit))
	ArraySetCell(g_Ships,i,sh[S_FUEL],S_FUEL)
	st_begin()
	st_ship(i)
	st_item(id,g_Fuel,have - n)
	st_commit()
	ARP_SetUserItemNum(id,g_Fuel,have - n)
	central_soon(id)

	say(id,"%s has %d of %d fuel.",sh[S_NAME],sh[S_FUEL],g_KTank[sh[S_KIND]])
	menu_tank(id)
}

do_fuel(id,count)
{
	if(!at_port(id,DOES_FUEL) || count < 1)
		return

	new price = max(0,get_pcvar_num(p_FuelPrice)),bank,wallet,town[H9TR_TOWN_LEN],tax = price > 1000000 ? 0 : port_tax(g_MPort[id],count * price,town)
	if(price > 1000000 || !can_pay(id,count * price + tax,bank,wallet))
	{
		say(id,"That costs $%d. You do not have the money.",count * price + tax)
		return
	}
	if(ARP_InvRoom(id,g_Fuel,count) < count)
	{
		say(id,"Your inventory has no room for %d.",count)
		return
	}

	new have = ARP_GetUserItemNum(id,g_Fuel)
	st_begin()
	st_item(id,g_Fuel,have + count)
	st_money(id,bank,wallet)
	st_commit()
	set_money(id,bank,wallet)
	ARP_SetUserItemNum(id,g_Fuel,have + count)
	central_soon(id)
	port_tax_paid(town,tax)

	say(id,"You bought %d canister%s of ship fuel for $%d%s.",count,count == 1 ? "" : "s",count * price + tax,tax ? ", tax included" : "")
	menu_qty(id,Q_FUEL)
}

// ---------------------------------------------------------------------------------------------------------------------- space suits and oxygen
//
// A port with "suit" in its does line (the Dock Master of h9_tsrp_hive) sells ARP_Uniforms' Space Suit, Softsuit and Oxygen Tank, while arp_h9_spacesuit is 1. The
// prices are arp_h9_spacesuit_price, arp_h9_softsuit_price and arp_h9_oxygen_tank_price (ARP_Uniforms' cvars, docs\ARP_UNIFORMS.txt, 12).

new const g_TankCounts[] = {1,5}

// the item: 0 the Space Suit, 1 the Oxygen Tank, 2 the Softsuit; 0 when ARP_Uniforms has none or suits are off
suit_item(which)
{
	if(get_cvar_num("arp_h9_spacesuit") < 1 || is_plugin_loaded("ARP_Uniforms.amxx",true) < 0 || callfunc_begin("H9_SpaceItem","ARP_Uniforms.amxx") != 1)
		return 0

	callfunc_push_int(which)

	return callfunc_end()
}

suit_price(which)
	return clamp(get_cvar_num(which == 1 ? "arp_h9_oxygen_tank_price" : which == 2 ? "arp_h9_softsuit_price" : "arp_h9_spacesuit_price"),0,1000000)

// count 0: a space suit, or with soft the softsuit; else that many oxygen tanks
do_suit(id,count,bool:soft = false)
{
	if(!at_port(id,DOES_SUIT) || count < 0 || count > 5)
		return

	new which = count ? 1 : soft ? 2 : 0
	new item = suit_item(which),n = count ? count : 1,cost = n * suit_price(which),bank,wallet,town[H9TR_TOWN_LEN],tax = port_tax(g_MPort[id],cost,town)
	if(!item)
		return
	cost += tax
	if(!can_pay(id,cost,bank,wallet))
	{
		say(id,"That costs $%d. You do not have the money.",cost)
		return
	}
	if(ARP_InvRoom(id,item,n) < n)
	{
		say(id,"Your inventory has no room for %s.",count ? "them" : soft ? "a softsuit" : "a space suit")
		return
	}

	new have = ARP_GetUserItemNum(id,item)
	st_begin()
	st_item(id,item,have + n)
	st_money(id,bank,wallet)
	st_commit()
	set_money(id,bank,wallet)
	ARP_SetUserItemNum(id,item,have + n)
	central_soon(id)
	port_tax_paid(town,tax)

	if(count)
		say(id,"You bought %d oxygen tank%s for $%d. Use one from your items to fill your suit's air.",n,n == 1 ? "" : "s",cost)
	else
		say(id,"You bought a %s for $%d. Use it from your items to put it on.",soft ? "softsuit" : "space suit",cost)
	if(count)
		menu_qty(id,Q_TANK)
	else
		menu_buys(id)
}

// ---------------------------------------------------------------------------------------------------------------------- mining gear
//
// A port with "mining" in its does line sells ARP_TS' Mining Laser (weapon 45, only where the game DLL has it: the cvar h9_mininglaser) and its Mining Cells,
// for arp_h9_ships_laser_price and arp_h9_ships_cells_price a pack (docs\ARP_MINING.txt).

// the item: 0 the Mining Laser, 1 a pack of Mining Cells; 0 when the game or ARP_TS has none
gear_item(which)
{
	if(!cvar_exists("h9_mininglaser") || get_cvar_num("h9_mininglaser") < 1)
		return 0

	return item_find(which ? "Mining Cells Ammo" : "Mining Laser")
}

gear_price(which)
	return clamp(get_pcvar_num(which ? p_CellPrice : p_LaserPrice),0,1000000)

// count 0: the Mining Laser; else that many packs of Mining Cells
do_gear(id,count)
{
	if(!at_port(id,DOES_MINING) || count < 0 || count > 5)
		return

	new item = gear_item(count ? 1 : 0),n = count ? count : 1,cost = n * gear_price(count ? 1 : 0),bank,wallet,town[H9TR_TOWN_LEN],tax = port_tax(g_MPort[id],cost,town)
	if(!item)
		return
	cost += tax
	if(!can_pay(id,cost,bank,wallet))
	{
		say(id,"That costs $%d. You do not have the money.",cost)
		return
	}
	if(ARP_InvRoom(id,item,n) < n)
	{
		say(id,"Your inventory has no room for %s.",count ? "them" : "a mining laser")
		return
	}

	new have = ARP_GetUserItemNum(id,item)
	st_begin()
	st_item(id,item,have + n)
	st_money(id,bank,wallet)
	st_commit()
	set_money(id,bank,wallet)
	ARP_SetUserItemNum(id,item,have + n)
	central_soon(id)
	port_tax_paid(town,tax)

	if(count)
		say(id,"You bought %d pack%s of mining cells for $%d.",n,n == 1 ? "" : "s",cost)
	else
		say(id,"You bought a mining laser for $%d. Use it from your items to hold it.",cost)
	if(count)
		menu_qty(id,Q_CELLS)
	else
		menu_buys(id)
}

// ---------------------------------------------------------------------------------------------------------------------- the Buy page
//
// Everything a Dock Master sells on one short page, a row an item and its price; how many is asked after the pick.

#define BUYS_ANY (DOES_SELL | DOES_FUEL | DOES_SUIT | DOES_MINING)

// H9: the sales tax of a port (ARP_H9Treasury, docs\ARP_TREASURY.txt): the per cent of the holder of the town the port is nearest, on top of what the Dock Master sells. The tax on an
// amount (0 for none), and the town in town[]
port_tax(p,amount,town[H9TR_TOWN_LEN])
{
	town[0] = 0
	if(p < 0 || p >= g_PNum || amount < 1)
		return 0

	new pct = h9_treasury_sales(g_POrigin[p],0,town,H9TR_TOWN_LEN - 1)

	return town[0] ? h9_tax_of(amount,pct) : 0
}

// the per cent alone, for the titles
port_pct(p)
{
	new town[H9TR_TOWN_LEN]
	if(p < 0 || p >= g_PNum)
		return 0

	new pct = h9_treasury_sales(g_POrigin[p],0,town,H9TR_TOWN_LEN - 1)

	return town[0] ? pct : 0
}

port_tax_paid(const town[],tax)
{
	if(tax > 0)
		h9_treasury_credit(town,tax,H9TR_SALES)
}

// a price as a row of the Buy page shows it: "$50" or "$50 +$3 tax", then what follows it (" a canister")
price_text(p,price,const after[],out[],len)
{
	new town[H9TR_TOWN_LEN],tax = port_tax(p,price,town)
	if(tax > 0)
		formatex(out,len,"$%d +$%d tax%s",price,tax,after)
	else
		formatex(out,len,"$%d%s",price,after)
}

// "Buy", or "Buy - 5% tax"
buy_title(p,out[],len)
{
	new pct = port_pct(p)
	if(pct > 0)
		formatex(out,len,"Buy - %d%% tax",pct)
	else
		copy(out,len,"Buy")
}

bool:port_buys(p)
{
	new d = g_PDoes[p]
	return (d & (DOES_SELL | DOES_FUEL)) || ((d & DOES_SUIT) && suit_item(0)) || ((d & DOES_MINING) && (gear_item(0) || gear_item(1)))
}

menu_buys(id)
{
	if(!at_port(id,BUYS_ANY))
		return

	new p = g_MPort[id],d = g_PDoes[p],title[24],pr[40]
	buy_title(p,title,charsmax(title))
	menu_begin(id,title)
	menu_gap()
	if(d & DOES_SELL)
		menu_row(id,A_SHOP,0,"Ships")
	if(d & DOES_FUEL)
	{
		price_text(p,max(0,get_pcvar_num(p_FuelPrice)),port_pct(p) > 0 ? "" : " a canister",pr,charsmax(pr))
		menu_row(id,A_QTY,Q_FUEL,"Ship fuel  %s",pr)
	}
	if((d & DOES_SUIT) && suit_item(0))
	{
		price_text(p,suit_price(0),"",pr,charsmax(pr))
		menu_row(id,A_SUIT_BUY,0,"Space suit  %s",pr)
		if(suit_item(2))
		{
			// what makes it cheap is said before he buys it
			new store = clamp(get_cvar_num("arp_h9_softsuit_store"),1,100),Float:use = floatclamp(get_cvar_float("arp_h9_softsuit_use"),0.1,10.0)
			price_text(p,suit_price(2),"",pr,charsmax(pr))
			menu_row(id,A_SOFT_BUY,0,"Softsuit  %s",pr)
			menu_line("Cheap: %d%% of the air, used %.1fx as fast, %.1f min.",store,use,get_cvar_float("arp_h9_oxygen_minutes") * store / 100.0 / use)
		}
		if(suit_item(1))
		{
			price_text(p,suit_price(1),"",pr,charsmax(pr))
			menu_row(id,A_QTY,Q_TANK,"Oxygen tank  %s",pr)
		}
	}
	if(d & DOES_MINING)
	{
		if(gear_item(0))
		{
			price_text(p,gear_price(0),"",pr,charsmax(pr))
			menu_row(id,A_GEAR,0,"Mining laser  %s",pr)
		}
		if(gear_item(1))
		{
			price_text(p,gear_price(1),port_pct(p) > 0 ? "" : " a pack",pr,charsmax(pr))
			menu_row(id,A_QTY,Q_CELLS,"Mining cells  %s",pr)
		}
	}
	menu_gap()
	menu_row(id,A_PORT,0,"Back")
	menu_show(id,"arpship.buy")
}

// the line of a page of how many that names the tax
qty_tax_line(p)
{
	new pct = port_pct(p),town[H9TR_TOWN_LEN],name[32]
	if(pct < 1 || p < 0 || p >= g_PNum)
		return
	h9_treasury_sales(g_POrigin[p],0,town,H9TR_TOWN_LEN - 1)
	h9_treasury_town_name(town,name,charsmax(name))
	menu_line("%d%% sales tax to %s on top.",pct,name)
}

// how many of a row of the Buy page
menu_qty(id,what)
{
	new pr[40]
	switch(what)
	{
		case Q_FUEL:
		{
			if(!at_port(id,DOES_FUEL))
				return

			new price = max(0,get_pcvar_num(p_FuelPrice))
			menu_begin(id,"Ship fuel")
			menu_line("A canister holds %d and costs $%d.",max(1,get_pcvar_num(p_FuelUnit)),price)
			qty_tax_line(g_MPort[id])
			menu_gap()
			for(new c;c < sizeof(g_FuelCounts);c++)
			{
				price_text(g_MPort[id],g_FuelCounts[c] * price,"",pr,charsmax(pr))
				menu_row(id,A_FUEL,g_FuelCounts[c],"%d canister%s  %s",g_FuelCounts[c],g_FuelCounts[c] == 1 ? "" : "s",pr)
			}
		}
		case Q_TANK:
		{
			if(!at_port(id,DOES_SUIT) || !suit_item(1))
				return

			new price = suit_price(1)
			menu_begin(id,"Oxygen")
			menu_line("An oxygen tank fills a space suit or a softsuit.")
			qty_tax_line(g_MPort[id])
			menu_gap()
			for(new c;c < sizeof(g_TankCounts);c++)
			{
				price_text(g_MPort[id],g_TankCounts[c] * price,"",pr,charsmax(pr))
				menu_row(id,A_SUIT_BUY,g_TankCounts[c],"%d oxygen tank%s  %s",g_TankCounts[c],g_TankCounts[c] == 1 ? "" : "s",pr)
			}
		}
		case Q_CELLS:
		{
			if(!at_port(id,DOES_MINING) || !gear_item(1))
				return

			new price = gear_price(1)
			menu_begin(id,"Mining cells")
			menu_line("Cells for the Mining Laser, $%d a pack.",price)
			qty_tax_line(g_MPort[id])
			menu_gap()
			for(new c;c < sizeof(g_TankCounts);c++)
			{
				price_text(g_MPort[id],g_TankCounts[c] * price,"",pr,charsmax(pr))
				menu_row(id,A_GEAR,g_TankCounts[c],"%d pack%s  %s",g_TankCounts[c],g_TankCounts[c] == 1 ? "" : "s",pr)
			}
		}
		default: return
	}
	menu_row(id,A_BUYS,0,"Back")
	menu_show(id,"arpship.qty")
}

// ---------------------------------------------------------------------------------------------------------------------- smugglers and the police
//
// A smuggler's transponder is bought as an item and installed by the Dock Master of a port, in a ship that is docked there. While it is switched on, landings and departures are told to
// the crew and the people aboard, and to nobody else. The police inspect a docked ship at the same counter, and so do the members of the faction that holds the town the port lies in
// (h9_is_law): what they see is the transponder and the contraband in the hold and the crates (ARP_H9Wanted says what that is). They can take both, and impound the ship: it is cleared,
// stashed, and stays so until arp_h9_ships_impound is paid at a spaceport.

bool:law_on()
	return get_pcvar_num(p_Smuggle) > 0

bool:law_quiet(const sh[SHIP])
	return law_on() && (sh[S_LAW] & LAW_FITTED) && (sh[S_LAW] & LAW_QUIET)

law_fee()
	return max(0,get_pcvar_num(p_Impound))

// It stands in a bay that the port of his menu reaches, and nothing is happening to it
bool:law_here(id,const sh[SHIP])
	return sh[S_STATE] == STATE_DOCKED && !sh[S_AWAY] && sh[S_OPEN] && !sh[S_COUNT] && sh[S_ENT] && equali(sh[S_MAP],g_Map) && port_reaches(g_MPort[id],sh[S_BAY])

public _Transponder(id,ItemId)
{
	#pragma unused ItemId

	say(id,"Have the Dock Master of a spaceport install it in a ship that is docked there.")
}

do_fit(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh)
	if(i < 0 || !at_port(id,DOES_DOCK) || !law_on() || !may(id,sh,RIGHT_LAUNCH) || !docked_here(id,sh))
		return

	new have = g_Trans ? ARP_GetUserItemNum(id,g_Trans) : 0
	if(have < 1 || (sh[S_LAW] & LAW_FITTED))
	{
		say(id,have < 1 ? "You have no transponder with you." : "%s has one already.",sh[S_NAME])
		return
	}

	ArraySetCell(g_Ships,i,sh[S_LAW] | LAW_FITTED | LAW_QUIET,S_LAW)
	st_begin()
	st_ship(i)
	st_item(id,g_Trans,have - 1)
	st_log(sh[S_NUM],g_StKey[id],"transponder installed")
	st_commit()
	ARP_SetUserItemNum(id,g_Trans,have - 1)
	central_soon(id)

	say(id,"The transponder is in %s, and it is on: nobody but its crew is told of its landings and departures. The ship's terminal switches it.",sh[S_NAME])
}

do_quiet(id)
{
	new sh[SHIP],i = at_terminal(id,sh)
	if(i < 0 || !law_on() || !(sh[S_LAW] & LAW_FITTED) || !may(id,sh,RIGHT_LAUNCH))
		return

	ArraySetCell(g_Ships,i,sh[S_LAW] ^ LAW_QUIET,S_LAW)
	st_begin()
	st_ship(i)
	st_commit()
	menu_fly(id)
}

bool:law_item(const key[])
{
	new item = item_find(key)
	if(item && runs("ARP_H9Wanted.amxx") && callfunc_begin("H9Law_Contraband","ARP_H9Wanted.amxx") == 1)
	{
		callfunc_push_int(item)
		callfunc_push_int(0)
		return callfunc_end() == 1
	}

	return containi(key,"Smuggler") >= 0
}

// Whose law he inspects for: the faction that holds the town, when he is its member, else the police
law_name(id,out[],len)
{
	out[0] = 0
	if(h9_town_law(id))
	{
		new side = h9_town_law(id,H9_LAW_SIDE)
		if(side > ARP_H9_SIDE_BASE)
			ARP_H9_FactionTitle(side - ARP_H9_SIDE_BASE,out,len)
		else
			ARP_H9_TeamName(side,out,len)
		clean_text(out)
	}
	if(!out[0])
		copy(out,len,"the police")
}

// The ship of an inspector's menu, or -1
law_ship(id,sh[SHIP])
{
	new i = menu_ship_of(id,sh)
	if(i < 0 || !at_port(id,DOES_DOCK) || !law_on() || !h9_is_law(id))
		return -1
	if(!law_here(id,sh))
	{
		say(id,"%s cannot be inspected now.",sh[S_NAME])
		return -1
	}

	return i
}

menu_inspect(id)
{
	new sh[SHIP],i = law_ship(id,sh),found,lines,who[32],law[40]
	if(i < 0)
		return

	menu_begin(id,sh[S_NAME])
	menu_line("Bay %d, owner: %s",sh[S_BAY],sh[S_OWNERNAME])
	menu_line("In the hold and the crates: %d items",cargo_count(sh[S_NUM]))
	if(sh[S_LAW] & LAW_FITTED)
	{
		menu_line("\rA smuggler's transponder is installed.")
		found++
	}
	for(new c,num = ArraySize(g_Cargo);c < num;c++)
	{
		new ca[CARGO],name[33]
		if(ArrayGetCell(g_Cargo,c,G_SHIP) != sh[S_NUM])
			continue
		ArrayGetArray(g_Cargo,c,ca)
		if(!law_item(ca[G_ITEM]))
			continue

		found++
		if(++lines > 5)
			continue
		copy(name,32,ca[G_ITEM])
		clean_text(name)
		menu_line("\rContraband: %d %s",ca[G_NUM],name)
	}
	if(lines > 5)
		menu_line("\rAnd %d more kinds or stacks of it",lines - 5)
	if(!found)
		menu_line("There is nothing illegal in it.")
	menu_gap()
	menu_row(id,found ? A_SEIZE : A_NONE,0,"Take what is illegal")
	if(law_fee())
		menu_row(id,found ? A_IMPOUND : A_NONE,0,"Take it, and impound the ship")
	menu_row(id,A_INSPECT,0,"Back")
	menu_show(id,"arpship.inspect")

	who_name(id,who,charsmax(who))
	clean_text(who)
	law_name(id,law,charsmax(law))
	if(g_LawSaid[id] != sh[S_NUM])
		room_tell(sh,"%s (%s) inspects %s in Bay %d.",who,law,sh[S_NAME],sh[S_BAY])
	g_LawSaid[id] = sh[S_NUM]
}

// The transponder and the contraband leave the ship. How many things were taken
law_take(id,i)
{
	new sh[SHIP],taken,text[96],law[40]
	ArrayGetArray(g_Ships,i,sh)
	if(sh[S_LAW] & LAW_FITTED)
		taken++
	ArraySetCell(g_Ships,i,sh[S_LAW] & ~(LAW_FITTED | LAW_QUIET),S_LAW)

	st_begin()
	st_ship(i)
	for(new c = ArraySize(g_Cargo) - 1;c >= 0;c--)
	{
		new ca[CARGO]
		ArrayGetArray(g_Cargo,c,ca)
		if(ca[G_SHIP] != sh[S_NUM] || !law_item(ca[G_ITEM]))
			continue

		taken += ca[G_NUM]
		ArrayDeleteItem(g_Cargo,c)
		st_cell(sh[S_NUM],ca[G_BOX],ca[G_CELL],"",0)
		for(new b = ArraySize(g_Boxes) - 1;b >= 0 && ca[G_CELL] < PARK;b--)
		{
			new ent = ArrayGetCell(g_Boxes,b)
			if(pev_valid(ent) && pev(ent,pev_iuser2) == sh[S_NUM] && pev(ent,pev_iuser3) == ca[G_BOX])
				ARP_BoxSet(ent,ca[G_CELL],0,0)
		}
	}
	if(taken)
	{
		law_name(id,law,charsmax(law))
		formatex(text,charsmax(text),"%s took %d illegal things",law,taken)
		st_log(sh[S_NUM],g_StKey[id],text)
	}
	st_commit()

	return taken
}

do_seize(id)
{
	new sh[SHIP],i = law_ship(id,sh)
	if(i < 0)
		return

	new taken = law_take(id,i)
	say(id,taken ? "%d illegal things of %s are destroyed." : "There is nothing illegal in it any more.",taken,sh[S_NAME])
	if(taken)
	{
		new law[40]
		law_name(id,law,charsmax(law))
		room_tell(sh,"%d illegal things were taken out of %s by %s.",taken,sh[S_NAME],law)
	}
}

do_impound(id)
{
	new sh[SHIP],i = law_ship(id,sh)
	if(i < 0 || !law_fee())
		return
	if(!law_take(id,i))
	{
		say(id,"There is nothing illegal in it any more. %s stays.",sh[S_NAME])
		return
	}

	new law[40]
	law_name(id,law,charsmax(law))
	clear_begin(i,id,WHY_IMPOUND)
	room_tell(sh,"%s is impounded by %s. Everybody aboard has %d seconds to leave.",sh[S_NAME],law,max(1,get_pcvar_num(p_Clear)))
	say(id,"%s is impounded in %d seconds. Everybody aboard is put out.",sh[S_NAME],max(1,get_pcvar_num(p_Clear)))
}

do_release(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh),fee = law_fee(),bank,wallet,text[64]
	if(i < 0 || !at_port(id,DOES_DOCK) || !may(id,sh,RIGHT_STASH) || !(sh[S_LAW] & LAW_HELD))
		return
	if(!can_pay(id,fee,bank,wallet))
	{
		say(id,"The release of %s costs $%d. You do not have the money.",sh[S_NAME],fee)
		return
	}

	ArraySetCell(g_Ships,i,sh[S_LAW] & ~LAW_HELD,S_LAW)
	formatex(text,charsmax(text),"released by the police for %d",fee)
	st_begin()
	st_ship(i)
	st_money(id,bank,wallet)
	st_log(sh[S_NUM],g_StKey[id],text)
	st_commit()
	set_money(id,bank,wallet)
	central_soon(id)

	say(id,"You paid $%d. %s can be brought out again.",fee,sh[S_NAME])
	menu_ship(id)
}

// ---- central characters

// ARP_H9Central keeps a character in HAVOC 9's central database and sends it when ARP saves him. While the ships are this server's own, who took part in a change of one is saved
// within a few seconds instead of minutes, so that the two do not stay apart. Central ships are sent together with him (st_central).
central_soon(id)
{
	if(!g_StCentral && !g_CentralAt[id] && p_Central && get_pcvar_num(p_Central))
		g_CentralAt[id] = get_systime() + 3
}

// ---------------------------------------------------------------------------------------------------------------------- room for a ship that waits
//
// Every bay that would do is taken and somebody wants to bring a ship out: it waits in line. The docked ship that has been empty longest is stashed for it, whoever owns it, after a
// warning of arp_h9_ships_room_wait seconds to its owner and crew. Somebody who comes aboard keeps it: the next one gets the warning. While nobody's ship is empty none is stashed. When
// a bay becomes free by itself the warning is withdrawn.

room_begin(id,i,port)
{
	ArraySetCell(g_Ships,i,++g_WaitSeq,S_WAIT)
	ArraySetCell(g_Ships,i,port,S_WPORT)
	ArraySetCell(g_Ships,i,get_user_userid(id),S_ASKER)
	ArraySetCell(g_Ships,i,0,S_NOTE)

	new sh[SHIP]
	ArrayGetArray(g_Ships,i,sh)
	say(id,"Every bay is taken. %s waits for one.",sh[S_NAME])
}

// He does not want it out any more
do_nowait(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh)
	if(i < 0 || !at_port(id,DOES_DOCK) || !may(id,sh,RIGHT_STASH) || !sh[S_WAIT])
		return

	ArraySetCell(g_Ships,i,0,S_WAIT)
	say(id,"%s no longer waits for a bay. It stays stashed.",sh[S_NAME])
}

bool:room_fits(k,port,b)
	return k >= 0 && g_KSize[k][0] && port_reaches(port,g_BBay[b]) && kind_fits(k,b)

// Whether a ship in line would take this bay: it goes first
bool:bay_waited(b)
{
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
		if(ArrayGetCell(g_Ships,i,S_WAIT) && ArrayGetCell(g_Ships,i,S_STATE) == STATE_STASHED && room_fits(ArrayGetCell(g_Ships,i,S_KIND),ArrayGetCell(g_Ships,i,S_WPORT),b))
			return true

	return false
}

// A ship is taking off from this bay
bool:bay_leaving(b)
{
	new e = -1
	while((e = find_ent_by_class(e,"info_h9_subbsp")))
		if(pev(e,pev_iuser3) == g_BBay[b] && pev(e,pev_iuser2) == 2)
			return true

	return false
}

// A docked ship that may be stashed to make room: at rest, with nobody aboard, and nothing else is happening to it
bool:room_empty(const sh[SHIP])
	return sh[S_STATE] == STATE_DOCKED && sh[S_OPEN] && !sh[S_COUNT] && sh[S_EMPTY] && sh[S_ENT] && pev_valid(sh[S_ENT])

room_tell(const sh[SHIP],const fmt[],any:...)
{
	static text[170]
	vformat(text,charsmax(text),fmt,3)

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_StKnown[id] && is_user_connected(id) && rights_of(id,sh))
			say(id,"%s",text)
}

// Since when a docked ship is empty. It is kept in the books, so that a restart does not mix up who has been empty longest; a change is written once it has lasted a few seconds.
empty_watch(i,bool:people,now)
{
	new since = ArrayGetCell(g_Ships,i,S_EMPTY)
	new then = people ? 0 : (since && since <= now ? since : now)
	if(then != since)
	{
		ArraySetCell(g_Ships,i,then,S_EMPTY)
		ArraySetCell(g_Ships,i,now,S_CHANGED)
	}

	if(then != ArrayGetCell(g_Ships,i,S_EMPTYDB) && now - ArrayGetCell(g_Ships,i,S_CHANGED) >= 10)
	{
		st_begin()
		st_ship(i)
		st_commit()
	}
}

// The ship that has been empty longest in a bay that would do, and that no other ship in line has been promised; -1: there is none
room_pick(k,port)
{
	new best = -1,least
	for(new v,num = ArraySize(g_Ships);v < num;v++)
	{
		new sh[SHIP]
		ArrayGetArray(g_Ships,v,sh)
		if(sh[S_ROOM] || !room_empty(sh))
			continue

		new b = bay_index(sh[S_BAY])
		if(b < 0 || !room_fits(k,port,b))
			continue

		if(best < 0 || sh[S_EMPTY] < least)
		{
			best = v
			least = sh[S_EMPTY]
		}
	}

	return best
}

// The ship that was warned for the ship with this number, -1: none
room_warned(num)
{
	for(new v = ArraySize(g_Ships) - 1;v >= 0;v--)
		if(ArrayGetCell(g_Ships,v,S_ROOM) && ArrayGetCell(g_Ships,v,S_ROOMFOR) == num)
			return v

	return -1
}

room_tick(now)
{
	static pass
	pass++

	new wait = get_pcvar_num(p_Room),last,used[SH_BAYS]
	while(g_WaitSeq)
	{
		// the next in line
		new w = -1,least
		for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
		{
			new seq = ArrayGetCell(g_Ships,i,S_WAIT)
			if(seq > last && ArrayGetCell(g_Ships,i,S_STATE) == STATE_STASHED && (w < 0 || seq < least))
			{
				w = i
				least = seq
			}
		}
		if(w < 0)
			break
		last = least

		new sh[SHIP],answer[128]
		ArrayGetArray(g_Ships,w,sh)
		new id = find_player("k",sh[S_ASKER])
		if(!id || !g_StKnown[id] || wait < 1 || !(rights_of(id,sh) & RIGHT_STASH))
		{
			ArraySetCell(g_Ships,w,0,S_WAIT)
			if(id)
				say(id,"%s no longer waits for a bay. It stays stashed.",sh[S_NAME])
			continue
		}

		g_InLine = true
		new bool:done = try_land(id,w,sh[S_WPORT],answer,charsmax(answer))
		g_InLine = false
		if(done)
		{
			ArraySetCell(g_Ships,w,0,S_WAIT)
			continue
		}

		room_for(w,id,sh,wait,pass,used,now)
	}

	// a warning that nobody needs any more
	for(new v = ArraySize(g_Ships) - 1;v >= 0;v--)
		if(ArrayGetCell(g_Ships,v,S_ROOM) && ArrayGetCell(g_Ships,v,S_ROOMPASS) != pass)
		{
			new sh[SHIP]
			ArrayGetArray(g_Ships,v,sh)
			ArraySetCell(g_Ships,v,0,S_ROOM)
			if(sh[S_STATE] == STATE_DOCKED)
				room_tell(sh,"%s stays in Bay %d: its bay is not needed any more.",sh[S_NAME],sh[S_BAY])
		}
}

// No bay is free for ship w, which player id asked for
room_for(w,id,const sh[SHIP],wait,pass,used[SH_BAYS],now)
{
	// one is about to be
	for(new b;b < g_BNum;b++)
		if(!used[b] && room_fits(sh[S_KIND],sh[S_WPORT],b) && bay_leaving(b))
		{
			used[b] = 1
			return
		}

	new vs[SHIP],answer[128],v = room_warned(sh[S_NUM])
	if(v >= 0)
	{
		ArrayGetArray(g_Ships,v,vs)
		if(!room_empty(vs))
		{
			room_off(v,vs)
			v = -1
		}
		else if(now < vs[S_ROOM])
		{
			new left = vs[S_ROOM] - now
			for(new step = 60;step >= 10;step -= 50)
				if(left <= step && vs[S_ROOMSAID] > step)
				{
					ArraySetCell(g_Ships,v,step,S_ROOMSAID)
					room_tell(vs,"%s is stashed in %d seconds to make room in Bay %d. Come aboard to keep it there.",vs[S_NAME],left,vs[S_BAY])
					break
				}
			ArraySetCell(g_Ships,v,pass,S_ROOMPASS)
			return
		}
		else if(launch(v,"","to make room",max(1,get_pcvar_num(p_Flight)),answer,charsmax(answer)))
		{
			room_tell(vs,"%s was stashed to make room in Bay %d. Any spaceport can bring it out.",vs[S_NAME],vs[S_BAY])
			return
		}
		else if(equal(answer,"blocked",7))
		{
			ArraySetCell(g_Ships,v,0,S_EMPTY)
			ArraySetCell(g_Ships,v,now,S_CHANGED)
			vs[S_EMPTY] = 0
			room_off(v,vs)
			v = -1
		}
		else
		{
			ArraySetCell(g_Ships,v,pass,S_ROOMPASS)
			return
		}
	}

	v = room_pick(sh[S_KIND],sh[S_WPORT])
	if(v < 0)
	{
		if(sh[S_NOTE] != -1)
		{
			ArraySetCell(g_Ships,w,-1,S_NOTE)
			say(id,"%s waits: no ship here is empty. It lands when a bay is free.",sh[S_NAME])
		}
		return
	}

	ArraySetCell(g_Ships,v,now + wait,S_ROOM)
	ArraySetCell(g_Ships,v,sh[S_NUM],S_ROOMFOR)
	ArraySetCell(g_Ships,v,wait,S_ROOMSAID)
	ArraySetCell(g_Ships,v,pass,S_ROOMPASS)
	ArrayGetArray(g_Ships,v,vs)
	ArraySetCell(g_Ships,w,vs[S_NUM],S_NOTE)
	room_tell(vs,"Every bay is taken and %s is empty. It is stashed in %d:%02d to make room. Come aboard to keep it in Bay %d.",vs[S_NAME],wait / 60,wait % 60,vs[S_BAY])
	say(id,"%s waits. Bay %d is cleared for it in %d:%02d, unless somebody boards the ship there.",sh[S_NAME],vs[S_BAY],wait / 60,wait % 60)
}

// The warning of a ship that is not empty any more, or that something else happens to
room_off(v,const vs[SHIP])
{
	ArraySetCell(g_Ships,v,0,S_ROOM)
	if(!vs[S_EMPTY])
		room_tell(vs,"Somebody is aboard %s: it stays in Bay %d.",vs[S_NAME],vs[S_BAY])
}

// ---------------------------------------------------------------------------------------------------------------------- the central books
//
// On a server whose characters are HAVOC 9's central ones the ships are central as well (docs\ARP_CENTRAL.txt). ARP_H9Central makes the calls; the two plugins talk by callfunc, the
// H9Ships_* functions here and the H9Central_* ones there.
//
// WHICH BOOKS is settled once a map, before any ship is placed (books_wait): central when havoc9.org takes this server's calls, its own database when it does not.
//
// ONE SERVER HAS A SHIP at a time: the one it is docked at, or the one where somebody has its papers open. Every other ship that concerns a player here is STATE_FAR: its name, its
// crew and where it is are known, and nothing else. Opening the papers of a ship that nobody has gets it; one that is stashed on another server comes once that one is done with it; one
// that is docked there is called back for the recall's fee. A ship that is stashed and that nobody looks at is let go again.
//
// A CHANGE marks its ships (S_DIRTY) and its players, and ARP_H9Central sends them together a moment later, in one commit. Until a commit is answered its ships go along with
// every later one, so that each commit is whole by itself. What the database does not take is marked again.

#define FAR_IDLE 120         // a stashed ship is let go when nobody has had its papers open for this long
#define J_MAX 32000

enum
{
	IN_NUM = 0,
	IN_REV,
	IN_DEED,
	IN_STATE,
	IN_BAY,
	IN_FUEL,
	IN_DUE,
	IN_PRICE,
	IN_EMPTY,
	IN_HELD,                 // another server has it
	IN_AWAY,                 // it is docked at another server
	IN_KEPT,                 // this server has had it all the time
	IN_CLAIM,                // the seconds its crew can still claim it, -1: its owner lives
	IN_LAW
}

new g_J[J_MAX + 1]           // a ship as the commit has it
new g_JLen
new g_InNum                  // the ship that is being taken in
new bool:g_InOurs

// A plugin that is in the list and runs. A call into one that did not load would end the caller's function
bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))

	return equal(status,"running") || equal(status,"debug")
}

bool:central_begin(const func[])
	return runs("ARP_H9Central.amxx") && callfunc_begin(func,"ARP_H9Central.amxx") == 1

central_ask(const func[])
{
	if(central_begin(func))
		callfunc_end()
}

// Before a trip changes the map: every player's character is saved, as ARP_H9Travel does, so that the next map loads what he has now
players_save()
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id) && !is_user_bot(id))
			ARP_SaveUser(id)
}

// The central books have every player's last save (ARP_H9Central's H9Central_Written); true without central books
bool:players_written()
{
	if(!g_StCentral || !central_begin("H9Central_Written"))
		return true
	return callfunc_end() == 1
}

// A player is sent with the next commit; 0: the marked ships are
st_central(id)
{
	if(central_begin("H9Central_Want"))
	{
		callfunc_push_int(id)
		callfunc_end()
	}
}

central_forget(id)
{
	g_AcctKey[id][0] = 0
	g_CharName[id][0] = 0
	g_Fetch[id] = 0
	g_DeedAsked[id] = 0
	g_ListAt[id] = 0
	g_SShip[id] = 0
	remove_task(SH_TASK + 100 + id)
}

// 0: the server's own database, 1: not settled yet, 2: central
public H9Ships_Books()
	return !g_Up || g_Books == BOOKS_LOCAL ? 0 : g_Books == BOOKS_WAIT ? 1 : 2

books_wait()
{
	static next,since
	new now = get_systime()
	if(!g_Bays || now < next)
		return

	next = now + 2
	if(!since)
		since = now

	// H9Central_State: 0 not used on this server, 1 used, 2 not known yet
	new what
	if(central_begin("H9Central_State"))
		what = callfunc_end()

	if(what == 1)
	{
		next = now + 5
		central_ask("H9Central_Here")
	}
	else if(!what || now - since >= 30)
	{
		if(what)
		{
			central_ask("H9Central_Local")
			// ARP_H9Central waits longer while h9_presence is still reaching havoc9.org: the ships wait with it
			if(central_begin("H9Central_State") && callfunc_end() == 2)
			{
				next = now + 5
				return
			}
		}
		g_Books = BOOKS_LOCAL
		log_amx("[ARP] ships: the central database is not used on this map: the ships are this server's own")
		if(!g_OwnBooks)
			return

		ships_place()
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(g_Ready[id] && is_user_connected(id))
				player_local(id)
	}
}

// ---- numbers

pool_next()
{
	if(!g_NextShip && ArraySize(g_PoolShip))
	{
		g_NextShip = ArrayGetCell(g_PoolShip,0)
		ArrayDeleteItem(g_PoolShip,0)
	}
	if(!g_NextDeed)
	{
		g_DeedItem = 0
		if(ArraySize(g_PoolDeed))
		{
			g_NextDeed = ArrayGetCell(g_PoolDeed,0)
			ArrayDeleteItem(g_PoolDeed,0)
			g_DeedItem = deed_register(g_NextDeed)
		}
	}
}

// The numbers reserved for this server, smallest first. One that was used a moment ago may still be among them.
public H9Ships_Numbers(const ships[],nships,const deeds[],ndeeds)
{
	if(!g_StCentral)
		return

	ArrayClear(g_PoolShip)
	ArrayClear(g_PoolDeed)
	for(new i;i < nships;i++)
		if(ships[i] > g_LastShip && ships[i] != g_NextShip)
			ArrayPushCell(g_PoolShip,ships[i])
	for(new i;i < ndeeds;i++)
		if(deeds[i] > g_LastDeed && deeds[i] != g_NextDeed)
			ArrayPushCell(g_PoolDeed,deeds[i])
	pool_next()
}

bool:numbers_ready(id,bool:ship)
{
	if(!g_StCentral || (g_NextDeed && (g_NextShip || !ship)))
		return true

	say(id,"The register is busy. Try again in a moment.")

	return false
}

// ---- ships come in

// The states of the weapons in a ship's containers (ARP_H9Guns): -1 when that plugin is not there or off, and the database keeps what it has
guns_out(num,out[],len)
{
	out[0] = 0
	if(!runs("ARP_H9Guns.amxx") || callfunc_begin("H9Guns_ShipText","ARP_H9Guns.amxx") != 1)
		return -1

	callfunc_push_int(num)
	callfunc_push_array(out,len + 1,true)
	callfunc_push_int(len)

	return callfunc_end()
}

// text "": the ship is not this server's any more
guns_in(num,const text[])
{
	if(!runs("ARP_H9Guns.amxx") || callfunc_begin("H9Guns_ShipLoad","ARP_H9Guns.amxx") != 1)
		return

	callfunc_push_int(num)
	callfunc_push_str(text,false)
	callfunc_end()
}

ship_any(num)
{
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
		if(ArrayGetCell(g_Ships,i,S_NUM) == num)
			return i

	return -1
}

bool:ship_ours(i)
{
	new what = ArrayGetCell(g_Ships,i,S_STATE)

	return what != STATE_FAR && what != STATE_GONE
}

ship_rows_drop(num,bool:crew)
{
	if(crew)
		guests_drop(num)
	if(crew)
		for(new c = ArraySize(g_Crew) - 1;c >= 0;c--)
			if(ArrayGetCell(g_Crew,c,C_SHIP) == num)
				ArrayDeleteItem(g_Crew,c)
	for(new c = ArraySize(g_Cargo) - 1;c >= 0;c--)
		if(ArrayGetCell(g_Cargo,c,G_SHIP) == num)
			ArrayDeleteItem(g_Cargo,c)
	benches_drop(num)
}

// A ship of ours is taken off the map without another word in the books
ship_off(i)
{
	new sh[SHIP],answer[128]
	ArrayGetArray(g_Ships,i,sh)
	if(sh[S_ENT] && pev_valid(sh[S_ENT]))
	{
		ship_cmd(answer,charsmax(answer),"h9_ship_clear %d",sh[S_BAY])
		launch_cmd(answer,charsmax(answer),sh[S_ENT],sh[S_BAY],0,sh[S_NAME])
	}
	ship_cargo_drop(i)
	guns_in(sh[S_NUM],"")
}

// This server does not have it any more: what is left is the ship as everybody whom it concerns sees it. stands: what is on the map stays for now
ship_far(i,bool:stands = false)
{
	new sh[SHIP],far[SHIP]
	if(!stands)
		ship_off(i)
	ArrayGetArray(g_Ships,i,sh)
	if(stands)
	{
		guns_in(sh[S_NUM],"")
		benches_hide(sh[S_NUM])
	}
	far[S_NUM] = sh[S_NUM]
	far[S_DEED] = sh[S_DEED]
	far[S_ITEM] = sh[S_ITEM]
	far[S_KIND] = sh[S_KIND]
	far[S_BAY] = sh[S_BAY]
	far[S_LAW] = sh[S_LAW]
	far[S_STATE] = STATE_FAR
	far[S_FSTATE] = sh[S_STATE]
	far[S_DUE] = sh[S_DUE]   // a recalled one: when it leaves
	copy(far[S_KINDNAME],charsmax(far[S_KINDNAME]),sh[S_KINDNAME])
	copy(far[S_NAME],charsmax(far[S_NAME]),sh[S_NAME])
	copy(far[S_OWNER],charsmax(far[S_OWNER]),sh[S_OWNER])
	copy(far[S_OWNERNAME],charsmax(far[S_OWNERNAME]),sh[S_OWNERNAME])
	copy(far[S_FNAME],charsmax(far[S_FNAME]),sh[S_FNAME])
	ArraySetArray(g_Ships,i,far)
	ship_rows_drop(sh[S_NUM],false)
	recall_check(i)
}

ship_remove(i)
{
	new num = ArrayGetCell(g_Ships,i,S_NUM)
	if(ArrayGetCell(g_Ships,i,S_STATE) != STATE_FAR)
		ship_off(i)
	ship_rows_drop(num,true)
	ArrayDeleteItem(g_Ships,i)
}

// A ship as the database has it. ours: this server has it from now on; else it concerns a player here. 1: its crew and cargo are wanted, then H9Ships_InEnd.
public H9Ships_In(const n[],const kind[],const name[],const owner[],const ownername[],const map[],const there[],const guns[],ours)
{
	g_InNum = 0
	if(!g_Up || g_Books == BOOKS_LOCAL)
		return 0

	new sh[SHIP],i = ship_any(n[IN_NUM])
	if(i >= 0)
	{
		if(ship_ours(i))
		{
			// what is in memory is newer than what the database has, unless another server had the ship in between
			if(!ours)
				return 0
			ArraySetCell(g_Ships,i,1,S_SEEN)
			if(n[IN_KEPT] || n[IN_REV] == ArrayGetCell(g_Ships,i,S_REV))
				return 0
			log_amx("[ARP] ships: ship %d was on another server in between: it is loaded again",n[IN_NUM])
			ship_far(i)
		}
		else if(ArrayGetCell(g_Ships,i,S_STATE) == STATE_GONE)
			return 0
		ArrayGetArray(g_Ships,i,sh)
	}

	if(!sh[S_ITEM] || sh[S_DEED] != n[IN_DEED])
		sh[S_ITEM] = deed_register(n[IN_DEED])
	sh[S_NUM] = n[IN_NUM]
	sh[S_REV] = n[IN_REV]
	sh[S_DEED] = n[IN_DEED]
	sh[S_BAY] = n[IN_BAY]
	sh[S_FUEL] = n[IN_FUEL]
	sh[S_DUE] = n[IN_DUE]
	sh[S_PRICE] = n[IN_PRICE]
	sh[S_EMPTY] = n[IN_EMPTY]
	sh[S_EMPTYDB] = n[IN_EMPTY]
	sh[S_LAW] = n[IN_LAW]
	sh[S_CLAIM] = n[IN_CLAIM] < 0 ? 0 : get_systime() + n[IN_CLAIM]
	copy(sh[S_KINDNAME],charsmax(sh[S_KINDNAME]),kind)
	copy(sh[S_NAME],charsmax(sh[S_NAME]),name)
	copy(sh[S_OWNER],charsmax(sh[S_OWNER]),owner)
	copy(sh[S_OWNERNAME],charsmax(sh[S_OWNERNAME]),ownername)
	copy(sh[S_MAP],charsmax(sh[S_MAP]),map)
	copy(sh[S_FNAME],charsmax(sh[S_FNAME]),there)
	clean_text(sh[S_NAME])
	clean_text(sh[S_OWNERNAME])
	clean_text(sh[S_FNAME])
	sh[S_KIND] = kind_find(sh[S_KINDNAME])
	sh[S_ORBIT][0] = 0
	sh[S_WOVER] = 0
	sh[S_WCOURSE] = 0
	if(ours)
	{
		sh[S_STATE] = n[IN_STATE]
		sh[S_AWAY] = n[IN_AWAY]
		sh[S_SEEN] = 1
		sh[S_USED] = get_systime()
	}
	else
	{
		sh[S_STATE] = STATE_FAR
		sh[S_FSTATE] = n[IN_STATE]
		sh[S_FHELD] = n[IN_HELD]
	}

	if(i >= 0)
		ArraySetArray(g_Ships,i,sh)
	else
		i = ArrayPushArray(g_Ships,sh)
	ship_rows_drop(sh[S_NUM],true)   // ARP_H9Central gives its guests again
	if(ours)
		guns_in(sh[S_NUM],guns)
	// a recall paid for here that the books do not have any more is paid back
	recall_check(i)
	g_InNum = sh[S_NUM]
	g_InOurs = ours != 0

	return 1
}

// ---- the password of a ship's game (arp_h9_ships_password)
//
// A player's own game on the map of open space runs his ship, and the crew, guests, squad and those who follow him come in through
// havoc9.org's relay. Such a game gets a password of its own, 16 letters and digits, new each time a game becomes a ship's: nobody who
// finds it in a list gets in. ARP_H9Central sends it with the call that opens the relay, and havoc9.org gives it only to those it lets in
// (h9web arpspace.js, arpfollow.js); their games set it before they connect. The password the game had before comes back as soon as
// it plays any other map. It is kept in two cvars of the engine's, which outlast a change of map: _h9_shippw, the ship's own, and
// _h9_shippw_was, the one before. The player of the game himself needs none (the engine lets its own player in).
ship_password()
{
	new map[32],was[64],flags = FCVAR_PROTECTED | FCVAR_UNLOGGED | FCVAR_SPONLY
	new pw = register_cvar("_h9_shippw","",flags),pwas = register_cvar("_h9_shippw_was","",flags)
	get_mapname(map,charsmax(map))
	get_pcvar_string(pw,g_ShipPw,charsmax(g_ShipPw))
	new bool:ship = equali(map,SH_SPACE) && !is_dedicated_server() && h9_cfg_num("arp_h9_ships_password",0) != 0 && h9_cfg_num("arp_h9_ships",1) != 0
		&& h9_cfg_num("arp_h9_central",1) != 0 && is_plugin_loaded("ARP_H9Central.amxx",true) >= 0
	if(ship)
	{
		if(!g_ShipPw[0])
		{
			get_cvar_string("sv_password",was,charsmax(was))
			set_pcvar_string(pwas,was)
			for(new c,r;c < 16;c++)
			{
				r = random_num(0,61)
				g_ShipPw[c] = r < 10 ? '0' + r : r < 36 ? 'a' + r - 10 : 'A' + r - 36
			}
			g_ShipPw[16] = 0
			set_pcvar_string(pw,g_ShipPw)
		}
		set_cvar_string("sv_password",g_ShipPw)
		return
	}
	if(g_ShipPw[0])
	{
		get_pcvar_string(pwas,was,charsmax(was))
		set_cvar_string("sv_password",was)
		set_pcvar_string(pw,"")
		set_pcvar_string(pwas,"")
		g_ShipPw[0] = 0
	}
}

// A config that runs after the plugins (server.cfg, listenserver.cfg) does not take it away
ship_password_keep()
{
	new pass[24]
	get_cvar_string("sv_password",pass,charsmax(pass))
	if(!equal(pass,g_ShipPw))
		set_cvar_string("sv_password",g_ShipPw)
}

// ---- where a ship in open space waits or is going (arp_h9_ships_keep_course)
//
// The central books keep it with the ship: the place it waits over after a cruise (an adventure of this game, or the server Join random
// found), or the course of the cruise it is on, with the time that cruise ends and whether its fuel is paid. The game that places the ship
// in open space again, when somebody boards it from the menu or comes back from an adventure, puts it back there: over that place, with the
// transporter at the terminal, or on that course, flown on once its pilot is aboard with the time that is left (at least a second).

bool:keep_course()
	return g_StCentral && p_KeepCourse && get_pcvar_num(p_KeepCourse) != 0

// The cruise of this trip has begun: its course goes into the books
way_course(num,until)
{
	new i = ship_find(num),sh[SHIP],kind,to[32],name[40]
	if(i < 0 || !keep_course())
		return
	if(g_FRandom)
	{
		kind = COURSE_RANDOM
		copy(to,charsmax(to),g_FRandAddr)
		copy(name,charsmax(name),g_FRandName)
	}
	else if(g_FNet)
	{
		kind = g_NetWay == NET_HOLD ? COURSE_NET_ORBIT : g_NetWay == NET_DOWN ? COURSE_NET_DOWN : COURSE_NET_LAND
		copy(to,charsmax(to),g_NetTo)
		copy(name,charsmax(name),g_NetName)
	}
	else if(g_FDest >= 0 && g_FDest < ArraySize(g_Dests))
	{
		new d[DEST]
		ArrayGetArray(g_Dests,g_FDest,d)
		kind = d[D_ADV] ? COURSE_ADV : COURSE_PORT
		copy(to,charsmax(to),d[D_MAP])
		copy(name,charsmax(name),d[D_TITLE])
	}
	if(!kind || !to[0])
		return

	ArrayGetArray(g_Ships,i,sh)
	sh[S_WOVER] = 0
	sh[S_WCOURSE] = kind
	sh[S_WUNTIL] = until
	sh[S_WPAID] = g_FPaid ? 1 : 0
	copy(sh[S_WTO],charsmax(sh[S_WTO]),to)
	copy(sh[S_WNAME],charsmax(sh[S_WNAME]),name[0] ? name : to)
	ArraySetArray(g_Ships,i,sh)
	st_begin()
	st_ship(i)
	st_commit()
}

// The cruise stopped: the ship waits in open space with no course
way_clear(i,bool:write)
{
	if(ArrayGetCell(g_Ships,i,S_WCOURSE) == 0 && ArrayGetCell(g_Ships,i,S_WOVER) == 0)
		return
	ArraySetCell(g_Ships,i,0,S_WOVER)
	ArraySetCell(g_Ships,i,0,S_WCOURSE)
	if(!write || !keep_course())
		return
	st_begin()
	st_ship(i)
	st_commit()
}

// The ship is placed in this game's open space: back over the place it waited at, or on its course
way_restore(i)
{
	new sh[SHIP],now = get_systime()
	ArrayGetArray(g_Ships,i,sh)
	if(!keep_course() || !in_space(sh) || !sh[S_WTO][0])
		return
	if(sh[S_WOVER] == OVER_ADV || sh[S_WOVER] == OVER_SRV)
	{
		g_OverShip = sh[S_NUM]
		g_OverKind = sh[S_WOVER]
		copy(g_OverTo,charsmax(g_OverTo),sh[S_WTO])
		copy(g_OverName,charsmax(g_OverName),sh[S_WNAME])
		log_amx("[ARP] ships: ship %d waits over %s again (%s)",sh[S_NUM],g_OverName,g_OverTo)
		return
	}
	if(sh[S_WCOURSE] < COURSE_PORT || sh[S_WCOURSE] > COURSE_NET_DOWN || g_CKind || g_FShip)
		return
	g_CShip = sh[S_NUM]
	g_CKind = sh[S_WCOURSE]
	g_CTo[0] = 0
	g_CAddr[0] = 0
	if(g_CKind <= COURSE_ADV)
		copy(g_CTo,charsmax(g_CTo),sh[S_WTO])
	else
		copy(g_CAddr,charsmax(g_CAddr),sh[S_WTO])
	copy(g_CName,charsmax(g_CName),sh[S_WNAME])
	g_CPilot[0] = 0
	g_CEnd = now + COURSE_WAIT
	g_CLeft = max(1,sh[S_WUNTIL] - now)
	g_CPaid = sh[S_WPAID] != 0
	log_amx("[ARP] ships: ship %d is on its course to %s again, %d seconds left",sh[S_NUM],g_CName,g_CLeft)
}

// What the database says of the ship that is coming in: where it waits, or is going (ARP_H9Central, the field way)
public H9Ships_InWay(over,course,until,paid,const to[],const name[])
{
	new i = g_InNum && g_InOurs ? ship_any(g_InNum) : -1,sh[SHIP]
	if(i < 0)
		return
	ArrayGetArray(g_Ships,i,sh)
	sh[S_WOVER] = over == OVER_ADV || over == OVER_SRV ? over : 0
	sh[S_WCOURSE] = sh[S_WOVER] || course < COURSE_PORT || course > COURSE_NET_DOWN ? 0 : course
	sh[S_WUNTIL] = until
	sh[S_WPAID] = paid ? 1 : 0
	copy(sh[S_WTO],charsmax(sh[S_WTO]),to)
	copy(sh[S_WNAME],charsmax(sh[S_WNAME]),name)
	clean_text(sh[S_WNAME])
	ArraySetArray(g_Ships,i,sh)
}

// The ship that is coming in is in orbit of that server. here: of this one
public H9Ships_InOrbit(const address[],const name[],here)
{
	new i = g_InNum ? ship_any(g_InNum) : -1,sh[SHIP]
	if(i >= 0)
	{
		ArrayGetArray(g_Ships,i,sh)
		orbit_set(sh,address,name,here)
		ArraySetArray(g_Ships,i,sh)
	}
}

orbit_set(sh[SHIP],const address[],const name[],here)
{
	copy(sh[S_ORBIT],charsmax(sh[S_ORBIT]),address)
	copy(sh[S_ONAME],charsmax(sh[S_ONAME]),name)
	clean_text(sh[S_ONAME])
	sh[S_OHERE] = here
}

public H9Ships_InCrew(const member[],const name[],rights)
{
	new cr[CREW]
	cr[C_SHIP] = g_InNum
	copy(cr[C_MEMBER],charsmax(cr[C_MEMBER]),member)
	copy(cr[C_NAME],charsmax(cr[C_NAME]),name)
	clean_text(cr[C_NAME])
	cr[C_RIGHTS] = rights
	if(g_InNum)
		ArrayPushArray(g_Crew,cr)
}

public H9Ships_InCargo(box,cell,const item[],num)
{
	if(!g_InNum || !g_InOurs)
		return

	// a deed is an item of this map once its number is known
	if(equal(item,"Ship Deed H9-",13) && str_to_num(item[13]) > 0)
		deed_register(str_to_num(item[13]))

	new ca[CARGO]
	ca[G_SHIP] = g_InNum
	ca[G_BOX] = box
	ca[G_CELL] = cell
	copy(ca[G_ITEM],charsmax(ca[G_ITEM]),item)
	ca[G_NUM] = num
	ArrayPushArray(g_Cargo,ca)
}

public H9Ships_InEnd()
{
	new i = g_InNum ? ship_any(g_InNum) : -1,docked,lost
	g_InNum = 0
	if(i >= 0 && g_InOurs && g_Placed)
		ship_place(i,docked,lost)
}

// The list of the ships this server has begins, and is done
public H9Ships_HereBegin()
{
	if(!g_StCentral && g_Up && g_Books == BOOKS_WAIT)
	{
		g_StCentral = true
		ArrayClear(g_Ships)
		ArrayClear(g_Crew)
		ArrayClear(g_Cargo)
		ArrayClear(g_SBenches)
		ArrayClear(g_Guests)
		copy(g_Tag,charsmax(g_Tag),"H9")
		g_NextShip = 0
		g_NextDeed = 0
		g_PoolShip = ArrayCreate()
		g_PoolDeed = ArrayCreate()
		// later than the last commits of the map before could still arrive: they may use numbers of the same list
		g_NumbersAt = get_systime() + 20
	}
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
		ArraySetCell(g_Ships,i,0,S_SEEN)
	if(g_Coming)
	{
		ArrayClear(g_Coming)
		ArrayClear(g_ComeLeft)
		ArrayClear(g_ComeEnd)
	}
}

public H9Ships_HereDone()
{
	if(!g_StCentral)
		return

	if(g_Books == BOOKS_WAIT)
	{
		g_Books = BOOKS_CENTRAL
		ships_place()
		return
	}

	// another server has what is missing. A ship that was bought, or came here, while the list was on its way is not in it.
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		new sh[SHIP]
		ArrayGetArray(g_Ships,i,sh)
		if(!ship_ours(i) || sh[S_SEEN] || (sh[S_USED] >= 0 && (!sh[S_REV] || get_systime() - sh[S_USED] < 20)))
			continue

		log_amx("[ARP] ships: ship %d (%s) is not this server's any more",sh[S_NUM],sh[S_NAME])
		room_tell(sh,"%s is not here any more: another port has it.",sh[S_NAME])
		ship_remove(i)
	}
	g_NetSeen = true
}

// Central has ended on this map: its ships leave with what is in them, which stays as it was last saved, and this server's own come out
public H9Ships_CentralEnd()
{
	if(!g_Up || g_Books == BOOKS_LOCAL)
		return

	for(new i = ArraySize(g_Ships) - 1;g_StCentral && i >= 0;i--)
	{
		new sh[SHIP]
		ArrayGetArray(g_Ships,i,sh)
		if(ship_ours(i))
			room_tell(sh,"%s leaves: havoc9.org does not accept this server now.",sh[S_NAME])
		ship_remove(i)
	}

	g_Books = BOOKS_LOCAL
	if(g_StCentral)
	{
		g_StCentral = false
		ArrayClear(g_Ships)
		ArrayClear(g_Crew)
		ArrayClear(g_Cargo)
		ArrayClear(g_SBenches)
		ArrayClear(g_Guests)
		g_Tag[0] = 0
		g_NextShip = 1
		g_NextDeed = 1
		g_OwnBooks = books_local()
		guests_read()
	}
	log_amx("[ARP] ships: the central database has ended on this map: the ships are this server's own")
	if(g_OwnBooks)
		ships_place()
}

public H9Ships_Has(num)
{
	new i = ship_any(num)

	return i >= 0 && ship_ours(i) ? 1 : 0
}

// ARP_H9Gate: a ship is putting him aboard on this map, so the gate leaves his place to it
public H9Ships_Riding(id)
	return id >= 1 && id <= MAX_PLAYERS && rider_find(id) >= 0 ? 1 : 0

// ARP_H9Central: whether he is aboard a ship he may board (its owner, crew, guests), or anywhere in open space: leaving there is safe
public H9Ships_OnShip(id)
{
	if(id < 1 || id > MAX_PLAYERS || !get_pcvar_num(p_On))
		return 0
	if(g_Space)
		return 1

	new sh[SHIP],Float:lo[3],Float:hi[3]
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		ArrayGetArray(g_Ships,i,sh)
		if(!sh[S_ENT] || !pev_valid(sh[S_ENT]) || !(rights_of(id,sh) & RIGHT_BOARD))
			continue
		pev(sh[S_ENT],pev_absmin,lo)
		pev(sh[S_ENT],pev_absmax,hi)
		if(inside(id,lo,hi))
			return 1
	}

	return 0
}

// ARP_H9Gate: his character is on its way aboard a ship (it came with one, or the transporter takes it up), so his log-off place is not used
public H9Ships_Bringing(id)
	return id >= 1 && id <= MAX_PLAYERS && (g_SShip[id] || g_BShip[id]) ? 1 : 0

// How many ships this server has: their holds are kept
public H9Ships_Held()
{
	new held
	if(g_StCentral)
		for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
			if(ship_ours(i))
				held++

	return held
}

// ---- players

// His character is loaded, with its items and money
public H9Ships_Ready(id,const member[],const account[],const name[])
{
	if(!g_StCentral || id < 1 || id > MAX_PLAYERS)
		return

	copy(g_StKey[id],charsmax(g_StKey[]),member)
	copy(g_AcctKey[id],charsmax(g_AcctKey[]),account)
	copy(g_CharName[id],charsmax(g_CharName[]),name)
	clean_text(g_CharName[id])
	g_StKnown[id] = member[0] != 0
	g_ClaimAt[id] = get_systime() + 8
	st_clean(id)
}

// The character is let go, or is about to be loaded again
public H9Ships_Gone(id)
{
	if(!g_StCentral || id < 1 || id > MAX_PLAYERS)
		return

	g_StKnown[id] = false
	g_StKey[id][0] = 0
	g_Ask[id] = A_NONE
	g_MShip[id] = 0
	arrayset(g_MAct[id],A_NONE,10)
	central_forget(id)
}

// What he has changed since he was last sent
public H9Ships_Changed(id)
	return g_StCentral && st_here(id) && (g_StLate || st_changed(id)) ? 1 : 0

public H9Ships_Clean(id)
{
	if(g_StCentral && st_here(id))
		st_clean(id)
}

// ---- the commit

j_raw(const fmt[],any:...)
{
	static text[256]
	vformat(text,charsmax(text),fmt,2)
	g_JLen += copy(g_J[g_JLen],J_MAX - g_JLen,text)
}

j_str(const text[])
{
	new out[400],n
	out[n++] = '"'
	for(new i;text[i] && n < charsmax(out) - 3;i++)
	{
		new c = text[i]
		if(c == '"' || c == 92)
			out[n++] = 92
		out[n++] = c < 32 || c > 126 ? '?' : c
	}
	out[n++] = '"'
	out[n] = 0
	g_JLen += copy(g_J[g_JLen],J_MAX - g_JLen,out)
}

// The place of the next ship behind this one that goes into a commit, -1: there is none
public H9Ships_Next(after)
{
	if(!g_StCentral)
		return -1

	new now = get_systime()
	for(new i = after + 1,num = ArraySize(g_Ships);i < num;i++)
		if(ArrayGetCell(g_Ships,i,S_STATE) != STATE_FAR && ArrayGetCell(g_Ships,i,S_LETGO) != 2 && ArrayGetCell(g_Ships,i,S_SKIP) <= now
		&& !(g_NetTries && net_leaves(ArrayGetCell(g_Ships,i,S_NUM))) && (ArrayGetCell(g_Ships,i,S_DIRTY) || ArrayGetCell(g_Ships,i,S_SENT) || ArrayGetCell(g_Ships,i,S_LETGO)))
			return i

	return -1
}

// That ship as text, fetched in pieces. Its length; 0: it is too long.
public H9Ships_Json(i)
{
	new sh[SHIP],bool:first = true
	ArrayGetArray(g_Ships,i,sh)
	g_JLen = 0
	g_J[0] = 0
	j_raw("{^"id^":%d",sh[S_NUM])
	if(sh[S_LETGO])
		j_raw(",^"release^":true")
	if(!sh[S_DIRTY] && !sh[S_SENT])
	{
		j_raw("}")
		return g_JLen
	}

	j_raw(",^"rev^":%d,^"kind^":",sh[S_REV])
	j_str(sh[S_KINDNAME])
	j_raw(",^"name^":")
	j_str(sh[S_NAME])
	j_raw(",^"owner^":")
	j_str(sh[S_OWNER])
	j_raw(",^"ownerName^":")
	j_str(sh[S_OWNERNAME])
	j_raw(",^"map^":")
	j_str(sh[S_MAP])
	j_raw(",^"orbit^":")
	if(!in_space(sh))
		sh[S_ORBIT][0] = 0
	j_str(sh[S_ORBIT])
	if(keep_course())
	{
		j_raw(",^"way^":")
		if(!in_space(sh) || (!sh[S_WOVER] && !sh[S_WCOURSE]))
			j_raw("null")
		else
		{
			if(sh[S_WOVER])
				j_raw("{^"over^":%d",sh[S_WOVER])
			else
				j_raw("{^"course^":%d,^"until^":%d,^"paid^":%s",sh[S_WCOURSE],max(sh[S_WUNTIL],0),sh[S_WPAID] ? "true" : "false")
			j_raw(",^"to^":")
			j_str(sh[S_WTO])
			j_raw(",^"name^":")
			j_str(sh[S_WNAME])
			j_raw("}")
		}
	}
	j_raw(",^"deed^":%d,^"state^":%d,^"bay^":%d,^"fuel^":%d,^"due^":%d,^"price^":%d,^"empty^":%d,^"law^":%d",sh[S_DEED],sh[S_STATE],max(sh[S_BAY],0),max(sh[S_FUEL],0),max(sh[S_DUE],0),max(sh[S_PRICE],0),max(sh[S_EMPTY],0),sh[S_LAW])
	if(sh[S_STATE] == STATE_GONE && sh[S_CREDIT] > 0 && sh[S_OWNER][0])
		j_raw(",^"credit^":%d",sh[S_CREDIT])
	if(sh[S_WHAT][0])
	{
		j_raw(",^"note^":")
		j_str(sh[S_WHAT])
	}

	j_raw(",^"crew^":[")
	for(new c,num = ArraySize(g_Crew);c < num;c++)
	{
		if(ArrayGetCell(g_Crew,c,C_SHIP) != sh[S_NUM])
			continue
		new cr[CREW]
		ArrayGetArray(g_Crew,c,cr)
		j_raw(first ? "[" : ",[")
		j_str(cr[C_MEMBER])
		j_raw(",")
		j_str(cr[C_NAME])
		j_raw(",%d]",cr[C_RIGHTS])
		first = false
	}

	j_raw("],^"cargo^":[")
	first = true
	for(new c,num = ArraySize(g_Cargo);c < num;c++)
	{
		if(ArrayGetCell(g_Cargo,c,G_SHIP) != sh[S_NUM])
			continue
		new ca[CARGO]
		ArrayGetArray(g_Cargo,c,ca)
		j_raw("%s[%d,%d,",first ? "" : ",",ca[G_BOX],ca[G_CELL])
		j_str(ca[G_ITEM])
		j_raw(",%d]",ca[G_NUM])
		first = false
	}
	j_raw("]")
	benches_json(sh[S_NUM])

	static guns[12289]
	if(guns_out(sh[S_NUM],guns,charsmax(guns)) >= 0)
	{
		j_raw(",^"guns^":^"")
		g_JLen += copy(g_J[g_JLen],J_MAX - g_JLen,guns)
		j_raw("^"")
	}
	j_raw("}")

	if(g_JLen >= J_MAX)
	{
		log_amx("[ARP] ships: ship %d is too long for the central database: it is not written",sh[S_NUM])
		ArraySetCell(g_Ships,i,get_systime() + 60,S_SKIP)
		return 0
	}

	return g_JLen
}

public H9Ships_Piece(from,out[],len)
{
	if(from >= 0 && from < g_JLen)
		copy(out,len,g_J[from])
}

// It went into this commit
public H9Ships_Taken(i,commit)
{
	new sh[SHIP]
	ArrayGetArray(g_Ships,i,sh)
	sh[S_DIRTY] = 0
	sh[S_SENT] = commit
	sh[S_WHAT][0] = 0
	if(sh[S_LETGO])
		sh[S_LETGO] = 2
	ArraySetArray(g_Ships,i,sh)
}

// The commit is written. skipped: the database had a later one already. 1: this server has sent no later one, so its commits are numbered too low.
public H9Ships_Wrote(num,rev,commit,skipped)
{
	new i = ship_any(num)
	if(i < 0)
		return 0

	new sh[SHIP]
	ArrayGetArray(g_Ships,i,sh)
	if(sh[S_STATE] == STATE_FAR)
		return 0
	if(!skipped && rev > sh[S_REV])
	{
		sh[S_REV] = rev
		ArraySetCell(g_Ships,i,rev,S_REV)
	}
	if(sh[S_SENT] != commit)
		return 0

	ArraySetCell(g_Ships,i,0,S_SENT)
	if(sh[S_STATE] == STATE_GONE)
		ship_remove(i)
	else if(sh[S_LETGO] == 2)
		ship_far(i)
	else if(skipped)
	{
		ArraySetCell(g_Ships,i,1,S_DIRTY)
		return 1
	}

	return 0
}

// The commit was not written: its ships go with the next one
public H9Ships_Unsent(commit)
{
	if(g_StCentral)
		for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
			if(ArrayGetCell(g_Ships,i,S_SENT) == commit)
			{
				ArraySetCell(g_Ships,i,0,S_SENT)
				ArraySetCell(g_Ships,i,1,S_DIRTY)
				if(ArrayGetCell(g_Ships,i,S_LETGO) == 2)
					ArraySetCell(g_Ships,i,1,S_LETGO)
			}
}

// The database refused the commit because of this ship. 1: the rest can be sent again; 0: it may be another server's now, and ARP_H9Central asks for the list.
public H9Ships_Refused(num,const err[])
{
	new i = ship_any(num)
	if(i < 0)
		return 1

	// scuttled, and only the answer to that was lost
	if(ArrayGetCell(g_Ships,i,S_STATE) == STATE_GONE && equal(err,"no_ship"))
	{
		ship_remove(i)
		return 1
	}
	if(equal(err,"ship_not_held") || equal(err,"no_ship"))
	{
		// if the list does not have it, it goes, however new it is
		ArraySetCell(g_Ships,i,-1,S_USED)
		return 0
	}

	log_amx("[ARP] ships: the central database does not take ship %d (%s): it is tried again in a minute",num,err)
	ArraySetCell(g_Ships,i,get_systime() + 60,S_SKIP)

	return 1
}

// ---- between servers

bool:ship_concerns(const sh[SHIP])
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_StKnown[id] && is_user_connected(id) && (g_Fetch[id] == sh[S_NUM] || rights_of(id,sh) || has_deed(id,sh)))
			return true

	return false
}

central_tick(now)
{
	static next
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_Fetch[id] && now >= g_FetchNext[id])
			fetch_ask(id,now)

	if(now >= g_NumbersAt && (!g_NextShip || !g_NextDeed || ArraySize(g_PoolShip) < 3 || ArraySize(g_PoolDeed) < 3))
	{
		g_NumbersAt = now + 10
		central_ask("H9Central_Numbers")
	}

	if(now < next)
		return
	next = now + 5

	new bool:any
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		new sh[SHIP]
		ArrayGetArray(g_Ships,i,sh)
		if(sh[S_STATE] == STATE_FAR)
		{
			if(!ship_concerns(sh))
				ship_remove(i)
		}
		else if(sh[S_LETGO] == 1 || ((sh[S_STATE] == STATE_STASHED || (sh[S_STATE] == STATE_DOCKED && sh[S_AWAY])) && !sh[S_LETGO] && !sh[S_COUNT] && !sh[S_WAIT] && now - sh[S_USED] >= FAR_IDLE
		&& !ship_entity(sh[S_NUM])))
		{
			ArraySetCell(g_Ships,i,1,S_LETGO)
			any = true
		}
		else if(sh[S_DIRTY] && sh[S_SKIP] <= now)
			any = true
	}
	if(any)
		st_central(0)
}

// Another server asks for a ship of ours: one that is stashed goes as soon as nobody has its papers open, one that is docked is recalled first.
// A crew that uses it keeps it and is told. In open space it is let go when this game ends (plugin_end)
public H9Ships_Wanted(num,const by[],const who[])
{
	new i = ship_any(num),now = get_systime(),sh[SHIP],text[96],where[32],name[33]
	if(!g_StCentral || !g_Placed || i < 0 || !ship_ours(i))
		return

	ArrayGetArray(g_Ships,i,sh)
	if(sh[S_LETGO] || g_FShip == num)
		return
	if(sh[S_STATE] == STATE_STASHED)
	{
		if(!sh[S_COUNT] && !sh[S_WAIT] && now - sh[S_USED] >= 15)
		{
			ArraySetCell(g_Ships,i,1,S_LETGO)
			st_central(0)
		}
		return
	}
	if(sh[S_GIVE])
		return

	copy(where,charsmax(where),by)
	clean_text(where)
	if(crew_uses(sh))
	{
		copy(name,charsmax(name),who)
		clean_text(name)
		pickup_tell(i,name,where)
		return
	}
	sh[S_GIVE] = 1
	if(sh[S_STATE] == STATE_DOCKED)
	{
		sh[S_STATE] = STATE_RECALLED
		sh[S_DUE] = now
	}
	ArraySetArray(g_Ships,i,sh)
	formatex(text,charsmax(text),"called back from %s",where)
	st_begin()
	st_ship(i)
	st_log(num,"",text)
	st_commit()
	room_tell(sh,"%s is called back from %s. It leaves Bay %d.",sh[S_NAME],where,sh[S_BAY])
}

// The papers of a ship this server does not have
menu_far(id,i)
{
	new sh[SHIP],place[48],port = g_MPort[id]
	ArrayGetArray(g_Ships,i,sh)
	if(port >= 0 ? !at_port(id,DOES_DOCK) : !has_deed(id,sh))
		return

	if(sh[S_FSTATE] == STATE_STASHED || (sh[S_FSTATE] == STATE_RECALLED && !sh[S_FHELD]))
	{
		say(id,"The papers of %s are fetched. One moment.",sh[S_NAME])
		fetch_begin(id,sh[S_NUM],0)
		return
	}

	ship_where(sh,place,charsmax(place))
	menu_begin(id,sh[S_NAME])
	menu_line("%s, owner: %s",sh[S_KINDNAME],sh[S_OWNERNAME])
	menu_line("Now: %s",place)
	if(!equali(sh[S_MAP],SH_SPACE))
		menu_line("It is docked there. Here you can recall it, and take people off its crew.")
	claim_line(sh)
	if(claimable(id,sh))
		menu_line("You can claim it %s, or recall it and claim it here.",equali(sh[S_MAP],SH_SPACE) ? "aboard" : "there")
	menu_gap()
	if(port >= 0)
	{
		if(orbit_waits(id,sh))
			menu_row(id,A_BEAM,0,"Beam up")
		if(far_stash(id,sh))
			menu_row(id,!g_Fetch[id] ? A_FAR_STASH : A_NONE,0,"Stash it")
		if(sh[S_FSTATE] == STATE_RECALLED)
		{
			// recalled there already: when it leaves, and never a second recall
			recall_where(sh,"Recalled",place,charsmax(place))
			menu_row(id,A_NONE,0,"%s",place)
		}
		else if(g_Fetch[id] == sh[S_NUM] && g_FetchFee[id])
			menu_row(id,A_NONE,0,"Recall asked: you pay when it comes (asked for %d:%02d more)",max(0,g_FetchEnd[id] - get_systime()) / 60,max(0,g_FetchEnd[id] - get_systime()) % 60)
		else if((rights_of(id,sh) & RIGHT_STASH) || claimable(id,sh))
			menu_row(id,sh[S_FSTATE] == STATE_DOCKED && !g_Fetch[id] ? A_FETCH : A_NONE,0,"Recall it  $%d",max(0,get_pcvar_num(p_RecallFee)))
	}
	if(rights_of(id,sh) & RIGHT_CREW)
		menu_row(id,A_FAROFF,0,"Take somebody off the crew")
	if(port >= 0)
		menu_row(id,A_SHIPS,0,"Back")
	menu_show(id,"arpship.far")
}

// The ship of his menu while another server has it and he may change its crew: its place in memory, or -1
faroff_ship(id,sh[SHIP])
{
	new i = ship_find(g_MShip[id])
	if(i < 0 || !g_StCentral)
		return -1
	ArrayGetArray(g_Ships,i,sh)
	if(sh[S_STATE] != STATE_FAR)
	{
		menu_ship(id)
		return -1
	}
	if(g_MPort[id] >= 0 ? !at_port(id,DOES_DOCK) : !has_deed(id,sh))
		return -1

	return rights_of(id,sh) & RIGHT_CREW ? i : -1
}

menu_faroff(id)
{
	new sh[SHIP],cr[CREW],name[32]
	if(faroff_ship(id,sh) < 0)
		return
	new c = crew_find(sh[S_NUM],g_MMember[id])
	if(c < 0)
	{
		list_open(id,L_FAROFF)
		return
	}
	ArrayGetArray(g_Crew,c,cr)
	crew_name(cr,name,charsmax(name))

	menu_begin(id,name)
	menu_line("Crew of %s",sh[S_NAME])
	if(equali(sh[S_MAP],SH_SPACE))
		menu_line("If the ship is in that player's game, it is taken out of it.")
	menu_gap()
	menu_row(id,A_FAROFF_YES,0,"Take off the crew")
	menu_row(id,A_FAROFF,0,"Back")
	menu_show(id,"arpship.faroff")
}

do_faroff(id)
{
	new sh[SHIP],now = get_systime()
	if(faroff_ship(id,sh) < 0 || crew_find(sh[S_NUM],g_MMember[id]) < 0 || now < g_NetAsk[id])
		return

	g_NetAsk[id] = now + 3
	if(central_begin("H9Central_CrewOff"))
	{
		callfunc_push_int(id)
		callfunc_push_int(sh[S_NUM])
		callfunc_push_str(g_MMember[id],false)
		callfunc_end()
	}
}

// havoc9.org's answer. ended: the ship was in the game of the one who is off, and is in open space with nobody now
public H9Ships_CrewOff(id,num,code,const err[],const member[],ended)
{
	new sh[SHIP],cr[CREW],name[32],i = ship_find(num)
	if(!g_StCentral || id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || i < 0)
		return

	ArrayGetArray(g_Ships,i,sh)
	if(code != 200)
	{
		if(equal(err,"is_here"))
			menu_ship(id)
		else
			say(id,code == 403 || code == 404 ? "You may not change the crew of that ship." : "havoc9.org does not answer now. Try it again in a moment.")
		return
	}

	copy(name,charsmax(name),"That one")
	new c = crew_find(num,member)
	if(c >= 0)
	{
		ArrayGetArray(g_Crew,c,cr)
		crew_name(cr,name,charsmax(name))
		if(sh[S_STATE] == STATE_FAR)
			ArrayDeleteItem(g_Crew,c)
	}
	say(id,"%s is off the crew of %s.",name,sh[S_NAME])
	if(ended)
	{
		ArraySetCell(g_Ships,i,0,S_FHELD)
		say(id,"The ship was in that player's game. It is in open space with nobody aboard now: recall it, or board it.")
	}
	new who = player_by_key(member)
	if(who && who != id)
		say(who,"You are off the crew of %s.",sh[S_NAME])
}

// Somebody was taken off the crew of a ship of ours on another server. havoc9.org says so until a commit comes without him
public H9Ships_Off(num,const member[])
{
	new sh[SHIP],cr[CREW],text[96],i = ship_any(num)
	if(!g_StCentral || !g_Placed || i < 0 || !ship_ours(i))
		return

	ArrayGetArray(g_Ships,i,sh)
	new c = crew_find(num,member),who = player_by_key(member)
	st_begin()
	st_ship(i)
	if(c >= 0)
	{
		ArrayGetArray(g_Crew,c,cr)
		ArrayDeleteItem(g_Crew,c)
		st_crew_off(num,cr[C_MEMBER])
		formatex(text,charsmax(text),"%s is off the crew, from another server",cr[C_MEMBER])
		st_log(num,"",text)
	}
	st_commit()
	if(c >= 0 && who)
	{
		client_print(who,h9vgui_supported(who) && h9_look_on(who) ? print_console : print_chat,"[ARP] You are off the crew of %s.",sh[S_NAME])
		h9vgui_center(who,"ship.say",255,200,120,4.0,"You are off the crew of^n%s",sh[S_NAME])
	}
}

// He has it called back from the server it is docked at
do_fetch(id)
{
	new sh[SHIP],i = ship_find(g_MShip[id]),bank,wallet,fee = max(0,get_pcvar_num(p_RecallFee))
	if(i < 0)
		return
	ArrayGetArray(g_Ships,i,sh)
	if(sh[S_STATE] != STATE_FAR || sh[S_FSTATE] != STATE_DOCKED || !at_port(id,DOES_DOCK) || (!claimable(id,sh) && !may(id,sh,RIGHT_STASH)))
		return
	if(!can_pay(id,fee,bank,wallet))
	{
		say(id,"A recall costs $%d. You do not have the money.",fee)
		return
	}

	say(id,"%s is called back from %s. You pay when it is here: that can take a few minutes.",sh[S_NAME],sh[S_FNAME])
	say(id,"If its crew is using it they keep it, and are told that you need a pickup.")
	fetch_begin(id,sh[S_NUM],1)
}

fetch_begin(id,num,fee)
{
	new now = get_systime()
	g_Fetch[id] = num
	g_FetchFee[id] = fee
	g_FetchStash[id] = false
	g_FetchEnd[id] = now + (fee ? 600 : 100)
	fetch_ask(id,now)
}

fetch_ask(id,now)
{
	g_FetchNext[id] = now + 10
	new i = ship_find(g_Fetch[id]),sh[SHIP]
	if(i >= 0 && g_FetchFee[id])
	{
		// its crew came for him
		ArrayGetArray(g_Ships,i,sh)
		if(sh[S_STATE] == STATE_DOCKED && !sh[S_AWAY] && equali(sh[S_MAP],g_Map))
		{
			g_Fetch[id] = 0
			say(id,"%s is here, at Bay %d. The recall is over, and costs nothing.",sh[S_NAME],sh[S_BAY])
			return
		}
		if(sh[S_STATE] == STATE_FAR && sh[S_FHELD] && sh[S_ORBIT][0] && sh[S_OHERE])
		{
			g_Fetch[id] = 0
			say(id,"%s is in orbit here with its crew: the spacedock beams you up. The recall is over, and costs nothing.",sh[S_NAME])
			return
		}
	}
	if(now >= g_FetchEnd[id])
	{
		g_Fetch[id] = 0
		if(i >= 0)
		{
			ArrayGetArray(g_Ships,i,sh)
			if(!sh[S_FNAME][0])
				copy(sh[S_FNAME],charsmax(sh[S_FNAME]),"another port")
			say(id,"%s did not come: %s still has it. Ask again later.",sh[S_NAME],sh[S_FNAME])
		}
		return
	}

	if(central_begin("H9Central_Claim"))
	{
		callfunc_push_int(id)
		callfunc_push_int(g_Fetch[id])
		callfunc_push_int(g_FetchFee[id])
		callfunc_end()
	}
}

// The answer: 200, and the ship is ours; 409, another server has it; 0, no answer; else it is not to be had
public H9Ships_Claimed(id,num,code)
{
	if(!g_StCentral || id < 1 || id > MAX_PLAYERS || g_Fetch[id] != num || !g_StKnown[id])
		return

	new i = ship_find(num),sh[SHIP],fee = g_FetchFee[id]
	if(i < 0 || (code != 200 && code != 409 && code != 0))
	{
		g_Fetch[id] = 0
		say(id,"The register does not give that ship out.")
		return
	}

	ArrayGetArray(g_Ships,i,sh)
	if(sh[S_STATE] == STATE_FAR)
	{
		// brought out there meanwhile: the papers say where
		if(code == 409 && !fee && sh[S_FSTATE] != STATE_STASHED)
		{
			g_Fetch[id] = 0
			if(g_MShip[id] == num && is_user_alive(id))
				menu_ship(id)
		}
		return
	}

	g_Fetch[id] = 0
	if(g_FetchStash[id])
	{
		g_FetchStash[id] = false
		if(sh[S_STATE] == STATE_DOCKED && equali(sh[S_MAP],SH_SPACE) && at_port(id,DOES_DOCK) && may(id,sh,RIGHT_STASH))
		{
			space_stash(id,i)
			return
		}
	}
	if(fee && (sh[S_STATE] == STATE_STASHED || sh[S_STATE] == STATE_DOCKED))
	{
		fetch_pay(id,i)
		return
	}
	// somebody recalled it meanwhile: it is not paid for twice
	if(fee && sh[S_STATE] == STATE_RECALLED)
		say(id,"%s is recalled already. You do not pay again.",sh[S_NAME])
	// nobody paid for a ship that is docked elsewhere
	if(sh[S_STATE] == STATE_DOCKED && sh[S_AWAY])
	{
		ArraySetCell(g_Ships,i,1,S_LETGO)
		st_central(0)
		return
	}
	if(g_MShip[id] == num && is_user_alive(id))
		menu_ship(id)
}

// It is here, stashed; or it stood at a server that is gone, and is recalled from there
fetch_pay(id,i)
{
	new sh[SHIP],bank,wallet,text[96],fee = max(0,get_pcvar_num(p_RecallFee)),wait = max(0,get_pcvar_num(p_RecallWait))
	ArrayGetArray(g_Ships,i,sh)
	if(!can_pay(id,fee,bank,wallet))
	{
		say(id,"A recall costs $%d. You do not have the money: %s stays with the register.",fee,sh[S_NAME])
		ArraySetCell(g_Ships,i,1,S_LETGO)
		st_central(0)
		return
	}

	new bool:docked = sh[S_STATE] == STATE_DOCKED
	if(docked)
	{
		sh[S_STATE] = STATE_RECALLED
		sh[S_DUE] = get_systime() + wait
		ArraySetArray(g_Ships,i,sh)
	}
	formatex(text,charsmax(text),"recalled from %s for %d",sh[S_FNAME],fee)
	st_begin()
	st_ship(i)
	st_money(id,bank,wallet)
	st_log(sh[S_NUM],g_StKey[id],text)
	st_commit()
	set_money(id,bank,wallet)

	if(docked)
	{
		recall_paid(sh[S_NUM],g_StKey[id],fee)
		say(id,"%s is recalled for $%d. It leaves in %d:%02d and is stashed then: any spaceport can bring it out.",sh[S_NAME],fee,wait / 60,wait % 60)
	}
	else
		say(id,"%s is back and stashed, for $%d. Any spaceport can bring it out.",sh[S_NAME],fee)
}

// His ships as the database has them now, at most every 10 seconds
list_fresh(id)
{
	new now = get_systime()
	if(!g_StCentral || now < g_ListAt[id])
		return

	g_ListAt[id] = now + 10
	if(central_begin("H9Central_Ships"))
	{
		callfunc_push_int(id)
		callfunc_end()
	}
}

public TaskList(task)
{
	new id = task - SH_TASK - 100
	if(id < 1 || id > MAX_PLAYERS || !g_StKnown[id] || !is_user_connected(id))
		return

	g_ListAt[id] = 0
	list_fresh(id)
}

// An account by its name, for the crew or a transfer
central_find(id,what,const text[])
{
	if(!central_begin("H9Central_Find"))
		return

	callfunc_push_int(id)
	callfunc_push_int(what)
	callfunc_push_int(g_MShip[id])
	callfunc_push_str(text,false)
	callfunc_end()
}

public H9Ships_Found(id,what,num,code,const member[],const name[])
{
	if(!g_StCentral || id < 1 || id > MAX_PLAYERS || !g_StKnown[id] || g_MShip[id] != num || !is_user_alive(id))
		return

	if(code == 200 && member[0])
		person_found(id,what,member,name)
	else
		say(id,code == 404 ? "There is no HAVOC 9 account of that name." : "The register does not answer. Try again.")
}

// ---------------------------------------------------------------------------------------------------------------------- travelling
//
// The terminal in a ship's cockpit (its marker ship_terminal) flies it: to a port, to open space, or to an adventure. A trip takes fuel and, for now, stands on a map change:
// everybody on this server comes along, so it is for a player's own game (arp_h9_ships_travel 1) or for a server that wants it (2).
//
// WHERE TO: every map of the maps folder that has bays (info_h9_dock) and takes ships (maps\<map>_subbsp.txt) is a port, an adventure map (adv_) among them, and every
// other adventure map is a place to go. An adventure that is a port is listed twice: as a port (the ship lands in a bay) and as an adventure (it waits over it, and
// its transporter beams everybody down to the map's player spawns); dest_of() names which of the two it wants.
// Nothing is listed by hand. Open space is h9_tsrp_space: one bay with the key "space", in which one ship at a time is placed. The others that are in space are only in the books.
//
// HOW: after a countdown the books are written (the ship is docked at the bay it flies to, its fuel is used), and only when they are written does the map change. The places of
// the people aboard, from the ship's origin, go to data\arp_h9_trip.txt, and on the new map each of them is put there again, or at the ship's boarding point. A ship that its
// new bay cannot take is stashed, as after any map change. On an adventure map the ship is not there: it stays in open space, and /ship takes everybody back up.

#define TRIP_WAIT 10         // seconds the books have to be written, and the map to change
#define TRIP_WAIT_CENTRAL 45 // on the central books: a call that does not get through is sent again meanwhile (ARP_H9Central)
#define TRIP_ARRIVE 300      // seconds the people aboard have to come in on the new map
#define TRIP_FEET 37.0       // a standing player's origin over the floor, and a little

trip_init()
{
	g_Dests = ArrayCreate(DEST)
	g_Riders = ArrayCreate(RIDER)
	datadir_file(g_TripFile,charsmax(g_TripFile))
	trip_read()
	g_Guests = ArrayCreate(GUEST)
	if(g_Books == BOOKS_LOCAL)
		guests_read()
	g_Relay = board_own_game() && cvar_exists("_h9p2p_host") && get_cvar_num("_h9p2p_host")
	board_init()
	ARP_RegisterChat("/ship","CmdShip","- go back aboard your ship in open space")
}

datadir_file(out[],len)
{
	get_datadir(out,len)
	add(out,len,"/arp_h9_trip.txt")
}

// "h9_tsrp_spaceport" is Spaceport
map_title(const map[],out[],len)
{
	static const front[][] = {"h9_tsrp_","h9_rp_","tsrp_","rp_","adv_","h9_"}
	new at
	for(new i;i < sizeof(front);i++)
		if(equali(map,front[i],strlen(front[i])))
		{
			at = strlen(front[i])
			break
		}

	copy(out,len,map[at])
	replace_string(out,len,"_"," ")
	out[0] = toupper(out[0])
}

where_title(const map[],out[],len)
{
	if(equali(map,SH_SPACE))
		copy(out,len,"open space")
	else
		map_title(map,out,len)
}

// ---- the places to go

public TripScan()
{
	new file[64],dir = open_dir("maps",file,charsmax(file)),len
	if(!dir)
		return

	do
	{
		len = strlen(file)
		if(len < 5 || len > 35 || !equali(file[len - 4],".bsp"))
			continue
		file[len - 4] = 0
		if(equali(file,g_Map) || equali(file,SH_SPACE))
			continue

		new d[DEST]
		copy(d[D_MAP],charsmax(d[D_MAP]),file)
		map_title(file,d[D_TITLE],charsmax(d[D_TITLE]))
		if(equali(file,"adv_",4))
		{
			// a test map is no adventure to fly to
			if(containi(file,"test") != -1)
				continue
			// an adventure with bays that takes ships (adv_space_asteroid's landing deck, adv_space_derelict_1's hangar) is a port: a ship flies
			// there and lands, and the adventure begins on foot from its bay. It is an adventure as well: the ship can wait over it instead, and
			// beam everybody down (both entries carry the map; the lists show each in its own place, Ports or Adventures)
			if(dest_kinds(d) && dest_bays(d))
				ArrayPushArray(g_Dests,d)
			d[D_ADV] = 1
			ArrayPushArray(g_Dests,d)
		}
		else if(dest_kinds(d) && dest_bays(d))
			ArrayPushArray(g_Dests,d)
	}
	while(next_file(dir,file,charsmax(file)))
	close_dir(dir)

	ArraySort(g_Dests,"DestOrder")
}

public DestOrder(Array:list,a,b)
{
	new one[DEST],two[DEST]
	ArrayGetArray(list,a,one)
	ArrayGetArray(list,b,two)

	return strcmp(one[D_TITLE],two[D_TITLE],true)
}

// The ships a map loads: subbsp.txt is for every map
bool:dest_kinds(d[DEST])
{
	new path[80],line[128]
	for(new i;i < 2;i++)
	{
		if(i)
			copy(path,charsmax(path),"subbsp.txt")
		else
			formatex(path,charsmax(path),"maps/%s_subbsp.txt",d[D_MAP])

		new f = fopen(path,"rt")
		if(!f)
			continue
		while(fgets(f,line,charsmax(line)))
		{
			trim(line)
			if(!line[0] || line[0] == '/' || line[0] == '#')
				continue
			add(d[D_KINDS],charsmax(d[D_KINDS]),line)
			add(d[D_KINDS],charsmax(d[D_KINDS]),";")
		}
		fclose(f)
	}

	return d[D_KINDS][0] != 0
}

dest_bay_add(d[DEST],bay,class,const size[3])
{
	new n = d[D_NUM]
	if(bay < 1 || n >= SH_DBAYS)
		return

	d[D_BAY + n] = bay
	d[D_CLASS + n] = class
	for(new k;k < 3;k++)
		d[D_SIZE + n * 3 + k] = size[k]
	d[D_NUM]++
}

dest_size(const value[],size[3])
{
	new part[3][12]
	parse(value,part[0],11,part[1],11,part[2],11)
	for(new k;k < 3;k++)
		size[k] = str_to_num(part[k])
}

// The bays of a map that is not loaded: the sections of its ports.ini, and the entities in its file
bool:dest_bays(d[DEST])
{
	new path[128],line[256],key[64],value[256],at,len,bool:dock,bool:space,bay,class,size[3],what
	get_configsdir(path,charsmax(path))
	format(path,charsmax(path),"%s/arp/maps/%s/ports.ini",path,d[D_MAP])
	new ini = fopen(path,"rt")
	if(ini)
	{
		while((what = ini_next(ini,key,charsmax(key),value,charsmax(value))))
		{
			if(what == 1)
			{
				dest_bay_add(d,bay,class,size)
				bay = equali(key,"bay ",4) ? str_to_num(key[4]) : 0
				class = 0
				arrayset(size,0,3)
			}
			else if(equali(key,"maxclass"))
				class = ini_class(value)
			else if(equali(key,"size"))
				dest_size(value,size)
		}
		dest_bay_add(d,bay,class,size)
		fclose(ini)
	}

	formatex(path,charsmax(path),"maps/%s.bsp",d[D_MAP])
	new f = fopen(path,"rb")
	if(!f)
		return d[D_NUM] > 0

	// the version, then where the entities are
	fseek(f,4,SEEK_SET)
	fread(f,at,BLOCK_INT)
	fread(f,len,BLOCK_INT)
	if(at <= 0 || len <= 0 || fseek(f,at,SEEK_SET))
	{
		fclose(f)
		return d[D_NUM] > 0
	}

	while(ftell(f) < at + len && fgets(f,line,charsmax(line)))
	{
		if(line[0] == '{')
		{
			dock = false
			space = false
			bay = 0
			class = 0
			arrayset(size,0,3)
		}
		else if(line[0] == '}')
		{
			if(dock && !space)
				dest_bay_add(d,bay,class,size)
		}
		else if(line[0] == '"' && (line[1] == 'c' || line[1] == 'b' || line[1] == 'm' || line[1] == 's'))
		{
			parse(line,key,charsmax(key),value,charsmax(value))
			if(equal(key,"classname"))
				dock = bool:equal(value,"info_h9_dock")
			else if(equal(key,"bay"))
				bay = str_to_num(value)
			else if(equal(key,"space"))
				space = str_to_num(value) != 0
			else if(equal(key,"maxclass"))
				class = ini_class(value)
			else if(equal(key,"size"))
				dest_size(value,size)
		}
	}
	fclose(f)

	return d[D_NUM] > 0
}

// The map loads this kind of ship and has a bay it fits
bool:dest_takes(const d[DEST],k,n)
{
	if(d[D_CLASS + n] && g_KClass[k] > d[D_CLASS + n])
		return false
	for(new i;i < 3;i++)
		if(d[D_SIZE + n * 3 + i] && g_KSize[k][i] > d[D_SIZE + n * 3 + i])
			return false

	return true
}

// The first free bay for a ship of this kind: 0 every one is taken, -1 the port does not take such a ship
dest_bay(const d[DEST],k)
{
	new best = -1
	if(k < 0 || containi(d[D_KINDS],g_KBsp[k]) < 0)
		return best

	for(new n;n < d[D_NUM];n++)
	{
		if(!dest_takes(d,k,n))
			continue

		new bool:taken
		for(new i = ArraySize(g_Ships) - 1;i >= 0 && !taken;i--)
		{
			new sh[SHIP]
			ArrayGetArray(g_Ships,i,sh)
			taken = (sh[S_STATE] == STATE_DOCKED || sh[S_STATE] == STATE_RECALLED) && !sh[S_AWAY] && sh[S_BAY] == d[D_BAY + n] && equali(sh[S_MAP],d[D_MAP])
		}
		if(!taken)
			return d[D_BAY + n]
		best = 0
	}

	return best
}

// ---- the terminal

bool:in_space(const sh[SHIP])
	return (sh[S_STATE] == STATE_DOCKED || sh[S_STATE] == STATE_RECALLED) && !sh[S_AWAY] && equali(sh[S_MAP],SH_SPACE)

// Ships may fly from here
bool:travel_on()
{
	new mode = get_pcvar_num(p_Travel)

	return get_pcvar_num(p_On) && (mode >= 2 || (mode == 1 && !is_dedicated_server()))
}

// The terminal and the pad open for everybody aboard, with the rows grey for who may not fly the ship: he hears it as well
may_not(id)
{
	new i = ship_find(g_MShip[id]),sh[SHIP]
	if(i < 0)
		return
	ArrayGetArray(g_Ships,i,sh)
	if(!(rights_of(id,sh) & RIGHT_LAUNCH))
		no_sound(id)
}

public _Terminal(id,ent)
{
	if(!is_user_alive(id) || !pev_valid(ent))
		return PLUGIN_HANDLED
	if(!g_Up || !g_StKnown[id])
	{
		say(id,"The ship's computer does not answer yet. Try it again in a moment.")
		no_sound(id)
		return PLUGIN_HANDLED
	}

	if(web_refuse(id))
		return PLUGIN_HANDLED
	g_MShip[id] = pev(ent,pev_iuser2)
	g_AtPad[id] = 0
	may_not(id)
	menu_fly(id)

	return PLUGIN_HANDLED
}

// E on the console of a ship's transporter pad
public _Pad(id,ent)
{
	if(!is_user_alive(id) || !pev_valid(ent))
		return PLUGIN_HANDLED
	if(!g_Up || !g_StKnown[id])
	{
		say(id,"The ship's computer does not answer yet. Try it again in a moment.")
		no_sound(id)
		return PLUGIN_HANDLED
	}

	if(web_refuse(id))
		return PLUGIN_HANDLED
	g_MShip[id] = pev(ent,pev_iuser2)
	g_AtPad[id] = ent
	may_not(id)
	menu_pad(id)

	return PLUGIN_HANDLED
}

// He stands at the terminal or at the transporter pad of his menu's ship: for the transporter. Its place in memory, or -1
at_beam(id,sh[SHIP])
{
	new i = at_terminal(id,sh)
	if(i >= 0)
		return i
	new pad = g_AtPad[id]
	if(!pad || !pev_valid(pad) || !is_user_alive(id) || ship_find(g_MShip[id]) < 0)
		return -1
	i = menu_ship_of(id,sh)
	if(i < 0 || pev(pad,pev_iuser2) != sh[S_NUM] || !ARP_NpcDistance(id,pad))
		return -1
	return i
}

// The pad's console: down to what the ship is in orbit of, the same as the terminal's transporter
menu_pad(id)
{
	new sh[SHIP],i = at_beam(id,sh)
	if(i < 0 || !g_AtPad[id])
		return

	new bool:may_fly = (rights_of(id,sh) & RIGHT_LAUNCH) != 0
	menu_begin(id,"Transporter pad")
	menu_line("%s",sh[S_NAME])
	if(g_FShip == sh[S_NUM])
		menu_line("The ship is under way. Wait until it is still.")
	else if(g_Space && g_OverShip == sh[S_NUM])
	{
		menu_line("Over: %s",g_OverName)
		menu_gap()
		menu_row(id,may_fly && !g_FShip ? A_OVER_DOWN : A_NONE,0,"Beam down to %s",g_OverName)
		if(!may_fly)
			menu_line("Everybody aboard comes along: that needs the right Launch.")
	}
	else if(net_on() && in_space(sh) && sh[S_ORBIT][0])
	{
		menu_line("In orbit of %s",sh[S_ONAME])
		menu_gap()
		menu_row(id,sh[S_STATE] == STATE_DOCKED && !sh[S_COUNT] && !g_FShip ? A_DOWN : A_NONE,0,"Beam down to %s",sh[S_ONAME])
	}
	else if(in_space(sh))
		menu_line("In open space: nothing below to beam down to.")
	else
		menu_line("The ship stands in a bay: go out by its doors.")
	menu_show(id,"arpship.pad")
}

// He stands at the terminal of his menu's ship, which is at rest here: its place in memory, or -1
at_terminal(id,sh[SHIP])
{
	new i = menu_ship_of(id,sh)
	if(i < 0 || !sh[S_TERM] || !pev_valid(sh[S_TERM]) || !is_user_alive(id) || !ARP_NpcDistance(id,sh[S_TERM]))
		return -1

	return i
}

trip_fuel()
	return max(0,get_pcvar_num(p_TripFuel))

// a trip to open space alone (arp_h9_ships_space_fuel; -1: trip_fuel)
space_fuel()
{
	new f = get_pcvar_num(p_SpaceFuel)
	return f >= 0 ? f : trip_fuel()
}

// What the way to that server takes: nothing when the ship is in its orbit
net_fuel(const sh[SHIP],const to[])
{
	// a course flown on in open space: the take-off paid the trip
	if(g_FPaid)
		return 0
	return net_fuel_of(sh,to)
}

net_fuel_of(const sh[SHIP],const to[])
{
	if(equal(to,SH_SPACE))
		return space_fuel()
	return sh[S_ORBIT][0] && in_space(sh) && equal(sh[S_ORBIT],to) ? 0 : trip_fuel()
}

menu_fly(id)
{
	new sh[SHIP],i = at_terminal(id,sh),place[48]
	if(i < 0)
		return

	new bool:space = in_space(sh),bool:may_fly = (rights_of(id,sh) & RIGHT_LAUNCH) != 0,bool:fuel = sh[S_FUEL] >= trip_fuel(),bool:over = space && sh[S_ORBIT][0]
	ship_where(sh,place,charsmax(place))
	menu_begin(id,"Ship terminal")
	menu_line("%s, owner: %s",sh[S_NAME],sh[S_OWNERNAME])
	menu_line("Now: %s",place)
	menu_line("Fuel: %d of %d. A trip takes %d.",sh[S_FUEL],sh[S_KIND] < 0 ? 0 : g_KTank[sh[S_KIND]],trip_fuel())
	if(g_FShip == sh[S_NUM])
	{
		if(g_FCruise)
			menu_line("Under way: %d seconds left.",max(0,g_FCruise - get_systime()))
		menu_gap()
		menu_row(id,may_fly && !g_FGo ? A_FLY_STOP : A_NONE,0,g_FCruise ? "Stop: drop out of the cruise" : "Stop: do not leave")
		menu_show(id,"arpship.fly")
		return
	}
	if(g_Space && g_OverShip == sh[S_NUM])
	{
		menu_line("Over: %s",g_OverName)
		menu_row(id,may_fly && !g_FShip ? A_OVER_DOWN : A_NONE,0,"Transporter: beam down to %s",g_OverName)
	}

	new bool:maps = travel_on(),bool:net = net_on()
	if(!maps && !net)
		menu_line("Ships do not fly from this server.")
	else if(!may_fly)
		menu_line("You may not fly this ship.")
	else if(sh[S_STATE] == STATE_RECALLED)
		menu_line("It has been recalled.")
	else if(!fuel)
		menu_line("\rThere is not enough fuel for a trip.")
	claim_line(sh)
	new bool:go = may_fly && sh[S_STATE] == STATE_DOCKED && !sh[S_COUNT] && !g_FShip,bool:sfuel = sh[S_FUEL] >= space_fuel()
	menu_gap()
	if(net)
	{
		if(over)
			menu_row(id,sh[S_STATE] == STATE_DOCKED && !sh[S_COUNT] && !g_FShip ? A_DOWN : A_NONE,0,"Beam down to %s",sh[S_ONAME])
		menu_row(id,go && (fuel || over) ? A_NET : A_NONE,0,"Fly to another server")
		if(!maps && !space)
			menu_row(id,go && sfuel ? A_NET_SPACE : A_NONE,0,"Fly to open space")
	}
	if(maps || net)
		menu_row(id,go ? A_FLY_RANDOM : A_NONE,0,"Join random adventure")
	if(maps || !net)
	{
		go = go && maps
		menu_row(id,go && fuel ? A_FLY_LIST : A_NONE,0,"Fly to a port%s",own_game() ? " in your own game" : "")
		if(!space)
			menu_row(id,go && sfuel ? A_FLY_SPACE : A_NONE,0,"Fly to open space")
		menu_row(id,go && fuel ? A_FLY_LIST : A_NONE,1,"Fly to an adventure")
		if(space && !fuel)
			menu_row(id,go ? A_FLY_LIST : A_NONE,2,"Call a tow to a port  $%d",tow_fee(id))
	}
	if((sh[S_LAW] & LAW_FITTED) && law_on())
		menu_row(id,may_fly ? A_QUIET : A_NONE,0,"Transponder: %s",sh[S_LAW] & LAW_QUIET ? "on, nobody is told where it goes" : "off")
	if(rights_of(id,sh) & RIGHT_CREW)
		menu_row(id,A_GUESTS,2,"Guests")
	if(claimable(id,sh))
		menu_row(id,A_CLAIM,0,"Claim this ship")
	menu_show(id,"arpship.fly")
}

// arp_h9_ships_own_game: a port of this game is a map of the player's own game, not a server that is open, and the terminal says so
bool:own_game()
	return p_OwnGame && get_pcvar_num(p_OwnGame) != 0 && !is_dedicated_server()

// A tow costs what a recall does, and takes what he has when that is less: nobody is left in space
tow_fee(id)
	return clamp(get_pcvar_num(p_RecallFee),0,max(0,ARP_GetUserBank(id)) + max(0,ARP_GetUserWallet(id)))

// How many people are aboard, and how many are not
trip_people(ent,&other)
{
	new Float:lo[3],Float:hi[3],n
	other = 0
	if(ent && pev_valid(ent))
	{
		pev(ent,pev_absmin,lo)
		pev(ent,pev_absmax,hi)
	}
	// people only: the citizens and soldiers of a game (bots) go with any map change and are not counted
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id) || is_user_hltv(id) || is_user_bot(id))
			continue
		if(ent && is_user_alive(id) && inside(id,lo,hi))
			n++
		else
			other++
	}

	return n
}

// ---- Join random

// How many people are aboard, with those tagged to him (ARP_H9Tags) wherever they are on the map
random_party(id,const sh[SHIP],list[MAX_PLAYERS],&n)
{
	new Float:lo[3],Float:hi[3],ent = sh[S_ENT]
	n = 0
	if(ent && pev_valid(ent))
	{
		pev(ent,pev_absmin,lo)
		pev(ent,pev_absmax,hi)
	}
	new bool:tags = is_plugin_loaded("ARP_H9Tags.amxx",true) >= 0
	for(new p = 1;p <= MAX_PLAYERS && n < MAX_PLAYERS;p++)
	{
		if(!is_user_alive(p) || is_user_bot(p))
			continue
		new bool:with = p == id || (ent && pev_valid(ent) && inside(p,lo,hi))
		if(!with && tags && callfunc_begin("H9Tags_LeaderOf","ARP_H9Tags.amxx") == 1)
		{
			callfunc_push_int(p)
			with = callfunc_end() == id
		}
		if(with)
			list[n++] = p
	}
}

// havoc9.org is asked which adventure servers are open; without ARP_H9Central, a flight to an adventure map of this game at random
do_random(id)
{
	new sh[SHIP],i = at_terminal(id,sh)
	if(i < 0 || !may(id,sh,RIGHT_LAUNCH))
		return
	if(g_FShip || g_RAsk[id])
	{
		say(id,"One moment.")
		return
	}

	new list[MAX_PLAYERS],n
	random_party(id,sh,list,n)
	ArrayClear(g_ROpen[id])
	ArrayClear(g_ROwn[id])
	if(net_on() && is_plugin_loaded("ARP_H9Central.amxx",true) >= 0 && callfunc_begin("H9Central_Adventures","ARP_H9Central.amxx") == 1)
	{
		g_RAsk[id] = true
		say(id,"Finding an open adventure...")
		callfunc_push_int(id)
		callfunc_push_int(max(1,n))
		callfunc_push_int(1)
		callfunc_end()
		return
	}
	random_local(id)
}

public H9Adv_Begin(id)
{
	if(id >= 1 && id <= MAX_PLAYERS && g_ROpen[id])
	{
		ArrayClear(g_ROpen[id])
		ArrayClear(g_ROwn[id])
	}
}

public H9Adv_Add(id,const address[],const name[],const map[],const n[])
{
	// Join random never sends anyone to a vacuum map (include\ApolloRP_H9Vacuum.inc)
	if(id < 1 || id > MAX_PLAYERS || !g_RAsk[id] || !address[0] || h9_vacuum_map(map))
		return
	new line[112]
	formatex(line,charsmax(line),"%s|%s|%s",address,name[0] ? name : address,map)
	ArrayPushString(n[2] ? g_ROwn[id] : g_ROpen[id],line)
}

public H9Adv_End(id,code)
{
	if(id < 1 || id > MAX_PLAYERS || !g_RAsk[id])
		return
	g_RAsk[id] = false
	if(!is_user_alive(id))
		return

	new Array:list = ArraySize(g_ROpen[id]) ? g_ROpen[id] : g_ROwn[id],count = ArraySize(list)
	if(code != 200 || !count)
	{
		say(id,code != 200 ? "HAVOC 9 does not answer: a random adventure of this game." : "No adventure server is open now: a random adventure of this game.")
		random_local(id)
		return
	}

	new line[112],part[40],rest[112]
	ArrayGetString(list,random(count),line,charsmax(line))
	strtok(line,g_RAddr[id],charsmax(g_RAddr[]),rest,charsmax(rest),'|',1)
	strtok(rest,part,charsmax(part),line,charsmax(line),'|',1)
	copy(g_RName[id],charsmax(g_RName[]),part)
	copy(g_RMap[id],charsmax(g_RMap[]),line)
	menu_random(id)
}

menu_random(id)
{
	new sh[SHIP],i = at_terminal(id,sh),title[40],list[MAX_PLAYERS],n
	if(i < 0)
		return
	map_title(g_RMap[id],title,charsmax(title))
	random_party(id,sh,list,n)
	menu_begin(id,sh[S_NAME])
	menu_line("Join random: %s",g_RName[id])
	menu_line("Adventure: %s",title)
	menu_line("Going: %d (aboard, and tagged to you)",n)
	if(random_flies())
		menu_line(g_Space ? "It flies there through open space (%d s); the transporter takes you down." : "It takes off and flies there (%d s); the transporter takes you down.",cruise_secs())
	else
		menu_line("The ship stays here. No fuel is used.")
	menu_gap()
	menu_row(id,A_RANDOM_YES,0,"Go")
	menu_row(id,A_FLY,0,"Back")
	menu_show(id,"arpship.random")
}

// Everybody aboard, and those tagged to him, go to that server; the ship stays where it is
do_random_go(id)
{
	new sh[SHIP],i = at_terminal(id,sh),list[MAX_PLAYERS],n
	if(i < 0 || !may(id,sh,RIGHT_LAUNCH) || !g_RAddr[id][0])
		return
	if(random_flies())
	{
		random_trip(id,i,sh)
		return
	}
	random_party(id,sh,list,n)
	ship_news(sh,"%s takes everybody aboard to %s.",sh[S_NAME],g_RName[id])
	log_amx("[ARP] ships: %N joins %s (%s) with %d",id,g_RName[id],g_RAddr[id],n)
	// the player whose own game this is goes last, so that it does not close under the others
	new bool:host
	for(new k;k < n;k++)
	{
		if(board_host(list[k]))
			host = true
		else
			game_to(list[k],g_RAddr[id],g_RName[id])
	}
	if(host)
	{
		copy(g_OverTo,charsmax(g_OverTo),g_RAddr[id])
		copy(g_OverName,charsmax(g_OverName),g_RName[id])
		g_OverHostAt = get_systime() + 3
	}
	g_RAddr[id][0] = 0
}

// With cruises the ship flies to the server Join random found: from open space, or from a port of this game by taking off first.
// From a dedicated server's port it sends everybody at once, as without cruises.
bool:random_flies()
	return cruise_secs() > 0 && (g_Space || travel_on() || net_on())

random_trip(id,i,const sh[SHIP])
{
	if(leave_refused(id,sh))
		return
	if(sh[S_FUEL] < trip_fuel())
	{
		say(id,"A trip takes %d fuel. %s has %d.",trip_fuel(),sh[S_NAME],sh[S_FUEL])
		return
	}

	net_end()
	g_FTow = false
	g_FUp = false
	copy(g_FRandAddr,charsmax(g_FRandAddr),g_RAddr[id])
	copy(g_FRandName,charsmax(g_FRandName),g_RName[id])
	g_FDest = -1
	if(g_Space)
	{
		g_FRandom = true
		g_FTo[0] = 0
	}
	else if(!travel_on())
	{
		// a dedicated server's port: it takes off into the pilot's own game, and the course goes with the ship through havoc9.org
		new to[32],name[40]
		copy(to,charsmax(to),g_RAddr[id])
		copy(name,charsmax(name),g_RName[id])
		g_RAddr[id][0] = 0
		net_begin(id,SH_SPACE,"open space",NET_LAND)
		if(g_FShip == sh[S_NUM] && g_FNet && net_up())
			course_set(COURSE_RANDOM,to,name)
		return
	}
	else
	{
		// a port of this game: it takes off into open space first, and the course flies on from there
		g_FCourseKind = COURSE_RANDOM
		copy(g_FTo,charsmax(g_FTo),SH_SPACE)
		if(!trip_place(sh))
		{
			net_end()
			say(id,"%s cannot take off from here.",sh[S_NAME])
			return
		}
	}
	new wait = max(1,get_pcvar_num(p_TripWait))
	g_FShip = sh[S_NUM]
	g_FPilot = get_user_userid(id)
	g_FAt = get_systime() + wait
	g_FGo = 0
	ArraySetCell(g_Ships,i,WHY_FLY,S_WHY)
	ArraySetCell(g_Ships,i,g_FAt,S_COUNT)
	ship_news_away(sh,"%s (owner: %s) leaves for %s in %d seconds.",sh[S_NAME],sh[S_OWNERNAME],g_FRandName,wait)
	g_RAddr[id][0] = 0
}

// An adventure map of this game at random (never a test map), asked as "Fly to an adventure" asks
random_local(id)
{
	new d[DEST],pick[64],n
	for(new k,num = ArraySize(g_Dests);k < num && n < sizeof pick;k++)
	{
		ArrayGetArray(g_Dests,k,d)
		if(d[D_ADV] && !h9_vacuum_map(d[D_MAP]))
			pick[n++] = k
	}
	if(!n || !travel_on())
	{
		say(id,"There is no adventure to fly to from here.")
		return
	}
	g_MWay[id] = 1
	g_MDest[id] = pick[random(n)]
	menu_fly_yes(id)
}

// Asked once more. g_MDest: the place in g_Dests, -1 open space
menu_fly_yes(id)
{
	new sh[SHIP],i = at_terminal(id,sh),title[32],other,d[DEST]
	if(i < 0)
		return
	if(g_MDest[id] >= 0)
	{
		ArrayGetArray(g_Dests,g_MDest[id],d)
		copy(title,charsmax(title),d[D_TITLE])
	}
	else
		copy(title,charsmax(title),"open space")

	new n = trip_people(sh[S_ENT],other)
	menu_begin(id,sh[S_NAME])
	menu_line("To: %s",title)
	if(g_MDest[id] >= 0 && !d[D_ADV] && own_game())
	{
		menu_line("\rNo server is open for it: the landing loads %s in your own game.",title)
		if(net_on())
			menu_line("Fly to another server lands at a server that is open, and names it.")
	}
	if(g_MWay[id] == 2)
		menu_line("The tow costs $%d.",tow_fee(id))
	else
		menu_line("Fuel: %d of the %d in the tank",g_MDest[id] < 0 ? space_fuel() : trip_fuel(),sh[S_FUEL])
	menu_line("Aboard: %d",n)
	if(other)
		menu_line("\r%d other player%s in this game %s not aboard: the landing changes the map for everyone in it.",other,other == 1 ? "" : "s",other == 1 ? "is" : "are")
	if(d[D_ADV] && cruise_secs() > 0)
		menu_line("It flies through open space (%d s) and waits over it: the transporter takes you down.",cruise_secs())
	else if(d[D_ADV])
		menu_line("The ship waits in open space. Say /ship there to come back.")
	else if(cruise_secs() > 0 && g_MDest[id] >= 0 && g_MWay[id] != 2)
		menu_line(g_Space ? "It flies through open space (%d s), then lands." : "It takes off, flies through open space (%d s), then lands.",cruise_secs())
	menu_gap()
	menu_row(id,A_FLY_YES,0,"Leave")
	menu_row(id,A_FLY,0,"Back")
	menu_show(id,"arpship.flyyes")
}

do_fly(id)
{
	new sh[SHIP],i = at_terminal(id,sh),d[DEST]
	if(i < 0 || !may(id,sh,RIGHT_LAUNCH))
		return
	if(!travel_on())
	{
		say(id,"Ships do not fly from this server.")
		return
	}
	if(leave_refused(id,sh))
		return

	g_FTow = g_MWay[id] == 2
	new need = g_MDest[id] < 0 ? space_fuel() : trip_fuel()
	if(g_FTow ? !in_space(sh) : sh[S_FUEL] < need)
	{
		say(id,"A trip takes %d fuel. %s has %d.",need,sh[S_NAME],sh[S_FUEL])
		return
	}

	if(g_MDest[id] < 0)
	{
		copy(g_FTo,charsmax(g_FTo),SH_SPACE)
		g_FDest = -1
	}
	else
	{
		ArrayGetArray(g_Dests,g_MDest[id],d)
		copy(g_FTo,charsmax(g_FTo),d[D_MAP])
		g_FDest = g_MDest[id]
	}
	trip_flags_clear()
	// with cruises, a ship at a port of this game takes off into open space first, and flies the course on from there
	if(cruise_secs() > 0 && !g_Space && g_FDest >= 0 && !g_FTow)
	{
		g_FCourseKind = d[D_ADV] ? COURSE_ADV : COURSE_PORT
		copy(g_FCourse,charsmax(g_FCourse),d[D_MAP])
		copy(g_FTo,charsmax(g_FTo),SH_SPACE)
		g_FDest = -1
	}
	if(!trip_place(sh))
	{
		say(id,"There is no free bay for %s there.",sh[S_NAME])
		return
	}

	new wait = max(1,get_pcvar_num(p_TripWait)),title[32]
	where_title(g_FTo,title,charsmax(title))
	g_FShip = sh[S_NUM]
	g_FPilot = get_user_userid(id)
	g_FAt = get_systime() + wait
	g_FGo = 0
	g_FUp = false
	g_FNet = false
	ArraySetCell(g_Ships,i,WHY_FLY,S_WHY)
	ArraySetCell(g_Ships,i,g_FAt,S_COUNT)
	ship_news_away(sh,"%s (owner: %s) leaves for %s in %d seconds.",sh[S_NAME],sh[S_OWNERNAME],title,wait)
}

// Where the ship itself goes on this trip: g_FMap and g_FBay. False: there is no place for it
bool:trip_place(const sh[SHIP])
{
	new d[DEST]
	if(g_FDest >= 0)
		ArrayGetArray(g_Dests,g_FDest,d)
	if(!is_map_valid(g_FTo))
		return false
	if(g_FDest >= 0 && !d[D_ADV])
	{
		copy(g_FMap,charsmax(g_FMap),g_FTo)
		g_FBay = dest_bay(d,sh[S_KIND])
		return g_FBay > 0
	}
	copy(g_FMap,charsmax(g_FMap),SH_SPACE)
	g_FBay = 1

	return is_map_valid(SH_SPACE) ? true : false
}

do_fly_stop(id)
{
	new sh[SHIP],i = at_terminal(id,sh)
	if(i < 0 || !may(id,sh,RIGHT_LAUNCH) || g_FShip != sh[S_NUM] || g_FGo)
		return

	trip_off(g_FCruise ? "%s drops out of its cruise. It waits in open space." : "The departure is called off. %s stays.")
}

// The trip does not take place
trip_off(const why[])
{
	new i = ship_find(g_FShip),sh[SHIP],bool:cruised = g_FCruise != 0
	net_end()
	if(i < 0)
		return

	beam_off()
	ArraySetCell(g_Ships,i,0,S_COUNT)
	ArraySetCell(g_Ships,i,0,S_WHY)
	ArrayGetArray(g_Ships,i,sh)
	g_FShorter = 0
	if(cruised)
	{
		cruise_end(sh)
		way_clear(i,true)
	}
	if(!g_FUp && sh[S_ENT] && pev_valid(sh[S_ENT]))
		engines(sh[S_ENT],pev(sh[S_ENT],pev_iuser3),0,0)
	stars(0)
	ship_news(sh,why,sh[S_NAME])
}

// ---- the cruise (arp_h9_ships_cruise)
//
// A trip in open space is a flight first: for arp_h9_ships_cruise seconds the engines burn, the ship shakes a little and the stars
// rush past, and nothing changes the map. At its end a jolt goes through the ship as the thrusters cut out, and the trip does what
// it is for: it lands at a port (the map changes, or the ship goes to the other server), goes into an orbit, or waits over a place
// it cannot land at (an adventure of this game, or the server Join random found), where the transporter at the terminal takes
// everybody down. A ship at a port of this game takes off into open space first, and the course flies on from there (the trip
// file's "course" line) as soon as its pilot is aboard. 0: trips go at once, as they always did.

cruise_secs()
	return p_Cruise ? max(0,get_pcvar_num(p_Cruise)) : 0

// ---- the engines (arp_h9_ships_sound_reach, arp_h9_ships_shake)
//
// With both at their stock values the game DLL plays the engines of h9_ship_engines. Else this plugin does: the DLL only lets the clamps go
// and stops its own sound, and the loop and the shake come from here. While a ship lands or takes off the DLL plays the engines itself; the
// loop that this plugin starts with the flight is the one the DLL then makes louder or quieter, and stops, and it keeps this plugin's reach.

// The attenuation of a ship's own sounds: they fade out arp_h9_ships_sound_reach units away. -1.0: the game DLL's own. The games get an
// attenuation in 64ths: a reach of 64000 or more is none at all, heard all over the map.
Float:ship_attn()
{
	new reach = p_Reach ? get_pcvar_num(p_Reach) : 0
	if(reach <= 0)
		return -1.0
	return reach >= 64000 ? ATTN_NONE : 1000.0 / float(reach)
}

ship_shake_pct()
	return p_Shake ? clamp(get_pcvar_num(p_Shake),0,100) : 100

bool:own_engines()
	return g_ThrustSound && (ship_attn() >= 0.0 || ship_shake_pct() < 100)

// The engines of a ship that stands in a bay, at power 0 to 100 (0 stops them). clamps 1: the pad lets the ship go.
engines(ent,bay,power,clamps)
{
	new answer[128]
	if(!own_engines() || !ent || !pev_valid(ent))
	{
		ship_cmd(answer,charsmax(answer),"h9_ship_engines %d %d %d",bay,max(power,0),clamps)
		return
	}
	if(clamps || power <= 0)
		ship_cmd(answer,charsmax(answer),"h9_ship_engines %d 0 %d",bay,clamps)
	if(power <= 0 || pev(ent,pev_iuser2))
		return
	new Float:p = float(min(power,100)) / 100.0
	ship_roar(ent,0.4 + 0.6 * p,floatround(80.0 + 30.0 * p))
	ship_shake(ent,(1.0 + 7.0 * p) * float(ship_shake_pct()) / 100.0)
}

// The engines' loop from the ship, as loud and as high as that: it starts, or the one that plays changes
ship_roar(ent,Float:vol,pitch)
{
	new Float:attn = ship_attn()
	emit_sound(ent,CHAN_STATIC,THRUST_SOUND,floatclamp(vol,0.0,1.0),attn < 0.0 ? 0.3 : attn,SND_CHANGE_VOL | SND_CHANGE_PITCH,pitch)
}

// A landing or a take-off (up) has begun (h9_ship_land or h9_ship_launch with seconds): its engines are heard arp_h9_ships_sound_reach far, and its own
// sound plays once on a channel of its own beside the engines' loop (CHAN_STATIC), as far
flight_roar(ent,bool:up)
{
	if(!ent || !pev_valid(ent))
		return
	new Float:attn = ship_attn()
	if(g_ThrustSound && attn >= 0.0)
		ship_roar(ent,0.75,88)
	if(up && g_TakeoffSound)
		emit_sound(ent,CHAN_VOICE,TAKEOFF_SOUND,1.0,attn < 0.0 ? 0.3 : attn,0,PITCH_NORM)
	else if(!up && g_LandingSound)
		emit_sound(ent,CHAN_VOICE,LANDING_SOUND,1.0,attn < 0.0 ? 0.3 : attn,0,PITCH_NORM)
}

// The hull shakes under everybody near the ship: in full up to SHAKE_FULL units from it, less further out, not at all SHAKE_REACH away
ship_shake(ent,Float:amplitude)
{
	if(amplitude < 0.2)
		return
	new Float:lo[3],Float:hi[3],Float:at[3],Float:off[3],Float:part
	pev(ent,pev_absmin,lo)
	pev(ent,pev_absmax,hi)
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_alive(id) || is_user_bot(id))
			continue
		pev(id,pev_origin,at)
		for(new k;k < 3;k++)
			off[k] = at[k] - floatclamp(at[k],lo[k],hi[k])
		part = (floatsqroot(off[0] * off[0] + off[1] * off[1] + off[2] * off[2]) - SHAKE_FULL) / (SHAKE_REACH - SHAKE_FULL)
		part = 1.0 - floatclamp(part,0.0,1.0)
		if(amplitude * part >= 0.2)
			jolt(id,amplitude * part,0.6,120.0)
	}
}

// whether this trip flies through open space before it does what it is for
bool:cruising(const sh[SHIP])
	return g_Space && !g_FTow && !g_FOverDown && cruise_secs() > 0 && !(g_FNet && (net_up() || equal(sh[S_ORBIT],g_NetTo)))

trip_flags_clear()
{
	g_FCruise = 0
	g_FPaid = false
	g_FRandom = false
	g_FOverDown = false
	g_FCourseKind = 0
	g_FCourse[0] = 0
}

cruise_bay(const sh[SHIP])
	return sh[S_ENT] && pev_valid(sh[S_ENT]) ? pev(sh[S_ENT],pev_iuser3) : sh[S_BAY]

cruise_begin(const sh[SHIP],const title[],now)
{
	new secs = cruise_secs()
	if(g_FShorter > 0)
		secs = min(secs,g_FShorter)
	g_FShorter = 0
	g_FCruise = now + secs
	g_CruiseLen = secs
	way_course(sh[S_NUM],g_FCruise)
	if(g_OverShip == sh[S_NUM])
		g_OverShip = 0
	engines(sh[S_ENT],cruise_bay(sh),CRUISE_POWER,0)
	stars(100)
	room_tell(sh,"%s is under way to %s: %d seconds through open space.",sh[S_NAME],title,secs)
}

// every second of it: the engines go on burning (their sound, and the shake), and whoever is aboard sees how long it still takes
cruise_tick(const sh[SHIP],const Float:lo[3],const Float:hi[3],const title[],now)
{
	new text[96],left = g_FCruise - now
	engines(sh[S_ENT],cruise_bay(sh),CRUISE_POWER,0)
	stars(100)
	formatex(text,charsmax(text),"Under way to %s^n%d s",title,left)
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_alive(id) && inside(id,lo,hi))
			h9vgui_notice_bar(id,"ship.cruise",text,left * 1000 / max(1,g_CruiseLen),1.6,200,160,255,-1.0,0.3)
}

// The end of it, or a stop: the thrusters cut out with a thump through the hull, everybody on the map feels the jolt, and the stars slow down
cruise_end(const sh[SHIP])
{
	new Float:attn = ship_attn(),Float:amplitude = 14.0 * float(ship_shake_pct()) / 100.0
	if(sh[S_ENT] && pev_valid(sh[S_ENT]))
	{
		engines(sh[S_ENT],cruise_bay(sh),0,0)
		if(g_CutSound)
			emit_sound(sh[S_ENT],CHAN_ITEM,CUT_SOUND,1.0,attn < 0.0 ? 0.3 : attn,0,PITCH_NORM)
	}
	stars(0)
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_alive(id) && !is_user_bot(id) && amplitude >= 0.2)
			jolt(id,amplitude,1.3,170.0)
}

jolt(id,Float:amplitude,Float:seconds,Float:frequency)
{
	if(!g_MsgShake)
		return
	message_begin(MSG_ONE_UNRELIABLE,g_MsgShake,_,id)
	write_short(clamp(floatround(amplitude * 4096.0),0,65535))
	write_short(clamp(floatround(seconds * 4096.0),0,65535))
	write_short(clamp(floatround(frequency * 256.0),0,65535))
	message_end()
}

// What comes at the end of the cruise. True: the trip is over here; false: it lands (trip_go or net_go)
bool:cruise_arrive(i,const sh[SHIP])
{
	if(g_FRandom)
	{
		over_set(i,OVER_SRV,g_FRandAddr,g_FRandName)
		return true
	}
	if(g_FNet)
	{
		// "orbit, and beam down": into the orbit, and the transporter at the terminal takes them down from there
		if(g_NetWay != NET_DOWN)
			return false
		orbit_enter(i)
		return true
	}
	new d[DEST]
	if(g_FDest < 0 || g_FDest >= ArraySize(g_Dests))
		return false
	ArrayGetArray(g_Dests,g_FDest,d)
	if(!d[D_ADV])
		return false
	over_set(i,OVER_ADV,d[D_MAP],d[D_TITLE])
	return true
#pragma unused sh
}

// It waits over that place now; the fuel of the trip goes in the books unless the take-off paid it
over_set(i,kind,const to[],const name[])
{
	static why[160]
	new sh[SHIP],text[96],shown[40]
	ArrayGetArray(g_Ships,i,sh)
	if(!g_FPaid)
		sh[S_FUEL] = max(0,sh[S_FUEL] - trip_fuel())
	sh[S_IDLE] = 0
	sh[S_WOVER] = kind
	sh[S_WCOURSE] = 0
	copy(sh[S_WTO],charsmax(sh[S_WTO]),to)
	copy(sh[S_WNAME],charsmax(sh[S_WNAME]),name)
	ArraySetArray(g_Ships,i,sh)
	formatex(text,charsmax(text),"flew through open space to %s",name)
	st_begin()
	st_ship(i)
	st_log(sh[S_NUM],"",text)
	st_commit()

	g_OverShip = sh[S_NUM]
	g_OverKind = kind
	copy(g_OverTo,charsmax(g_OverTo),to)
	copy(g_OverName,charsmax(g_OverName),name)
	copy(shown,charsmax(shown),name)
	for(new c;shown[c];c++)
		if(shown[c] == '%')
			shown[c] = '?'
	formatex(why,charsmax(why),"%%s waits over %s. The transporter (the terminal, or the pad) takes everybody down.",shown)
	trip_off(why)
}

menu_over_down(id)
{
	new sh[SHIP],other
	if(at_beam(id,sh) < 0 || !g_Space || g_OverShip != sh[S_NUM])
		return

	menu_begin(id,"Transporter")
	menu_line("Down to: %s",g_OverName)
	menu_line("Everybody aboard comes along (%d).",trip_people(sh[S_ENT],other))
	menu_line(g_OverKind == OVER_ADV ? "The ship waits in open space: /ship brings you back." : "The ship waits in open space: Return to ship brings you back.")
	menu_gap()
	menu_row(id,A_OVER_DOWN_YES,0,"Beam down")
	menu_row(id,g_AtPad[id] ? A_PAD : A_FLY,0,"Back")
	menu_show(id,"arpship.overdown")
}

over_down_begin(id)
{
	new sh[SHIP],i = at_beam(id,sh)
	if(i < 0 || !g_Space || g_OverShip != sh[S_NUM] || !may(id,sh,RIGHT_LAUNCH))
		return
	if(leave_refused(id,sh))
		return

	net_end()
	g_FOverDown = true
	g_FPaid = true
	g_FTow = false
	g_FUp = false
	if(g_OverKind == OVER_ADV)
	{
		copy(g_FTo,charsmax(g_FTo),g_OverTo)
		g_FDest = dest_of(g_OverTo,1)
		if(g_FDest < 0 || !trip_place(sh))
		{
			net_end()
			say(id,"That adventure cannot be reached from this game.")
			return
		}
	}
	else
	{
		g_FTo[0] = 0
		g_FDest = -1
	}
	g_FShip = sh[S_NUM]
	g_FPilot = get_user_userid(id)
	g_FAt = get_systime() + BEAM_SECONDS
	g_FGo = 0
	ArraySetCell(g_Ships,i,WHY_FLY,S_WHY)
	ArraySetCell(g_Ships,i,g_FAt,S_COUNT)
	room_tell(sh,"Everybody aboard %s beams down to %s in %d seconds. The ship waits in open space.",sh[S_NAME],g_OverName,BEAM_SECONDS)
}

// The transporter's countdown is over. An adventure of this game: the books, then this game goes there. A server: everybody aboard
// connects to it, and the player whose game this is last, so that the others are not cut off
over_down_go(i,const sh[SHIP],pilot,now)
{
	if(g_OverKind == OVER_ADV)
	{
		g_OverShip = 0
		trip_go(i,pilot,now)
		return
	}

	new Float:lo[3],Float:hi[3],bool:host
	if(sh[S_ENT] && pev_valid(sh[S_ENT]))
	{
		pev(sh[S_ENT],pev_absmin,lo)
		pev(sh[S_ENT],pev_absmax,hi)
	}
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_alive(id) || !inside(id,lo,hi))
			continue
		beam_show(id)
		h9vgui_center(id,"ship.say",200,160,255,3.0,"Beaming down to %s",g_OverName)
		if(board_host(id))
			host = true
		else
			game_to(id,g_OverTo,g_OverName)
	}
	log_amx("[ARP] ships: everybody aboard %s beams down to %s (%s)",sh[S_NAME],g_OverName,g_OverTo)
	g_OverHostAt = host ? now + 3 : 0
	trip_off("%s waits in open space while its crew is down there.")
}

over_host_go()
{
	g_OverHostAt = 0
	if(is_user_connected(1) && board_host(1) && g_OverTo[0])
		game_to(1,g_OverTo,g_OverName)
}

// ARP_H9Gate: whether both own or crew the same ship of those known here, wherever it and they are
public H9Ships_Crewmates(id,p)
{
	if(id < 1 || id > MAX_PLAYERS || p < 1 || p > MAX_PLAYERS || id == p || !g_StKnown[id] || !g_StKnown[p])
		return 0
	new sh[SHIP]
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		ArrayGetArray(g_Ships,i,sh)
		if(crew_rights(id,sh) && crew_rights(p,sh))
			return 1
	}
	return 0
}

// ARP_H9Tags' "Invite my crew": whether id stands in a docked ship that p is crew of (has a right on), wherever p is on the map
public H9Ships_CrewHere(id,p)
{
	if(id < 1 || id > MAX_PLAYERS || p < 1 || p > MAX_PLAYERS || !is_user_alive(id) || !g_StKnown[p])
		return 0
	new sh[SHIP],Float:lo[3],Float:hi[3]
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		ArrayGetArray(g_Ships,i,sh)
		if(!sh[S_ENT] || !pev_valid(sh[S_ENT]) || sh[S_STATE] != STATE_DOCKED)
			continue
		pev(sh[S_ENT],pev_absmin,lo)
		pev(sh[S_ENT],pev_absmax,hi)
		if(!inside(id,lo,hi))
			continue
		return rights_of(p,sh) ? 1 : 0
	}
	return 0
}

// The place in g_Dests of a map, -1: none
// adv: 1 the map as an adventure (the ship waits over it), 0 as a port (it lands), -1 either. An adventure with bays is both (TripScan);
// the kind asked for comes first, and failing it the map's other entry
dest_of(const map[],adv = -1)
{
	new d[DEST],other = -1
	for(new n,num = ArraySize(g_Dests);n < num;n++)
	{
		ArrayGetArray(g_Dests,n,d)
		if(!equali(d[D_MAP],map))
			continue
		if(adv < 0 || (d[D_ADV] != 0) == (adv != 0))
			return n
		if(other < 0)
			other = n
	}
	return other
}

key_player(const key[])
{
	if(!key[0] || equal(key,"-"))
		return 0
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_StKnown[p] && is_user_connected(p) && equal(g_StKey[p],key))
			return p
	return 0
}

// havoc9.org's course of the ship he came aboard (ARP_H9Central, the claim's aboard.course): this game flies it on. The first one counts
public H9Ships_Course(id,num,kind,const to[],const name[])
{
	if(!g_Space || g_CKind || kind < COURSE_RANDOM || kind > COURSE_NET_DOWN || !to[0])
		return
	g_CShip = num
	g_CKind = kind
	g_CTo[0] = 0
	copy(g_CAddr,charsmax(g_CAddr),to)
	copy(g_CName,charsmax(g_CName),name[0] ? name : to)
	clean_text(g_CName)
	g_CPilot[0] = 0
	g_CEnd = get_systime() + COURSE_WAIT
	if(id >= 1 && id <= MAX_PLAYERS && g_StKnown[id])
		copy(g_CPilot,charsmax(g_CPilot),g_StKey[id])
}

// Whoever aboard may fly it, when the pilot of the course is not known here
course_pilot(const sh[SHIP],const Float:lo[3],const Float:hi[3])
{
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_StKnown[p] && g_Alive[p] > 1 && inside(p,lo,hi) && (rights_of(p,sh) & RIGHT_LAUNCH))
			return p
	return 0
}

// After a take-off with a course: once the pilot is aboard, the ship flies on (its fuel was paid at the take-off)
course_tick(now)
{
	if(!g_Space || now > g_CEnd)
	{
		g_CKind = 0
		g_CLeft = 0
		g_CPaid = true
		return
	}
	if(g_FShip || !g_Placed)
		return
	new i = ship_find(g_CShip),sh[SHIP]
	if(i < 0)
		return
	ArrayGetArray(g_Ships,i,sh)
	if(!sh[S_ENT] || !pev_valid(sh[S_ENT]) || !sh[S_OPEN] || sh[S_STATE] != STATE_DOCKED || sh[S_COUNT])
		return
	new pilot = key_player(g_CPilot),Float:lo[3],Float:hi[3]
	pev(sh[S_ENT],pev_absmin,lo)
	pev(sh[S_ENT],pev_absmax,hi)
	if(!pilot || g_Alive[pilot] < 2 || !inside(pilot,lo,hi))
		pilot = course_pilot(sh,lo,hi)
	if(!pilot)
		return
	course_start(i,sh,pilot,now)
}

course_start(i,const sh[SHIP],pilot,now)
{
	new left = g_CLeft,bool:paid = g_CPaid
	g_CLeft = 0
	g_CPaid = true
	net_end()
	g_FPaid = paid
	g_FShorter = left
	g_FTow = false
	g_FUp = false
	if(g_CKind == COURSE_RANDOM)
	{
		g_FRandom = true
		copy(g_FRandAddr,charsmax(g_FRandAddr),g_CAddr)
		copy(g_FRandName,charsmax(g_FRandName),g_CName)
		g_FTo[0] = 0
		g_FDest = -1
	}
	else if(g_CKind >= COURSE_NET_LAND)
	{
		// another server: the cruise, then net_go lands there, goes into its orbit, or the orbit and the transporter (cruise_arrive)
		if(!net_on())
		{
			g_CKind = 0
			say(pilot,"This game cannot fly to another server. %s waits in open space.",sh[S_NAME])
			return
		}
		g_FNet = true
		g_NetWay = g_CKind == COURSE_NET_ORBIT ? NET_HOLD : g_CKind == COURSE_NET_DOWN ? NET_DOWN : NET_LAND
		copy(g_NetTo,charsmax(g_NetTo),g_CAddr)
		copy(g_NetName,charsmax(g_NetName),g_CName)
		g_FTo[0] = 0
		g_FDest = -1
	}
	else
	{
		copy(g_FTo,charsmax(g_FTo),g_CTo)
		g_FDest = dest_of(g_CTo,g_CKind == COURSE_ADV ? 1 : 0)
		if(g_FDest < 0)
		{
			g_CKind = 0
			net_end()
			say(pilot,"The course led to a place this game does not know. %s waits in open space.",sh[S_NAME])
			return
		}
	}
	g_CKind = 0
	g_FShip = sh[S_NUM]
	g_FPilot = get_user_userid(pilot)
	g_FAt = now
	g_FGo = 0
	ArraySetCell(g_Ships,i,WHY_FLY,S_WHY)
	ArraySetCell(g_Ships,i,g_FAt,S_COUNT)
	g_StarNow = 100
	stars_show()
}

// ---- every second

trip_tick(now)
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		g_Alive[id] = is_user_alive(id) ? g_Alive[id] + 1 : 0

	if(g_FShip)
		trip_leave(now)
	board_tick()
	if(g_AShip)
		trip_arrive(now)
	if(g_Space)
		space_tick(now)
	if(g_Slow)
		slow_tick()
	if(g_CKind)
		course_tick(now)
	if(g_OverHostAt && now >= g_OverHostAt)
		over_host_go()
}

// Somebody who flew with it is aboard: the ship slows down round him. Those who come after him, or who board it where it stands, do not start it again
slow_begin(const sh[SHIP],now)
{
	if(g_SlowShip == sh[S_NUM] && now - g_SlowAt < SLOW_AGAIN)
		return

	if(g_Slow)
	{
		g_Slow = 1
		slow_tick()
	}
	g_SlowShip = sh[S_NUM]
	g_SlowAt = now
	g_Slow = SLOW_SECONDS
	g_StarNow = 100
	slow_tick()
}

slow_tick()
{
	new sh[SHIP],i = ship_find(g_SlowShip)
	g_Slow--
	if(i >= 0)
		ArrayGetArray(g_Ships,i,sh)
	if(i < 0 || !sh[S_ENT] || !pev_valid(sh[S_ENT]))
		g_Slow = 0
	else
		engines(sh[S_ENT],pev(sh[S_ENT],pev_iuser3),g_Slow * 85 / SLOW_SECONDS,!g_Slow && !g_Space ? 1 : 0)
	stars(g_Slow * 85 / SLOW_SECONDS)
}

// ---- the stars that pass by: func_conveyor entities named stars_*. Their texture always runs; they are seen only while the ship flies

stars_init()
{
	new e = -1,name[32]
	while(g_StarNum < SH_STARS && (e = find_ent_by_class(e,"func_conveyor")))
	{
		pev(e,pev_targetname,name,charsmax(name))
		if(!equal(name,"stars_",6))
			continue
		pev(e,pev_renderamt,g_StarFull[g_StarNum])
		g_StarEnt[g_StarNum++] = e
	}
	stars_show()
}

// percent: how fast the ship is
stars(percent)
{
	if(!g_StarNum)
		return

	g_StarTo = percent
	if(!task_exists(SH_TASK + 3))
		set_task(0.1,"StarsTask",SH_TASK + 3,_,_,"b")
}

public StarsTask()
{
	if(g_StarNow == g_StarTo)
	{
		remove_task(SH_TASK + 3)
		return
	}
	g_StarNow = g_StarNow < g_StarTo ? min(g_StarTo,g_StarNow + 2) : max(g_StarTo,g_StarNow - 2)
	stars_show()
}

stars_show()
{
	for(new i;i < g_StarNum;i++)
		if(pev_valid(g_StarEnt[i]))
			set_pev(g_StarEnt[i],pev_renderamt,g_StarFull[i] * g_StarNow / 100.0)
}

trip_leave(now)
{
	if(g_XGo && !g_FGo)
	{
		trip_off("Everybody leaves this map. %s stays.")
		return
	}
	if(g_FNet && g_FGo)
	{
		net_tick(now)
		return
	}

	new i = ship_find(g_FShip),sh[SHIP],title[64],pilot = find_player("k",g_FPilot)
	if(i < 0)
	{
		net_end()
		return
	}
	ArrayGetArray(g_Ships,i,sh)

	// the books are being written, or the map changes
	if(g_FGo)
	{
		new bool:wrote = g_StCentral ? !sh[S_DIRTY] && !sh[S_SENT] : !g_StOut && !sh[S_RESAVE]
		// the players' last saves are in the central books, or have had all but two seconds of the wait (a slow site does not keep the ship)
		new wait = trip_wait()
		new bool:players = players_written() || now - g_FGo >= wait - 2
		if(g_FLeft ? now - g_FLeft >= TRIP_WAIT : now - g_FGo >= wait || (!g_StCentral && sh[S_RESAVE]))
			trip_back(i,pilot,!wrote)
		else if(wrote && players && !g_FLeft)
		{
			g_FLeft = now
			trip_write(sh)
			server_cmd("changelevel %s",g_FTo)
		}
		else if(!g_FLeft && now - g_FGo >= 3 && pilot && is_user_connected(pilot))
			h9vgui_center(pilot,"ship.say",200,160,255,1.5,"Waiting for HAVOC 9's central register to confirm the flight^n%d s",max(0,wait - (now - g_FGo)))
		return
	}

	new bool:beam = (g_FNet && g_NetWay == NET_DOWN && in_space(sh) && equal(sh[S_ORBIT],g_NetTo)) || g_FOverDown
	if(g_FOverDown)
		copy(title,charsmax(title),g_OverName)
	else if(g_FRandom || g_FCourseKind == COURSE_RANDOM)
		copy(title,charsmax(title),g_FRandName)
	else if(g_FCourseKind)
		where_title(g_FCourse,title,charsmax(title))
	else if(g_FNet)
		net_title(title,charsmax(title))
	else
		where_title(g_FTo,title,charsmax(title))
	new left = g_FAt - now
	if(g_FUp)
	{
		if(!pilot)
			trip_off("The way up to %s is called off.")
		else if(left > 0)
			h9vgui_center(0,"ship.count",200,160,255,1.2,"Going aboard %s in %d",sh[S_NAME],left)
		else
		{
			g_FGo = now
			players_save()
			trip_write(sh)
		}
		return
	}

	new Float:lo[3],Float:hi[3],bool:here = sh[S_ENT] && pev_valid(sh[S_ENT]) && sh[S_STATE] == STATE_DOCKED
	if(here)
	{
		pev(sh[S_ENT],pev_absmin,lo)
		pev(sh[S_ENT],pev_absmax,hi)
	}
	if(!here || !pilot || !is_user_alive(pilot) || !inside(pilot,lo,hi))
	{
		trip_off(here ? "The pilot has left the ship. %s stays." : "%s cannot leave now.")
		return
	}
	// a mech travels with nobody: the ship stays while one is aboard, piloted or standing, and its pilot is told to have them packed
	new mechWho,mech = mech_aboard(lo,hi,mechWho)
	if(mech)
	{
		trip_off("A mech is aboard. %s stays.")
		say(pilot,"A mech is aboard: tell your crew to climb out of their mechs and stash them, then take off again.")
		if(mechWho && mechWho != pilot)
			say(mechWho,"The ship does not take off with a mech aboard. Climb out and pack your mech.")
		return
	}

	if(left > 0 && left <= 6 && !beam)
	{
		if(g_SlowShip == sh[S_NUM])
			g_Slow = 0
		engines(sh[S_ENT],sh[S_BAY],clamp(100 - left * 14,15,100),left == 5 && !g_Space ? 1 : 0)
		stars(clamp(100 - left * 14,15,100))
	}
	if(left > 0)
	{
		// the bar runs down from the countdown's first second
		static seenAt,length
		if(seenAt != g_FAt)
		{
			seenAt = g_FAt
			length = max(1,left)
		}
		new text[128]
		formatex(text,charsmax(text),beam ? "Beaming down to %s^n%d s: stay aboard to come along" : "Leaving for %s^n%d s: stay aboard to come along",beam && g_FNet ? g_NetName : title,left)
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(is_user_alive(id) && inside(id,lo,hi))
			{
				// the browser game cannot follow: said while there is time to step off (net_leave puts out who is still aboard)
				if(g_FNet && h9_is_web(id))
				{
					static stay[160]
					formatex(stay,charsmax(stay),"The ship leaves in %d s without you: step off now^n%s",left,H9_WEB_ONLY)
					h9vgui_notice_bar(id,"ship.leave",stay,left * 1000 / length,1.6,255,200,120,-1.0,0.3)
					continue
				}
				h9vgui_notice_bar(id,"ship.leave",text,left * 1000 / length,1.6,200,160,255,-1.0,0.3)
				if(beam)
					beam_fx(id,left)
			}
		return
	}

	// in open space a trip is a cruise first (arp_h9_ships_cruise), and what it is for comes at its end
	if(cruising(sh))
	{
		if(!g_FCruise)
		{
			cruise_begin(sh,title,now)
			return
		}
		if(now < g_FCruise)
		{
			cruise_tick(sh,lo,hi,title,now)
			return
		}
		cruise_end(sh)
		g_FCruise = 0
		if(cruise_arrive(i,sh))
			return
	}
	if(g_FOverDown)
	{
		over_down_go(i,sh,pilot,now)
		return
	}

	if(g_FNet)
		net_go(i,now)
	else
		trip_go(i,pilot,now)
}

// The countdown is over: the books say where the ship is going
trip_go(i,pilot,now)
{
	new sh[SHIP],bank,wallet,fee,fuel = g_FTow || g_FPaid ? 0 : equal(g_FTo,SH_SPACE) && !g_FCourseKind && !g_FRandom ? space_fuel() : trip_fuel(),text[96]
	ArrayGetArray(g_Ships,i,sh)
	if(sh[S_FUEL] < fuel || !trip_place(sh))
	{
		trip_off(sh[S_FUEL] < fuel ? "%s has not enough fuel. It stays." : "The bay was taken meanwhile. %s stays.")
		return
	}
	fee = g_FTow ? tow_fee(pilot) : 0
	if(!can_pay(pilot,fee,bank,wallet))
	{
		trip_off("The tow is not paid. %s stays.")
		return
	}

	copy(g_FOldMap,charsmax(g_FOldMap),sh[S_MAP])
	g_FOldBay = sh[S_BAY]
	g_FFuel = fuel
	g_FFee = fee
	if(!in_space(sh) || !equali(g_FMap,SH_SPACE))
		sh[S_ORBIT][0] = 0
	copy(sh[S_MAP],charsmax(sh[S_MAP]),g_FMap)
	sh[S_BAY] = g_FBay
	sh[S_FUEL] -= fuel
	sh[S_IDLE] = 0
	sh[S_EMPTY] = 0
	if(!g_FOverDown)
	{
		sh[S_WOVER] = 0
		sh[S_WCOURSE] = 0
	}
	ArraySetArray(g_Ships,i,sh)

	formatex(text,charsmax(text),"%s from %s to %s",g_FTow ? "towed" : "flew",g_FOldMap,g_FTo)
	st_begin()
	st_ship(i)
	if(fee)
		st_money(pilot,bank,wallet)
	st_log(sh[S_NUM],g_StKey[pilot],text)
	st_commit()
	if(fee)
	{
		set_money(pilot,bank,wallet)
		central_soon(pilot)
	}
	g_FGo = now
	g_FLeft = 0
	players_save()

	if(own_game() && g_FDest >= 0 && !g_FOverDown)
	{
		new d[DEST]
		ArrayGetArray(g_Dests,g_FDest,d)
		if(!d[D_ADV])
			for(new id = 1;id <= MAX_PLAYERS;id++)
				if(is_user_connected(id) && !is_user_bot(id))
				{
					say(id,"%s lands at %s in your own game: no server is open for it, so this game loads it.",sh[S_NAME],d[D_TITLE])
					h9vgui_center(id,"ship.say",200,160,255,4.0,"Landing at %s^nin your own game",d[D_TITLE])
				}
	}
}

// The books could not be written (unwritten), or the map did not change: everything is as it was before
trip_back(i,pilot,bool:unwritten)
{
	new bool:left = g_FLeft != 0,bool:down = unwritten && central_down(),to[32]
	copy(to,charsmax(to),g_FTo)
	if(!g_FUp)
	{
		new sh[SHIP]
		ArrayGetArray(g_Ships,i,sh)
		copy(sh[S_MAP],charsmax(sh[S_MAP]),g_FOldMap)
		sh[S_BAY] = g_FOldBay
		sh[S_FUEL] += g_FFuel
		ArraySetArray(g_Ships,i,sh)

		new bool:pay = g_FFee && pilot && g_StKnown[pilot],bank,wallet
		st_begin()
		st_ship(i)
		if(pay)
		{
			bank = ARP_GetUserBank(pilot) + g_FFee
			wallet = ARP_GetUserWallet(pilot)
			st_money(pilot,bank,wallet)
		}
		st_log(sh[S_NUM],"","the trip did not take place")
		st_commit()
		if(pay)
			set_money(pilot,bank,wallet)
	}
	if(file_exists(g_TripFile))
		delete_file(g_TripFile)
	log_amx("[ARP] ships: ship %d did not leave for %s: %s",g_FShip,to,left ? "the map did not change" : down ? "the link to HAVOC 9's central database is down" : unwritten ? "the central database did not confirm its trip in time" : "its trip could not be written")
	if(left)
		trip_off("The map did not change. %s stays.")
	else if(down)
		trip_off("HAVOC 9's central database is not connected (it is being reconnected), so the flight was not confirmed. %s stays and nothing was charged: try again in a moment.")
	else if(unwritten)
		trip_off("HAVOC 9's central database did not confirm the flight in time. %s stays and nothing was charged: try again in a moment.")
	else
		trip_off("The trip could not begin. %s stays.")
}

// Seconds the books have to be written before a trip of this game is called off: longer on the central books, which go over the internet
trip_wait()
	return g_StCentral ? TRIP_WAIT_CENTRAL : TRIP_WAIT

// The central books are this map's, and their link is down now (ARP_H9Central's H9Central_Online; being reconnected)
bool:central_down()
{
	if(!g_StCentral || !central_begin("H9Central_Online"))
		return false
	return callfunc_end() == 0
}

// Why a ship cannot leave now, said to him: false when nothing stops it
bool:leave_refused(id,const sh[SHIP])
{
	new why[128]
	if(g_FShip && g_FShip == sh[S_NUM])
		copy(why,charsmax(why),"its departure is already under way")
	else if(g_FShip)
		copy(why,charsmax(why),"another ship is leaving from here: wait until it has gone")
	else if(sh[S_STATE] == STATE_RECALLED)
		copy(why,charsmax(why),"it is recalled and is about to be stashed (any spaceport can bring it out afterwards)")
	else if(sh[S_STATE] != STATE_DOCKED)
		copy(why,charsmax(why),"it is not docked here")
	else if(sh[S_COUNT])
		copy(why,charsmax(why),"a countdown is already running for it")
	else if(!sh[S_OPEN])
		copy(why,charsmax(why),"it has not come to rest in its bay yet")
	else if(central_down())
		copy(why,charsmax(why),"HAVOC 9's central database is not connected right now (it is being reconnected): try again in a moment")
	else
		return false
	say(id,"%s cannot leave now: %s.",sh[S_NAME],why)
	return true
}

// ---- over the map change

// From the ship's origin to his feet, then where he looks
rider_place(id,const Float:base[3],Float:out[5])
{
	new Float:at[3],Float:low[3],Float:angles[3]
	pev(id,pev_origin,at)
	pev(id,pev_mins,low)
	pev(id,pev_v_angle,angles)
	out[0] = at[0] - base[0]
	out[1] = at[1] - base[1]
	out[2] = at[2] + low[2] - base[2]
	out[3] = angles[0]
	out[4] = angles[1]
}

trip_write(const sh[SHIP])
{
	new f = fopen(g_TripFile,"wt"),Float:lo[3],Float:hi[3],Float:base[3],Float:at[5]
	if(!f)
	{
		log_amx("[ARP] ships: %s cannot be written: whoever is aboard arrives beside the ship",g_TripFile)
		return
	}

	fprintf(f,"ship %d %s %d^n",sh[S_NUM],g_FTo,get_systime() + TRIP_ARRIVE)
	if(g_FCourseKind)
	{
		new p = find_player("k",g_FPilot)
		fprintf(f,"course %d %s %s ^"%s^" ^"%s^"^n",g_FCourseKind,g_FCourse[0] ? g_FCourse : "-",p && g_StKey[p][0] ? g_StKey[p] : "-",
			g_FRandAddr[0] ? g_FRandAddr : "-",g_FRandName[0] ? g_FRandName : "-")
	}
	new bool:here = !g_FUp && sh[S_ENT] && pev_valid(sh[S_ENT])
	if(here)
	{
		pev(sh[S_ENT],pev_absmin,lo)
		pev(sh[S_ENT],pev_absmax,hi)
		pev(sh[S_ENT],pev_origin,base)
	}
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!g_StKnown[id] || !g_StKey[id][0] || !is_user_connected(id) || (here && !(is_user_alive(id) && inside(id,lo,hi))))
			continue
		rider_place(id,base,at)
		if(here)
			fprintf(f,"rider %s 1 %.1f %.1f %.1f %.1f %.1f^n",g_StKey[id],at[0],at[1],at[2],at[3],at[4])
		else
			fprintf(f,"rider %s 0 0 0 0 0 0^n",g_StKey[id])
	}
	fclose(f)
}

// The trip that led to this map, if one did
trip_read()
{
	new f = fopen(g_TripFile,"rt"),line[160],word[8][40]
	if(!f)
		return

	while(fgets(f,line,charsmax(line)))
	{
		trim(line)
		for(new i;i < sizeof(word);i++)
			word[i][0] = 0
		parse(line,word[0],39,word[1],39,word[2],39,word[3],39,word[4],39,word[5],39,word[6],39,word[7],39)
		if(equal(word[0],"ship"))
		{
			if(!equali(word[2],g_Map) || str_to_num(word[3]) < get_systime())
				break
			g_AShip = str_to_num(word[1])
			g_AEnd = str_to_num(word[3])
		}
		else if(equal(word[0],"course") && g_AShip)
		{
			g_CShip = g_AShip
			g_CKind = str_to_num(word[1])
			copy(g_CTo,charsmax(g_CTo),word[2])
			copy(g_CPilot,charsmax(g_CPilot),word[3])
			copy(g_CAddr,charsmax(g_CAddr),word[4])
			copy(g_CName,charsmax(g_CName),word[5])
			if(equal(g_CTo,"-"))
				g_CTo[0] = 0
			if(equal(g_CAddr,"-"))
				g_CAddr[0] = 0
			if(equal(g_CName,"-"))
				g_CName[0] = 0
			g_CEnd = get_systime() + COURSE_WAIT
		}
		else if(equal(word[0],"rider") && g_AShip)
		{
			new r[RIDER]
			copy(r[R_KEY],charsmax(r[R_KEY]),word[1])
			r[R_PLACE] = str_to_num(word[2])
			for(new i;i < 5;i++)
				r[R_AT + i] = _:str_to_float(word[3 + i])
			ArrayPushArray(g_Riders,r)
		}
	}
	fclose(f)
	delete_file(g_TripFile)
}

rider_find(id)
{
	new r[RIDER]
	if(g_StKnown[id] && g_StKey[id][0])
		for(new i = ArraySize(g_Riders) - 1;i >= 0;i--)
		{
			ArrayGetArray(g_Riders,i,r)
			if(equal(r[R_KEY],BOARD_HOST) ? board_rider(id) : bool:equal(r[R_KEY],g_StKey[id]))
				return i
		}

	return -1
}

// Five times a second, but only while somebody who flew here is not aboard yet: he does not wait for the next full second at every step
public ArriveFast()
{
	if(!g_Up || !g_Placed)
		return
	new now = get_systime()
	if(g_AShip && ArraySize(g_Riders))
		trip_arrive(now)
	if(g_StCentral)
		for(new id = 1;id <= MaxClients;id++)
			if(g_SShip[id])
				net_arrive(id,now)
}

trip_arrive(now)
{
	if(!g_Placed)
		return

	new i = ship_find(g_AShip),sh[SHIP],r[RIDER],title[32]
	if(i >= 0)
		ArrayGetArray(g_Ships,i,sh)
	if(i < 0 || now > g_AEnd || (!ArraySize(g_Riders) && g_ASaid))
	{
		trip_over()
		return
	}

	// an adventure: the ship is up there. A ship its bay could not take is stashed, and the people who came with it are where everybody arrives.
	if(!equali(sh[S_MAP],g_Map))
	{
		g_ASaid = true
		for(new id = 1;id <= MAX_PLAYERS;id++)
		{
			new at = g_Alive[id] > 2 ? rider_find(id) : -1
			if(at < 0)
				continue
			ArrayDeleteItem(g_Riders,at)
			say(id,in_space(sh) ? "%s waits in open space. Say /ship to go back aboard." : "There was no room for %s. It is stashed: any spaceport can bring it out.",sh[S_NAME])
		}
		return
	}

	if(!sh[S_ENT] || !pev_valid(sh[S_ENT]) || !sh[S_OPEN])
		return
	if(!g_ASaid)
	{
		g_ASaid = true
		map_title(g_Map,title,charsmax(title))
		if(!g_Space)
			ship_news(sh,"%s (owner: %s) has docked at Bay %d.",sh[S_NAME],sh[S_OWNERNAME],sh[S_BAY])
	}
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		new at = is_user_connected(id) ? rider_find(id) : -1
		if(at < 0)
			continue
		if(!is_user_alive(id))
		{
			wake(id,now)
			continue
		}
		ArrayGetArray(g_Riders,at,r)
		if(!put_aboard(id,sh,r,r[R_PLACE] != 0))
			continue
		windows_shut(id)
		ArrayDeleteItem(g_Riders,at)
		if(r[R_PLACE] == 1 && !(g_CKind && g_CShip == sh[S_NUM]))
			slow_begin(sh,now)
		if(g_Space)
			say(id,"%s is in open space. The terminal in the cockpit flies it.",sh[S_NAME])
		else
			say(id,"%s is in Bay %d.",sh[S_NAME],sh[S_BAY])
	}
}

// TS keeps whoever joins a spectator until he presses Fire, behind the welcome window and the weapon menu. Somebody who comes by ship is brought into play without it.
wake(id,now)
{
	if(now < g_WakeAt[id] && g_WakeAt[id] <= now + 2)
		return

	g_WakeAt[id] = now + 2
	windows_shut(id)
	engclient_cmd(id,"respawn")
}

// His game shuts the welcome window and the weapon menu (cl_dll\h9_travel.cpp)
windows_shut(id)
	game_to(id,"aboard","")

trip_over()
{
	ArrayClear(g_Riders)
	if(!g_Space)
		g_AShip = 0
	g_ASaid = true
}

bool:fits(id,const Float:at[3])
{
	new tr = create_tr2()
	engfunc(EngFunc_TraceHull,at,at,DONT_IGNORE_MONSTERS,HULL_HUMAN,id,tr)
	new bool:ok = !get_tr2(tr,TR_StartSolid) && !get_tr2(tr,TR_AllSolid)
	free_tr2(tr)

	return ok
}

// On his own spot of the ship, or near its boarding point. False: nothing is free
bool:put_aboard(id,const sh[SHIP],const r[RIDER],bool:place)
{
	static const Float:side[][2] = {{0.0,0.0},{40.0,0.0},{-40.0,0.0},{0.0,40.0},{0.0,-40.0},{40.0,40.0},{-40.0,40.0},{40.0,-40.0},{-40.0,-40.0}}
	new Float:at[3],Float:door[3],Float:angles[3],bool:ok
	if(place)
	{
		pev(sh[S_ENT],pev_origin,at)
		for(new i;i < 3;i++)
			at[i] += Float:r[R_AT + i]
		at[2] += TRIP_FEET
		angles[0] = Float:r[R_AT + 3]
		angles[1] = Float:r[R_AT + 4]
		ok = fits(id,at)

		// something is in the way there: a little higher or beside it, with nothing solid between
		new Float:was[3],Float:far,tr
		was = at
		for(new k = 1;k < 3 * sizeof(side) && !ok;k++)
		{
			at[0] = was[0] + side[k % sizeof(side)][0]
			at[1] = was[1] + side[k % sizeof(side)][1]
			at[2] = was[2] + 9.0 * (k / sizeof(side))
			tr = create_tr2()
			engfunc(EngFunc_TraceLine,was,at,IGNORE_MONSTERS,id,tr)
			get_tr2(tr,TR_flFraction,far)
			free_tr2(tr)
			ok = far >= 1.0 && fits(id,at)
		}
		if(!ok)
			log_amx("[ARP] ships: no room at the place of player %d aboard ship %d (%.0f %.0f %.0f): he comes in at the airlock",id,sh[S_NUM],was[0],was[1],was[2])
	}
	if(!ok && marker(sh[S_NUM],"ship_boarding",0,door))
		for(new i;i < sizeof(side) && !ok;i++)
		{
			at = door
			at[0] += side[i][0]
			at[1] += side[i][1]
			ok = fits(id,at)
		}
	if(!ok)
		return false

	set_pev(id,pev_velocity,Float:{0.0,0.0,0.0})
	set_pev(id,pev_basevelocity,Float:{0.0,0.0,0.0})
	engfunc(EngFunc_SetOrigin,id,at)
	set_pev(id,pev_angles,angles)
	set_pev(id,pev_v_angle,angles)
	set_pev(id,pev_fixangle,1)

	return true
}

// ---- open space

// One ship is placed there: the one that flew up, or that of the first player who has one there. Whoever is not aboard is put aboard: outside there is nothing.
space_tick(now)
{
	static next
	if(!g_Placed)
		return

	new i = g_AShip ? ship_find(g_AShip) : -1,sh[SHIP],none[RIDER]
	if(i >= 0)
		ArrayGetArray(g_Ships,i,sh)
	if(i < 0 || !in_space(sh))
	{
		// it is on its way into this game (net_arrive)
		if(g_StCentral && board_host(1) && g_SShip[1])
			return
		g_AShip = 0
		if(now < next || g_FEnt || g_SpaceLeft)
			return
		next = now + 5
		for(new id = 1;id <= MAX_PLAYERS && !g_AShip;id++)
			if(g_Alive[id] > 1 && g_StKnown[id])
				space_find(id)
		space_none(now)
		return
	}
	g_NoShip = 0
	if(!sh[S_ENT] || !pev_valid(sh[S_ENT]) || !sh[S_OPEN] || g_FGo)
		return

	new Float:lo[3],Float:hi[3]
	pev(sh[S_ENT],pev_absmin,lo)
	pev(sh[S_ENT],pev_absmax,hi)
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_Alive[id] > 1 && !inside(id,lo,hi))
			put_aboard(id,sh,none,false)
}

// Open space in a player's own game, with the characters of havoc9.org: it is for the people of a ship. Without one he is back in the main menu, and reads why
space_none(now)
{
	new num
	if(!g_StCentral || !board_own_game() || !board_host(1) || is_user_bot(1) || g_Alive[1] < 2 || g_AShip || g_SShip[1] || g_FShip || space_ships(1,num)
		|| (cvar_exists("h9_ship_devtrip") && get_cvar_num("h9_ship_devtrip")))
	{
		g_NoShip = 0
		return
	}
	if(!g_NoShip)
	{
		g_NoShip = now
		central_ask("H9Central_Fresh")
	}
	if(now - g_NoShip < NOSHIP_WAIT)
		return

	g_NoShip = now
	log_amx("[ARP] ships: open space is left, the player of this game has no ship there")
	server_cmd("disconnect;wait;wait;menu_showmessagebox ^"You have no ship in open space. Ships are sold at a starport, and a ship's owner can take you into the crew.^"")
}

// The ships in open space that he may bring everybody to
space_ships(id,&first)
{
	new n,sh[SHIP]
	first = 0
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		ArrayGetArray(g_Ships,i,sh)
		if((sh[S_STATE] != STATE_DOCKED || !in_space(sh) || !(rights_of(id,sh) & RIGHT_LAUNCH)) && !space_waits(id,sh) && !orbit_waits(id,sh))
			continue
		first = sh[S_NUM]
		n++
	}

	return n
}

space_find(id)
{
	new num,n = space_ships(id,num)
	if(n == 1)
		space_pick(id,num)
	else if(n > 1 && g_LType[id] != L_SPACE)
		list_open(id,L_SPACE)
}

// In his own game, and open space is its map: a ship of the central books that is in space with nobody, and that he may board
bool:space_waits(id,const sh[SHIP])
	return g_StCentral && g_Space && sh[S_STATE] == STATE_FAR && sh[S_FSTATE] == STATE_DOCKED && !sh[S_FHELD] && equali(sh[S_MAP],SH_SPACE) && board_host(id) && (rights_of(id,sh) & RIGHT_BOARD)

space_pick(id,num)
{
	static const place[6]
	new i = ship_find(num),sh[SHIP]
	if(i < 0 || g_FEnt)
		return
	ArrayGetArray(g_Ships,i,sh)
	if(space_waits(id,sh))
		H9Ships_Aboard(id,num,place)
	else
		space_take(num)
}

space_take(num)
{
	new i = ship_find(num),docked,lost
	if(i < 0 || g_AShip)
		return

	g_AShip = num
	g_ASaid = true
	ship_place(i,docked,lost)
}

public CmdShip(id)
{
	if(!g_Up || !is_user_alive(id) || !g_StKnown[id] || !g_Placed)
		return PLUGIN_HANDLED
	if(web_refuse(id))
		return PLUGIN_HANDLED

	new num,n = space_ships(id,num)
	if(g_Space && g_AShip)
		say(id,"You are aboard. The terminal in the cockpit flies the ship.")
	else if(!n)
		return_why(id)
	else if(!g_Space && !travel_on() && !orbit_any(id))
		say(id,"This server does not change its map for a ship.")
	else if(g_FShip)
		say(id,"A ship is leaving already.")
	else
	{
		g_MPort[id] = -1
		if(n == 1 && !g_Space)
			up_pick(id,num)
		else
			list_open(id,L_SPACE)
	}

	return PLUGIN_HANDLED
}

// "Return to ship" in /menu, for whoever has a ship or is in a crew
public EventMenu(const name[],const data[],len)
{
	new id = data[0],sh[SHIP]
	if(!g_Up || g_Space || !get_pcvar_num(p_On) || get_pcvar_num(p_Return) < 1 || !g_StKnown[id])
		return PLUGIN_CONTINUE

	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		ArrayGetArray(g_Ships,i,sh)
		if(sh[S_STATE] == STATE_GONE || !(rights_of(id,sh) & RIGHT_BOARD))
			continue
		ARP_AddMenuItem(id,"Return to ship","CmdShip")
		break
	}

	return PLUGIN_CONTINUE
}

// None of his ships can be reached from here: where they are
return_why(id)
{
	new n,sh[SHIP],place[48]
	for(new i = ArraySize(g_Ships) - 1;i >= 0 && n < 3;i--)
	{
		ArrayGetArray(g_Ships,i,sh)
		if(sh[S_STATE] == STATE_GONE || !(rights_of(id,sh) & RIGHT_BOARD))
			continue
		if(!n++)
			say(id,g_Adv ? "The transporter reaches a ship only while it is in space." : "The transporter reaches a ship only while it is in orbit here.")
		ship_where(sh,place,charsmax(place))
		if(in_space(sh))
			say(id,"%s: %s. Somebody who may fly it brings everybody back aboard.",sh[S_NAME],place)
		else
			say(id,"%s: %s",sh[S_NAME],place)
	}
	if(!n)
		say(id,"You have no ship.")
}

up_pick(id,num)
{
	new i = ship_find(num)
	g_MShip[id] = num
	if(i >= 0 && ArrayGetCell(g_Ships,i,S_STATE) == STATE_FAR)
		menu_beam(id)
	else
		menu_up(id)
}

menu_up(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh),other
	if(i < 0)
		return

	trip_people(0,other)
	menu_begin(id,sh[S_NAME])
	menu_line("It is in open space. Fuel: %d",sh[S_FUEL])
	if(other > 1)
		menu_line("\rAll %d people here come along: this game changes its map.",other)
	menu_line("Stand still for %d seconds.",beam_wait(id,sh))
	menu_gap()
	menu_row(id,A_UP_YES,0,"Go aboard")
	menu_show(id,"arpship.up")
}

bool:up_can(id,const sh[SHIP])
	return !g_Space && !g_FShip && travel_on() && (rights_of(id,sh) & RIGHT_LAUNCH) && sh[S_STATE] == STATE_DOCKED && in_space(sh) && !sh[S_COUNT] && is_map_valid(SH_SPACE)

// He stood still for long enough: everybody in this game follows
do_up(id,i,const sh[SHIP])
{
	copy(g_FTo,charsmax(g_FTo),SH_SPACE)
	g_FShip = sh[S_NUM]
	g_FPilot = get_user_userid(id)
	g_FAt = get_systime() + 1
	g_FGo = 0
	g_FLeft = 0
	g_FUp = true
	g_FNet = false
	ArraySetCell(g_Ships,i,WHY_FLY,S_WHY)
	ArraySetCell(g_Ships,i,g_FAt,S_COUNT)
}

// ---- "Board your ship" in the game's multiplayer menu
//
// The menu runs without a server, so a player's own game leaves it a list of the ships he may board: data\arp_h9_myships.txt, a line for each:
// "<number>" "<the map it is on, or nothing>" "<name>" "<where>" "<fuel>" "<1 his own, 0 crew>". The menu starts that map with the ship's number in the cvar _h9_board,
// and whoever runs the game is put aboard when the ship stands there.

new g_BoardFile[128]
new g_BoardText[2048]

bool:board_own_game()
	return !is_dedicated_server()

board_init()
{
	if(!board_own_game())
		return

	get_datadir(g_BoardFile,charsmax(g_BoardFile))
	add(g_BoardFile,charsmax(g_BoardFile),"/arp_h9_myships.txt")

	new num = cvar_exists("_h9_board") ? get_cvar_num("_h9_board") : 0
	if(num < 1)
		return
	set_cvar_num("_h9_board",0)
	if(g_AShip)
		return

	new r[RIDER]
	copy(r[R_KEY],charsmax(r[R_KEY]),BOARD_HOST)
	ArrayPushArray(g_Riders,r)
	g_AShip = num
	g_AEnd = get_systime() + TRIP_ARRIVE
	g_ASaid = true
}

// Whoever runs this game: he has the first place
bool:board_host(id)
	return id == 1 && board_own_game() && is_user_connected(id) && g_StKnown[id]

board_tick()
{
	static text[2048]
	// the menu asks havoc9.org itself for the ships of the central books
	if(g_StCentral || !g_BoardFile[0] || !board_host(1))
		return

	new sh[SHIP],place[48],name[40],len
	text[0] = 0
	for(new i,num = ArraySize(g_Ships);i < num && len < charsmax(text) - 200;i++)
	{
		ArrayGetArray(g_Ships,i,sh)
		if(!(rights_of(1,sh) & RIGHT_BOARD))
			continue

		new bool:here = sh[S_STATE] == STATE_DOCKED && !sh[S_AWAY]
		if(sh[S_STATE] == STATE_RECALLED)
			copy(place,charsmax(place),"recalled")
		else if(here && !in_space(sh))
		{
			map_title(sh[S_MAP],place,charsmax(place))
			format(place,charsmax(place),"%s, Bay %d",place,sh[S_BAY])
		}
		else
			ship_where(sh,place,charsmax(place))
		copy(name,charsmax(name),sh[S_NAME])
		if(!here)
			sh[S_MAP][0] = 0
		replace_string(name,charsmax(name),"^"","'")
		replace_string(place,charsmax(place),"^"","'")
		len += formatex(text[len],charsmax(text) - len,"^"%d^" ^"%s^" ^"%s^" ^"%s^" ^"%d^" ^"%d^"^n",sh[S_NUM],sh[S_MAP],name,place,sh[S_FUEL],is_owner(1,sh) ? 1 : 0)
	}
	if(equal(text,g_BoardText) && file_exists(g_BoardFile))
		return

	new f = fopen(g_BoardFile,"wt")
	if(!f)
		return
	fputs(f,text)
	fclose(f)
	copy(g_BoardText,charsmax(g_BoardText),text)
}

// He chose the ship in the menu, and may board it
bool:board_rider(id)
{
	new i = ship_find(g_AShip),sh[SHIP]
	if(i < 0 || !board_host(id))
		return false
	ArrayGetArray(g_Ships,i,sh)

	return (rights_of(id,sh) & RIGHT_BOARD) != 0
}

// ---- to another server
//
// With the central books a ship flies to any server that HAVOC 9 authenticates and lists, whose map has a free bay for it (h9web\modules\presence\arptravel.js). The map here
// does not change: only the people aboard go. This server tells the register which ships and bays its map has (net_port). When the countdown ends the containers are shut,
// what is unwritten is written, and the departure is asked for: in one step the register takes the ship from this server and gives it a bay of the other one. Then the games
// of the people aboard get the message H9Go and connect by themselves (cl_dll\h9_travel.cpp), and the ship takes off once they are gone. Refused, it stays as it was.
//
// The other server hears of the ship with its next renew, or when the first of them joins, and lets it land. Their characters are loaded without the character screen, and
// each is put on his place aboard (H9Ships_Aboard).

// To open space it is the same, without a port: the register sends the pilot's own game up with the ship, and the others aboard after it (arpspace.js).
// H9Go then names no address but the ship, and their games ask havoc9.org for the way. A player's own game that has the ship, in space, goes last: its end is
// the end of the server the others are still leaving.

#define NET_LEAVE 20         // seconds the people aboard have to go before they are put out
#define NET_LEAVE_UP 60      // to open space: the pilot's game must be up first. Whoever is put out still goes when it is
#define NET_HOST 10          // seconds a player's own game waits for the others
#define NET_TRIES 6
#define NET_ARRIVE 120

bool:net_on()
	return g_StCentral && get_pcvar_num(p_On) && get_pcvar_num(p_Travel) > 0

// The departure of this ship is under way: nothing about it changes any more
bool:net_leaves(num)
	return g_FNet && g_FGo && g_FShip == num

net_end()
{
	trip_flags_clear()
	g_FShip = 0
	g_FGo = 0
	g_FNet = false
	g_FEnt = 0
	g_NetOut = 0
	g_NetTries = 0
	g_NetCheck = 0
	g_HostGo = false
	g_LeaveSaid = false
}

bool:net_up()
	return bool:equal(g_NetTo,SH_SPACE)

net_title(out[],len)
	formatex(out,len,g_NetWay == NET_LAND ? "%s" : "the orbit of %s",g_NetName)

net_kind(k,out[],len)
	return formatex(out,len,",^"kind^":{^"bsp^":^"%s^",^"class^":%d,^"size^":[%d,%d,%d]}",g_KBsp[k],g_KClass[k],g_KSize[k][0],g_KSize[k][1],g_KSize[k][2])

// This map, as a port: told again every few minutes, and at once when it opens or closes
net_port(now)
{
	static bool:was,text[3000]
	new pass[32],len,n
	if(g_Space || now < g_PortAt - 290)
		return

	get_cvar_string("sv_password",pass,charsmax(pass))
	new bool:closed = !net_on() || (pass[0] && !equali(pass,"none"))
	if(now < g_PortAt && closed == was)
		return

	was = closed
	g_PortAt = now + 300
	len = formatex(text,charsmax(text),",^"map^":^"%s^",^"closed^":%s,^"kinds^":[",g_Map,closed ? "true" : "false")
	for(new k;k < g_KNum;k++)
		if(g_KSize[k][0])
			len += formatex(text[len],charsmax(text) - len,"%s^"%s^"",n++ ? "," : "",g_KBsp[k])
	len += copy(text[len],charsmax(text) - len,"],^"bays^":[")
	for(new b;b < g_BNum;b++)
		len += formatex(text[len],charsmax(text) - len,"%s[%d,%d,%d,%d,%d]",b ? "," : "",g_BBay[b],g_BClass[b],g_BSize[b][0],g_BSize[b][1],g_BSize[b][2])
	copy(text[len],charsmax(text) - len,"]")
	if(central_begin("H9Central_Port"))
	{
		callfunc_push_str(text,false)
		callfunc_end()
	}
}

// The register did not take it: again in half a minute
public H9Ships_PortLost()
	g_PortAt = min(g_PortAt,get_systime() + 30)

// ---- the list of ports

net_ask(id)
{
	new sh[SHIP],text[256],i = at_terminal(id,sh)
	if(i < 0 || sh[S_KIND] < 0 || !may(id,sh,RIGHT_LAUNCH))
		return
	if(get_systime() < g_NetAsk[id])
	{
		if(g_Net[id])
			list_open(id,L_NET)
		return
	}

	g_NetAsk[id] = get_systime() + 3
	new len = formatex(text,charsmax(text),",^"ship^":%d",sh[S_NUM])
	net_kind(sh[S_KIND],text[len],charsmax(text) - len)
	if(central_begin("H9Central_Ports"))
	{
		callfunc_push_int(id)
		callfunc_push_int(sh[S_NUM])
		callfunc_push_str(text,false)
		callfunc_end()
	}
}

public H9Ships_PortsBegin(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return
	if(!g_Net[id])
		g_Net[id] = ArrayCreate(NETPORT)
	ArrayClear(g_Net[id])
}

// n: players, the most it takes, free bays
public H9Ships_PortsAdd(id,const address[],const name[],const map[],const n[])
{
	new p[NETPORT]
	if(id < 1 || id > MAX_PLAYERS || !g_Net[id])
		return
	copy(p[N_ADDRESS],charsmax(p[N_ADDRESS]),address)
	copy(p[N_NAME],charsmax(p[N_NAME]),name)
	clean_text(p[N_NAME])
	map_title(map,p[N_MAP],charsmax(p[N_MAP]))
	p[N_HUMANS] = n[0]
	p[N_MAX] = n[1]
	p[N_FREE] = n[2]
	ArrayPushArray(g_Net[id],p)
}

public H9Ships_PortsEnd(id,num,code)
{
	new sh[SHIP]
	if(id < 1 || id > MAX_PLAYERS || !g_StKnown[id] || g_MShip[id] != num || !is_user_alive(id))
		return
	if(code != 200)
	{
		say(id,"HAVOC 9's register does not answer. Try again.")
		return
	}
	if(at_terminal(id,sh) >= 0)
		list_open(id,L_NET)
}

bool:net_pick(id,p[NETPORT])
{
	if(!g_Net[id] || g_MDest[id] < 0 || g_MDest[id] >= ArraySize(g_Net[id]))
		return false
	ArrayGetArray(g_Net[id],g_MDest[id],p)

	return true
}

// Asked once more
menu_net(id)
{
	new sh[SHIP],p[NETPORT],other
	if(at_terminal(id,sh) < 0 || !net_pick(id,p))
		return

	new fuel = net_fuel(sh,p[N_ADDRESS]),bool:go = sh[S_FUEL] >= fuel,bool:there = !fuel && sh[S_ORBIT][0]
	menu_begin(id,sh[S_NAME])
	menu_line("To: %s, %s",p[N_NAME],p[N_MAP])
	if(there)
		menu_line("The ship is in orbit there: landing takes no fuel.")
	else
		menu_line("Fuel: %d of the %d in the tank",fuel,sh[S_FUEL])
	menu_line("Aboard: %d. Everybody aboard joins that server.",trip_people(sh[S_ENT],other))
	if(p[N_FREE] < 1)
		menu_line(p[N_FREE] ? "\rNo bay there takes this ship." : "\rEvery bay there is taken.")
	if(!go)
		menu_line("\rThere is not enough fuel for it.")
	if(!there)
		menu_line("In orbit the ship needs no bay: the transporter takes people down and up.")
	menu_gap()
	menu_row(id,go && p[N_FREE] > 0 ? A_NET_YES : A_NONE,0,"Leave, and land in a bay")
	if(!there && g_Space)
		menu_row(id,go ? A_NET_HOLD : A_NONE,0,"Go into orbit, and stay aboard")
	if(!there)
		menu_row(id,go ? A_NET_DOWN : A_NONE,0,"Go into orbit, and beam down")
	menu_row(id,A_FLY,0,"Back")
	menu_show(id,"arpship.net")
}

do_net(id,way)
{
	new p[NETPORT],sh[SHIP]
	if(!net_pick(id,p))
		return
	// with cruises, from a port: the ship takes off into the pilot's own game in open space, and the course flies on from there
	if(cruise_secs() > 0 && !g_Space && at_terminal(id,sh) >= 0 && !(in_space(sh) && equal(sh[S_ORBIT],p[N_ADDRESS])))
	{
		net_begin(id,SH_SPACE,"open space",NET_LAND)
		if(g_FShip == sh[S_NUM] && g_FNet && net_up())
			course_set(way == NET_HOLD ? COURSE_NET_ORBIT : way == NET_DOWN ? COURSE_NET_DOWN : COURSE_NET_LAND,p[N_ADDRESS],p[N_NAME])
		return
	}
	net_begin(id,p[N_ADDRESS],p[N_NAME],way)
}

// The course a take-off into open space carries (the trip file of this game, or havoc9.org's trip with the ship)
course_set(kind,const to[],const name[])
{
	g_FCourseKind = kind
	copy(g_FRandAddr,charsmax(g_FRandAddr),to)
	copy(g_FRandName,charsmax(g_FRandName),name)
}

// A name that goes into the JSON of a call as it is
json_plain(const in[],out[],len)
{
	copy(out,len,in)
	for(new c;out[c];c++)
		if(out[c] == 34 || out[c] == 92 || out[c] < 32)
			out[c] = 39
}

menu_net_space(id)
{
	new sh[SHIP],other
	if(at_terminal(id,sh) < 0)
		return

	menu_begin(id,sh[S_NAME])
	menu_line("To: open space")
	menu_line("Fuel: %d of the %d in the tank",space_fuel(),sh[S_FUEL])
	menu_line("Aboard: %d. The ship goes on in your own game,",trip_people(sh[S_ENT],other))
	menu_line("and everybody aboard comes along.")
	menu_gap()
	menu_row(id,A_NET_SPACE_YES,0,"Leave")
	menu_row(id,A_FLY,0,"Back")
	menu_show(id,"arpship.netup")
}

net_begin(id,const to[],const name[],way)
{
	new sh[SHIP],i = at_terminal(id,sh),title[64]
	if(i < 0)
		return
	// the ship stays in its orbit: whoever may board it can leave it there
	new bool:beam = way == NET_DOWN && in_space(sh) && equal(sh[S_ORBIT],to)
	if(beam ? !(rights_of(id,sh) & RIGHT_BOARD) : !may(id,sh,RIGHT_LAUNCH))
		return
	if(!net_on())
	{
		say(id,"%s cannot fly to another server now: %s.",sh[S_NAME],g_StCentral ? "flights to other servers are off on this server" : "that needs HAVOC 9's central database, which this map is not using")
		return
	}
	if(leave_refused(id,sh))
		return
	if(sh[S_FUEL] < net_fuel(sh,to))
	{
		say(id,"A trip takes %d fuel. %s has %d.",net_fuel(sh,to),sh[S_NAME],sh[S_FUEL])
		return
	}

	new wait = beam ? BEAM_SECONDS : max(1,get_pcvar_num(p_TripWait))
	net_end()
	g_NetWay = way
	copy(g_NetTo,charsmax(g_NetTo),to)
	copy(g_NetName,charsmax(g_NetName),name)
	g_FNet = true
	g_FTow = false
	g_FUp = false
	g_FShip = sh[S_NUM]
	g_FPilot = get_user_userid(id)
	g_FAt = get_systime() + wait
	ArraySetCell(g_Ships,i,WHY_FLY,S_WHY)
	ArraySetCell(g_Ships,i,g_FAt,S_COUNT)
	net_title(title,charsmax(title))
	if(beam)
		room_tell(sh,"Everybody aboard %s beams down to %s in %d seconds. The ship waits in orbit.",sh[S_NAME],g_NetName,wait)
	else
		ship_news_away(sh,"%s (owner: %s) leaves for %s in %d seconds.",sh[S_NAME],sh[S_OWNERNAME],title,wait)
}

// ---- the departure

// The ship is over that server now, with everybody who is aboard
orbit_enter(i)
{
	new sh[SHIP],text[96]
	ArrayGetArray(g_Ships,i,sh)
	sh[S_FUEL] -= net_fuel(sh,g_NetTo)
	orbit_set(sh,g_NetTo,g_NetName,0)
	sh[S_WOVER] = 0
	sh[S_WCOURSE] = 0
	ArraySetArray(g_Ships,i,sh)

	formatex(text,charsmax(text),"went into orbit of %s",g_NetTo)
	st_begin()
	st_ship(i)
	st_log(sh[S_NUM],"",text)
	st_commit()
	trip_off("%s is in orbit. The ship's terminal beams you down.")
}

// The countdown is over: nobody takes anything out of the ship, or puts anything in, from now on
net_go(i,now)
{
	new sh[SHIP]
	ArrayGetArray(g_Ships,i,sh)
	if(sh[S_FUEL] < net_fuel(sh,g_NetTo))
	{
		trip_off("%s has not enough fuel. It stays.")
		return
	}
	if(g_NetWay == NET_HOLD)
	{
		orbit_enter(i)
		return
	}
	ship_cargo_drop(i)
	g_FGo = now
	g_NetNext = now
}

net_tick(now)
{
	if(g_FEnt)
	{
		net_leave(now)
		return
	}

	// the list of this server's ships does not have it any more
	new i = ship_find(g_FShip),sh[SHIP],pilot = find_player("k",g_FPilot)
	if(i < 0 || !ship_ours(i))
	{
		net_end()
		return
	}
	// no answer came: that list says whether it has left
	if(g_NetCheck)
	{
		if(g_NetSeen || now - g_NetCheck >= 60)
			trip_off("HAVOC 9's register does not answer. %s stays.")
		return
	}
	if(g_NetOut || now < g_NetNext)
		return

	ArrayGetArray(g_Ships,i,sh)
	if(!g_NetTries)
	{
		if(!pilot || !g_StKnown[pilot] || !sh[S_ENT] || !pev_valid(sh[S_ENT]))
			trip_off("The pilot has left the ship. %s stays.")
		else if(sh[S_DIRTY] || sh[S_SENT])
		{
			if(now - g_FGo >= 30)
				trip_off("HAVOC 9's register does not answer. %s stays.")
			else if(sh[S_DIRTY])
				st_central(0)
		}
		else
			net_depart(sh,pilot,now)
	}
	else if(g_NetTries >= NET_TRIES || !pilot || !g_StKnown[pilot])
		net_check(i,now)
	else
		net_depart(sh,pilot,now)
}

net_check(i,now)
{
	g_NetCheck = now
	g_NetSeen = false
	ArraySetCell(g_Ships,i,-1,S_USED)   // if the list does not have it, it goes, however new it is
	central_ask("H9Central_Fresh")
}

net_depart(const sh[SHIP],pilot,now)
{
	static text[3000]
	new Float:lo[3],Float:hi[3],Float:base[3],Float:at[5],len,n
	len = formatex(text,charsmax(text),",^"ship^":%d,^"rev^":%d,^"to^":^"%s^",^"fuel^":%d%s",sh[S_NUM],sh[S_REV],g_NetTo,net_fuel(sh,g_NetTo),g_NetWay == NET_DOWN ? ",^"orbit^":true" : "")
	len += net_kind(sh[S_KIND],text[len],charsmax(text) - len)
	if(g_FCourseKind && net_up() && g_FRandAddr[0])
	{
		new plain[48]
		json_plain(g_FRandName,plain,charsmax(plain))
		len += formatex(text[len],charsmax(text) - len,",^"course^":{^"kind^":%d,^"to^":^"%s^",^"name^":^"%s^"}",g_FCourseKind,g_FRandAddr,plain[0] ? plain : g_FRandAddr)
	}
	len += copy(text[len],charsmax(text) - len,",^"riders^":[")
	pev(sh[S_ENT],pev_absmin,lo)
	pev(sh[S_ENT],pev_absmax,hi)
	pev(sh[S_ENT],pev_origin,base)
	for(new id = 1;id <= MAX_PLAYERS && n < 32;id++)
	{
		// a player of the browser game does not come along: they are no rider
		if(!g_StKnown[id] || g_StKey[id][0] != 'c' || !is_user_alive(id) || !inside(id,lo,hi) || h9_is_web(id))
			continue
		rider_place(id,base,at)
		len += formatex(text[len],charsmax(text) - len,"%s[^"%s^",1,%.1f,%.1f,%.1f,%.1f,%.1f]",n++ ? "," : "",g_StKey[id],at[0],at[1],at[2],at[3],at[4])
	}
	copy(text[len],charsmax(text) - len,"]")

	g_NetTries++
	g_NetOut = now
	if(central_begin("H9Central_Depart"))
	{
		callfunc_push_int(pilot)
		callfunc_push_int(sh[S_NUM])
		callfunc_push_str(text,false)
		callfunc_end()
	}
	else
		g_NetOut = 0
}

// The answer. code 0: there was none, and the same is asked again
public H9Ships_Departed(num,code,const err[])
{
	new i = ship_find(num),now = get_systime()
	if(!net_leaves(num) || !g_NetOut || i < 0)
		return

	g_NetOut = 0
	g_NetNext = now + 5
	if(code == 200)
		net_left(i,now)
	else if(code == 0 || code >= 500 || code == 429)
		return
	else if(equal(err,"ship_not_held"))
		net_check(i,now)
	else if(equal(err,"port_closed"))
		trip_off("That port has closed meanwhile. %s stays.")
	else if(equal(err,"port_full") || equal(err,"no_bay"))
		trip_off("The bays there were taken meanwhile. %s stays. It can still go into orbit there.")
	else if(equal(err,"server_full"))
		trip_off("That server has no room for everybody aboard. %s stays.")
	else
	{
		log_amx("[ARP] ships: ship %d may not leave for %s (%d %s)",num,g_NetTo,code,err)
		trip_off("HAVOC 9's register does not let %s leave now.")
	}
}

// His game follows the ship: to the address, or (up) to where havoc9.org says that the ship is
net_send(id,num,bool:up,const name[])
{
	new to[48]
	if(up)
		formatex(to,charsmax(to),"%s %d",SH_SPACE,num)
	else
		copy(to,charsmax(to),g_NetTo)
	game_to(id,to,name)
}

game_to(id,const to[],const name[])
{
	if(is_user_bot(id))
		return
	if(!equal(to,"aboard") && h9_is_web(id))
	{
		say(id,"%s: your game cannot follow, and you stay here. %s",name,H9_WEB_ONLY)
		return
	}

	// the ship takes him away: that is no unsafe leave
	if(is_plugin_loaded("ARP_H9Central.amxx",true) >= 0 && callfunc_begin("H9Central_Leaving","ARP_H9Central.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_push_int(200)
		callfunc_end()
	}

	engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgGo,Float:{0.0,0.0,0.0},id)
	write_string(to)
	write_string(name)
	message_end()
}

// It is the other server's now. What stands here is an empty shell for as long as the people aboard need to go
net_left(i,now)
{
	new sh[SHIP],Float:lo[3],Float:hi[3],title[64]
	ArrayGetArray(g_Ships,i,sh)
	net_title(title,charsmax(title))
	g_FEnt = sh[S_ENT]
	g_SpaceLeft = g_Space
	g_FBay = sh[S_BAY]
	g_FLeft = now
	pev(g_FEnt,pev_absmin,lo)
	pev(g_FEnt,pev_absmax,hi)
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_alive(id) || !inside(id,lo,hi))
			continue
		h9vgui_center(id,"ship.say",200,160,255,3.0,g_NetWay == NET_DOWN ? "Beaming down to %s" : "Leaving for %s",g_NetName)
		if(g_NetWay == NET_DOWN)
			beam_show(id)
		if(!board_host(id))
			net_send(id,sh[S_NUM],net_up(),g_NetName)
	}
	ship_news(sh,"%s (owner: %s) has left for %s.",sh[S_NAME],sh[S_OWNERNAME],title)
	log_amx("[ARP] ships: ship %d (%s) has left for %s (%s)",sh[S_NUM],sh[S_NAME],title,g_NetTo)

	copy(sh[S_FNAME],charsmax(sh[S_FNAME]),g_NetName)
	ArraySetArray(g_Ships,i,sh)
	ship_far(i,true)
	if(net_up() || g_NetWay == NET_DOWN)
	{
		ArrayGetArray(g_Ships,i,sh)
		copy(sh[S_MAP],charsmax(sh[S_MAP]),SH_SPACE)
		if(g_NetWay == NET_DOWN)
			orbit_set(sh,g_NetTo,g_NetName,0)
		ArraySetArray(g_Ships,i,sh)
	}
}

// The people aboard who are still here, without the one whose own game this is
net_others()
{
	new Float:lo[3],Float:hi[3],n
	pev(g_FEnt,pev_absmin,lo)
	pev(g_FEnt,pev_absmax,hi)
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_alive(id) && !board_host(id) && inside(id,lo,hi))
			n++

	return n
}

// How many are still aboard whose game can follow the ship
net_followers()
{
	new Float:lo[3],Float:hi[3],n
	pev(g_FEnt,pev_absmin,lo)
	pev(g_FEnt,pev_absmax,hi)
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_alive(id) && !h9_is_web(id) && inside(id,lo,hi))
			n++

	return n
}

net_leave(now)
{
	new answer[128],gone = now - g_FLeft,wait = net_up() ? NET_LEAVE_UP : NET_LEAVE
	if(!pev_valid(g_FEnt) || pev(g_FEnt,pev_iuser1) != g_FShip)
	{
		net_end()
		return
	}
	if(board_host(1) && !g_HostGo && gone >= 3 && (gone >= NET_HOST || !net_others()))
	{
		g_HostGo = true
		net_send(1,g_FShip,net_up(),g_NetName)
	}
	// once nobody but players of the browser game is left aboard there is nothing to wait for: they are put out onto the pad now
	if(aboard(g_FEnt) && gone < wait && (gone < 2 || net_followers()))
	{
		new Float:lo[3],Float:hi[3],bool:tell = !g_LeaveSaid && gone >= wait - 8
		g_LeaveSaid |= tell
		pev(g_FEnt,pev_absmin,lo)
		pev(g_FEnt,pev_absmax,hi)
		for(new id = 1;id <= MAX_PLAYERS;id++)
		{
			if(!is_user_alive(id) || !inside(id,lo,hi))
				continue
			if(net_up())
				h9vgui_center(id,"ship.say",200,160,255,5.0,"Going up to open space...^nYour game follows as soon as the ship is there")
			if(tell)
				say(id,net_up() ? "Your game has not followed the ship yet. In the main menu, Multiplayer, Board your ship takes you to it." :
					"Your game has not followed the ship. To go after it, type this in the console: connect %s",g_NetTo)
		}
		return
	}

	if(aboard(g_FEnt))
		ship_cmd(answer,charsmax(answer),"h9_ship_clear %d",g_FBay)
	new fsh[SHIP],f = ship_find(g_FShip)
	if(f >= 0)
		ArrayGetArray(g_Ships,f,fsh)
	else
		copy(fsh[S_NAME],charsmax(fsh[S_NAME]),"The ship")
	launch_cmd(answer,charsmax(answer),g_FEnt,g_FBay,g_Space || gone > wait + 20 ? 0 : max(1,get_pcvar_num(p_Flight)),fsh[S_NAME])
	if(equal(answer,"ok",2) && !g_Space && gone <= wait + 20)
		flight_roar(g_FEnt,true)
	if(equal(answer,"ok",2) || equal(answer,"noship") || gone > wait + 60)
		net_end()
}

// ---- the arrival

// So many people are on their way here aboard this ship, for so many seconds: it lands, and is not just there
public H9Ships_Coming(num,riders,seconds)
{
	if(!g_Coming)
	{
		g_Coming = ArrayCreate()
		g_ComeLeft = ArrayCreate()
		g_ComeEnd = ArrayCreate()
	}
	if(ArrayFindValue(g_Coming,num) >= 0)
		return

	ArrayPushCell(g_Coming,num)
	ArrayPushCell(g_ComeLeft,riders)
	ArrayPushCell(g_ComeEnd,get_systime() + seconds)
}

// Whether some of them can still arrive
bool:net_due(num)
{
	new c = g_Coming ? ArrayFindValue(g_Coming,num) : -1

	return c >= 0 && ArrayGetCell(g_ComeLeft,c) > 0 && get_systime() < ArrayGetCell(g_ComeEnd,c)
}

bool:net_coming(num)
	return g_Placed && g_Coming && ArrayFindValue(g_Coming,num) >= 0

// His character came here aboard that ship. place: 1 and his place in it, or 0. 2: the ship is in orbit, and he comes down by the transporter
public H9Ships_Aboard(id,num,const place[])
{
	if(!g_StCentral || id < 1 || id > MAX_PLAYERS)
		return

	new c = g_Coming ? ArrayFindValue(g_Coming,num) : -1
	if(c >= 0)
		ArraySetCell(g_ComeLeft,c,ArrayGetCell(g_ComeLeft,c) - 1)
	g_SShip[id] = num
	g_SAsked[id] = false
	g_SEnd[id] = get_systime() + NET_ARRIVE
	g_SNext[id] = 0
	g_SRider[id][R_PLACE] = place[0]
	for(new i;i < 5;i++)
		g_SRider[id][R_AT + i] = place[1 + i]
}

net_arrive(id,now)
{
	new i = ship_find(g_SShip[id]),sh[SHIP],bool:ours = i >= 0 && ship_ours(i)
	if(!is_user_connected(id) || !g_StKnown[id])
		return
	if(g_SRider[id][R_PLACE] == 2)
	{
		if(!g_Alive[id])
			wake(id,now)
		else
		{
			beam_arrive(id,i)
			windows_shut(id)
		}
		return
	}

	// the pass of a guest who was invited from elsewhere
	if(ours && !g_SAsked[id])
	{
		ArrayGetArray(g_Ships,i,sh)
		g_SAsked[id] = true
		if(!rights_of(id,sh))
			central_ask("H9Central_Fresh")
	}

	if(ours)
	{
		ArrayGetArray(g_Ships,i,sh)
		if(sh[S_STATE] == STATE_STASHED)
		{
			g_SShip[id] = 0
			say(id,"There was no room for %s. It is stashed: any spaceport can bring it out.",sh[S_NAME])
			return
		}
		// this game is on an adventure, and its ship waits above
		if(!g_Space && in_space(sh))
		{
			if(g_Alive[id] > 1)
			{
				g_SShip[id] = 0
				say(id,"%s waits in open space while its crew is down here.",sh[S_NAME])
			}
			return
		}
		if(g_Space && !g_AShip)
			space_take(sh[S_NUM])
		// he is in the game: a ship that is still coming down is down now, and nobody waits for it
		if(sh[S_ENT] && pev_valid(sh[S_ENT]) && !sh[S_OPEN])
		{
			new down[32]
			ship_cmd(down,charsmax(down),"h9_ship_down %d",sh[S_BAY])
			if(equal(down,"ok",2))
			{
				ship_arrived(i)
				ArrayGetArray(g_Ships,i,sh)
			}
		}
		if(sh[S_ENT] && pev_valid(sh[S_ENT]) && sh[S_OPEN] && !is_user_alive(id))
		{
			wake(id,now)
			return
		}
		if(sh[S_ENT] && pev_valid(sh[S_ENT]) && (is_user_alive(id) || !sh[S_OPEN]))
		{
			if(sh[S_OPEN] && put_aboard(id,sh,g_SRider[id],g_SRider[id][R_PLACE] != 0))
			{
				g_SShip[id] = 0
				windows_shut(id)
				if(g_SRider[id][R_PLACE] == 1)
					slow_begin(sh,now)
				if(g_Space)
					say(id,"%s is in open space. The terminal in the cockpit flies it.",sh[S_NAME])
				else
					say(id,"%s is in Bay %d.",sh[S_NAME],sh[S_BAY])
				return
			}
			if(!sh[S_OPEN] && !g_SNext[id])
			{
				g_SNext[id] = now + NET_ARRIVE
				say(id,"%s is landing at Bay %d. You are aboard as soon as it is down.",sh[S_NAME],sh[S_BAY])
			}
		}
	}
	else if(now >= g_SNext[id] && g_Space && board_host(id))
	{
		g_SNext[id] = now + 5
		if(central_begin("H9Central_Open"))
		{
			callfunc_push_int(id)
			callfunc_push_int(g_SShip[id])
			callfunc_end()
		}
	}
	else if(now >= g_SNext[id])
	{
		g_SNext[id] = now + 4
		central_ask("H9Central_Fresh")
	}
	if(now < g_SEnd[id])
		return

	g_SShip[id] = 0
	say(id,"Your ship could not be reached. Ask for it at a spaceport.")
}

// The register gives the ship to this game: it is in the list of this server's ships now
public H9Ships_Opened(id,num,code,const err[])
{
	if(!g_StCentral || !g_Space || id < 1 || id > MAX_PLAYERS || g_SShip[id] != num)
		return

	if(code == 200)
	{
		if(!g_AShip)
			g_AShip = num
		g_ASaid = true
		central_ask("H9Central_Fresh")
		return
	}
	if(code == 0 || code >= 500 || code == 429)
		return

	new i = ship_find(num)
	log_amx("[ARP] ships: ship %d does not come into this game (%d %s)",num,code,err)
	g_SShip[id] = 0
	if(i >= 0)
		ArraySetCell(g_Ships,i,1,S_FHELD)
	if(equal(err,"elsewhere"))
		say(id,"Somebody else of the crew has the ship in their game. In the main menu, Multiplayer, Board your ship takes you there.")
	else
		say(id,equal(err,"not_in_space") ? "The ship is not in open space any more." : "HAVOC 9's register does not let you board that ship.")
}

// ---- the transporter
//
// A ship in open space can be in orbit of a server: one whose bays are taken, or too small, or that has none at all. It needs no bay there. Whoever is aboard goes down at the ship's
// terminal: his game connects to that server, and he stands at the transporter there, which is [transporter] in the map's ports.ini, or else beside a spacedock's NPC, or else where
// everybody arrives. The player in whose game the ship is takes everybody along, and the ship waits in orbit with nobody (NET_DOWN). Up again: at a spacedock, where he stands still
// for BEAM_SECONDS, or from anywhere by "Return to ship" in /menu, which is /ship and takes arp_h9_ships_return seconds. His game then asks havoc9.org for the way, as from the main
// menu: into the game of whoever is aboard, or into his own with the ship as it was left. No ship is in orbit of an adventure: there one that is anywhere in space will do.

// It is in orbit of this server, and he may board it
bool:orbit_waits(id,const sh[SHIP])
	return g_StCentral && !g_Space && sh[S_STATE] == STATE_FAR && sh[S_FSTATE] == STATE_DOCKED && (g_Adv || (sh[S_ORBIT][0] && sh[S_OHERE])) && equali(sh[S_MAP],SH_SPACE) && (rights_of(id,sh) & RIGHT_BOARD)

// How long he stands still for it. 0: not from where he is
beam_wait(id,const sh[SHIP])
{
	new wait = max(0,get_pcvar_num(p_Return))
	if(sh[S_STATE] != STATE_FAR)
		return wait ? wait : max(1,get_pcvar_num(p_TripWait))
	if(g_MPort[id] >= 0 && at_port(id,DOES_DOCK))
		return BEAM_SECONDS

	return wait || beam_dock() >= 0 ? wait : BEAM_SECONDS
}

bool:orbit_any(id)
{
	new sh[SHIP]
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		ArrayGetArray(g_Ships,i,sh)
		if(orbit_waits(id,sh))
			return true
	}

	return false
}

// The place in ports.ini of a spacedock on this map, -1: it has none
beam_dock()
{
	for(new p;p < g_PNum;p++)
		if((g_PDoes[p] & DOES_DOCK) && g_PEnt[p] && pev_valid(g_PEnt[p]))
			return p

	return -1
}

menu_down(id)
{
	new sh[SHIP],other
	if(at_beam(id,sh) < 0 || !in_space(sh) || !sh[S_ORBIT][0])
		return

	menu_begin(id,"Transporter")
	menu_line("Down to: %s",sh[S_ONAME])
	if(board_host(id))
	{
		menu_line("The ship is in your game: all %d aboard come along,",trip_people(sh[S_ENT],other))
		menu_line("and it waits in orbit until one of its crew beams up.")
	}
	else
		menu_line("You leave the ship and join that server.")
	menu_gap()
	menu_row(id,A_DOWN_YES,0,"Beam down")
	menu_row(id,g_AtPad[id] ? A_PAD : A_FLY,0,"Back")
	menu_show(id,"arpship.down")
}

do_down(id)
{
	new sh[SHIP]
	if(at_beam(id,sh) < 0 || !in_space(sh) || !sh[S_ORBIT][0])
		return
	if(board_host(id))
	{
		net_begin(id,sh[S_ORBIT],sh[S_ONAME],NET_DOWN)
		return
	}
	if(g_FShip || get_systime() < g_NetAsk[id])
		return

	g_NetAsk[id] = get_systime() + 3
	if(central_begin("H9Central_Down"))
	{
		callfunc_push_int(id)
		callfunc_push_int(sh[S_NUM])
		callfunc_end()
	}
}

// havoc9.org's answer: his character is expected there
public H9Ships_Down(id,num,code,const err[],const address[],const name[])
{
	if(!g_StCentral || id < 1 || id > MAX_PLAYERS || !is_user_alive(id) || !g_StKnown[id])
		return

	if(code == 200)
	{
		new title[32]
		copy(title,charsmax(title),name)
		clean_text(title)
		h9vgui_center(id,"ship.say",200,160,255,3.0,"Beaming down to %s",title)
		beam_show(id)
		game_to(id,address,title)
	}
	else if(equal(err,"port_closed"))
		say(id,"That server is not open now.")
	else if(equal(err,"server_full"))
		say(id,"That server is full. Try again in a moment.")
	else if(equal(err,"no_orbit"))
		say(id,"The ship is not in orbit of a server any more.")
	else
		say(id,"HAVOC 9's register does not answer. Try again.")
}

// He is taken, or has arrived: ARP_H9Beam's light, or without it a flash and the pads' hum
beam_show(id)
{
	new Float:at[3]
	if(callfunc_begin("H9Beam_Flash","ARP_H9Beam.amxx") == 1)
	{
		callfunc_push_int(id)
		if(callfunc_end())
			return
	}
	pev(id,pev_origin,at)
	engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,at,0)
	write_byte(TE_DLIGHT)
	engfunc(EngFunc_WriteCoord,at[0])
	engfunc(EngFunc_WriteCoord,at[1])
	engfunc(EngFunc_WriteCoord,at[2])
	write_byte(24)
	write_byte(150)
	write_byte(80)
	write_byte(255)
	write_byte(20)
	write_byte(10)
	message_end()
	engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,at,0)
	write_byte(TE_IMPLOSION)
	engfunc(EngFunc_WriteCoord,at[0])
	engfunc(EngFunc_WriteCoord,at[1])
	engfunc(EngFunc_WriteCoord,at[2])
	write_byte(64)
	write_byte(40)
	write_byte(8)
	message_end()
	if(g_BeamSound)
		emit_sound(id,CHAN_STATIC,BEAM_SOUND,0.8,ATTN_NORM,0,PITCH_NORM)
}

// A free place on the same floor as that point (36 above it), which can be seen from over it: not on the counter in between
bool:beam_spot(id,const Float:base[3],Float:yaw,Float:out[3])
{
	static const Float:far[] = {0.0,72.0,112.0,152.0,200.0}
	new Float:from[3]
	from = base
	from[2] += 28.0
	new Float:at[3],Float:down[3],Float:turn,Float:part,bool:ok
	new tr = create_tr2()
	for(new r;r < sizeof(far) && !ok;r++)
		for(new n;n < (r ? 8 : 1) && !ok;n++)
		{
			turn = yaw + float((n + 1) / 2 * 45 * (n % 2 ? 1 : -1))
			at[0] = from[0] + floatcos(turn,degrees) * far[r]
			at[1] = from[1] + floatsin(turn,degrees) * far[r]
			at[2] = from[2]
			engfunc(EngFunc_TraceLine,from,at,IGNORE_MONSTERS,id,tr)
			get_tr2(tr,TR_flFraction,part)
			if(part < 1.0)
				continue
			down = at
			down[2] -= 160.0
			engfunc(EngFunc_TraceHull,at,down,IGNORE_MONSTERS,HULL_HUMAN,id,tr)
			get_tr2(tr,TR_flFraction,part)
			if(get_tr2(tr,TR_StartSolid) || get_tr2(tr,TR_AllSolid) || part >= 1.0)
				continue
			get_tr2(tr,TR_vecEndPos,at)
			at[2] += 1.0
			if(floatabs(at[2] - base[2]) > 20.0 || !fits(id,at))
				continue
			out = at
			ok = true
		}
	free_tr2(tr)

	return ok
}

beam_arrive(id,i)
{
	new Float:from[3],Float:at[3],Float:angles[3],p = beam_dock(),sh[SHIP],bool:put
	if(g_Pad)
	{
		put = beam_spot(id,g_PadAt,g_PadAngle,at)
		angles[1] = g_PadAngle
	}
	else if(p >= 0)
	{
		from = g_POrigin[p]
		put = beam_spot(id,from,g_PAngle[p],at)
		angles[1] = g_PAngle[p] + 180.0
	}
	if(put)
	{
		set_pev(id,pev_velocity,Float:{0.0,0.0,0.0})
		set_pev(id,pev_basevelocity,Float:{0.0,0.0,0.0})
		engfunc(EngFunc_SetOrigin,id,at)
		set_pev(id,pev_angles,angles)
		set_pev(id,pev_v_angle,angles)
		set_pev(id,pev_fixangle,1)
	}
	beam_show(id)
	g_SShip[id] = 0
	if(i >= 0)
		ArrayGetArray(g_Ships,i,sh)
	if(i >= 0 && rights_of(id,sh))
		say(id,p < 0 || get_pcvar_num(p_Return) > 0 ? "%s is in orbit. To beam up again: /menu, Return to ship." : "%s is in orbit. The spacedock beams you up again: My ships.",sh[S_NAME])
	else
		say(id,"The ship is in orbit. To beam up again: main menu, Multiplayer, Board your ship.")
}

menu_beam(id)
{
	new sh[SHIP],i = ship_find(g_MShip[id])
	if(i < 0)
		return
	ArrayGetArray(g_Ships,i,sh)
	if(!orbit_waits(id,sh))
		return

	new place[48],wait = beam_wait(id,sh)
	ship_where(sh,place,charsmax(place))
	menu_begin(id,sh[S_NAME])
	menu_line("Now: %s",place)
	if(wait)
		menu_line("Stand still for %d seconds. You leave this server and go aboard.",wait)
	else
		menu_line("The spacedock beams you up: My ships.")
	menu_gap()
	menu_row(id,wait ? A_BEAM : A_NONE,0,"Beam up")
	menu_show(id,"arpship.beam")
}

bool:beam_held(id)
{
	if(callfunc_begin("H9_Restrained","ARP_JailMod.amxx") != 1)
		return false
	callfunc_push_int(id)

	return callfunc_end() > 0
}

beam_begin(id)
{
	new sh[SHIP],i = ship_find(g_MShip[id])
	if(i < 0 || !is_user_alive(id) || g_BShip[id])
		return
	ArrayGetArray(g_Ships,i,sh)
	new wait = beam_wait(id,sh)
	if(!wait || (!orbit_waits(id,sh) && !up_can(id,sh)))
	{
		say(id,"You cannot go aboard %s now.",sh[S_NAME])
		return
	}
	if(web_refuse(id))
		return
	if(beam_held(id))
	{
		say(id,"You are not free to go.")
		return
	}

	g_BShip[id] = sh[S_NUM]
	g_BWait[id] = wait
	g_BAt[id] = get_systime() + wait
	pev(id,pev_origin,g_BFrom[id])
	if(sh[S_STATE] != STATE_FAR)
		say(0,"Everybody goes aboard %s in %d seconds.",sh[S_NAME],wait)
	beam_say(id,sh[S_NAME],wait)
	beam_fx(id,wait)
}

// The seconds left, as for a character that leaves the world
beam_say(id,const name[],left)
{
	new text[96]
	formatex(text,charsmax(text),"Returning to %s in %d^nMove to stay",name,left)
	h9vgui_notice_bar(id,"ship.beam",text,left * 1000 / max(1,g_BWait[id]),1.6,200,160,255,-1.0,0.3)
}

// Nobody goes: whoever does not stand at it for himself is let go
beam_off()
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(!g_BShip[id] && is_user_connected(id))
			beam_fx(id,0)
}

// The transporter takes hold of him for that many seconds (ARP_H9Beam). 0: he is let go
beam_fx(id,seconds)
{
	if(callfunc_begin("H9Beam_Hold","ARP_H9Beam.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_int(seconds)
	callfunc_end()
}

beam_tick(id,now)
{
	new i = ship_find(g_BShip[id]),sh[SHIP],Float:at[3]
	if(i >= 0)
		ArrayGetArray(g_Ships,i,sh)
	new bool:up = i >= 0 && up_can(id,sh)
	if(i < 0 || !is_user_alive(id) || (!up && !orbit_waits(id,sh)))
	{
		g_BShip[id] = 0
		beam_fx(id,0)
		if(i >= 0 && sh[S_STATE] != STATE_FAR)
			beam_off()
		if(is_user_connected(id))
			h9vgui_notice_bar(id,"ship.beam","The transporter has lost the ship",0,2.0,255,200,120,-1.0,0.3)
		return
	}
	pev(id,pev_origin,at)
	if(get_distance_f(at,g_BFrom[id]) > 24.0 || beam_held(id))
	{
		g_BShip[id] = 0
		beam_fx(id,0)
		h9vgui_notice_bar(id,"ship.beam","You stay here",0,2.0,150,220,150,-1.0,0.3)
		if(up)
		{
			beam_off()
			say(0,"The way up to %s is called off.",sh[S_NAME])
		}
		return
	}
	if(now < g_BAt[id])
	{
		beam_say(id,sh[S_NAME],g_BAt[id] - now)
		if(up && g_BAt[id] - now <= 10)
			for(new p = 1;p <= MAX_PLAYERS;p++)
				if(p != id && is_user_connected(p))
				{
					h9vgui_center(p,"ship.count",200,160,255,1.2,"Going aboard %s in %d",sh[S_NAME],g_BAt[id] - now)
					beam_fx(p,g_BAt[id] - now)
				}
		return
	}

	g_BShip[id] = 0
	if(up)
	{
		for(new p = 1;p <= MAX_PLAYERS;p++)
			if(is_user_alive(p))
				beam_show(p)
		do_up(id,i,sh)
		return
	}
	h9vgui_center(id,"ship.say",200,160,255,3.0,"Beaming up to %s",sh[S_NAME])
	beam_show(id)
	net_send(id,sh[S_NUM],true,sh[S_NAME])
}

// ---- an exit of an adventure
//
// The players go to another map on foot (msscript's travel.cpp, ARP_H9Travel). A ship in space stays as it is. One that stands in a bay here, with its owner, its crew or
// a guest among those who travel, goes into orbit instead of staying behind: without fuel, fee or stash, with its hold, crates and crew. Whoever may board it goes up by "Return to ship" as from
// any orbit. When the players come back to the map it stood on it comes down into its bay again, if the bay is free and the ship is still this server's. A central ship is let
// go on the next map, so that each of its crew can go up alone; it then stays in orbit until it is flown.
// data\arp_h9_exit.txt has a line for each ship that went up this way: its number, the map, the bay.

new g_XShip[SH_BAYS]                             // the ships that go up now, and the bays they stood in
new g_XBay[SH_BAYS]
new g_XNum

exit_file(out[],len)
{
	get_datadir(out,len)
	add(out,len,"/arp_h9_exit.txt")
}

// The notes, without those of the ships in g_XShip, and with one for each of them when put is set
exit_note(bool:put)
{
	new file[128],line[96],word[3][40],Array:keep = ArrayCreate(96)
	exit_file(file,charsmax(file))
	new f = fopen(file,"rt")
	while(f && fgets(f,line,charsmax(line)))
	{
		trim(line)
		if(parse(line,word[0],39,word[1],39,word[2],39) != 3)
			continue
		new bool:mine
		for(new x;x < g_XNum;x++)
			mine = mine || g_XShip[x] == str_to_num(word[0])
		if(!mine)
			ArrayPushString(keep,line)
	}
	if(f)
		fclose(f)
	for(new x;put && x < g_XNum;x++)
	{
		formatex(line,charsmax(line),"%d %s %d",g_XShip[x],g_Map,g_XBay[x])
		ArrayPushString(keep,line)
	}
	exit_put(file,keep)
}

exit_put(const file[],Array:keep)
{
	new line[96],num = ArraySize(keep),f = num ? fopen(file,"wt") : 0
	if(!num && file_exists(file))
		delete_file(file)
	for(new i;f && i < num;i++)
	{
		ArrayGetString(keep,i,line,charsmax(line))
		fprintf(f,"%s^n",line)
	}
	if(f)
		fclose(f)
	ArrayDestroy(keep)
}

bool:exit_travels(const sh[SHIP])
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id) && g_StKnown[id] && (rights_of(id,sh) & RIGHT_BOARD))
			return true

	return false
}

// Everybody leaves this map. 0: a ship is about to leave, so nobody does
public H9Ships_ExitGo()
{
	if(!g_Up || !g_Placed || g_Space)
		return 1
	if(g_FShip || g_XGo)
		return 0

	g_XGo = true
	g_XNum = 0
	// without a way up from the next map a ship is better off in its bay
	if(!get_pcvar_num(p_On) || get_pcvar_num(p_Return) < 1 || (g_StCentral && !board_own_game() ? false : !travel_on() || !is_map_valid(SH_SPACE)))
		return 1

	for(new i = ArraySize(g_Ships) - 1;i >= 0 && g_XNum < SH_BAYS;i--)
	{
		new sh[SHIP]
		ArrayGetArray(g_Ships,i,sh)
		if(sh[S_STATE] != STATE_DOCKED || sh[S_AWAY] || sh[S_COUNT] || sh[S_LETGO] || !sh[S_ENT] || !equali(sh[S_MAP],g_Map) || !exit_travels(sh))
			continue
		g_XShip[g_XNum] = sh[S_NUM]
		g_XBay[g_XNum++] = sh[S_BAY]
		copy(sh[S_MAP],charsmax(sh[S_MAP]),SH_SPACE)
		sh[S_BAY] = 1
		sh[S_IDLE] = 0
		sh[S_EMPTY] = 0
		// the register puts this server's address in the place of "here"
		if(g_StCentral && !board_own_game())
			orbit_set(sh,"here","this server",1)
		ArraySetArray(g_Ships,i,sh)
		st_begin()
		st_ship(i)
		st_log(sh[S_NUM],"","went into orbit: its people travel on")
		st_commit()
	}
	if(g_XNum)
		exit_note(true)

	return 1
}

// 1: the books have it, 0: not yet, 2: they could not be written
public H9Ships_ExitWrote()
{
	if(!g_XGo)
		return 1
	if(!g_StCentral && g_StOut)
		return 0
	for(new x;x < g_XNum;x++)
	{
		new i = ship_find(g_XShip[x])
		if(i < 0)
			continue
		if(g_StCentral && (ArrayGetCell(g_Ships,i,S_DIRTY) || ArrayGetCell(g_Ships,i,S_SENT)))
			return 0
		if(!g_StCentral && ArrayGetCell(g_Ships,i,S_RESAVE))
			return 2
	}

	return 1
}

// The map does not change after all: each is in its bay, where it has stood all the time
public H9Ships_ExitOff()
{
	if(!g_XGo)
		return

	g_XGo = false
	for(new x;x < g_XNum;x++)
	{
		new i = ship_find(g_XShip[x]),sh[SHIP]
		if(i < 0)
			continue
		ArrayGetArray(g_Ships,i,sh)
		if(!in_space(sh))
			continue
		copy(sh[S_MAP],charsmax(sh[S_MAP]),g_Map)
		sh[S_BAY] = g_XBay[x]
		sh[S_ORBIT][0] = 0
		ArraySetArray(g_Ships,i,sh)
		st_begin()
		st_ship(i)
		st_log(sh[S_NUM],"","stays in its bay: nobody travelled")
		st_commit()
	}
	if(g_XNum)
		exit_note(false)
	g_XNum = 0
}

// This map has begun: what becomes of the ships that went up
exit_after()
{
	new file[128],line[96],word[3][40],sh[SHIP],answer[128],Array:keep = ArrayCreate(96),bool:any
	exit_file(file,charsmax(file))
	new f = fopen(file,"rt")
	while(f && fgets(f,line,charsmax(line)))
	{
		trim(line)
		new i = parse(line,word[0],39,word[1],39,word[2],39) == 3 ? ship_find(str_to_num(word[0])) : -1
		if(i < 0)
			continue
		ArrayGetArray(g_Ships,i,sh)
		// flown, recalled, let go, or its people are in it now: it is as any other
		if(!in_space(sh) || (g_Space && sh[S_NUM] == g_AShip))
			continue
		if(equali(word[1],g_Map))
		{
			new bay = str_to_num(word[2])
			answer[0] = 0
			if(sh[S_KIND] >= 0 && !bay_taken(bay))
				ship_cmd(answer,charsmax(answer),"h9_ship_land %d 0 ^"%s^" %d 1",bay,g_KBsp[sh[S_KIND]],sh[S_NUM])
			if(equal(answer,"ok",2))
			{
				copy(sh[S_MAP],charsmax(sh[S_MAP]),g_Map)
				sh[S_BAY] = bay
				sh[S_ORBIT][0] = 0
				sh[S_ENT] = ship_entity(sh[S_NUM])
				ArraySetArray(g_Ships,i,sh)
				st_begin()
				st_ship(i)
				st_log(sh[S_NUM],"","is in its bay again")
				st_commit()
				continue
			}
		}
		else if(g_StCentral && !board_own_game())
		{
			ArraySetCell(g_Ships,i,1,S_LETGO)
			any = true
			continue
		}
		ArrayPushString(keep,line)
	}
	if(f)
		fclose(f)
	exit_put(file,keep)
	if(any)
		st_central(0)
}

// The map ends. A ship in open space is let go, unless everybody flies on with it: the next of its crew can have it at once
public plugin_end()
{
	if(!g_Up || !g_StCentral || !g_Space || g_FLeft || !board_own_game())
		return

	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		new sh[SHIP]
		ArrayGetArray(g_Ships,i,sh)
		if(in_space(sh) && ship_ours(i) && !sh[S_LETGO])
			ArraySetCell(g_Ships,i,1,S_LETGO)
	}
}

// ---- the relay
//
// A player's own game that has a ship in space is open to havoc9.org's relay (the engine's h9_p2p_host): the crew and the guests come in through it, so his PC needs no
// open port and nobody is told its address. In space nobody else joins (sv_h9_relayonly). On an adventure the game is open as it was made, and the relay stays for the crew.
// It is open too while those who follow the player of this game through a city's gate are expected (H9Ships_Followers), and then while anybody besides him is here.

relay_tick(now)
{
	if(!board_own_game())
		return

	new bool:want,sh[SHIP]
	if(g_StCentral && board_host(1))
		for(new i = ArraySize(g_Ships) - 1;i >= 0 && !want;i--)
		{
			ArrayGetArray(g_Ships,i,sh)
			want = in_space(sh) && ship_ours(i)
		}
	if(!want)
		want = following(now)
	if(!want)
	{
		// the books are known, and the player of this game is in play or there is nothing to wait for
		if(g_Relay && !net_leaves(g_FShip) && (!g_StCentral || board_host(1)))
		{
			g_Relay = false
			g_RelayAt = 0
			server_cmd("h9_p2p_host off")
			relay_only(0)
		}
		return
	}

	relay_only(g_Space ? 1 : 0)
	new up = cvar_exists("_h9p2p_host") ? get_cvar_num("_h9p2p_host") : 0
	if(g_Relay && (!up || up == 3))
		g_RelayAt = min(g_RelayAt,now + 10)
	if(now < g_RelayAt)
		return

	g_RelayAt = now + 30
	if(central_begin("H9Central_Relay"))
	{
		callfunc_push_int(1)
		callfunc_end()
	}
}

// Followers are expected, or came and are here (they came through the relay)
bool:following(now)
{
	if(g_FollowUntil > now)
		return true
	if(!g_Followed)
		return false
	for(new p = 2;p <= MAX_PLAYERS;p++)
		if(is_user_connected(p) && !is_user_bot(p) && !is_user_hltv(p))
			return true
	g_Followed = false
	return false
}

// ARP_H9Central: the claim of the character of the player of this game, or a renew, says that players who follow him through a city's gate
// are expected for that many seconds (h9web arpfollow.js): the relay opens for them now
public H9Ships_Followers(seconds)
{
	if(!board_own_game() || seconds < 1)
		return
	g_FollowUntil = max(g_FollowUntil,get_systime() + min(seconds,600))
	g_Followed = true
	if(!g_Relay)
		g_RelayAt = 0
}

relay_only(value)
{
	if(cvar_exists("sv_h9_relayonly") && get_cvar_num("sv_h9_relayonly") != value)
		set_cvar_num("sv_h9_relayonly",value)
}

bool:only_of(const text[],const signs[])
{
	for(new i;text[i];i++)
	{
		new one[2]
		one[0] = text[i]
		if(!isalnum(text[i]) && contain(signs,one) < 0)
			return false
	}

	return text[0] != 0
}

public H9Ships_Relay(code,const udp[],const flow[],const key[])
{
	if(code != 200 || !only_of(udp,".:-") || !is_str_num(flow) || strlen(key) != 64 || !only_of(key,""))
	{
		if(!g_RelaySaid && code && is_user_connected(1))
		{
			g_RelaySaid = true
			say(1,"HAVOC 9's relay is not running: nobody can join you aboard for now.")
		}
		return
	}

	g_Relay = true
	g_RelayAt = get_systime() + 300
	server_cmd("h9_p2p_host ^"%s^" %s %s",udp,flow,key)
	if(g_RelaySaid && is_user_connected(1))
		say(1,"HAVOC 9's relay is running again: your crew and guests can join you.")
	g_RelaySaid = false
}

// ---------------------------------------------------------------------------------------------------------------------- crafting benches aboard
//
// A crafting bench that its owner or crew with "Hold and crates" sets down on a ship's deck belongs to the ship (docs\ARP_CRAFTING.txt, 1; docs\ARP_SHIPS.txt, 1). This plugin keeps
// it with the ship, as the hold: its place from the ship's origin in g_SBenches, in the table arp_h9_ship_benches, or with the central books in the ship's record ("benches").
// ARP_H9Craft makes it stand, takes the damage and the work, and asks here to set one down, turn it, pack it up or lose it. It stands while the ship rests where it is (in a bay,
// in open space), as the hold does: ship_open_up shows it and ship_cargo_drop takes it away before the ship lifts off, is stashed or leaves. A ship moves only empty or
// without its hold (h9_subbsp.cpp), so a bench never floats.

new Float:g_BenchRetry       // a bench that could not be shown (ARP_H9Craft not ready) is tried again then

bool:craft_begin(const func[])
	return runs("ARP_H9Craft.amxx") && callfunc_begin(func,"ARP_H9Craft.amxx") == 1

// The ship is not this server's any more, or is gone: its benches are forgotten here (the books keep them, or they are lost with it)
benches_drop(num)
{
	for(new b = ArraySize(g_SBenches) - 1;b >= 0;b--)
		if(ArrayGetCell(g_SBenches,b,B_SHIP) == num)
			ArrayDeleteItem(g_SBenches,b)
}

bench_find(num,slot)
{
	for(new b = ArraySize(g_SBenches) - 1;b >= 0;b--)
		if(ArrayGetCell(g_SBenches,b,B_SHIP) == num && ArrayGetCell(g_SBenches,b,B_SLOT) == slot)
			return b

	return -1
}

// The ship stands with its hold open: its benches stand where they were in it
benches_show(num)
{
	new i = ship_find(num)
	if(i < 0 || !ArrayGetCell(g_Ships,i,S_OPEN))
		return
	new ent = ArrayGetCell(g_Ships,i,S_ENT),Float:o[3],be[SBENCH]
	if(!ent || !pev_valid(ent))
		return
	pev(ent,pev_origin,o)
	for(new b,count = ArraySize(g_SBenches);b < count;b++)
	{
		ArrayGetArray(g_SBenches,b,be)
		if(be[B_SHIP] != num || be[B_SHOWN])
			continue
		new shown
		if(craft_begin("H9Craft_ShipShow"))
		{
			callfunc_push_int(num)
			callfunc_push_int(be[B_SLOT])
			callfunc_push_float(o[0] + float(be[B_X]))
			callfunc_push_float(o[1] + float(be[B_Y]))
			callfunc_push_float(o[2] + float(be[B_Z]))
			callfunc_push_int(be[B_YAW])
			callfunc_push_str(be[B_KIND],false)
			callfunc_push_str(be[B_OWNER],false)
			callfunc_push_str(be[B_NAME],false)
			callfunc_push_int(be[B_HP])
			shown = callfunc_end() == 1
		}
		if(shown)
			ArraySetCell(g_SBenches,b,1,B_SHOWN)
		else
			g_BenchRetry = get_gametime() + 10.0
	}
}

// The ship goes: so do its benches, until it rests again
benches_hide(num)
{
	if(craft_begin("H9Craft_ShipHide"))
	{
		callfunc_push_int(num)
		callfunc_end()
	}
	for(new b = ArraySize(g_SBenches) - 1;b >= 0;b--)
		if(ArrayGetCell(g_SBenches,b,B_SHIP) == num)
			ArraySetCell(g_SBenches,b,0,B_SHOWN)
}

// Once a second: a bench that ARP_H9Craft could not show yet (it was not ready, or arp_h9_craft was 0)
benches_tick()
{
	if(!g_BenchRetry || get_gametime() < g_BenchRetry)
		return
	g_BenchRetry = 0.0
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
		if(ship_ours(i) && ArrayGetCell(g_Ships,i,S_OPEN))
			benches_show(ArrayGetCell(g_Ships,i,S_NUM))
}

// The ship whose deck is under this spot, resting in a bay or in open space: its place in memory, -1 none. What is there only while it is docked (the ramp: iuser4 1,
// h9_subbsp.cpp) is no deck: in open space it is not there
ship_under(const Float:at[3])
{
	new Float:from[3],Float:to[3]
	from = at
	to = at
	from[2] += 16.0
	to[2] -= 24.0
	engfunc(EngFunc_TraceLine,from,to,IGNORE_MONSTERS,0,0)
	new hit = get_tr2(0,TR_pHit)
	if(hit < 1 || !pev_valid(hit))
		return -1
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		if(!ship_ours(i) || !ArrayGetCell(g_Ships,i,S_OPEN))
			continue
		new ent = ArrayGetCell(g_Ships,i,S_ENT)
		if(ent && pev_valid(ent) && (hit == ent || (pev(hit,pev_euser4) == ent && pev(hit,pev_iuser4) != 1)))
			return i
	}

	return -1
}

// ARP_H9Craft: whether a bench set down at this spot (the middle of its underside) would stand in a ship. 0: not in one; the ship's number when he may set it down
// there; -1 when he may not, and he was told why. id 0: only which ship, for an admin
public H9Ships_BenchAt(id,Float:x,Float:y,Float:z)
{
	new Float:at[3],sh[SHIP],count
	at[0] = x
	at[1] = y
	at[2] = z
	if(!g_Up || g_Books == BOOKS_WAIT)
		return 0
	new i = ship_under(at)
	if(i < 0)
		return 0
	ArrayGetArray(g_Ships,i,sh)
	if(!id)
		return sh[S_NUM]
	if(!g_StKnown[id] || !(crew_rights(id,sh) & RIGHT_CARGO))
	{
		say(id,"Only the owner of %s, and crew who may use its hold and crates, set a bench down aboard.",sh[S_NAME])
		return -1
	}
	if(sh[S_STATE] != STATE_DOCKED || sh[S_COUNT] || sh[S_AWAY] || pev(sh[S_ENT],pev_iuser2) || net_leaves(sh[S_NUM]))
	{
		say(id,"Not now: %s is about to leave.",sh[S_NAME])
		return -1
	}
	for(new b = ArraySize(g_SBenches) - 1;b >= 0;b--)
		if(ArrayGetCell(g_SBenches,b,B_SHIP) == sh[S_NUM])
			count++
	if(count >= SH_BENCHES)
	{
		say(id,"%s has %d benches aboard: there is no room for another.",sh[S_NAME],SH_BENCHES)
		return -1
	}

	return sh[S_NUM]
}

// He sets the bench down: the item leaves him and the bench joins the ship in one step. Its number in the ship, 0 when it was not done
public H9Ships_BenchPut(id,num,item,const kind[],const owner[],const name[],Float:x,Float:y,Float:z,yaw)
{
	new i = ship_find(num),sh[SHIP],be[SBENCH],Float:o[3],had,slot
	if(i < 0 || id < 1 || id > MAX_PLAYERS || !g_StKnown[id] || !is_user_alive(id) || !ship_ours(i))
		return 0
	ArrayGetArray(g_Ships,i,sh)
	if(!sh[S_OPEN] || !sh[S_ENT] || !pev_valid(sh[S_ENT]) || !(crew_rights(id,sh) & RIGHT_CARGO) || (had = ARP_GetUserItemNum(id,item)) < 1)
		return 0
	for(new s = 1;s <= SH_BENCHES && !slot;s++)
		if(bench_find(num,s) < 0)
			slot = s
	if(!slot)
		return 0

	pev(sh[S_ENT],pev_origin,o)
	be[B_SHIP] = num
	be[B_SLOT] = slot
	copy(be[B_KIND],charsmax(be[B_KIND]),kind)
	copy(be[B_OWNER],charsmax(be[B_OWNER]),owner)
	copy(be[B_NAME],charsmax(be[B_NAME]),name)
	clean_text(be[B_NAME])
	be[B_X] = floatround(x - o[0])
	be[B_Y] = floatround(y - o[1])
	be[B_Z] = floatround(z - o[2])
	be[B_YAW] = yaw
	be[B_HP] = -1
	ArrayPushArray(g_SBenches,be)

	new text[64]
	formatex(text,charsmax(text),"set down a bench (%s) aboard",kind)
	st_begin()
	st_benches(num)
	st_item(id,item,had - 1)
	st_log(num,g_StKey[id],text)
	st_commit()
	ARP_SetUserItemNum(id,item,had - 1)
	central_soon(id)
	benches_show(num)

	return slot
}

// He packs his bench up: it leaves the ship and the item is his again, in one step. 1 when it was done
public H9Ships_BenchTake(id,num,slot,item)
{
	new b = bench_find(num,slot),had,be[SBENCH]
	if(b < 0 || id < 1 || id > MAX_PLAYERS || !g_StKnown[id] || item < 1)
		return 0
	had = ARP_GetUserItemNum(id,item)
	ArrayGetArray(g_SBenches,b,be)
	ArrayDeleteItem(g_SBenches,b)

	new text[64]
	formatex(text,charsmax(text),"packed up a bench (%s)",be[B_KIND])
	st_begin()
	st_benches(num)
	st_item(id,item,had + 1)
	st_log(num,g_StKey[id],text)
	st_commit()
	ARP_SetUserItemNum(id,item,had + 1)
	central_soon(id)

	return 1
}

// ARP_H9Craft: whether he may pack up any bench aboard this ship, whoever set it down: its owner, and crew who may manage the crew. 1 yes
public H9Ships_BenchBoss(id,num)
{
	new i = ship_find(num),sh[SHIP]
	if(i < 0 || id < 1 || id > MAX_PLAYERS || !g_StKnown[id] || !ship_ours(i))
		return 0
	ArrayGetArray(g_Ships,i,sh)

	return crew_rights(id,sh) & RIGHT_CREW ? 1 : 0
}

// A free cell of the ship's hold (not a crate), -1 none
hold_free(num)
{
	for(new cell,cells = box_cells(num,0);cell < cells;cell++)
		if(!cargo_used(num,0,cell))
			return cell

	return -1
}

// The ship's owner, or crew who may manage the crew, packs up somebody else's bench aboard (also one whose owner's character is gone). It leaves the ship and its item
// goes, in the same step: to the bench's owner when he plays on this server and has room; else into a free cell of the ship's hold, where it stays with the ship and its
// owner or crew can take it; else to the one who packed it up. Room nowhere: nothing is done. 1, 2, 3: where it went (both were told); 0: it could not be done; -1: no room
public H9Ships_BenchClear(id,num,slot,item)
{
	new b = bench_find(num,slot),i = ship_find(num),sh[SHIP],be[SBENCH]
	if(b < 0 || i < 0 || id < 1 || id > MAX_PLAYERS || !g_StKnown[id] || !is_user_alive(id) || item < 1 || !ship_ours(i))
		return 0
	ArrayGetArray(g_Ships,i,sh)
	if(!(crew_rights(id,sh) & RIGHT_CREW))
		return 0
	ArrayGetArray(g_SBenches,b,be)

	new owner = player_by_key(be[B_OWNER]),cell = -1,to,had,key[33],whose[40]
	if(owner && owner != id && ARP_InvRoom(owner,item,1) >= 1)
		to = 1
	else if((cell = hold_free(num)) >= 0)
		to = 2
	else if(ARP_InvRoom(id,item,1) >= 1)
		to = 3
	else
	{
		say(id,"There is no room for the bench anywhere: %s, the hold of %s is full and so is your inventory.",owner && owner != id ? "its owner's inventory is full" : "its owner is not on this server",sh[S_NAME])
		return -1
	}
	if(be[B_NAME][0])
		formatex(whose,charsmax(whose),"%s's",be[B_NAME])
	else
		copy(whose,charsmax(whose),"a")
	ArrayDeleteItem(g_SBenches,b)

	new text[96]
	formatex(text,charsmax(text),"packed up %s bench (%s): %s",whose,be[B_KIND],to == 1 ? "back to its owner" : to == 2 ? "into the hold" : "to the one who packed it up")
	ARP_GetItemKey(item,key,charsmax(key))
	st_begin()
	st_benches(num)
	if(to == 2)
	{
		cargo_set(num,0,cell,key,1)
		st_cell(num,0,cell,key,1)
	}
	else
	{
		new p = to == 1 ? owner : id
		had = ARP_GetUserItemNum(p,item)
		st_item(p,item,had + 1)
		ARP_SetUserItemNum(p,item,had + 1)
		central_soon(p)
	}
	st_log(num,g_StKey[id],text)
	st_commit()
	central_soon(id)

	// the hold's window, while the ship stands, shows it at once
	for(new x = ArraySize(g_Boxes) - 1;x >= 0 && to == 2;x--)
	{
		new ent = ArrayGetCell(g_Boxes,x)
		if(pev_valid(ent) && pev(ent,pev_iuser2) == num && pev(ent,pev_iuser3) == 0)
			ARP_BoxSet(ent,cell,item,1)
	}

	new name[33]
	get_user_name(id,name,charsmax(name))
	say(id,"You packed up %s bench aboard %s: %s.",whose,sh[S_NAME],to == 1 ? "it is back in its owner's inventory" : to == 2 ? "it is in the ship's hold" : "it is in your inventory (no room with its owner or in the hold)")
	if(owner && owner != id)
		say(owner,"%s packed up your bench aboard %s: %s.",name,sh[S_NAME],to == 1 ? "it is in your inventory" : to == 2 ? "it is in the ship's hold" : "it is in their inventory")

	return to
}

public H9Ships_BenchTurn(num,slot,yaw)
{
	new b = bench_find(num,slot)
	if(b < 0)
		return 0
	ArraySetCell(g_SBenches,b,yaw,B_YAW)
	st_begin()
	st_benches(num)
	st_commit()

	return 1
}

// Destroyed for good, or an admin took it away: gone from the ship, with nothing given back
public H9Ships_BenchGone(num,slot,const why[])
{
	new b = bench_find(num,slot)
	if(b < 0)
		return 0
	ArrayDeleteItem(g_SBenches,b)
	st_begin()
	st_benches(num)
	st_log(num,"",why)
	st_commit()

	return 1
}

// Its health as the ship goes, kept while this map runs
public H9Ships_BenchHp(num,slot,hp)
{
	new b = bench_find(num,slot)
	if(b >= 0)
		ArraySetCell(g_SBenches,b,hp,B_HP)
}

// From the central books: a bench aboard the ship that comes in (H9Ships_In). owner: "c<character>"
public H9Ships_InBench(slot,const kind[],const owner[],const name[],x,y,z,yaw)
{
	if(!g_InNum || !g_InOurs || slot < 1 || slot > SH_BENCHES || bench_find(g_InNum,slot) >= 0)
		return
	new be[SBENCH]
	be[B_SHIP] = g_InNum
	be[B_SLOT] = slot
	copy(be[B_KIND],charsmax(be[B_KIND]),kind)
	if(owner[0])
		formatex(be[B_OWNER],charsmax(be[B_OWNER]),"H9:%s",owner)
	copy(be[B_NAME],charsmax(be[B_NAME]),name)
	clean_text(be[B_NAME])
	be[B_X] = x
	be[B_Y] = y
	be[B_Z] = z
	be[B_YAW] = yaw
	be[B_HP] = -1
	ArrayPushArray(g_SBenches,be)
}

// The benches as the commit has them: [[slot, kind, owner, name, x, y, z, yaw]], owner "c<character>" (ARP's key without "H9:") or ""
benches_json(num)
{
	new be[SBENCH],bool:first = true
	j_raw(",^"benches^":[")
	for(new b,count = ArraySize(g_SBenches);b < count;b++)
	{
		ArrayGetArray(g_SBenches,b,be)
		if(be[B_SHIP] != num)
			continue
		j_raw("%s[%d,",first ? "" : ",",be[B_SLOT])
		j_str(be[B_KIND])
		j_raw(",")
		if(equal(be[B_OWNER],"H9:",3))
			j_str(be[B_OWNER][3])
		else
			j_str("")
		j_raw(",")
		j_str(be[B_NAME])
		j_raw(",%d,%d,%d,%d]",be[B_X],be[B_Y],be[B_Z],be[B_YAW])
		first = false
	}
	j_raw("]")
}

// ---------------------------------------------------------------------------------------------------------------------- guests
//
// A pass to come aboard and to use the hold, for GUEST_SECONDS. With the central books havoc9.org keeps it for the HAVOC 9 account, and a guest can come from anywhere: the
// invite is shown on the server he plays on, and the ship is in the game's own menu. With this server's own books the passes are in data\arp_h9_guests.txt, over a map change.

guests_path(out[],len)
{
	get_datadir(out,len)
	add(out,len,"/arp_h9_guests.txt")
}

guests_read()
{
	new path[128],line[160],word[4][40]
	guests_path(path,charsmax(path))
	new f = fopen(path,"rt")
	if(!f)
		return

	while(fgets(f,line,charsmax(line)))
	{
		new u[GUEST]
		trim(line)
		for(new i;i < sizeof(word);i++)
			word[i][0] = 0
		parse(line,word[0],39,word[1],39,word[2],39,word[3],39)
		u[U_SHIP] = str_to_num(word[0])
		u[U_UNTIL] = str_to_num(word[1])
		copy(u[U_MEMBER],charsmax(u[U_MEMBER]),word[2])
		copy(u[U_NAME],charsmax(u[U_NAME]),word[3])
		if(u[U_SHIP] > 0 && u[U_MEMBER][0] && u[U_UNTIL] > get_systime())
			ArrayPushArray(g_Guests,u)
	}
	fclose(f)
}

guests_write()
{
	new path[128],u[GUEST]
	if(g_StCentral || g_Books != BOOKS_LOCAL)
		return

	guests_path(path,charsmax(path))
	new f = fopen(path,"wt")
	if(!f)
		return
	for(new i,num = ArraySize(g_Guests);i < num;i++)
	{
		ArrayGetArray(g_Guests,i,u)
		replace_string(u[U_NAME],charsmax(u[U_NAME]),"^"","'")
		fprintf(f,"%d %d ^"%s^" ^"%s^"^n",u[U_SHIP],u[U_UNTIL],u[U_MEMBER],u[U_NAME])
	}
	fclose(f)
}

guests_old()
{
	for(new i = ArraySize(g_Guests) - 1;i >= 0;i--)
		if(ArrayGetCell(g_Guests,i,U_UNTIL) <= get_systime())
			ArrayDeleteItem(g_Guests,i)
}

guests_drop(num)
{
	new bool:any
	for(new i = ArraySize(g_Guests) - 1;i >= 0;i--)
		if(ArrayGetCell(g_Guests,i,U_SHIP) == num)
		{
			ArrayDeleteItem(g_Guests,i)
			any = true
		}
	if(any)
		guests_write()
}

guest_find(num,const member[])
{
	new u[GUEST]
	for(new i = ArraySize(g_Guests) - 1;i >= 0;i--)
	{
		ArrayGetArray(g_Guests,i,u)
		if(u[U_SHIP] == num && equali(u[U_MEMBER],member))
			return i
	}

	return -1
}

bool:guest_has(id,num)
{
	new u[GUEST]
	for(new i = ArraySize(g_Guests) - 1;i >= 0;i--)
	{
		if(ArrayGetCell(g_Guests,i,U_SHIP) != num)
			continue
		ArrayGetArray(g_Guests,i,u)
		if(u[U_UNTIL] > get_systime() && same_person(id,u[U_MEMBER]))
			return true
	}

	return false
}

guest_put(num,const member[],const name[],seconds)
{
	new u[GUEST],i = guest_find(num,member)
	u[U_SHIP] = num
	u[U_UNTIL] = get_systime() + seconds
	copy(u[U_MEMBER],charsmax(u[U_MEMBER]),member)
	copy(u[U_NAME],charsmax(u[U_NAME]),name)
	clean_text(u[U_NAME])
	if(i >= 0)
		ArraySetArray(g_Guests,i,u)
	else
		ArrayPushArray(g_Guests,u)
	guests_write()
}

// The central books give the guests of a ship
public H9Ships_Guests(num)
{
	if(g_StCentral)
		guests_drop(num)
}

public H9Ships_InGuest(num,const member[],const name[],seconds)
{
	if(g_StCentral && ship_any(num) >= 0)
		guest_put(num,member,name,seconds)
}

public H9Ships_InSpace()
	return g_Space ? 1 : 0

// who: a player here; 0: the account he typed
guest_invite(id,who,const text[])
{
	new sh[SHIP],i = menu_ship_of(id,sh),name[32]
	if(i < 0 || !may(id,sh,RIGHT_CREW))
		return
	if(who && rights_of(who,sh))
	{
		say(id,"That one may come aboard already.")
		return
	}

	if(!g_StCentral)
	{
		who_name(who,name,charsmax(name))
		guest_local(id,g_StKey[who],name)
	}
	else if(central_begin("H9Central_Invite"))
	{
		callfunc_push_int(id)
		callfunc_push_int(sh[S_NUM])
		callfunc_push_int(who)
		callfunc_push_str(text,false)
		callfunc_end()
	}
}

guest_local(id,const key[],const name[])
{
	new sh[SHIP],i = menu_ship_of(id,sh),text[96]
	if(i < 0 || !may(id,sh,RIGHT_CREW))
		return
	new who = player_by_key(key)
	if(equali(key,sh[S_OWNER]) || (who && crew_rights(who,sh)))
	{
		say(id,"That one may come aboard already.")
		return
	}

	guest_put(sh[S_NUM],key,name,GUEST_SECONDS)
	formatex(text,charsmax(text),"invited %s",key)
	st_begin()
	st_log(sh[S_NUM],g_StKey[id],text)
	st_commit()
	guest_said(id,sh,key,name)
}

guest_said(id,const sh[SHIP],const member[],const name[])
{
	new by[32],who = player_by_key(member)
	who_name(id,by,charsmax(by))
	say(id,"%s may come aboard %s and use its hold for %d hours.",name,sh[S_NAME],GUEST_SECONDS / 3600)
	if(who && who != id)
		invite_show(who,sh[S_NUM],sh[S_NAME],by)
	if(g_MShip[id] == sh[S_NUM] && is_user_alive(id))
		list_open(id,L_GUESTS)
}

// havoc9.org's answer to an invite
public H9Ships_Invited(id,num,code,const err[],const member[],const name[],seconds)
{
	new i = ship_find(num),sh[SHIP]
	if(!g_StCentral)
		return
	if(code == 200 && i >= 0)
	{
		ArrayGetArray(g_Ships,i,sh)
		guest_put(num,member,name,seconds)
	}
	if(id < 1 || id > MAX_PLAYERS || !g_StKnown[id] || i < 0)
		return

	if(code == 200)
		guest_said(id,sh,member,name)
	else if(equal(err,"not_found"))
		say(id,"There is no HAVOC 9 account of that name.")
	else if(equal(err,"too_many"))
		say(id,"%s has as many guests as it can take.",sh[S_NAME])
	else if(equal(err,"yourself"))
		say(id,"That is you.")
	else if(equal(err,"unverified") || equal(err,"not_an_account"))
		say(id,"That player has no proven HAVOC 9 account here.")
	else
		say(id,"HAVOC 9's register does not answer. Try again.")
}

// The guest list's rows take a pass back at once: "Remove <name>'s guest pass". A guest who is aboard is told and stays; only the door no longer opens for him.
guest_off(id,const member[])
{
	new sh[SHIP],u[GUEST],i = menu_ship_of(id,sh)
	if(i < 0 || !may(id,sh,RIGHT_CREW))
		return
	new g = guest_find(sh[S_NUM],member)
	if(g >= 0)
	{
		ArrayGetArray(g_Guests,g,u)
		ArrayDeleteItem(g_Guests,g)
		guests_write()
		uninvite_central(id,sh[S_NUM],u[U_MEMBER])
		guest_log(id,sh[S_NUM],u[U_MEMBER])
		say(id,"%s's guest pass for %s is taken back.",u[U_NAME],sh[S_NAME])
		guest_told(id,sh,u[U_MEMBER])
	}
	list_open(id,L_GUESTS)
}

// havoc9.org forgets the pass, or (member "all") every pass of the ship, on every server
uninvite_central(id,num,const member[])
{
	if(!g_StCentral || !central_begin("H9Central_Uninvite"))
		return
	callfunc_push_int(id)
	callfunc_push_int(num)
	callfunc_push_str(member,false)
	callfunc_end()
}

guest_log(id,num,const member[])
{
	new text[96]
	formatex(text,charsmax(text),"took back the guest pass of %s",member)
	st_begin()
	st_log(num,g_StKey[id],text)
	st_commit()
}

// The one whose pass was taken back, if he plays here
guest_told(id,const sh[SHIP],const member[])
{
	new who = player_by_key(member),Float:lo[3],Float:hi[3]
	if(!who || who == id || !is_user_connected(who))
		return
	if(sh[S_ENT] && pev_valid(sh[S_ENT]) && is_user_alive(who))
	{
		pev(sh[S_ENT],pev_absmin,lo)
		pev(sh[S_ENT],pev_absmax,hi)
		if(inside(who,lo,hi))
		{
			say(who,"Your guest pass for %s was taken back. You may stay aboard, but its door no longer opens for you from outside.",sh[S_NAME])
			return
		}
	}
	say(who,"Your guest pass for %s was taken back.",sh[S_NAME])
}

menu_guests_off(id)
{
	new sh[SHIP],i = menu_ship_of(id,sh),count
	if(i < 0 || !may(id,sh,RIGHT_CREW))
		return
	guests_old()
	for(new g = ArraySize(g_Guests) - 1;g >= 0;g--)
		if(ArrayGetCell(g_Guests,g,U_SHIP) == sh[S_NUM])
			count++

	menu_begin(id,"Remove every guest pass")
	menu_line("%s: %d guest pass%s.",sh[S_NAME],count,count == 1 ? "" : "es")
	menu_line("Every one of them is taken back, on every server. Who is aboard may stay.")
	menu_gap()
	menu_row(id,count || g_StCentral ? A_GUESTS_OFF_YES : A_NONE,0,"Yes, remove every guest pass")
	menu_row(id,A_GUESTS,0,"No, back to the guests")
	menu_show(id,"arpship.guestsoff")
}

do_guests_off(id)
{
	new sh[SHIP],u[GUEST],i = menu_ship_of(id,sh),count
	if(i < 0 || !may(id,sh,RIGHT_CREW))
		return
	for(new g = ArraySize(g_Guests) - 1;g >= 0;g--)
	{
		if(ArrayGetCell(g_Guests,g,U_SHIP) != sh[S_NUM])
			continue
		ArrayGetArray(g_Guests,g,u)
		ArrayDeleteItem(g_Guests,g)
		guest_told(id,sh,u[U_MEMBER])
		count++
	}
	guests_write()
	// with the central books also the passes this server has not heard of yet
	uninvite_central(id,sh[S_NUM],"all")
	guest_log(id,sh[S_NUM],"everybody")
	say(id,count == 1 ? "The guest pass for %s is taken back." : "Every guest pass for %s is taken back (%d).",sh[S_NAME],count)
	list_open(id,L_GUESTS)
}

// ---- the one who is invited

// The ship stands here: its door opens for him. Else he is asked whether he wants to go there
invite_show(id,num,const name[],const by[])
{
	new i = ship_find(num),sh[SHIP]
	if(i >= 0)
		ArrayGetArray(g_Ships,i,sh)
	if(i >= 0 && ship_ours(i) && sh[S_ENT] && pev_valid(sh[S_ENT]))
	{
		if(g_Space)
			say(id,"%s invites you aboard %s: you may use its hold.",by,sh[S_NAME])
		else
			say(id,"%s invites you aboard %s, in Bay %d: its door opens for you, and you may use its hold.",by,sh[S_NAME],sh[S_BAY])
		return
	}
	if(!g_StCentral)
	{
		say(id,"%s invites you aboard %s.",by,name)
		return
	}

	copy(g_IName[id],charsmax(g_IName[]),name)
	copy(g_IBy[id],charsmax(g_IBy[]),by)
	clean_text(g_IName[id])
	clean_text(g_IBy[id])
	g_IShip[id] = num
	g_IEnd[id] = get_systime() + 120
	say(id,"%s invites you aboard %s. It is also in the main menu: Multiplayer, Board your ship.",g_IBy[id],g_IName[id])
}

// From ARP_H9Central: the invite was made on another server, or by the name of his account
public H9Ships_Invite(id,num,const name[],const by[])
{
	new i = ship_find(num)
	if(!g_StCentral || id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return
	if(i >= 0 && ship_ours(i) && guest_has(id,num))
		return   // he was told when it was made here
	invite_show(id,num,name,by)
}

// Asked when he lives and has no other menu open
invite_tick(now)
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!g_IShip[id])
			continue
		if(now >= g_IEnd[id] || !is_user_connected(id))
		{
			g_IShip[id] = 0
			continue
		}
		new menu,keys
		get_user_menu(id,menu,keys)
		if(g_Alive[id] < 3 || menu > 0 || !g_StKnown[id])
			continue

		new num = g_IShip[id]
		g_IShip[id] = 0
		menu_begin(id,"Invitation")
		menu_line("%s invites you aboard %s.",g_IBy[id],g_IName[id])
		menu_line("You leave this server and go to the ship.")
		menu_gap()
		menu_row(id,A_JOIN,num,"Join")
		menu_row(id,A_EXIT,0,"No")
		menu_show(id,"arpship.invite")
	}
}

do_join(id,num)
{
	say(id,"Your game looks for the way to %s.",g_IName[id])
	net_send(id,num,true,g_IName[id])
}
