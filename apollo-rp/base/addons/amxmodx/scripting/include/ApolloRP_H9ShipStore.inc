/*
 * ApolloRP_H9ShipStore.inc -- H9: where the player ships are kept (ARP_H9Ships.sma, docs\ARP_SHIPS.txt).
 *
 * This file and ApolloRP_H9Store.inc are the only ones that know the ships are rows in this server's SQLite database. ARP_H9Ships calls their functions and nothing
 * else of SQL. With g_StCentral the same calls only mark what changed, and ARP_H9Central fetches the ships from ARP_H9Ships (the last part of that plugin).
 *
 *   st_ships()                at map start, waiting for the answer: opens the database and makes the tables
 *   st_load()                 reads every ship and its crew into memory
 *   Between st_begin and st_commit (ApolloRP_H9Store.inc):
 *       st_ship(i)            the ship as memory has it now
 *       st_deed(num,ship,valid), st_deed_void(num)   a deed's number; every saved copy of a void one is deleted
 *       st_crew(...), st_crew_off(...), st_crew_clear(...)
 *       st_cell(...), st_box_clear(...)   a cell of the hold or a crate
 *       st_benches(ship)      the crafting benches aboard (ARP_H9Craft's), as memory has them
 *       st_log(...)           a line of the ships' log
 *   st_person(id)             remembers a player's key, account and name, so that he can be named as crew while he is away
 *   st_find(...)              looks such a name up; the plugin's StFound gets the answer
 */

#if defined _ApolloRP_H9ShipStore_included
	#endinput
#endif

#define _ApolloRP_H9ShipStore_included

#define ST_WHO "ships"
#define ST_CENTRAL
#include <ApolloRP_H9Store>

enum _:SHIP
{
	S_NUM,                   // its number: never used again
	S_KINDNAME[24],          // the section of ships.ini
	S_NAME[32],
	S_OWNER[40],             // the character key of the person named on the deed, or acct:<n> for an account not seen here yet
	S_OWNERNAME[32],
	S_DEED,                  // the number of the valid deed
	S_STATE,
	S_MAP[32],               // where it is docked
	S_BAY,
	S_FUEL,
	S_DUE,                   // when a recalled ship is stashed (unix time)
	S_PRICE,                 // what was paid for it
	S_EMPTY,                 // since when a docked ship has nobody aboard (unix time, 0: somebody is)
	S_LAW,                   // LAW_*
	// not stored
	S_KIND,                  // the kind's place in ships.ini, -1 when the file no longer has it
	S_ITEM,                  // the item of the valid deed
	S_ENT,                   // the ship on this map
	S_IDLE,                  // since when its owner is away and nobody is aboard (unix time, 0: not so)
	S_COUNT,                 // a countdown that runs: when it ends (unix time, 0: none)
	S_WHY,                   // what happens then (WHY_*)
	S_ASKER,                 // the user id of the player who asked for it
	S_PAD,                   // the bay a landing waits for
	S_OPEN,                  // it stands in its bay, with its hold and its fuel port made
	S_PORT,                  // the fuel port's entity
	S_TERM,                  // the cockpit terminal's
	S_RESAVE,                // a commit with it failed
	S_EMPTYDB,               // S_EMPTY as the books have it
	S_CHANGED,               // when S_EMPTY last changed
	S_WAIT,                  // its place in the line for a bay (0: it does not wait)
	S_WPORT,                 // the port it waits at
	S_NOTE,                  // what its asker was told last: -1 nobody's ship is empty, else the number of the ship that was warned
	S_ROOM,                  // when it is stashed to make room (unix time, 0: it is not)
	S_ROOMFOR,               // the ship it makes room for
	S_ROOMSAID,              // the seconds left at the last warning
	S_ROOMPASS,              // the last round of room_tick that needed the warning
	// the central books
	S_REV,                   // its revision, as this server knows it
	S_DIRTY,                 // changed since it was sent
	S_SENT,                  // the commit it was last sent with, until that is answered
	S_LETGO,                 // this server lets it go: 1 with the next commit, 2 sent
	S_GIVE,                  // another server asked for it: it is let go once it is stashed
	S_CALLED,                // its crew was told that somebody needs a pickup: not again before then (unix time)
	S_USED,                  // when somebody last had its papers open (unix time)
	S_SKIP,                  // the database refused it: not sent before then (unix time)
	S_AWAY,                  // it is docked at another server
	S_CREDIT,                // what its absent owner gets for it
	S_WHAT[160],             // who did what, for the central log
	S_SEEN,                  // it was in the last list of the ships this server has
	S_CLAIM,                 // its owner is dead for good: until then its crew can claim it (unix time, 0: not so)
	S_CLAIMIN,               // the same, from the list that is coming in
	S_ORBIT[32],             // in open space, over that server: its address
	S_ONAME[32],             // and its name
	S_OHERE,                 // it is this one
	S_WOVER,                 // in open space it waits over a place it cannot land at (OVER_* of ARP_H9Ships), 0: it does not
	S_WCOURSE,               // or it is under way there (COURSE_*), 0: it is not
	S_WUNTIL,                // when that cruise ends (unix time)
	S_WPAID,                 // the fuel of that trip is paid
	S_WTO[32],               // the map, or the server's address
	S_WNAME[40],             // and its name
	// STATE_FAR only
	S_FSTATE,                // its state there
	S_FHELD,                 // another server has it
	S_FNAME[32]              // that server's name, or the one's it is docked at
}

enum
{
	STATE_STASHED = 0,
	STATE_DOCKED,
	STATE_RECALLED,          // docked at S_MAP, S_BAY until S_DUE
	STATE_FAR = 5,           // not stored: a central ship that this server does not have. Its name, owner and crew are known, and nothing of it can be changed here.
	STATE_GONE = 9           // scuttled: the row stays, so that its number is never given again
}

#define LAW_FITTED 1         // a smuggler's transponder is installed
#define LAW_QUIET  2         // it is switched on: only the crew is told of landings and departures
#define LAW_HELD   4         // the police have it: it stays stashed until the fee is paid

// A crafting bench set down aboard (ARP_H9Craft shows it; docs\ARP_CRAFTING.txt, 1): where it stands, from the ship's origin. Ships are never turned, so its yaw is the map's.
enum _:SBENCH
{
	B_SHIP,
	B_SLOT,                  // 1 to SH_BENCHES, its own in the ship
	B_KIND[16],              // the word of its kind in crafting.ini
	B_OWNER[40],             // ARP's key of the character who set it down, "" for nobody's
	B_NAME[32],
	B_X,
	B_Y,
	B_Z,
	B_YAW,
	// not stored
	B_HP,                    // tenths of a percent of its health, while this map runs (-1: whole)
	B_SHOWN                  // ARP_H9Craft has it standing
}

#define SH_BENCHES 8         // benches aboard one ship

enum _:CREW
{
	C_SHIP,
	C_MEMBER[40],            // a character key or authid, or acct:<n>
	C_NAME[32],
	C_RIGHTS
}

new Array:g_Ships            // SHIP
new Array:g_Crew             // CREW
new Array:g_SBenches         // SBENCH
new g_NextShip = 1
new g_NextDeed = 1
new g_TIds[] = "arp_ids"
new g_Tag[8]                 // three letters of this database, part of every deed's name: characters travel between servers, these ships do not

new const g_StTables[][] =
{
	"CREATE TABLE IF NOT EXISTS arp_h9_ships (id INTEGER PRIMARY KEY,kind TEXT NOT NULL,name TEXT NOT NULL,ownerkey TEXT NOT NULL,ownername TEXT NOT NULL,deed INTEGER NOT NULL,state INTEGER NOT NULL,map TEXT NOT NULL,bay INTEGER NOT NULL,fuel INTEGER NOT NULL,due INTEGER NOT NULL,price INTEGER NOT NULL,empty INTEGER NOT NULL,updated INTEGER NOT NULL)",
	"CREATE TABLE IF NOT EXISTS arp_h9_ship_deeds (num INTEGER PRIMARY KEY,ship INTEGER NOT NULL,valid INTEGER NOT NULL)",
	"CREATE TABLE IF NOT EXISTS arp_h9_ship_crew (ship INTEGER NOT NULL,member TEXT NOT NULL,name TEXT NOT NULL,rights INTEGER NOT NULL,PRIMARY KEY(ship,member))",
	"CREATE TABLE IF NOT EXISTS arp_h9_ship_cargo (ship INTEGER NOT NULL,box INTEGER NOT NULL,cell INTEGER NOT NULL,item TEXT NOT NULL,num INTEGER NOT NULL,PRIMARY KEY(ship,box,cell))",
	"CREATE TABLE IF NOT EXISTS arp_h9_ship_people (authid TEXT PRIMARY KEY,acct INTEGER NOT NULL,acctname TEXT NOT NULL,name TEXT NOT NULL)",
	"CREATE TABLE IF NOT EXISTS arp_h9_ship_meta (name TEXT PRIMARY KEY,value TEXT NOT NULL)",
	"CREATE TABLE IF NOT EXISTS arp_h9_ship_log (at INTEGER NOT NULL,ship INTEGER NOT NULL,who TEXT NOT NULL,what TEXT NOT NULL)",
	"CREATE TABLE IF NOT EXISTS arp_h9_ship_law (ship INTEGER PRIMARY KEY,bits INTEGER NOT NULL)",
	"CREATE TABLE IF NOT EXISTS arp_h9_ship_benches (ship INTEGER NOT NULL,slot INTEGER NOT NULL,kind TEXT NOT NULL,owner TEXT NOT NULL,name TEXT NOT NULL,x INTEGER NOT NULL,y INTEGER NOT NULL,z INTEGER NOT NULL,yaw INTEGER NOT NULL,PRIMARY KEY(ship,slot))"
}

// The database and its tables. False: there are no ships on this server (g_StErr says why).
stock bool:st_ships(&Handle:conn)
{
	if(!st_open(conn))
		return false

	for(new t;t < sizeof(g_StTables);t++)
	{
		new Handle:q = st_now(conn,g_StTables[t])
		if(q == Empty_Handle)
		{
			SQL_FreeHandle(conn)
			conn = Empty_Handle
			return false
		}
		SQL_FreeHandle(q)
	}

	return true
}

// Every ship that is not gone and its crew, and the next numbers. False: the read failed, and nothing may be written.
stock bool:st_load(Handle:conn)
{
	new Handle:q = st_now(conn,"SELECT id,kind,name,ownerkey,ownername,deed,state,map,bay,fuel,due,price,empty,IFNULL((SELECT bits FROM arp_h9_ship_law WHERE ship=id),0) FROM arp_h9_ships ORDER BY id")
	if(q == Empty_Handle)
		return false

	while(SQL_MoreResults(q))
	{
		new sh[SHIP]
		sh[S_NUM] = SQL_ReadResult(q,0)
		SQL_ReadResult(q,1,sh[S_KINDNAME],charsmax(sh[S_KINDNAME]))
		SQL_ReadResult(q,2,sh[S_NAME],charsmax(sh[S_NAME]))
		SQL_ReadResult(q,3,sh[S_OWNER],charsmax(sh[S_OWNER]))
		SQL_ReadResult(q,4,sh[S_OWNERNAME],charsmax(sh[S_OWNERNAME]))
		sh[S_DEED] = SQL_ReadResult(q,5)
		sh[S_STATE] = SQL_ReadResult(q,6)
		SQL_ReadResult(q,7,sh[S_MAP],charsmax(sh[S_MAP]))
		sh[S_BAY] = SQL_ReadResult(q,8)
		sh[S_FUEL] = SQL_ReadResult(q,9)
		sh[S_DUE] = SQL_ReadResult(q,10)
		sh[S_PRICE] = SQL_ReadResult(q,11)
		sh[S_EMPTY] = SQL_ReadResult(q,12)
		sh[S_EMPTYDB] = sh[S_EMPTY]
		sh[S_LAW] = SQL_ReadResult(q,13)
		sh[S_KIND] = -1

		g_NextShip = max(g_NextShip,sh[S_NUM] + 1)
		if(sh[S_STATE] != STATE_GONE)
			ArrayPushArray(g_Ships,sh)

		SQL_NextRow(q)
	}
	SQL_FreeHandle(q)

	q = st_now(conn,"SELECT value FROM arp_h9_ship_meta WHERE name='tag'")
	if(q == Empty_Handle)
		return false
	if(SQL_MoreResults(q))
		SQL_ReadResult(q,0,g_Tag,charsmax(g_Tag))
	SQL_FreeHandle(q)
	if(!g_Tag[0])
	{
		new query[96]
		new const letters[] = "ABCDEFGHJKLMNPQRSTUVWXYZ"
		for(new i;i < 3;i++)
			g_Tag[i] = letters[random_num(0,23)]
		formatex(query,charsmax(query),"INSERT INTO arp_h9_ship_meta (name,value) VALUES ('tag','%s')",g_Tag)
		q = st_now(conn,query)
		if(q == Empty_Handle)
			return false
		SQL_FreeHandle(q)
	}

	q = st_now(conn,"SELECT MAX(num) FROM arp_h9_ship_deeds")
	if(q == Empty_Handle)
		return false
	if(SQL_MoreResults(q) && !SQL_IsNull(q,0))
		g_NextDeed = SQL_ReadResult(q,0) + 1
	SQL_FreeHandle(q)

	q = st_now(conn,"SELECT ship,slot,kind,owner,name,x,y,z,yaw FROM arp_h9_ship_benches ORDER BY ship,slot")
	if(q == Empty_Handle)
		return false
	while(SQL_MoreResults(q))
	{
		new be[SBENCH]
		be[B_SHIP] = SQL_ReadResult(q,0)
		be[B_SLOT] = SQL_ReadResult(q,1)
		SQL_ReadResult(q,2,be[B_KIND],charsmax(be[B_KIND]))
		SQL_ReadResult(q,3,be[B_OWNER],charsmax(be[B_OWNER]))
		SQL_ReadResult(q,4,be[B_NAME],charsmax(be[B_NAME]))
		be[B_X] = SQL_ReadResult(q,5)
		be[B_Y] = SQL_ReadResult(q,6)
		be[B_Z] = SQL_ReadResult(q,7)
		be[B_YAW] = SQL_ReadResult(q,8)
		be[B_HP] = -1
		ArrayPushArray(g_SBenches,be)
		SQL_NextRow(q)
	}
	SQL_FreeHandle(q)

	q = st_now(conn,"SELECT ship,member,name,rights FROM arp_h9_ship_crew ORDER BY ship,name")
	if(q == Empty_Handle)
		return false
	while(SQL_MoreResults(q))
	{
		new cr[CREW]
		cr[C_SHIP] = SQL_ReadResult(q,0)
		SQL_ReadResult(q,1,cr[C_MEMBER],charsmax(cr[C_MEMBER]))
		SQL_ReadResult(q,2,cr[C_NAME],charsmax(cr[C_NAME]))
		cr[C_RIGHTS] = SQL_ReadResult(q,3)
		ArrayPushArray(g_Crew,cr)
		SQL_NextRow(q)
	}
	SQL_FreeHandle(q)

	return true
}

// ---------------------------------------------------------------------------------------------------------------------- one change

// A change with this ship failed, and sh_retry writes it whole; or, with the central books, it changed and is sent
stock st_mark(num)
{
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
		if(ArrayGetCell(g_Ships,i,S_NUM) == num)
			ArraySetCell(g_Ships,i,1,g_StCentral ? S_DIRTY : S_RESAVE)
}

stock st_ship(i)
{
	new sh[SHIP],kind[52],name[68],owner[84],ownername[68],map[68]
	ArrayGetArray(g_Ships,i,sh)
	st_quote(kind,charsmax(kind),sh[S_KINDNAME])
	st_quote(name,charsmax(name),sh[S_NAME])
	st_quote(owner,charsmax(owner),sh[S_OWNER])
	st_quote(ownername,charsmax(ownername),sh[S_OWNERNAME])
	st_quote(map,charsmax(map),sh[S_MAP])

	ArraySetCell(g_Ships,i,sh[S_EMPTY],S_EMPTYDB)
	st_touch(sh[S_NUM])
	st_add("INSERT OR REPLACE INTO arp_h9_ships (id,kind,name,ownerkey,ownername,deed,state,map,bay,fuel,due,price,empty,updated) VALUES (%d,'%s','%s','%s','%s',%d,%d,'%s',%d,%d,%d,%d,%d,%d);",
		sh[S_NUM],kind,name,owner,ownername,sh[S_DEED],sh[S_STATE],map,sh[S_BAY],sh[S_FUEL],sh[S_DUE],sh[S_PRICE],sh[S_EMPTY],get_systime())
	if(sh[S_LAW])
		st_add("INSERT OR REPLACE INTO arp_h9_ship_law (ship,bits) VALUES (%d,%d);",sh[S_NUM],sh[S_LAW])
	else
		st_add("DELETE FROM arp_h9_ship_law WHERE ship=%d;",sh[S_NUM])
}

stock st_deed(num,ship,valid)
	st_add("INSERT OR REPLACE INTO arp_h9_ship_deeds (num,ship,valid) VALUES (%d,%d,%d);",num,ship,valid)

// The copies of a deed that players and holds have in the database go. item is its name.
stock st_deed_void(num,const item[])
{
	st_add("UPDATE arp_h9_ship_deeds SET valid=0 WHERE num=%d;",num)
	st_add("DELETE FROM %s WHERE authidname LIKE '%%|%s';",g_TItems,item)
	st_add("DELETE FROM arp_h9_ship_cargo WHERE item='%s';",item)
}

stock st_crew(const cr[CREW])
{
	new member[84],name[68]
	st_quote(member,charsmax(member),cr[C_MEMBER])
	st_quote(name,charsmax(name),cr[C_NAME])

	st_touch(cr[C_SHIP])
	st_add("INSERT OR REPLACE INTO arp_h9_ship_crew (ship,member,name,rights) VALUES (%d,'%s','%s',%d);",cr[C_SHIP],member,name,cr[C_RIGHTS])
}

stock st_crew_off(ship,const who[])
{
	new member[84]
	st_quote(member,charsmax(member),who)

	st_touch(ship)
	st_add("DELETE FROM arp_h9_ship_crew WHERE ship=%d AND member='%s';",ship,member)
}

stock st_crew_clear(ship)
{
	st_touch(ship)
	st_add("DELETE FROM arp_h9_ship_crew WHERE ship=%d;",ship)
}

stock st_cell(ship,box,cell,const item[],num)
{
	new name[68]
	st_touch(ship)
	if(num < 1)
	{
		st_add("DELETE FROM arp_h9_ship_cargo WHERE ship=%d AND box=%d AND cell=%d;",ship,box,cell)
		return
	}

	st_quote(name,charsmax(name),item)
	st_add("INSERT OR REPLACE INTO arp_h9_ship_cargo (ship,box,cell,item,num) VALUES (%d,%d,%d,'%s',%d);",ship,box,cell,name,num)
}

// The cells of one container, or of all of a ship's (box -1). below: only cells under that number.
stock st_box_clear(ship,box,below)
{
	st_touch(ship)
	if(box < 0)
		st_add("DELETE FROM arp_h9_ship_cargo WHERE ship=%d AND cell<%d;",ship,below)
	else
		st_add("DELETE FROM arp_h9_ship_cargo WHERE ship=%d AND box=%d AND cell<%d;",ship,box,below)
}

// The benches aboard a ship, written whole
stock st_benches(ship)
{
	new be[SBENCH],kind[36],owner[84],name[68]
	st_touch(ship)
	st_add("DELETE FROM arp_h9_ship_benches WHERE ship=%d;",ship)
	for(new i,num = ArraySize(g_SBenches);i < num;i++)
	{
		if(ArrayGetCell(g_SBenches,i,B_SHIP) != ship)
			continue
		ArrayGetArray(g_SBenches,i,be)
		st_quote(kind,charsmax(kind),be[B_KIND])
		st_quote(owner,charsmax(owner),be[B_OWNER])
		st_quote(name,charsmax(name),be[B_NAME])
		st_add("INSERT INTO arp_h9_ship_benches (ship,slot,kind,owner,name,x,y,z,yaw) VALUES (%d,%d,'%s','%s','%s',%d,%d,%d,%d);",ship,be[B_SLOT],kind,owner,name,be[B_X],be[B_Y],be[B_Z],be[B_YAW])
	}
}

stock st_log(ship,const who[],const what[])
{
	if(g_StCentral)
	{
		st_note(ship,who,what)
		return
	}

	new name[84],text[260]
	st_quote(name,charsmax(name),who)
	st_quote(text,charsmax(text),what)
	st_add("INSERT INTO arp_h9_ship_log (at,ship,who,what) VALUES (%d,%d,'%s','%s');",get_systime(),ship,name,text)
}

// The same line for the central log: it goes with the ship
stock st_note(ship,const who[],const what[])
{
	for(new i = ArraySize(g_Ships) - 1;i >= 0;i--)
	{
		if(ArrayGetCell(g_Ships,i,S_NUM) != ship)
			continue

		new sh[SHIP],len
		ArrayGetArray(g_Ships,i,sh)
		len = strlen(sh[S_WHAT])
		formatex(sh[S_WHAT][len],charsmax(sh[S_WHAT]) - len,"%s%s%s%s",len ? "; " : "",who,who[0] ? " " : "",what)
		ArraySetArray(g_Ships,i,sh)
	}
}

// ---------------------------------------------------------------------------------------------------------------------- names

stock st_person(id,acct,const acctname[])
{
	if(g_StCentral || !g_StKnown[id])
		return

	new key[72],an[132],raw[32],name[68],query[420]
	st_quote(key,charsmax(key),g_StKey[id])
	st_quote(an,charsmax(an),acctname)
	get_user_name(id,raw,31)
	st_quote(name,charsmax(name),raw)

	formatex(query,charsmax(query),"INSERT OR REPLACE INTO arp_h9_ship_people (authid,acct,acctname,name) VALUES ('%s',%d,'%s','%s')",key,acct,an,name)
	SQL_ThreadQuery(g_Sql,"StIgnore",query)
}

public StIgnore(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,data,size,queuetime

	if(failstate != TQUERY_SUCCESS || errnum)
		log_amx("[ARP] ships: a query failed: %s",error)
}

// Somebody by his key, his authid (with or without ID_), his account's number or its name. The answer comes to StFound (the plugin's) with data as given here:
// the rows are key, name.
stock st_find(const text[],const data[],size)
{
	new who[132],query[900]
	st_quote(who,charsmax(who),text)

	new acct = is_str_num(text) && strlen(text) < 10 ? str_to_num(text) : 0
	new len = formatex(query,charsmax(query),"SELECT authid,name FROM arp_h9_ship_people WHERE authid='%s' COLLATE NOCASE OR authid='ID_%s' COLLATE NOCASE OR acctname='%s' COLLATE NOCASE",who,who,who)
	if(acct)
		len += formatex(query[len],charsmax(query) - len," OR acct=%d UNION SELECT authid,'' FROM %s WHERE acct=%d AND id=(SELECT MIN(id) FROM %s WHERE acct=%d)",acct,g_TIds,acct,g_TIds,acct)
	formatex(query[len],charsmax(query) - len," ORDER BY 2 DESC LIMIT 2")

	SQL_ThreadQuery(g_Sql,"StFound",query,data,size)
}
