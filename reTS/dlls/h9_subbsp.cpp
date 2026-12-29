/***
 *
 *	HAVOC 9: sub-BSPs. A second BSP (a ship, an area) placed into the running map with its own submodels and entities, after
 *	Jedi Academy's misc_bsp. The engine half is xash3d-h9-patches\patches\engine-h9-subbsp.patch: a BSP precached as a model
 *	names its submodels after its file ("maps/x.bsp*1"), so they never overwrite the world's "*1".."*N".
 *
 *	This half:
 *	- H9SubBsp_Precache (from CWorld::Precache): every BSP named in "subbsp.txt" (the game folder) and "maps/<map>_subbsp.txt"
 *	  is precached at map load, the BSP first and then each of its submodels in order. At map load, because the client builds
 *	  a model's lightmaps only at sign-on; the BSP first, because its submodels exist only once the BSP is loaded.
 *	- info_h9_subbsp (a map entity, or made at run time by a plugin): key "bsp" (maps/x.bsp, precached as above) and "instance"
 *	  (a name; it prefixes the sub-BSP's targetnames so two copies never trigger each other). Spawn places the BSP's geometry at
 *	  the entity's origin (SOLID_BSP, MOVETYPE_PUSH) and spawns the BSP's own entities there: "*N" models become "maps/x.bsp*N",
 *	  origins are moved by the entity's origin. A name that starts with '@' names something in the host map: the '@' is dropped
 *	  and no prefix added (a ship's exit teleport targets "@port_exit"). Lights are baked, so they are left out, except a
 *	  switchable one (a targetname and a style of 32 or more): it is placed so its switch works. The compiler numbers switchable
 *	  styles from 32 in every BSP, so a sub-BSP's styles are renumbered past the host's after its compile. Using (firing) the
 *	  entity removes it and everything it spawned.
 *	- Landing and take-off: info_h9_dock marks a bay (its origin on the pad floor; keys "bay" and "maxclass"). A ship lands on it
 *	  by its own bounds: centred over the dock, its lowest point on the pad floor. It comes down from under the sky, fast and then
 *	  slowing, with engine roar, exhaust glow, dust and a shake that fades with distance; its doors and other entities are
 *	  placed at touchdown. Take-off removes them first and reverses it. Nobody is landed on, carried off or left in the air:
 *	  both are refused while a living player stands inside the ship's bounds, and whoever a landing ship meets on its way is put beside the pad.
 *	  The glow sits at the BSP's info_target entities named ship_exhaust*.
 *	  Server console: h9_ship_land [bay] [seconds] [maps/ships/x.bsp] [number] [clear], h9_ship_launch [bay] [seconds], h9_ship_list,
 *	  h9_ship_down [bay]: a landing under way, or waiting for its gate, is over at once (somebody who flew with it has arrived).
 *	  Seconds 0 places or removes the ship at once. Number is whose ship it is (a plugin's), clear 1 moves whoever stands on the pad.
 *	  h9_ship_size <maps/ships/x.bsp> says how large a kind is, h9_ship_clear <bay> moves everyone who is aboard out onto the pad.
 *	- For a plugin: each of those commands leaves its result in the cvar h9_ship_answer, one word and then the details (Answer below):
 *	  server_cmd, server_exec, read the cvar. A ship's pev: iuser1 its number, iuser2 0 parked, 1 landing, 2 taking off, iuser3 its
 *	  bay. What it placed: euser4 the ship, iuser4 1 for what is only there while it is docked (the door to the pad), and names that
 *	  begin with "h9ship<number>_". A dock's pev: iuser1 its bay, iuser2 its class (1 S, 2 M, 3 L, 4 XL, 0 any), vuser1 its size.
 *	- An entity of a sub-BSP with the key "h9_when" is placed only then: "docked" = standing in a bay (the stern door and the ramp
 *	  down to the pad), "sealed" = in flight, or placed by a map or plugin outside a bay (a wall where that door would be),
 *	  "flight" = in flight only. What is placed in flight moves with the ship and blocks nobody.
 *	- A dock with the key "space" 1 (h9_tsrp_space) is a place in open space: a ship is put there at once with seconds 0, sealed, whoever is there already, and a
 *	  ship the map itself placed makes way for it. Nobody is moved off it: there is nowhere to go. The dock's pev->iuser4 is 1.
 *	- A dock's key "gate" names the doors (func_door, func_door_rotating) of a roof over the bay. They open before a ship comes down or lifts off: until the last one has
 *	  arrived the ship waits, a landing one unseen under the sky, and is already "landing" or "taking off" for plugins. They shut once it stands or is gone, and not
 *	  while another ship that flies shares them. They hurt nobody; one that is held up goes on when the way is free. Seconds 0 leaves them alone.
 *	- h9_ship_engines <bay> <0-100> [clamps]: the engines of a ship that stands, for one moment before it leaves: their sound and a shake, as strong as that. A plugin
 *	  repeats it while the ship gets ready; 0 stops them. With clamps 1 the pad lets the ship go.
 *	Instances are not turned: angles are ignored (a turned brush model would need its entities turned with it).
 *
 *	A file name never holds '*', so the BSP's own name never collides with a submodel's. ASCII only.
 *
 ****/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "effects.h"
#include "decals.h"
#include "doors.h"
#include "h9_subbsp.h"

#include <algorithm>
#include <ctype.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <string>
#include <vector>

namespace
{
// BSP30 / Quake BSP2 share the lump order and the 64-byte dmodel_t; Xash's BSP30-extended too.
constexpr int LUMP_ENTITIES = 0;
constexpr int LUMP_MODELS = 14;
constexpr int NUM_LUMPS = 15;
constexpr int DMODEL_SIZE = 64;
constexpr int MAX_SUBBSPS = 32;
constexpr int MAX_CHILDREN = 512;
constexpr int MAX_EXHAUSTS = 4;
constexpr float THINK_AHEAD = 10.0f;		// longer than any frame
constexpr float FLIGHT_SECONDS = 12.0f;		// how long a landing or a take-off takes unless told
constexpr float FLIGHT_HEIGHT = 1400.0f;	// how far above the pad it starts, where the sky is that high
constexpr float FLIGHT_SKY_MAX = 4096.0f; // with arp_h9_ships_from_sky: at most this far above the pad, the whole ship over the sky
constexpr float DUST_HEIGHT = 450.0f;		// below this it blows dust over the pad
constexpr float SHAKE_RADIUS = 2600.0f;		// from the ship: no shake beyond
constexpr float SHAKE_FULL = 500.0f;		// full strength up to here
constexpr float SHAKE_UNSEEN = 0.25f;		// what is left of it where the bay is out of sight
const char* const SND_THRUST = "h9/ship_thrust.wav"; // loops
const char* const SND_CLAMP = "h9/ship_clamp.wav";
const char* const SND_GATE = "doors/doormove6.wav"; // loops
const char* const SND_GATE_STOP = "doors/doorstop2.wav";
constexpr float GATE_THINK = 0.1f;		// how often a dock looks after its gate while a ship needs it
constexpr float GATE_ATTN = 0.3f;		// heard all over the hall
constexpr int GATE_PITCH = 72;
const char* const SPR_EXHAUST = "sprites/glow01.spr";
const char* const SPR_GRID = "sprites/laserbeam.spr"; // h9_dock_show's lines
int g_gridSprite = 0;
constexpr float GRID_STEP = 256.0f;
const char* const SPR_DUST = "sprites/steam1.spr";
int g_dustModel = 0;

struct SubBsp
{
	std::string path;		// maps/x.bsp
	std::string entities;	// its entity lump
	int numModels = 0;		// its submodels, 0 = the BSP itself
	Vector mins, maxs;		// the bounds of the BSP itself, in its own space
	std::vector<Vector> exhausts; // its info_target ship_exhaust*, in its own space
	string_t pathString = 0;
};

std::vector<SubBsp> g_subBsps;
float g_mapLoadTime = -1.0f; // the server time while this map's entities spawn (the clock does not run during the load)

const SubBsp* FindSubBsp(const char* path)
{
	for (const SubBsp& s : g_subBsps)
		if (!stricmp(s.path.c_str(), path))
			return &s;
	return nullptr;
}

bool ReadLump(const byte* data, int length, int lump, int& ofs, int& len)
{
	if (length < 4 + NUM_LUMPS * 8)
		return false;
	const int* lumps = reinterpret_cast<const int*>(data + 4);
	ofs = lumps[lump * 2];
	len = lumps[lump * 2 + 1];
	return ofs >= 0 && len >= 0 && ofs + len <= length;
}

void ReadExhausts(SubBsp& s);

// Precaches one BSP and its submodels in order; reads its entity lump. Returns false (and says why) when the file is no BSP.
bool PrecacheOne(const char* path)
{
	if (FindSubBsp(path) || g_subBsps.size() >= MAX_SUBBSPS)
		return FindSubBsp(path) != nullptr;
	int length = 0;
	byte* data = LOAD_FILE_FOR_ME(const_cast<char*>(path), &length);
	if (!data)
	{
		ALERT(at_console, "h9 subbsp: %s not found\n", path);
		return false;
	}
	SubBsp s;
	s.path = path;
	int eofs = 0, elen = 0, mofs = 0, mlen = 0;
	bool ok = ReadLump(data, length, LUMP_ENTITIES, eofs, elen) && ReadLump(data, length, LUMP_MODELS, mofs, mlen);
	if (ok)
	{
		s.entities.assign(reinterpret_cast<const char*>(data + eofs), strnlen(reinterpret_cast<const char*>(data + eofs), elen));
		s.numModels = mlen / DMODEL_SIZE;
		if (s.numModels >= 1)
		{
			float bounds[6];
			memcpy(bounds, data + mofs, sizeof(bounds));
			s.mins = Vector(bounds[0], bounds[1], bounds[2]);
			s.maxs = Vector(bounds[3], bounds[4], bounds[5]);
		}
	}
	FREE_FILE(data);
	if (!ok || s.numModels < 1)
	{
		ALERT(at_console, "h9 subbsp: %s is not a BSP this engine reads\n", path);
		return false;
	}
	s.pathString = ALLOC_STRING(path);
	PRECACHE_MODEL(const_cast<char*>(STRING(s.pathString)));
	for (int i = 1; i < s.numModels; i++)
	{
		char sub[96];
		snprintf(sub, sizeof(sub), "%s*%d", path, i);
		PRECACHE_MODEL(const_cast<char*>(STRING(ALLOC_STRING(sub))));
	}
	ReadExhausts(s);
	if (g_subBsps.empty())
	{
		// what a flight shows and sounds like: only on a map that has ships
		PRECACHE_SOUND(SND_THRUST);
		PRECACHE_SOUND(SND_CLAMP);
		PRECACHE_SOUND(SND_GATE);
		PRECACHE_SOUND(SND_GATE_STOP);
		PRECACHE_MODEL(SPR_EXHAUST);
		g_dustModel = PRECACHE_MODEL(SPR_DUST);
	}
	ALERT(at_console, "h9 subbsp: %s precached with %d submodels\n", path, s.numModels - 1);
	g_subBsps.push_back(std::move(s));
	return true;
}

// The BSPs a list file names, one a line; // begins a comment line. Empty when there is no such file.
std::vector<std::string> ReadList(const char* listFile)
{
	std::vector<std::string> paths;
	int length = 0;
	byte* data = LOAD_FILE_FOR_ME(const_cast<char*>(listFile), &length);
	if (!data)
		return paths;
	std::string text(reinterpret_cast<const char*>(data), length);
	FREE_FILE(data);
	size_t pos = 0;
	while (pos < text.size())
	{
		size_t end = text.find('\n', pos);
		if (end == std::string::npos)
			end = text.size();
		std::string line = text.substr(pos, end - pos);
		pos = end + 1;
		while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
			line.pop_back();
		size_t start = line.find_first_not_of(" \t");
		if (start == std::string::npos || line.compare(start, 2, "//") == 0)
			continue;
		paths.push_back(line.substr(start));
	}
	return paths;
}

void PrecacheList(const char* listFile)
{
	for (const std::string& path : ReadList(listFile))
		PrecacheOne(path.c_str());
}

const char* const g_skipClasses[] = {"worldspawn", "light", "light_spot", "light_environment", "info_texlights",
	"info_compile_parameters", "info_player_start", "info_player_deathmatch", "info_teleport_destination_compile"};

bool SkipClass(const char* cls)
{
	for (const char* s : g_skipClasses)
		if (!stricmp(cls, s))
			return true;
	return false;
}

// A light that a switch turns on and off: it has a targetname, and the compiler gave it a style of 32 or more.
bool SwitchableLight(const std::string& cls, const std::vector<std::pair<std::string, std::string>>& keys)
{
	if (stricmp(cls.c_str(), "light") && stricmp(cls.c_str(), "light_spot"))
		return false;
	bool named = false;
	int style = 0;
	for (auto& kv : keys)
	{
		if (kv.first == "targetname" && !kv.second.empty())
			named = true;
		else if (kv.first == "style")
			style = atoi(kv.second.c_str());
	}
	return named && style >= 32;
}

// One token of an entity lump: a quoted string, a brace, or a word. Returns the text after it, or nullptr at the end.
const char* NextToken(const char* data, char* out, size_t size)
{
	size_t len = 0;
	out[0] = 0;
	if (!data)
		return nullptr;
	while (*data && static_cast<unsigned char>(*data) <= ' ')
		data++;
	if (!*data)
		return nullptr;
	if (*data == '"')
	{
		data++;
		while (*data && *data != '"')
		{
			if (len + 1 < size)
				out[len++] = *data;
			data++;
		}
		out[len] = 0;
		return *data ? data + 1 : data;
	}
	if (*data == '{' || *data == '}')
	{
		out[0] = *data;
		out[1] = 0;
		return data + 1;
	}
	while (*data && static_cast<unsigned char>(*data) > ' ' && *data != '"' && *data != '{' && *data != '}')
	{
		if (len + 1 < size)
			out[len++] = *data;
		data++;
	}
	out[len] = 0;
	return data;
}

bool IsNameKey(const char* key)
{
	return !stricmp(key, "targetname") || !stricmp(key, "target") || !stricmp(key, "killtarget") || !stricmp(key, "netname") ||
		   !stricmp(key, "master") || !stricmp(key, "message_target") || !stricmp(key, "changetarget");
}

void ReadExhausts(SubBsp& s)
{
	const char* text = s.entities.c_str();
	char token[2048];
	while ((text = NextToken(text, token, sizeof(token))) != nullptr && token[0] == '{')
	{
		std::string name;
		Vector origin = g_vecZero;
		while ((text = NextToken(text, token, sizeof(token))) != nullptr && token[0] != '}')
		{
			std::string key = token;
			if (!(text = NextToken(text, token, sizeof(token))))
				return;
			if (key == "targetname")
				name = token;
			else if (key == "origin")
			{
				float x = 0, y = 0, z = 0;
				sscanf(token, "%f %f %f", &x, &y, &z);
				origin = Vector(x, y, z);
			}
		}
		if (!name.compare(0, 12, "ship_exhaust") && s.exhausts.size() < MAX_EXHAUSTS)
			s.exhausts.push_back(origin);
		if (!text)
			return;
	}
}

bool Overlaps(CBaseEntity* p, const Vector& lo, const Vector& hi)
{
	const Vector& a = p->pev->absmin;
	const Vector& b = p->pev->absmax;
	return a.x <= hi.x && b.x >= lo.x && a.y <= hi.y && b.y >= lo.y && a.z <= hi.z && b.z >= lo.z;
}

// The first living player inside a ship's bounds when it stands at origin, or nullptr.
CBaseEntity* PlayerInside(const SubBsp& s, const Vector& origin)
{
	const Vector lo = origin + s.mins, hi = origin + s.maxs;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBaseEntity* p = UTIL_PlayerByIndex(i);
		if (p && p->IsAlive() && Overlaps(p, lo, hi))
			return p;
	}
	return nullptr;
}

void Say(const char* format, ...)
{
	char line[256];
	va_list args;
	va_start(args, format);
	vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	g_engfuncs.pfnServerPrint(line);
}

cvar_t h9_ship_answer = {"h9_ship_answer", "", FCVAR_UNLOGGED};

// The result of a command, for the plugin that ran it: a word that never changes, then what belongs to it.
//   ok ...                 done (land: the bay; size: length width height; clear: how many were moved, how many are still aboard)
//   nobay, taken, nokind   no such bay; a ship is in it; this map does not load that kind
//   large                  the bay is too small for it
//   blocked <name>         that player is in the way, or aboard
//   noship, moving         no ship in that bay; it is landing or taking off
//   failed                 the server could not make the entity
//   space                  the bay is in open space: a ship is put there and taken away only with seconds 0, and nobody is moved off it
void Answer(const char* format, ...)
{
	char line[128];
	va_list args;
	va_start(args, format);
	vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	CVAR_SET_STRING("h9_ship_answer", line);
}
} // namespace

// A landing bay: its origin is on the pad floor.
class CH9Dock : public CPointEntity
{
public:
	bool KeyValue(KeyValueData* pkvd) override
	{
		if (FStrEq(pkvd->szKeyName, "bay"))
		{
			m_bay = atoi(pkvd->szValue);
			pev->iuser1 = m_bay;
			return true;
		}
		if (FStrEq(pkvd->szKeyName, "maxclass")) // for the ship plugin
		{
			const int c = toupper(static_cast<unsigned char>(pkvd->szValue[0]));
			pev->iuser2 = c == 'S' ? 1 : c == 'M' ? 2 : c == 'L' ? 3 : c == 'X' ? 4 : 0;
			return true;
		}
		if (FStrEq(pkvd->szKeyName, "exit")) // where people are put who are moved off this bay's ship: the name of an entity
		{
			m_exit = ALLOC_STRING(pkvd->szValue);
			return true;
		}
		if (FStrEq(pkvd->szKeyName, "gate")) // the doors over this bay: their targetname
		{
			m_gate = ALLOC_STRING(pkvd->szValue);
			return true;
		}
		if (FStrEq(pkvd->szKeyName, "space"))
		{
			pev->iuser4 = atoi(pkvd->szValue) != 0 ? 1 : 0;
			return true;
		}
		return CPointEntity::KeyValue(pkvd);
	}
	// The key "size" is the bay's length, width and height: a larger ship does not land. It is a field of every entity's pev, so KeyValue never gets it.
	void Spawn() override
	{
		m_size = pev->size;
		pev->vuser1 = m_size;
		pev->size = g_vecZero;
		CPointEntity::Spawn();
	}
	static CH9Dock* Find(int bay)
	{
		CBaseEntity* e = nullptr;
		while ((e = UTIL_FindEntityByClassname(e, "info_h9_dock")) != nullptr)
			if (static_cast<CH9Dock*>(e)->m_bay == bay)
				return static_cast<CH9Dock*>(e);
		return nullptr;
	}
	bool InSpace() const { return pev->iuser4 != 0; }
	bool HasSize() const { return m_size.x > 0 && m_size.y > 0 && m_size.z > 0; }
	std::vector<CBaseEntity*> Gate() const;
	bool MoveGate(bool open);
	bool GateNeeded() const;
	void WakeGate();
	void EXPORT GateThink();
	void Show(float seconds);
	static void CmdShow();
	int m_bay = 0;
	Vector m_size = g_vecZero;
	string_t m_exit = 0;
	string_t m_gate = 0;
	EHANDLE m_gateVoice;	   // the door the gate's sound comes from while it moves
	float m_nextGateWord = 0; // when the console hears again that a ship waits
};

LINK_ENTITY_TO_CLASS(info_h9_dock, CH9Dock);

// The doors over the bay that still stand: one shot to pieces leaves its way free.
std::vector<CBaseEntity*> CH9Dock::Gate() const
{
	std::vector<CBaseEntity*> doors;
	CBaseEntity* e = nullptr;
	while (m_gate && (e = UTIL_FindEntityByTargetname(e, STRING(m_gate))) != nullptr)
		if ((FClassnameIs(e->pev, "func_door") || FClassnameIs(e->pev, "func_door_rotating")) && (e->pev->flags & FL_KILLME) == 0 && e->pev->deadflag != DEAD_DEAD)
			doors.push_back(e);
	return doors;
}

// A gate door that has stood still on its way for GATE_STUCK seconds (something blocked it, as a ship still in the opening while the gate
// shuts: a gate door never goes back by itself, wait -1) is put at the end it was going to, so the roof never stays half open
constexpr float GATE_STUCK = 2.0f;
struct GateWay
{
	Vector at;
	float since;
};
static GateWay s_gateWay[2048];

static void GateUnstick(CBaseEntity* e)
{
	CBaseToggle* door = static_cast<CBaseToggle*>(e);
	const int state = door->GetToggleState();
	const int i = e->entindex();
	if ((state != TS_GOING_UP && state != TS_GOING_DOWN) || i <= 0 || i >= 2048)
		return;
	GateWay& w = s_gateWay[i];
	if ((e->pev->origin - w.at).Length() > 0.5f || w.since <= 0.0f || w.since > gpGlobals->time)
	{
		w.at = e->pev->origin;
		w.since = gpGlobals->time;
		return;
	}
	if (gpGlobals->time - w.since < GATE_STUCK)
		return;
	const bool up = state == TS_GOING_UP;
	e->pev->velocity = g_vecZero;
	UTIL_SetOrigin(e->pev, up ? door->m_vecPosition2 : door->m_vecPosition1);
	door->m_toggle_state = up ? TS_AT_TOP : TS_AT_BOTTOM;
	e->pev->nextthink = -1;
	w.since = 0.0f;
	ALERT(at_console, "h9 ship: a gate door (%s) was stuck on its way and is put %s\n", STRING(e->pev->targetname), up ? "open" : "shut");
}

// Sends every door of the gate to one end; true once all are there. A door on its way to the other end is sent back when it has arrived.
bool CH9Dock::MoveGate(bool open)
{
	bool arrived = true;
	for (CBaseEntity* e : Gate())
	{
		GateUnstick(e);
		const int state = e->GetToggleState();
		if (state == (open ? TS_AT_TOP : TS_AT_BOTTOM))
			continue;
		arrived = false;
		if (state != (open ? TS_AT_BOTTOM : TS_AT_TOP))
			continue;
		e->pev->spawnflags |= SF_DOOR_NO_AUTO_RETURN; // it stays until it is sent back
		e->pev->dmg = 0;
		e->Use(this, this, USE_TOGGLE, 0);
		if (!m_gateVoice)
		{
			m_gateVoice = e;
			EMIT_SOUND_DYN(e->edict(), CHAN_STATIC, SND_GATE, VOL_NORM, GATE_ATTN, 0, GATE_PITCH);
		}
	}
	if (arrived && m_gateVoice)
	{
		CBaseEntity* e = m_gateVoice;
		STOP_SOUND(e->edict(), CHAN_STATIC, SND_GATE);
		EMIT_SOUND_DYN(e->edict(), CHAN_STATIC, SND_GATE_STOP, VOL_NORM, GATE_ATTN, 0, GATE_PITCH);
		m_gateVoice = nullptr;
	}
	return arrived;
}

void CH9Dock::WakeGate()
{
	m_nextGateWord = gpGlobals->time + 20.0f;
	SetThink(&CH9Dock::GateThink);
	pev->nextthink = gpGlobals->time + 0.01f;
}

static void GridLine(const Vector& from, const Vector& to, float seconds, int width, int r, int g, int b)
{
	MESSAGE_BEGIN(MSG_ALL, SVC_TEMPENTITY);
	WRITE_BYTE(TE_BEAMPOINTS);
	WRITE_COORD(from.x);
	WRITE_COORD(from.y);
	WRITE_COORD(from.z);
	WRITE_COORD(to.x);
	WRITE_COORD(to.y);
	WRITE_COORD(to.z);
	WRITE_SHORT(g_gridSprite);
	WRITE_BYTE(0);					   // start frame
	WRITE_BYTE(0);					   // frame rate
	WRITE_BYTE((int)(seconds * 10.0f)); // life, tenths
	WRITE_BYTE(width);				   // tenths
	WRITE_BYTE(0);					   // noise
	WRITE_BYTE(r);
	WRITE_BYTE(g);
	WRITE_BYTE(b);
	WRITE_BYTE(200); // brightness
	WRITE_BYTE(0);	 // scroll
	MESSAGE_END();
}

// The bay's volume in amber and a grid on its floor in cyan, counted from the dock's middle: for everybody, for a short time.
void CH9Dock::Show(float seconds)
{
	const Vector c = pev->origin + Vector(0, 0, 2);
	const float x = m_size.x * 0.5f, y = m_size.y * 0.5f, z = m_size.z;
	for (int i = 0; i < 4; i++)
	{
		const float sx = (i & 1) ? x : -x, sy = (i & 2) ? y : -y;
		GridLine(c + Vector(sx, sy, 0), c + Vector(sx, sy, z), seconds, 60, 255, 170, 40);
		const float h = (i & 2) ? z : 0;
		const float side = (i & 1) ? 1.0f : -1.0f;
		GridLine(c + Vector(-x, side * y, h), c + Vector(x, side * y, h), seconds, 60, 255, 170, 40);
		GridLine(c + Vector(side * x, -y, h), c + Vector(side * x, y, h), seconds, 60, 255, 170, 40);
	}
	for (float at = 0; at < x; at += GRID_STEP)
	{
		GridLine(c + Vector(at, -y, 0), c + Vector(at, y, 0), seconds, at ? 20 : 50, 40, 200, 255);
		if (at)
			GridLine(c + Vector(-at, -y, 0), c + Vector(-at, y, 0), seconds, 20, 40, 200, 255);
	}
	for (float at = 0; at < y; at += GRID_STEP)
	{
		GridLine(c + Vector(-x, at, 0), c + Vector(x, at, 0), seconds, at ? 20 : 50, 40, 200, 255);
		if (at)
			GridLine(c + Vector(-x, -at, 0), c + Vector(x, -at, 0), seconds, 20, 40, 200, 255);
	}
}

// h9_dock_show [bay] [seconds]: bay 0 or none, every bay (the clients draw about 128 lines at once: three large bays)
void CH9Dock::CmdShow()
{
	const int bay = CMD_ARGC() > 1 ? atoi(CMD_ARGV(1)) : 0;
	float seconds = CMD_ARGC() > 2 ? atof(CMD_ARGV(2)) : 15.0f;
	seconds = V_max(1.0f, V_min(25.0f, seconds));
	int shown = 0;
	CBaseEntity* e = nullptr;
	while ((e = UTIL_FindEntityByClassname(e, "info_h9_dock")) != nullptr)
	{
		CH9Dock* dock = static_cast<CH9Dock*>(e);
		if (bay > 0 && dock->m_bay != bay)
			continue;
		if (!dock->HasSize())
		{
			Say("h9 dock: bay %d has no size key\n", dock->m_bay);
			continue;
		}
		dock->Show(seconds);
		Say("h9 dock: bay %d at (%.0f %.0f %.0f): %.0f long (x), %.0f wide (y), %.0f high; shown for %.0f s, a square is %.0f\n", dock->m_bay,
			dock->pev->origin.x, dock->pev->origin.y, dock->pev->origin.z, dock->m_size.x, dock->m_size.y, dock->m_size.z, seconds, GRID_STEP);
		shown++;
	}
	if (!shown)
		Say(bay > 0 ? "h9 dock: nothing to show for bay %d\n" : "h9 dock: this map has no bay to show\n", bay);
}

// Called from CWorld::Precache.
void H9SubBsp_Precache()
{
	g_subBsps.clear();
	g_gridSprite = PRECACHE_MODEL(SPR_GRID);
	g_mapLoadTime = gpGlobals->time;
	PrecacheList("subbsp.txt");
	char mapList[96];
	snprintf(mapList, sizeof(mapList), "maps/%s_subbsp.txt", STRING(gpGlobals->mapname));
	PrecacheList(mapList);
}

class CH9SubBsp : public CBaseEntity
{
public:
	bool KeyValue(KeyValueData* pkvd) override;
	void Precache() override;
	void Spawn() override;
	void Use(CBaseEntity* pActivator, CBaseEntity* pCaller, USE_TYPE useType, float value) override;
	void Blocked(CBaseEntity* pOther) override;
	void EXPORT FlightThink();

	bool Describe(H9Ship& ship);
	CBaseEntity* Part(const char* name);
	bool Flying() const { return (pev->flags & FL_KILLME) == 0 && m_flight != PARKED; }
	bool Waiting() const { return Flying() && m_waiting; }
	int Bay() const { return m_bay; }
	void GateOpened();
	static CH9SubBsp* InBay(int bay);
	static void CmdLand();
	static void CmdLaunch();
	static void CmdDown();
	static void CmdList();
	static void CmdSize();
	static void CmdClear();
	static void CmdEngines();

private:
	enum Flight
	{
		PARKED,
		LANDING,
		LAUNCHING
	};
	void SpawnChildren(const SubBsp& s);
	void RemoveChildren();
	void LetFall();
	void SetFlight(Flight flight);
	static float Frame();
	void LiftPlayers();
	void RemoveAll();
	void StartFlight(Flight flight, float seconds);
	void LiftOff(float seconds);
	void Touchdown();
	void ExtendRamps(const SubBsp& s);
	void RampThink();
	void Clamps();
	void FlightEffects(float height);
	string_t m_bsp = 0;
	string_t m_instance = 0;
	int m_numChildren = 0;
	EHANDLE m_children[MAX_CHILDREN];

	Flight m_flight = PARKED;
	int m_bay = 0;			 // the bay it landed in, 0 = placed by the map or a plugin
	bool m_sealed = false;	 // that bay is in open space
	bool m_waiting = false;	 // its flight begins when the gate over the bay is open
	Vector m_ground;		 // where it stands landed
	float m_height = 0;		 // how far above that the flight begins or ends
	float m_seconds = 0;	 // how long the flight takes
	float m_start = 0;		 // pev->ltime when it began: that clock stands still while the ship is blocked
	float m_flame = 3.0f;	 // the size of its engines' flames
	bool m_dust = false;	 // the last pass of the effects blew dust: every other one does
	float m_nextEffects = 0;
	float m_nextBlocked = 0;
	EHANDLE m_glow[MAX_EXHAUSTS];
	struct Ramp
	{
		EHANDLE ent;
		Vector to;	  // where it stands when it is out
		int movetype; // what it had before it slid
		int solid;
	};
	std::vector<Ramp> m_ramps; // what slides out of the hull after touchdown (arp_h9_ships_ramp)
};

LINK_ENTITY_TO_CLASS(info_h9_subbsp, CH9SubBsp);

bool CH9SubBsp::KeyValue(KeyValueData* pkvd)
{
	if (FStrEq(pkvd->szKeyName, "bsp"))
	{
		m_bsp = ALLOC_STRING(pkvd->szValue);
		return true;
	}
	if (FStrEq(pkvd->szKeyName, "instance"))
	{
		m_instance = ALLOC_STRING(pkvd->szValue);
		return true;
	}
	return CBaseEntity::KeyValue(pkvd);
}

void CH9SubBsp::Precache()
{
	// a map's own info_h9_subbsp spawns during map load and may precache its BSP itself; a run-time one must use a listed BSP
	if (m_bsp && !FindSubBsp(STRING(m_bsp)) && gpGlobals->time <= g_mapLoadTime + 0.01f)
		PrecacheOne(STRING(m_bsp));
}

void CH9SubBsp::Spawn()
{
	Precache();
	const SubBsp* s = m_bsp ? FindSubBsp(STRING(m_bsp)) : nullptr;
	if (!s)
	{
		ALERT(at_console, "h9 subbsp: %s is not precached (list it in subbsp.txt or maps/<map>_subbsp.txt)\n",
			m_bsp ? STRING(m_bsp) : "(no bsp key)");
		UTIL_Remove(this);
		return;
	}
	pev->angles = g_vecZero;
	pev->solid = SOLID_BSP;
	pev->movetype = MOVETYPE_PUSH;
	SET_MODEL(ENT(pev), STRING(s->pathString));
	if (m_waiting) // over a gate that is still shut: not there yet
	{
		pev->solid = SOLID_NOT;
		pev->effects |= EF_NODRAW;
		UTIL_SetOrigin(pev, pev->origin);
		return;
	}
	UTIL_SetOrigin(pev, pev->origin);
	SpawnChildren(*s); // of a ship that comes down, only what is placed in flight; the rest at touchdown
	if (m_flight == LANDING)
		return;
	ALERT(at_console, "h9 subbsp: %s placed at %.0f %.0f %.0f with %d entities\n", STRING(m_bsp), pev->origin.x, pev->origin.y,
		pev->origin.z, m_numChildren);
}

void CH9SubBsp::SpawnChildren(const SubBsp& s)
{
	const char* text = s.entities.c_str();
	char token[2048];
	std::vector<std::pair<std::string, std::string>> keys;
	while ((text = NextToken(text, token, sizeof(token))) != nullptr)
	{
		if (token[0] != '{')
			break;
		keys.clear();
		while ((text = NextToken(text, token, sizeof(token))) != nullptr && token[0] != '}')
		{
			std::string key = token;
			if (!(text = NextToken(text, token, sizeof(token))))
				break;
			keys.emplace_back(key, token);
		}
		std::string cls, when;
		for (auto& kv : keys)
			if (kv.first == "classname")
				cls = kv.second;
			else if (kv.first == "h9_when")
				when = kv.second;
		const bool flying = m_flight != PARKED;
		if (flying ? when != "sealed" && when != "flight" : when == "flight" || when == (m_bay > 0 && !m_sealed ? "sealed" : "docked"))
			continue;
		if (cls.empty() || (SkipClass(cls.c_str()) && !SwitchableLight(cls, keys)) || m_numChildren >= MAX_CHILDREN)
			continue;
		edict_t* child = CREATE_NAMED_ENTITY(ALLOC_STRING(cls.c_str()));
		if (FNullEnt(child))
		{
			ALERT(at_console, "h9 subbsp: no entity class %s\n", cls.c_str());
			continue;
		}
		bool hasOrigin = false;
		for (auto& kv : keys)
		{
			std::string value = kv.second;
			if (kv.first == "h9_when")
				continue;
			if (kv.first == "model" && !value.empty() && value[0] == '*')
				value = s.path + value;
			else if (kv.first == "origin")
			{
				float x = 0, y = 0, z = 0;
				sscanf(value.c_str(), "%f %f %f", &x, &y, &z);
				char moved[96];
				snprintf(moved, sizeof(moved), "%g %g %g", x + pev->origin.x, y + pev->origin.y, z + pev->origin.z);
				value = moved;
				hasOrigin = true;
			}
			else if (IsNameKey(kv.first.c_str()) && !value.empty() && value[0] == '@')
				value.erase(0, 1); // the host map's own name
			else if (m_instance && IsNameKey(kv.first.c_str()) && !value.empty())
				value = std::string(STRING(m_instance)) + "_" + value;
			KeyValueData kvd;
			kvd.szClassName = const_cast<char*>(cls.c_str());
			kvd.szKeyName = const_cast<char*>(kv.first.c_str());
			kvd.szValue = const_cast<char*>(value.c_str());
			kvd.fHandled = 0;
			DispatchKeyValue(child, &kvd);
		}
		if (!hasOrigin)
		{
			// a brush entity without an origin brush: its faces are in the BSP's own space, so it stands at the instance's origin
			child->v.origin = pev->origin;
		}
		if (DispatchSpawn(child) < 0 || FNullEnt(child))
			continue;
		if (flying)
		{
			child->v.solid = SOLID_NOT;
			child->v.movetype = MOVETYPE_NOCLIP; // FlightThink gives it the ship's speed
			UTIL_SetOrigin(&child->v, pev->origin);
		}
		child->v.euser4 = edict();
		child->v.iuser4 = when == "docked" ? 1 : 0;
		m_children[m_numChildren++] = CBaseEntity::Instance(child);
	}
}

// Using the instance (a plugin's dllfunc(DLLFunc_Use), or a trigger aimed at its targetname) removes it and everything it
// placed. UpdateOnRemove is not virtual in this SDK, and making it so would move the vtable offsets plugins use.
void CH9SubBsp::Use(CBaseEntity* pActivator, CBaseEntity* pCaller, USE_TYPE useType, float value)
{
	RemoveAll();
}

void CH9SubBsp::SetFlight(Flight flight)
{
	m_flight = flight;
	pev->iuser2 = flight;
}

// What lies on the ship's floors (a dropped pack) has come to rest there: it falls once they are gone.
void CH9SubBsp::LetFall()
{
	for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities; i++)
	{
		edict_t* e = INDEXENT(i);
		if (!e || 0 != e->free || (e->v.movetype != MOVETYPE_TOSS && e->v.movetype != MOVETYPE_BOUNCE) || (e->v.flags & FL_ONGROUND) == 0)
			continue;
		const edict_t* on = e->v.groundentity;
		if (!on || (on != edict() && on->v.euser4 != edict()))
			continue;
		e->v.flags &= ~FL_ONGROUND;
		e->v.groundentity = nullptr;
	}
}

void CH9SubBsp::RemoveChildren()
{
	// a TS door or breakable makes an info_breakable that brings it back once broken, and is its owner: it goes too
	CBaseEntity* helper = nullptr;
	while ((helper = UTIL_FindEntityByClassname(helper, "info_breakable")) != nullptr)
		for (int i = 0; i < m_numChildren; i++)
			if (CBaseEntity* e = m_children[i]; e && helper->pev->owner == e->edict())
			{
				UTIL_Remove(helper);
				break;
			}
	for (int i = 0; i < m_numChildren; i++)
		if (CBaseEntity* e = m_children[i])
		{
			STOP_SOUND(e->edict(), CHAN_STATIC, SND_GATE); // a ramp still sliding
			UTIL_Remove(e);
		}
	m_numChildren = 0;
	m_ramps.clear();
}

void CH9SubBsp::RemoveAll()
{
	LetFall();
	RemoveChildren();
	if (m_flight != PARKED)
		STOP_SOUND(ENT(pev), CHAN_STATIC, SND_THRUST);
	for (EHANDLE& glow : m_glow)
		if (CBaseEntity* e = glow)
			UTIL_Remove(e);
	UTIL_Remove(this);
}

void CH9SubBsp::StartFlight(Flight flight, float seconds)
{
	const SubBsp* s = FindSubBsp(STRING(m_bsp));
	SetFlight(flight);
	m_seconds = seconds;
	m_start = pev->ltime;
	m_nextEffects = 0;
	// the flame of an engine is as large as the ship is wide: the sprite is 3 times its size on the 1056 units of the cargo ship
	m_flame = s ? V_max(0.5f, V_min(9.0f, V_min(s->maxs.x - s->mins.x, s->maxs.y - s->mins.y) / 352.0f)) : 3.0f;
	for (size_t i = 0; s && i < s->exhausts.size(); i++)
	{
		CSprite* glow = CSprite::SpriteCreate(SPR_EXHAUST, pev->origin + s->exhausts[i], false);
		if (!glow)
			continue;
		glow->SetTransparency(kRenderTransAdd, 120, 180, 255, 255, kRenderFxNone);
		glow->SetScale(m_flame);
		m_glow[i] = glow;
	}
	SetThink(&CH9SubBsp::FlightThink);
	pev->flags |= FL_ALWAYSTHINK;
	pev->nextthink = pev->ltime + THINK_AHEAD;
}

// The length of one server frame. The ship's speed is set anew in each, and its parts are put where it is. A pusher stops at its next think and frames are not all of
// one length, so that think is always far ahead, and FL_ALWAYSTHINK makes it come after every move.
float CH9SubBsp::Frame()
{
	return V_max(0.001f, V_min(0.1f, gpGlobals->frametime));
}

// Height over the pad: it falls with the square of the time left, so a landing ends slow and a take-off begins slow.
void CH9SubBsp::FlightThink()
{
	const float t = (pev->ltime - m_start) / m_seconds;
	if (t >= 1.0f)
	{
		pev->velocity = g_vecZero;
		if (m_flight == LANDING)
			Touchdown();
		else
			RemoveAll();
		return;
	}
	const float frame = Frame();
	const float next = V_min(1.0f, t + frame / m_seconds);
	const float left = m_flight == LANDING ? 1.0f - next : next;
	const float height = m_height * left * left;
	pev->velocity = Vector(0, 0, (m_ground.z + height - pev->origin.z) / frame);
	for (int i = 0; i < m_numChildren; i++)
		if (CBaseEntity* e = m_children[i])
		{
			// they go where the ship is, in the same frame, and never by themselves
			UTIL_SetOrigin(e->pev, pev->origin);
			e->pev->velocity = g_vecZero;
		}

	const SubBsp* s = FindSubBsp(STRING(m_bsp));
	for (size_t i = 0; s && i < s->exhausts.size(); i++)
		if (CBaseEntity* glow = m_glow[i])
		{
			UTIL_SetOrigin(glow->pev, pev->origin + s->exhausts[i]);
			glow->pev->scale = m_flame * RANDOM_FLOAT(0.8f, 1.15f);
		}
	if (gpGlobals->time >= m_nextEffects)
	{
		m_nextEffects = gpGlobals->time + 0.3f;
		FlightEffects(pev->origin.z - m_ground.z);
	}
	pev->nextthink = pev->ltime + THINK_AHEAD;
}

// Apollo RP's ship settings (ARP_H9Ships registers them; a server without it keeps these as they were): arp_h9_ships_shake, the
// percent of every shake here; arp_h9_ships_sound_reach, how far the ship's own sounds carry (attenuation 1000 / reach, none from
// 64000 on, 0: the attenuation given); arp_h9_ships_from_sky 1, a flight under the sky begins and ends over it
static float ShipCvar(const char* name, float none)
{
	const cvar_t* c = CVAR_GET_POINTER(name);
	return c ? c->value : none;
}

static float ShipShake()
{
	return V_max(0.0f, V_min(100.0f, ShipCvar("arp_h9_ships_shake", 100.0f))) / 100.0f;
}

static float ShipAttn(float attn)
{
	const float reach = ShipCvar("arp_h9_ships_sound_reach", 0.0f);
	if (reach <= 0.0f)
		return attn;
	return reach >= 64000.0f ? ATTN_NONE : 1000.0f / reach;
}

// The ground shakes at full strength beside the ship, less with the distance, and not at all SHAKE_RADIUS away. Where the bay is out of sight, behind rock or in
// another part of the map, only a faint rumble is left.
static void ShakeAround(const SubBsp& s, const Vector& ground, const Vector& pad, float amplitude)
{
	unsigned char* sight = g_engfuncs.pfnSetFatPVS(pad + Vector(0, 0, 64));
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBaseEntity* p = UTIL_PlayerByIndex(i);
		if (!p || !p->IsPlayer())
			continue;
		Vector off; // from the nearest point of the ship as it stands on the pad
		for (int k = 0; k < 3; k++)
			off[k] = p->pev->origin[k] - V_max(ground[k] + s.mins[k], V_min(ground[k] + s.maxs[k], p->pev->origin[k]));
		const float far_ = (off.Length() - SHAKE_FULL) / (SHAKE_RADIUS - SHAKE_FULL);
		float strength = amplitude * ShipShake() * (1.0f - V_max(0.0f, V_min(1.0f, far_)));
		if (sight && 0 == g_engfuncs.pfnCheckVisibility(p->edict(), sight))
			strength *= SHAKE_UNSEEN;
		if (strength > 0.2f)
			UTIL_ScreenShake(p->pev->origin, strength, 120.0f, 0.6f, 1.0f); // a reach of 1: this player only
	}
}

void CH9SubBsp::FlightEffects(float height)
{
	const SubBsp* s = FindSubBsp(STRING(m_bsp));
	if (!s)
		return;
	const float near_ = 1.0f - V_min(1.0f, V_max(0.0f, height / V_max(1.0f, m_height)));
	const Vector pad = m_ground + Vector((s->mins.x + s->maxs.x) * 0.5f, (s->mins.y + s->maxs.y) * 0.5f, s->mins.z);
	// the engines: louder and higher the closer the ship is to the pad. The first one starts the loop; a later one changes it, and starts it for a player who has
	// joined since.
	EMIT_SOUND_DYN(ENT(pev), CHAN_STATIC, SND_THRUST, 0.75f + 0.25f * near_, ShipAttn(0.3f), SND_CHANGE_VOL | SND_CHANGE_PITCH, static_cast<int>(88.0f + 20.0f * near_));
	ShakeAround(*s, m_ground, pad, 2.0f + 8.0f * near_);
	m_dust = !m_dust;
	if (height > DUST_HEIGHT || !g_dustModel || !m_dust)
		return;
	// the dust fits the ship: puffs as large as its shorter side asks for, one in each stretch of its longer side, nose to stern
	const float sizeX = s->maxs.x - s->mins.x, sizeY = s->maxs.y - s->mins.y;
	const bool alongX = sizeX >= sizeY;
	const float length = alongX ? sizeX : sizeY, width = alongX ? sizeY : sizeX;
	const float puff = V_max(1.5f, V_min(12.0f, width / 132.0f)); // the sprite's scale; it is 32 x 48 units at 1
	const int count = V_max(3, V_min(12, static_cast<int>(length / (32.0f * puff) + 0.5f)));
	for (int i = 0; i < count; i++)
	{
		const float scale = puff * RANDOM_FLOAT(0.8f, 1.25f);
		const float along = ((i + RANDOM_FLOAT(0, 1)) / count - 0.5f) * length, across = RANDOM_FLOAT(-0.5f, 0.5f) * width;
		const Vector at = pad + Vector(alongX ? along : across, alongX ? across : along, 24.0f * scale); // it stands on the pad
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, at);
		WRITE_BYTE(TE_SPRITE); // added to the picture, so pale; TE_SMOKE draws it nearly black
		WRITE_COORD(at.x);
		WRITE_COORD(at.y);
		WRITE_COORD(at.z);
		WRITE_SHORT(g_dustModel);
		WRITE_BYTE(static_cast<int>(scale * 10));
		WRITE_BYTE(RANDOM_LONG(25, 45)); // brightness
		MESSAGE_END();
	}
}

// The pad's clamps catch the ship at a landing and let it go at a take-off: the clang, and sparks under the stern and under the nose.
void CH9SubBsp::Clamps()
{
	EMIT_SOUND_DYN(ENT(pev), CHAN_BODY, SND_CLAMP, VOL_NORM, ShipAttn(0.4f), 0, PITCH_NORM);
	const SubBsp* s = FindSubBsp(STRING(m_bsp));
	if (!s)
		return;
	const float z = m_ground.z + s->mins.z + 8;
	for (float part : {0.2f, 0.8f})
		UTIL_Sparks(Vector(m_ground.x + s->mins.x + (s->maxs.x - s->mins.x) * part, m_ground.y + (s->mins.y + s->maxs.y) * 0.5f, z));
}

void CH9SubBsp::Touchdown()
{
	const SubBsp* s = FindSubBsp(STRING(m_bsp));
	STOP_SOUND(ENT(pev), CHAN_STATIC, SND_THRUST);
	for (EHANDLE& glow : m_glow)
	{
		if (CBaseEntity* e = glow)
			UTIL_Remove(e);
		glow = nullptr;
	}
	SetFlight(PARKED);
	SetThink(nullptr);
	pev->flags &= ~FL_ALWAYSTHINK;
	pev->nextthink = 0;
	pev->solid = SOLID_BSP; // Blocked may have made it none
	UTIL_SetOrigin(pev, m_ground);
	Clamps();
	if (!s)
		return;
	RemoveChildren();
	SpawnChildren(*s);
	ExtendRamps(*s);
	LiftPlayers();
	Say("h9 ship: %s is down in bay %d with %d entities\n", STRING(m_bsp), m_bay, m_numChildren);
}

// What is only there while the ship is docked and is a fixed wall (the ramp down to the pad) slides out of the hull, away from the ship's middle
// along its longer flat side, over arp_h9_ships_ramp seconds (0: it is there at once). It passes through whoever stands there while it slides;
// once it is out it is solid again and they are set on top of it.
void CH9SubBsp::ExtendRamps(const SubBsp& s)
{
	m_ramps.clear();
	const float seconds = V_min(10.0f, ShipCvar("arp_h9_ships_ramp", 0.0f));
	if (seconds <= 0.0f)
		return;
	const Vector middle = pev->origin + (s.mins + s.maxs) * 0.5f;
	for (int i = 0; i < m_numChildren; i++)
	{
		CBaseEntity* e = m_children[i];
		if (!e || e->pev->iuser4 != 1 || !FClassnameIs(e->pev, "func_wall"))
			continue;
		const Vector lo = e->pev->absmin, hi = e->pev->absmax, centre = (lo + hi) * 0.5f;
		const int axis = fabs(centre.x - middle.x) >= fabs(centre.y - middle.y) ? 0 : 1;
		const float sign = (axis == 0 ? centre.x - middle.x : centre.y - middle.y) >= 0.0f ? 1.0f : -1.0f;
		const float length = axis == 0 ? hi.x - lo.x : hi.y - lo.y;
		if (length < 8.0f)
			continue;
		Ramp r;
		r.ent = e;
		r.to = e->pev->origin;
		r.movetype = e->pev->movetype;
		r.solid = e->pev->solid;
		Vector from = r.to;
		if (axis == 0)
			from.x -= sign * length;
		else
			from.y -= sign * length;
		e->pev->solid = SOLID_NOT;
		e->pev->movetype = MOVETYPE_NOCLIP;
		UTIL_SetOrigin(e->pev, from);
		e->pev->velocity = (r.to - from) / seconds;
		EMIT_SOUND(e->edict(), CHAN_STATIC, SND_GATE, 1.0f, ShipAttn(ATTN_NORM));
		m_ramps.push_back(r);
	}
	if (m_ramps.empty())
		return;
	SetThink(&CH9SubBsp::RampThink);
	pev->nextthink = pev->ltime + seconds;
}

void CH9SubBsp::RampThink()
{
	for (Ramp& r : m_ramps)
		if (CBaseEntity* e = r.ent)
		{
			e->pev->velocity = g_vecZero;
			e->pev->movetype = r.movetype;
			e->pev->solid = r.solid;
			UTIL_SetOrigin(e->pev, r.to);
			STOP_SOUND(e->edict(), CHAN_STATIC, SND_GATE);
			EMIT_SOUND(e->edict(), CHAN_STATIC, SND_GATE_STOP, 1.0f, ShipAttn(ATTN_NORM));
		}
	m_ramps.clear();
	SetThink(nullptr);
	pev->nextthink = 0;
	LiftPlayers();
}

// The ramp reaches past the ship's own bounds: whoever stood where it now lies is set on top of it.
void CH9SubBsp::LiftPlayers()
{
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBaseEntity* p = UTIL_PlayerByIndex(i);
		if (!p || !p->IsAlive())
			continue;
		const int hull = (p->pev->flags & FL_DUCKING) != 0 ? head_hull : human_hull;
		for (int up = 0; up <= 72; up += 4)
		{
			const Vector at = p->pev->origin + Vector(0, 0, static_cast<float>(up));
			TraceResult tr;
			UTIL_TraceHull(at, at, dont_ignore_monsters, hull, p->edict(), &tr);
			if (0 != tr.fStartSolid)
				continue;
			if (up > 0)
				UTIL_SetOrigin(p->pev, at);
			break;
		}
	}
}

CH9SubBsp* CH9SubBsp::InBay(int bay)
{
	CBaseEntity* e = nullptr;
	while ((e = UTIL_FindEntityByClassname(e, "info_h9_subbsp")) != nullptr)
		if (!(e->pev->flags & FL_KILLME) && static_cast<CH9SubBsp*>(e)->m_bay == bay)
			return static_cast<CH9SubBsp*>(e);
	return nullptr;
}

// A standing player fits here, with a floor close under him. At becomes where he would stand.
static bool Standable(CBaseEntity* p, Vector& at)
{
	TraceResult tr;
	const bool large = !p->IsPlayer() && V_max(p->pev->size.x, p->pev->size.y) > 40.0f; // a mech or a big creature needs the wide hull's room
	UTIL_TraceHull(at + Vector(0, 0, 40), at - Vector(0, 0, 40), dont_ignore_monsters, large ? large_hull : human_hull, p->edict(), &tr);
	if (0 != tr.fStartSolid || 0 != tr.fAllSolid || tr.flFraction >= 1.0f || tr.vecPlaneNormal.z < 0.7f)
		return false;
	at = tr.vecEndPos + Vector(0, 0, large ? 5.0f : 1.0f); // the wide hull's middle is 32 over the floor, a standing player's 36
	return true;
}

// The free spots of a pad beside a ship that stands at origin.
static std::vector<Vector> PadSpots(const SubBsp& s, const Vector& origin, CH9Dock* dock)
{
	constexpr float STEP = 48.0f, GAP = 40.0f;
	const Vector lo = origin + s.mins, hi = origin + s.maxs;
	const Vector middle = dock ? dock->pev->origin : Vector((lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, lo.z);
	const float x = dock && dock->HasSize() ? dock->m_size.x * 0.5f : (hi.x - lo.x) * 0.5f + 256;
	const float y = dock && dock->HasSize() ? dock->m_size.y * 0.5f : (hi.y - lo.y) * 0.5f + 256;
	std::vector<Vector> spots;
	for (float dx = -x + 24; dx <= x - 24; dx += STEP)
		for (float dy = -y + 24; dy <= y - 24; dy += STEP)
		{
			const Vector at(middle.x + dx, middle.y + dy, middle.z + 37);
			if (at.x < lo.x - GAP || at.x > hi.x + GAP || at.y < lo.y - GAP || at.y > hi.y + GAP)
				spots.push_back(at);
		}
	return spots;
}

// Puts somebody (a player, a bot, a creature) at the dock's exit, else on the nearest of the spots, else where players spawn. False: no room anywhere.
static bool PutAside(CBaseEntity* p, CH9Dock* dock, std::vector<Vector>& spots)
{
	static const Vector around[] = {Vector(0, 0, 0), Vector(40, 0, 0), Vector(-40, 0, 0), Vector(0, 40, 0), Vector(0, -40, 0), Vector(40, 40, 0),
		Vector(-40, -40, 0), Vector(40, -40, 0), Vector(-40, 40, 0)};
	Vector to;
	bool found = false;
	const auto tryAround = [&](const Vector& middleOf)
	{
		for (const Vector& offset : around)
			if (!found)
			{
				to = middleOf + offset;
				found = Standable(p, to);
			}
	};
	if (CBaseEntity* exit = dock && dock->m_exit ? UTIL_FindEntityByTargetname(nullptr, STRING(dock->m_exit)) : nullptr)
		tryAround(exit->pev->origin);
	if (!found)
	{
		const Vector from = p->pev->origin;
		std::sort(spots.begin(), spots.end(), [&from](const Vector& a, const Vector& b) { return (a - from).Length2D() < (b - from).Length2D(); });
		for (size_t k = 0; !found && k < spots.size(); k++)
		{
			to = spots[k];
			found = Standable(p, to);
		}
	}
	for (const char* cls : {"info_player_deathmatch", "info_player_start"})
	{
		CBaseEntity* spot = nullptr;
		while (!found && (spot = UTIL_FindEntityByClassname(spot, cls)) != nullptr)
			tryAround(spot->pev->origin);
	}
	if (!found)
		return false;
	if (!p->IsPlayer())
		to.z += VEC_HULL_MIN.z - p->pev->mins.z; // a creature's origin may be at its feet
	p->pev->velocity = p->pev->basevelocity = g_vecZero;
	p->pev->flags &= ~FL_ONGROUND;
	p->pev->groundentity = nullptr;
	UTIL_SetOrigin(p->pev, to);
	return true;
}

// Everyone who is inside a ship's bounds when it stands at origin is put beside it (PutAside). Moved counts them; returns how many could not be moved.
static int MoveOff(const SubBsp& s, const Vector& origin, CH9Dock* dock, int& moved)
{
	const Vector lo = origin + s.mins, hi = origin + s.maxs;
	std::vector<Vector> spots = PadSpots(s, origin, dock);
	moved = 0;
	int left = 0;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBaseEntity* p = UTIL_PlayerByIndex(i);
		if (!p || !p->IsAlive() || !Overlaps(p, lo, hi))
			continue;
		if (PutAside(p, dock, spots))
			moved++;
		else
			left++;
	}
	return left;
}

// Somebody stands in its way. The pusher stays where it is and its clock waits with it, so one bot or citizen under it kept a ship in the sky for
// good: whoever it is, a player, a bot or a creature, is put beside the pad at once, and the ship goes on. What cannot be moved (a thing, or no
// room anywhere) it flies through from there on, solid again as it stands on the pad (Touchdown).
void CH9SubBsp::Blocked(CBaseEntity* pOther)
{
	const SubBsp* s = FindSubBsp(STRING(m_bsp));
	CH9Dock* dock = m_bay > 0 ? CH9Dock::Find(m_bay) : nullptr;
	const bool somebody = pOther && pOther->pev->solid != SOLID_BSP && pOther->pev->movetype != MOVETYPE_PUSH && pOther->pev->movetype != MOVETYPE_NONE &&
						  (pOther->IsPlayer() || (pOther->pev->flags & FL_MONSTER) != 0 || pOther->pev->takedamage != DAMAGE_NO);
	bool aside = false;
	if (s && somebody)
	{
		std::vector<Vector> spots = PadSpots(*s, m_ground, dock);
		aside = PutAside(pOther, dock, spots);
	}
	if (aside && pOther->IsPlayer())
		CLIENT_PRINTF(pOther->edict(), print_center, m_flight == LAUNCHING ? "A ship is taking off here:\nyou are put beside the pad\n" : "A ship is landing here:\nyou are put beside the pad\n");
	if (!aside)
		pev->solid = SOLID_NOT;
	if (gpGlobals->time < m_nextBlocked)
		return;
	m_nextBlocked = gpGlobals->time + 5.0f;
	Say("h9 ship: %s over bay %d: %s was in the way and is %s\n", STRING(m_bsp), m_bay, pOther ? STRING(pOther->pev->classname) : "something",
		aside ? "put beside the pad" : "flown through");
}

// How far above its pad a ship's flight begins or ends: as high as there is room for the whole ship. A trace goes through the sky, and another part of the
// map may lie above it, so the lowest sky over the ship is looked for as well. The bay's gate will be open. With arp_h9_ships_from_sky 1 a bay under the
// sky has its flight begin and end with the whole ship over the sky's brush, so it comes down through the sky and goes up into it (FLIGHT_SKY_MAX at most;
// a bay with no sky over it as before).
static float FlightHeight(const SubBsp& s, const Vector& ground, edict_t* skip, const CH9Dock* dock)
{
	std::vector<std::pair<CBaseEntity*, int>> gate;
	if (dock)
		for (CBaseEntity* e : dock->Gate())
		{
			gate.emplace_back(e, e->pev->solid);
			e->pev->solid = SOLID_NOT;
		}
	const float top = ground.z + s.maxs.z;
	const Vector middle(ground.x + (s.mins.x + s.maxs.x) * 0.5f, ground.y + (s.mins.y + s.maxs.y) * 0.5f, top + 1);
	TraceResult tr;
	UTIL_TraceLine(middle, middle + Vector(0, 0, FLIGHT_HEIGHT + 16), ignore_monsters, skip, &tr);
	for (auto& g : gate)
		g.first->pev->solid = g.second;
	float room = tr.vecEndPos.z - top;
	for (float px : {0.0f, 0.5f, 1.0f})
	{
		for (float py : {0.0f, 0.5f, 1.0f})
		{
			Vector at(ground.x + s.mins.x + (s.maxs.x - s.mins.x) * px, ground.y + s.mins.y + (s.maxs.y - s.mins.y) * py, 0);
			for (float up = 0; up < room; up += 4)
			{
				at.z = top + up;
				if (UTIL_PointContents(at) == CONTENTS_SKY)
					room = up;
			}
		}
	}
	if (ShipCvar("arp_h9_ships_from_sky", 0.0f) != 0.0f)
	{
		// the sky's brush right over the room found, over the middle of the ship: from its underside up to where it ends
		Vector at = middle;
		at.z = top + room;
		while (at.z < top + room + 24 && UTIL_PointContents(at) != CONTENTS_SKY)
			at.z += 4;
		const bool sky = UTIL_PointContents(at) == CONTENTS_SKY;
		while (sky && at.z < top + FLIGHT_SKY_MAX && UTIL_PointContents(at) == CONTENTS_SKY)
			at.z += 8;
		const float over = at.z - ground.z - s.mins.z + 32; // the ship's floor 32 over the sky's top
		if (sky && over > room)
			return V_min(FLIGHT_SKY_MAX, over);
	}
	return V_max(128.0f, V_min(FLIGHT_HEIGHT, room - 16));
}

void CH9SubBsp::CmdLand()
{
	const int bay = CMD_ARGC() > 1 ? atoi(CMD_ARGV(1)) : 1;
	const float seconds = CMD_ARGC() > 2 ? atof(CMD_ARGV(2)) : FLIGHT_SECONDS;
	const int number = CMD_ARGC() > 4 ? atoi(CMD_ARGV(4)) : 0;
	const bool clear = CMD_ARGC() > 5 && atoi(CMD_ARGV(5)) != 0;
	CH9Dock* dock = bay > 0 ? CH9Dock::Find(bay) : nullptr;
	if (!dock)
	{
		Answer("nobay");
		return Say("h9 ship: this map has no bay %d\n", bay);
	}
	if (CH9SubBsp* there = InBay(bay))
	{
		Answer(there->m_flight == PARKED ? "taken" : "moving");
		return Say("h9 ship: bay %d is taken\n", bay);
	}
	const SubBsp* s = CMD_ARGC() > 3 ? FindSubBsp(CMD_ARGV(3)) : g_subBsps.empty() ? nullptr : &g_subBsps.front();
	if (!s)
	{
		Answer("nokind");
		return Say("h9 ship: no such ship on this map (maps/%s_subbsp.txt lists them)\n", STRING(gpGlobals->mapname));
	}

	const Vector hull = s->maxs - s->mins;
	if (dock->HasSize() && (hull.x > dock->m_size.x || hull.y > dock->m_size.y || hull.z > dock->m_size.z))
	{
		Answer("large");
		return Say("h9 ship: %s is too large for bay %d: it is %.0f x %.0f x %.0f, the bay takes %.0f x %.0f x %.0f (h9_dock_show %d)\n", s->path.c_str(), bay,
			hull.x, hull.y, hull.z, dock->m_size.x, dock->m_size.y, dock->m_size.z, bay);
	}

	// centred over the dock, the lowest point on the pad floor
	const Vector ground = dock->pev->origin - Vector((s->mins.x + s->maxs.x) * 0.5f, (s->mins.y + s->maxs.y) * 0.5f, s->mins.z);
	int moved = 0;
	if (dock->InSpace())
	{
		if (seconds > 0)
		{
			Answer("space");
			return Say("h9 ship: a ship is put into open space at once, with seconds 0\n");
		}
		CBaseEntity* e = nullptr;
		while ((e = UTIL_FindEntityByClassname(e, "info_h9_subbsp")) != nullptr)
			if ((e->pev->flags & FL_KILLME) == 0 && static_cast<CH9SubBsp*>(e)->m_bay == 0)
				static_cast<CH9SubBsp*>(e)->RemoveAll();
	}
	else if (clear)
		MoveOff(*s, ground, dock, moved);
	if (CBaseEntity* p = dock->InSpace() ? nullptr : PlayerInside(*s, ground))
	{
		Answer("blocked %s", STRING(p->pev->netname));
		return Say("h9 ship: clear the pad: %s is in bay %d\n", STRING(p->pev->netname), bay);
	}

	edict_t* ed = CREATE_NAMED_ENTITY(MAKE_STRING("info_h9_subbsp"));
	if (FNullEnt(ed))
	{
		Answer("failed");
		return Say("h9 ship: no entity could be made\n");
	}
	static int count = 0;
	char instance[32];
	if (number > 0)
		snprintf(instance, sizeof(instance), "h9ship%d", number);
	else
		snprintf(instance, sizeof(instance), "ship_%d", ++count % 1000);
	CH9SubBsp* ship = static_cast<CH9SubBsp*>(CBaseEntity::Instance(ed));
	ship->m_bsp = s->pathString;
	ship->m_instance = ALLOC_STRING(instance);
	ship->m_bay = bay;
	ship->m_sealed = dock->InSpace();
	ship->m_ground = ground;
	ship->pev->iuser1 = number;
	ship->pev->iuser3 = bay;
	ship->pev->rendermode = kRenderTransAlpha; // its "{" windows are holes
	ship->pev->renderamt = 255;
	ship->pev->origin = ground;
	if (seconds > 0)
	{
		ship->m_height = FlightHeight(*s, ground, dock->edict(), dock);
		ship->pev->origin.z += ship->m_height;
		ship->SetFlight(LANDING);
		ship->m_waiting = !dock->Gate().empty();
	}
	DispatchSpawn(ed);
	if (ship->m_waiting)
	{
		ship->m_seconds = V_max(2.0f, seconds);
		dock->WakeGate();
	}
	else if (seconds > 0)
		ship->StartFlight(LANDING, V_max(2.0f, seconds));
	else
		ship->LiftPlayers();
	Answer("ok %d", bay);
	Say("h9 ship: %s %s bay %d\n", STRING(s->pathString), seconds > 0 ? "is coming down to" : "placed in", bay);
}

void CH9SubBsp::CmdDown()
{
	const int bay = CMD_ARGC() > 1 ? atoi(CMD_ARGV(1)) : 1;
	CH9SubBsp* ship = bay > 0 ? InBay(bay) : nullptr;
	if (!ship)
		return Answer("noship");
	if (ship->m_flight == LAUNCHING)
		return Answer("moving");
	if (ship->m_flight == LANDING)
	{
		int moved = 0;
		if (const SubBsp* s = FindSubBsp(STRING(ship->m_bsp)))
			MoveOff(*s, ship->m_ground, CH9Dock::Find(bay), moved);
		ship->m_waiting = false;
		ship->pev->velocity = g_vecZero;
		ship->pev->effects &= ~EF_NODRAW;
		ship->Touchdown();
	}
	Answer("ok %d", bay);
}

void CH9SubBsp::CmdLaunch()
{
	const int bay = CMD_ARGC() > 1 ? atoi(CMD_ARGV(1)) : 1;
	const float seconds = CMD_ARGC() > 2 ? atof(CMD_ARGV(2)) : FLIGHT_SECONDS;
	CH9SubBsp* ship = bay > 0 ? InBay(bay) : nullptr;
	if (!ship)
	{
		Answer("noship");
		return Say("h9 ship: no ship in bay %d\n", bay);
	}
	if (ship->m_sealed && seconds > 0)
	{
		Answer("space");
		return Say("h9 ship: a ship is taken out of open space at once, with seconds 0\n");
	}
	if (ship->m_flight != PARKED && !(ship->m_waiting && seconds <= 0)) // one that waits for a gate can be taken away
	{
		Answer("moving");
		return Say("h9 ship: the ship at bay %d is still moving\n", bay);
	}
	const SubBsp* s = FindSubBsp(STRING(ship->m_bsp));
	if (CBaseEntity* p = s ? PlayerInside(*s, ship->pev->origin) : nullptr)
	{
		Answer("blocked %s", STRING(p->pev->netname));
		return Say("h9 ship: not while %s is aboard or beside the ship\n", STRING(p->pev->netname));
	}
	Answer("ok %d", bay);
	if (seconds <= 0)
	{
		ship->RemoveAll();
		return Say("h9 ship: removed from bay %d\n", bay);
	}
	CH9Dock* dock = CH9Dock::Find(bay);
	if (ship->m_height <= 0)
		ship->m_height = !s ? FLIGHT_HEIGHT * 0.5f
						 : ShipCvar("arp_h9_ships_from_sky", 0.0f) != 0.0f ? FlightHeight(*s, ship->m_ground, ship->edict(), dock) // up into the sky
																		  : V_min(FLIGHT_HEIGHT * 0.5f, FlightHeight(*s, ship->m_ground, ship->edict(), dock));
	ship->RemoveChildren();
	if (dock && !dock->Gate().empty())
	{
		// its doors shut at once, so that nobody goes aboard any more
		ship->SetFlight(LAUNCHING);
		ship->m_waiting = true;
		ship->m_seconds = V_max(2.0f, seconds);
		if (s)
			ship->SpawnChildren(*s);
		dock->WakeGate();
		return Say("h9 ship: %s waits for the gate over bay %d\n", STRING(ship->m_bsp), bay);
	}
	ship->LiftOff(V_max(2.0f, seconds));
	if (s)
		ship->SpawnChildren(*s);
}

void CH9SubBsp::LiftOff(float seconds)
{
	const SubBsp* s = FindSubBsp(STRING(m_bsp));
	TraceResult tr;
	const Vector pad = s ? m_ground + Vector((s->mins.x + s->maxs.x) * 0.5f, (s->mins.y + s->maxs.y) * 0.5f, s->mins.z + 8) : m_ground;
	UTIL_TraceLine(pad, pad - Vector(0, 0, 64), ignore_monsters, edict(), &tr);
	UTIL_DecalTrace(&tr, DECAL_SCORCH1);
	Clamps();
	StartFlight(LAUNCHING, seconds);
	Say("h9 ship: %s lifts off from bay %d\n", STRING(m_bsp), m_bay);
}

// The way through the roof is free: the flight that waited for it begins.
void CH9SubBsp::GateOpened()
{
	m_waiting = false;
	const SubBsp* s = FindSubBsp(STRING(m_bsp));
	if (m_flight == LAUNCHING)
	{
		// whoever came under it or onto it while the gate opened is put beside it
		int moved = 0;
		if (s)
			MoveOff(*s, pev->origin, CH9Dock::Find(m_bay), moved);
		LiftOff(m_seconds);
		return;
	}
	pev->solid = SOLID_BSP;
	pev->effects &= ~EF_NODRAW;
	UTIL_SetOrigin(pev, pev->origin);
	if (s)
		SpawnChildren(*s);
	StartFlight(LANDING, m_seconds);
	Say("h9 ship: the gate over bay %d is open, %s comes down\n", m_bay, STRING(m_bsp));
}

// A ship flies, or waits to, through this dock's gate: at this bay or at another one under the same doors.
bool CH9Dock::GateNeeded() const
{
	CBaseEntity* e = nullptr;
	while ((e = UTIL_FindEntityByClassname(e, "info_h9_subbsp")) != nullptr)
	{
		const CH9SubBsp* ship = static_cast<CH9SubBsp*>(e);
		if (!ship->Flying() || ship->Bay() <= 0)
			continue;
		const CH9Dock* dock = ship->Bay() == m_bay ? this : Find(ship->Bay());
		if (dock && dock->m_gate && FStrEq(STRING(dock->m_gate), STRING(m_gate)))
			return true;
	}
	return false;
}

// Runs from the moment a ship needs the gate until it is shut again.
void CH9Dock::GateThink()
{
	const bool needed = GateNeeded();
	const bool arrived = MoveGate(needed);
	CBaseEntity* e = nullptr;
	while (needed && (e = UTIL_FindEntityByClassname(e, "info_h9_subbsp")) != nullptr)
	{
		CH9SubBsp* ship = static_cast<CH9SubBsp*>(e);
		if (!ship->Waiting() || ship->Bay() != m_bay)
			continue;
		if (arrived)
			ship->GateOpened();
		else if (gpGlobals->time >= m_nextGateWord)
		{
			m_nextGateWord = gpGlobals->time + 20.0f;
			Say("h9 ship: the ship at bay %d still waits for its gate (%s)\n", m_bay, STRING(m_gate));
		}
	}
	if (needed || !arrived)
		pev->nextthink = gpGlobals->time + GATE_THINK;
}

void CH9SubBsp::CmdSize()
{
	const SubBsp* s = CMD_ARGC() > 1 ? FindSubBsp(CMD_ARGV(1)) : nullptr;
	if (!s)
	{
		Answer("nokind");
		return Say("h9 ship: no such ship on this map (maps/%s_subbsp.txt lists them)\n", STRING(gpGlobals->mapname));
	}
	const Vector hull = s->maxs - s->mins;
	Answer("ok %.0f %.0f %.0f", hull.x, hull.y, hull.z);
	Say("h9 ship: %s is %.0f long, %.0f wide and %.0f high\n", s->path.c_str(), hull.x, hull.y, hull.z);
}

void CH9SubBsp::CmdClear()
{
	const int bay = CMD_ARGC() > 1 ? atoi(CMD_ARGV(1)) : 0;
	CH9SubBsp* ship = bay > 0 ? InBay(bay) : nullptr;
	const SubBsp* s = ship ? FindSubBsp(STRING(ship->m_bsp)) : nullptr;
	if (!s || ship->m_flight != PARKED)
	{
		Answer(s ? "moving" : "noship");
		return Say(s ? "h9 ship: the ship at bay %d is still moving\n" : "h9 ship: no ship in bay %d\n", bay);
	}
	if (ship->m_sealed)
	{
		Answer("space");
		return Say("h9 ship: there is only space outside the ship in bay %d\n", bay);
	}
	int moved = 0;
	const int left = MoveOff(*s, ship->pev->origin, CH9Dock::Find(bay), moved);
	Answer("ok %d %d", moved, left);
	Say("h9 ship: %d moved off the ship in bay %d, %d still aboard\n", moved, bay, left);
}

void CH9SubBsp::CmdEngines()
{
	const int bay = CMD_ARGC() > 1 ? atoi(CMD_ARGV(1)) : 0;
	const float power = CMD_ARGC() > 2 ? V_max(0.0f, V_min(1.0f, static_cast<float>(atof(CMD_ARGV(2))) / 100.0f)) : 0.0f;
	CH9SubBsp* ship = bay > 0 ? InBay(bay) : nullptr;
	const SubBsp* s = ship ? FindSubBsp(STRING(ship->m_bsp)) : nullptr;
	if (!s || ship->m_flight != PARKED)
	{
		Answer(s ? "moving" : "noship");
		return Say(s ? "h9 ship: the ship at bay %d is moving\n" : "h9 ship: no ship in bay %d\n", bay);
	}
	Answer("ok %d", bay);
	if (CMD_ARGC() > 3 && atoi(CMD_ARGV(3)) != 0)
		ship->Clamps();
	if (power <= 0)
	{
		STOP_SOUND(ENT(ship->pev), CHAN_STATIC, SND_THRUST);
		return;
	}
	const Vector at = ship->pev->origin;
	EMIT_SOUND_DYN(ENT(ship->pev), CHAN_STATIC, SND_THRUST, 0.4f + 0.6f * power, ShipAttn(0.3f), SND_CHANGE_VOL | SND_CHANGE_PITCH, static_cast<int>(80.0f + 30.0f * power));
	ShakeAround(*s, at, at + Vector((s->mins.x + s->maxs.x) * 0.5f, (s->mins.y + s->maxs.y) * 0.5f, s->mins.z), 1.0f + 7.0f * power);
}

void CH9SubBsp::CmdList()
{
	for (const SubBsp& s : g_subBsps)
		Say("h9 ship: kind %s, %.0f x %.0f x %.0f, %d exhausts\n", s.path.c_str(), s.maxs.x - s.mins.x, s.maxs.y - s.mins.y,
			s.maxs.z - s.mins.z, static_cast<int>(s.exhausts.size()));
	CBaseEntity* e = nullptr;
	while ((e = UTIL_FindEntityByClassname(e, "info_h9_dock")) != nullptr)
	{
		const int bay = static_cast<CH9Dock*>(e)->m_bay;
		const CH9SubBsp* ship = InBay(bay);
		Say("h9 ship: bay %d: %s\n", bay, !ship ? "free" : ship->m_waiting ? "waiting for its gate" : ship->m_flight == LANDING ? "landing" : ship->m_flight == LAUNCHING ? "taking off" : STRING(ship->m_bsp));
	}
	Say("h9 ship: %d entities on the server\n", NUMBER_OF_ENTITIES());
}

// ---- h9_subbsp.h

bool CH9SubBsp::Describe(H9Ship& ship)
{
	const SubBsp* s = (pev->flags & FL_KILLME) == 0 && m_bsp ? FindSubBsp(STRING(m_bsp)) : nullptr;
	if (!s)
		return false;
	ship.entity = this;
	ship.bsp = STRING(s->pathString);
	ship.mins = s->mins;
	ship.maxs = s->maxs;
	ship.bay = m_bay;
	ship.parked = m_flight == PARKED;
	return true;
}

CBaseEntity* CH9SubBsp::Part(const char* name)
{
	const std::string full = m_instance ? std::string(STRING(m_instance)) + "_" + name : name;
	for (int i = 0; i < m_numChildren; i++)
		if (CBaseEntity* e = m_children[i]; e && full == STRING(e->pev->targetname))
			return e;
	return nullptr;
}

bool H9Ship_Around(const Vector& point, H9Ship& ship)
{
	CBaseEntity* e = nullptr;
	while ((e = UTIL_FindEntityByClassname(e, "info_h9_subbsp")) != nullptr)
	{
		H9Ship s;
		if (!static_cast<CH9SubBsp*>(e)->Describe(s))
			continue;
		const Vector p = point - e->pev->origin;
		if (p.x < s.mins.x || p.y < s.mins.y || p.z < s.mins.z || p.x > s.maxs.x || p.y > s.maxs.y || p.z > s.maxs.z)
			continue;
		ship = s;
		return true;
	}
	return false;
}

bool H9Ship_Find(const char* bsp, int bay, H9Ship& ship)
{
	CBaseEntity* e = nullptr;
	while ((e = UTIL_FindEntityByClassname(e, "info_h9_subbsp")) != nullptr)
	{
		H9Ship s;
		if (!static_cast<CH9SubBsp*>(e)->Describe(s) || (bsp && stricmp(bsp, s.bsp)) || (bay >= 0 && bay != s.bay))
			continue;
		ship = s;
		return true;
	}
	return false;
}

CBaseEntity* H9Ship_Part(const H9Ship& ship, const char* name)
{
	return static_cast<CH9SubBsp*>(ship.entity)->Part(name);
}

bool H9Ship_PortTakes(const char* map, int bay, const char* bsp, std::string& why)
{
	const std::string base = std::string("maps/") + map;
	int length = 0, ofs = 0, len = 0;
	byte* data = LOAD_FILE_FOR_ME(const_cast<char*>((base + ".bsp").c_str()), &length);
	if (!data)
	{
		why = "there is no such map";
		return false;
	}
	std::string entities;
	if (ReadLump(data, length, LUMP_ENTITIES, ofs, len))
		entities.assign(reinterpret_cast<const char*>(data + ofs), strnlen(reinterpret_cast<const char*>(data + ofs), len));
	FREE_FILE(data);
	bool found = false;
	const char* text = entities.c_str();
	char token[2048];
	while (!found && (text = NextToken(text, token, sizeof(token))) != nullptr && token[0] == '{')
	{
		bool dock = false;
		int number = 0;
		while ((text = NextToken(text, token, sizeof(token))) != nullptr && token[0] != '}')
		{
			const std::string key = token;
			if (!(text = NextToken(text, token, sizeof(token))))
				break;
			if (key == "classname")
				dock = !strcmp(token, "info_h9_dock");
			else if (key == "bay")
				number = atoi(token);
		}
		found = dock && number == bay;
	}
	if (!found)
	{
		why = "it has no bay of that number";
		return false;
	}
	for (const std::string& list : {std::string("subbsp.txt"), base + "_subbsp.txt"})
		for (const std::string& path : ReadList(list.c_str()))
			if (!stricmp(path.c_str(), bsp))
				return true;
	why = "it does not take this kind of ship";
	return false;
}

void H9Ship_Thrust(const H9Ship& ship, bool on)
{
	if (on)
		EMIT_SOUND_DYN(ship.entity->edict(), CHAN_STATIC, SND_THRUST, VOL_NORM, ShipAttn(0.3f), 0, PITCH_NORM);
	else
		STOP_SOUND(ship.entity->edict(), CHAN_STATIC, SND_THRUST);
}

void H9Ship_Clamps(const H9Ship& ship)
{
	EMIT_SOUND_DYN(ship.entity->edict(), CHAN_BODY, SND_CLAMP, VOL_NORM, ShipAttn(0.4f), 0, PITCH_NORM);
}

// Called from GameDLLInit.
void H9SubBsp_Init()
{
	g_engfuncs.pfnAddServerCommand("h9_ship_land", CH9SubBsp::CmdLand);
	g_engfuncs.pfnAddServerCommand("h9_ship_launch", CH9SubBsp::CmdLaunch);
	g_engfuncs.pfnAddServerCommand("h9_ship_down", CH9SubBsp::CmdDown);
	g_engfuncs.pfnAddServerCommand("h9_ship_list", CH9SubBsp::CmdList);
	g_engfuncs.pfnAddServerCommand("h9_ship_size", CH9SubBsp::CmdSize);
	g_engfuncs.pfnAddServerCommand("h9_ship_clear", CH9SubBsp::CmdClear);
	g_engfuncs.pfnAddServerCommand("h9_ship_engines", CH9SubBsp::CmdEngines);
	CVAR_REGISTER(&h9_ship_answer);
	g_engfuncs.pfnAddServerCommand("h9_dock_show", CH9Dock::CmdShow);
}
