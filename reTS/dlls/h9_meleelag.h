// H9: a blow that would hurt a person waits until his game has shown it to him, and what he did against it by then counts (h9_meleelag.cpp;
// h9_melee_unlag). The rule is common/h9_meleelag.h.
#pragma once

class CBasePlayer;
class CBaseEntity;

struct H9Blow
{
	enum Kind { KATANA, KNIFE, FIST, LUNGE } kind;
	float dmg;
	Vector dir;
	int bits;       // LUNGE: the damage's
	int lunge;      // LUNGE: 0 a kick's or a punch's, 1 a knife's, 2 a katana's
	bool disarm, knock; // FIST
	float speed;    // FIST, LUNGE: how fast the striker was
};

void H9MeleeLag_Init();        // GameDLLInit
void H9MeleeLag_MapStart();    // ServerActivate
void H9MeleeLag_Frame();       // StartFrame
void H9MeleeLag_CmdEnd(CBasePlayer* p); // after everything his command did
bool H9MeleeLag_Here();        // h9_melee_unlag, on this map now
float H9MeleeLag_Most();       // h9_melee_unlag_max
float H9MeleeLag_Lead(CBasePlayer* p); // how long before this moment the picture was that he acts by, 0 for a bot or where that does not count

// `by` strikes `to`, whom nothing kept it from so far. True: the blow is kept, and does later what it does; for the striker it has landed.
bool H9MeleeLag_Waits(CBasePlayer* by, CBaseEntity* to, const H9Blow& blow, const TraceResult& tr);

// What a blow does to a player it got through to
void H9Lunge_Hits(CBasePlayer* by, CBasePlayer* to, const H9Blow& blow, TraceResult& tr); // ts_stunt.cpp
