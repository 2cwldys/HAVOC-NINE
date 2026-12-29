// ---- H9 Strategy: rounds that strike and rounds that pass ----------------------------------------------------------------------------------------
// h9_stimpact.h is the outline. Called by ev_ts.cpp (EV_TSBulletHit) and h9_watersounds.cpp (H9Snd_ShotPath) for every round, whoever fires it.

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "cl_entity.h"
#include "com_model.h"
#include "event_api.h"

#include "h9_stimpact.h"
#include "h9_stimpact_calc.h"
#include "h9_strategy_hud.h" // H9Strategy_OnMap

#include <string.h>

static cvar_t* s_cv;
static float s_flSnap;

void H9Imp_Init()
{
	s_cv = CVAR_CREATE("cl_h9_st_impacts", "1", FCVAR_ARCHIVE); // Strategy: rounds sound like what they strike, spark on machines, and snap past; 0 as TS
	s_flSnap = 0;
}

bool H9Imp_On() { return s_cv && s_cv->value != 0 && H9Strategy_OnMap(); }

char H9Imp_Thing(int ent, bool& rings)
{
	const cl_entity_t* e = ent > gEngfuncs.GetMaxClients() ? gEngfuncs.GetEntityByIndex(ent) : nullptr;
	rings = false;
	return e && e->model ? h9imp::ModelOf(e->model->name, rings) : 0;
}

bool H9Imp_Strike(const float* at, char material, int pitch)
{
	char file[48];
	float volume;
	const bool on = h9imp::Pick(material, gEngfuncs.pfnRandomLong(0, 99), file, sizeof(file), volume);
	gEngfuncs.pEventAPI->EV_PlaySound(0, (float*)at, CHAN_STATIC, file, volume, ATTN_NORM, 0, pitch + gEngfuncs.pfnRandomLong(-6, 6));
	return on;
}

void H9Imp_Snap(const float* at, float miss, float from)
{
	const float volume = h9imp::Snap(miss, from), now = gEngfuncs.GetClientTime();
	if (volume <= 0 || !H9Imp_On() || (now >= s_flSnap && now < s_flSnap + 0.06f))
		return;
	s_flSnap = now;
	char file[32];
	snprintf(file, sizeof(file), "h9/imp/snap%d.wav", gEngfuncs.pfnRandomLong(1, 3));
	gEngfuncs.pEventAPI->EV_PlaySound(0, (float*)at, CHAN_STATIC, file, volume, ATTN_NORM, 0, gEngfuncs.pfnRandomLong(94, 108));
}
