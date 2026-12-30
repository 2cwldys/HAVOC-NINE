// ---- H9 radar of Roleplay and Adventure: what is on it, painted with the UI v2 kit ----------------------------------------------------------
// The octagon round it is Strategy's (h9_radar_v2.h). In it: the map's picture (the caller's, laid with Map()), and one mark each: his squad and his
// faction as arrows, their soldiers as small discs, people he has greeted as light arrows, strangers as grey discs, enemies red, monsters with a fang.
// Somebody on another floor is dimmer, with a small arrow up or down. Pure: no engine in it.
#pragma once

#include "h9_arpradar_calc.h"
#include "h9_radar_v2.h"

namespace h9arpr
{
namespace v2
{
using cmdui::Pt;
using cmdui::Rgb;
using cmdui::Ui;

const Rgb BACK = {14, 10, 24}, SQUAD = {255, 176, 64}, MATE = {92, 190, 255}, KNOWN = {236, 230, 248}, STRANGER = {164, 158, 180}, ENEMY = {240, 72, 60},
		  MONSTER = {214, 84, 226}, SELF = {255, 255, 255};

inline Rgb ColourOf(int kind)
{
	switch (kind)
	{
	case KIND_SQUAD: return SQUAD;
	case KIND_MATE:
	case KIND_SOLDIER: return MATE;
	case KIND_KNOWN: return KNOWN;
	case KIND_ENEMY:
	case KIND_FOE: return ENEMY;
	case KIND_MONSTER: return MONSTER;
	default: return STRANGER;
	}
}

// An arrow pointing `deg` clockwise from up
inline void Arrow(Ui& u, float x, float y, float r, float deg, Rgb c, int a)
{
	const float t = deg * 3.14159265f / 180.0f, s = sinf(t), k = cosf(t);
	auto at = [&](float ax, float ay) { return Pt{x + ax * k - ay * s, y + ax * s + ay * k}; };
	const Pt left[3] = {at(0, -r), at(0, r * 0.45f), at(-r * 0.72f, r * 0.8f)}, right[3] = {at(0, -r), at(r * 0.72f, r * 0.8f), at(0, r * 0.45f)};
	u.Poly(left, 3, c, a);
	u.Poly(right, 3, c, a);
}

inline void Fang(Ui& u, float x, float y, float r, Rgb c, int a)
{
	const Pt p[3] = {{x - r, y - r * 0.8f}, {x + r, y - r * 0.8f}, {x, y + r}};
	u.Poly(p, 3, c, a);
}

// The small arrow of another floor, right of the mark
inline void FloorMark(Ui& u, float x, float y, int floor, Rgb c, int a)
{
	const float w = u.S(4), h = u.S(4.5f) * floor;
	const Pt p[3] = {{x - w, y + h * 0.5f}, {x, y - h * 0.5f}, {x + w, y + h * 0.5f}};
	u.Stroke(p, 3, fmaxf(1.5f, u.S(1.8f)), BACK, a * 3 / 4);
	u.Stroke(p, 3, fmaxf(1.0f, u.S(1.4f)), c, a);
}

inline void Mark(Ui& u, const h9st::View& v, const h9st::RadarBox& b, const Blip& i, float myZ)
{
	float x, y;
	const bool inside = h9st::ToRadar(v, b, i.x, i.y, x, y);
	const bool mine = i.kind == KIND_SQUAD || i.kind == KIND_MATE;
	const int floor = Floor(i.z - myZ);
	const int a = floor ? 135 : 255;
	const Rgb c = ColourOf(i.kind);
	const float dir = h9st::ScreenHeading(v, i.yaw);
	if (!inside)
	{
		if (!mine)
			return;
		// one of his own beyond the rim: at the rim, on his side, pointing out
		const float dx = x - b.cx, dy = y - b.cy, d = sqrtf(dx * dx + dy * dy), k = (b.radius - u.S(9)) / (d > 1 ? d : 1);
		Arrow(u, b.cx + dx * k, b.cy + dy * k, u.S(5.5f), atan2f(dx, -dy) * 57.29578f, BACK, a * 3 / 4);
		Arrow(u, b.cx + dx * k, b.cy + dy * k, u.S(4.5f), atan2f(dx, -dy) * 57.29578f, c, a * 3 / 4);
		return;
	}
	switch (i.kind)
	{
	case KIND_SQUAD:
	case KIND_MATE:
	case KIND_KNOWN:
		Arrow(u, x, y, u.S(9.5f), dir, BACK, a * 3 / 4);
		Arrow(u, x, y, u.S(7.5f), dir, c, a);
		break;
	case KIND_MONSTER:
		Fang(u, x, y, u.S(7), BACK, a * 3 / 4);
		Fang(u, x, y, u.S(5.2f), c, a);
		break;
	default:
	{
		const float r = u.S(i.kind == KIND_SOLDIER || i.kind == KIND_FOE ? 3.0f : 4.2f);
		u.Circle(x, y, r + u.S(1.6f), BACK, a * 3 / 4);
		u.Circle(x, y, r, c, a);
	}
	}
	if (floor)
		FloorMark(u, x + u.S(11), y, floor, c, a);
}

// Before the map's picture: the octagon's ground and the disc. inner is the disc.
inline void Back(Ui& u, const h9st::RadarBox& box, h9st::RadarBox& inner)
{
	h9st::v2::Back(u, box);
	inner = box;
	inner.radius = h9st::v2::InnerRadius(u, box);
	u.Circle((float)inner.cx, (float)inner.cy, (float)inner.radius, BACK, 235);
}

// While the mouse is free: the corner that changes the size, three strokes beside the octagon's slope; held: it is taken hold of
inline void SizeCorner(Ui& u, const h9st::RadarBox& box, bool held)
{
	const float x = (float)(box.cx + box.radius) - 2, y = (float)(box.cy + box.radius) - 2, step = fmaxf(6.0f, u.S(8));
	for (int i = 1; i <= 3; i++)
	{
		const Pt p[2] = {{x - step * i, y}, {x, y - step * i}};
		u.Stroke(p, 2, fmaxf(2.5f, u.S(4)), BACK, 200);
		u.Stroke(p, 2, fmaxf(1.5f, u.S(2)), held ? SELF : cmdui::ORANGE, 255);
	}
}

// After it: everybody, the player in the middle, the frame.
inline void Front(Ui& u, const h9st::RadarBox& box, const h9st::RadarBox& inner, const h9st::View& v, const Feed& f, float myZ)
{
	u.Arc((float)inner.cx, (float)inner.cy, inner.radius * 0.5f, 0, 360, u.Hair(), cmdui::EDGE, 70);
	// those that matter most are drawn last: the feed's kinds are in that order from its end
	static const int order[KINDS] = {KIND_STRANGER, KIND_SOLDIER, KIND_FOE, KIND_KNOWN, KIND_MONSTER, KIND_ENEMY, KIND_MATE, KIND_SQUAD};
	for (int k : order)
		for (int i = 0; i < f.n; i++)
			if (f.blips[i].kind == k)
				Mark(u, v, inner, f.blips[i], myZ);
	const float dir = h9st::ScreenHeading(v, v.yaw);
	Arrow(u, (float)inner.cx, (float)inner.cy, u.S(11), dir, BACK, 220);
	Arrow(u, (float)inner.cx, (float)inner.cy, u.S(8.5f), dir, SELF, 255);
	h9st::v2::Front(u, box, inner.radius, h9st::NorthAngle(v), 0);
}
} // namespace v2
} // namespace h9arpr
