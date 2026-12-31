// H9 Strategy: a person's round meets soldiers, mutants, zone defenders, vehicles and players where he saw them (h9_unlag.cpp; st_unlag).
#pragma once

void H9Unlag_Init();  // GameDLLInit
void H9Unlag_Frame(); // StartFrame
void H9Unlag_Sent(const edict_t* viewer, const edict_t* e, int index, const float* origin, const float* angles, float animtime); // AddToFullPack: what a person's game is told
void H9Unlag_CmdStart(CBasePlayer* p, const struct usercmd_s* cmd); // what his game's last picture showed

float H9Unlag_Said(CBasePlayer* p); // that moment, as his last command has it
float H9Unlag_Clock(bool packet = false); // the server's at the start of this frame, or in its packets; 0: not kept on this map

// While one of these lives, those near the round's way stand where `shooter` saw them. They are put back when it goes, whatever way the function
// is left: keep it round the trace alone, nothing may think or be hurt meanwhile. Does nothing for a bot, off a Strategy map or with st_unlag 0.
class H9Unlag
{
public:
	H9Unlag(CBasePlayer* shooter, const Vector& src, const Vector& end, bool blow = false); // blow: with a blade or a fist (h9_melee_unlag)
	~H9Unlag();
	H9Unlag(const H9Unlag&) = delete;
	H9Unlag& operator=(const H9Unlag&) = delete;

private:
	enum { MOST = 32 };
	struct Moved
	{
		edict_t* e;
		Vector origin, angles;
	};
	Moved m_moved[MOST];
	int m_n = 0;
};
