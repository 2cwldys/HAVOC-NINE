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
//              times msscript_soundreach; one a script plays for the whole map (attenuation 0: a boss) is left so.
//
// msscript_soundlog 1 writes every sound started and stopped to the server console.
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

// units at which a monster's sound of each kind has faded out (soundkind_t)
static const float REACH[] = {450, 650, 800, 800, 400, 550, 800};

static float Attenuation(soundkind_t Kind, float Attn)
{
	float Times = CVAR_GET_FLOAT("msscript_soundreach");
	if (Attn <= 0 || Times <= 0)
		return Attn;
	float Least = 1000.0f / (REACH[Kind] * Times);
	return min(max(Attn, Least), 3.9f); // what the network can carry ends at 4
}

struct playing_t
{
	int Channel;
	std::string Sample;
	float Until;
};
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
	if (CVAR_GET_FLOAT("msscript_soundlog"))
		ALERT(at_console, "mssound %.2f %s #%d channel %d %s %s\n", gpGlobals->time, pszWhat, ENTINDEX(pEdict), Channel, pszSample, pszHow);
}

static void Stop(edict_t *pEdict, const playing_t &P)
{
	STOP_SOUND(pEdict, P.Channel, P.Sample.c_str());
	Log("stop", pEdict, P.Channel, P.Sample.c_str(), "");
}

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
	pLast->Sample = pszSample;
	pLast->Until = gpGlobals->time + Info.Seconds;
	EMIT_SOUND_DYN(pEdict, Channel, pszSample, Volume, Attn, Loop ? 0 : SND_PLAY_ONCE, Pitch);
	Log("play", pEdict, Channel, pszSample, Loop ? "loop" : "once");
}

static void StopAll(edict_t *pEdict, source_t &S)
{
	for (size_t i = 0; i < S.Last.size(); i++)
		Stop(pEdict, S.Last[i]);
	S.Last.clear();
	S.VoiceUntil = 0;
}

void MSHost_ScriptSound(CBaseEntity *pEntity, const char *pszEvent, bool Loop, int Channel, const char *pszSample, float Volume, float Attn, float Pitch)
{
	if (!strchr(pszSample, '.')) // a script's sound variable that was never set is its own name
		return;
	edict_t *pEdict = pEntity->edict();
	source_t &S = Source(pEdict);
	float Now = gpGlobals->time;
	if (pEntity->IsPlayer() || !pEntity->MyMonsterPointer())
	{
		Emit(pEdict, S, Channel, pszSample, Volume, Attn, Pitch, Loop);
		return;
	}

	bool Dead = !pEntity->IsAlive();
	if (Dead && Loop)
		return;
	soundkind_t Kind = SoundKind(pszEvent, pszSample);
	Attn = Attenuation(Kind, Attn);
	if (Channel != CHAN_AUTO)
	{
		// the script chose the channel itself: a breath, a siren, a shield
		if (!Dead || Kind == SOUNDKIND_DEATH || Now - S.DiedAt <= DEATH_CRY)
			Emit(pEdict, S, Channel, pszSample, Volume, Attn, Pitch, Loop);
		return;
	}
	if (Kind == SOUNDKIND_STEP)
	{
		if (!Dead)
			Emit(pEdict, S, CHAN_BODY, pszSample, Volume, Attn, Pitch, Loop);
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

void MSHost_SoundsMapEnd()
{
	s_Sources.clear();
	s_Files.clear();
}
