// msscript: Classic's server-side effects ("effect glow|beam|tempent|screenshake|screenfade|decal"), sent as the
// engine's own temp entities and messages, which every TS client draws (the web client and old ones too).
//
// Classic's ScriptedEffect (server/Effects/mseffects.cpp, BerntA's GPLv3 tree) is the reference for what the
// scripts expect; the code is our own and lighter:
//   glow            a table here, not an entity per glow: the target's glow shell, its fade, the old look given back
//   beam point/end  a temp entity beam with its lifetime (no edict) when it has one; else an entity, as below
//   beam ents/vector an entity the clients draw as a beam (FL_CUSTOMENTITY, what TS's AddToFullPack sends as one),
//                   kept in the interpreter's table so that "effect beam update <id>" finds it; relinked here
//   beam follow     TE_BEAMFOLLOW
//   tempent gibs|spray|trail  TE_BREAKMODEL, TE_SPRAY, TE_SPRITETRAIL, Classic's values
//   screenshake     the engine's ScreenShake, to the players near
//   screenfade      TS's TSFade (the TS client sets the engine's fade itself every frame, so a ScreenFade never
//                   shows): the fade is driven from here, a level at a time
//   decal           TE_WORLDDECAL / TE_WORLDDECALHIGH
// Budgets (the table below) keep effects from using up edicts or the clients' bandwidth: oldest first goes.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Script.h"
#include "Global.h"
#include "customentity.h"
#include "shake.h"
#include "msfx.h"

//
// The budgets, in one place
//
#define FX_MAX_EDICTS 64			  // effect entities at once in the map: sprites, models, beams
#define FX_MAX_PER_SCRIPT 12		  // of those, made by one script (a monster's, a client script's)
#define FX_MAX_GHOSTS 16			  // ghost trail models at once (sfx_motionblur's, made in game_prerender)
#define FX_MAX_GHOSTS_PER_SCRIPT 2	  // of those, one projectile's
#define FX_EDICT_RESERVE 128		  // never made while fewer edicts than this are left free in the server
#define FX_TE_PER_SECOND 200		  // temp entity messages a second (effect, cleffect light): the rest are dropped
#define FX_TE_BURST 60				  // of which at once
#define FX_MAX_GLOWS 64				  // glowing entities at once (no edicts: a table)
#define FX_FADE_STEP 0.1f			  // a changing fade is sent at this rate; a steady one every FX_FADE_HOLD
#define FX_FADE_HOLD 0.4f
#define FX_MAX_PLAYERS (MAXPLAYERS + 1)

void MSHost_Bind(edict_t *pEdict, CBaseEntity *pEnt);
CBaseEntity *MSHost_Unbind(edict_t *pEdict);
void *MSHost_Private(edict_t *pent);

static int s_MsgShake, s_MsgFade, s_MsgTSFade;
void MSFx_SetMessages(int Shake, int Fade, int TSFade)
{
	s_MsgShake = Shake;
	s_MsgFade = Fade;
	s_MsgTSFade = TSFade;
}

// What was done, for msscript_status and the harness
static struct
{
	int TE[128];	 // sent, by TE_ type
	int TEDropped;	 // over the budget
	int Glows, Shakes, FadesSent, Beams, BeamTEs, Models, Sprites, Ghosts;
	int Evicted;	 // removed to make room
	int Refused;	 // not made: the server's edicts were short, or a model was not precached
} s_Stats;

static void Told(const char *Kind, const char *Script)
{
	static msstringlist s_Told;
	for (int i = 0; i < s_Told.size(); i++)
		if (s_Told[i] == Kind)
			return;
	s_Told.add(Kind);
	ALERT(at_console, "msscript: effect %s is not made (%s)\n", Kind, Script);
}

//
// The temp entity budget: a bucket refilled at FX_TE_PER_SECOND
//
static float s_TEBucket = FX_TE_BURST, s_TEBucketTime;
bool MSFx_TEAllowed(int TEType)
{
	if (s_TEBucket < 1)
	{
		s_Stats.TEDropped++;
		return false;
	}
	s_TEBucket -= 1;
	if (TEType >= 0 && TEType < 128)
		s_Stats.TE[TEType]++;
	return true;
}

// A model or sprite the engine has (precached): an unprecached one would be a late precache sent to every client
struct fxmodel_t
{
	msstring Name;
	int Index;
};
static mslist<fxmodel_t> s_Models;
static int ModelIndex(const char *pszName)
{
	for (int i = 0; i < s_Models.size(); i++)
		if (s_Models[i].Name == pszName)
			return s_Models[i].Index;
	fxmodel_t m;
	m.Name = pszName;
	m.Index = MODEL_INDEX(pszName);
	if (m.Index <= 0)
		ALERT(at_console, "msscript: effect model %s is not precached: not drawn\n", pszName);
	s_Models.add(m);
	return m.Index;
}
int MSFx_ModelIndex(const char *pszName) { return ModelIndex(pszName); }
// sprites/x.spr, models/x.mdl from a script's short name; a name with its folder stays as it is
static msstring FullName(msstring_ref pszName)
{
	msstring Name = pszName;
	if (Name.starts_with("models/") || Name.starts_with("sprites/"))
		return Name;
	return GetFullResourceName(pszName);
}

//
// The effect entities
//
class CMSFxBeam : public CBaseEntity
{
};
static fxent_t s_Fx[FX_MAX_EDICTS];
static int s_FxInUse;
int MSFx_InUse() { return s_FxInUse; }

void MSFx_Remove(fxent_t &Fx)
{
	if (!Fx.Used)
		return;
	edict_t *pEdict = Fx.Ent.Get();
	if (pEdict && pEdict->free)
		pEdict = NULL;
	if (Fx.pBeam)
	{
		if (pEdict && MSHost_Private(pEdict) == Fx.pBeam)
			MSHost_Unbind(pEdict);
		delete (CMSFxBeam *)Fx.pBeam;
	}
	if (pEdict)
		REMOVE_ENTITY(pEdict);
	memset(&Fx, 0, sizeof(Fx));
	s_FxInUse--;
}

// The oldest of those that Match, never one whose setup runs
template <class F> static fxent_t *Oldest(F Match)
{
	fxent_t *pOld = NULL;
	for (int i = 0; i < FX_MAX_EDICTS; i++)
		if (s_Fx[i].Used && !s_Fx[i].Busy && Match(s_Fx[i]) && (!pOld || s_Fx[i].Made < pOld->Made))
			pOld = &s_Fx[i];
	return pOld;
}
static void Evict(fxent_t *pFx)
{
	if (!pFx)
		return;
	MSFx_Remove(*pFx);
	s_Stats.Evicted++;
}

fxent_t *MSFx_Spawn(const void *Owner, int Kind, bool Ghost, const char *Model, const Vector &Origin)
{
	if (ModelIndex(Model) <= 0)
	{
		s_Stats.Refused++;
		return NULL;
	}
	int Mine = 0, Ghosts = 0, MyGhosts = 0;
	for (int i = 0; i < FX_MAX_EDICTS; i++)
		if (s_Fx[i].Used)
		{
			Mine += s_Fx[i].Owner == Owner;
			Ghosts += s_Fx[i].Ghost;
			MyGhosts += s_Fx[i].Ghost && s_Fx[i].Owner == Owner;
		}
	if (Ghost && MyGhosts >= FX_MAX_GHOSTS_PER_SCRIPT)
		Evict(Oldest([Owner](fxent_t &f) { return f.Ghost && f.Owner == Owner; }));
	else if (Ghost && Ghosts >= FX_MAX_GHOSTS)
		Evict(Oldest([](fxent_t &f) { return f.Ghost; }));
	if (Mine >= FX_MAX_PER_SCRIPT)
		Evict(Oldest([Owner](fxent_t &f) { return f.Owner == Owner; }));
	if (s_FxInUse >= FX_MAX_EDICTS)
		Evict(Oldest([](fxent_t &f) { return true; }));

	fxent_t *pFx = NULL;
	for (int i = 0; i < FX_MAX_EDICTS && !pFx; i++)
		if (!s_Fx[i].Used)
			pFx = &s_Fx[i];
	if (!pFx || NUMBER_OF_ENTITIES() > gpGlobals->maxEntities - FX_EDICT_RESERVE)
	{
		s_Stats.Refused++;
		return NULL;
	}
	edict_t *pEdict = CREATE_ENTITY();
	if (!pEdict)
	{
		s_Stats.Refused++;
		return NULL;
	}
	static const char *s_Class[] = {"msscript_sprite", "msscript_model", "msscript_beam"};
	pEdict->v.classname = MAKE_STRING(s_Class[Kind]);
	SET_MODEL(pEdict, Model);
	UTIL_SetOrigin(&pEdict->v, Origin);
	pEdict->v.solid = SOLID_NOT;
	pEdict->v.movetype = MOVETYPE_NOCLIP;

	memset(pFx, 0, sizeof(*pFx));
	pFx->Used = true;
	pFx->Kind = Kind;
	pFx->Ghost = Ghost;
	pFx->Owner = Owner;
	pFx->Ent.Set(pEdict);
	pFx->Made = gpGlobals->time;
	s_FxInUse++;
	if (Kind == FXK_BEAM)
	{
		pFx->pBeam = new CMSFxBeam;
		MSHost_Bind(pEdict, pFx->pBeam);
		s_Stats.Beams++;
	}
	else if (Kind == FXK_MODEL)
		s_Stats.Models++, s_Stats.Ghosts += Ghost;
	else
		s_Stats.Sprites++;
	return pFx;
}

//
// Beams: an entity's fields as HL's CBeam keeps them (start in origin or the start entity, end in angles or the end
// entity, the attachments in the top bits, width in scale, noise in body, brightness in renderamt)
//
static int BeamType(entvars_t &v) { return v.rendermode & 0x0F; }
static edict_t *BeamEnt(int Field)
{
	edict_t *pEdict = INDEXENT(Field & 0x0FFF);
	return (pEdict && !pEdict->free && (Field & 0x0FFF)) ? pEdict : NULL;
}
static Vector BeamStart(entvars_t &v)
{
	edict_t *pEdict = BeamType(v) == BEAM_ENTS ? BeamEnt(v.sequence) : NULL;
	return pEdict ? pEdict->v.origin : v.origin;
}
static Vector BeamEnd(entvars_t &v)
{
	edict_t *pEdict = (BeamType(v) == BEAM_POINTS || BeamType(v) == BEAM_HOSE) ? NULL : BeamEnt(v.skin);
	return pEdict ? pEdict->v.origin : v.angles;
}
// The bounds that the clients' visibility test reads (HL's RelinkBeam); an entity beam's start follows its entity
static void BeamRelink(edict_t *pEdict)
{
	entvars_t &v = pEdict->v;
	Vector Start = BeamStart(v), End = BeamEnd(v);
	if (BeamType(v) == BEAM_ENTS)
		v.origin = Start;
	Vector Mins, Maxs;
	for (int a = 0; a < 3; a++)
	{
		Mins[a] = min(Start[a], End[a]) - v.origin[a];
		Maxs[a] = max(Start[a], End[a]) - v.origin[a];
	}
	SET_SIZE(pEdict, Mins, Maxs);
	UTIL_SetOrigin(&v, v.origin);
}
static void BeamSetStartEnt(entvars_t &v, int Idx, int Attach) { v.sequence = (Idx & 0x0FFF) | ((Attach & 0xF) << 12); v.owner = INDEXENT(Idx); }
static void BeamSetEndEnt(entvars_t &v, int Idx, int Attach) { v.skin = (Idx & 0x0FFF) | ((Attach & 0xF) << 12); v.aiment = INDEXENT(Idx); }
static void BeamSetType(entvars_t &v, int Type) { v.rendermode = (v.rendermode & 0xF0) | (Type & 0x0F); }

static int Byte(float f) { return f < 0 ? 0 : f > 255 ? 255 : (int)f; }
static int LifeByte(float Seconds) { return max(1, Byte(Seconds * 10 + 0.5f)); }
static void WriteVec(const Vector &v)
{
	WRITE_COORD(v.x);
	WRITE_COORD(v.y);
	WRITE_COORD(v.z);
}

// A beam drawn by the clients alone for its lifetime: TE_BEAMPOINTS, or TE_BEAMENTPOINT from an entity's attachment
static void BeamTE(int ModelIdx, const Vector &Start, int EndEnt, const Vector &End, int Width, const Vector &Color, int Bright, int Noise, float Life)
{
	int Type = EndEnt ? TE_BEAMENTPOINT : TE_BEAMPOINTS;
	if (!MSFx_TEAllowed(Type))
		return;
	MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, Start);
	WRITE_BYTE(Type);
	if (EndEnt)
		WRITE_SHORT(EndEnt); // TE_BEAMENTPOINT starts at the entity: Classic's beam runs the other way, drawn the same
	else
		WriteVec(Start);
	WriteVec(EndEnt ? Start : End);
	WRITE_SHORT(ModelIdx);
	WRITE_BYTE(0);				 // start frame
	WRITE_BYTE(0);				 // frame rate
	WRITE_BYTE(LifeByte(Life));	 // life, tenths
	WRITE_BYTE(Byte(Width));	 // width, tenths
	WRITE_BYTE(Byte(Noise));	 // noise, hundredths
	WRITE_BYTE(Byte(Color.x));
	WRITE_BYTE(Byte(Color.y));
	WRITE_BYTE(Byte(Color.z));
	WRITE_BYTE(Byte(Bright));
	WRITE_BYTE(0); // scroll speed
	MESSAGE_END();
	s_Stats.BeamTEs++;
}

static fxent_t *FindBeam(CBaseEntity *pEnt)
{
	if (!pEnt)
		return NULL;
	for (int i = 0; i < FX_MAX_EDICTS; i++)
		if (s_Fx[i].Used && s_Fx[i].pBeam == pEnt)
			return &s_Fx[i];
	return NULL;
}

#define NEEDS(n)                                                                                                     \
	if (Params.size() < (n))                                                                                         \
	{                                                                                                                \
		ALERT(at_console, "Script: %s, effect '%s' missing parameters!\n", m.ScriptFile.c_str(), Params[0].c_str()); \
		return;                                                                                                      \
	}

//
// Glows: Classic's CEntGlow as a table entry
//
struct fxglow_t
{
	bool Used;
	EHANDLE Target;
	Vector Color;
	float Amount, Start, Duration, Fade;
	int OldFx, OldAmt;
	Vector OldColor;
	bool Living;
};
static fxglow_t s_Glows[FX_MAX_GLOWS];
static void GlowEnd(fxglow_t &g, bool Restore)
{
	edict_t *pEdict = g.Target.Get();
	// Given back only while the look is still ours: another effect may have taken the entity since
	if (Restore && pEdict && !pEdict->free && pEdict->v.renderfx == kRenderFxGlowShell && pEdict->v.rendercolor == g.Color)
	{
		pEdict->v.renderfx = g.OldFx;
		pEdict->v.rendercolor = g.OldColor;
		pEdict->v.renderamt = g.OldAmt;
	}
	g.Used = false;
}
static void Glow(edict_t *pEdict, const Vector &Color, float Amount, float Duration, float Fade)
{
	entvars_t &v = pEdict->v;
	Amount = min(255.0f, max(0.0f, Amount));
	// A new glow on an entity that glows replaces the old one, keeping the look from before both; else a free entry,
	// else the oldest glow ends first
	fxglow_t *pGlow = NULL, *pFree = NULL, *pOldest = NULL;
	for (int i = 0; i < FX_MAX_GLOWS; i++)
	{
		fxglow_t &g = s_Glows[i];
		if (g.Used && g.Target.Get() == pEdict)
			pGlow = &g;
		else if (!g.Used && !pFree)
			pFree = &g;
		else if (g.Used && (!pOldest || g.Start < pOldest->Start))
			pOldest = &g;
	}
	if (!pGlow)
	{
		pGlow = pFree ? pFree : pOldest;
		if (pGlow->Used)
			GlowEnd(*pGlow, true);
		pGlow->Target.Set(pEdict);
		pGlow->OldFx = v.renderfx;
		pGlow->OldColor = v.rendercolor;
		pGlow->OldAmt = (int)v.renderamt;
	}
	v.renderfx = kRenderFxGlowShell;
	v.rendercolor = Color;
	v.renderamt = Amount;
	s_Stats.Glows++;
	if (Duration < 0) // Classic: glows forever, nothing keeps it
	{
		pGlow->Used = false;
		return;
	}
	pGlow->Used = true;
	pGlow->Color = Color;
	pGlow->Amount = Amount;
	pGlow->Start = gpGlobals->time;
	pGlow->Duration = Duration;
	pGlow->Fade = Fade;
	pGlow->Living = v.takedamage != DAMAGE_NO; // a monster or a player (Classic: the glow goes when it dies)
}
static void GlowsThink()
{
	for (int i = 0; i < FX_MAX_GLOWS; i++)
	{
		fxglow_t &g = s_Glows[i];
		if (!g.Used)
			continue;
		edict_t *pEdict = g.Target.Get();
		if (!pEdict || pEdict->free)
		{
			g.Used = false;
			continue;
		}
		float End = g.Start + g.Duration;
		if (gpGlobals->time >= End || (g.Living && (pEdict->v.deadflag != DEAD_NO || pEdict->v.health <= 0)))
		{
			GlowEnd(g, true);
			continue;
		}
		float FadeStart = End - g.Fade;
		if (gpGlobals->time >= FadeStart && g.Fade > 0 && pEdict->v.renderfx == kRenderFxGlowShell && pEdict->v.rendercolor == g.Color)
			pEdict->v.renderamt = g.Amount * (1 - min(1.0f, (gpGlobals->time - FadeStart) / g.Fade));
	}
}

//
// Screen fades: driven from here, one steady level at a time, as TS's TSFade (the TS client's own fade) carries
// a level that holds. A fade in Classic's terms: rise over In, hold, fall over Out (or stay: perm)
//
struct fxfade_t
{
	bool Active;
	Vector Color;
	float Alpha, Start, In, Hold, Out;
	bool Perm;
	int SentAlpha;
	float SentUntil, NextSend;
};
static fxfade_t s_Fades[FX_MAX_PLAYERS];
static edict_t *RealPlayer(int i)
{
	if (i < 1 || i > gpGlobals->maxClients || i >= FX_MAX_PLAYERS)
		return NULL;
	edict_t *pEdict = INDEXENT(i);
	if (!pEdict || pEdict->free || !FBitSet(pEdict->v.flags, FL_CLIENT) || FBitSet(pEdict->v.flags, FL_FAKECLIENT))
		return NULL;
	return pEdict;
}
static float FadeLevel(fxfade_t &f, float t)
{
	float u = t - f.Start;
	if (u < f.In)
		return f.Alpha * u / f.In;
	u -= f.In;
	if (u < f.Hold || f.Perm)
		return f.Alpha;
	u -= f.Hold;
	if (u < f.Out)
		return f.Alpha * (1 - u / f.Out);
	return -1; // over
}
// TSFade: duration, hold (4096ths of a second), flags, colour, alpha. Duration = hold: the level stays the whole time
static void SendLevel(edict_t *pEdict, const Vector &Color, int Alpha, float Seconds)
{
	if (s_MsgTSFade > 0)
	{
		int Units = (int)min(65535.0f, Seconds * 4096);
		MESSAGE_BEGIN(MSG_ONE, s_MsgTSFade, NULL, pEdict);
		WRITE_SHORT(Units);
		WRITE_SHORT(Units);
		WRITE_SHORT(0);
	}
	else if (s_MsgFade > 0) // another game: the engine's own fade
	{
		int Units = (int)min(65535.0f, Seconds * 4096);
		MESSAGE_BEGIN(MSG_ONE, s_MsgFade, NULL, pEdict);
		WRITE_SHORT(Units);
		WRITE_SHORT(Units);
		WRITE_SHORT(FFADE_IN);
	}
	else
		return;
	WRITE_BYTE(Byte(Color.x));
	WRITE_BYTE(Byte(Color.y));
	WRITE_BYTE(Byte(Color.z));
	WRITE_BYTE(Byte(Alpha));
	MESSAGE_END();
	s_Stats.FadesSent++;
}
static void FadesThink()
{
	float t = gpGlobals->time;
	for (int i = 1; i < FX_MAX_PLAYERS; i++)
	{
		fxfade_t &f = s_Fades[i];
		if (!f.Active)
			continue;
		edict_t *pEdict = RealPlayer(i);
		float Level = FadeLevel(f, t);
		if (!pEdict || Level < 0)
		{
			if (pEdict && f.SentUntil > t)
				SendLevel(pEdict, f.Color, 0, 0); // ended before the last level ran out: cleared
			f.Active = false;
			continue;
		}
		int Alpha = (int)(Level + 0.5f);
		bool Steady = t - f.Start >= f.In && (f.Perm || t - f.Start < f.In + f.Hold);
		if (t < f.NextSend && t < f.SentUntil - FX_FADE_STEP)
			continue;
		float Seconds = Steady ? FX_FADE_HOLD + FX_FADE_STEP : FX_FADE_STEP * 2;
		SendLevel(pEdict, f.Color, Alpha, Seconds);
		f.SentAlpha = Alpha;
		f.SentUntil = t + Seconds;
		f.NextSend = t + (Steady ? FX_FADE_HOLD : FX_FADE_STEP);
	}
}
static void Fade(int i, const Vector &Color, int Alpha, float FadeTime, float HoldTime, int Flags)
{
	if (!RealPlayer(i))
		return;
	fxfade_t &f = s_Fades[i];
	bool Out = FBitSet(Flags, FFADE_OUT);
	f.Active = true;
	f.Color = Color;
	f.Alpha = (float)Byte(Alpha);
	f.Start = gpGlobals->time;
	f.In = Out ? FadeTime : 0;	// fadeout: to the colour over the fade time, then held
	f.Hold = HoldTime;
	f.Out = Out ? 0 : FadeTime; // fadein: the colour held, then gone over the fade time
	f.Perm = FBitSet(Flags, FFADE_STAYOUT);
	f.SentAlpha = -1;
	f.NextSend = 0;
}
void MSFx_Tint(int PlayerIndex, const Vector &Color, float Alpha, float Duration, float AlphaLimit)
{
	// Classic's client: a script's tint shows only while the screen is not faded more than its limit; a steady tint
	// renewed before it ends (poison: every 0.2 s) holds, and ends a little after the last renewal
	for (int i = PlayerIndex ? PlayerIndex : 1; i <= (PlayerIndex ? PlayerIndex : gpGlobals->maxClients) && i < FX_MAX_PLAYERS; i++)
	{
		fxfade_t &f = s_Fades[i];
		float Now = f.Active ? FadeLevel(f, gpGlobals->time) : -1;
		if (Now > AlphaLimit && !(f.Color == Color && (int)f.Alpha == Byte(Alpha)))
			continue;
		if (f.Active && Now >= 0 && f.Color == Color && (int)f.Alpha == Byte(Alpha) && !f.Perm)
		{
			f.Hold = gpGlobals->time - f.Start - f.In + Duration; // renewed
			continue;
		}
		Fade(i, Color, (int)Alpha, 0.1f, Duration, FFADE_IN);
	}
}

//
// The engine's ScreenShake (HL's UTIL_ScreenShake, which Classic used): the players within the radius, on the ground
//
static void Shake(const Vector &Center, float Amplitude, float Frequency, float Duration, float Radius)
{
	if (s_MsgShake <= 0)
		return;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t *pEdict = RealPlayer(i);
		if (!pEdict || !FBitSet(pEdict->v.flags, FL_ONGROUND))
			continue;
		if (Radius > 0 && (Center - pEdict->v.origin).Length() >= Radius)
			continue;
		MESSAGE_BEGIN(MSG_ONE, s_MsgShake, NULL, pEdict);
		WRITE_SHORT((int)min(65535.0f, min(16.0f, Amplitude) * (1 << 12)));
		WRITE_SHORT((int)min(65535.0f, Duration * (1 << 12)));
		WRITE_SHORT((int)min(65535.0f, Frequency * (1 << 8)));
		MESSAGE_END();
		s_Stats.Shakes++;
	}
}

//
// effect ...
//
void CScript::ScriptedEffect(msstringlist &Params)
{
	if (!Params.size())
		return;
	msstring &Kind = Params[0];
	Vector Here = m.pScriptedEnt ? m.pScriptedEnt->pev->origin : g_vecZero;

	if (Kind == "beam")
	{
		NEEDS(4);
		msstring &Type = Params[1];
		if (Type == "update")
		{
			// beam update <id> <color|brightness|noise|start_target|end_target|start_origin|end_origin|points|remove> <value> [<attachment>]
			NEEDS(5);
			fxent_t *pFx = FindBeam(RetrieveEntity(Params[2]));
			edict_t *pEdict = pFx ? pFx->Ent.Get() : NULL;
			if (!pEdict)
				return;
			entvars_t &v = pEdict->v;
			msstring &Prop = Params[3];
			int Attach = Params.size() >= 6 ? atoi(Params[5]) : -1;
			if (Prop == "color")
				v.rendercolor = StringToVec(Params[4]);
			else if (Prop == "brightness")
				v.renderamt = Byte(atof(Params[4]));
			else if (Prop == "noise")
				v.body = atoi(Params[4]);
			else if (Prop == "end_target" || Prop == "start_target")
			{
				CBaseEntity *pTarget = RetrieveEntity(Params[4]);
				if (!pTarget)
					return;
				if (Prop == "end_target")
					BeamSetEndEnt(v, pTarget->entindex(), Attach >= 0 ? Attach : v.skin >> 12);
				else
					BeamSetStartEnt(v, pTarget->entindex(), Attach >= 0 ? Attach : v.sequence >> 12);
				BeamRelink(pEdict);
			}
			else if (Prop == "end_origin")
				v.angles = StringToVec(Params[4]), BeamRelink(pEdict);
			else if (Prop == "start_origin")
				v.origin = StringToVec(Params[4]), BeamRelink(pEdict);
			else if (Prop == "points" && Params.size() >= 6)
			{
				BeamSetType(v, BEAM_POINTS);
				v.origin = StringToVec(Params[4]);
				v.angles = StringToVec(Params[5]);
				v.sequence = v.skin = 0;
				BeamRelink(pEdict);
			}
			else if (Prop == "remove")
			{
				float Delay = atof(Params[4]);
				pFx->DieTime = gpGlobals->time + (Delay > 0 ? Delay : 0.1f);
			}
			return;
		}
		if (Type == "follow")
		{
			// beam follow <sprite> <target> <attachment> <width> <life, tenths> <brightness> <(r,g,b)>
			NEEDS(9);
			int Idx = ModelIndex(msstring("sprites/") + Params[2]);
			CBaseEntity *pTarget = RetrieveEntity(Params[3]);
			if (Idx <= 0 || !pTarget || !MSFx_TEAllowed(TE_BEAMFOLLOW))
				return;
			Vector Color = StringToVec(Params[8]);
			MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, pTarget->pev->origin);
			WRITE_BYTE(TE_BEAMFOLLOW);
			WRITE_SHORT(pTarget->entindex() | ((atoi(Params[4]) & 0xF) << 12));
			WRITE_SHORT(Idx);
			WRITE_BYTE(Byte(atof(Params[6]))); // Classic's number as it is: tenths of a second
			WRITE_BYTE(Byte(atoi(Params[5])));
			WRITE_BYTE(Byte(Color.x));
			WRITE_BYTE(Byte(Color.y));
			WRITE_BYTE(Byte(Color.z));
			WRITE_BYTE(Byte(atoi(Params[7])));
			MESSAGE_END();
			return;
		}

		// beam end   <sprite> <width> <start> <target> <attachment> <(r,g,b)> <brightness> <noise> <duration>
		// beam point <sprite> <width> <start> <end> <(r,g,b)> <brightness> <noise> <duration>
		// beam vector (as point, and its id kept)
		// beam ents  <sprite> <width> <target1> <attachment1> <target2> <attachment2> <(r,g,b)> <brightness> <noise> <duration>
		int BType = Type == "end" ? BEAM_ENTPOINT : Type == "point" ? BEAM_POINTS : Type == "ents" ? BEAM_ENTS : Type == "vector" ? 100 : -1;
		if (BType < 0)
		{
			Told((Kind + " " + Type).c_str(), m.ScriptFile.c_str());
			return;
		}
		NEEDS(BType == BEAM_ENTS ? 12 : BType == BEAM_ENTPOINT ? 11 : 10);
		msstring Sprite = msstring("sprites/") + Params[2];
		int Width = atoi(Params[3]);
		int n = 4;
		Vector Start, End;
		CBaseEntity *pStart = NULL, *pEnd = NULL;
		int StartAtt = 0, EndAtt = 0;
		if (BType == BEAM_ENTPOINT)
		{
			Start = StringToVec(Params[n++]);
			pEnd = RetrieveEntity(Params[n++]);
			EndAtt = atoi(Params[n++]);
			if (!pEnd)
				return;
		}
		else if (BType == BEAM_ENTS)
		{
			pStart = RetrieveEntity(Params[n++]);
			StartAtt = atoi(Params[n++]);
			pEnd = RetrieveEntity(Params[n++]);
			EndAtt = atoi(Params[n++]);
			if (!pStart || !pEnd)
			{
				ALERT(at_console, "Script: %s, effect beam ent got NULL for entity: %s!\n", m.ScriptFile.c_str(), Params[n - 1].c_str());
				return;
			}
		}
		else
		{
			Start = StringToVec(Params[n++]);
			End = StringToVec(Params[n++]);
		}
		Vector Color = StringToVec(Params[n++]);
		int Bright = atoi(Params[n++]);
		int Noise = atoi(Params[n++]);
		float Life = atof(Params[n]);

		// point and end keep no id: with a lifetime the clients draw them alone
		if ((BType == BEAM_POINTS || BType == BEAM_ENTPOINT) && Life > 0 && Life <= 25.5f)
		{
			int Idx = ModelIndex(Sprite);
			if (Idx > 0)
				BeamTE(Idx, Start, pEnd ? pEnd->entindex() | ((EndAtt & 0xF) << 12) : 0, End, Width, Color, Bright, Noise, Life);
			return;
		}

		fxent_t *pFx = MSFx_Spawn(this, FXK_BEAM, false, Sprite, BType == BEAM_ENTS ? pStart->pev->origin : Start);
		edict_t *pEdict = pFx ? pFx->Ent.Get() : NULL;
		if (!pEdict)
			return;
		entvars_t &v = pEdict->v;
		v.flags |= FL_CUSTOMENTITY;
		v.rendercolor = Vector(255, 255, 255);
		v.renderamt = 255;
		v.body = 0;
		v.frame = 0;
		v.animtime = 0;
		v.scale = Byte(Width);
		v.skin = v.sequence = 0;
		v.rendermode = 0;
		BeamSetType(v, BType == 100 ? BEAM_POINTS : BType);
		if (BType == BEAM_ENTPOINT)
			BeamSetEndEnt(v, pEnd->entindex(), EndAtt);
		else if (BType == BEAM_ENTS)
		{
			BeamSetStartEnt(v, pStart->entindex(), StartAtt);
			BeamSetEndEnt(v, pEnd->entindex(), EndAtt);
		}
		else
			v.angles = End;
		BeamRelink(pEdict);
		v.rendercolor = Color;
		v.renderamt = Byte(Bright);
		v.body = Byte(Noise);
		if (Life > 0)
			pFx->DieTime = gpGlobals->time + Life;
		if (BType == BEAM_ENTS || BType == 100)
		{
			if (m.pScriptedEnt)
				m.pScriptedEnt->StoreEntity(pFx->pBeam, ENT_LASTCREATED);
			SetVar("G_LAST_BEAM_ID", EntToString(pFx->pBeam), true);
		}
	}
	else if (Kind == "tempent")
	{
		NEEDS(2);
		msstring &Type = Params[1];
		int TEType = Type == "gibs" ? TE_BREAKMODEL : Type == "spray" ? TE_SPRAY : Type == "trail" ? TE_SPRITETRAIL : -1;
		if (TEType < 0)
		{
			Told((Kind + " " + Type).c_str(), m.ScriptFile.c_str());
			return;
		}
		NEEDS(TEType == TE_BREAKMODEL ? 9 : TEType == TE_SPRAY ? 8 : 10);
		int Idx = ModelIndex(FullName(Params[2]));
		if (Idx <= 0 || !MSFx_TEAllowed(TEType))
			return;
		Vector Pos = StringToVec(Params[3]);
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, m.pScriptedEnt ? Here : Pos);
		WRITE_BYTE(TEType);
		WriteVec(Pos);
		if (TEType == TE_BREAKMODEL)
		{
			// gibs <model> <origin> <size> <velocity> <randomness> <count> <life, tenths>
			WriteVec(StringToVec(Params[4]));
			WriteVec(StringToVec(Params[5]));
			WRITE_BYTE(Byte(atoi(Params[6])));
			WRITE_SHORT(Idx);
			WRITE_BYTE(Byte(atoi(Params[7])));
			WRITE_BYTE(Byte(atof(Params[8])));
			WRITE_BYTE(TEFIRE_FLAG_ALPHA);
		}
		else if (TEType == TE_SPRAY)
		{
			// spray <sprite|model> <origin> <direction> <count> <speed> <noise>
			WriteVec(StringToVec(Params[4]));
			WRITE_SHORT(Idx);
			WRITE_BYTE(Byte(atoi(Params[5])));
			WRITE_BYTE(Byte(atoi(Params[6])));
			WRITE_BYTE(Byte(atoi(Params[7])));
			WRITE_BYTE(TEFIRE_FLAG_ALPHA);
		}
		else
		{
			// trail <sprite> <origin> <destination> <count> <life, tenths> <scale, tenths> <speed, tens> <randomness, tens>
			WriteVec(StringToVec(Params[4]));
			WRITE_SHORT(Idx);
			WRITE_BYTE(Byte(atoi(Params[5])));
			WRITE_BYTE(Byte(atoi(Params[6])));
			WRITE_BYTE(Byte(atoi(Params[7])));
			WRITE_BYTE(Byte(atoi(Params[8])));
			WRITE_BYTE(Byte(atoi(Params[9])));
		}
		MESSAGE_END();
	}
	else if (Kind == "screenshake")
	{
		// screenshake <origin> <amplitude> <frequency> <duration> <radius>
		NEEDS(6);
		Shake(StringToVec(Params[1]), atof(Params[2]), atof(Params[3]), atof(Params[4]), atof(Params[5]));
	}
	else if (Kind == "screenfade")
	{
		// screenfade <target|all> <fade time> <hold time> <(r,g,b)> <alpha> [fadein|fadeout|noblend|perm]
		NEEDS(6);
		int Flags = FFADE_IN;
		if (Params.size() >= 7)
		{
			if (Params[6].contains("fadeout"))
				Flags |= FFADE_OUT;
			if (Params[6].contains("perm"))
				Flags |= FFADE_STAYOUT;
			// noblend (FFADE_MODULATE): TS's client draws every fade blended
		}
		Vector Color = StringToVec(Params[4]);
		if (Params[1] == "all")
		{
			for (int i = 1; i <= gpGlobals->maxClients; i++)
				Fade(i, Color, atoi(Params[5]), atof(Params[2]), atof(Params[3]), Flags);
			return;
		}
		CBaseEntity *pEntity = RetrieveEntity(Params[1]);
		if (pEntity && pEntity->IsPlayer())
			Fade(pEntity->entindex(), Color, atoi(Params[5]), atof(Params[2]), atof(Params[3]), Flags);
	}
	else if (Kind == "glow")
	{
		// glow <target> <(r,g,b)> <amount> <duration, -1 for ever> <fade duration>
		NEEDS(6);
		CBaseEntity *pTarget = RetrieveEntity(Params[1]);
		if (!pTarget)
			return;
		Glow(pTarget->edict(), StringToVec(Params[2]), atof(Params[3]), atof(Params[4]), atof(Params[5]));
	}
	else if (Kind == "decal")
	{
		// decal <origin> <decal index>
		NEEDS(3);
		int Idx = atoi(Params[2]);
		int Type = Idx > 255 ? TE_WORLDDECALHIGH : TE_WORLDDECAL;
		if (!MSFx_TEAllowed(Type))
			return;
		MESSAGE_BEGIN(MSG_BROADCAST, SVC_TEMPENTITY);
		WRITE_BYTE(Type);
		WriteVec(StringToVec(Params[1]));
		WRITE_BYTE(Idx > 255 ? Idx - 256 : Idx);
		MESSAGE_END();
	}
	else
		Told(Kind.c_str(), m.ScriptFile.c_str());
}

//
// Every frame
//
void MSFx_Think()
{
	float t = gpGlobals->time;
	s_TEBucket = min((float)FX_TE_BURST, s_TEBucket + max(0.0f, t - s_TEBucketTime) * FX_TE_PER_SECOND);
	s_TEBucketTime = t;

	static float s_NextRelink;
	bool Relink = t >= s_NextRelink || t < s_NextRelink - 1;
	if (Relink)
		s_NextRelink = t + FX_RENDER_INTERVAL;

	float g = CVAR_GET_FLOAT("sv_gravity");
	for (int i = 0; i < FX_MAX_EDICTS; i++)
	{
		fxent_t &Fx = s_Fx[i];
		if (!Fx.Used)
			continue;
		edict_t *pEdict = Fx.Ent.Get();
		if (!pEdict || pEdict->free || (Fx.DieTime && t >= Fx.DieTime) || (Fx.DieWith && !BeamEnt(Fx.DieWith)))
		{
			MSFx_Remove(Fx);
			continue;
		}
		entvars_t &v = pEdict->v;
		if (Fx.Kind == FXK_BEAM)
		{
			int Type = BeamType(v);
			if (Relink && (Type == BEAM_ENTS || Type == BEAM_ENTPOINT))
			{
				// A beam whose entity is gone goes with it (Classic's stayed for the rest of the map)
				if ((Type == BEAM_ENTS && !BeamEnt(v.sequence)) || !BeamEnt(v.skin))
					MSFx_Remove(Fx);
				else
					BeamRelink(pEdict);
			}
			continue;
		}
		if (Fx.Gravity)
			v.velocity.z -= Fx.Gravity * g * gpGlobals->frametime;
		if (v.framerate && Fx.Frames > 1)
			v.frame = fmod(v.frame + v.framerate * gpGlobals->frametime, (float)Fx.Frames);
		if (Fx.FadeTime > 0)
			v.renderamt = Fx.FadeFrom * max(0.0f, 1 - (t - Fx.FadeStart) / Fx.FadeTime);
	}
	GlowsThink();
	FadesThink();
}

void MSFx_MapEnd()
{
	// The map's edicts go with the map: only the interpreter's objects for them are let go
	for (int i = 0; i < FX_MAX_EDICTS; i++)
	{
		fxent_t &Fx = s_Fx[i];
		if (Fx.Used && Fx.pBeam)
		{
			edict_t *pEdict = Fx.Ent.Get();
			if (pEdict)
				MSHost_Unbind(pEdict);
			delete (CMSFxBeam *)Fx.pBeam;
		}
		memset(&Fx, 0, sizeof(Fx));
	}
	s_FxInUse = 0;
	memset(s_Glows, 0, sizeof(s_Glows));
	memset(s_Fades, 0, sizeof(s_Fades));
	s_Models.clearitems();
	s_TEBucket = FX_TE_BURST;
	s_TEBucketTime = 0;
}

void MSFx_Status()
{
	static const struct
	{
		int Type;
		const char *Name;
	} s_Names[] = {{TE_BEAMPOINTS, "beampoints"}, {TE_BEAMENTPOINT, "beamentpoint"}, {TE_BEAMFOLLOW, "beamfollow"},
		{TE_BREAKMODEL, "breakmodel"}, {TE_SPRAY, "spray"}, {TE_SPRITETRAIL, "spritetrail"}, {TE_DLIGHT, "dlight"},
		{TE_WORLDDECAL, "worlddecal"}, {TE_WORLDDECALHIGH, "worlddecalhigh"},
		{TE_SPARKS, "sparks"}}; // the shield's break (plugin/shield.cpp)
	char Text[512];
	int Len = _snprintf(Text, sizeof(Text), "msscript: effects: te");
	for (int i = 0; i < ARRAYSIZE(s_Names); i++)
		if (s_Stats.TE[s_Names[i].Type])
			Len += _snprintf(Text + Len, sizeof(Text) - Len, " %s %d", s_Names[i].Name, s_Stats.TE[s_Names[i].Type]);
	_snprintf(Text + Len, sizeof(Text) - Len,
		", %d dropped; glows %d, shakes %d, fade levels %d, beam entities %d, beam temp entities %d, sprites %d, models %d (ghosts %d); "
		"%d in use of %d, %d removed for room, %d refused\n",
		s_Stats.TEDropped, s_Stats.Glows, s_Stats.Shakes, s_Stats.FadesSent, s_Stats.Beams, s_Stats.BeamTEs, s_Stats.Sprites,
		s_Stats.Models, s_Stats.Ghosts, s_FxInUse, FX_MAX_EDICTS, s_Stats.Evicted, s_Stats.Refused);
	Text[sizeof(Text) - 1] = 0;
	(*g_engfuncs.pfnServerPrint)(Text);
}
