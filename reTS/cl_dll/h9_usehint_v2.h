// ---- H9 "Press E to use" beside the crosshair in the new look ------------------------------------------------------------------------------
// One small plate to the right of the crosshair: "Press", the key as a cap, "to use"; or a lock and "Locked". Pure: no engine in it (tests\render_usehint_v2.cpp).
#pragma once

#include "h9_arpkit_v2.h"
#include "h9_usehint_calc.h"

namespace h9usehint
{
struct Box
{
	float x = 0, y = 0, w = 0, h = 0;
};

// key: its name in capitals, "" for one that is not bound ("USE" is drawn). Returns the plate's place.
inline Box Draw(cmdui::Ui& u, const Said& s, const char* key, float alpha)
{
	using namespace cmdui;
	Box b;
	const int sw = u.G().Width(), sh = u.G().Height();
	arpkit::ArpKit kit(u);
	u.Fade(alpha);
	const float px = kit.P(18, 13), kp = kit.P(15, 11), pad = u.S(10), gap = u.S(7);
	const bool locked = s.state == LOCKED;
	const char* cap = key[0] ? key : "USE";
	const float capW = fmaxf(u.S(24), u.TextW(cap, F_MONO, kp) + u.S(12));
	const float pressW = (float)u.TextW("Press", F_BODY, px);
	char words[WORDS];
	const float room = sw * 0.5f - u.S(60) - (locked ? u.S(30) : pressW + capW + pad * 2 + gap * 2);
	u.Fit(words, sizeof(words), s.words, F_BODY_BOLD, px, room);
	const float wordsW = (float)u.TextW(words, F_BODY_BOLD, px);
	b.h = u.S(34);
	b.w = pad * 2 + wordsW + (locked ? u.S(18) + gap : pressW + gap + capW + gap);
	b.x = floorf(sw * 0.5f + u.S(38));
	b.y = floorf(sh * 0.5f - b.h * 0.5f);
	kit.Plate(b.x, b.y, b.w, b.h, u.Ground(178));
	u.Rect(b.x, b.y + u.S(6), u.S(2), b.h - u.S(12), locked ? WARN : PURPLE, 255);
	const float cy = b.y + b.h * 0.5f;
	float x = b.x + pad;
	if (locked)
	{
		// a small padlock
		const float lw = u.S(12), lh = u.S(9), lx = x + u.S(2), ly = cy - u.S(1);
		const float in = floorf(lw * 0.2f), t = floorf(fmaxf(1, u.S(2))), bow = floorf(lh * 0.7f);
		u.Rect(lx + in, ly - bow, lw - in * 2, t, WARN, 255);
		u.Rect(lx + in, ly - bow, t, bow, WARN, 255);
		u.Rect(lx + lw - in - t, ly - bow, t, bow, WARN, 255);
		u.Rect(lx, ly, lw, lh, WARN, 255);
		x += u.S(18) + gap;
		u.Text(x, cy, words, F_BODY_BOLD, px, WARN, 255, AL_LEFT, 0, true, true);
		u.Fade(1);
		return b;
	}
	u.Text(x, cy, "Press", F_BODY, px, MUTED, 255, AL_LEFT, 0, true, true);
	x += pressW + gap;
	kit.Keycap(x, cy - u.S(12), cap, 24, ST_NORMAL, kp);
	x += capW + gap;
	u.Text(x, cy, words, F_BODY_BOLD, px, TEXT, 255, AL_LEFT, 0, true, true);
	u.Fade(1);
	return b;
}
} // namespace h9usehint
