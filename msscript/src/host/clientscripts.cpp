// msscript: Classic's client scripts, run on the server.
//
// In Classic, "clientevent new <target> <script>" sends a script to the players' clients, and the client library
// runs its [client] events and draws what they ask ("cleffect"). A TS client has no such library, so the plugin
// runs those scripts here, as the client would (same events, same timing), and draws with what every GoldSrc
// client already understands:
//   cleffect light ...            a TE_DLIGHT message (a dynamic light, the same radius, colour and duration)
//   cleffect tempent sprite|model a short-lived entity (the same sprite or model, scale, colour, render mode,
//                                 animation, angles, body, velocity, gravity, fade), removed when Classic's would die,
//                                 under the effect entities' budget (host/effects.cpp)
//   cleffect beam_points ...      a TE_BEAMPOINTS message (the same sprite, width, noise, brightness, colour, life)
//   game_prerender                for scripts that have it (Classic's "setcallback render enable"), at a throttled
//                                 rate (FX_RENDER_INTERVAL), so lights that follow an entity and ghost trails move
//   game.cleffect.screenfade.*    read after each event: the player's screen tint (poison, disease)
// The rest of cleffect is reported once per kind.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Script.h"
#include "Global.h"
#include "msfx.h"

void MSHost_Bind(edict_t *pEdict, CBaseEntity *pEnt);

// A client script and the players who would have it
struct clientscript_t
{
	CScript *Script;
	int TargetIndex;   // 0: every player; else the one player's entity index
	bool InSight;	   // all_in_sight: those who could see where it was sent from
	Vector SentFrom;
	bool Render;	   // has game_prerender
};
static mslist<clientscript_t *> s_Scripts; // pointers: an event may add scripts while another runs
static clientscript_t *s_Running; // the one whose events are running, for its effects' audience
static bool s_InRender;			  // its game_prerender runs: what it makes is a per-frame trail

// Who receives an effect at Origin
static void BeginEffect(const Vector &Origin)
{
	clientscript_t *cs = s_Running;
	if (cs && cs->TargetIndex)
		MESSAGE_BEGIN(MSG_ONE, SVC_TEMPENTITY, NULL, INDEXENT(cs->TargetIndex));
	else if (cs && cs->InSight)
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, cs->SentFrom);
	else
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, Origin);
}

// Classic's client reads the script's tint each frame (client/ms/hudscript.cpp Effects_GetFade); here after its events
static void CheckFade(clientscript_t &cs)
{
	CScript &S = *cs.Script;
	if (!atoi(S.GetVar("game.cleffect.screenfade.newfade")))
		return;
	S.SetVar("game.cleffect.screenfade.newfade", "0");
	float Limit = S.VarExists("game.cleffect.screenfade.alphalimit") ? atof(S.GetVar("game.cleffect.screenfade.alphalimit")) : 255;
	MSFx_Tint(cs.TargetIndex, StringToVec(S.GetVar("game.cleffect.screenfade.color")), atof(S.GetVar("game.cleffect.screenfade.alpha")),
		atof(S.GetVar("game.cleffect.screenfade.duration")), Limit);
}

static void RunEvent(clientscript_t &cs, msstring_ref EventName, msstringlist *Params)
{
	clientscript_t *Was = s_Running;
	s_Running = &cs;
	cs.Script->RunScriptEventByName(EventName, Params);
	s_Running = Was;
	CheckFade(cs);
}

void MSHost_SendClientScript(CScript &From, scriptsendcmd_t &SendCmd)
{
	// What Classic's client does with the message (client/MasterSword/hudscript.cpp)
	if (SendCmd.MsgType == "new")
	{
		clientscript_t *cs = msnew clientscript_t;
		cs->TargetIndex = 0;
		cs->InSight = false;
		cs->Render = false;
		cs->SentFrom = From.m.pScriptedEnt ? From.m.pScriptedEnt->pev->origin : g_vecZero;
		if (SendCmd.MsgTarget == "all_in_sight")
			cs->InSight = true;
		else if (SendCmd.MsgTarget != "all")
		{
			CBaseEntity *pEntity = From.RetrieveEntity(SendCmd.MsgTarget);
			if (!pEntity || !pEntity->IsPlayer())
			{
				delete cs;
				return;
			}
			cs->TargetIndex = pEntity->entindex();
		}

		cs->Script = msnew CScript();
		cs->Script->m.ClientSide = true;
		if (!cs->Script->Spawn(SendCmd.ScriptName, NULL, NULL))
		{
			delete cs->Script;
			delete cs;
			return;
		}
		cs->Script->m.UniqueID = SendCmd.UniqueID;
		// Classic runs game_prerender once a script asks ("setcallback render enable", which needs an entity the
		// scripts here do not have): every script with the event asks for it in client_activate
		cs->Render = cs->Script->EventByName("game_prerender") != NULL;
		s_Scripts.add(cs);
		clientscript_t *Was = s_Running;
		s_Running = cs;
		cs->Script->RunScriptEvents(); // its unnamed events start (repeatdelay)
		s_Running = Was;
		RunEvent(*cs, "client_activate", &SendCmd.Params);
	}
	else
	{
		for (int i = 0; i < s_Scripts.size(); i++)
		{
			clientscript_t &cs = *s_Scripts[i];
			if (cs.Script->m.UniqueID != SendCmd.UniqueID)
				continue;
			if (SendCmd.MsgType == "remove")
				cs.Script->m.RemoveNextFrame = true;
			else if (SendCmd.Params.size())
			{
				// Classic sends the event name first, then its parameters, also set as PARAM1...
				msstringlist Params;
				for (int p = 1; p < SendCmd.Params.size(); p++)
					Params.add(SendCmd.Params[p]);
				for (int p = 0; p < Params.size(); p++)
					cs.Script->SetVar(msstring("PARAM") + (p + 1), Params[p]);
				RunEvent(cs, SendCmd.Params[0], Params.size() ? &Params : NULL);
			}
			break;
		}
	}
}

// An event called on every player's own client-side player script. TS players have none yet.
void MSHost_ClientEventPlayers(const char *EventName, msstringlist *Parameters) {}

// A sound every client plays at a point: the engine's ambient sound, heard the same way
void MSHost_PlaySoundAll(const char *Sample, const Vector &Origin, int Channel, float Volume, float Attn, int Pitch)
{
	if (!Sample || !strchr(Sample, '.')) // only a file (see EMIT_SOUND_DYN)
		return;
	UTIL_EmitAmbientSound(INDEXENT(0), Origin, Sample, Volume, Attn, 0, Pitch);
}

//
// Temp entities: an effect entity each (host/effects.cpp), set up here
//
static int s_TempentsMade;
int MSHost_SpritesMade() { return s_TempentsMade; }
static fxent_t *s_Current; // "cleffect tempent set_current_prop" acts on it

static int RenderMode(msstring &Value)
{
	if (Value.contains("normal"))
		return kRenderNormal;
	if (Value.contains("color"))
		return kRenderTransColor;
	if (Value.contains("texture"))
		return kRenderTransTexture;
	if (Value.contains("glow"))
		return kRenderGlow;
	if (Value.contains("alpha"))
		return kRenderTransAlpha;
	if (Value.contains("add"))
		return kRenderTransAdd;
	return -1;
}

static void TempEntProp(fxent_t &Fx, msstringlist &Params)
{
	edict_t *pEdict = Fx.Ent.Get();
	if (!pEdict || pEdict->free)
		return;
	entvars_t &v = pEdict->v;
	msstring &Cmd = Params[2];
	msstring &Value = Params[3];
	if (Cmd == "death_delay")
	{
		if (Value == "last_frame")
		{
			if (v.framerate > 0 && Fx.Frames > 1)
				Fx.DieTime = gpGlobals->time + (Fx.Frames - v.frame) / v.framerate;
		}
		else if (Value == "die_with_ent")
		{
			if (Params.size() >= 5)
			{
				Fx.DieWith = atoi(Params[4]);
				Fx.DieTime = gpGlobals->time + 10; // Classic's: ten seconds at most
			}
		}
		else
			Fx.DieTime = gpGlobals->time + atof(Value);
	}
	else if (Cmd == "framerate")
		v.framerate = atof(Value);
	else if (Cmd == "frames")
	{
		int Frames = atoi(Value);
		if (Frames > 0 && Frames < Fx.Frames)
			Fx.Frames = Frames;
	}
	else if (Cmd == "frame")
		v.frame = atof(Value);
	else if (Cmd == "velocity")
		v.velocity = StringToVec(Value);
	else if (Cmd == "velocity.x")
		v.velocity.x = atof(Value);
	else if (Cmd == "velocity.y")
		v.velocity.y = atof(Value);
	else if (Cmd == "velocity.z")
		v.velocity.z = atof(Value);
	else if (Cmd == "origin")
		UTIL_SetOrigin(&v, StringToVec(Value));
	else if (Cmd == "angles" || Cmd == "angle")
		v.angles = StringToVec(Value);
	else if (Cmd == "angles.pitch")
		v.angles.x = atof(Value);
	else if (Cmd == "angles.yaw")
		v.angles.y = atof(Value);
	else if (Cmd == "angles.roll")
		v.angles.z = atof(Value);
	else if (Cmd == "scale")
		v.scale = atof(Value);
	else if (Cmd == "scaleHD")
		v.scale = atof(Value) * 0.001f;
	else if (Cmd == "renderamt")
		v.renderamt = atof(Value);
	else if (Cmd == "rendercolor" || Cmd == "color")
		v.rendercolor = StringToVec(Value);
	else if (Cmd == "rendermode")
	{
		int Mode = RenderMode(Value);
		if (Mode >= 0)
			v.rendermode = Mode;
	}
	else if (Cmd == "renderfx")
		v.renderfx = Value.contains("glow") ? kRenderFxGlowShell : kRenderFxNone;
	else if (Cmd == "gravity")
		Fx.Gravity = atof(Value);
	else if (Cmd == "collide")
		v.movetype = Value.contains("none") ? MOVETYPE_NOCLIP : MOVETYPE_FLY;
	else if (Cmd == "body")
		v.body = atoi(Value);
	else if (Cmd == "skin")
		v.skin = atoi(Value);
	else if (Cmd == "sequence")
		v.sequence = atoi(Value), v.animtime = gpGlobals->time;
	else if (Cmd == "follow")
	{
		edict_t *pParent = Value != "none" ? INDEXENT(atoi(Value)) : NULL;
		v.aiment = (pParent && !pParent->free) ? pParent : NULL;
		v.movetype = v.aiment ? MOVETYPE_FOLLOW : MOVETYPE_NOCLIP;
		Fx.Gravity = 0;
	}
	else if (Cmd == "fadeout")
	{
		Fx.FadeStart = gpGlobals->time;
		Fx.FadeFrom = v.renderamt;
		Fx.FadeTime = Value == "lifetime" ? (Fx.DieTime - gpGlobals->time) : atof(Value);
	}
	// Held for callbacks the client would run (update, collision, timer): not run here
	else if (Cmd == "bouncefactor" || Cmd == "bounce" || Cmd.starts_with("fuser") || Cmd.starts_with("iuser") || Cmd == "update" ||
			 Cmd == "cb_collide" || Cmd == "cb_hitwater" || Cmd == "timer" || Cmd == "maxs" || Cmd == "mins" || Cmd == "owner" || Cmd.starts_with("baseline"))
		;
	else
	{
		static msstringlist Told;
		for (int i = 0; i < Told.size(); i++)
			if (Told[i] == Cmd)
				return;
		Told.add(Cmd);
		ALERT(at_console, "msscript: cleffect tempent property %s is not made\n", Cmd.c_str());
	}
}

static void TempEnt(CScript &From, msstringlist &Params, bool IsModel)
{
	// tempent sprite|model <name> <origin> [setup event] [update event] [collide event]
	if (Params.size() < 4)
		return;
	msstring Name = Params[2];
	if (!Name.starts_with("sprites/") && !Name.starts_with("models/"))
		Name = IsModel ? msstring(GetFullResourceName(Params[2])) : msstring("sprites/") + Params[2];
	fxent_t *pFx = MSFx_Spawn(&From, IsModel ? FXK_MODEL : FXK_SPRITE, IsModel && s_InRender, Name, StringToVec(Params[3]));
	edict_t *pEdict = pFx ? pFx->Ent.Get() : NULL;
	if (!pEdict)
		return;
	s_TempentsMade++;

	// Classic's defaults for a tempent (client/entity.cpp): a second to live; a sprite additive, full, uncoloured;
	// a model as it is, falling (Classic's FTENT_GRAVITY; sprites here stay put unless told, as before)
	pEdict->v.renderamt = 255;
	pEdict->v.rendercolor = g_vecZero;
	pEdict->v.rendermode = IsModel ? kRenderNormal : kRenderTransAdd;
	pFx->DieTime = gpGlobals->time + 1.0f;
	pFx->Gravity = IsModel ? 1.0f : 0;
	pFx->Frames = MODEL_FRAMES(pEdict->v.modelindex);

	if (Params.size() >= 5 && Params[4] != "none")
	{
		fxent_t *Was = s_Current;
		s_Current = pFx;
		pFx->Busy = true;
		From.RunScriptEventByName(Params[4]);
		pFx->Busy = false;
		s_Current = Was;
	}
}

static void Light(CScript &From, msstringlist &Params)
{
	// light new|<id> <origin> <radius> <(r,g,b)> <duration> [entity|dark]
	if (Params.size() < 6)
		return;
	Vector Origin = StringToVec(Params[2]);
	float Radius = atof(Params[3]);
	Vector Color = StringToVec(Params[4]);
	float Life = atof(Params[5]);
	if (Params[1] == "new")
		CScript::m_gLastLightID++; // a light is updated by sending it again
	// A light moved in game_prerender is sent at the throttled rate: it lasts until the next one
	if (s_InRender)
		Life = max(Life, FX_RENDER_INTERVAL * 2);
	if (!MSFx_TEAllowed(TE_DLIGHT))
		return;
	BeginEffect(Origin);
	WRITE_BYTE(TE_DLIGHT);
	WRITE_COORD(Origin.x);
	WRITE_COORD(Origin.y);
	WRITE_COORD(Origin.z);
	WRITE_BYTE(max(1, min(255, (int)(Radius / 10))));
	WRITE_BYTE((int)Color.x);
	WRITE_BYTE((int)Color.y);
	WRITE_BYTE((int)Color.z);
	WRITE_BYTE(max(1, min(255, (int)(Life * 10 + 0.5f))));
	WRITE_BYTE(0);
	MESSAGE_END();
}

// 0 to 1 as Classic's client takes it, or 0 to 255 as some of its scripts write it
static int ColorByte(float f, float Top) { return max(0, min(255, (int)(Top > 1 ? f * 255 / Top : f * 255))); }

static void BeamPoints(msstringlist &Params)
{
	// beam_points <start> <end> <sprite> <life> <width> <amplitude> <brightness> <speed> <framerate> <(r,g,b)>
	if (Params.size() < 11)
		return;
	msstring Sprite = Params[3];
	if (!Sprite.starts_with("sprites/"))
		Sprite = msstring("sprites/") + Params[3];
	int Model = MSFx_ModelIndex(Sprite);
	if (Model <= 0 || !MSFx_TEAllowed(TE_BEAMPOINTS))
		return;
	Vector Start = StringToVec(Params[1]), End = StringToVec(Params[2]), Color = StringToVec(Params[10]);
	float Bright = atof(Params[7]);
	float Top = max(Color.x, max(Color.y, Color.z)); // past 1: the brightest part is full, the hue stays
	if (Top > 3)
		Top = 255;
	BeginEffect(Start);
	WRITE_BYTE(TE_BEAMPOINTS);
	WRITE_COORD(Start.x);
	WRITE_COORD(Start.y);
	WRITE_COORD(Start.z);
	WRITE_COORD(End.x);
	WRITE_COORD(End.y);
	WRITE_COORD(End.z);
	WRITE_SHORT(Model);
	WRITE_BYTE(0);														// start frame
	WRITE_BYTE(max(0, min(255, (int)atof(Params[9]))));					// frame rate
	WRITE_BYTE(max(1, min(255, (int)(atof(Params[4]) * 10 + 0.5f))));	// life, tenths
	WRITE_BYTE(max(1, min(255, (int)(atof(Params[5]) * 10))));			// width, tenths
	WRITE_BYTE(max(0, min(255, (int)(atof(Params[6]) * 100))));			// noise, hundredths
	WRITE_BYTE(ColorByte(Color.x, Top));
	WRITE_BYTE(ColorByte(Color.y, Top));
	WRITE_BYTE(ColorByte(Color.z, Top));
	WRITE_BYTE(max(0, min(255, (int)(Bright > 1 ? Bright : Bright * 255))));
	WRITE_BYTE(max(0, min(255, (int)(atof(Params[8]) * 10))));			// scroll speed, tenths
	MESSAGE_END();
}

void MSHost_ClEffect(CScript &From, msstringlist &Params)
{
	if (!Params.size())
		return;
	if (Params[0] == "light")
		Light(From, Params);
	else if (Params[0] == "tempent" && Params.size() >= 2 && (Params[1] == "sprite" || Params[1] == "model"))
		TempEnt(From, Params, Params[1] == "model");
	else if (Params[0] == "beam_points")
		BeamPoints(Params);
	else if (Params[0] == "tempent" && Params.size() >= 4 && Params[1] == "set_current_prop")
	{
		if (s_Current)
			TempEntProp(*s_Current, Params);
	}
	else
	{
		static msstringlist Told;
		msstring Kind = Params[0] + (Params.size() >= 2 ? msstring(" ") + Params[1] : msstring(""));
		for (int i = 0; i < Told.size(); i++)
			if (Told[i] == Kind)
				return;
		Told.add(Kind);
		ALERT(at_console, "msscript: cleffect %s is not made yet (%s)\n", Kind.c_str(), From.m.ScriptFile.c_str());
	}
}

bool MSHost_GetCl(msstringlist &Params, msstring &Return)
{
	// $getcl(<entity index>,<property>): what the client knows of an entity, read on the server
	edict_t *pEdict = INDEXENT(atoi(Params[0]));
	msstring &Prop = Params[1];
	if (Prop == "exists")
	{
		Return = (pEdict && !pEdict->free) ? "1" : "0";
		return true;
	}
	if (!pEdict || pEdict->free)
		return false;
	if (Prop == "origin")
		Return = VecToString(pEdict->v.origin);
	else if (Prop == "angles")
		Return = VecToString(pEdict->v.angles);
	else if (Prop == "angles.pitch")
		Return = FloatToString(pEdict->v.angles.x);
	else if (Prop == "angles.yaw")
		Return = FloatToString(pEdict->v.angles.y);
	else if (Prop == "angles.roll")
		Return = FloatToString(pEdict->v.angles.z);
	else if (Prop == "isplayer")
		Return = (pEdict->v.flags & FL_CLIENT) ? "1" : "0";
	else if (Prop.starts_with("attachment") && Prop.len() == 11 && Prop[10] >= '0' && Prop[10] <= '3')
	{
		Vector Origin = pEdict->v.origin, Angles;
		if (pEdict->v.modelindex)
			GET_ATTACHMENT(pEdict, Prop[10] - '0', Origin, Angles);
		Return = VecToString(Origin);
	}
	else if (Prop == "bonepos" && Params.size() >= 3)
	{
		Vector Origin = pEdict->v.origin, Angles;
		if (pEdict->v.modelindex)
			GET_BONE_POSITION(pEdict, atoi(Params[2]), Origin, Angles);
		Return = VecToString(Origin);
	}
	else if (Prop == "velocity")
		Return = VecToString(pEdict->v.velocity);
	else if (Prop == "model")
		Return = STRING(pEdict->v.model);
	else
		return false;
	return true;
}

void MSHost_ClientScriptsThink()
{
	static float s_NextRender;
	bool Render = gpGlobals->time >= s_NextRender || gpGlobals->time < s_NextRender - 1; // (a new map's clock)
	if (Render)
		s_NextRender = gpGlobals->time + FX_RENDER_INTERVAL;
	MSFx_Think(); // first: what has died goes before the scripts make more
	for (int i = 0; i < s_Scripts.size(); i++)
	{
		clientscript_t *cs = s_Scripts[i];
		if (cs->Script->m.RemoveNextFrame)
		{
			delete cs->Script;
			delete cs;
			s_Scripts.erase(i--);
			continue;
		}
		clientscript_t *Was = s_Running;
		s_Running = cs;
		cs->Script->RunScriptEvents();
		s_Running = Was;
		if (Render && cs->Render && !cs->Script->m.RemoveNextFrame)
		{
			s_InRender = true;
			RunEvent(*cs, "game_prerender", NULL);
			s_InRender = false;
		}
		else
			CheckFade(*cs);
	}
}

void MSHost_ClientScriptsEnd()
{
	for (int i = 0; i < s_Scripts.size(); i++)
	{
		delete s_Scripts[i]->Script;
		delete s_Scripts[i];
	}
	s_Scripts.clearitems();
	MSFx_MapEnd(); // the map's entities go with the map
	s_Running = NULL;
	s_Current = NULL;
	s_InRender = false;
}

// For msscript_status: client scripts running, effect entities alive
void MSHost_ClientScriptsCount(int &Scripts, int &Sprites)
{
	Scripts = s_Scripts.size();
	Sprites = MSFx_InUse();
}
