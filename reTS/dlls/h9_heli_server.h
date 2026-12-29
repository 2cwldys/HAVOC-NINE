/***
*  h9_heli_server.h -- the helicopter's half of CH9Vehicle (docs/STRATEGY.txt 8.11; M4's flight spike; mp.dll change 115).
*
*  Included once, at the end of h9_vehicle.cpp: CH9Vehicle is that file's own class, and a helicopter IS one of its vehicles (type
*  TYPE_HELI, drive DRIVE_AIR): its seats, +use, the crew's messages, the damage by facing, the wreck and every h9_veh_ command are
*  the framework's, unchanged. Here is only what flying changes: the body is h9_heli_move.h's (flown by the pilot's commands, one
*  step each, as a driver's; predicted by his client through H9HeliSt), a crash's cost, the rotor's sequence and loop, and a wreck
*  that falls out of the sky.
*
*  It meets the map and its brushes only (as its pilot's client does, so the two agree): players, other vehicles and props do not
*  stop it yet. Nothing here is copied from anywhere; the flight model is this project's own.
***/
#pragma once

#include <chrono>

int g_iH9HeliStMsg = 0; // H9HeliSt: the pilot's helicopter as the server has it, for his client's prediction (h9_heli_move.h)

static cvar_t h9_heli_ceiling = {"h9_heli_ceiling", "0", FCVAR_SERVER}; // the height (z) above which a helicopter's lift thins; 0: 1,300 under the sky over where it spawned

static cvar_t h9_heli_fence = {"h9_heli_fence", "1", FCVAR_SERVER}; // 1: a helicopter is held inside the players' clip round the map; 0: not

static int s_heliLook[256]; // each player's look as his command starts (H9Heli_CmdStart)
static int s_heliLast = 0;  // the helicopter h9_heli_spawn last made ("last" to h9_heli_fly and h9_heli_demo)

static_assert(h9heli::BTN_DUCK == IN_DUCK, "h9_heli_move.h's duck is the engine's");

static void H9Heli_Messages() { g_iH9HeliStMsg = REG_USER_MSG("H9HeliSt", -1); }
static void H9Heli_CmdSpawn();
static void H9Heli_CmdFly();
static void H9Heli_CmdDemo();
static void H9Heli_CmdState();
static void H9Heli_AiInit();
static void H9Heli_Init()
{
	H9Heli_AiInit(); // h9_heli_pilot (h9_heli_ai.h)
	CVAR_REGISTER(&h9_heli_ceiling);
	CVAR_REGISTER(&h9_heli_fence);
	g_engfuncs.pfnAddServerCommand("h9_heli_spawn", H9Heli_CmdSpawn);
	g_engfuncs.pfnAddServerCommand("h9_heli_fly", H9Heli_CmdFly);
	g_engfuncs.pfnAddServerCommand("h9_heli_demo", H9Heli_CmdDemo);
	g_engfuncs.pfnAddServerCommand("h9_heli_state", H9Heli_CmdState);
}
static void H9Heli_CmdStart(int index, const struct usercmd_s* cmd) { s_heliLook[index] = h9heli::LookOfCmd(cmd->impact_position[1]); }

// The map as a helicopter meets it: the world and its brushes.
struct CH9HeliWorld : World
{
	edict_t* skip;
	explicit CH9HeliWorld(edict_t* self) : skip(self) {}
	static void Take(const TraceResult& in, Trace& tr)
	{
		tr.fraction = in.flFraction;
		tr.startSolid = in.fStartSolid != 0;
		tr.allSolid = in.fAllSolid != 0;
		tr.end = W(in.vecEndPos);
		tr.normal = W(in.vecPlaneNormal);
		tr.ent = in.pHit ? ENTINDEX(in.pHit) : 0;
	}
	// What it meets besides the map's brushes: the buildings, frames and barricades (st_building, the MG Tower's turret), which are
	// boxes, not brushes (mp.dll change 146: it flew through them). Men, projectiles and the like are passed through (a second try
	// with the one met out), the other vehicles too (they are met hull against hull, Others).
	static bool Meets(edict_t* e)
	{
		if (!e || e->v.solid == SOLID_BSP)
			return true;
		const char* cls = STRING(e->v.classname);
		return !strcmp(cls, "st_building") || !strcmp(cls, "turret");
	}
	void Trace4(const V3& from, const V3& to, int hull, Trace& tr)
	{
		edict_t* out[4];
		int was[4];
		int nOut = 0;
		TraceResult in;
		CBaseEntity* self = CBaseEntity::Instance(skip);
		for (;;)
		{
			s_pTracing = self; // the vehicles: hull against hull
			if (hull < 0)
				UTIL_TraceLine(V(from), V(to), dont_ignore_monsters, skip, &in);
			else
				UTIL_TraceHull(V(from), V(to), dont_ignore_monsters, hull, skip, &in);
			s_pTracing = NULL;
			if (!in.pHit || Meets(in.pHit) || nOut >= 4 || in.pHit->v.solid == SOLID_NOT)
				break;
			out[nOut] = in.pHit; // not solid for the next try (the area lists are not touched: they are given it back unchanged)
			was[nOut++] = in.pHit->v.solid;
			in.pHit->v.solid = SOLID_NOT;
		}
		for (int i = nOut - 1; i >= 0; i--)
			out[i]->v.solid = was[i];
		Take(in, tr);
	}
	void Line(const V3& from, const V3& to, bool things, Trace& tr) override { Trace4(from, to, -1, tr); }
	void Box(const V3& from, const V3& to, Trace& tr) override { Trace4(from, to, large_hull, tr); }
	// the ground vehicles and wrecks, hull against hull (h9_vehicle_move.h; mp.dll change 140): it lands on a roof, it is stopped by
	// a hull, it no longer flies through them
	int Others(const V3& at, float reach, Other* out, int max) override { return OthersNear(CBaseEntity::Instance(skip), at, reach, out, max); }
};

// The ceiling and the load, as the wire carries them (the pilot's client steps with the very same).
h9heli::Env CH9Vehicle::AirEnv()
{
	h9heli::Env env;
	env.ceiling = h9_heli_ceiling.value != 0 ? h9_heli_ceiling.value : m_air.ceiling;
	int aboard = 0;
	for (int i = 0; i < T().nSeats; i++)
		if (Crew(i))
			aboard++;
	env.load = T().nSeats > 1 ? Clamp((aboard - 1) / (float)(T().nSeats - 1), 0, 1) : 0;
	for (int i = 0; i < 4 && h9_heli_fence.value != 0; i++)
		env.fence[i] = m_air.fence[i];
	return h9heli::EnvOnWire(env);
}

// The flight's body taken as the vehicle's own: the entity put there, and the fields the framework reads kept true (the heading
// and tilt for its seats and exits, the speed along the nose for the HUD, whether it stands).
void CH9Vehicle::AirHold()
{
	const h9heli::Body& b = m_air.b;
	m_flYaw = b.yaw;
	m_flPitch = b.pitch;
	m_flRoll = b.roll;
	m_flTargetPitch = b.pitch;
	m_flTargetRoll = b.roll;
	m_mo.speed = h9heli::SpeedAhead(b);
	m_mo.yawRate = b.yawRate;
	m_mo.steer = 0;
	m_flFall = b.vel.z;
	m_bGrounded = b.grounded;
	m_flZ = b.origin.z;
	for (float& g : m_flGround)
		g = b.origin.z;
	UTIL_SetOrigin(pev, V(b.origin));
	pev->angles = Vector(m_flPitch, m_flYaw, m_flRoll);
}

// Put down where it was spawned: on what is under it within 128 units, else in the air. The ceiling: under the sky over it.
void CH9Vehicle::AirSpawn()
{
	CH9HeliWorld world(edict());
	m_air = h9heli::Held();
	h9heli::Place(h9heli::SpecOf(m_iType), world, m_air.b, W(pev->origin), pev->angles.y);
	TraceResult up;
	UTIL_TraceLine(pev->origin + Vector(0, 0, 64), pev->origin + Vector(0, 0, 20000), ignore_monsters, edict(), &up);
	m_air.ceiling = up.vecEndPos.z - 1300; // full collective holds a hover two thirds up the fade (1,000), under the rotor's height
	if (m_air.ceiling < pev->origin.z + 400)
		m_air.ceiling = pev->origin.z + 400;
	AirFence();
	AirHold();
}

// The players' clip round the map, found from over it: four ways out at the ceiling's height, where nothing built stands, to the first
// thing a body meets there (the clip, else the sky). Its body and rotor stay inside.
void CH9Vehicle::AirFence()
{
	const float room = h9heli::SpecOf(m_iType).rotorRadius + 40;
	const Vector from(pev->origin.x, pev->origin.y, m_air.ceiling);
	static const float way[4][2] = {{-1, 0}, {0, -1}, {1, 0}, {0, 1}};
	for (int i = 0; i < 4; i++)
	{
		const float here = i % 2 ? from.y : from.x, sign = i < 2 ? -1.0f : 1.0f;
		m_air.fence[i] = sign * h9heli::FENCE_NONE;
		TraceResult tr;
		UTIL_TraceHull(from, from + Vector(way[i][0], way[i][1], 0) * 65536, ignore_monsters, large_hull, edict(), &tr);
		if (tr.fStartSolid || tr.flFraction >= 1)
			continue;
		const float end = (i % 2 ? tr.vecEndPos.y : tr.vecEndPos.x) - sign * (room - 32);
		if ((end - here) * sign > 512) // something nearer is no fence of the map's
			m_air.fence[i] = end;
	}
}

// Men it meets: the turning rotor strikes them, the hull coming down or flying into them crushes them as a ground vehicle does; both throw
// them aside, which is all its own side gets without friendly fire. The server's alone: they do not stop it.
void CH9Vehicle::AirMen()
{
	const float now = gpGlobals->time;
	if (now < m_air.menAt + 0.05f && now >= m_air.menAt)
		return;
	m_air.menAt = now;
	const h9heli::Spec& s = h9heli::SpecOf(m_iType);
	const h9heli::Body& b = m_air.b;
	const float speed = h9heli::Len(b.vel);
	if (speed < 40 && b.rotor < 0.3f)
		return;
	CBasePlayer* pPilot = Crew(DriverSeat(T()));
	entvars_t* pevBy = pPilot ? pPilot->pev : pev;
	CBaseEntity* pEntity = NULL;
	while ((pEntity = UTIL_FindEntityInSphere(pEntity, V(b.origin) + Vector(0, 0, 70), s.rotorRadius + 60)) != NULL)
	{
		if (pEntity == this || pEntity->pev->solid == SOLID_NOT || !pEntity->IsAlive() || (!pEntity->IsPlayer() && !(pEntity->pev->flags & FL_MONSTER)))
			continue;
		const int what = h9heli::Touches(s, b, W(pEntity->pev->absmin + Vector(pEntity->pev->size.x / 2, pEntity->pev->size.y / 2, 0)), pEntity->pev->size.z);
		if (!what || (what == 1 && speed < 40))
			continue;
		const float damage = FriendlyMan(pEntity) ? 0 : (what == 2 ? 200.0f * b.rotor : CrushDamage(speed, T().mass));
		int slot = -1, oldest = 0; // once per H9VEH_CRUSH_GAP a man
		for (int i = 0; i < 8; i++)
		{
			if (m_iCrushEnt[i] == pEntity->entindex())
				slot = i;
			if (m_flCrushAt[i] < m_flCrushAt[oldest])
				oldest = i;
		}
		if (damage > 0 && (slot < 0 || now >= m_flCrushAt[slot] + H9VEH_CRUSH_GAP))
		{
			slot = slot < 0 ? oldest : slot;
			m_iCrushEnt[slot] = pEntity->entindex();
			m_flCrushAt[slot] = now;
			pEntity->TakeDamage(pev, pevBy, damage, DMG_CRUSH);
		}
		if (pEntity->IsPlayer() && pEntity->IsAlive())
		{
			Vector away = pEntity->pev->origin - V(b.origin);
			away.z = 0;
			away = away.Length() > 1 ? away.Normalize() : gpGlobals->v_right;
			pEntity->pev->velocity = away * 220.0f + Vector(b.vel.x, b.vel.y, 0) + Vector(0, 0, what == 2 ? 0.0f : 60.0f);
			pEntity->pev->flags &= ~FL_ONGROUND;
		}
	}
}

// One step of the flight: a command of the pilot's (`player` his index: his keys and his look), or the think's with none (0: with a
// pilot aboard whose commands do not come it holds itself; with nobody the rotor runs down). What it struck is dealt as damage.
void CH9Vehicle::AirStep(int player, float dt, const h9heli::Input* ai)
{
	const h9heli::Spec& s = h9heli::SpecOf(m_iType);
	CH9HeliWorld world(edict());
	const bool pilot = Crew(DriverSeat(T())) != NULL || AiDriver() != NULL;
	const bool his = pilot && player > 0 && player < 256;
	h9heli::Input in = h9heli::InputOf(his ? s_cmd[player].buttons : 0, his ? s_heliLook[player] : 0, pilot, !EngineOut());
	if (!pilot)
	{
		if (m_air.demoFrom >= 0)
			AirDemo(); // h9_heli_demo: its keys by its time
		if (m_air.held)
			in = h9heli::InputOf(m_air.heldButtons, m_air.heldLook, true); // h9_heli_fly's hand on the stick
	}
	else if (ai)
		in = *ai; // an AI pilot's (h9_heli_ai.h)
	h9heli::Events ev;
	const bool timed = m_air.demoFrom >= 0 || m_air.held;
	const auto t0 = timed ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point();
	h9heli::FlyStep(s, AirEnv(), world, m_air.b, in, dt, ev);
	if (timed)
	{
		m_air.stepSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		m_air.steps++;
	}
	AirHold();
	if (ev.fenced && Crew(DriverSeat(T())) && gpGlobals->time >= m_air.fenceTold + 5)
	{
		m_air.fenceTold = gpGlobals->time;
		ClientPrint(Crew(DriverSeat(T()))->pev, HUD_PRINTCENTER, "The edge of the battlefield: turn back");
	}
	AirMen();
	bool fatal = false;
	m_air.hurt += h9heli::DamageOf(s, ev, fatal);
	const float now = gpGlobals->time;
	if ((ev.landed > s.landSafe * 0.5f || ev.struck > s.hitSafe * 0.5f || ev.tips > 0) && (now >= m_air.hitAt + 0.35f || now < m_air.hitAt))
	{
		m_air.hitAt = now;
		const float hard = Max(ev.landed / s.landFatal, ev.struck / s.hitFatal);
		Emit(edict(), CHAN_BODY, SND_HIT, Clamp(0.45f + hard, 0.45f, 1.0f), ATTN_NORM, 75 + RANDOM_LONG(0, 15));
	}
	if (fatal || m_air.hurt >= 5)
	{
		CBasePlayer* pPilot = Crew(DriverSeat(T()));
		const float deal = fatal ? 100000.0f : m_air.hurt;
		m_air.hurt = 0;
		m_vecHitFrom = V(ev.at); // the facing it struck with
		TakeDamage(pev, pPilot ? pPilot->pev : pev, deal, DMG_CRUSH);
	}
}

// H9HeliSt: the pilot's helicopter as it is after the last command of his that was stepped: twenty times a second in flight, five at
// rest. Nothing to a bot.
void CH9Vehicle::AirSendState()
{
	CBasePlayer* pPilot = Crew(DriverSeat(T()));
	if (!g_iH9HeliStMsg || !pPilot || m_bWreck || (pPilot->pev->flags & FL_FAKECLIENT))
		return;
	const float now = gpGlobals->time;
	const h9heli::Body& b = m_air.b;
	const bool flying = !b.grounded || b.rotor > 0 && b.rotor < 1 || b.vel.x != 0 || b.vel.y != 0;
	if (m_iSentTag >= 0 && now < m_flSentAt + (flying ? 0.05f : H9VEH_STATE_REST) && now >= m_flSentAt)
		return;
	m_iSentTag = m_iCmdTag;
	m_flSentAt = now;
	const h9heli::Wire w = h9heli::Pack(m_iCmdTag, b, AirEnv());
	MESSAGE_BEGIN(MSG_ONE_UNRELIABLE, g_iH9HeliStMsg, NULL, pPilot->edict());
	WRITE_SHORT(w.tag);
	WRITE_BYTE(w.flags);
	for (float f : w.f)
	{
		int bits;
		memcpy(&bits, &f, sizeof(bits));
		WRITE_LONG(bits);
	}
	WRITE_SHORT(w.ceiling);
	WRITE_BYTE(w.load);
	for (int f : w.fence)
		WRITE_SHORT(f);
	MESSAGE_END();
}

// The rotor: stopped, or turning at its speed's rate (sent again only when the rate steps by a sixteenth).
void CH9Vehicle::AirAnimate(float dt)
{
	const Type& t = T();
	const float rotor = m_air.b.rotor;
	if (m_iType == TYPE_VTOL) // the fans' tilt, as the flight has it
	{
		const h9heli::Spec& s = h9heli::SpecOf(m_iType);
		const float tilt = m_air.b.grounded ? 0 : h9heli::TiltOf(s, m_air.b.pitch, h9heli::SpeedAhead(m_air.b));
		const float share = Clamp((tilt * VTOL_TILT_SHOWN - VTOL_TILT_LO) / (VTOL_TILT_HI - VTOL_TILT_LO), 0, 1);
		pev->controller[0] = pev->controller[1] = (byte)(share * 255 + 0.5f);
	}
	const int want = rotor > 0.01f && t.seqDrive >= 0 ? t.seqDrive : t.seqIdle;
	const int rate = want == t.seqDrive ? (int)(Clamp(rotor, 0.0625f, 1) * 16 + 0.5f) : 0;
	if (want >= 0 && (pev->sequence != want || rate != m_air.rate))
	{
		if (pev->sequence != want)
		{
			pev->sequence = want;
			pev->frame = 0;
			ResetSequenceInfo();
		}
		else
			StudioFrameAdvance(); // the frame it has reached, before the rate changes under it
		m_air.rate = rate;
		pev->framerate = rate / 16.0f;
		pev->animtime = gpGlobals->time;
	}
}

// The rotor's loop, its pitch and loudness by its speed.
void CH9Vehicle::AirSounds()
{
	const Type& t = T();
	if (!s_a.idle[m_iType])
		return;
	const float rotor = m_air.b.rotor, now = gpGlobals->time;
	const int engine = rotor > 0.02f ? 1 : 0;
	const int pitch = 45 + (int)(60 * rotor) + (int)(8 * Clamp(m_air.b.collective, 0, 1));
	const float vol = Clamp(0.25f + 0.75f * rotor, 0.25f, 1.0f);
	if (engine != m_iEngine)
	{
		if (m_iEngine)
			STOP_SOUND(edict(), CHAN_STATIC, t.sndIdle);
		if (engine)
			EMIT_SOUND_DYN(edict(), CHAN_STATIC, t.sndIdle, vol, ATTN_NORM * 0.35f, 0, pitch);
		m_iEngine = engine;
		m_iEnginePitch = pitch;
		m_flMoveVol = vol;
	}
	else if (engine && now >= m_flNextSound && (abs(pitch - m_iEnginePitch) >= 3 || fabsf(vol - m_flMoveVol) >= 0.08f))
	{
		EMIT_SOUND_DYN(edict(), CHAN_STATIC, t.sndIdle, vol, ATTN_NORM * 0.35f, SND_CHANGE_PITCH | SND_CHANGE_VOL, pitch);
		m_iEnginePitch = pitch;
		m_flMoveVol = vol;
		m_flNextSound = now + H9VEH_SND_GAP;
	}
}

// A wreck still in the air falls (and trails smoke) until it lies on something. True while it falls: the think comes again at once.
bool CH9Vehicle::AirWreckFall()
{
	if (m_air.b.grounded && h9heli::Len(m_air.b.vel) < 1)
		return false;
	const float now = gpGlobals->time;
	const float dt = Clamp(now - m_air.lastFall, 0, 0.1f);
	m_air.lastFall = now;
	if (dt > 0)
	{
		const h9heli::Spec& s = h9heli::SpecOf(m_iType);
		CH9HeliWorld world(edict());
		h9heli::Events ev;
		m_air.b.rotor = 0;
		m_air.b.collective = 0;
		m_air.b.yawRate = 70; // it turns as it falls
		h9heli::FlyStep(s, AirEnv(), world, m_air.b, h9heli::InputOf(0, 0, false), dt, ev);
		AirHold();
		m_mo = Motion();
		FitBox();
		if (ev.landed > 150 || ev.struck > 150)
			Emit(edict(), CHAN_BODY, SND_HIT, 1.0f, ATTN_NORM * 0.5f, 70);
		if (now >= m_air.nextFx)
		{
			m_air.nextFx = now + 0.12f;
			const Vector at = pev->origin + Vector(0, 0, T().height * 0.6f);
			MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, at);
			WRITE_BYTE(TE_SMOKE);
			WRITE_COORD(at.x);
			WRITE_COORD(at.y);
			WRITE_COORD(at.z);
			WRITE_SHORT(s_a.smoke);
			WRITE_BYTE(RANDOM_LONG(30, 45));
			WRITE_BYTE(10);
			MESSAGE_END();
		}
	}
	pev->nextthink = now + H9VEH_RIDE_THINK;
	return true;
}

// ---- for tests and demos: the server's console ------------------------------------------------------------------------------------

static CH9Vehicle* H9Heli_Arg(int n, bool wreckToo = false)
{
	if (CMD_ARGC() <= n)
		return NULL;
	const int index = strcmp(CMD_ARGV(n), "last") == 0 ? s_heliLast : atoi(CMD_ARGV(n));
	edict_t* ent = index > gpGlobals->maxClients && index < gpGlobals->maxEntities ? INDEXENT(index) : NULL;
	CH9Vehicle* v = ent && !ent->free && ent->pvPrivateData ? VehicleOf(CBaseEntity::Instance(ent)) : NULL;
	return v && v->IsAir() && (wreckToo || !v->IsWreck()) ? v : NULL;
}

// h9_heli_spawn <x> <y> <z> [yaw] [side] [air]: a helicopter on the ground under that point; with "air", where it is put.
static void H9Heli_CmdSpawn()
{
	if (CMD_ARGC() < 4)
	{
		g_engfuncs.pfnServerPrint("usage: h9_heli_spawn <x> <y> <z> [yaw] [side 0-2] [air]\n");
		return;
	}
	edict_t* ent = CREATE_NAMED_ENTITY(MAKE_STRING("h9_veh_heli"));
	if (FNullEnt(ent))
	{
		g_engfuncs.pfnServerPrint("h9_heli_spawn: no h9_veh_heli\n");
		return;
	}
	ent->v.origin = Vector((float)atof(CMD_ARGV(1)), (float)atof(CMD_ARGV(2)), (float)atof(CMD_ARGV(3)));
	if (!(CMD_ARGC() > 6 && strcmp(CMD_ARGV(6), "air") == 0))
	{
		TraceResult down;
		UTIL_TraceHull(ent->v.origin + Vector(0, 0, 32), ent->v.origin + Vector(0, 0, -8192), ignore_monsters, large_hull, ent, &down);
		if (!down.fStartSolid && down.flFraction < 1)
			ent->v.origin.z = down.vecEndPos.z - 32 + 1;
	}
	ent->v.angles = Vector(0, CMD_ARGC() > 4 ? (float)atof(CMD_ARGV(4)) : 0, 0);
	if (CMD_ARGC() > 5)
	{
		char side[8];
		snprintf(side, sizeof(side), "%d", atoi(CMD_ARGV(5)));
		KeyValueData kv = {(char*)"h9_veh_heli", (char*)"side", side, 0};
		DispatchKeyValue(ent, &kv);
	}
	const int index = ENTINDEX(ent);
	DispatchSpawn(ent);
	char line[160];
	if (ent->free || !ent->pvPrivateData || (ent->v.flags & FL_KILLME))
		snprintf(line, sizeof(line), "h9_heli_spawn: it did not spawn (a Strategy map, and its model on disk?)\n");
	else
		s_heliLast = index, snprintf(line, sizeof(line), "h9_heli_spawn: helicopter %d at %.0f %.0f %.0f\n", index, ent->v.origin.x, ent->v.origin.y, ent->v.origin.z);
	g_engfuncs.pfnServerPrint(line);
}

// h9_heli_fly <helicopter> <buttons> [look yaw] | h9_heli_fly <helicopter> off: with nobody aboard, it is flown as by a pilot who
// holds those keys (in_buttons.h's bits: 2 jump, 4 duck, 8 W, 16 S, 512 A, 1024 D) and looks that way.
static void H9Heli_CmdFly()
{
	CH9Vehicle* v = H9Heli_Arg(1);
	if (!v || CMD_ARGC() < 3)
	{
		g_engfuncs.pfnServerPrint("usage: h9_heli_fly <helicopter> <buttons|off> [look yaw]\n");
		return;
	}
	v->AirHeld(strcmp(CMD_ARGV(2), "off") != 0, atoi(CMD_ARGV(2)), CMD_ARGC() > 3 ? (float)atof(CMD_ARGV(3)) : -1, false);
}

// h9_heli_demo <helicopter>: with nobody aboard it flies a minute's set flight (up, a dash, a turn, a climb, a hover, down with duck
// held, up again, then let go from height) and says where it is twice a second in the server's console, with the flight's own cost.
static void H9Heli_CmdDemo()
{
	CH9Vehicle* v = H9Heli_Arg(1);
	if (!v)
	{
		g_engfuncs.pfnServerPrint("usage: h9_heli_demo <helicopter>\n");
		return;
	}
	v->AirHeld(true, 0, -1, true);
}

// h9_heli_state <helicopter>: one line of where it is and how it flies (a test's telemetry, through rcon). A wreck answers too, and
// says so: what ended it is "hurt by" (its own number: a crash).
static void H9Heli_CmdState()
{
	CH9Vehicle* v = H9Heli_Arg(1, true);
	if (!v)
	{
		g_engfuncs.pfnServerPrint("h9_heli_state: none\n");
		return;
	}
	v->AirSay("h9_heli_state", gpGlobals->time, v->IsWreck() ? "; WRECK" : "");
}

void CH9Vehicle::AirSay(const char* what, float t, const char* tail)
{
	const h9heli::Body& b = m_air.b;
	char line[360];
	CBaseEntity* pBy = m_hLastAttacker; // who last hurt it (itself: a crash), for a test to tell a crash from a shot
	snprintf(line, sizeof(line), "%s %d: t %.2f at %.1f %.1f %.1f vel %.0f %.0f %.0f yaw %.1f pitch %.1f roll %.1f coll %.2f rotor %.2f %s"
		" health %.0f seats %x ceiling %.0f; step %.1f us (%d steps); hurt by %d%s\n", what, entindex(), t, b.origin.x, b.origin.y, b.origin.z, b.vel.x,
		b.vel.y, b.vel.z, b.yaw, b.pitch, b.roll, b.collective, b.rotor, b.grounded ? "down" : "up", pev->health, (int)Occupied(), AirEnv().ceiling,
		m_air.steps ? m_air.stepSeconds / m_air.steps * 1e6 : 0.0, m_air.steps, pBy ? pBy->entindex() : 0, tail);
	g_engfuncs.pfnServerPrint(line);
}

void CH9Vehicle::AirHeld(bool on, int buttons, float look, bool demo)
{
	m_air.held = on;
	m_air.heldButtons = buttons;
	m_air.heldLook = look >= 0 ? h9heli::LookOfYaw(look) : 0;
	m_air.demoFrom = on && demo ? gpGlobals->time : -1;
	m_air.demoSaid = -1;
	m_air.demoYaw = m_flYaw;
	if (demo)
		m_air.stepSeconds = 0, m_air.steps = 0;
	pev->nextthink = gpGlobals->time;
}

// The demo's keys by its time, and its line in the console (the legs of heli_test's csv flight, from where it stands and as it heads).
void CH9Vehicle::AirDemo()
{
	static const struct
	{
		float seconds;
		int buttons;
		float turn; // the look, from the heading it began with
	} legs[] = {{7, IN_JUMP, 0}, {5, IN_FORWARD, 0}, {7, IN_FORWARD, 100}, {3, IN_FORWARD | IN_JUMP, 180}, {5, 0, 180}, {4, IN_FORWARD, 215},
		{6, 0, 215}, {12, IN_DUCK, 215}, {3, 0, 215}, {9, IN_JUMP, 0}, {4, IN_FORWARD, 0}};
	const float t = gpGlobals->time - m_air.demoFrom;
	float at = 0;
	m_air.held = false; // past the last leg: nobody at the stick, until it is down
	for (const auto& leg : legs)
	{
		if (t >= at && t < at + leg.seconds)
		{
			m_air.held = true;
			m_air.heldButtons = leg.buttons;
			m_air.heldLook = h9heli::LookOfYaw(m_air.demoYaw + leg.turn);
		}
		at += leg.seconds;
	}
	const bool over = !m_air.held && m_air.b.grounded && t > at + 1;
	if (t >= m_air.demoSaid + 0.5f || over)
	{
		m_air.demoSaid = t;
		AirSay("h9_heli_demo", t, over ? "; over" : "");
	}
	if (over)
		m_air.demoFrom = -1;
}
