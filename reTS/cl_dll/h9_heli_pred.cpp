// ---- H9 Strategy: the pilot's client-side prediction of his helicopter (client.dll item 220) ------------------------------------------
// h9_heli_pred.h is the outline; dlls/h9_heli_move.h is the flight, the predictor and the wire with no engine (tested by
// dlls/tests/heli_test.cpp). It is the ground vehicles' way (h9_vehicle_pred.cpp), with one thing more on each command: beside its
// tag (usercmd_t::impact_position[0]) it carries where the pilot looks (impact_position[1]: the view's yaw as a whole number), since
// the nose follows his look and both ends must step the very same number. The helicopter meets the map and its brushes only, as on
// the server.

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "pm_defs.h"
#include "usercmd.h"
#include "in_buttons.h"
#include "parsemsg.h"
#include "h9_heli_move.h"
#include "h9_heli_pred.h"
#include "h9_vehicle_pred.h" // H9VehPred_Others: the vehicles it meets hull against hull (client.dll item 260)

#include <string.h>

namespace
{
using namespace h9veh;

static_assert(BTN_JUMP == IN_JUMP && h9heli::BTN_DUCK == IN_DUCK && BTN_FORWARD == IN_FORWARD && BTN_BACK == IN_BACK &&
	BTN_MOVELEFT == IN_MOVELEFT && BTN_MOVERIGHT == IN_MOVERIGHT, "h9_heli_move.h's buttons are in_buttons.h's");

const float LIVE_FOR = 0.3f; // seconds after its last step the prediction still counts as running

cvar_t* s_cvPredict; // cl_h9_veh_predict, the ground vehicles' own (h9_vehicle_pred.cpp makes it)
cvar_t* s_cvChase;
bool s_bInited;
bool s_bPilot;
int s_iType = TYPE_HELI; // the one he flies: a gunship has its own Spec
int s_iEnt;
h9heli::Predictor s_pred;
float s_flLastRun = -1;

bool On()
{
	if (!s_cvPredict)
		s_cvPredict = gEngfuncs.pfnGetCvarPointer("cl_h9_veh_predict");
	return s_bPilot && (!s_cvPredict || s_cvPredict->value != 0);
}

// the map and Strategy's buildings, frames and barricades (boxes with an st_ model that is no vehicle's), as the server's flight meets
// them (h9_heli_server.h CH9HeliWorld; client.dll item 263)
int LeaveOutAllButMapAndBuildings(physent_t* pe)
{
	if (pe->info == s_iEnt)
		return 1;
	if (pe->solid == SOLID_BSP)
		return 0;
	if (pe->player || pe->solid == SOLID_NOT || strncmp(pe->name, "models/h9/strategy/st_", 22) != 0)
		return 1;
	return H9VehPred_IsVehicle(pe) || H9VehPred_IsFootprinted(pe) ? 1 : 0; // those two: hull against hull (Others)
}

struct PmWorld : World
{
	playermove_t* pm;
	explicit PmWorld(playermove_t* p) : pm(p) {}
	static void Take(pmtrace_t* in, const V3& to, Trace& tr)
	{
		tr = Trace();
		if (!in)
		{
			tr.end = to;
			return;
		}
		tr.fraction = in->fraction;
		tr.startSolid = in->startsolid != 0;
		tr.allSolid = in->allsolid != 0;
		tr.end = Make(in->endpos[0], in->endpos[1], in->endpos[2]);
		tr.normal = Make(in->plane.normal[0], in->plane.normal[1], in->plane.normal[2]);
		tr.ent = in->ent;
	}
	void Line(const V3& from, const V3& to, bool things, Trace& tr) override
	{
		float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
		Take(pm->PM_TraceLineEx(a, b, PM_TRACELINE_PHYSENTSONLY, 2, LeaveOutAllButMapAndBuildings), to, tr);
	}
	void Box(const V3& from, const V3& to, Trace& tr) override
	{
		float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
		Take(pm->PM_TraceLineEx(a, b, PM_TRACELINE_PHYSENTSONLY, 3, LeaveOutAllButMapAndBuildings), to, tr); // hull 3: the large one, a 64 unit cube
	}
	int Others(const V3& at, float reach, Other* out, int max) override { return H9VehPred_Others(pm, s_iEnt, at, reach, out, max); } // client.dll item 260
};

int MsgState(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	h9heli::Wire w;
	w.tag = READ_SHORT();
	w.flags = READ_BYTE();
	for (float& f : w.f)
		f = READ_FLOAT();
	w.ceiling = READ_SHORT();
	w.load = READ_BYTE();
	for (int& f : w.fence)
		f = READ_SHORT();
	if (!s_bPilot || !READ_OK())
		return 1;
	h9heli::Body b;
	h9heli::Env env;
	h9heli::Unpack(w, b, env);
	s_pred.Server(w.tag >= 1 && w.tag <= TAG_MAX ? w.tag : 0, b, env);
	return 1;
}

} // namespace

void H9HeliPred_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_cvChase = CVAR_CREATE("cl_h9_heli_chase", "1", FCVAR_ARCHIVE); // Strategy's helicopter: 1 the view from behind it, 0 from the seat's eye (R in a seat)
	gEngfuncs.pfnHookUserMsg("H9HeliSt", MsgState);
}

bool H9HeliPred_IsAir(int type)
{
	return type > TYPE_NONE && type < TYPE_COUNT && TypeOf(type).drive == DRIVE_AIR;
}

bool H9HeliPred_Chase() { return !s_cvChase || s_cvChase->value != 0; }

void H9HeliPred_ToggleChase()
{
	if (s_cvChase)
		gEngfuncs.Cvar_SetValue("cl_h9_heli_chase", s_cvChase->value != 0 ? 0.0f : 1.0f);
}

void H9HeliPred_Seat(int ent, int type, bool pilot)
{
	pilot = pilot && H9HeliPred_IsAir(type);
	const bool same = pilot && s_bPilot && ent == s_iEnt;
	s_bPilot = pilot;
	if (pilot)
		s_iType = type;
	s_iEnt = ent;
	if (!same)
	{
		s_pred.Reset();
		s_flLastRun = -1;
	}
}

bool H9HeliPred_CreateMove(struct usercmd_s* cmd)
{
	if (!cmd || !s_bPilot)
		return false;
	// the look goes with every command of a pilot's, predicted or not: the server flies by it
	float view[3];
	gEngfuncs.GetViewAngles(view);
	cmd->impact_position[1] = h9heli::LookToCmd(h9heli::LookOfYaw(view[1]));
	if (On())
		cmd->impact_position[0] = TagToCmd(s_pred.NextTag());
	return true;
}

bool H9HeliPred_PlayerMove(struct playermove_s* ppmove)
{
	if (!ppmove || ppmove->server || !s_bPilot)
		return false;
	if (!On())
		return true;
	PmWorld world(ppmove);
	const h9heli::Spec& s = h9heli::SpecOf(s_iType);
	const int tag = ppmove->runfuncs ? TagOfCmd(ppmove->cmd.impact_position[0]) : 0;
	if (!tag || ppmove->dead)
	{
		s_pred.Reconcile(s, world);
		return true;
	}
	const bool was = s_pred.Based();
	s_pred.Run(s, world, tag, ppmove->cmd.msec, ppmove->cmd.buttons, h9heli::LookOfCmd(ppmove->cmd.impact_position[1]));
	s_pred.Ease(ppmove->cmd.msec * 0.001f);
	if (s_pred.Based())
		s_flLastRun = gEngfuncs.GetClientTime();
	if (!was && s_pred.Based())
		gEngfuncs.Con_DPrintf("h9 helicopter: predicting entity %d\n", s_iEnt);
	return true;
}

bool H9HeliPred_Pose(int ent, float origin[3], float angles[3], float* speed)
{
	if (!On() || ent != s_iEnt || !s_pred.Based())
		return false;
	const float now = gEngfuncs.GetClientTime();
	if (s_flLastRun < 0 || now < s_flLastRun - 1.0f || now > s_flLastRun + LIVE_FOR)
		return false; // the engine is not predicting: it is drawn as anyone else's
	const h9heli::Shown s = s_pred.Show();
	origin[0] = s.origin.x;
	origin[1] = s.origin.y;
	origin[2] = s.origin.z;
	angles[0] = s.pitch;
	angles[1] = s.yaw;
	angles[2] = s.roll;
	if (speed)
		*speed = s.speed;
	return true;
}

bool H9HeliPred_Debug(int* waiting, int* corrections, float* error)
{
	if (!On() || !s_pred.Based())
		return false;
	const h9heli::Shown s = s_pred.Show();
	*waiting = s_pred.Waiting();
	*corrections = s_pred.Corrections();
	*error = Len(Sub(s.origin, s_pred.Now().origin));
	return true;
}
