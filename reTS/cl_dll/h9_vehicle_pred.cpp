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
#include "cl_entity.h"
#include "com_model.h"
#include "h9_vehicle_move.h"
#include "h9_vehicle_pred.h"
#include "h9_vehicle_view.h" // H9Veh_AimToCmd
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

// A physent's vehicle: its type by its model's name (as pmove keeps it, cut to its name's size), TYPE_NONE for none; `wreck` when
// it is the type's wreck model.
int VehicleOfPhysent(const physent_t* pe, bool* wreck)
{
	static char s_names[TYPE_COUNT][2][sizeof(pe->name)];
	static bool s_made;
	if (!s_made)
	{
		s_made = true;
		for (int i = TYPE_NONE + 1; i < TYPE_COUNT; i++)
			for (int k = 0; k < 2; k++)
			{
				const char* name = k ? TypeOf(i).wreck : TypeOf(i).model;
				strncpy(s_names[i][k], name ? name : "", sizeof(pe->name) - 1);
				s_names[i][k][sizeof(pe->name) - 1] = 0;
			}
	}
	if (pe->player || strncmp(pe->name, "models/h9/strategy/st_", 22) != 0)
		return TYPE_NONE;
	for (int i = TYPE_NONE + 1; i < TYPE_COUNT; i++)
		for (int k = 0; k < 2; k++)
			if (s_names[i][k][0] && strcmp(pe->name, s_names[i][k]) == 0)
			{
				if (wreck)
					*wreck = k == 1;
				return i;
			}
	return TYPE_NONE;
}

// A physent that is a Strategy building, frame or barricade with its footprint (the server sends it in the entity's startpos: half
// its length, half its width, its height; dlls/client.cpp AddToFullPack). False: none.
bool FootprintOf(const physent_t* pe, float foot[3])
{
	if (pe->player || pe->solid == SOLID_NOT || strncmp(pe->name, "models/h9/strategy/st_", 22) != 0)
		return false;
	cl_entity_t* e = gEngfuncs.GetEntityByIndex(pe->info);
	if (!e || !(e->curstate.startpos[0] > 0 && e->curstate.startpos[1] > 0 && e->curstate.startpos[2] != 0))
		return false;
	for (int i = 0; i < 3; i++)
		foot[i] = fabsf(e->curstate.startpos[i]); // (the height below 0: MarkedBags)
	return true;
}

// A physent that is an enemy sentry his vehicle runs over (the server marks it: h9_vehicle_move.h SENTRY_MARK; client.dll item 341).
bool MarkedSentry(const physent_t* pe)
{
	if (pe->player || pe->solid == SOLID_NOT || strncmp(pe->name, "models/tsm_turret", 17) != 0)
		return false;
	cl_entity_t* e = gEngfuncs.GetEntityByIndex(pe->info);
	return e && e->curstate.startpos[0] < SENTRY_MARK * 0.5f && e->curstate.startpos[1] < SENTRY_MARK * 0.5f && e->curstate.startpos[2] < SENTRY_MARK * 0.5f;
}
// An enemy sandbag line his tank runs over (h9_vehicle_move.h FootprintMarked)
bool MarkedBags(const physent_t* pe, float foot[3])
{
	if (!FootprintOf(pe, foot))
		return false;
	const cl_entity_t* e = gEngfuncs.GetEntityByIndex(pe->info);
	const float raw[3] = {e->curstate.startpos[0], e->curstate.startpos[1], e->curstate.startpos[2]};
	return FootprintMarked(raw);
}
int s_passed[8]; // the sentries this step goes through (PmWorld::PassSentry), as physents' info
int s_nPassed = 0;

// pmove's traces. The filters are plain functions: the vehicle they leave out is s_iEnt.
int LeaveOutThings(physent_t* pe)
{
	// his own vehicle (where the last packet had it), and men on foot: players and monsters stop no vehicle (the server pushes
	// them aside or runs them over, h9_vehicle.cpp); nor any other vehicle or wreck: those are met hull against hull (Others),
	// as the server meets them (mp.dll change 140, client.dll item 260)
	// nor a building met by its footprint (client.dll item 264)
	for (int i = 0; i < s_nPassed; i++)
		if (pe->info == s_passed[i])
			return 1;
	float foot[3];
	return (pe->info == s_iEnt || pe->player != 0 || pe->movetype == MOVETYPE_STEP || VehicleOfPhysent(pe, nullptr) != TYPE_NONE || FootprintOf(pe, foot)) ? 1 : 0;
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
	int Others(const V3& at, float reach, Other* out, int max) override { return H9VehPred_Others(pm, s_iEnt, at, reach, out, max); }
	// enemy sentries, run over as the server's step does it (h9_vehicle_move.h SentryRun)
	int Sentries(const V3& at, float reach, Other* out, int max) override
	{
		int n = 0;
		for (int i = 0; pm && i < pm->numphysent && n < max; i++)
		{
			const physent_t* pe = &pm->physents[i];
			float foot[3];
			if (fabsf(pe->origin[0] - at.x) <= reach + 160 && fabsf(pe->origin[1] - at.y) <= reach + 160 && fabsf(pe->origin[2] - at.z) <= 256 && MarkedBags(pe, foot))
			{
				const float angles[3] = {pe->angles[0], pe->angles[1], pe->angles[2]};
				if (BuildingOther(Make(pe->origin[0], pe->origin[1], pe->origin[2]), angles, foot, pe->info, out[n]))
					out[n++].bags = true;
				continue;
			}
			if (fabsf(pe->origin[0] - at.x) > reach + 32 || fabsf(pe->origin[1] - at.y) > reach + 32 || fabsf(pe->origin[2] - at.z) > 256 || !MarkedSentry(pe))
				continue;
			SentryOther(Make(pe->origin[0], pe->origin[1], pe->origin[2]), Make(pe->mins[0], pe->mins[1], pe->mins[2]), Make(pe->maxs[0], pe->maxs[1], pe->maxs[2]), pe->info, out[n++]);
		}
		return n;
	}
	void PassSentry(const Other& o) override
	{
		if (s_nPassed < 8)
			s_passed[s_nPassed++] = o.ent;
	}
	void PassedAll() override { s_nPassed = 0; }
	bool SentryStays() override { return false; }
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
	int tracks = 0;
	Unpack(w, b, top, deployed, &stalled, &tracks);
	s_pred.Server(w.tag >= 1 && w.tag <= TAG_MAX ? w.tag : 0, b, top, deployed, stalled, tracks); // the engine out (8.9.2): no drive
	return 1;
}

} // namespace

int H9VehPred_OthersOfVehicles(struct playermove_s* pm, int self, const V3& at, float reach, Other* out, int max);

// Whether a physent is a vehicle or a vehicle's wreck (the helicopter's prediction leaves them to Others; client.dll item 263).
bool H9VehPred_IsVehicle(const physent_t* pe) { return VehicleOfPhysent(pe, nullptr) != TYPE_NONE; }
// Whether a physent is a building met by its footprint (Others has it; the helicopter's traces leave it out)
bool H9VehPred_IsFootprinted(const physent_t* pe)
{
	float foot[3];
	return FootprintOf(pe, foot);
}

// The map's set pieces the server's step meets as hulls (h9_vehicle_move.h PropOther; client.dll item 262): every entity in this
// frame's packet whose model is one of the table's (st_prop's wrecks, girders and slabs, the tank traps), found twice a second.
namespace
{
const int STATICS = 512;
Other s_statics[STATICS];
int s_nStatics = 0;
float s_staticsAt = -1;
void ListStatics()
{
	const float now = gEngfuncs.GetClientTime();
	if (s_staticsAt >= 0 && now >= s_staticsAt && now < s_staticsAt + 0.5f)
		return;
	s_staticsAt = now;
	s_nStatics = 0;
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (!me)
		return;
	for (int i = gEngfuncs.GetMaxClients() + 1; i < 8192 && s_nStatics < STATICS; i++)
	{
		cl_entity_t* e = gEngfuncs.GetEntityByIndex(i);
		if (!e)
			break;
		if (!e->model || e->curstate.messagenum != me->curstate.messagenum || e->curstate.modelindex == 0)
			continue;
		const float angles[3] = {e->curstate.angles[0], e->curstate.angles[1], e->curstate.angles[2]};
		if (PropOther(e->model->name, Make(e->curstate.origin[0], e->curstate.origin[1], e->curstate.origin[2]), angles, i, s_statics[s_nStatics]))
			s_nStatics++;
	}
}
} // namespace

// The other vehicles and wrecks in pmove's physents, as the server's step meets them (h9_vehicle.cpp OthersNear): nearest first,
// `self` left out; then the map's set pieces near it while there is room. The helicopter's prediction asks it too (h9_heli_pred.cpp).
int H9VehPred_Others(struct playermove_s* pm, int self, const V3& at, float reach, Other* out, int max)
{
	if (max > MAX_OTHERS)
		max = MAX_OTHERS;
	int n = H9VehPred_OthersOfVehicles(pm, self, at, reach, out, max);
	// the buildings, frames and barricades by their footprints, from this frame's physents (client.dll item 264)
	for (int i = 0; pm && i < pm->numphysent && n < max; i++)
	{
		const physent_t* pe = &pm->physents[i];
		float foot[3];
		Other o;
		if (pe->info == self || !FootprintOf(pe, foot))
			continue;
		const float angles[3] = {pe->angles[0], pe->angles[1], pe->angles[2]};
		if (!BuildingOther(Make(pe->origin[0], pe->origin[1], pe->origin[2]), angles, foot, pe->info, o))
			continue;
		const float d = sqrtf((o.origin.x - at.x) * (o.origin.x - at.x) + (o.origin.y - at.y) * (o.origin.y - at.y));
		if (d <= reach + sqrtf(o.halfLength * o.halfLength + o.halfWidth * o.halfWidth) && fabsf(o.origin.z - at.z) <= 512.0f)
			out[n++] = o;
	}
	ListStatics();
	for (int i = 0; i < s_nStatics && n < max; i++)
	{
		const Other& o = s_statics[i];
		const float d = sqrtf((o.origin.x - at.x) * (o.origin.x - at.x) + (o.origin.y - at.y) * (o.origin.y - at.y));
		if (d <= reach + sqrtf(o.halfLength * o.halfLength + o.halfWidth * o.halfWidth) && fabsf(o.origin.z - at.z) <= 512.0f)
			out[n++] = o;
	}
	return n;
}

int H9VehPred_OthersOfVehicles(struct playermove_s* pm, int self, const V3& at, float reach, Other* out, int max)
{
	int n = 0;
	float dist[MAX_OTHERS];
	if (max > MAX_OTHERS)
		max = MAX_OTHERS;
	for (int i = 0; pm && i < pm->numphysent; i++)
	{
		const physent_t* pe = &pm->physents[i];
		bool wreck = false;
		const int type = pe->info == self || pe->solid == SOLID_NOT ? TYPE_NONE : VehicleOfPhysent(pe, &wreck);
		if (type == TYPE_NONE)
			continue;
		const Type& t = TypeOf(type);
		Other o;
		o.origin = Make(pe->origin[0], pe->origin[1], pe->origin[2]);
		o.yaw = Mod360(pe->angles[1]);
		o.halfLength = t.length / 2;
		o.halfWidth = t.width / 2;
		o.height = t.height;
		o.wreck = wreck;
		o.mass = wreck ? WRECK_MASS : t.mass;
		o.ent = pe->info;
		const float d = sqrtf((o.origin.x - at.x) * (o.origin.x - at.x) + (o.origin.y - at.y) * (o.origin.y - at.y));
		if (d > reach + sqrtf(o.halfLength * o.halfLength + o.halfWidth * o.halfWidth) || fabsf(o.origin.z - at.z) > 512.0f)
			continue;
		int k;
		if (n < max)
			k = n++;
		else if (d < dist[max - 1])
			k = max - 1;
		else
			continue;
		while (k > 0 && dist[k - 1] > d)
		{
			out[k] = out[k - 1];
			dist[k] = dist[k - 1];
			k--;
		}
		out[k] = o;
		dist[k] = d;
	}
	return n;
}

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
	H9Veh_AimToCmd(cmd); // every seat's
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
