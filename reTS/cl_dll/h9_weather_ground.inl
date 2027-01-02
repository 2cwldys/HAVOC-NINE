// H9 weather, what lies on the ground: a part of h9_weather.cpp, inside its namespace.
//
// The snow and the water themselves are the renderer's (h9_newrenderer with h9_nr_ground, gl_nrground.c): this tells it how much lies, through cvars that only
// that renderer has. People leave prints (cl_h9_footprints) in the snow and in the sand, in either renderer; a foot in a puddle (only the new renderer
// shows them) splashes (cl_h9_splashes) and is wet for WET_STEPS steps, wet prints that carry indoors and dry in about a minute, acid rain's a
// little green. Boots bloody from a pool print blood instead (h9_gore). The rings on the puddle are the renderer's too. Everything is from what this game sees: no message, nothing on the server, nothing anybody can stand on or hide behind.

const int MAX_PRINTS = 1024;       // 64 to 128 players leave about 7 steps a second each
const int MAX_WALKERS = 128;       // players, bots and monsters near enough
const int MAX_STEPS = 64;          // waiting for their trace
const int STEP_TRACES = 12;        // a frame
const float PRINT_DIST = 700.0f;   // of the camera
const float FOOT_SLACK = 40.0f;   // the ground under a foot may lie this far under the floor found at the middle of its 64-unit cell (stairs, ramps, a crate)
const float WET_STEP_SPEED = 170.0f; // who goes slower is not heard in a puddle either

struct
{
	cvar_t *weather, *snow, *water, *sand, *rain, *ready, *acid;
} s_gnd; // null in a renderer without them
float s_lieSnow = 0, s_lieWater = 0, s_lieSand = 0; // as they are shown
float s_lieAcid = 0; // how much of the water that lies is acid rain's: it follows the rain while it falls, and stays as long as its water lies
float s_sandOut = 0; // the sand before a match makes less of it
bool s_lieKnown = false;

wxground::Print s_print[MAX_PRINTS];
int s_printNext = 0;
wxground::Walker s_walker[MAX_WALKERS]; // 0 is this player
wxground::Step s_step[MAX_STEPS];
int s_steps = 0;

// cl_h9_footprints_debug 1: every two seconds one line of what the ground code knows and one of why steps did or did not leave a print (counted since the
// last line); 2 as well a line for every step. For finding why nothing shows in a game.
cvar_t* s_cvPrintDebug;
struct PrintDebug
{
	float next = 0;
	int frames = 0, noWalkers = 0;
	int selfNoLocal = 0, selfDead = 0, selfSpectator = 0, selfAir = 0, selfWater = 0, selfWalks = 0;
	int bodySeen = 0, bodyOff = 0, bodyDeadOrNoSolid = 0, bodyNodraw = 0, bodyFar = 0, bodyNoSlot = 0, bodyWalks = 0;
	int goNoStep = 0, queueFull = 0, queued = 0, traceCut = 0;
	int traced = 0, traceMiss = 0, traceSolid = 0, traceSlope = 0;
	int playersSeen = 0, playersSolid0 = 0, otherModels = 0;
	int quads = 0, quadsFaint = 0, bindFailed = 0, drawCalls = 0;
	int closed = 0, nothingLies = 0, puddle = 0, snow = 0, sand = 0, wetStep = 0, blood = 0, printsOff = 0, noSoles = 0, printed = 0;
} s_dbg;
bool Dbg() { return s_cvPrintDebug != nullptr && s_cvPrintDebug->value >= 1.0f; }
bool DbgEach() { return s_cvPrintDebug != nullptr && s_cvPrintDebug->value >= 2.0f; }

bool IsMatch() { return (s_msg.flags & F_MATCH) != 0; }
bool GroundShown() { return s_gnd.ready != nullptr && s_gnd.ready->value > 0.5f; }
bool PrintsOn() { return s_cvPrints == nullptr || s_cvPrints->value != 0; }
bool SplashesOn() { return (s_cvSplash == nullptr || s_cvSplash->value != 0) && Level() > 0; }
bool Walkers() { return PrintsOn() || (GroundShown() && SplashesOn()); } // anything a foot does
float s_wetSound = 0; // when the next wet step may be heard: a crowd running through the rain is not a racket

void TellRenderer(bool here, float snow, float water, float sand, float rain)
{
	if (s_gnd.weather == nullptr || s_gnd.snow == nullptr || s_gnd.water == nullptr || s_gnd.rain == nullptr)
		return;
	s_gnd.weather->value = here ? 1.0f : 0.0f;
	s_gnd.snow->value = snow;
	s_gnd.water->value = water;
	s_gnd.rain->value = rain;
	if (s_gnd.sand != nullptr)
		s_gnd.sand->value = sand;
	if (s_gnd.acid != nullptr)
		s_gnd.acid->value = here ? s_lieAcid : 0.0f; // the puddles a faint sickly green (gl_h9water.c)
}

void FindGround()
{
	s_gnd.weather = gEngfuncs.pfnGetCvarPointer("h9_nr_ground_weather");
	s_gnd.snow = gEngfuncs.pfnGetCvarPointer("h9_nr_ground_snow");
	s_gnd.water = gEngfuncs.pfnGetCvarPointer("h9_nr_ground_water");
	s_gnd.sand = gEngfuncs.pfnGetCvarPointer("h9_nr_ground_sand");
	s_gnd.rain = gEngfuncs.pfnGetCvarPointer("h9_nr_ground_rain");
	s_gnd.ready = gEngfuncs.pfnGetCvarPointer("h9_nr_ground_ready");
	s_gnd.acid = gEngfuncs.pfnGetCvarPointer("h9_nr_ground_acid");
}

void ForgetGround()
{
	TellRenderer(false, 0, 0, 0, 0);
	s_lieSnow = s_lieWater = s_lieSand = s_sandOut = s_lieAcid = 0;
	s_lieKnown = false;
	s_steps = 0;
	for (auto& p : s_print)
		p = wxground::Print();
	for (auto& w : s_walker)
		w = wxground::Walker();
}

// ---- whose model has feet (h9_feet_calc.h): looked at once a model, then known by its place in memory

struct Soles
{
	const model_t* model = nullptr;
	const void* header = nullptr;
	bool player = false, prints = true;
};
Soles s_soles[64];
int s_solesNext = 0;
char s_ownName[MAX_QPATH];      // this player's model as it was last looked up
model_t* s_ownModel = nullptr;  // ... null: there is no such file
bool s_ownPrints = true;
float s_ownNext = 0;            // when that is looked at again

// A map change: the engine's models are in other places.
void ForgetSoles()
{
	for (auto& k : s_soles)
		k = Soles();
	s_solesNext = 0;
	s_ownName[0] = 0;
	s_ownModel = nullptr;
	s_ownNext = 0;
}

bool ModelPrints(const model_t* model, const void* header, bool player)
{
	if (model == nullptr)
		return true;
	for (const auto& k : s_soles)
		if (k.model == model && k.header == header && k.player == player)
			return k.prints;
	Soles& k = s_soles[s_solesNext++ % ARRAYSIZE(s_soles)];
	k.model = model;
	k.header = header;
	k.player = player;
	k.prints = h9feet::LeavesPrints(model->name, (const unsigned char*)header, header != nullptr ? ((const studiohdr_t*)header)->length : 0, player);
	if (Dbg() && !k.prints)
		gEngfuncs.Con_Printf("footprints: %s leaves none (%s)\n", model->name, h9feet::VehicleName(model->name) ? "a vehicle by its name" : "no mesh on a foot, a leg or a hand");
	return k.prints;
}

// This player's own model, in first person too, where nobody draws it: his userinfo's, or the entity's when there is no such file, as the renderer chooses.
// Its SetupPlayerModel is not asked: it takes the entity being drawn, and between the frames there is none.
bool OwnPrints()
{
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (me == nullptr)
		return true;
	if (H9RallyCam_LocalIsCar())
		return false; // the rally draws him as a car, whatever his model
	const float now = gEngfuncs.GetClientTime();
	if (now < s_ownNext && now > s_ownNext - 1.0f)
		return s_ownPrints;
	s_ownNext = now + 0.5f;
	const player_info_t* info = IEngineStudio.PlayerInfo(me->index - 1);
	const char* name = info != nullptr ? info->model : "";
	if (0 != strncmp(name, s_ownName, sizeof(s_ownName)))
	{
		strncpy(s_ownName, name, sizeof(s_ownName) - 1);
		s_ownName[sizeof(s_ownName) - 1] = 0;
		s_ownModel = nullptr;
		char path[2 * MAX_QPATH + 24];
		snprintf(path, sizeof(path), "models/player/%s/%s.mdl", s_ownName, s_ownName);
		int len = 0;
		byte* file = s_ownName[0] != 0 ? gEngfuncs.COM_LoadFile(path, 5, &len) : nullptr; // never asked for a file that is not there
		if (file != nullptr)
		{
			gEngfuncs.COM_FreeFile(file);
			s_ownModel = IEngineStudio.Mod_ForName(path, 0);
		}
	}
	model_t* model = s_ownModel != nullptr ? s_ownModel : me->model;
	const void* header = model != nullptr && model->type == mod_studio ? IEngineStudio.Mod_Extradata(model) : nullptr;
	s_ownPrints = ModelPrints(model, header, true);
	return s_ownPrints;
}

// A walker's frame: `at` on his origin, `down` from there to under his feet. The step that came down, null when none did.
wxground::Step* Walk(wxground::Walker& w, const V3& at, float over, float down, float size, bool paw, bool own, bool crouch)
{
	wxground::Step s;
	if (!w.Go(at, s_time, size, s))
	{
		s_dbg.goNoStep++;
		return nullptr;
	}
	if (s_steps >= MAX_STEPS)
	{
		s_dbg.queueFull++;
		return nullptr;
	}
	s_dbg.queued++;
	s.who = (int)(&w - s_walker);
	s.ent = w.index;
	s.crouch = crouch;
	s.from.z = at.z + over;
	s.down = over + down;
	s.paw = paw;
	s.own = own;
	s_step[s_steps] = s;
	return &s_step[s_steps++];
}

// What his feet had: wet boots, where he was, the step that waits for its trace.
void ForgetWalker(int who)
{
	s_walker[who] = wxground::Walker();
	int k = 0;
	for (int i = 0; i < s_steps; i++)
		if (s_step[i].who != who)
			s_step[k++] = s_step[i];
	s_steps = k;
}

// Somebody the studio renderer draws: a living player, or a monster that walks.
void GroundBody(const cl_entity_t* ent, const void* header, bool player)
{
	if (ent == nullptr || ent->index <= 0 || ent == gEngfuncs.GetViewModel() || ent == gEngfuncs.GetLocalPlayer())
		return;
	s_dbg.bodySeen++;
	s_dbg.playersSeen += player;
	s_dbg.playersSolid0 += player && ent->curstate.solid == SOLID_NOT;
	s_dbg.otherModels += !player;
	if (!Walkers())
	{
		s_dbg.bodyOff++;
		return;
	}
	// no look at a player's `solid` (a dead player is drawn as a body, which comes here no more)
	if ((ent->curstate.effects & EF_NODRAW) != 0)
	{
		s_dbg.bodyNodraw++;
		return;
	}
	if (!wxground::BodyWalks(player, ent->curstate.solid, ent->curstate.renderfx == kRenderFxDeadPlayer, false, ent->curstate.movetype == MOVETYPE_STEP))
	{
		s_dbg.bodyDeadOrNoSolid++;
		return;
	}
	const V3 at(ent->origin[0], ent->origin[1], ent->origin[2]);
	if ((at - s_eye).Len() > PRINT_DIST)
	{
		s_dbg.bodyFar++;
		return;
	}
	wxground::Walker* w = nullptr;
	for (int i = 1; i < MAX_WALKERS; i++)
	{
		if (s_walker[i].index == ent->index)
		{
			w = &s_walker[i];
			break;
		}
		if (w == nullptr && (s_walker[i].index == 0 || s_time - s_walker[i].seen > 2.0f || s_walker[i].seen > s_time))
			w = &s_walker[i];
	}
	if (w != nullptr && w->index == ent->index && wxground::Gone(s_time, w->seen))
	{
		const int who = (int)(w - s_walker);
		ForgetWalker(who); // back after a death, a respawn or a time out of view: clean boots
		w->index = ent->index;
	}
	if (w == nullptr)
		s_dbg.bodyNoSlot++;
	if (w == nullptr || (w->index == ent->index && w->seen == s_time))
		return; // more of them than places, or a second pass over the same model
	s_dbg.bodyWalks++;
	if (w->index != ent->index)
	{
		*w = wxground::Walker();
		w->index = ent->index;
	}
	wxground::Step* step;
	if (player)
		step = Walk(*w, at, -8, 44, EV_ShooterIsMech(ent->index) ? 2.4f : 1.0f, false, false, ent->curstate.usehull == 1);
	else
	{
		const float wide = ent->curstate.maxs[0] - ent->curstate.mins[0], high = ent->curstate.maxs[2] - ent->curstate.mins[2];
		step = Walk(*w, at, 12, 24, Clamp(wide / 32.0f, 0.5f, 2.4f), high < 56.0f, false, false);
	}
	if (step != nullptr) // (this is from the studio renderer, drawing him: what it draws for a player is his model)
		step->soles = ModelPrints(player ? IEngineStudio.SetupPlayerModel(ent->index - 1) : ent->model, header, player);
}

// This player, whatever the camera shows.
void GroundSelf(const struct ref_params_s* pparams)
{
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (me == nullptr || !wxground::Lives(pparams->health, g_iUser1))
		ForgetWalker(0); // dead or spectating (free-look, chase: the camera moves, not his feet): nothing of his boots is kept, none is made
	if (me != nullptr && pparams->onground == 0 && pparams->simvel[2] < -250.0f)
		s_walker[0].falling = s_time; // in the air and coming down fast: the first step on the ground is a landing
	if (me == nullptr || !wxground::OnFoot(pparams->health, g_iUser1, pparams->onground, pparams->waterlevel))
	{
		s_dbg.selfNoLocal += me == nullptr;
		s_dbg.selfDead += me != nullptr && pparams->health <= 0;
		s_dbg.selfSpectator += me != nullptr && pparams->health > 0 && g_iUser1 != 0;
		s_dbg.selfAir += me != nullptr && pparams->health > 0 && g_iUser1 == 0 && pparams->onground == 0;
		s_dbg.selfWater += me != nullptr && pparams->health > 0 && g_iUser1 == 0 && pparams->onground != 0 && pparams->waterlevel >= 1;
		return;
	}
	s_dbg.selfWalks++;
	s_walker[0].index = me->index;
	wxground::Step* step = Walk(s_walker[0], V3(pparams->simorg[0], pparams->simorg[1], pparams->simorg[2]), -8, 44, EV_ShooterIsMech(me->index) ? 2.4f : 1.0f, false, true,
		me->curstate.usehull == 1);
	if (step != nullptr)
		step->soles = OwnPrints();
}

void PuddleSplash(const V3& at, const wxground::Step& s);

void PutFoot(const wxground::Step& s, EngineTracer& tr)
{
	pmtrace_t t;
	tr.Line(s.from, s.from - V3(0, 0, s.down), t);
	s_dbg.traced++;
	if (t.startsolid || t.fraction >= 1.0f || t.plane.normal[2] < 0.7f)
	{
		s_dbg.traceSolid += t.startsolid != 0;
		s_dbg.traceMiss += !t.startsolid && t.fraction >= 1.0f;
		s_dbg.traceSlope += !t.startsolid && t.fraction < 1.0f && t.plane.normal[2] < 0.7f;
		if (DbgEach())
			gEngfuncs.Con_Printf("footprint: ent %d, no ground: %s (from %.0f %.0f %.0f, %.0f down)\n", s.ent, t.startsolid ? "the line starts in the solid" : t.fraction >= 1.0f ? "the line hit nothing" : "the ground is steeper than 45 degrees",
				s.from.x, s.from.y, s.from.z, s.down);
		return; // in the air, or on no ground
	}
	const V3 at(t.endpos[0], t.endpos[1], t.endpos[2]), n(t.plane.normal[0], t.plane.normal[1], t.plane.normal[2]);
	const bool open = s_field.Shows(at + V3(0, 0, 4), FOOT_SLACK); // sky over the foot, though the ground here is under the cell's floor a little
	wxground::Walker* w = s.who >= 0 && s.who < MAX_WALKERS && s_walker[s.who].index == s.ent ? &s_walker[s.who] : nullptr;
	// the old renderer shows no puddles: nobody steps in one there
	const int foot = wxground::FootAcross(at.x, at.y, s.hasPrev, s.prev.x, s.prev.y, open, s_lieSnow, s_lieSand, GroundShown() ? s_lieWater : 0.0f, w != nullptr ? w->wet : 0);
	if (DbgEach())
		gEngfuncs.Con_Printf("footprint: ent %d at %.0f %.0f %.0f: %s (open %d, lying snow %.2f water %.2f sand %.2f, wet %d, blood steps %d)%s\n", s.ent, at.x, at.y, at.z,
			foot == wxground::FOOT_NONE ? (open ? "nothing lies there" : "not under the open sky, or its column is not known") : foot == wxground::FOOT_PUDDLE ? "in a puddle" :
			foot == wxground::FOOT_SNOW ? "snow" : foot == wxground::FOOT_SAND ? "sand" : "wet boots", open, s_lieSnow, GroundShown() ? s_lieWater : 0.0f, s_lieSand, w != nullptr ? w->wet : -1,
			s.ent > 0 ? H9Gore_BloodySteps(s.ent) : 0, s.soles ? "" : ": no print, the model has no feet (a vehicle)");
	s_dbg.closed += foot == wxground::FOOT_NONE && !open;
	s_dbg.nothingLies += foot == wxground::FOOT_NONE && open;
	s_dbg.puddle += foot == wxground::FOOT_PUDDLE;
	s_dbg.snow += foot == wxground::FOOT_SNOW;
	s_dbg.sand += foot == wxground::FOOT_SAND;
	s_dbg.wetStep += foot == wxground::FOOT_WET;
	if (foot == wxground::FOOT_PUDDLE)
	{
		if (w != nullptr && s.soles)
		{
			w->wet = wxground::WET_STEPS;
			w->acid = s_lieAcid;
		}
		PuddleSplash(at, s);
		return;
	}
	const int kind = wxground::PrintFor(foot, s.ent > 0 && H9Gore_BloodySteps(s.ent) > 0, PrintsOn() && s.soles);
	const int left = w != nullptr ? w->wet : 0;
	if (foot == wxground::FOOT_WET && w != nullptr)
		w->wet--;
	s_dbg.blood += foot >= 0 && foot != wxground::FOOT_PUDDLE && s.ent > 0 && H9Gore_BloodySteps(s.ent) > 0;
	s_dbg.printsOff += foot >= 0 && !PrintsOn();
	s_dbg.noSoles += foot >= 0 && PrintsOn() && !s.soles;
	if (kind < 0)
		return;
	s_dbg.printed++;
	wxground::Print& p = s_print[wxground::NextPrint(s_printNext, MAX_PRINTS)];
	V3 f(cosf(s.yaw), sinf(s.yaw), 0);
	f = f - n * f.Dot(n);
	f = f * (1.0f / (f.Len() + 0.001f));
	const V3 r(f.y * n.z - f.z * n.y, f.z * n.x - f.x * n.z, f.x * n.y - f.y * n.x);
	const float length = h9gore::PrintLength(s.speed, s.crouch); // as a bloody print: longer and smeared at a run, neat crouched
	p = wxground::Print();
	p.pos = at + n * (0.25f + 0.004f * (s_printNext % 8));
	p.ahead = f * ((s.paw ? 4.0f : 6.5f) * s.size * length);
	p.side = r * ((s.paw ? 4.0f : 3.25f) * (s.left ? -s.size : s.size)); // the other foot is the mirror of this one
	p.deep = kind == wxground::PRINT_SAND ? 0.8f : 1.0f;
	p.paw = s.paw;
	p.kind = kind;
	p.open = open;
	if (kind == wxground::PRINT_WET)
	{
		p.strength = wxground::WetStrength(left);
		p.acid = w != nullptr ? w->acid : 0.0f;
	}
}

// A foot comes down in a puddle: a splash, droplets that arc out and fall back, a ring, and on a quick step a quiet wet sound.
void PuddleSplash(const V3& at, const wxground::Step& s)
{
	const float k = h9gore::SplashStrength(s.speed, s.crouch, s.landing);
	const int drops = wxground::SplashFor(wxground::FOOT_PUDDLE, k, SplashesOn());
	if (SplashesOn() && k > 0.04f)
	{
		Splash& d = s_splash[s_splashNext++ % MAX_SPLASHES];
		d = Splash();
		d.pos = at + V3(0, 0, 0.5f);
		d.born = s_time;
		d.size = 0.5f + 1.2f * k;
		Splash& r = s_splash[s_splashNext++ % MAX_SPLASHES];
		r = Splash();
		r.pos = at + V3(0, 0, 0.3f);
		r.born = s_time;
		r.ring = true;
		r.size = 0.7f + 1.5f * k;
		for (int i = 0; i < drops; i++)
		{
			Splash& q = s_splash[s_splashNext++ % MAX_SPLASHES];
			q = Splash();
			const float a = Rnd(0, 6.2831853f), out = Rnd(20, 45) + 60.0f * k;
			q.pos = at + V3(Rnd(-3, 3), Rnd(-3, 3), 1.0f);
			q.vel = V3(cosf(a) * out, sinf(a) * out, Rnd(35, 60) + 120.0f * k);
			q.born = s_time;
			q.drop = true;
			q.size = 0.6f + 0.5f * k;
		}
	}
	// on top of his own footstep, and never from somebody who makes none; in a match only one's own; never more than about seven a second
	if ((s.speed >= WET_STEP_SPEED || s.landing) && (s.own || !IsMatch()) && s_cvVolume != nullptr && s_cvVolume->value > 0 && (s.own || s_time >= s_wetSound))
	{
		s_wetSound = s_time + 0.15f;
		char name[40];
		snprintf(name, sizeof(name), "h9/weather/step_wet%d.wav", gEngfuncs.pfnRandomLong(1, 3));
		float org[3] = {at.x, at.y, at.z};
		gEngfuncs.pEventAPI->EV_PlaySound(0, org, CHAN_AUTO, name, (0.12f + 0.25f * k) * Clamp(s_cvVolume->value, 0, 1), ATTN_NORM, 0, gEngfuncs.pfnRandomLong(94, 106));
	}
}

// cl_h9_footprints_debug: what the ground code knows, and what the steps since the last line came to.
void DebugReport(const struct ref_params_s* pparams)
{
	PrintDebug& d = s_dbg;
	int live = 0;
	for (const auto& p : s_print)
		live += p.deep > 0;
	int walkers = 0;
	for (const auto& w : s_walker)
		walkers += w.index != 0;
	const wx::Cell* cell = s_field.At(s_eye.x, s_eye.y);
	gEngfuncs.Con_Printf("footprints: weather msg %d sky %d level %d | cl_h9_footprints %d splashes %d | renderer ground: cvars %d ready %.2f | lying snow %.2f water %.2f sand %.2f | match %d | "
						 "column here %s, floor %.0f top %.0f | prints alive %d of %d, walkers %d, steps waiting %d\n",
		s_have, s_sky, Level(), PrintsOn(), SplashesOn(), s_gnd.ready != nullptr && s_gnd.water != nullptr, s_gnd.ready != nullptr ? s_gnd.ready->value : -1.0f, s_lieSnow, s_lieWater, s_lieSand,
		IsMatch(), cell == nullptr ? "unknown" : cell->open ? "open" : "under a roof", cell != nullptr ? cell->floor : 0.0f, cell != nullptr ? cell->top : 0.0f, live, MAX_PRINTS, walkers, s_steps);
	gEngfuncs.Con_Printf("footprints, since the last line: frames %d (walkers off %d) | self: walks %d, dead %d, spectating %d, in the air %d, in water %d, no player %d | others: drawn %d, off %d, "
						 "dead or not solid %d, no draw %d, beyond %.0f units %d, no place %d, walks %d | steps: none %d, queued %d, queue full %d | traces %d: in the solid %d, hit nothing %d, "
						 "too steep %d | feet: not under the sky %d, nothing lies there %d, puddle %d, snow %d, sand %d, wet boots %d, blood's %d, cl_h9_footprints 0 %d, a model without feet (a vehicle) %d | PRINTS MADE %d | drawing: calls %d, quads %d, too faint %d, sprite wx_print.spr not loaded %d | models drawn: other players %d (solid 0 on this client: %d), anything else %d\n",
		d.frames, d.noWalkers, d.selfWalks, d.selfDead, d.selfSpectator, d.selfAir, d.selfWater, d.selfNoLocal, d.bodySeen, d.bodyOff, d.bodyDeadOrNoSolid, d.bodyNodraw, PRINT_DIST, d.bodyFar,
		d.bodyNoSlot, d.bodyWalks, d.goNoStep, d.queued, d.queueFull, d.traced, d.traceSolid, d.traceMiss, d.traceSlope, d.closed, d.nothingLies, d.puddle, d.snow, d.sand, d.wetStep, d.blood,
		d.printsOff, d.noSoles, d.printed, d.drawCalls, d.quads, d.quadsFaint, d.bindFailed, d.playersSeen, d.playersSolid0, d.otherModels);
	(void)pparams;
	const float next = s_time + 2.0f;
	d = PrintDebug();
	d.next = next;
}

// Once a frame, with the columns round the camera known.
void GroundFrame(const struct ref_params_s* pparams, EngineTracer& tr)
{
	const float snow = s_msg.lyingSnow * (IsMatch() ? wxground::MATCH_LYING_SNOW : 1.0f);
	const float water = s_msg.lyingWater * (IsMatch() ? wxground::MATCH_LYING_WATER : 1.0f);
	s_lieSnow = s_lieKnown ? wxground::Follow(s_lieSnow, snow, s_dt) : snow;
	s_lieWater = s_lieKnown ? wxground::Follow(s_lieWater, water, s_dt) : water;
	s_sandOut = s_lieKnown ? wxglass::SandLies(s_sandOut, s_now.sand, s_now.rain, s_dt) : 0.6f * s_now.sand; // who joins in a storm: it has blown for a while
	s_lieSand = s_sandOut * (IsMatch() ? wxground::MATCH_LYING_SNOW : 1.0f);
	if (s_now.rain > 0.05f) // while it rains the water that lies turns as acid as the rain, over half a minute
		s_lieAcid += (Clamp(s_now.acid, 0.0f, 1.0f) - s_lieAcid) * Clamp(s_dt / 30.0f, 0.0f, 1.0f);
	if (!s_lieKnown)
		s_lieAcid = Clamp(s_now.acid, 0.0f, 1.0f);
	s_lieKnown = true;
	TellRenderer(true, s_lieSnow, s_lieWater, s_lieSand, OthersFall() && s_now.rain <= 0 ? 0.0f : s_now.rain);

	if (Dbg() && s_time >= s_dbg.next)
		DebugReport(pparams);
	if (!Walkers())
	{
		s_dbg.noWalkers++;
		s_steps = 0;
		return;
	}
	s_dbg.frames++;
	GroundSelf(pparams);
	int traces = 0, done = 0;
	for (; done < s_steps && traces < STEP_TRACES; done++, traces++)
		PutFoot(s_step[done], tr);
	s_steps -= done;
	for (int i = 0; i < s_steps; i++)
		s_step[i] = s_step[done + i];
	const float wind = sqrtf(s_now.windX * s_now.windX + s_now.windY * s_now.windY);
	for (auto& p : s_print)
		p.Age(s_dt * g_flClientSlow, s_now.snow, s_now.temp, IsMatch(), p.open ? wind : 0.0f, p.open ? s_now.sand : 0.0f);
}

// Snow: a blue-grey shade in the new renderer's snow, a pale print in the old one's. Sand: a darker, shallow print. Wet: dark, a little green from acid
// rain, hardly seen where the rain falls on it; in the new renderer with a faint sheen while it is fresh.
void DrawPrints()
{
	s_dbg.drawCalls++;
	if (!PrintsOn())
		return;
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	const bool nr = GroundShown();
	float snow[3], sand[3], sheen[3];
	AirColor(snow, nr ? 0.42f : 0.95f);
	if (nr)
		snow[2] *= 1.12f; // the shade in snow is blue
	AirColor(sand, 0.5f);
	sand[1] *= 0.86f;
	sand[2] *= 0.62f;
	AirColor(sheen, 0.3f);
	for (int pass = 0; pass < 2; pass++) // the prints; then the wet ones' sheen, added
	{
		if (pass == 1)
		{
			if (!nr)
				break;
			tri->RenderMode(kRenderTransAdd);
		}
		for (int f = 0; f < 2; f++)
		{
			bool begun = false;
			for (const auto& p : s_print)
			{
				if (p.paw != (f == 1) || p.deep <= 0 || (pass == 1 && p.kind != wxground::PRINT_WET))
					continue;
				const float dist = (p.pos - s_eye).Len();
				float a = p.Shows(IsMatch()) * Clamp((PRINT_DIST - dist) / 200.0f, 0, 1);
				float col[3] = {snow[0], snow[1], snow[2]}, alpha = nr ? 0.5f : 0.35f;
				if (p.kind == wxground::PRINT_SNOW)
					a *= Smooth(0.1f, 0.4f, wxground::SnowAt(p.pos.x, p.pos.y, s_lieSnow));
				else if (p.kind == wxground::PRINT_SAND)
				{
					a *= Smooth(0.1f, 0.4f, wxground::SandAt(p.pos.x, p.pos.y, s_lieSand, s_lieSnow));
					for (int k = 0; k < 3; k++)
						col[k] = sand[k];
					alpha = 0.4f;
				}
				else
				{
					a *= wxground::UnderRain(p.open, s_now.rain);
					wxground::WetColour(p.acid, col);
					alpha = 0.6f;
					if (pass == 1)
					{
						for (int k = 0; k < 3; k++)
							col[k] = sheen[k];
						alpha = 0.35f * Clamp(p.deep * 2.0f - 1.0f, 0.0f, 1.0f); // the sheen goes first as it dries
					}
				}
				if (a * alpha <= 0.01f)
				{
					s_dbg.quadsFaint++;
					continue;
				}
				if (!begun)
				{
					if (!Bind(SPR_PRINT, f))
					{
						s_dbg.bindFailed++;
						break;
					}
					tri->Begin(TRI_QUADS);
					begun = true;
				}
				Color(col, alpha * a);
				Quad(p.pos + V3(0, 0, dist * 0.0012f), p.side, p.ahead);
				s_dbg.quads++;
			}
			if (begun)
				tri->End();
		}
	}
	tri->RenderMode(kRenderTransAlpha);
}
