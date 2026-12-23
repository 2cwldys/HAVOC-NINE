// ---- H9 team select: each side's soldier and emblem (h9_teamsel_v2.h) ---------------------------------------------------------------------------
// The picture of a side's soldier is, in this order:
//   1. the server's own file, gfx/vgui/h9_sides/<picture>.tga (the faction file's "picture"),
//   2. the ready one of that model, gfx/vgui/h9_sides/<model>.tga (the models that ship with the game),
//   3. the model itself, models/player/<model>/<model>.mdl, drawn once on the CPU (h9_mdlpic.h) aiming a rifle, and kept,
//   4. none: the card shows the big sign.
// The emblem is gfx/vgui/h9_sides/emblem_<name>.tga, white on nothing; the painter gives it the side's colour. The names come from the server
// (H9StRadar LOOK); while it says nothing, gfx/vgui/h9_sides/sides.txt has them by the side's tag. So no file and no code has to change for a
// side with another name, colour or model.
//
// One picture is made a call of Pump (a frame) and kept at the size it is shown. Shared by h9_teamsel.cpp and tests\render_teamsel_v2.cpp,
// which say how a file is read and a texture made. Every name is checked: letters, digits, _ and - only, so none leads out of its folder.
#pragma once

#include "h9_mdlpic.h"
#include "h9_teamsel_v2.h"

#include <stdlib.h>
#include <string>
#include <vector>

namespace h9teamsel
{
const char* const PIC_DIR = "gfx/vgui/h9_sides/";

struct Image
{
	int w = 0, h = 0;
	std::vector<uint8_t> p; // RGBA, top row first
};
// A 32-bit .tga, plain or run-length coded, 512 pixels a side at most.
inline bool ReadTga(const std::vector<uint8_t>& f, Image& o)
{
	if (f.size() < 18 || f[1] != 0 || (f[2] != 2 && f[2] != 10) || f[16] != 32)
		return false;
	const int w = f[12] | f[13] << 8, h = f[14] | f[15] << 8;
	if (w < 1 || h < 1 || w > 512 || h > 512)
		return false;
	std::vector<uint8_t> px((size_t)w * h * 4);
	size_t at = 18 + (size_t)f[0], n = 0;
	const size_t end = (size_t)w * h;
	while (n < end)
	{
		size_t run = end;
		bool same = false;
		if (f[2] == 10)
		{
			if (at >= f.size())
				return false;
			same = (f[at] & 0x80) != 0, run = (size_t)(f[at++] & 0x7f) + 1;
		}
		for (size_t i = 0; i < run && n < end; i++, n++)
		{
			if (at + 4 > f.size())
				return false;
			const size_t y = n / w, row = (f[17] & 0x20) ? y : h - 1 - y;
			uint8_t* d = &px[(row * w + n % w) * 4];
			d[0] = f[at + 2], d[1] = f[at + 1], d[2] = f[at], d[3] = f[at + 3];
			if (!same || i + 1 == run)
				at += 4;
		}
	}
	o.w = w, o.h = h, o.p.swap(px);
	return true;
}
// Brought down to W x H, each pixel the mean of what it covers; one that would have to grow stays as it is (the texture is stretched).
inline void ShrinkTo(Image& s, int W, int H)
{
	if (W >= s.w || H >= s.h || W < 1 || H < 1)
		return;
	std::vector<uint8_t> out((size_t)W * H * 4, 0);
	const float sx = (float)s.w / W, sy = (float)s.h / H;
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++)
		{
			const float x0 = x * sx, x1 = x0 + sx, y0 = y * sy, y1 = y0 + sy;
			float c[3] = {}, a = 0, area = 0;
			for (int v = (int)y0; v < s.h && v < y1; v++)
				for (int u = (int)x0; u < s.w && u < x1; u++)
				{
					const float k = (fminf(x1, u + 1.0f) - fmaxf(x0, (float)u)) * (fminf(y1, v + 1.0f) - fmaxf(y0, (float)v));
					const uint8_t* q = &s.p[((size_t)v * s.w + u) * 4];
					for (int i = 0; i < 3; i++)
						c[i] += q[i] * q[3] * k;
					a += q[3] * k, area += k;
				}
			uint8_t* o = &out[((size_t)y * W + x) * 4];
			if (a > 0 && area > 0)
			{
				for (int i = 0; i < 3; i++)
					o[i] = (uint8_t)(c[i] / a + 0.5f);
				o[3] = (uint8_t)(a / area + 0.5f);
			}
		}
	s.p.swap(out);
	s.w = W, s.h = H;
}

class SidePics : public Pictures
{
public:
	typedef bool (*ReadFn)(const char* path, std::vector<uint8_t>& out);
	explicit SidePics(ReadFn read) : m_read(read) {}

	void Clear()
	{
		m_pic.clear();
		m_byTag.clear();
		m_listRead = false;
	}
	// Makes the oldest picture still asked for; true when there was one.
	bool Pump(cmdui::Ui& ui)
	{
		for (Pic& p : m_pic)
			if (!p.done)
			{
				Make(ui, p);
				return true;
			}
		return false;
	}
	// An emblem's texture at this size, made at once; 0 when there is none (the scoreboard's heads).
	int EmblemTexture(cmdui::Ui& ui, const char* emblem, int size)
	{
		if (!Find(KEY_EMBLEM, emblem, "", 0, (float)size, (float)size))
			return 0;
		for (Pic& p : m_pic)
			if (p.kind == KEY_EMBLEM && p.w == size && p.h == size && p.file == emblem)
			{
				if (!p.done)
					Make(ui, p);
				return p.tex;
			}
		return 0;
	}
	// What the server did not say of a side, by its tag (sides.txt: tag, model, emblem a line).
	void ByTag(const char* tag, char* model, size_t modelCap, char* emblem, size_t emblemCap)
	{
		ReadList();
		for (const Row& r : m_byTag)
			if (r.tag == tag)
			{
				if (!model[0])
					snprintf(model, modelCap, "%s", r.model.c_str());
				if (!emblem[0])
					snprintf(emblem, emblemCap, "%s", r.emblem.c_str());
				return;
			}
	}

	State Soldier(const Side& d, int side, float w, float h) override { return Of(Find(KEY_SOLDIER, d.picture, d.model, side & 1, w, h)); }
	State Emblem(const Side& d, float size) override { return Of(Find(KEY_EMBLEM, d.emblem, "", 0, size, size)); }
	void DrawSoldier(cmdui::Ui& ui, const Side& d, int side, float x, float y, float w, float h, cmdui::Rgb c, int a) override
	{
		Quad(ui, Find(KEY_SOLDIER, d.picture, d.model, side & 1, w, h), x, y, c, a);
	}
	void DrawEmblem(cmdui::Ui& ui, const Side& d, float x, float y, float size, cmdui::Rgb c, int a) override
	{
		Quad(ui, Find(KEY_EMBLEM, d.emblem, "", 0, size, size), x, y, c, a);
	}

	// A soldier of this model as the cards show him, w x h; the ready pictures are made with this too (tests\render_teamsel_v2.cpp).
	static bool DrawModel(ReadFn read, const std::string& name, int rifle, int w, int h, std::vector<uint8_t>& rgba)
	{
		static const char* const poses[] = {"aim_twohanded", "ref_aim_mp5", "ref_aim_shotgun"};
		static const char* const rifles[2] = {"models/p_ak47", "models/p_m4"};
		h9mdlpic::Model body, held;
		if (!LoadModel(read, "models/player/" + name + "/" + name, body))
			return false;
		const bool aims = body.Pose(poses, 3, 0.42f);
		const bool armed = aims && LoadModel(read, rifles[rifle & 1], held) && held.HeldBy(body);
		h9mdlpic::View v;
		v.yaw = 66, v.pitch = 2, v.margin = 0.02f, v.upper = 0.62f, v.gain = 1.05f, v.shine = true;
		const int k = w * 2 <= 1024 && h * 2 <= 1024 ? 2 : 1; // drawn larger and brought down: a skin's fine grain comes out smooth
		Image o;
		o.w = w * k, o.h = h * k;
		if (!body.Draw(o.w, o.h, v, o.p, nullptr, armed ? &held : nullptr))
			return false;
		ShrinkTo(o, w, h);
		for (size_t i = 0; i < o.p.size(); i++)
			if (i % 4 != 3)
				o.p[i] = (uint8_t)(255.0f * powf(fminf(1.0f, o.p[i] / 255.0f * 1.1f), 0.8f) + 0.5f); // dark uniforms on a dark card
		rgba.swap(o.p);
		return true;
	}

private:
	enum Kind { KEY_SOLDIER, KEY_EMBLEM };
	struct Pic
	{
		Kind kind = KEY_SOLDIER;
		std::string file, model;
		int rifle = 0, w = 0, h = 0, tex = 0;
		bool done = false;
	};
	struct Row { std::string tag, model, emblem; };
	std::vector<Pic> m_pic;
	std::vector<Row> m_byTag;
	bool m_listRead = false;
	int m_made = 0;
	ReadFn m_read;

	static bool Clean(const std::string& s)
	{
		if (s.empty() || s.size() > 40)
			return false;
		for (char c : s)
			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
				return false;
		return true;
	}
	static bool LoadModel(ReadFn read, const std::string& base, h9mdlpic::Model& m)
	{
		std::vector<uint8_t> file, tex;
		if (!read((base + ".mdl").c_str(), file) || file.empty() || !m.Load(file.data(), file.size()))
			return false;
		if (!m.NeedsTextureFile())
			return true;
		return (read((base + "T.mdl").c_str(), tex) || read((base + "t.mdl").c_str(), tex)) && m.Load(file.data(), file.size(), tex.data(), tex.size());
	}
	void ReadList()
	{
		if (m_listRead)
			return;
		m_listRead = true;
		std::vector<uint8_t> f;
		if (!m_read((std::string(PIC_DIR) + "sides.txt").c_str(), f))
			return;
		Row r;
		std::string word;
		int col = 0;
		bool note = false;
		f.push_back('\n');
		for (uint8_t b : f)
		{
			const char c = (char)b;
			if (c > ' ')
			{
				note = note || (c == '/' && word.empty() && col == 0);
				if (!note && word.size() < 40)
					word += c;
				continue;
			}
			if (!word.empty())
			{
				(col == 0 ? r.tag : (col == 1 ? r.model : r.emblem)) = word;
				word.clear(), col++;
			}
			if (c == '\n')
			{
				if (col >= 3 && m_byTag.size() < 64)
					m_byTag.push_back(r);
				r = Row(), col = 0, note = false;
			}
		}
	}
	static State Of(const Pic* p) { return !p ? NONE : (!p->done ? PENDING : (p->tex ? READY : NONE)); }
	const Pic* Find(Kind kind, const char* file, const char* model, int rifle, float w, float h)
	{
		const int iw = (int)(w + 0.5f), ih = (int)(h + 0.5f);
		if ((!file[0] && !model[0]) || iw < 8 || ih < 8 || iw > 1024 || ih > 1024)
			return nullptr;
		for (const Pic& p : m_pic)
			if (p.kind == kind && p.w == iw && p.h == ih && p.rifle == rifle && p.file == file && p.model == model)
				return &p;
		if (m_pic.size() >= 48)
			return nullptr;
		Pic p;
		p.kind = kind, p.file = file, p.model = model, p.rifle = rifle, p.w = iw, p.h = ih;
		m_pic.push_back(p);
		return &m_pic.back();
	}
	bool FromFile(const std::string& name, int w, int h, Image& o) const
	{
		std::vector<uint8_t> f;
		if (!m_read((PIC_DIR + name + ".tga").c_str(), f) || !ReadTga(f, o))
			return false;
		ShrinkTo(o, w, h);
		return true;
	}
	void Make(cmdui::Ui& ui, Pic& p)
	{
		p.done = true;
		Image o;
		if (p.kind == KEY_EMBLEM)
		{
			if (!Clean(p.file) || !FromFile("emblem_" + p.file, p.w, p.h, o))
				return;
		}
		else if (!(Clean(p.file) && FromFile(p.file, p.w, p.h, o)) && !(Clean(p.model) && FromFile(p.model, p.w, p.h, o)))
		{
			if (!Clean(p.model) || !DrawModel(m_read, p.model, p.rifle, p.w, p.h, o.p))
				return;
			o.w = p.w, o.h = p.h;
		}
		char name[32];
		snprintf(name, sizeof(name), "h9side_%d", m_made++);
		p.tex = ui.G().Upload(name, o.w, o.h, o.p.data());
	}
	static void Quad(cmdui::Ui& ui, const Pic* p, float x, float y, cmdui::Rgb c, int a)
	{
		if (!p || !p->tex)
			return;
		const float x0 = floorf(x + 0.5f), y0 = floorf(y + 0.5f), x1 = x0 + p->w, y1 = y0 + p->h;
		const float at[6][4] = {{x0, y0, 0, 0}, {x1, y0, 1, 0}, {x1, y1, 1, 1}, {x0, y0, 0, 0}, {x1, y1, 1, 1}, {x0, y1, 0, 1}};
		cmdui::Vtx v[6];
		for (int i = 0; i < 6; i++)
			v[i] = {at[i][0], at[i][1], at[i][2], at[i][3], c.r, c.g, c.b, (uint8_t)a};
		ui.G().Tris(p->tex, v, 6, false);
	}
};
} // namespace h9teamsel
// ---- end H9 team select pictures ----------------------------------------------------------------------------------------------------------------
