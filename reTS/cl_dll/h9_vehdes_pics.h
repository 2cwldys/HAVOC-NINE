// ---- H9 vehicle designer: its pictures (h9_mdlpic.h draws them on the CPU, this keeps them) ------------------------------------------------------
// One picture is made a call of Pump (a frame), so the window opens at once and its models come in; each is kept at the size it is shown.
// Shared by h9_vehdes.cpp and tests\render_vehdes_v2.cpp, which say how a file is read and a texture made.
#pragma once

#include "h9_mdlpic.h"
#include "h9_vehdes_v2.h"
#include "../dlls/h9_vehicle_calc.h" // MountOf: where a slot's weapon stands on the vehicle

#include <string>
#include <vector>

namespace h9vehdes
{
typedef bool (*ReadFn)(const char* path, std::vector<uint8_t>& out);
typedef int (*UploadFn)(cmdui::Ui& ui, const char* name, int w, int h, const uint8_t* rgba);

class PicSet : public Pictures
{
public:
	PicSet(ReadFn read, UploadFn upload) : m_read(read), m_upload(upload) {}

	void Clear()
	{
		m_pic.clear();
	}
	// Makes the oldest picture still asked for; true when it made one (or found it cannot be made).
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

	bool Draw(cmdui::Ui& ui, const char* model, PicView view, float x, float y, float w, float h, bool dim, bool bottom) override
	{
		const Pic* p = Find(model, view, w, h);
		if (!p || !p->tex)
			return false;
		const float dy = bottom ? (1.0f - p->low) * p->h : 0.0f;
		const float x0 = floorf(x), y0 = floorf(y + dy), x1 = x0 + p->w, y1 = y0 + p->h;
		const uint8_t c = dim ? 90 : 255;
		const uint8_t a = dim ? 150 : 255;
		cmdui::Vtx v[6];
		const float at[6][4] = {{x0, y0, 0, 0}, {x1, y0, 1, 0}, {x1, y1, 1, 1}, {x0, y0, 0, 0}, {x1, y1, 1, 1}, {x0, y1, 0, 1}};
		for (int i = 0; i < 6; i++)
		{
			v[i].x = at[i][0], v[i].y = at[i][1], v[i].u = at[i][2], v[i].v = at[i][3];
			v[i].r = v[i].g = v[i].b = c;
			v[i].a = a;
		}
		ui.G().Tris(p->tex, v, 6, false);
		return true;
	}

	int Seats(int type, unsigned& armed) override
	{
		armed = 0;
		if (type <= h9veh::TYPE_NONE || type >= h9veh::TYPE_COUNT)
			return 0;
		const h9veh::Type& t = h9veh::TypeOf(type);
		const int n = h9veh::KeySeats(t) < 8 ? h9veh::KeySeats(t) : 8;
		for (int i = 0; i < n; i++)
			if (t.seats[i].turret || t.seats[i].weapon >= 0)
				armed |= 1u << i;
		return n;
	}

	bool Anchor(int type, int slot, const char* model, float x, float y, float w, float h, float& ax, float& ay) override
	{
		h9veh::Mount m;
		const Pic* p = Find(model, PIC_SIDE, w, h);
		if (!p || !p->tex || !h9veh::MountOf(type, slot, m))
			return false;
		const float at[3] = {m.muzzle.x, m.muzzle.y, m.muzzle.z};
		float u, v;
		p->map.Point(at, u, v);
		u = u < 0.02f ? 0.02f : (u > 0.98f ? 0.98f : u);
		ax = floorf(x) + u * p->w, ay = floorf(y + (1.0f - p->low) * p->h) + v * p->h;
		return true;
	}

private:
	struct Pic
	{
		std::string model;
		PicView view = PIC_SMALL;
		int w = 0, h = 0, tex = 0;
		bool done = false;
		float low = 1.0f; // the lowest drawn row, of the height
		h9mdlpic::Map map;
	};
	std::vector<Pic> m_pic;
	ReadFn m_read;
	UploadFn m_upload;
	int m_made = 0;

	// A model the server names: only a studio model under models/, never a way out of the game's folders.
	static bool Allowed(const std::string& s)
	{
		return s.size() > 11 && 0 == s.compare(0, 7, "models/") && 0 == s.compare(s.size() - 4, 4, ".mdl") && s.find("..") == std::string::npos &&
			s.find('\\') == std::string::npos && s.find(':') == std::string::npos;
	}
	const Pic* Find(const char* model, PicView view, float w, float h)
	{
		const int iw = (int)(w + 0.5f), ih = (int)(h + 0.5f);
		if (!model || !model[0] || iw < 8 || ih < 8 || iw > 1024 || ih > 1024)
			return nullptr;
		for (const Pic& p : m_pic)
			if (p.view == view && p.w == iw && p.h == ih && p.model == model)
				return &p;
		if (m_pic.size() >= 96)
			return nullptr;
		Pic p;
		p.model = model, p.view = view, p.w = iw, p.h = ih;
		m_pic.push_back(p);
		return &m_pic.back();
	}
	void Make(cmdui::Ui& ui, Pic& p)
	{
		p.done = true;
		std::vector<uint8_t> file, tex, rgba;
		if (!Allowed(p.model) || !m_read(p.model.c_str(), file) || file.empty())
			return;
		h9mdlpic::Model m;
		if (!m.Load(file.data(), file.size()))
			return;
		if (m.NeedsTextureFile())
		{
			const std::string t = p.model.substr(0, p.model.size() - 4) + "t.mdl";
			if (!m_read(t.c_str(), tex) || !m.Load(file.data(), file.size(), tex.data(), tex.size()))
				return;
		}
		h9mdlpic::View v;
		if (p.view == PIC_SMALL)
			v.yaw = 35, v.pitch = 14;
		if (!m.Draw(p.w, p.h, v, rgba, &p.map))
			return;
		for (int y = p.h - 1; y >= 0; y--)
		{
			bool any = false;
			for (int x = 0; x < p.w && !any; x++)
				any = rgba[((size_t)y * p.w + x) * 4 + 3] > 40;
			if (any)
			{
				p.low = (float)(y + 1) / p.h;
				break;
			}
		}
		char name[32];
		snprintf(name, sizeof(name), "h9vehdes_%d", m_made++);
		p.tex = m_upload(ui, name, p.w, p.h, rgba.data());
	}
};
} // namespace h9vehdes
// ---- end H9 vehicle designer pictures ------------------------------------------------------------------------------------------------------------
