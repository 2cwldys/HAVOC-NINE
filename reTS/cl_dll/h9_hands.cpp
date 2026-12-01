/*
h9_hands.cpp -- H9: the generated first-person hands, sleeves and kick legs, in each player model's own colours

h9_customhands 1 (ts_matchmode, the server's): every player but a Mech is sent the default set's view models
(models/matchmode/default/), and the physics key h9hg is 1 on him. While both hold, the client draws the view model with its
arms picture recoloured from the local player's own player model: the hand and the fingers in the colours of the model's
hands (its skin, or its gloves), the sleeve in the colours of its upper arms and forearms; v_melee's kicking legs in the
colours of its legs (pants) and feet (boots). No list of weapons: every view model's arms picture, and the body picture of
any with kicking legs, is found by the bones its triangles hang on, and the player model's hands, arms, legs and feet by
its skeleton's shape (h9_handsgen.cpp has the rules). A Mech keeps the side set the server sends him (h9hg is not 1 on him).

THE FILES. The recoloured picture of each kind (the arms of each size, the body) is made once for a player model and saved
in the model's own folder, beside the .mdl it was made from (models/player/<model>/, in the game folder, or in the
downloads or addon folder the model was found in), so deleting or replacing the model takes it along:
    <model>_h9hands<w>x<h>_<length>-<model crc>-<picture crc>.bmp      (the arms, e.g. agent_h9hands256x256_...)
    <model>_h9legs<w>x<h>_<length>-<model crc>-<picture crc>.bmp       (v_melee's body)
<length> is the .mdl's size, <model crc> a CRC-32 of the .mdl, its T.mdl when it has one, and the rules' version, <picture
crc> one of the view picture recoloured. A new .mdl gives a new name: the file is made again and the files of that model
and kind with another <length>-<model crc> are deleted. The file is 8-bit, the whole view picture twice, one copy above
the other (the hand's colours over the sleeve's, the pants' over the boots'); each view model takes from it the texels its
own triangles label, so one file serves every view model with that picture. A model that is not in a folder on disk (in
an archive) is recoloured in memory only. It is all made on the player's own machine: nothing is downloaded or sent.

THE TEXTURE. The engine's render interface (HUD_GetRenderInterface, Xash3D's) makes the recoloured picture a texture of
its own, once for each view model and player model; for the view model's draw its texture slot points at it, and right
after at the model's own texture again. Without the render interface nothing changes.
*/

#include "hud.h"
#include "cl_util.h"
#include "com_model.h"
#include "studio.h"
#include "cl_entity.h"
#include "Exports.h"

#include "h9_hands.h"
#include "h9_handsgen.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#ifdef _WIN32
#include <io.h>
#else
#include <dirent.h>
#endif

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
	// the rest of the table (decals, video, GL state, files, memory) is not used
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

namespace
{
const char kKey[] = "h9hg"; // the physics key ts_matchmode sets to 1 while this player's hands are generated

// a view model and what it has: its arms picture and its kicking body picture (h9hg::kArms, kBody)
struct ViewEntry
{
	model_t* model;
	std::string name;
	int length;
	bool has[2];
	h9hg::Picture pic[2];
	int tex[2];               // the texture made for the current player model, 0 none
	std::string texName[2];
	bool failed[2];           // the picture could not be made for the current player model
};

// a generated picture of the current player model
struct Generated
{
	int kind, width, height;
	unsigned int crc; // of the view picture it was made from
	bool ok;
	h9hg::Layers layers;
};

struct Player
{
	std::string name;   // the model's name, its folder under models/player
	bool ok;
	h9hg::PlayerColours colours;
	std::string folder; // the folder on disk the .mdl is in, "" none (the files are not saved)
	std::string key;    // <length>-<model crc>
	std::vector<Generated> generated;
};

std::vector<ViewEntry> s_views;
Player s_player;

struct Swap
{
	int slot;
	int index;
};
Swap s_swap[2];
int s_swaps = 0;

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

long DiskSize(const std::string& path)
{
	FILE* f = fopen(path.c_str(), "rb");
	if (f == nullptr)
		return -1;
	fseek(f, 0, SEEK_END);
	const long len = ftell(f);
	fclose(f);
	return len;
}

bool ReadDisk(const std::string& path, std::vector<unsigned char>& out)
{
	FILE* f = fopen(path.c_str(), "rb");
	if (f == nullptr)
		return false;
	fseek(f, 0, SEEK_END);
	const long len = ftell(f);
	fseek(f, 0, SEEK_SET);
	bool ok = len > 0;
	if (ok)
	{
		out.resize(len);
		ok = fread(out.data(), 1, len, f) == (size_t)len;
	}
	fclose(f);
	return ok;
}

bool WriteDisk(const std::string& path, const std::vector<unsigned char>& data)
{
	const std::string part = path + ".part";
	FILE* f = fopen(part.c_str(), "wb");
	if (f == nullptr)
		return false;
	const bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
	if (fclose(f) != 0 || !ok)
	{
		remove(part.c_str());
		return false;
	}
	remove(path.c_str());
	if (rename(part.c_str(), path.c_str()) != 0)
	{
		remove(part.c_str());
		return false;
	}
	return true;
}

// the names of the files in a folder
std::vector<std::string> FilesIn(const std::string& folder)
{
	std::vector<std::string> names;
#ifdef _WIN32
	struct _finddata_t fd;
	const intptr_t h = _findfirst((folder + "/*").c_str(), &fd);
	if (h != -1)
	{
		do
			if ((fd.attrib & _A_SUBDIR) == 0)
				names.push_back(fd.name);
		while (_findnext(h, &fd) == 0);
		_findclose(h);
	}
#else
	DIR* d = opendir(folder.c_str());
	if (d != nullptr)
	{
		for (struct dirent* e; (e = readdir(d)) != nullptr;)
			names.push_back(e->d_name);
		closedir(d);
	}
#endif
	return names;
}

// a view model's textures made for the current player model, freed (the texture is the one made only while its name is ours)
void FreeTextures(ViewEntry& v)
{
	for (int k = 0; k < 2; k++)
	{
		if (v.tex[k] > 0 && s_api != nullptr && s_api->GL_FreeTexture != nullptr && s_api->GL_TextureName != nullptr)
		{
			const char* name = s_api->GL_TextureName(v.tex[k]);
			if (name != nullptr && v.texName[k] == name)
				s_api->GL_FreeTexture(v.tex[k]);
		}
		v.tex[k] = 0;
		v.texName[k].clear();
		v.failed[k] = false;
	}
}

void FreeTextures()
{
	for (ViewEntry& v : s_views)
		FreeTextures(v);
}

// The player model's colours, read once for each model he wears; and where its files go.
void TakePlayer(const std::string& name)
{
	if (name == s_player.name)
		return;
	FreeTextures();
	s_player = Player();
	s_player.name = name;
	s_player.ok = false;

	const std::string rel = "models/player/" + name + "/" + name;
	int len = 0, tlen = 0;
	byte* data = gEngfuncs.COM_LoadFile((rel + ".mdl").c_str(), 5, &len);
	if (data == nullptr)
		return;
	byte* tdata = gEngfuncs.COM_LoadFile((rel + "T.mdl").c_str(), 5, &tlen);

	const h9hg::Model m{data, len, tdata, tdata != nullptr ? tlen : 0};
	s_player.ok = h9hg::PlayerColoursOf(m, s_player.colours);

	unsigned int crc = h9hg::Crc32(0, data, len);
	if (tdata != nullptr)
		crc = h9hg::Crc32(crc, tdata, tlen);
	const unsigned int version = h9hg::kVersion;
	crc = h9hg::Crc32(crc, &version, sizeof(version));
	char key[48];
	snprintf(key, sizeof(key), "%d-%08x", len, crc);
	s_player.key = key;

	// the folder on disk the engine read it from: the first of the game's folders that has a .mdl of that size
	const std::string game = gEngfuncs.pfnGetGameDirectory();
	const std::string roots[] = {game, game + "_downloads", game + "_addon", game + "_hd"};
	for (const std::string& root : roots)
		if (DiskSize(root + "/" + rel + ".mdl") == len)
		{
			s_player.folder = root + "/models/player/" + name;
			break;
		}

	gEngfuncs.COM_FreeFile(data);
	if (tdata != nullptr)
		gEngfuncs.COM_FreeFile(tdata);
}

ViewEntry* TakeView(model_t* model, const studiohdr_t* hdr)
{
	for (ViewEntry& v : s_views)
		if (v.model == model && v.length == hdr->length && v.name == model->name)
			return &v;
	for (size_t i = 0; i < s_views.size(); i++)
		if (s_views[i].model == model)
		{
			// the same model_t holds another model now (a new map)
			FreeTextures(s_views[i]);
			s_views.erase(s_views.begin() + i);
			break;
		}

	ViewEntry v;
	v.model = model;
	v.name = model->name;
	v.length = hdr->length;
	v.has[0] = v.has[1] = false;
	v.tex[0] = v.tex[1] = 0;
	v.failed[0] = v.failed[1] = false;
	int len = 0, tlen = 0;
	byte* data = gEngfuncs.COM_LoadFile(model->name, 5, &len);
	if (data != nullptr)
	{
		// a model whose textures lie in <name>T.mdl
		byte* tdata = nullptr;
		int numtextures = -1;
		if (len >= 184)
			memcpy(&numtextures, data + 180, 4);
		if (numtextures == 0 && strlen(model->name) > 4)
			tdata = gEngfuncs.COM_LoadFile((std::string(model->name, strlen(model->name) - 4) + "T.mdl").c_str(), 5, &tlen);
		const h9hg::Model m{data, len, tdata, tdata != nullptr ? tlen : 0};
		for (int k = 0; k < 2; k++)
			v.has[k] = h9hg::ViewPicture(m, k, v.pic[k]);
		gEngfuncs.COM_FreeFile(data);
		if (tdata != nullptr)
			gEngfuncs.COM_FreeFile(tdata);
	}
	s_views.push_back(v);
	return &s_views.back();
}

// The generated picture of this kind for this view picture: from its file, or made (and saved).
const Generated* Generate(int kind, const h9hg::Picture& pic)
{
	for (const Generated& g : s_player.generated)
		if (g.kind == kind && g.width == pic.width && g.height == pic.height && g.crc == pic.crc)
			return g.ok ? &g : nullptr;

	Generated g;
	g.kind = kind;
	g.width = pic.width;
	g.height = pic.height;
	g.crc = pic.crc;
	g.ok = false;

	char head[160], file[256];
	snprintf(head, sizeof(head), "%s_h9%s%dx%d_", s_player.name.c_str(), kind == h9hg::kArms ? "hands" : "legs", pic.width, pic.height);
	snprintf(file, sizeof(file), "%s%s-%08x.bmp", head, s_player.key.c_str(), pic.crc);

	std::vector<unsigned char> bytes;
	if (!s_player.folder.empty() && ReadDisk(s_player.folder + "/" + file, bytes) &&
		h9hg::DecodeBmp(bytes.data(), bytes.size(), pic.width, pic.height, g.layers))
		g.ok = true;
	if (!g.ok && s_player.ok)
	{
		h9hg::MakeLayers(pic, kind, s_player.colours, g.layers);
		g.ok = true;
		if (!s_player.folder.empty())
		{
			h9hg::EncodeBmp(g.layers, bytes);
			if (WriteDisk(s_player.folder + "/" + file, bytes))
			{
				// the files of this model and kind made from another .mdl
				const std::string prefix = head, mine = std::string(head) + s_player.key + "-";
				for (const std::string& n : FilesIn(s_player.folder))
					if (n.size() > prefix.size() + 4 && n.compare(0, prefix.size(), prefix) == 0 && n.compare(n.size() - 4, 4, ".bmp") == 0 &&
						n.compare(0, mine.size(), mine) != 0)
						remove((s_player.folder + "/" + n).c_str());
			}
		}
	}
	s_player.generated.push_back(g);
	const Generated& back = s_player.generated.back();
	return back.ok ? &back : nullptr;
}

// the texture of this view model's picture in the current player model's colours, 0 none
int TextureFor(ViewEntry& v, int kind)
{
	if (v.tex[kind] > 0)
	{
		const char* name = s_api->GL_TextureName != nullptr ? s_api->GL_TextureName(v.tex[kind]) : nullptr;
		if (name != nullptr && v.texName[kind] == name)
			return v.tex[kind];
		v.tex[kind] = 0; // the renderer started again: made anew
	}
	if (v.failed[kind])
		return 0;

	const h9hg::Picture& pic = v.pic[kind];
	const Generated* g = Generate(kind, pic);
	if (g == nullptr)
	{
		v.failed[kind] = true;
		return 0;
	}
	std::vector<unsigned char> rgba((size_t)pic.width * pic.height * 4);
	h9hg::Compose(pic, kind, g->layers, rgba.data());
	char name[256];
	snprintf(name, sizeof(name), "#h9hands/%s/%s/%d", s_player.name.c_str(), v.name.c_str(), kind);
	int flags = 0;
	if ((pic.flags & STUDIO_NF_NOMIPS) != 0)
		flags |= TF_NOMIPMAP;
	if ((pic.flags & STUDIO_NF_MASKED) != 0)
		flags |= TF_HAS_ALPHA;
	v.tex[kind] = s_api->GL_CreateTexture(name, pic.width, pic.height, rgba.data(), flags);
	v.texName[kind] = name;
	if (v.tex[kind] <= 0)
	{
		v.tex[kind] = 0;
		v.failed[kind] = true;
	}
	return v.tex[kind];
}
} // namespace

void H9Hands_Begin(struct model_s* model, void* studiohdr)
{
	s_swaps = 0;
	studiohdr_t* hdr = (studiohdr_t*)studiohdr;
	if (s_api == nullptr || s_api->GL_CreateTexture == nullptr || model == nullptr || hdr == nullptr)
		return;
	if (!StartsWith(model->name, "models/matchmode/"))
		return;
	const char* key = gEngfuncs.PhysInfo_ValueForKey(kKey);
	if (key == nullptr || strcmp(key, "1") != 0)
		return;
	const std::string player = LocalModel();
	if (player.empty())
		return;

	TakePlayer(player);
	ViewEntry* v = TakeView(model, hdr);
	mstudiotexture_t* ptexture = (mstudiotexture_t*)((byte*)hdr + hdr->textureindex);
	for (int kind = 0; kind < 2; kind++)
	{
		if (!v->has[kind])
			continue;
		const h9hg::Picture& pic = v->pic[kind];
		if (pic.slot >= hdr->numtextures || ptexture[pic.slot].width != pic.width || ptexture[pic.slot].height != pic.height)
			continue;
		const int tex = TextureFor(*v, kind);
		if (tex <= 0)
			continue;
		s_swap[s_swaps].slot = pic.slot;
		s_swap[s_swaps].index = ptexture[pic.slot].index;
		s_swaps++;
		ptexture[pic.slot].index = tex;
	}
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
