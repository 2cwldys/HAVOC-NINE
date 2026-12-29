/*
h9_hands.cpp -- H9: the generated first-person hands, sleeves and kick legs, baked from each player model's own texture

h9_customhands 1 (ts_matchmode, the server's): every player but a Mech and a droid is sent the default set's view models
(models/matchmode/default/), and the physics key h9hg is 1 on him; the adventure's own blades (msscript: the baton, the combat
knife, the machete) come from models/msscript/. While the key is 1 and the view model lies in one of the two folders, the
client draws the view model with its arms picture filled with the texels of the local player's own player model: its skin, gloves, sleeve fabric and cuffs on the
hands and forearms, and on v_melee's kicking legs the texels of its legs and feet. No list of weapons: every view model's arms
picture, and the body picture of any with kicking legs, is found by the bones its triangles hang on, and the player model's
hands, forearms and legs by its skeleton's shape (h9_handsgen.cpp has the rules). A Mech and a droid keep the set the server
sends them (h9hg is not 1 on them).

NOTHING OF THE BAKE RUNS ON THE DRAWING THREAD. h9_handsbake.cpp has a worker thread that reads the model files, analyses the
player model, bakes the pictures and keeps them in files; this file only asks it (a mutex held for a moment) and takes the
finished pictures back, one a frame, to make the textures (the engine's GL calls are the main thread's). Until a view model's
picture for the current player model has landed it is drawn with the picture of the player model before; when it has none yet it
is not drawn at all (for kHoldSeconds at most), so the default set's own hands never show for a moment before the generated ones.
A new player model calls off the work in flight for the one before; the held weapon is baked first, v_melee (the kicks) next,
then the other weapons the player carries (H9Hands_Carry, from the weapon bar), any other when it is first drawn.

THE FILES (made by the worker; the folder, the names and when they are made again are in h9_handsbake.cpp): the baked picture of
a view model for a player model, in the player model's own folder, models/player/<model>/<model>_h9hands_<view>_<w>x<h>_... .

THE SIDE'S GUARD. On a map of Strategy the server names his side in the physics key h9hs, and the side's forearm guard is painted over
the sleeve of a finished arms picture as it lands (h9_handsbracer.h). The files hold the picture without it.

THE TEXTURE. The engine's render interface (HUD_GetRenderInterface, Xash3D's) makes the baked picture a texture of its own,
once for each view model and player model; for the view model's draw its texture slot points at it, and right after at the
model's own texture again. Without the render interface, or without a worker thread, nothing changes.
*/

#include "hud.h"
#include "cl_util.h"
#include "com_model.h"
#include "studio.h"
#include "cl_entity.h"
#include "Exports.h"

#include "h9_hands.h"
#include "h9_handsgen.h"
#include "h9_handsbake.h"
#include "h9_handsbracer.h"
#include "h9_gore.h" // H9Gore_ViewHands
#include "ts_weapon_info.h"
#include "event_api.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

// Xash3D's render interface (render_api.h, CL_RENDER_INTERFACE_VERSION 37): the table the engine hands the client, in its
// order. Only the texture calls are used.
struct render_api_s
{
	void* RenderGetParm;
	void* GetDetailScaleForTexture;
	void* GetExtraParmsForTexture;
	void* GetLightStyle;
	void* GetDynamicLight;
	void* GetEntityLight;
	void* LightToTexGamma;
	void* GetFrameTime;
	void* R_SetCurrentEntity;
	void* R_SetCurrentModel;
	void* R_FatPVS;
	void* R_StoreEfrags;
	int (*GL_FindTexture)(const char* name);
	const char* (*GL_TextureName)(unsigned int texnum);
	void* GL_TextureData;
	void* GL_LoadTexture;
	int (*GL_CreateTexture)(const char* name, int width, int height, const void* buffer, int flags);
	void* GL_LoadTextureArray;
	void* GL_CreateTextureArray;
	void (*GL_FreeTexture)(unsigned int texnum);
	void* decalsAndVideo[13];
	void (*GL_Bind)(int tmu, unsigned int texnum);
	// the rest of the table (GL state, files, memory) is not used
};
struct render_interface_s;

static const int kRenderInterfaceVersion = 37;
static const int TF_NOMIPMAP = 1 << 12;
static const int TF_HAS_ALPHA = 1 << 16;

static render_api_s* s_api = nullptr;

extern "C" int DLLEXPORT HUD_GetRenderInterface(int version, struct render_api_s* renderfuncs, struct render_interface_s* callback)
{
	(void)callback; // no render callbacks: the engine renders as before
	if (version != kRenderInterfaceVersion || renderfuncs == nullptr)
		return 0;
	s_api = renderfuncs;
	return 1;
}

// for h9_gore.cpp
int H9Render_FindTexture(const char* name)
{
	return s_api != nullptr && s_api->GL_FindTexture != nullptr ? s_api->GL_FindTexture(name) : 0;
}

int H9Render_MakeTexture(const char* name, int width, int height, const void* rgba, bool clamp)
{
	const int TF_CLAMP = 1 << 11;
	return s_api != nullptr && s_api->GL_CreateTexture != nullptr ? s_api->GL_CreateTexture(name, width, height, rgba, TF_HAS_ALPHA | (clamp ? TF_CLAMP : 0)) : 0;
}

// for the Strategy UI (h9_cmdui_engine.cpp): a picture with alpha, no mipmaps, clamped, so a glyph atlas stays crisp; 0 without the render interface
int H9Render_MakeUiTexture(const char* name, int width, int height, const void* rgba)
{
	const int TF_CLAMP = 1 << 11;
	return s_api != nullptr && s_api->GL_CreateTexture != nullptr ? s_api->GL_CreateTexture(name, width, height, rgba, TF_HAS_ALPHA | TF_CLAMP | TF_NOMIPMAP) : 0;
}

// for the team paint (h9_teampaint.cpp): a model's texture, and whether a number is still the texture of that name
int H9Render_MakeSkinTexture(const char* name, int width, int height, const void* rgba, bool holes, bool mipmaps)
{
	return s_api != nullptr && s_api->GL_CreateTexture != nullptr ? s_api->GL_CreateTexture(name, width, height, rgba, (holes ? TF_HAS_ALPHA : 0) | (mipmaps ? 0 : TF_NOMIPMAP)) : 0;
}

bool H9Render_IsStill(int texture, const char* name)
{
	if (texture <= 0 || s_api == nullptr)
		return false;
	if (s_api->GL_TextureName == nullptr)
		return true;
	const char* now = s_api->GL_TextureName(texture);
	return now != nullptr && strcmp(now, name) == 0;
}

void H9Render_FreeIfStill(int texture, const char* name)
{
	if (s_api != nullptr && s_api->GL_FreeTexture != nullptr && s_api->GL_TextureName != nullptr && H9Render_IsStill(texture, name))
		s_api->GL_FreeTexture(texture);
}

bool H9Render_Ready()
{
	return s_api != nullptr && s_api->GL_CreateTexture != nullptr && s_api->GL_Bind != nullptr;
}

bool H9Render_Bind(int texture)
{
	if (texture <= 0 || s_api == nullptr || s_api->GL_Bind == nullptr)
		return false;
	s_api->GL_Bind(0, texture);
	return true;
}

namespace
{
const char kKey[] = "h9hg"; // the physics key ts_matchmode sets to 1 while this player's hands are generated
const char kSideKey[] = "h9hs"; // the side whose forearm guard is painted over them: 1 MSR, 2 Insurgents

// a view model: what the worker found in it, the texture of each picture on the screen now, and for which player model it
// was asked
struct ViewEntry
{
	std::string name;
	bool infoAsked, infoReady;
	h9hg::ViewInfo info;
	int tex[2];                // the texture drawn now (the current player model's, or the one before's), 0 none
	std::string texName[2];
	std::string asked[2];      // the player model its picture was asked for
	std::string failedFor[2];  // and the one it could not be made for
	std::string urgentFor[2];  // and the one it was asked for as the held weapon
	std::string landedFor[2];  // and the one the texture drawn now is of
	ViewEntry() : infoAsked(false), infoReady(false)
	{
		memset(&info, 0, sizeof(info));
		tex[0] = tex[1] = 0;
	}
};

std::vector<ViewEntry> s_views;
std::string s_player;   // the player model the bakes are for
int s_side = 0;         // the side whose forearm guard is on the arms (kSideKey), 0 none
std::string s_meleeFor; // the player model v_melee was queued for
bool s_carry[TSW_COUNT];             // the weapons the server says he has
std::string s_carryFor[TSW_COUNT];   // the player model each one's picture was queued for

// how long a view model with no generated picture yet is kept off the screen before it is drawn with the default set's hands
const double kHoldSeconds = 1.0;
std::string s_holdView;
double s_holdSince = 0.0;
bool s_noKey = false; // the server never said whether the hands are generated (it is not H9's, or an old one): nothing waits for it
bool s_started = false;

struct Swap
{
	int slot;
	int index;
};
Swap s_swap[2];
int s_swaps = 0;

h9hg::Baker& Bk()
{
	static h9hg::Baker baker;
	if (!s_started)
	{
		s_started = true;
		const std::string game = gEngfuncs.pfnGetGameDirectory();
		std::vector<std::string> roots;
		roots.push_back(game);
		roots.push_back(game + "_downloads");
		roots.push_back(game + "_addon");
		roots.push_back(game + "_hd");
		baker.SetRoots(roots);
	}
	return baker;
}

bool StartsWith(const char* s, const char* prefix)
{
	for (; *prefix != '\0'; s++, prefix++)
	{
		char a = *s;
		if (a == '\\')
			a = '/';
		if (a >= 'A' && a <= 'Z')
			a = (char)(a - 'A' + 'a');
		if (a != *prefix)
			return false;
	}
	return true;
}

// the local player's model name: the userinfo model the renderer draws him with (in a game of one, the entity's own model
// when it lies under models/player/)
std::string LocalModel()
{
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	if (local == nullptr)
		return std::string();
	if (gEngfuncs.GetMaxClients() <= 1 && local->model != nullptr && StartsWith(local->model->name, "models/player/"))
	{
		const char* at = local->model->name + strlen("models/player/");
		const char* end = strchr(at, '/');
		if (end != nullptr && end > at)
			return std::string(at, end - at);
	}
	hud_player_info_t info;
	memset(&info, 0, sizeof(info));
	gEngfuncs.pfnGetPlayerInfo(local->index, &info);
	if (info.model == nullptr || info.model[0] == '\0' || strchr(info.model, '/') != nullptr || strchr(info.model, '\\') != nullptr ||
		strstr(info.model, "..") != nullptr)
		return std::string();
	return std::string(info.model);
}

ViewEntry* FindView(const std::string& name)
{
	for (ViewEntry& v : s_views)
		if (v.name == name)
			return &v;
	s_views.push_back(ViewEntry());
	s_views.back().name = name;
	return &s_views.back();
}

// the folder of msscript's own view models, which have the arms of H9's sets
const char* const kScriptRoot = "models/msscript/";

// the kung fu viewmodel beside a view model: in the same set's folder (models/matchmode/<set>/v_melee.mdl), the default set's for
// one of msscript's, "" when it is neither
std::string MeleeOf(const char* viewName)
{
	if (StartsWith(viewName, kScriptRoot))
		return "models/matchmode/default/v_melee.mdl";
	const std::string name = viewName;
	const std::string root = "models/matchmode/";
	if (name.compare(0, root.size(), root) != 0)
		return std::string();
	const size_t slash = name.find('/', root.size());
	return slash == std::string::npos ? std::string() : name.substr(0, slash + 1) + "v_melee.mdl";
}

// a view model's texture made for a player model, freed (the texture is ours only while it still has our name)
void FreeTexture(ViewEntry& v, int kind)
{
	if (v.tex[kind] > 0 && s_api != nullptr && s_api->GL_FreeTexture != nullptr && s_api->GL_TextureName != nullptr)
	{
		const char* name = s_api->GL_TextureName(v.tex[kind]);
		if (name != nullptr && v.texName[kind] == name)
			s_api->GL_FreeTexture(v.tex[kind]);
	}
	v.tex[kind] = 0;
	v.texName[kind].clear();
	v.landedFor[kind].clear();
}

// A baked picture lands: the texture is made (the one main-thread cost of it) and takes the place of the one before it.
void Land(h9hg::BakeResult& r)
{
	if (r.player != s_player)
		return;
	ViewEntry* v = FindView(r.view);
	v->asked[r.kind] = s_player;
	if (!r.ok)
	{
		v->failedFor[r.kind] = s_player;
		return;
	}
	char name[256];
	snprintf(name, sizeof(name), "#h9hands/%s/%s/%d", r.player.c_str(), r.view.c_str(), r.kind);
	int flags = 0;
	h9hg::ViewInfo info;
	if (Bk().GetView(r.view, info))
	{
		if ((info.flags[r.kind] & STUDIO_NF_NOMIPS) != 0)
			flags |= TF_NOMIPMAP;
		if ((info.flags[r.kind] & STUDIO_NF_MASKED) != 0)
			flags |= TF_HAS_ALPHA;
	}
	// The one before goes first: the engine answers a name it has with the texture it has, so when a player model changed and changed
	// back, freeing it afterwards took away the texture just "made", and the default hands blinked in until it was baked again.
	FreeTexture(*v, r.kind);
	if (r.kind == h9hg::kArms)
		h9hg::PaintBracer(r.rgba.data(), r.width, r.height, s_side);
	const int tex = s_api->GL_CreateTexture(name, r.width, r.height, r.rgba.data(), flags);
	if (tex <= 0)
	{
		v->failedFor[r.kind] = s_player;
		return;
	}
	v->tex[r.kind] = tex;
	v->texName[r.kind] = name;
	v->landedFor[r.kind] = s_player;
}

// Whether this view model is still to be kept off the screen: it waits for its picture, or for the server's word.
bool Hold(const char* viewName)
{
	const double now = gEngfuncs.GetClientTime();
	if (s_holdView != viewName || now < s_holdSince)
	{
		s_holdView = viewName;
		s_holdSince = now;
	}
	return now - s_holdSince < kHoldSeconds;
}

// The weapons he carries, one a frame, behind the held one: their pictures are there before they are drawn
void AskCarried(h9hg::Baker& b)
{
	const char* const root = "models/";
	for (int t = 0; t < TSW_COUNT; t++)
	{
		if (!s_carry[t] || s_carryFor[t] == s_player)
			continue;
		s_carryFor[t] = s_player;
		const s_weapon_info* wi = get_weapon_info((tsweapon_t)t);
		if (wi == nullptr || wi->pszViewModel == nullptr || !StartsWith(wi->pszViewModel, root))
			continue;
		std::string copy = std::string("models/matchmode/default/") + (wi->pszViewModel + strlen(root));
		// Strategy's own frag, sword, knife and launcher (h9_fieldgear): the server's row, not this one, has their names
		if (const char* own = t == TSW_M61 ? "h9/v_frag.mdl" : t == TSW_KATANA ? "h9/v_saber.mdl" : t == TSW_KNIFE ? "h9/v_trenchknife.mdl" : t == TSW_MECHROCKET ? "h9/v_quarrel.mdl" : nullptr)
		{
			const std::string path = std::string("models/matchmode/default/") + own;
			if (gEngfuncs.pEventAPI->EV_FindModelIndex(path.c_str()) > 0)
				copy = path;
		}
		if (gEngfuncs.pEventAPI->EV_FindModelIndex(copy.c_str()) <= 0)
			continue; // the server has no such copy
		ViewEntry* v = FindView(copy);
		if (v->asked[h9hg::kArms] == s_player || v->landedFor[h9hg::kArms] == s_player)
			continue;
		v->asked[h9hg::kArms] = s_player;
		b.Request(copy, h9hg::kArms, 2);
		return;
	}
}

// Once a frame: a file the worker wants through the engine (one), and a finished picture (one).
void Tick()
{
	static double lastTime = -1.0;
	const double now = gEngfuncs.GetClientTime();
	if (now == lastTime)
		return;
	lastTime = now;

	h9hg::Baker& b = Bk();
	std::string path;
	if (b.PopFileWanted(path))
	{
		int len = 0;
		byte* data = gEngfuncs.COM_LoadFile(path.c_str(), 5, &len);
		b.ProvideFile(path, data, data != nullptr ? (size_t)len : 0);
		if (data != nullptr)
			gEngfuncs.COM_FreeFile(data);
	}
	h9hg::BakeResult r;
	if (b.PopResult(r))
		Land(r);
}
} // namespace

void H9Hands_Carry(int type, bool owned)
{
	if (type >= 0 && type < TSW_COUNT)
		s_carry[type] = owned;
}

bool H9Hands_Begin(struct model_s* model, void* studiohdr)
{
	s_swaps = 0;
	H9Gore_ViewHands(studiohdr); // H9: the blood on this player's hands (h9_gore.cpp, h9_nr_bloodmodels)
	studiohdr_t* hdr = (studiohdr_t*)studiohdr;
	if (s_api == nullptr || s_api->GL_CreateTexture == nullptr || model == nullptr || hdr == nullptr)
		return true;
	// the default set's copies alone: any other set's hands are what the server wants seen
	if (!StartsWith(model->name, "models/matchmode/default/") && !StartsWith(model->name, kScriptRoot))
		return true;
	h9hg::Baker& b = Bk();
	if (!b.Usable())
		return true;
	const char* key = gEngfuncs.PhysInfo_ValueForKey(kKey);
	if (key == nullptr || key[0] == '\0')
	{
		if (!s_noKey && Hold(model->name))
			return false;
		s_noKey = true;
		return true;
	}
	s_noKey = false;
	if (strcmp(key, "1") != 0)
		return true;
	const std::string player = LocalModel();
	if (player.empty())
		return !Hold(model->name);

	// the side changed: the same pictures are asked for again (they are in their files) and land with the new side's guard
	const char* sideKey = gEngfuncs.PhysInfo_ValueForKey(kSideKey);
	const int side = sideKey != nullptr ? atoi(sideKey) : 0;
	if (side != s_side)
	{
		s_side = side;
		s_player.clear();
		for (ViewEntry& e : s_views)
			e.landedFor[0].clear(), e.landedFor[1].clear();
		for (std::string& s : s_carryFor)
			s.clear();
	}

	// a new player model: the work for the one before is called off, and what each view model has stays on the screen until the new
	// picture lands
	if (player != s_player)
	{
		s_player = player;
		s_meleeFor.clear();
		for (ViewEntry& e : s_views)
			e.asked[0].clear(), e.asked[1].clear(), e.urgentFor[0].clear(), e.urgentFor[1].clear();
		b.ChangePlayer(player);
	}
	Tick();
	AskCarried(b);

	ViewEntry* v = FindView(model->name);
	if (!v->infoAsked)
	{
		b.WantView(v->name);
		v->infoAsked = true;
	}
	if (!v->infoReady)
	{
		if (!b.GetView(v->name, v->info))
			return !Hold(model->name);
		v->infoReady = true;
	}

	// the held weapon's pictures first, v_melee's (the kicks) next; any other weapon waits for its first draw
	for (int kind = 0; kind < 2; kind++)
		if (v->info.has[kind] && v->landedFor[kind] != s_player && (v->asked[kind] != s_player || v->urgentFor[kind] != s_player) && v->failedFor[kind] != s_player)
		{
			b.Request(v->name, kind, 0);
			v->asked[kind] = v->urgentFor[kind] = s_player;
		}
	if (s_meleeFor != s_player)
	{
		s_meleeFor = s_player;
		const std::string melee = MeleeOf(model->name);
		if (!melee.empty() && melee != v->name)
		{
			ViewEntry* m = FindView(melee);
			b.WantView(melee);
			for (int kind : {h9hg::kBody, h9hg::kArms})
				if (m->landedFor[kind] != s_player)
					b.Request(melee, kind, 1);
			m->asked[0] = m->asked[1] = s_player;
			v = FindView(model->name);
		}
	}

	mstudiotexture_t* ptexture = (mstudiotexture_t*)((byte*)hdr + hdr->textureindex);
	for (int kind = 0; kind < 2; kind++)
	{
		if (!v->info.has[kind] || v->tex[kind] <= 0)
			continue;
		if (s_api->GL_TextureName != nullptr)
		{
			const char* name = s_api->GL_TextureName(v->tex[kind]);
			if (name == nullptr || v->texName[kind] != name)
			{
				// the renderer started again: the picture is asked for again (it is in its file)
				v->tex[kind] = 0;
				v->asked[kind].clear();
				v->urgentFor[kind].clear();
				v->landedFor[kind].clear();
				continue;
			}
		}
		const int slot = v->info.slot[kind];
		if (slot >= hdr->numtextures || ptexture[slot].width != v->info.width[kind] || ptexture[slot].height != v->info.height[kind])
			continue;
		s_swap[s_swaps].slot = slot;
		s_swap[s_swaps].index = ptexture[slot].index;
		s_swaps++;
		ptexture[slot].index = v->tex[kind];
	}

	// a picture that has not landed yet: never the default set's hands first
	for (int kind = 0; kind < 2; kind++)
		if (v->info.has[kind] && v->tex[kind] <= 0 && v->failedFor[kind] != s_player)
			return !Hold(model->name);
	s_holdView.clear();
	return true;
}

void H9Hands_End(void* studiohdr)
{
	studiohdr_t* hdr = (studiohdr_t*)studiohdr;
	if (hdr != nullptr && s_swaps > 0)
	{
		mstudiotexture_t* ptexture = (mstudiotexture_t*)((byte*)hdr + hdr->textureindex);
		for (int i = 0; i < s_swaps; i++)
			ptexture[s_swap[i].slot].index = s_swap[i].index;
	}
	s_swaps = 0;
}
