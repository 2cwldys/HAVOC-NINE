// ---- H9 Strategy: a vehicle's or a building's skin in any team's colour ---------------------------------------------------------------------------
// The models of models/h9/strategy are painted for two sides: each side's texture is the same picture with another paint, pixel for pixel. What the
// two have in common is metal, rust, dirt and damage; what differs is the paint. So a third colour needs no picture: every pixel is taken apart
// into its share of paint and the rest, and put together again with the paint of another team.
//
//     blue = rest + share * BLUE    red = rest + share * RED    ->    share from (blue - red), rest = blue - share * BLUE
//
// Where the two carry different marks (a badge, a number) one of them decides alone. The badges themselves (chevrons, claws) belong to those two
// sides: Marks says where they are, and another team's own emblem takes their place, or the plate stays plain.
//
// Pure: no engine, no files. h9_teampaint.cpp finds the textures and keeps the results; tests\render_teampaint.cpp draws the models with it.
#pragma once

#include <math.h>
#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

namespace h9paint
{
struct Rgb { uint8_t r, g, b; };

// A badge on a texture: its middle and its radius in pixels, quarter turns, and whether it stands mirrored. `painted`: it is the team's paint on a
// light plate or on concrete; else it is white on the team's paint.
struct Badge
{
	float x, y, r;
	int turn;
	bool mirror, painted;
	// Where another team's emblem goes when the old badge's place is too small for one: a place with more room on the same plate (er its radius), or
	// nowhere (er under 0: the plate stays plain). 0: where the badge was.
	float ex = 0, ey = 0, er = 0;
};
// An emblem picture: how much of it covers, n x n, top row first.
struct Emblem
{
	int n = 0;
	std::vector<uint8_t> a;
};

inline float Smooth(float a, float b, float x)
{
	const float t = std::min(1.0f, std::max(0.0f, (x - a) / (b - a)));
	return t * t * (3.0f - 2.0f * t);
}
inline float Lum(const float c[3]) { return c[0] * 0.3f + c[1] * 0.59f + c[2] * 0.11f; }

// A team's colour as paint on steel, as blue 76 155 255 is painted 45 86 147. Yellow and orange stay light, or they would turn olive and brown, and a
// dark colour is lifted until it shows. Steel is grey itself: a grey team is painted nearly black or light, whichever it is closer to.
inline void PaintOf(Rgb team, float out[3])
{
	float c[3] = {(float)team.r, (float)team.g, (float)team.b};
	const float lum = Lum(c);
	for (float& v : c)
		v = lum < 70.0f ? v + (255.0f - v) * (70.0f - lum) / (255.0f - lum) : v;
	const float most = std::max(1.0f, std::max(c[0], std::max(c[1], c[2]))), least = std::min(c[0], std::min(c[1], c[2]));
	float warm = 0.0f;
	if (c[2] < 0.6f * std::max(c[0], c[1]))
		warm = c[0] >= c[1] ? Smooth(0.30f, 0.50f, c[1] / std::max(1.0f, c[0])) : Smooth(0.60f, 0.90f, c[0] / std::max(1.0f, c[1]));
	const float f = 0.57f + 0.27f * warm, grey = 1.0f - Smooth(0.10f, 0.35f, (most - least) / most), end = lum < 100.0f ? 26.0f : 170.0f + 60.0f * (lum - 100.0f) / 155.0f;
	for (int i = 0; i < 3; i++)
		out[i] = c[i] * f * (1.0f - grey) + c[i] / most * end * grey;
}

const float BLUE[2][3] = {{51, 92, 148}, {31, 70, 145}}, RED[2][3] = {{148, 38, 23}, {145, 30, 23}}; // as the vehicles and as the buildings are painted

// blue and red: the two sides' pictures of one texture, RGB or RGBA (`step` bytes a pixel); out: RGBA, the alpha kept from blue (255 without one).
// glow: the texture is drawn full bright (a lamp): it takes the colour itself. False when the two are the same: nothing to paint.
inline bool Repaint(const uint8_t* blue, const uint8_t* red, int step, int w, int h, Rgb team, bool glow, const std::vector<Badge>& badges, const Emblem* emblem, std::vector<uint8_t>& out)
{
	const size_t n = (size_t)w * h;
	// which of the two paints it is
	float d[2][3], dd[2] = {}, miss[2] = {};
	for (int p = 0; p < 2; p++)
		for (int i = 0; i < 3; i++)
			d[p][i] = BLUE[p][i] - RED[p][i], dd[p] += d[p][i] * d[p][i];
	size_t differ = 0;
	auto share = [&](size_t o, int p, float& k) {
		float dot = 0, res = 0, e[3];
		for (int i = 0; i < 3; i++)
			e[i] = (float)blue[o * step + i] - red[o * step + i], dot += e[i] * d[p][i];
		k = std::min(1.4f, std::max(0.0f, dot / dd[p]));
		for (int i = 0; i < 3; i++)
			res += fabsf(e[i] - k * d[p][i]);
		return res;
	};
	for (size_t o = 0; o < n; o++)
	{
		differ += abs(blue[o * step] - red[o * step]) + abs(blue[o * step + 1] - red[o * step + 1]) + abs(blue[o * step + 2] - red[o * step + 2]) > 24;
		float k;
		miss[0] += std::min(60.0f, share(o, 0, k)), miss[1] += std::min(60.0f, share(o, 1, k));
	}
	if (differ == 0)
		return false;
	out.assign(n * 4, 255);
	const float full[3] = {(float)team.r, (float)team.g, (float)team.b};
	if (glow)
	{
		const float top = std::max(1.0f, std::max(full[0], std::max(full[1], full[2])));
		for (size_t o = 0; o < n; o++)
		{
			const uint8_t* s = blue + o * step;
			const float lit = std::max(s[0], std::max(s[1], s[2])) / top;
			for (int i = 0; i < 3; i++)
				out[o * 4 + i] = (uint8_t)std::min(255.0f, full[i] * lit * 0.85f + 0.15f * top * lit);
		}
		return true;
	}
	const int p = miss[1] < miss[0] ? 1 : 0;
	float paint[3];
	PaintOf(team, paint);
	const float lum = Lum(paint), low = std::min(1.0f, 72.0f / std::max(1.0f, lum));
	const bool bright = lum > 128.0f; // white marks do not show on it: they turn dark
	std::vector<float> part(n);
	std::vector<uint8_t> rest(n * 3), coat(n, 0);
	for (size_t o = 0; o < n; o++)
	{
		const uint8_t* s = blue + o * step;
		float k;
		const float bad = Smooth(20.0f, 50.0f, share(o, p, k)), own = std::min(1.4f, std::max(0.0f, ((float)s[2] - s[0]) / (BLUE[p][2] - BLUE[p][0])));
		k = k * (1.0f - bad) + own * bad;
		part[o] = k, coat[o] = k > 0.5f;
		for (int i = 0; i < 3; i++)
			rest[o * 3 + i] = (uint8_t)std::min(255.0f, std::max(0.0f, s[i] - k * BLUE[p][i] + 0.5f));
	}
	// where paint lies within two pixels: marks are only what stands on it
	std::vector<uint8_t> near = coat, was;
	for (int pass = 0; pass < 3; pass++)
	{
		was = near;
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				const size_t o = (size_t)y * w + x;
				near[o] = was[o] || (x && was[o - 1]) || (x + 1 < w && was[o + 1]) || (y && was[o - w]) || (y + 1 < h && was[o + w]);
			}
	}
	auto whiteness = [&](size_t o) {
		const uint8_t* s = blue + o * step;
		const int least = std::min(s[0], std::min(s[1], s[2]));
		return near[o] ? Smooth(95.0f, 185.0f, (float)least) : 0.0f;
	};
	const float ink[2][3] = {{226, 226, 220}, {27, 27, 30}};
	const float* mark = ink[bright ? 1 : 0];
	for (size_t o = 0; o < n; o++)
	{
		const uint8_t* s = blue + o * step;
		if (step == 4)
			out[o * 4 + 3] = s[3];
		const float k = part[o];
		if (k < 0.02f && !bright)
		{
			for (int i = 0; i < 3; i++)
				out[o * 4 + i] = s[i];
			continue;
		}
		// the thin coat on the hull is kept as dark as it was: only its tint changes
		const float e = k * (low + (1.0f - low) * Smooth(0.3f, 0.6f, k)), dark = bright ? whiteness(o) : 0.0f;
		for (int i = 0; i < 3; i++)
			out[o * 4 + i] = (uint8_t)std::min(255.0f, std::max(0.0f, (rest[o * 3 + i] + e * paint[i]) * (1.0f - dark) + mark[i] * dark + 0.5f));
	}
	// the badges: the plate made plain, then the team's own emblem
	for (const Badge& b : badges)
	{
		const int x0 = std::max(0, (int)(b.x - b.r * 1.15f - 1)), x1 = std::min(w - 1, (int)(b.x + b.r * 1.15f + 1)), y0 = std::max(0, (int)(b.y - b.r * 1.15f - 1)), y1 = std::min(h - 1, (int)(b.y + b.r * 1.15f + 1));
		float plate[3] = {}, count = 0, coated[3] = {}, coats = 0;
		auto inside = [&](int x, int y) { return hypotf(x + 0.5f - b.x, y + 0.5f - b.y) < b.r * 1.12f + 0.5f; };
		for (int y = y0; y <= y1; y++)
			for (int x = x0; x <= x1; x++)
			{
				const size_t o = (size_t)y * w + x;
				if (!inside(x, y))
					continue;
				if (part[o] > 0.7f)
				{
					for (int i = 0; i < 3; i++)
						coated[i] += out[o * 4 + i];
					coats++;
				}
				else if (part[o] < 0.12f)
				{
					for (int i = 0; i < 3; i++)
						plate[i] += out[o * 4 + i];
					count++;
				}
			}
		if (!b.painted)
			std::swap(count, coats), std::swap(plate, coated);
		else if (coats < 4)
			continue;
		for (float& v : coated)
			v /= std::max(1.0f, coats);
		const float* put = b.painted ? coated : mark;
		if (count < 4)
			continue; // the plate is shot away
		for (float& v : plate)
			v /= count;
		for (int y = y0; y <= y1; y++)
			for (int x = x0; x <= x1; x++)
			{
				if (!inside(x, y))
					continue;
				const size_t o = (size_t)y * w + x;
				const uint8_t* t = blue + o * step;
				const float white = near[o] ? Smooth(62.0f, 115.0f, (float)std::min(t[0], std::min(t[1], t[2]))) : 0.0f; // the worn edges of the old one too
				uint8_t* q = &out[o * 4];
				const float old = b.painted ? Smooth(0.04f, 0.30f, part[o]) : std::min(1.0f, white * 1.6f);
				for (int i = 0; i < 3 && old > 0.0f; i++)
					q[i] = (uint8_t)(q[i] + (plate[i] - q[i]) * old + 0.5f);
			}
		if (!emblem || emblem->n < 8 || b.er < 0)
			continue;
		const float ex = b.er > 0 ? b.ex : b.x, ey = b.er > 0 ? b.ey : b.y, er = b.er > 0 ? b.er : b.r;
		for (int y = std::max(0, (int)(ey - er)); y <= std::min(h - 1, (int)(ey + er)); y++)
			for (int x = std::max(0, (int)(ex - er)); x <= std::min(w - 1, (int)(ex + er)); x++)
			{
				const size_t o = (size_t)y * w + x;
				const uint8_t* t = blue + o * step;
				const float white = near[o] ? Smooth(62.0f, 115.0f, (float)std::min(t[0], std::min(t[1], t[2]))) : 0.0f;
				uint8_t* q = &out[o * 4];
				if ((!b.painted && part[o] < 0.35f && white < 0.3f))
					continue;
				// how much of the emblem lies on this pixel: 4 x 4 points of it
				float cover = 0;
				for (int k = 0; k < 16; k++)
				{
					float a = (x + (k % 4 + 0.5f) / 4 - ex) / er, c = -(y + (k / 4 + 0.5f) / 4 - ey) / er;
					for (int t = 0; t < (b.turn & 3); t++)
					{
						const float was2 = a;
						a = c, c = -was2;
					}
					if (b.mirror)
						a = -a;
					const int u = (int)((a * 0.5f + 0.5f) * emblem->n), v = (int)((0.5f - c * 0.5f) * emblem->n);
					if (u >= 0 && v >= 0 && u < emblem->n && v < emblem->n)
						cover += emblem->a[(size_t)v * emblem->n + u] / 255.0f / 16;
				}
				for (int i = 0; i < 3; i++)
					q[i] = (uint8_t)(q[i] + (put[i] - q[i]) * cover * 0.92f + 0.5f);
			}
	}
	return true;
}

// ---- which skin a model of models/h9/strategy is in ----
// The kinds of models by their skins: a vehicle has the colour (0 none, 1 and 2 the sides) + 3 x damage, burnt out 9, a tracked one that again for each
// phase of its tracks; a building 3 x side + stage; a wreck burnt out, then the colours; a flag (a beacon, a canopy) the colours alone.
enum Kind { K_NONE = 0, K_VEHICLE, K_BUILDING, K_WRECK, K_FLAG };

struct Layout
{
	int kind = K_NONE, families = 0, refs = 0;
	std::vector<short> skins; // families x refs: the texture of each slot in each skin
	int At(int family, int slot) const { return skins[(size_t)family * refs + slot]; }
};
// Which skin is drawn: whose colour it carries (0 nobody's), the first and the second side's skins of the same damage, the skin to draw while there is
// no paint, and whether the model has a skin of its own for this side.
struct Worn { int side = 0, blue = 0, red = 0, plain = 0; bool own = false; };

inline bool Marked(const char* name, const char* a, const char* b) { return strstr(name, a) != nullptr || strstr(name, b) != nullptr; }

template <class Names> Layout LayoutOf(int families, int refs, const short* skins, Names name)
{
	Layout l;
	l.families = families, l.refs = refs;
	int blue = -1, red = -1;
	if (families == 10 || families == 30)
		l.kind = K_VEHICLE, blue = 1, red = 2;
	else if (families == 9 || families == 12 || families == 15)
		l.kind = K_BUILDING, blue = 3, red = 6;
	else if (families == 4)
		l.kind = K_WRECK, blue = 2, red = 3;
	else if (families == 3 || families == 5)
		l.kind = K_FLAG, blue = 1, red = 2;
	bool a = false, b = false; // a barricade's three skins are its damage: the textures' names say which it is
	for (int i = 0; blue > 0 && i < refs; i++)
		a = a || Marked(name(skins[blue * refs + i]), "_msr", "_blue"), b = b || Marked(name(skins[red * refs + i]), "_ins", "_red");
	if (!a || !b)
		l.kind = K_NONE;
	else
		l.skins.assign(skins, skins + families * refs);
	return l;
}

// `team`: the entity's side, for a skin that says none (a vehicle of side 3 is sent in the unpainted skin).
inline Worn WornOf(const Layout& l, int skin, int team)
{
	Worn w;
	w.plain = skin;
	const int more = team == 3 || team == 4 ? team : 0;
	if (skin < 0)
		return w;
	switch (l.kind)
	{
	case K_VEHICLE:
		if (skin < l.families && skin % 10 != 9)
		{
			const int colour = skin % 10 % 3;
			w.side = colour ? colour : more, w.blue = skin - colour + 1, w.red = w.blue + 1;
		}
		break;
	case K_BUILDING:
		if (skin < 15)
		{
			w.side = skin >= 3 ? skin / 3 : more, w.blue = 3 + skin % 3, w.red = 6 + skin % 3;
			w.own = w.side * 3 + 3 <= l.families;
			w.plain = w.side && w.own ? w.side * 3 + skin % 3 : skin < l.families ? skin : skin % 3;
		}
		break;
	case K_WRECK:
		if (skin >= 1 && skin < 4)
			w.side = skin > 1 ? skin - 1 : more, w.blue = 2, w.red = 3;
		break;
	case K_FLAG:
		if (skin < 5)
		{
			w.side = skin ? skin : more, w.blue = 1, w.red = 2;
			w.own = w.side < l.families;
			w.plain = w.side && w.own ? w.side : skin < l.families ? skin : 0;
		}
		break;
	}
	return w;
}

// ---- a texture out of a model's file ----
// By its name and size; RGBA, a cut-out texture's holes clear. False when the file has no such texture.
inline bool PixelsOf(const std::vector<uint8_t>& f, const char* name, int w, int h, bool holes, std::vector<uint8_t>& out)
{
	auto at = [&](size_t o) { int v = 0; if (o + 4 <= f.size()) memcpy(&v, &f[o], 4); return v; };
	const int n = at(180), first = at(184);
	if (n <= 0 || n > 1024 || first <= 0 || (size_t)first + (size_t)n * 80 > f.size() || w <= 0 || h <= 0 || w > 4096 || h > 4096)
		return false;
	for (int i = 0; i < n; i++)
	{
		const size_t t = (size_t)first + i * 80, c = (size_t)w * h;
		if (0 != strncmp((const char*)&f[t], name, 63) || at(t + 68) != w || at(t + 72) != h)
			continue;
		const int px = at(t + 76);
		if (px <= 0 || (size_t)px + c + 768 > f.size())
			return false;
		const uint8_t *s = &f[px], *pal = s + c;
		out.resize(c * 4);
		for (size_t o = 0; o < c; o++)
			memcpy(&out[o * 4], pal + s[o] * 3, 3), out[o * 4 + 3] = holes && s[o] == 255 ? 0 : 255;
		return true;
	}
	return false;
}
} // namespace h9paint
// ---- end H9 team paint -------------------------------------------------------------------------------------------------------------------------------
