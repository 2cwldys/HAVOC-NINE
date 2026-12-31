// Players of one map who neither see, touch nor hear each other, by pev->groupinfo (h9_instance.cpp)
#pragma once

struct playermove_s;
class CBaseEntity;

// This bit is no group: whoever has it is by himself, however many have it. The other bits are 30 groups at once
#define H9INST_ALONE (1 << 30)

void H9Instance_Init();						 // GiveFnptrsToDll
void H9Instance_Acts(const edict_t* player); // CmdStart; nullptr at CmdEnd
void H9Instance_Frame(); // StartFrame
bool H9Instance_Passes(const edict_t* player); // he walks through the others of his instance: his katana rests (h9_blade.h)
bool H9Instance_Apart(const entvars_t* a, const entvars_t* b);
void H9Instance_Commands();					 // GameDLLInit
bool H9Instance_Watches(const entvars_t* who); // he looks on at a duel: nothing counts down for him, and firing brings him nowhere
// A door is open only for the instance of who opened it; the others see and hear it shut
void H9Instance_Opens(const entvars_t* door, CBaseEntity* who); // before it moves
void H9Instance_Shut(const entvars_t* door);
bool H9Instance_DoorFor(const edict_t* door, const edict_t* who, float* origin, float* angles); // true: shut for him, and where it is then
void H9Instance_Leave(int player);			 // the slot is empty again

// For as long as it lives, what happens is this entity's doing
class H9Actor
{
public:
	explicit H9Actor(const edict_t* who);
	~H9Actor();

private:
	int m_before;
	edict_t* m_player;
};

// Around PM_Move: the walker's footsteps
class H9Steps
{
public:
	H9Steps(playermove_s* pm, bool server);
	~H9Steps();

private:
	playermove_s* m_pm;
	void (*m_was)(int, const char*, float, float, int, int);
};
