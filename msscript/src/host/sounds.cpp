// msscript: the sounds scripts play on an entity (playsound, playrandomsound and their sv forms; core/scriptcmds.cpp).
//
// Classic's scripts play nearly everything on channel 0, where the engine starts every sound beside the ones before it, and
// several of their files carry a loop mark: such a sound is heard until somebody stops it, and on channel 0 nothing does.
//
//   Looping    only svplaysound and svplayrandomsound loop, as Classic's own rule has it. Any other sound plays once, whatever
//              its file says.
//   Channels   a monster's sound on channel 0 goes to its feet, its claws or its voice, so a new one takes the place of the last.
//   The voice  one at a time. A death cry cuts everything short, a war cry or an attack cuts a cry of pain, pain cuts idle
//              noises; anything else is dropped while it sounds. Pain, cries and idle noises also keep their distance in time.
//   Death      everything the monster was playing stops as it dies, and a dead one has no voice and no loops. What it was
//              playing stops as well when it is removed.
//   Distance   a sound fades out at 1000 units over its attenuation. A monster's carry no further than REACH gives their kind,
//              times msscript_soundreach; one a script plays for the whole map (attenuation 0: a boss) is left so. A step never is:
//              it carries STEP_REACH, a big monster's HEAVY_REACH, times msscript_stepreach too, and is softer than the script has it.
//   Walls      each player gets a monster's sound for himself: round a corner it carries CORNER of that way, through a wall, a
//              floor or a shut door msscript_soundwalls of it. A loop too: it begins and ends for each player as he comes into that
//              reach and leaves it, and is softer while a wall is between (MSHost_SoundsThink).
//
// msscript_soundlog 1 writes every sound started and stopped to the server console, with how far it carries, and for each player who
// gets it how far away he is.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "mshost.h"
#include "msscript_sounds.h"
#include <map>
#include <string>
#include <vector>

#define SND_PLAY_ONCE (1 << 10) // the engine's SND_STOP_LOOPING: the file's loop mark is left alone

static const float PAIN_EVERY = 1.5f;  // seconds between two cries of pain of one monster
static const float CRY_EVERY = 1.0f;   // between two war cries or attacks
static const float IDLE_EVERY = 8.0f;  // and between two idle noises
static const float HIT_EVERY = 0.2f;   // between two sounds of its claws, or of blows it takes
static const float DEATH_CRY = 0.5f;   // a monster just dead may still give its death cry

#ifndef MSG_ONE_UNRELIABLE
#define MSG_ONE_UNRELIABLE 8
#endif
#define SVC_NOP 1

// units at which a monster's sound of each kind has faded out (soundkind_t)
static const float STEP_REACH = 250, HEAVY_REACH = 400;
static const float REACH[] = {450, 650, 800, 800, STEP_REACH, 550, 800};
static const float STEP_VOLUME = 0.6f, HEAVY_VOLUME = 0.75f; // of the volume the script gives a step
static const float HEAVY_TALL = 118, HEAVY_WIDE = 90;		  // a monster this high or this wide walks heavily: the Brute, Huge, Lobber, Great Shambler, the boss mech
static const float ATTN_MOST = 3.9f;						  // what the network can carry ends at 4: 256 units

static bool Heavy(edict_t *pEdict) { return pEdict->v.size.z >= HEAVY_TALL || pEdict->v.size.x >= HEAVY_WIDE; }

// The attenuation a monster's sound goes with; Attn is the script's. Over ATTN_MOST where the reach is shorter than that carries (Sent)
static float Attenuation(edict_t *pEdict, soundkind_t Kind, float Attn)
{
	float Times = CVAR_GET_FLOAT("msscript_soundreach"), Reach = REACH[Kind];
	if (Times <= 0)
		return Attn;
	if (Kind == SOUNDKIND_STEP)
	{
		Reach = (Heavy(pEdict) ? HEAVY_REACH : STEP_REACH) * CVAR_GET_FLOAT("msscript_stepreach");
		if (Reach < 1)
			Reach = 1;
	}
	else if (Attn <= 0)
		return Attn;
	return max(Attn, 1000.0f / (Reach * Times));
}

// A sound that is to fade out at Reach, for ears Far away: the attenuation and the volume it is sent with. The network's shortest
// fade is longer than a short reach, so the volume makes up for it. Volume 0: not heard there
static void Sent(float Far, float Reach, float &Attn, float &Volume)
{
	float Want = 1 - Far / Reach;
	Attn = min(1000.0f / Reach, ATTN_MOST);
	Volume = Want <= 0 ? 0 : Volume * min(1.0f, Want / (1 - Far * Attn / 1000.0f));
}

static const float CORNER = 0.7f; // of its reach is left of a sound that comes round a corner
static const float BEND = 128;	  // units round the listener in which the corner may be

static bool Clear(const Vector &From, const Vector &To, edict_t *pSkip)
{
	TraceResult tr;
	UTIL_TraceLine(From, To, ignore_monsters, dont_ignore_glass, pSkip, &tr);
	return tr.flFraction >= 1.0f && !tr.fStartSolid;
}

// The part of its reach a sound at From has for a listener's ears at To
static float Share(const Vector &From, const Vector &To, edict_t *pSource, float Walls)
{
	if (Clear(From, To, pSource))
		return 1;
	static const float SIDE[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {0.7f, 0.7f}, {-0.7f, 0.7f}, {0.7f, -0.7f}, {-0.7f, -0.7f}};
	for (int i = 0; i < 8 && Walls < CORNER; i++)
	{
		Vector At = To + Vector(SIDE[i][0] * BEND, SIDE[i][1] * BEND, 0);
		if (Clear(To, At, pSource) && Clear(From, At, pSource))
			return CORNER;
	}
	return Walls;
}

static bool Logging() { return CVAR_GET_FLOAT("msscript_soundlog") != 0; }
static Vector Middle(edict_t *pEdict) { return (pEdict->v.absmin + pEdict->v.absmax) * 0.5f; }

// Player i, when he has a game that can hear
static edict_t *Listener(int i)
{
	edict_t *pPlayer = INDEXENT(i);
	if (!pPlayer || pPlayer->free || !pPlayer->pvPrivateData || !FBitSet(pPlayer->v.flags, FL_CLIENT) || FBitSet(pPlayer->v.flags, FL_FAKECLIENT))
		return NULL;
	return pPlayer;
}

// A sound's message for one player: an empty one in front of it carries it to him
static void SendTo(edict_t *pPlayer, int Dest, edict_t *pEdict, int Channel, const char *pszSample, float Volume, float Attn, int Flags, int Pitch, const Vector &From)
{
	(*g_engfuncs.pfnBuildSoundMsg)(pEdict, Channel, pszSample, Volume, Attn, Flags, Pitch, Dest, SVC_NOP, From, pPlayer);
}

static void ToListeners(edict_t *pEdict, int Channel, const char *pszSample, float Volume, float Attn, int Flags, int Pitch, float Walls)
{
	Vector From = Middle(pEdict);
	float Reach = 1000.0f / Attn;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t *pPlayer = Listener(i);
		if (!pPlayer)
			continue;
		Vector Ears = pPlayer->v.origin + pPlayer->v.view_ofs;
		float Far = (Ears - From).Length();
		if (Far >= Reach)
			continue;
		float Part = Share(From, Ears, pEdict, Walls), Vol = Volume, At;
		if (Part <= 0)
			continue;
		Sent(Far, Reach * Part, At, Vol);
		if (Vol * 255 < 1)
			continue;
		SendTo(pPlayer, MSG_ONE_UNRELIABLE, pEdict, Channel, pszSample, Vol, At, Flags, Pitch, From);
		if (Logging())
			ALERT(at_console, "mssound %.2f   to player %d at %.0f units of %.0f, volume %.2f\n", gpGlobals->time, i, Far, Reach * Part, Vol);
	}
}

struct playing_t
{
	int Channel;
	std::string Sample;
	float Until;
	bool Loop = false; // a loop each player hears for himself (LoopThink)
	float Volume = 0, Attn = 0;
	int Pitch = PITCH_NORM;
	std::vector<unsigned char> Has; // by player: 0 he does not hear it, else its volume with him, in LOOP_STEPS
};
static const int LOOP_STEPS = 20;
static const float LOOP_EVERY = 0.2f;	// seconds between two looks at who hears the loops
static const float LOOP_LEAVE = 1.08f; // a loop ends for a player this much past its reach, so that it does not begin and end at its edge
static float s_NextLoops;

static bool FarFromHim(float Far, float Reach, bool Has) { return Far >= Reach * (Has ? LOOP_LEAVE : 1); }

// Who hears a loop now: it begins, changes its volume and ends for each player
static void LoopThink(edict_t *pEdict, playing_t &P, float Walls)
{
	Vector From = Middle(pEdict);
	float Reach = 1000.0f / P.Attn;
	if ((int)P.Has.size() <= gpGlobals->maxClients)
		P.Has.resize(gpGlobals->maxClients + 1, 0);
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t *pPlayer = Listener(i);
		if (!pPlayer)
		{
			P.Has[i] = 0; // he left, and what he heard with him
			continue;
		}
		Vector Ears = pPlayer->v.origin + pPlayer->v.view_ofs;
		float Far = (Ears - From).Length(), Vol = 0;
		if (!FarFromHim(Far, Reach, P.Has[i] != 0))
		{
			float Part = Share(From, Ears, pEdict, Walls);
			if (Part > 0 && !FarFromHim(Far, Reach * Part, P.Has[i] != 0))
			{
				// his game has the loop with its whole reach and fades it with the distance: the volume is the wall's part
				float Clear = 1 - Far / Reach, Want = 1 - Far / (Reach * Part);
				Vol = P.Volume * (Part >= 1 ? 1 : max(0.05f, Clear > 0 ? Want / Clear : 0));
			}
		}
		unsigned char Now = Vol <= 0 ? 0 : (unsigned char)max(1, (int)(Vol * LOOP_STEPS + 0.5f));
		if (Now == P.Has[i])
			continue;
		if (!Now)
			SendTo(pPlayer, MSG_ONE, pEdict, P.Channel, P.Sample.c_str(), 0, P.Attn, SND_STOP, P.Pitch, From);
		else
			SendTo(pPlayer, MSG_ONE, pEdict, P.Channel, P.Sample.c_str(), (float)Now / LOOP_STEPS, min(P.Attn, ATTN_MOST), P.Has[i] ? SND_CHANGE_VOL : 0, P.Pitch, From);
		if (Logging())
			ALERT(at_console, "mssound %.2f loop #%d %s %s for player %d at %.0f units of %.0f, volume %.2f\n", gpGlobals->time, ENTINDEX(pEdict), P.Sample.c_str(),
				!Now ? "ends" : P.Has[i] ? "goes on" : "begins", i, Far, Reach, (float)Now / LOOP_STEPS);
		P.Has[i] = Now;
	}
}
struct source_t
{
	int Serial = -1;
	std::vector<playing_t> Last; // the last sound of each channel
	int VoiceKind = 0;
	float VoiceUntil = 0, NextPain = 0, NextCry = 0, NextIdle = 0, NextHit = 0, DiedAt = -1;
};
static std::map<int, source_t> s_Sources; // by entity index
struct wavinfo_t
{
	float Seconds;
	bool Marked; // it has a loop mark: a noise that goes on, not a single sound
};
static std::map<std::string, wavinfo_t> s_Files;

static source_t &Source(edict_t *pEdict)
{
	source_t &S = s_Sources[ENTINDEX(pEdict)];
	if (S.Serial != pEdict->serialnumber)
	{
		S = source_t();
		S.Serial = pEdict->serialnumber;
	}
	return S;
}

static unsigned int U32(const byte *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned int)p[3] << 24); }

static const wavinfo_t &WavInfo(const char *pszSample)
{
	std::map<std::string, wavinfo_t>::iterator Found = s_Files.find(pszSample);
	if (Found != s_Files.end())
		return Found->second;
	wavinfo_t Info = {1.0f, false}; // a file that cannot be read
	int Size = 0;
	byte *pFile = LOAD_FILE_FOR_ME((char *)(std::string("sound/") + pszSample).c_str(), &Size);
	if (pFile)
	{
		unsigned int Rate = 0;
		for (int i = 12; i + 8 <= Size;)
		{
			unsigned int Chunk = U32(pFile + i + 4);
			if (!memcmp(pFile + i, "fmt ", 4) && i + 20 <= Size)
				Rate = U32(pFile + i + 16); // bytes a second
			if (!memcmp(pFile + i, "data", 4) && Rate)
				Info.Seconds = (float)Chunk / Rate;
			if (!memcmp(pFile + i, "cue ", 4))
				Info.Marked = true;
			if (Chunk > (unsigned int)Size)
				break;
			i += 8 + Chunk + (Chunk & 1);
		}
		FREE_FILE(pFile);
	}
	return s_Files[pszSample] = Info;
}

static void Log(const char *pszWhat, edict_t *pEdict, int Channel, const char *pszSample, const char *pszHow)
{
	if (Logging())
		ALERT(at_console, "mssound %.2f %s #%d channel %d %s %s\n", gpGlobals->time, pszWhat, ENTINDEX(pEdict), Channel, pszSample, pszHow);
}

static void Stop(edict_t *pEdict, const playing_t &P)
{
	STOP_SOUND(pEdict, P.Channel, P.Sample.c_str());
	Log("stop", pEdict, P.Channel, P.Sample.c_str(), "");
}

extern void (*g_pfnMSRecorded)(CBaseEntity *pEntity, const char *pszEvent);
extern bool (*g_pfnMSHasSound)(const char *pszSample);
static const char *s_pszEvent = ""; // the script event whose sound is being started, and whose it is
static CBaseEntity *s_pEmitter;
static bool SpeechFolder(const char *pszSample) { return !strnicmp(pszSample, "npc/", 4) || !strnicmp(pszSample, "voices/", 7); }

static void Emit(edict_t *pEdict, source_t &S, int Channel, const char *pszSample, float Volume, float Attn, float Pitch, bool Loop)
{
	const wavinfo_t &Info = WavInfo(pszSample);
	playing_t *pLast = NULL;
	for (size_t i = 0; i < S.Last.size() && !pLast; i++)
		if (S.Last[i].Channel == Channel)
			pLast = &S.Last[i];
	// a leaper's bite starts its chewing anew twice a second: the noise goes on
	if (!Loop && Info.Marked && pLast && pLast->Sample == pszSample && gpGlobals->time < pLast->Until)
		return;
	if (!pLast)
	{
		S.Last.push_back(playing_t());
		pLast = &S.Last.back();
		pLast->Channel = Channel;
	}
	float Walls = max(CVAR_GET_FLOAT("msscript_soundwalls"), 0.0f);
	bool OwnWay = Attn > 0 && Walls < 1 && FBitSet(pEdict->v.flags, FL_MONSTER); // each player gets it for himself
	bool GoesOn = Loop && Info.Marked;											// a file with no loop mark plays once, whatever the script calls it
	if (pLast->Loop)
	{
		if (OwnWay && GoesOn && pLast->Sample == pszSample) // the same loop again: it goes on
		{
			pLast->Volume = min(Volume, 1.0f);
			pLast->Attn = Attn;
			return;
		}
		Stop(pEdict, *pLast); // for those the new sound does not reach
		pLast->Loop = false;
		pLast->Has.clear();
	}
	pLast->Sample = pszSample;
	pLast->Until = gpGlobals->time + Info.Seconds;
	if (g_pfnMSRecorded && g_pfnMSHasSound && (Channel == CHAN_VOICE || SpeechFolder(pszSample)) && g_pfnMSHasSound(pszSample))
		g_pfnMSRecorded(s_pEmitter, s_pszEvent);
	if (Logging())
	{
		char How[64];
		snprintf(How, sizeof(How), Attn > 0 ? "%s, volume %.2f, carries %.0f units" : "%s, volume %.2f, for the whole map", Loop ? "loop" : "once", Volume, Attn > 0 ? 1000.0f / Attn : 0.0f);
		Log("play", pEdict, Channel, pszSample, How);
	}
	if (!OwnWay)
		EMIT_SOUND_DYN(pEdict, Channel, pszSample, Volume, min(Attn, ATTN_MOST), Loop ? 0 : SND_PLAY_ONCE, Pitch);
	else if (GoesOn)
	{
		pLast->Loop = true;
		pLast->Volume = min(Volume, 1.0f);
		pLast->Attn = Attn;
		pLast->Pitch = (int)Pitch;
		pLast->Has.clear();
		LoopThink(pEdict, *pLast, Walls);
	}
	else
		ToListeners(pEdict, Channel, pszSample, min(Volume, 1.0f), Attn, SND_PLAY_ONCE, (int)Pitch, Walls);
}

static void StopAll(edict_t *pEdict, source_t &S)
{
	for (size_t i = 0; i < S.Last.size(); i++)
		Stop(pEdict, S.Last[i]);
	S.Last.clear();
	S.VoiceUntil = 0;
}

// Recorded speech (src/plugin/npcvoice.cpp): an entity started a sound in this script event, and whether a sound's file is in the
// game. NULL in the harness
void (*g_pfnMSRecorded)(CBaseEntity *pEntity, const char *pszEvent) = NULL;
bool (*g_pfnMSHasSound)(const char *pszSample) = NULL;

// A file of recorded speech, which the game need not have
bool MSHost_MissingSpeech(const char *pszSample)
{
	return SpeechFolder(pszSample) && g_pfnMSHasSound && !g_pfnMSHasSound(pszSample);
}

void MSHost_ScriptSound(CBaseEntity *pEntity, const char *pszEvent, bool Loop, int Channel, const char *pszSample, float Volume, float Attn, float Pitch)
{
	if (!strchr(pszSample, '.')) // a script's sound variable that was never set is its own name
		return;
	if (MSHost_MissingSpeech(pszSample))
		return;
	edict_t *pEdict = pEntity->edict();
	source_t &S = Source(pEdict);
	float Now = gpGlobals->time;
	s_pszEvent = pszEvent;
	s_pEmitter = pEntity;
	if (pEntity->IsPlayer() || !pEntity->MyMonsterPointer())
	{
		Emit(pEdict, S, Channel, pszSample, Volume, Attn, Pitch, Loop);
		return;
	}

	bool Dead = !pEntity->IsAlive();
	if (Dead && Loop)
		return;
	soundkind_t Kind = SoundKind(pszEvent, pszSample);
	Attn = Attenuation(pEdict, Kind, Attn);
	if (Kind == SOUNDKIND_STEP)
	{
		if (CVAR_GET_FLOAT("msscript_stepreach") <= 0)
			return;
		Volume *= Heavy(pEdict) ? HEAVY_VOLUME : STEP_VOLUME;
	}
	if (Channel != CHAN_AUTO)
	{
		// the script chose the channel itself: a breath, a siren, a shield
		if (!Dead || Kind == SOUNDKIND_DEATH || Now - S.DiedAt <= DEATH_CRY)
			Emit(pEdict, S, Channel, pszSample, Volume, Attn, Pitch, Loop);
		return;
	}
	if (Kind == SOUNDKIND_STEP)
	{
		if (!Dead) // what is no footfall of its own (the boss mech's joints) sounds beside the step
			Emit(pEdict, S, StepFile(pszSample) ? CHAN_BODY : CHAN_AUTO, pszSample, Volume, Attn, Pitch, Loop);
		return;
	}
	if (Kind == SOUNDKIND_EFFECT)
	{
		Emit(pEdict, S, CHAN_AUTO, pszSample, Volume, Attn, Pitch, Loop);
		return;
	}
	if (Kind == SOUNDKIND_HIT)
	{
		if (Now < S.NextHit)
			return;
		S.NextHit = Now + HIT_EVERY;
		Emit(pEdict, S, CHAN_WEAPON, pszSample, Volume, Attn, Pitch, Loop);
		return;
	}

	if (Dead && Now - S.DiedAt > DEATH_CRY)
		return;
	if (Dead)
		Kind = SOUNDKIND_DEATH;
	if (!VoiceMayStart(Kind, S.VoiceKind, Now < S.VoiceUntil))
		return;
	if ((Kind == SOUNDKIND_PAIN && Now < S.NextPain) || (Kind == SOUNDKIND_CRY && Now < S.NextCry) || (Kind == SOUNDKIND_IDLE && Now < S.NextIdle))
		return;
	if (Kind == SOUNDKIND_PAIN)
		S.NextPain = Now + PAIN_EVERY;
	if (Kind == SOUNDKIND_CRY)
		S.NextCry = Now + CRY_EVERY;
	S.NextIdle = Now + IDLE_EVERY; // after any other cry too
	S.VoiceKind = Kind;
	S.VoiceUntil = Now + WavInfo(pszSample).Seconds * 100.0f / (Pitch > 0 ? Pitch : 100.0f);
	Emit(pEdict, S, CHAN_VOICE, pszSample, Volume, Attn, Pitch, Loop);
}

void MSHost_ScriptSoundStop(CBaseEntity *pEntity, int Channel)
{
	edict_t *pEdict = pEntity->edict();
	source_t &S = Source(pEdict);
	for (size_t i = 0; i < S.Last.size(); i++)
		if (S.Last[i].Channel == Channel)
		{
			Stop(pEdict, S.Last[i]);
			S.Last.erase(S.Last.begin() + i);
			return;
		}
}

void MSHost_MonsterDiedSounds(CBaseEntity *pEntity)
{
	source_t &S = Source(pEntity->edict());
	StopAll(pEntity->edict(), S);
	S.DiedAt = gpGlobals->time;
}

void MSHost_EdictFreedSounds(edict_t *pEdict)
{
	std::map<int, source_t>::iterator Found = s_Sources.find(ENTINDEX(pEdict));
	if (Found == s_Sources.end())
		return;
	if (Found->second.Serial == pEdict->serialnumber && !pEdict->free)
		StopAll(pEdict, Found->second);
	s_Sources.erase(Found);
}

// The loops, a few times a second: who has come into reach of one, and who has left it
void MSHost_SoundsThink()
{
	if (gpGlobals->time < s_NextLoops && s_NextLoops - gpGlobals->time <= LOOP_EVERY)
		return;
	s_NextLoops = gpGlobals->time + LOOP_EVERY;
	float Walls = max(CVAR_GET_FLOAT("msscript_soundwalls"), 0.0f);
	for (std::map<int, source_t>::iterator it = s_Sources.begin(); it != s_Sources.end(); ++it)
	{
		edict_t *pEdict = INDEXENT(it->first);
		if (!pEdict || pEdict->free || pEdict->serialnumber != it->second.Serial)
			continue;
		for (size_t i = 0; i < it->second.Last.size(); i++)
			if (it->second.Last[i].Loop)
				LoopThink(pEdict, it->second.Last[i], Walls);
	}
}

void MSHost_SoundsMapEnd()
{
	s_NextLoops = 0;
	s_Sources.clear();
	s_Files.clear();
}
