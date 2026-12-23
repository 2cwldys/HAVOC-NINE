/*
h9_teampaint.cpp -- H9 Strategy: vehicles and buildings in their team's own colour (cl_h9_st_teamcolors)

The models of models/h9/strategy have painted skins for two sides, blue and red. A third and a fourth side, and a side the server gave another colour
(st_side1_color .. st_side4_color, sent in H9StRadar's LOOK), have none: their textures are made here, from the blue and the red picture of the same
texture (h9_teampaint.h has the rules), with the side's own emblem where the badge stood. A side in its usual blue or red is drawn as shipped: nothing
of this runs for it.

WHOSE IT IS. A thing of the first or second side says so by its skin, one of the third or fourth by the mark the server puts in its colormap
(dlls/h9_sentside.h); the client's own canopies carry their side in curstate.team.

MADE ONCE. As the sides become known every whole building and vehicle of the map is painted ahead for each of them, the buildings first, so that a
base is in its colour when it comes in sight. What was not made ahead is asked for when it is first drawn, before the rest: the model's file is read (one a frame), a worker thread paints
them, and one a frame becomes a texture. Until all of a skin's are there the model is drawn as the server sent it. They are kept until the map changes,
and painted anew when the side's colour or emblem changes. Every state of damage is asked for when it is first seen. At most MOST_BYTES of them are
kept: then the one not seen for longest goes, and when all are in use the log says so and the rest stay as shipped.

THE DRAW. The model's texture places point at the painted ones for the entity's draw and are put back right after, as h9_hands.cpp does it for the view
model; the old and the new renderer both read them there. Without the engine's render interface nothing changes.
*/
#include "hud.h"
#include "cl_util.h"
#include "com_model.h"
#include "studio.h"
#include "cl_entity.h"
#include "r_studioint.h"
#include "h9_sentside.h"

#include "h9_cmdui.h"
#include "h9_strategy_calc.h"
#include "h9_strategy_hud.h"
#include "h9_teamsel.h"
#include "h9_teamsel_pics.h" // ReadTga
#include "h9_teampaint.h"
#include "h9_teampaint_marks.h"
#include "h9_teampaint_view.h"

#include <stdio.h>
#include <string.h>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

bool H9Render_Ready(); // h9_hands.cpp
extern engine_studio_api_t IEngineStudio;

namespace
{
using namespace h9paint;
typedef std::shared_ptr<const std::vector<uint8_t>> File;

using h9sentside::FOLDER;
const char OWN_MARKS[] = "msr";              // the emblem already painted on the pictures (emblem_msr.tga): a side with it keeps them
const size_t MOST_BYTES = 128u * 1024 * 1024; // of textures, their smaller copies counted
const size_t MOST_AHEAD = MOST_BYTES / 4 * 3;    // of them made before they are seen (a side's whole buildings and vehicles are about 32 MB)
const float LATELY = 20.0f;                  // seconds since it was drawn
const int AT_ONCE = 4;                         // textures the worker has at once

cvar_t* s_cvOn;

// ---- a side's paint now ----
struct Paint
{
	bool other = false; // not the colour the models are shipped in
	Rgb rgb = {0, 0, 0};
	std::string emblem;
	int version = 0; // counts its changes
};
Paint s_paint[h9st::MAX_SIDES + 1];
float s_paintAt = -1;
int s_versions; // never the same number twice

void LookAtSides(float now)
{
	if (s_paintAt >= 0 && now >= s_paintAt && now < s_paintAt + 0.5f)
		return;
	s_paintAt = now;
	const h9st::Model& st = H9Strategy_Model();
	const cmdui::Rgb usual[5] = {cmdui::NEUTRAL, cmdui::SIDE1, cmdui::SIDE2, cmdui::SIDE3, cmdui::SIDE4};
	for (int s = 1; s <= h9st::MAX_SIDES; s++)
	{
		const h9st::SideLook& l = st.look[s];
		const bool given = l.have && l.colour;
		const Rgb c = given ? Rgb{l.rgb[0], l.rgb[1], l.rgb[2]} : Rgb{usual[s].r, usual[s].g, usual[s].b};
		char emblem[32];
		H9TeamSel_EmblemName(s, emblem, sizeof(emblem));
		Paint& p = s_paint[s];
		p.other = c.r != usual[s].r || c.g != usual[s].g || c.b != usual[s].b;
		if (p.version != 0 && c.r == p.rgb.r && c.g == p.rgb.g && c.b == p.rgb.b && p.emblem == emblem)
			continue;
		p.rgb = c, p.emblem = emblem, p.version = ++s_versions;
	}
}

// ---- the worker ----
struct Job
{
	int id, version, w, h;
	std::string name, red; // the two pictures in the file
	File file;
	Rgb rgb;
	bool holes, glow;
	std::vector<Badge> badges;
	std::shared_ptr<const Emblem> emblem;
};
struct Done
{
	int id, version, w, h;
	bool painted; // else the two pictures are the same: the shipped one stays
	bool failed;
	std::vector<uint8_t> rgba;
};

void Work(const Job& j, Done& d)
{
	d.id = j.id, d.version = j.version, d.w = j.w, d.h = j.h, d.painted = d.failed = false;
	std::vector<uint8_t> blue, red;
	if (!PixelsOf(*j.file, j.name.c_str(), j.w, j.h, j.holes, blue) || !PixelsOf(*j.file, j.red.c_str(), j.w, j.h, j.holes, red))
		d.failed = true;
	else
		d.painted = Repaint(blue.data(), red.data(), 4, j.w, j.h, j.rgb, j.glow, j.badges, j.emblem.get(), d.rgba);
}

class Painter
{
public:
	~Painter()
	{
		{
			std::lock_guard<std::mutex> l(m_m);
			m_stop = true;
		}
		m_cv.notify_all();
		if (m_worker.joinable())
			m_worker.join();
	}
	void Give(Job&& j)
	{
		m_out++;
#ifndef __EMSCRIPTEN__ // the browser build has no worker thread: painted here, one at a time
		try
		{
			if (!m_worker.joinable() && !m_none)
				m_worker = std::thread(&Painter::Loop, this);
		}
		catch (...)
		{
			m_none = true;
		}
		if (m_worker.joinable())
		{
			{
				std::lock_guard<std::mutex> l(m_m);
				m_jobs.push_back(std::move(j));
			}
			m_cv.notify_one();
			return;
		}
#endif
		Done d;
		Work(j, d);
		m_done.push_back(std::move(d));
	}
	bool Take(Done& d)
	{
		std::lock_guard<std::mutex> l(m_m);
		if (m_done.empty())
			return false;
		d = std::move(m_done.front());
		m_done.pop_front();
		m_out--;
		return true;
	}
	int Out() const { return m_out; } // given and not taken back

private:
	void Loop()
	{
		std::unique_lock<std::mutex> l(m_m);
		for (;;)
		{
			m_cv.wait(l, [this] { return m_stop || !m_jobs.empty(); });
			if (m_stop)
				return;
			const Job j = std::move(m_jobs.front());
			m_jobs.pop_front();
			l.unlock();
			Done d;
			Work(j, d);
			l.lock();
			m_done.push_back(std::move(d));
		}
	}
	std::mutex m_m;
	std::condition_variable m_cv;
	std::thread m_worker;
	std::deque<Job> m_jobs;
	std::deque<Done> m_done;
	bool m_stop = false, m_none = false;
	int m_out = 0; // the drawing thread's own
};
Painter& Pt()
{
	static Painter p;
	return p;
}

// ---- the models and their painted textures ----
struct Tex
{
	std::string name;
	int w, h, flags;
};
struct Coat // one texture of one model in one side's paint
{
	int blue = 0, red = 0; // the model's own two
	int side = 0;
	int asked = 0;    // the paint's version it was asked for
	bool ready = false, same = false; // there is a texture; none is needed
	bool ahead = false; // asked for before it was seen, and not given to the worker yet
	int tex = 0;
	std::string texName;
	size_t bytes = 0;
	float drawn = 0;
};
struct Known // a model seen this map
{
	std::string name;
	Layout layout;
	std::vector<Tex> tex;
	std::map<int, int> coat; // the first side's texture * 8 + side -> s_coats
};
struct Ask
{
	const Known* of;
	int coat;
	bool ahead;
};
std::map<const model_s*, Known> s_models;
std::vector<Coat> s_coats;
int s_base; // the number of s_coats[0]: what the worker still has from the map before belongs to nothing
std::deque<Ask> s_asks;
std::string s_fileOf; // the model file held while its textures are given out
File s_file;
std::map<std::string, std::shared_ptr<const Emblem>> s_emblems;
size_t s_bytes;
int s_made, s_full;
int s_aheadOf[h9st::MAX_SIDES + 1]; // the paint each side's things were asked for ahead in
size_t s_aheadBytes;

bool ReadGameFile(const char* path, std::vector<uint8_t>& out)
{
	int len = 0;
	byte* data = gEngfuncs.COM_LoadFile((char*)path, 5, &len);
	if (!data)
		return false;
	if (len > 0)
		out.assign(data, data + len);
	gEngfuncs.COM_FreeFile(data);
	return len > 0;
}

std::shared_ptr<const Emblem> EmblemOf(const std::string& name)
{
	auto it = s_emblems.find(name);
	if (it != s_emblems.end())
		return it->second;
	std::shared_ptr<Emblem> e;
	std::vector<uint8_t> f;
	h9teamsel::Image o;
	if (!name.empty() && ReadGameFile(("gfx/vgui/h9_sides/emblem_" + name + ".tga").c_str(), f) && h9teamsel::ReadTga(f, o) && o.w == o.h && o.w >= 8)
	{
		e = std::make_shared<Emblem>();
		e->n = o.w;
		e->a.resize((size_t)o.w * o.h);
		for (size_t i = 0; i < e->a.size(); i++)
			e->a[i] = o.p[i * 4 + 3];
	}
	return s_emblems[name] = e;
}

void Drop(Coat& c)
{
	if (c.tex > 0)
		H9Render_FreeIfStill(c.tex, c.texName.c_str());
	s_bytes -= c.bytes;
	c.tex = 0, c.bytes = 0, c.ready = false, c.texName.clear();
}

// Room for one more: what was not seen for longest goes.
bool Room(size_t bytes, float now)
{
	while (s_bytes + bytes > MOST_BYTES)
	{
		Coat* old = nullptr;
		for (Coat& c : s_coats)
			if (c.tex > 0 && (!old || c.drawn < old->drawn))
				old = &c;
		if (!old || now - old->drawn < LATELY)
			return false;
		Drop(*old);
		old->asked = 0;
	}
	return true;
}

void Land(Done& d, float now)
{
	const int i = d.id - s_base;
	if (i < 0 || i >= (int)s_coats.size() || s_coats[i].asked != d.version)
		return; // of the map before, or its colour changed since
	Coat& c = s_coats[i];
	if (d.failed)
		return; // stays as shipped
	if (!d.painted)
	{
		Drop(c);
		c.ready = c.same = true;
		return;
	}
	const size_t bytes = d.rgba.size() / 3 * 4;
	if (!Room(bytes, now))
	{
		if (s_full++ == 0)
			gEngfuncs.Con_Printf("Team paint: %d MB of textures are in use, the most there may be; what comes now stays in the shipped colours\n", (int)(s_bytes >> 20));
		return;
	}
	const Known* k = nullptr;
	for (auto& m : s_models)
	{
		auto it = m.second.coat.find(c.blue * 8 + c.side);
		if (it != m.second.coat.end() && it->second == i)
			k = &m.second;
	}
	if (!k)
		return;
	char name[128];
	snprintf(name, sizeof(name), "#h9paint/%d/%d", d.id, d.version);
	const int flags = k->tex[c.blue].flags;
	const int tex = H9Render_MakeSkinTexture(name, d.w, d.h, d.rgba.data(), (flags & STUDIO_NF_MASKED) != 0, (flags & STUDIO_NF_NOMIPS) == 0);
	if (tex <= 0)
		return;
	Drop(c);
	c.tex = tex, c.texName = name, c.bytes = bytes, c.ready = true, c.same = false, c.drawn = now;
	s_bytes += bytes;
	s_made++;
}

// Once a frame: one painted picture becomes a texture, or else one model's file is read and its textures go to the worker.
void Tick(float now)
{
	static float last = -1;
	if (now == last)
		return;
	last = now;
	Done d;
	if (Pt().Take(d))
	{
		Land(d, now);
		return;
	}
	if (s_asks.empty())
	{
		s_file.reset(), s_fileOf.clear();
		return;
	}
	if (s_fileOf != s_asks.front().of->name)
	{
		std::shared_ptr<std::vector<uint8_t>> f = std::make_shared<std::vector<uint8_t>>();
		ReadGameFile(s_asks.front().of->name.c_str(), *f);
		s_file = f, s_fileOf = s_asks.front().of->name;
		return;
	}
	while (!s_asks.empty() && Pt().Out() < AT_ONCE && s_asks.front().of->name == s_fileOf)
	{
		const Ask a = s_asks.front();
		s_asks.pop_front();
		Coat& c = s_coats[a.coat];
		if (a.ahead && !c.ahead)
			continue; // drawn meanwhile: it had its turn
		c.ahead = false;
		const Paint& p = s_paint[c.side];
		if (c.asked != p.version)
			continue; // asked for again in the new colour
		const Tex &b = a.of->tex[c.blue], &r = a.of->tex[c.red];
		Job j;
		j.id = s_base + a.coat, j.version = c.asked, j.w = b.w, j.h = b.h, j.name = b.name, j.red = r.name, j.file = s_file, j.rgb = p.rgb;
		j.holes = (b.flags & STUDIO_NF_MASKED) != 0, j.glow = (b.flags & STUDIO_NF_FULLBRIGHT) != 0 || b.name.find("glow") != std::string::npos;
		if (p.emblem != OWN_MARKS)
			j.badges = MarksOf(b.name.c_str()), j.emblem = EmblemOf(p.emblem);
		Pt().Give(std::move(j));
#ifdef __EMSCRIPTEN__
		break;
#endif
	}
}

Known* Look(const model_s* model, const studiohdr_t* hdr)
{
	auto it = s_models.find(model);
	if (it != s_models.end() && (it->second.tex.empty() || (int)it->second.tex.size() == hdr->numtextures))
		return &it->second;
	Known k;
	k.name = model->name;
	if (0 == strncmp(model->name, FOLDER, sizeof(FOLDER) - 1) && hdr->numtextures > 0 && hdr->textureindex > 0 && hdr->numskinfamilies > 1)
	{
		const mstudiotexture_t* t = (const mstudiotexture_t*)((const byte*)hdr + hdr->textureindex);
		bool good = true;
		const short* skins = (const short*)((const byte*)hdr + hdr->skinindex);
		for (int i = 0; i < hdr->numskinfamilies * hdr->numskinref; i++)
			good = good && skins[i] >= 0 && skins[i] < hdr->numtextures;
		if (good)
			k.layout = LayoutOf(hdr->numskinfamilies, hdr->numskinref, skins, [&](int i) { return t[i].name; });
		for (int i = 0; k.layout.kind != K_NONE && i < hdr->numtextures; i++)
			k.tex.push_back({std::string(t[i].name, strnlen(t[i].name, sizeof(t[i].name))), t[i].width, t[i].height, t[i].flags});
	}
	return &(s_models[model] = k);
}

Coat& CoatOf(Known* k, int blue, int red, int side)
{
	auto it = k->coat.find(blue * 8 + side);
	if (it == k->coat.end())
	{
		Coat c;
		c.blue = blue, c.red = red, c.side = side;
		s_coats.push_back(c);
		it = k->coat.insert(std::make_pair(blue * 8 + side, (int)s_coats.size() - 1)).first;
	}
	return s_coats[it->second];
}

bool Painted(const Known* k, int blue, int red) { return blue != red && k->tex[blue].w == k->tex[red].w && k->tex[blue].h == k->tex[red].h; }

// Every whole building and vehicle of the map, for each side in play that needs paint: asked for once a colour, behind what is in sight.
void Ahead()
{
	const int sides = H9Strategy_Model().sides;
	for (int s = 1; s <= sides && s <= h9st::MAX_SIDES; s++)
	{
		const Paint& p = s_paint[s];
		if (s_aheadOf[s] == p.version || (s <= 2 && !p.other))
			continue;
		s_aheadOf[s] = p.version;
		for (int pass = 0; pass < 2; pass++)
			for (int m = 1; m < 1024; m++)
			{
				model_s* model = gEngfuncs.hudGetModelByIndex(m);
				if (!model || model->type != mod_studio || strncmp(model->name, FOLDER, sizeof(FOLDER) - 1) != 0)
					continue;
				const studiohdr_t* hdr = (const studiohdr_t*)IEngineStudio.Mod_Extradata(model);
				Known* k = hdr ? Look(model, hdr) : nullptr;
				if (!k || k->layout.kind == K_NONE || k->layout.kind == K_WRECK || (k->layout.kind == K_VEHICLE) != (pass == 1))
					continue;
				const Worn w = WornOf(k->layout, 0, 3); // whole; the two skins the paint is made from are the same for every side
				for (int i = 0; i < k->layout.refs; i++)
				{
					const int b = k->layout.At(w.blue, i), r = k->layout.At(w.red, i);
					if (!Painted(k, b, r))
						continue;
					const bool known = k->coat.count(b * 8 + s) != 0;
					const size_t bytes = (size_t)k->tex[b].w * k->tex[b].h * 16 / 3;
					if (!known && s_aheadBytes + bytes > MOST_AHEAD)
						continue;
					Coat& c = CoatOf(k, b, r, s);
					if (c.asked == p.version)
						continue;
					if (!known)
						s_aheadBytes += bytes;
					c.asked = p.version, c.ahead = true;
					s_asks.push_back({k, (int)(&c - s_coats.data()), true});
				}
			}
	}
}

// ---- the entity being drawn ----
struct Swap
{
	int slot, index;
};
std::vector<Swap> s_swap;
cl_entity_t* s_ent;
int s_skin;

void CmdState()
{
	int ready = 0;
	for (const Coat& c : s_coats)
		ready += c.tex > 0;
	gEngfuncs.Con_Printf("Team paint: cl_h9_st_teamcolors %d; %d textures, %d KB of %d; %d made on this map, %d waiting, %d left as shipped (full)\n",
		s_cvOn ? (int)s_cvOn->value : 0, ready, (int)(s_bytes >> 10), (int)(MOST_BYTES >> 10), s_made, (int)s_asks.size() + Pt().Out(), s_full);
	for (int s = 1; s <= h9st::MAX_SIDES; s++)
		gEngfuncs.Con_Printf("  side %d: %d %d %d%s, emblem \"%s\"\n", s, s_paint[s].rgb.r, s_paint[s].rgb.g, s_paint[s].rgb.b, s <= 2 && !s_paint[s].other ? " (as shipped)" : "",
			s_paint[s].emblem.c_str());
}
} // namespace

void H9TeamPaint_Init()
{
	// not the name cl_h9_st_teampaint: the client.dll of 807bce04 had that one off by default and saves its 0 in config.cfg
	s_cvOn = CVAR_CREATE("cl_h9_st_teamcolors", "1", FCVAR_ARCHIVE);
	gEngfuncs.pfnAddCommand("cl_h9_st_teamcolors_state", CmdState);
}

void H9TeamPaint_VidInit()
{
	for (Coat& c : s_coats)
		Drop(c);
	s_base += (int)s_coats.size();
	s_coats.clear();
	s_asks.clear();
	s_models.clear();
	s_emblems.clear();
	s_file.reset(), s_fileOf.clear();
	s_bytes = s_aheadBytes = 0, s_made = s_full = 0;
	memset(s_aheadOf, 0, sizeof(s_aheadOf));
	s_paintAt = -1;
}

void H9TeamPaint_Begin(cl_entity_s* ent, model_s* model, void* studiohdr)
{
	s_ent = nullptr;
	s_swap.clear();
	studiohdr_t* hdr = (studiohdr_t*)studiohdr;
	if (!ent || !model || !hdr || ent->player)
		return;
	const bool on = s_cvOn && s_cvOn->value != 0 && H9Render_Ready() && H9Strategy_Model().on;
	const float now = gEngfuncs.GetClientTime();
	if (on)
	{
		LookAtSides(now);
		Ahead();
		Tick(now); // whatever is drawn, so that it goes on while nothing painted is in sight
	}
	Known* k = Look(model, hdr);
	if (k->layout.kind == K_NONE)
		return;
	const int sent = h9sentside::Side(ent->curstate.colormap);
	const Worn w = WornOf(k->layout, ent->curstate.skin, sent ? sent : ent->curstate.team);
	s_ent = ent, s_skin = ent->curstate.skin;
	ent->curstate.skin = w.plain; // the model's own skin for its side where it has one; else unpainted, as damaged as it is
	if (!on || w.side < 1 || w.side > h9st::MAX_SIDES)
		return;
	const Paint& p = s_paint[w.side];
	if (w.side <= 2 && !p.other)
		return; // a model with yellow and green skins of its own is painted too: all of a side's things look alike, with the emblem the server says

	mstudiotexture_t* t = (mstudiotexture_t*)((byte*)hdr + hdr->textureindex);
	bool all = true;
	for (int i = 0; i < k->layout.refs; i++)
	{
		const int b = k->layout.At(w.blue, i), r = k->layout.At(w.red, i);
		if (!Painted(k, b, r))
			continue;
		Coat& c = CoatOf(k, b, r, w.side);
		if (c.tex > 0 && !H9Render_IsStill(c.tex, c.texName.c_str()))
			Drop(c), c.asked = 0; // the renderer started again
		if (c.asked != p.version || c.ahead)
		{
			c.asked = p.version, c.ahead = false;
			s_asks.push_front({k, (int)(&c - s_coats.data()), false}); // it is in sight: before what is made ahead
		}
		c.drawn = now;
		if (!c.ready)
			all = false;
		else if (!c.same)
			s_swap.push_back({b, c.tex});
	}
	if (!all)
	{
		s_swap.clear();
		return;
	}
	ent->curstate.skin = w.blue;
	for (Swap& s : s_swap)
		std::swap(t[s.slot].index, s.index);
}

void H9TeamPaint_End(void* studiohdr)
{
	studiohdr_t* hdr = (studiohdr_t*)studiohdr;
	if (hdr && !s_swap.empty())
	{
		mstudiotexture_t* t = (mstudiotexture_t*)((byte*)hdr + hdr->textureindex);
		for (size_t i = s_swap.size(); i-- > 0;) // backwards: two places of a skin may share a texture
			t[s_swap[i].slot].index = s_swap[i].index;
	}
	s_swap.clear();
	if (s_ent)
		s_ent->curstate.skin = s_skin;
	s_ent = nullptr;
}
