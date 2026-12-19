// ---- H9 Strategy: the driver's client-side prediction of his vehicle ---------------------------------------------------------------
// h9_vehicle_pred.h is the outline; dlls/h9_vehicle_move.h is the movement, the predictor and the wire with no engine (tested by
// dlls/tests/vehicle_move_test.cpp). Here: each command the driver makes carries a tag (usercmd_t::impact_position[0]); the engine's
// own prediction runs every new command through HUD_PlayerMove, where his vehicle is stepped by it at once with pmove's traces (the
// map, its brushes, the other vehicles and props as the last packet had them; men on foot stop nothing, as on the server); the server
// answers with the body it had after a tagged command (H9VehSt), and where that is not what was predicted for that command the later
// ones are stepped again from the server's body, the difference eased out of what is shown.
// The player himself is not moved here: in a seat he sends no movement and the server holds him at the vehicle.

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "pm_defs.h"
#include "usercmd.h"
#include "in_buttons.h"
#include "parsemsg.h"
#include "h9_vehicle_move.h"
#include "h9_vehicle_pred.h"
#include "h9_heli_pred.h" // a helicopter (DRIVE_AIR) takes these entry points over: its own flight and predictor (client.dll item 220)

#include <string.h>

namespace
{
using namespace h9veh;

static_assert(BTN_JUMP == IN_JUMP && BTN_FORWARD == IN_FORWARD && BTN_BACK == IN_BACK && BTN_MOVELEFT == IN_MOVELEFT && BTN_MOVERIGHT == IN_MOVERIGHT,
	"h9_vehicle_move.h's buttons are in_buttons.h's");

const float LIVE_FOR = 0.3f; // seconds after its last step the prediction still counts as running (else the vehicle is drawn as anyone's)

cvar_t* s_cvPredict;
bool s_bInited;
bool s_bDriver;     // the server has him in a driver's seat
int s_iEnt, s_iType;
Predictor s_pred;
float s_flLastRun = -1;

bool On() { return s_bDriver && s_cvPredict && s_cvPredict->value != 0; }

// pmove's traces. The filters are plain functions: the vehicle they leave out is s_iEnt.
int LeaveOutThings(physent_t* pe)
{
	// his own vehicle (where the last packet had it), and men on foot: players and monsters stop no vehicle (the server pushes
	// them aside or runs them over, h9_vehicle.cpp)
	return (pe->info == s_iEnt || pe->player != 0 || pe->movetype == MOVETYPE_STEP) ? 1 : 0;
}
int LeaveOutAllButMap(physent_t* pe)
{
	return (pe->info == s_iEnt || pe->solid != SOLID_BSP) ? 1 : 0; // the ground is the map and its brushes
}

struct PmWorld : World
{
	playermove_t* pm;
	explicit PmWorld(playermove_t* p) : pm(p) {}
	void Take(pmtrace_t* in, const V3& to, Trace& tr)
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
		Take(pm->PM_TraceLineEx(a, b, PM_TRACELINE_PHYSENTSONLY, 2, things ? LeaveOutThings : LeaveOutAllButMap), to, tr);
	}
	void Box(const V3& from, const V3& to, Trace& tr) override
	{
		float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
		Take(pm->PM_TraceLineEx(a, b, PM_TRACELINE_PHYSENTSONLY, 3, LeaveOutThings), to, tr); // hull 3: the large one, a 64 unit cube
	}
};

int MsgState(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	Wire w;
	w.tag = READ_SHORT();
	w.flags = READ_BYTE();
	w.x = READ_FLOAT();
	w.y = READ_FLOAT();
	w.z = READ_FLOAT();
	w.yaw = READ_FLOAT();
	w.speed = READ_FLOAT();
	w.pitch = READ_SHORT();
	w.roll = READ_SHORT();
	w.toPitch = READ_SHORT();
	w.toRoll = READ_SHORT();
	w.steer = READ_SHORT();
	w.fall = READ_SHORT();
	for (int& g : w.ground)
		g = READ_SHORT();
	w.top = READ_SHORT();
	if (!s_bDriver || !READ_OK())
		return 1;
	Body b;
	float top;
	bool deployed;
	bool stalled = false;
	Unpack(w, b, top, deployed, &stalled);
	s_pred.Server(w.tag >= 1 && w.tag <= TAG_MAX ? w.tag : 0, b, top, deployed, stalled); // the engine out (8.9.2): no drive
	return 1;
}

} // namespace

void H9VehPred_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	H9HeliPred_Init(); // H9HeliSt, cl_h9_heli_chase
	s_cvPredict = CVAR_CREATE("cl_h9_veh_predict", "1", FCVAR_ARCHIVE); // Strategy's vehicles: 1 the driver's own vehicle moves at once on his screen (predicted), 0 it waits for the server
	gEngfuncs.pfnHookUserMsg("H9VehSt", MsgState);
}

void H9VehPred_Seat(int ent, int type, bool driver)
{
	H9HeliPred_Seat(ent, type, driver); // a helicopter's pilot: h9_heli_pred.cpp predicts it, nothing here does
	driver = driver && !H9HeliPred_IsAir(type);
	const bool same = driver && s_bDriver && ent == s_iEnt && type == s_iType;
	s_bDriver = driver && type > TYPE_NONE && type < TYPE_COUNT;
	s_iEnt = ent;
	s_iType = type;
	if (!same)
	{
		s_pred.Reset();
		s_flLastRun = -1;
	}
}

void H9VehPred_CreateMove(struct usercmd_s* cmd)
{
	if (H9HeliPred_CreateMove(cmd))
		return; // a helicopter's pilot: the tag and his look
	if (!cmd || !On())
		return;
	cmd->impact_position[0] = TagToCmd(s_pred.NextTag());
}

void H9VehPred_PlayerMove(struct playermove_s* ppmove)
{
	if (H9HeliPred_PlayerMove(ppmove))
		return; // a helicopter's pilot: his helicopter is stepped by this command
	if (!ppmove || ppmove->server || !On())
		return;
	PmWorld world(ppmove);
	const Type& t = TypeOf(s_iType);
	const int tag = ppmove->runfuncs ? TagOfCmd(ppmove->cmd.impact_position[0]) : 0;
	if (!tag || ppmove->dead)
	{
		s_pred.Reconcile(t, world); // a command run again by the engine: only the server's word, if one came
		return;
	}
	const bool was = s_pred.Based();
	s_pred.Run(t, world, tag, ppmove->cmd.msec, ppmove->cmd.buttons);
	s_pred.Ease(ppmove->cmd.msec * 0.001f);
	if (s_pred.Based())
		s_flLastRun = gEngfuncs.GetClientTime();
	if (!was && s_pred.Based())
		gEngfuncs.Con_DPrintf("h9 vehicle: predicting entity %d (%s)\n", s_iEnt, t.title);
}

bool H9VehPred_Pose(int ent, float origin[3], float angles[3], float* steer, float* speed)
{
	if (H9HeliPred_Pose(ent, origin, angles, speed))
	{
		if (steer)
			*steer = 0; // a helicopter, where its pilot's client predicts it
		return true;
	}
	if (!On() || ent != s_iEnt || !s_pred.Based())
		return false;
	const float now = gEngfuncs.GetClientTime();
	if (s_flLastRun < 0 || now < s_flLastRun - 1.0f || now > s_flLastRun + LIVE_FOR)
		return false; // the engine is not predicting (cl_nopred, a pause, a demo): the vehicle is drawn as anyone else's
	const Shown s = s_pred.Show();
	origin[0] = s.origin.x;
	origin[1] = s.origin.y;
	origin[2] = s.origin.z;
	angles[0] = s.pitch;
	angles[1] = s.yaw;
	angles[2] = s.roll;
	if (steer)
		*steer = s.steer;
	if (speed)
		*speed = s.speed;
	return true;
}

bool H9VehPred_Debug(int* waiting, int* corrections, float* error)
{
	if (H9HeliPred_Debug(waiting, corrections, error))
		return true; // a helicopter's
	if (!On() || !s_pred.Based())
		return false;
	const Shown s = s_pred.Show();
	*waiting = s_pred.Waiting();
	*corrections = s_pred.Corrections();
	*error = Len(Sub(s.origin, s_pred.Now().origin));
	return true;
}
