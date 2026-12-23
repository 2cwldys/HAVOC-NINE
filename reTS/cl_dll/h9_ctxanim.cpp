/*
h9_ctxanim.cpp -- H9: contextual animations: a hand that does something because of what the player is doing

  wrist: while a window or menu of Apollo RP is open the left forearm comes up as if to look at a watch, the fist closed, a
  purple light on the wrist and a faint beam of it to the window; it goes down when the last one closes. The player sees it
  on his view model, everyone else on his model, and both hear it.

  shove: someone shoves with h9_shovemod: he puts his body into it (a short wind-up, then the hips, the back and the shoulders
  drive forward) and both his hands go out at the chest, the palms forward, and come back, about 0.6 seconds; one that holds
  something pushes it forward instead, keeping its aim (akimbo: both guns). The plugin's event (events/h9_shove.sc) tells
  every game that sees him; it is no state, so one who comes round the corner later sees nothing. On every map, with no sound
  of its own.
  press: the same event, lighter, when he uses a lift button or a door, or knocks: one hand out a little and back, about 0.35
  seconds, no body.
  Both are a pulse over the hand (h9_shovepose_calc.h): what the hand does goes on under it (the wrist stays up while a menu
  is open), and the pulse starts from the arm as it is and ends on it as it is by then, with no jump.

cl_h9_wrist (1; 0 = my own view model stays as it is, and I do not hear my own)
cl_h9_shovepose (1; 0 = no one's shove or press moves any arm, mine in my own view neither)
cl_h9_gestures (1; 0 = the models of all players keep their own pose, and I do not hear theirs; h9_gestures.cpp)

THE TABLE (h9_ctxanim_table.h) holds one row an animation; h9_ctxanim_pose.h does it to the bones. Nothing here knows more of
the wrist than when it is wanted.

MY OWN. Nothing moves without the server's physinfo key h9an (common/h9_ctxanim_kinds.h). The wrist is wanted while
H9ArpWindow_IsUp() or while a menu is on the screen that the server says is Apollo RP's. Closed windows are given a moment
(AFTER_MENU, AFTER_WINDOW) before the hand goes down, so one menu that opens the next leaves it up. My game sends "h9anim <kind>" when that
changes. The window itself never waits for the hand. One number runs the hand up and down, so closing half way up turns it
back from where it is. Firing, reloading, a block by the server (dead, held, a hit) and watching someone take it down.
The view model keeps its own arms, so it keeps the hands the player has (h9_hands.cpp), whatever they are.

THE OTHERS. Their animation is a number in their state (playerclass). One who comes into view with his hand up is drawn with
it up and makes no sound; a change seen while he is in view moves the hand and makes one, at most every QUIET seconds.

A Mech has none of this: no hand, no light, no sound, on no animation. The server never starts one for the match mode's Mech;
here a player with a Mech's model (EV_ShooterIsMech, the test his gun's sounds use) or with any player model that has no hand
to raise (a gun or a claw for a forearm, h9_ctxanim_pose.h) is left alone too, and his own game does not ask for one.
*/

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "com_model.h"
#include "triangleapi.h"
#include "event_api.h"
#include "r_efx.h"
#include "dlight.h"
#include "in_defs.h"
#include "r_studioint.h"
#include "h9_arpinv.h"
#include "h9_arpshop.h"
#include "h9_faction.h"
#include "h9_arpctx.h"
#include "h9_sttab.h" // the Strategy menu raises the wrist as Apollo RP's windows do
#include "h9_vgui.h"
#include "h9_windows.h" // H9Win_Lit: what the light goes to
#include "h9_theme.h"
#include "h9_gestures.h"
#include "h9_ctxanim.h"
#include "h9_ctxanim_table.h"
#include "h9_quickthrow.h" // H9QuickThrow_ArmUp: the key J's grenade in my own view
#include "h9_implantpose.h" // H9ImplantPose_Want: the left hand's gesture when an implant is used
#include "h9_implantpose_table.h" // its rows, above the network's kinds
#include "h9_shovepose_calc.h" // the shove's two arms and the press's one (H9CA_SHOVE, H9CA_PRESS)
#include "../dlls/ts_weapon_info.h" // which weapons are akimbo: a gun in each hand

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern engine_studio_api_t IEngineStudio;
extern bool g_iVisibleMouse;
extern bool EV_ShooterIsMech(int idx); // ev_ts.cpp
int CL_ButtonBits(bool);
extern "C" int CL_IsThirdPerson();

using namespace h9ca;

namespace
{
const int kSlots = 129;
const float AFTER_MENU = 0.35f;  // a menu gone for this long was the last one
const float AFTER_WINDOW = 0.25f; // the inventory closed by the player himself, or by an item whose menu is on its way
const float AFTER_SHOT = 1.2f;   // as the game library's (dlls/h9_ctxanim.cpp)
const float SEND_GAP = 0.25f;
const float QUIET = 1.5f;
const int kLights = 8;           // players whose glow lights their model, and how near they are
const float LIGHT_NEAR = 700.0f;
const char* const kGlowSprite = "sprites/h9_ctxglow.spr";
const float SHOVE_LATE = 0.3f;   // a shove's or a press's event older than this when the frame comes is let go

// a row of the table, or an implant gesture's (h9_implantpose_table.h, kinds above the network's 15)
const Kind& KindOf(int kind)
{
	return h9ip::IsKind(kind) ? h9ip::kRows[h9ip::GestureOf(kind)].kind : kKinds[kind];
}

struct Hand
{
	int kind;    // the animation shown or going down
	bool up;     // it is wanted
	float p;     // 0 down, 1 up
	bool seen;   // in view the last frame (the others)
	float sound; // when it last made one
};

struct Glow
{
	int frame;
	float at[3];
	float size, strength;
};

cvar_t* s_cvWrist;
cvar_t* s_cvGestures;
cvar_t* s_cvShove;
float s_shoveAt[kSlots]; // when the plugin's event said he shoved or pressed, -1 for none waiting
int s_shoveKind[kSlots]; // which: H9CA_SHOVE or H9CA_PRESS
Hand s_hand[kSlots]; // by player; mine is my own slot's
h9sh::Pulse s_pulse[kSlots]; // a shove or a press over the hand, by player
Glow s_glow[kSlots];
int s_frame;
float s_last;

bool s_wanted;         // a window or menu is open, with its moment after
float s_openAt, s_after;
float s_shotUntil;
int s_key;
bool s_sounded;        // the hand has come up with its sound since it was last wanted
int s_sent = -1;       // the kind my game last told the server, -1 for nothing yet on this map
float s_nextSend;

bool s_viewUp;         // the view model's glow of this frame
float s_viewAt[3];
float s_viewStrength;

const PlayerArm* s_fistArm; // the model just posed, until it is drawn
float s_fistQ;
int s_fistKind;

int Local()
{
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	return me != nullptr && me->index > 0 && me->index < kSlots ? me->index : 0;
}

// What was read of a model's file, kept by its header. The name is compared too: another map's model may lie at the same place.
template <class Arm, int N>
struct Cache
{
	struct Entry
	{
		const void* hdr;
		int length, bones;
		char name[64];
		Arm arm;
	};
	Entry e[N];
	int next;

	const Arm& Get(const void* studiohdr)
	{
		const unsigned char* p = (const unsigned char*)studiohdr;
		int length, bones;
		memcpy(&length, p + 72, 4);
		memcpy(&bones, p + 140, 4);
		for (int i = 0; i < N; i++)
			if (e[i].hdr == studiohdr && e[i].length == length && e[i].bones == bones && 0 == memcmp(e[i].name, p + 8, 64))
				return e[i].arm;
		Entry& n = e[next];
		next = (next + 1) % N;
		n.hdr = studiohdr;
		n.length = length;
		n.bones = bones;
		memcpy(n.name, p + 8, 64);
		const File f = {p, length};
		n.arm.Read(f);
		return n.arm;
	}
	void Forget()
	{
		for (int i = 0; i < N; i++)
			e[i].hdr = nullptr;
		next = 0;
	}
};
Cache<ViewArm, 8> s_viewArms;
Cache<PlayerArm, 64> s_playerArms;
Cache<h9sh::Rig, 64> s_rigs; // both arms, for the shove

// Whether a player has a hand for these: he is no Mech, and the player model he wears has one. Each model's file is read once.
bool HasHand(int player)
{
	if (EV_ShooterIsMech(player))
		return false;
	hud_player_info_t info;
	memset(&info, 0, sizeof(info));
	gEngfuncs.pfnGetPlayerInfo(player, &info);
	if (info.model == nullptr || info.model[0] == '\0')
		return true;
	struct Known
	{
		char name[64];
		bool hand;
	};
	static Known s_known[64];
	static int s_next;
	for (const Known& k : s_known)
		if (0 == strncmp(k.name, info.model, sizeof(k.name) - 1))
			return k.hand;
	Known& k = s_known[s_next];
	s_next = (s_next + 1) % 64;
	snprintf(k.name, sizeof(k.name), "%s", info.model);
	k.hand = true; // a model this game does not have is drawn as another one
	char path[160];
	snprintf(path, sizeof(path), "models/player/%s/%s.mdl", k.name, k.name);
	int len = 0;
	byte* data = gEngfuncs.COM_LoadFile(path, 5, &len);
	if (data != nullptr)
	{
		static PlayerArm s_arm;
		const File f = {data, len};
		s_arm.Read(f);
		k.hand = s_arm.ok;
		gEngfuncs.COM_FreeFile(data);
	}
	return k.hand;
}

bool On(const cvar_t* c) { return c == nullptr || c->value != 0.0f; }

void Play(int player, const Kind& k, bool up, bool own)
{
	const char* sample = up ? k.soundUp : k.soundDown;
	cl_entity_t* ent = gEngfuncs.GetEntityByIndex(player);
	if (sample == nullptr || ent == nullptr)
		return;
	float at[3];
	VectorCopy(ent->origin, at);
	gEngfuncs.pEventAPI->EV_PlaySound(player, at, CHAN_AUTO, sample, own ? k.ownVolume : k.volume, own ? 0.0f : k.attenuation, 0, PITCH_NORM);
}

// One hand a frame on. True when it begins to come up or to go down.
bool Step(Hand& h, int want, float dt)
{
	bool turned = false;
	if (want != H9CA_NONE)
	{
		// another animation takes the place of one that is up without going through the side
		turned = !h.up;
		h.kind = want;
		h.up = true;
	}
	else if (h.up)
	{
		turned = true;
		h.up = false;
	}
	if (h.kind == H9CA_NONE)
		return false;
	const Kind& k = KindOf(h.kind);
	h.p += h.up ? dt / k.up : -dt / k.down;
	if (h.p >= 1.0f)
		h.p = 1.0f;
	if (h.p <= 0.0f)
	{
		h.p = 0.0f;
		if (!h.up)
			h.kind = H9CA_NONE;
	}
	return turned;
}

// A shove or a press the plugin's event told of for this player, taken once: its kind, H9CA_NONE for none (and for a Mech).
int ShoveNow(int player, float now)
{
	const float at = s_shoveAt[player];
	s_shoveAt[player] = -1.0f;
	return at >= 0.0f && now >= at && now - at <= SHOVE_LATE && !EV_ShooterIsMech(player) ? s_shoveKind[player] : (int)H9CA_NONE;
}

// The shove or the press goes out and back once over whatever the hand does (h9sh::Step). True while it runs.
bool PulseStep(h9sh::Pulse& s, int start, float dt)
{
	return h9sh::Step(s, start, dt, [](int kind) -> const Kind& { return KindOf(kind); });
}

// Whether a weapon's model (its p_ or v_ file) is one of the akimbo weapons, a gun in each hand: its grip "akimbo" in the shared
// table (ts_weapon_info.h), H9's own weapons there too. Each model is looked up once.
bool Akimbo(const model_t* m)
{
	struct Known
	{
		const model_t* model;
		char name[64];
		bool akimbo;
	};
	static Known s_known[32];
	static int s_next;
	if (m == nullptr)
		return false;
	for (const Known& k : s_known)
		if (k.model == m && 0 == strncmp(k.name, m->name, sizeof(k.name) - 1))
			return k.akimbo;
	Known& k = s_known[s_next];
	s_next = (s_next + 1) % 32;
	k.model = m;
	snprintf(k.name, sizeof(k.name), "%s", m->name);
	k.akimbo = false;
	for (int w = 1; w < TSW_COUNT && !k.akimbo; w++)
	{
		const s_weapon_info* wi = get_weapon_info((tsweapon_t)w);
		if (wi == nullptr || wi->pszAnimExt == nullptr || 0 != strcmp(wi->pszAnimExt, "akimbo"))
			continue;
		for (const char* f : {wi->pszViewModel, wi->pszPlayerModel, wi->pszPlayerModelSil})
			if (f != nullptr && 0 == stricmp(f, m->name))
				k.akimbo = true;
	}
	return k.akimbo;
}

void Mine(int me, float now, float dt)
{
	const char* key = gEngfuncs.PhysInfo_ValueForKey(H9CA_KEY);
	s_key = key != nullptr ? atoi(key) : 0;
	Hand& h = s_hand[me];
	// my shove or press (h9_shovemod's event): out and back over whatever my hand does, on every map, nothing told to the server
	PulseStep(s_pulse[me], ShoveNow(me, now), dt);
	// the key J's grenade: my left hand comes up with it and tosses it, on every map and whatever the server shows; my own view only,
	// nothing told to the server (the others see my model's throw)
	if (H9QuickThrow_ArmUp() && HasHand(me))
	{
		Step(h, H9CA_THROW, dt);
		return;
	}
	if (h.kind == H9CA_THROW)
	{
		Step(h, H9CA_NONE, dt);
		return;
	}
	// an implant used: my left hand makes its gesture (h9_implantpose.cpp), on every map, nothing told to the server
	const int gesture = H9ImplantPose_Want(me);
	if (gesture != H9CA_NONE && HasHand(me))
	{
		Step(h, gesture, dt);
		return;
	}
	if (h9ip::IsKind(h.kind))
	{
		Step(h, H9CA_NONE, dt);
		return;
	}
	if ((s_key & H9CA_ON) == 0)
	{
		s_wanted = false;
		s_sent = -1;
		Step(h, H9CA_NONE, dt);
		return;
	}

	if (H9ArpWindow_IsUp())
	{
		s_openAt = now;
		s_after = H9ArpInv_IsUp() || H9ArpShop_IsUp() || H9Faction_IsUp() ? AFTER_WINDOW : AFTER_MENU;
		s_wanted = true;
	}
	else if ((s_key & H9CA_MENU) != 0 && gHUD.m_Menu.m_fMenuDisplayed)
	{
		s_openAt = now;
		s_after = AFTER_MENU;
		s_wanted = true;
	}
	else if (now - s_openAt > s_after || now < s_openAt)
		s_wanted = false;

	const int asks = s_wanted && HasHand(me) ? (int)H9CA_WRIST : (int)H9CA_NONE;
	if (asks != s_sent && (now >= s_nextSend || s_nextSend > now + SEND_GAP))
	{
		char cmd[24];
		snprintf(cmd, sizeof(cmd), "h9anim %d", asks);
		gEngfuncs.pfnServerCmd(cmd);
		s_sent = asks;
		s_nextSend = now + SEND_GAP;
	}

	// with the cursor up the buttons are the window's
	if (!g_iVisibleMouse && (CL_ButtonBits(false) & (IN_ATTACK | IN_ATTACK2 | IN_RELOAD)) != 0)
		s_shotUntil = now + AFTER_SHOT;
	else if (s_shotUntil > now + AFTER_SHOT)
		s_shotUntil = 0.0f;

	const int started = s_key >> H9CA_SHIFT;
	int want = started > H9CA_NONE && started < H9CA_COUNT && !h9sh::IsPulse(started) ? started : asks;
	if ((s_key & H9CA_BLOCKED) != 0 || now < s_shotUntil || g_iUser1 != 0 || gHUD.m_iIntermission || (want != H9CA_NONE && !HasHand(me)))
		want = H9CA_NONE;
	const int kind = want != H9CA_NONE ? want : h.kind;
	const bool turned = Step(h, want, dt);
	// a hand that a shot or a hit takes down and lets up again is silent: the sounds are the window's
	const bool wanted = s_wanted || started != H9CA_NONE;
	if (turned && On(s_cvWrist) && (h.up ? !s_sounded : !wanted))
		Play(me, KindOf(kind), h.up, true);
	s_sounded = wanted && (s_sounded || h.up);
}

void Others(int me, float now, float dt)
{
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	const int count = gEngfuncs.GetMaxClients();
	const bool on = (s_key & H9CA_ON) != 0;
	for (int i = 1; i <= count && i < kSlots; i++)
	{
		if (i == me)
			continue;
		Hand& h = s_hand[i];
		cl_entity_t* ent = gEngfuncs.GetEntityByIndex(i);
		const int gesture = H9ImplantPose_Want(i); // an implant's gesture (his Sandevistan): on any map, whatever h9_anim says
		const int shove = ShoveNow(i, now); // his shove or press (h9_shovemod's event): on any map, whatever h9_anim says
		h9sh::Pulse& s = s_pulse[i];
		const bool seen = (on || gesture != H9CA_NONE || h9ip::IsKind(h.kind) || shove != H9CA_NONE || s.kind != H9CA_NONE) && ent != nullptr && local != nullptr &&
			ent->player && ent->curstate.messagenum >= local->curstate.messagenum;
		if (!seen)
		{
			h.seen = false;
			h.kind = H9CA_NONE;
			h.up = false;
			h.p = 0.0f;
			s.kind = H9CA_NONE;
			s.p = 0.0f;
			continue;
		}
		PulseStep(s, shove, dt); // over whatever his hand does
		if (gesture != H9CA_NONE || h9ip::IsKind(h.kind))
		{
			h.seen = true;
			Step(h, gesture != H9CA_NONE && HasHand(i) ? gesture : (int)H9CA_NONE, dt);
			continue;
		}
		const entity_state_t* st = IEngineStudio.GetPlayerState(i - 1);
		int want = !on ? (int)H9CA_NONE : st != nullptr ? st->playerclass : ent->curstate.playerclass;
		if (want <= H9CA_NONE || want >= H9CA_COUNT || h9sh::IsPulse(want) || !HasHand(i))
			want = H9CA_NONE;
		if (!h.seen)
		{
			h.seen = true;
			h.kind = want;
			h.up = want != H9CA_NONE;
			h.p = h.up ? 1.0f : 0.0f;
			continue;
		}
		const int kind = want != H9CA_NONE ? want : h.kind;
		if (Step(h, want, dt) && On(s_cvGestures) && (now - h.sound >= QUIET || now < h.sound))
		{
			h.sound = now;
			Play(i, KindOf(kind), h.up, false);
		}
	}
}

model_t* GlowSprite()
{
	static int s_handle;
	static float s_try;
	const float now = gEngfuncs.GetAbsoluteTime();
	if (s_handle == 0 && (now >= s_try || s_try > now + 10.0f))
	{
		s_try = now + 10.0f; // one that is missing is not asked for every frame
		int len = 0;
		byte* data = gEngfuncs.COM_LoadFile(const_cast<char*>(kGlowSprite), 5, &len);
		if (data != nullptr)
		{
			gEngfuncs.COM_FreeFile(data);
			s_handle = SPR_Load(kGlowSprite);
		}
	}
	return s_handle != 0 ? (model_t*)gEngfuncs.GetSpritePointer(s_handle) : nullptr;
}

void Colour(const Kind& k, int& r, int& g, int& b)
{
	r = k.glow[0];
	g = k.glow[1];
	b = k.glow[2];
	h9theme::Tint(r, g, b);
}

void Quad(const float* at, const float* right, const float* up, float half, float r, float g, float b)
{
	static const float uv[4][2] = {{0, 1}, {0, 0}, {1, 0}, {1, 1}};
	static const float side[4][2] = {{-1, -1}, {-1, 1}, {1, 1}, {1, -1}};
	for (int i = 0; i < 4; i++)
	{
		float v[3];
		for (int a = 0; a < 3; a++)
			v[a] = at[a] + (right[a] * side[i][0] + up[a] * side[i][1]) * half;
		gEngfuncs.pTriAPI->Color4f(r, g, b, 1.0f);
		gEngfuncs.pTriAPI->TexCoord2f(uv[i][0], uv[i][1]);
		gEngfuncs.pTriAPI->Vertex3fv(v);
	}
}

// the light and its bright middle, facing the eye, added to the picture and hidden by what stands before it
void Sprite(const Kind& k, const float* at, float size, float strength)
{
	model_t* spr = GlowSprite();
	if (spr == nullptr || strength <= 0.0f || 0 == gEngfuncs.pTriAPI->SpriteTexture(spr, 0))
		return;
	Vector angles, forward, right, up;
	gEngfuncs.GetViewAngles((float*)angles);
	AngleVectors(angles, forward, right, up);
	int r, g, b;
	Colour(k, r, g, b);
	gEngfuncs.pTriAPI->RenderMode(kRenderTransAdd);
	gEngfuncs.pTriAPI->CullFace(TRI_NONE);
	gEngfuncs.pTriAPI->Brightness(1);
	gEngfuncs.pTriAPI->Begin(TRI_QUADS);
	Quad(at, right, up, size, r / 255.0f * strength, g / 255.0f * strength, b / 255.0f * strength);
	Quad(at, right, up, size * 0.25f, 0.7f * strength, 0.6f * strength, 0.8f * strength);
	gEngfuncs.pTriAPI->End();
	gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
	gEngfuncs.pTriAPI->CullFace(TRI_FRONT);
}

// A light for studio models alone, so the arm takes the colour; it costs the world nothing. The engine moves an entity light
// to the entity whose number is in the key's low 12 bits: 0xFFF is nobody's, so it stays where it is put.
void Light(const Kind& k, int player, const float* at, float radius, float strength)
{
	dlight_t* dl = gEngfuncs.pEfxAPI->CL_AllocElight((player << 16) | 0xFFF);
	if (dl == nullptr)
		return;
	int r, g, b;
	Colour(k, r, g, b);
	VectorCopy(at, dl->origin);
	dl->radius = radius;
	dl->color.r = (byte)(r * strength);
	dl->color.g = (byte)(g * strength);
	dl->color.b = (byte)(b * strength);
	dl->die = gEngfuncs.GetClientTime() + 0.05f;
}
} // namespace

bool H9ArpWindow_IsUp()
{
	return H9ArpInv_IsUp() || H9ArpShop_IsUp() || H9Faction_IsUp() || H9ArpCtx_IsUp() || H9StTab_IsUp();
}

void H9CtxAnim_Init()
{
	s_cvWrist = CVAR_CREATE("cl_h9_wrist", "1", FCVAR_ARCHIVE); // H9: my left wrist comes up with its light while an Apollo RP window or menu is open (0: only the others see it)
	s_cvGestures = gEngfuncs.pfnGetCvarPointer("cl_h9_gestures");
	s_cvShove = CVAR_CREATE("cl_h9_shovepose", "1", FCVAR_ARCHIVE); // H9: a shove (h9_shovemod) drives the shover's body and hands forward and back, and a button or a door used (or a knock) pushes one hand, in his own view and on his model (0: no arm moves for either)
	H9ImplantPose_Init(); // cl_h9_implantpose, its test command and MSImp's listeners (h9_implantpose.cpp)
}

void H9CtxAnim_VidInit()
{
	memset(s_hand, 0, sizeof(s_hand));
	memset(s_pulse, 0, sizeof(s_pulse));
	memset(s_glow, 0, sizeof(s_glow));
	s_viewArms.Forget();
	s_playerArms.Forget();
	s_rigs.Forget();
	for (float& at : s_shoveAt)
		at = -1.0f;
	s_fistArm = nullptr;
	s_wanted = false;
	s_viewUp = false;
	s_openAt = -1000.0f;
	s_shotUntil = s_nextSend = 0.0f;
	s_sent = -1;
	s_key = 0;
	s_sounded = false;
	H9ImplantPose_VidInit();
}

void H9CtxAnim_Frame()
{
	const float now = gEngfuncs.GetAbsoluteTime();
	float dt = now - s_last;
	s_last = now;
	s_frame++;
	s_viewUp = false;
	if (dt < 0.0f || dt > 0.1f)
		dt = dt < 0.0f ? 0.0f : 0.1f;
	const int me = Local();
	if (me == 0)
		return;
	Mine(me, now, dt);
	Others(me, now, dt);
}

void H9CtxAnim_View(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], const float (*model)[4])
{
	const int me = Local();
	if (me == 0 || studiohdr == nullptr || g_iUser1 != 0)
		return;
	const Hand& h = s_hand[me];
	const h9sh::Pulse& s = s_pulse[me];
	// what the hand does, and a shove or a press over it. The throw's own switch is cl_h9_quickthrow_view (h9_quickthrow.cpp), a
	// gesture's cl_h9_implantpose, the shove's and the press's cl_h9_shovepose
	const bool shove = s.kind != H9CA_NONE && s.p > 0.0f && On(s_cvShove);
	const bool baseOn = h.kind != H9CA_NONE && h.p > 0.0f && (h.kind == H9CA_THROW || h9ip::IsKind(h.kind) || On(s_cvWrist));
	if (!shove && !baseOn)
		return;
	const ViewArm& arm = s_viewArms.Get(studiohdr);
	int count;
	memcpy(&count, (const unsigned char*)studiohdr + 140, 4);
	const cl_entity_t* vm = shove ? gEngfuncs.GetViewModel() : nullptr;
	const bool akimbo = vm != nullptr && Akimbo(vm->model);
	// a shove with no left arm, or akimbo: the weapons pushed alone
	const bool jab = shove && (!arm.ok || (akimbo && s.kind == H9CA_SHOVE)) && count > 0 && count <= kMaxBones;
	if (!arm.ok && !jab)
		return;

	// into the view model's own space, posed, and back
	Mat m;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			m.m[i][j] = model[i][j];
	const Mat inv = T(m);
	const Vec o = V(model[0][3], model[1][3], model[2][3]);
	const int n = jab ? count : arm.n;
	for (int i = 0; i < n; i++)
		Set(bones[i], inv * Rot(bones[i]), inv * (Org(bones[i]) - o));
	const Kind& k = KindOf(h.kind != H9CA_NONE ? h.kind : s.kind);
	Vec glow;
	bool shows = false;
	if (baseOn && arm.ok)
	{
		shows = arm.Apply(k.view, h.p, bones, glow);
		if (shows && h9ip::IsKind(h.kind))
			h9ip::View(arm, h9ip::GestureOf(h.kind), bones); // each finger its own
	}
	if (shove)
	{
		// over it, from where the arm is (its light goes out). Akimbo no palm opens: the shove punches both guns, the press pokes the
		// left one; a model with no left arm has its weapon punched alone
		static const ViewArm s_none = {};
		h9sh::PoseView(s.kind, jab && !arm.ok ? s_none : arm, KindOf(s.kind).view, s.p, s.up, akimbo, n, bones);
	}
	for (int i = 0; i < n; i++)
	{
		Set(bones[i], m * Rot(bones[i]), m * Org(bones[i]) + o);
		if (light != bones)
			memcpy(light[i], bones[i], sizeof(light[i]));
	}
	if (!shows || (k.glow[0] | k.glow[1] | k.glow[2]) == 0)
		return;
	const Vec at = m * glow + o;
	s_viewAt[0] = at.x;
	s_viewAt[1] = at.y;
	s_viewAt[2] = at.z;
	s_viewStrength = Ease((h.p - kAside) / (1.0f - kAside)) * (1.0f - h9sh::Hides(s));
	s_viewUp = s_viewStrength > 0.0f;
	if (s_viewUp)
		Light(k, me, s_viewAt, 14.0f * k.viewGlow, s_viewStrength);
}

void H9CtxAnim_ViewGlow()
{
	const int me = Local();
	if (me != 0 && s_viewUp && s_hand[me].kind != H9CA_NONE)
		Sprite(KindOf(s_hand[me].kind), s_viewAt, KindOf(s_hand[me].kind).viewGlow, 0.7f * s_viewStrength);
}

void H9CtxAnim_Player(int entindex, const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], float yaw)
{
	s_fistArm = nullptr;
	if (entindex <= 0 || entindex >= kSlots || studiohdr == nullptr || !On(s_cvGestures))
		return;
	const Hand& h = s_hand[entindex];
	const h9sh::Pulse& s = s_pulse[entindex];
	if (H9Gestures_On(entindex))
		return;
	const float hide = h9sh::Hides(s); // a shove or a press over the hand opens it and puts its light out
	// what the hand does (not the throw: that is my view's alone, my model throws as TS throws, the server's TSA_GRENADE)
	if (h.kind != H9CA_NONE && h.kind != H9CA_THROW && h.p > 0.0f)
	{
		const PlayerArm& arm = s_playerArms.Get(studiohdr);
		const Kind& k = KindOf(h.kind);
		const float q = Ease(h.p);
		Vec glow;
		if (arm.Apply(k.player, q, yaw, bones, glow))
		{
			if (h9ip::IsKind(h.kind))
				h9ip::Player(arm, h9ip::GestureOf(h.kind), q * (1.0f - hide), bones); // the forearm turned, each finger its own (opened by a pulse)
			if (light != nullptr && light != bones)
				for (int i = 0; i < arm.n; i++)
					if (arm.subUpper[i] != 0 || arm.subHead[i] != 0)
						memcpy(light[i], bones[i], sizeof(light[i]));
			s_fistArm = &arm;
			s_fistQ = q * (1.0f - hide);
			s_fistKind = h.kind;

			const cl_entity_t* ent = gEngfuncs.GetEntityByIndex(entindex);
			const bool faint = ent != nullptr && ent->curstate.rendermode != kRenderNormal && ent->curstate.renderamt < 128; // hidden by a powerup
			if ((k.glow[0] | k.glow[1] | k.glow[2]) != 0 && !faint && hide < 1.0f)
			{
				Glow& g = s_glow[entindex];
				g.frame = s_frame;
				g.at[0] = glow.x;
				g.at[1] = glow.y;
				g.at[2] = glow.z;
				g.size = k.playerGlow;
				g.strength = q * (1.0f - hide);
			}
		}
	}
	// the shove or the press over it, from where the arms are; a hand that holds something (his p_ model) pushes it forward
	// instead, akimbo both
	if (s.kind == H9CA_NONE || s.p <= 0.0f || !On(s_cvShove))
		return;
	const h9sh::Rig& rig = s_rigs.Get(studiohdr);
	if (!rig.ok)
		return;
	const entity_state_t* st = IEngineStudio.GetPlayerState(entindex - 1);
	const model_t* held = st != nullptr && st->weaponmodel != 0 ? IEngineStudio.GetModelByIndex(st->weaponmodel) : nullptr;
	const int hold = held == nullptr ? h9sh::HOLD_NONE : (Akimbo(held) ? h9sh::HOLD_BOTH : h9sh::HOLD_RIGHT);
	const int done = h9sh::Pose(s.kind, rig, KindOf(s.kind).player, s.p, s.up, yaw, hold, bones);
	const int n = rig.left.ok ? rig.left.n : rig.right.n;
	if (light != nullptr && light != bones && done != 0)
		for (int i = 0; i < n; i++)
			if ((done & 4) != 0 || ((done & 1) != 0 && rig.left.subUpper[i] != 0) || ((done & 2) != 0 && rig.right.subUpper[i] != 0) ||
				(rig.clavicle[0] >= 0 && rig.subClavicle[0][i] != 0) || (rig.clavicle[1] >= 0 && rig.subClavicle[1][i] != 0))
				memcpy(light[i], bones[i], sizeof(light[i]));
}

void H9CtxAnim_Shove(int player, bool press)
{
	if (player > 0 && player < kSlots)
	{
		s_shoveAt[player] = gEngfuncs.GetAbsoluteTime();
		s_shoveKind[player] = press ? H9CA_PRESS : H9CA_SHOVE;
	}
}

void EV_H9Shove(struct event_args_s* args)
{
	if (args != nullptr)
		H9CtxAnim_Shove(args->entindex, args->iparam1 == 1); // iparam1: 0 a shove, 1 a press
}

void H9CtxAnim_FistBegin(void* studiohdr)
{
	if (s_fistArm != nullptr && !s_fistArm->FistBegin((unsigned char*)studiohdr, KindOf(s_fistKind).player, s_fistQ))
		s_fistArm = nullptr;
}

void H9CtxAnim_FistEnd(void* studiohdr)
{
	if (s_fistArm != nullptr)
		s_fistArm->FistEnd((unsigned char*)studiohdr);
	s_fistArm = nullptr;
}

void H9CtxAnim_DrawGlows()
{
	int lights = 0;
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	for (int i = 1; i < kSlots; i++)
	{
		const Glow& g = s_glow[i];
		if (g.frame != s_frame || g.strength <= 0.0f || s_hand[i].kind == H9CA_NONE)
			continue;
		const Kind& k = KindOf(s_hand[i].kind);
		Sprite(k, g.at, g.size, g.strength);
		if (lights < kLights && local != nullptr && Len(V(g.at) - V((float*)local->origin)) < LIGHT_NEAR)
		{
			Light(k, i, g.at, 8.0f * g.size, g.strength);
			lights++;
		}
	}
}

void H9CtxAnim_DrawBeam()
{
	// the window that is moved, or the one in focus; from one to the next the light goes in a moment (h9_windows.h)
	static h9win::Follow follow = {-1, {0.0f, 0.0f, 0.0f, 0.0f}, {0, 0, 0, 0}};
	static float last = 0.0f;
	const float now = gHUD.m_flTime, dt = now - last;
	last = now;
	const int me = Local();
	int id;
	h9win::Box win;
	if (me == 0 || !s_viewUp || 0 != CL_IsThirdPerson() || !KindOf(s_hand[me].kind).beam || !H9Win_Lit(id, win))
	{
		follow.Out();
		return;
	}
	win = follow.Step(id, win, dt);
	float scr[3];
	if (0 != gEngfuncs.pTriAPI->WorldToScreen(s_viewAt, scr))
		return;
	const int sx = (int)XPROJECT(scr[0]), sy = (int)YPROJECT(scr[1]);
	if (sy > ScreenHeight + 200)
		return;
	int r, g, b;
	Colour(KindOf(s_hand[me].kind), r, g, b);
	h9win::Beam(sx, sy, win, ScreenWidth / 9, s_viewStrength, [&](int x, int y, int w, int h, int a) { FillRGBA(x, y, w, h, r, g, b, a); });
}
