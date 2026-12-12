// ---- H9 rarity sheen: the engine's part ---------------------------------------------------------------------------------------------
// h9_sheen.h is the outline; the message and the timing are h9_sheen_calc.h. Here: the cvar, the state and the entity's mark.

#include "hud.h"
#include "cl_util.h"
#include "cl_entity.h"
#include "pm_shared.h" // OBS_IN_EYE
#include "h9_sheen.h"
#include "h9_sheen_calc.h"

namespace
{
h9sheen::State s_state;
cvar_t* s_cvSheen = nullptr;
bool s_bInited = false;

// what the entity had in the two fields before the mark
float s_savedF = 0;
float s_savedV[3] = {0, 0, 0};
} // namespace

void H9Sheen_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_cvSheen = CVAR_CREATE("cl_h9_rarity_sheen", "1", FCVAR_ARCHIVE); // a rolled weapon's brief pass of light in its grade's colour, now and then (0 none, up to 3 stronger)
	s_state.Clear();
}

void H9Sheen_VidInit()
{
	s_state.Clear();
}

bool H9Sheen_Message(const void* buf, int size)
{
	return h9sheen::Decode((const unsigned char*)buf, size, s_state);
}

int H9Sheen_ViewPlayer()
{
	if (g_iUser1 == OBS_IN_EYE && g_iUser2 > 0)
		return g_iUser2;
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	return local != nullptr ? local->index : 0;
}

bool H9Sheen_Begin(cl_entity_t* ent, int player, double time)
{
	if (ent == nullptr || s_cvSheen == nullptr)
		return false;
	const float scale = s_cvSheen->value > 3.0f ? 3.0f : s_cvSheen->value;
	const int tier = s_state.Tier(player);
	float strength, pos;
	if (!h9sheen::PassAt(tier, s_state.Wear(player), time, player, scale, strength, pos))
		return false;
	const h9sheen::Rgb c = s_state.Colour(tier);
	s_savedF = ent->curstate.fuser4;
	for (int i = 0; i < 3; i++)
		s_savedV[i] = ent->curstate.vuser4[i];
	ent->curstate.fuser4 = h9sheen::MAGIC;
	ent->curstate.vuser4[0] = (float)((c.r << 16) | (c.g << 8) | c.b);
	ent->curstate.vuser4[1] = strength;
	ent->curstate.vuser4[2] = pos;
	return true;
}

void H9Sheen_End(cl_entity_t* ent)
{
	if (ent == nullptr)
		return;
	ent->curstate.fuser4 = s_savedF;
	for (int i = 0; i < 3; i++)
		ent->curstate.vuser4[i] = s_savedV[i];
}
