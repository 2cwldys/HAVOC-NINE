// ---- H9 Strategy: the name plates over the side's own people and vehicles, and the commander's star (cl_h9_st_plates) ------------------------
// A plate as in the preview ui_v2\01_hud_on_foot: the name on a small dark slab with the side's colour at its left and a bar of his health under
// it; a vehicle's says what it is and who drives it. The one under the crosshair is the full plate: his class, or who sits in the vehicle.
// The side's commander has a general's star over his head, in the side's colour (centred over his plate, over the vehicle's while he sits in one; without a plate over the head or the roof).
//
// What is shown, how clear and which of a crowd: here. Where they stand and what stands before them: h9_stplates.cpp.
// Pure, as h9_cmdui.h: tests\render_stplates.cpp draws it, tests\stplates_test.cpp checks it.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"

namespace h9plate
{
const int MAX_SHOWN = 8;            // plates at once, the nearest first (the one under the crosshair always)
const float MAN_NEAR = 700.0f;      // a man's plate is whole up to here
const float MAN_FAR = 1800.0f;      // and gone here
const float CAR_NEAR = 1400.0f;     // a vehicle's
const float CAR_FAR = 3200.0f;
const float STAR_NEAR = 2500.0f;    // the commander's star is looked for from farther
const float STAR_FAR = 6000.0f;
const float STAR_FOOT = 44.0f / 48.0f; // the picture's star ends this far down
const float FOG_GONE = 0.82f;       // so much haze before him and nothing is told of him: he cannot be made out himself
const float FOG_FROM = 0.45f;       // from here the plate thins
const float FADE_IN = 0.18f, FADE_OUT = 0.30f; // seconds

struct Item
{
	int id;          // the entity
	bool car;
	bool aimed;      // under the crosshair: the full plate
	bool star;       // the side's commander (a vehicle: he sits in it)
	bool plate;      // his name is told (false: the star alone)
	int side;        // 1, 2
	float dist;      // units from the eye
	float x, y;      // on the screen: over his head
	float clear;     // 0-1: how much of him is seen (walls, eased by Ease)
	float fog;       // 0-1: how much haze is before him
	int health;      // 1-100, 0 not told
	char name[64];
	char sub[128];   // the full plate's second line
	// worked out by Pick
	float alpha, starAlpha;
	float px, py, pw, ph; // the plate's box
};

inline float Fall(float d, float n, float f) { return d <= n ? 1.0f : (d >= f ? 0.0f : 1.0f - (d - n) / (f - n)); }
inline float FogClear(float fog) { return Fall(fog, FOG_FROM, FOG_GONE); }
inline float FogAt(float dist, float start, float end)
{
	const float f = end > start ? (dist - start) / (end - start) : 0.0f;
	return f < 0 ? 0 : (f > 1 ? 1 : f);
}
inline float PlateAlpha(const Item& i)
{
	if (!i.plate)
		return 0.0f;
	const float d = i.aimed ? (i.dist < (i.car ? CAR_FAR : MAN_FAR) * 1.5f ? 1.0f : 0.0f) : (i.car ? Fall(i.dist, CAR_NEAR, CAR_FAR) : Fall(i.dist, MAN_NEAR, MAN_FAR));
	return d * FogClear(i.fog) * i.clear;
}
inline float StarAlpha(const Item& i) { return i.star ? Fall(i.dist, STAR_NEAR, STAR_FAR) * FogClear(i.fog) * i.clear : 0.0f; }

// How much of him is seen goes to 1 or 0 in a moment, not at once
inline float Ease(float have, bool seen, float dt)
{
	const float v = have + (seen ? dt / FADE_IN : -dt / FADE_OUT);
	return v < 0 ? 0 : (v > 1 ? 1 : v);
}

inline cmdui::Rgb HealthCol(int h) { return h >= 60 ? cmdui::GOOD : (h >= 30 ? cmdui::WARN : cmdui::BAD); }

inline void Upper(char* s)
{
	for (; *s; s++)
		if (*s >= 'a' && *s <= 'z')
			*s -= 32;
}

struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	explicit Painter(cmdui::Ui& u) : ui(u), kit(u) {}

	static float NamePx(const Item& i) { return i.aimed ? 21.0f : 19.0f; }
	void Measure(Item& i)
	{
		char t[64];
		ui.Fit(t, sizeof(t), i.name, cmdui::F_BODY, NamePx(i), ui.S(i.car ? 300 : 220));
		snprintf(i.name, sizeof(i.name), "%s", t);
		float w = (float)ui.TextW(i.name, cmdui::F_BODY, NamePx(i));
		if (i.aimed && i.sub[0])
		{
			char u[128];
			ui.Fit(u, sizeof(u), i.sub, cmdui::F_BODY_MED, 16, ui.S(420));
			snprintf(i.sub, sizeof(i.sub), "%s", u);
			w = fmaxf(w, (float)ui.TextW(i.sub, cmdui::F_BODY_MED, 16));
		}
		i.pw = floorf(fmaxf(w, ui.S(56)) + ui.S(20));
		i.ph = floorf(ui.S(i.aimed && i.sub[0] ? 52 : 32));
		i.px = floorf(i.x - i.pw / 2);
		i.py = floorf(i.y - i.ph);
	}

	// Which of them show, the one aimed at first, then the nearest; one that would lie on another's plate is left out.
	int Pick(Item* it, int n, int* shown)
	{
		int order[256], m = 0;
		n = n > 256 ? 256 : n;
		for (int i = 0; i < n; i++)
		{
			it[i].alpha = PlateAlpha(it[i]);
			it[i].starAlpha = StarAlpha(it[i]);
			if (it[i].alpha < 0.04f)
				continue;
			int k = m++;
			for (; k > 0; k--)
			{
				const Item& o = it[order[k - 1]];
				if (o.aimed != it[i].aimed ? o.aimed : o.dist <= it[i].dist)
					break;
				order[k] = order[k - 1];
			}
			order[k] = i;
		}
		int got = 0;
		for (int k = 0; k < m; k++)
		{
			Item& a = it[order[k]];
			bool free = got < MAX_SHOWN;
			if (free)
				Measure(a);
			const float gap = ui.S(2);
			for (int j = 0; free && j < got; j++)
			{
				const Item& b = it[shown[j]];
				free = a.px > b.px + b.pw + gap || b.px > a.px + a.pw + gap || a.py > b.py + b.ph + gap || b.py > a.py + a.ph + gap;
			}
			if (free)
				shown[got++] = order[k];
			else
				a.alpha = 0;
		}
		return got;
	}

	void Plate(const Item& i)
	{
		const int a = (int)(255 * i.alpha);
		const cmdui::Rgb side = cmdui::SideCol(i.side);
		kit.Slab(i.px, i.py, i.pw, i.ph, 6, cmdui::BG, a * 205 / 255);
		ui.Rect(i.px, i.py + ui.S(6), fmaxf(2, ui.S(2)), i.ph - ui.S(6), side, a);
		ui.Text(i.px + ui.S(10), i.py + ui.S(13), i.name, cmdui::F_BODY, NamePx(i), cmdui::TEXT, a, cmdui::AL_LEFT, 0, true, true);
		if (i.aimed && i.sub[0])
			ui.Text(i.px + ui.S(10), i.py + ui.S(33), i.sub, cmdui::F_BODY_MED, 16, cmdui::Mix(cmdui::MUTED, cmdui::TEXT, 0.4f), a, cmdui::AL_LEFT, 0, true, true);
		if (i.health > 0)
			kit.SegBar(i.px + ui.S(10), i.py + i.ph - ui.S(8), i.pw - ui.S(20), ui.S(3), i.health / 100.0f, HealthCol(i.health), cmdui::LINE, 3, 1, a);
	}

	// The star stands right over the plate, or over the head where no plate shows. The artist's picture, 48 px near and 24 far or on a small
	// screen, never scaled but by whole numbers; without its files the star the kit draws.
	void Star(const Item& i)
	{
		const cmdui::Rgb side = cmdui::SideCol(i.side);
		const int a = (int)(255 * i.starAlpha);
		const float r = ui.S(i.dist < 600 ? 15.0f : (i.dist > 3000 ? 9.0f : 15.0f - 6.0f * (i.dist - 600) / 2400)), foot = (i.alpha > 0 ? i.py : i.y) - ui.S(4);
		const bool big = r >= 12.5f;
		const int px = big ? 48 : 24, times = big && r >= 25.0f ? (int)(r / 12.5f) / 2 + 1 : 1;
		const float side_ = (float)(px * times);
		if (!ui.Picture(big ? "gfx/h9/strategy/commander_star_48.tga" : "gfx/h9/strategy/commander_star_24.tga", i.x - side_ / 2, foot - side_ * STAR_FOOT, times, side, a))
			kit.Star(i.x, foot - r * 1.15f, r, side, a);
	}

	// Those past the plates (the star of a commander whose plate gave way still shows), far ones first
	void Draw(Item* it, int n)
	{
		int shown[MAX_SHOWN];
		const int got = Pick(it, n, shown);
		for (int k = got - 1; k >= 0; k--)
			Plate(it[shown[k]]);
		for (int i = 0; i < n; i++)
		{
			if (it[i].starAlpha < 0.04f)
				continue;
			Star(it[i]);
		}
	}
};
} // namespace h9plate
