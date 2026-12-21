// ---- H9 Command UI: the line icons -----------------------------------------------------------------------------------------------------
// Strategy's icon set (own work): each icon is drawn on a 24-unit grid with 2-unit strokes, as polylines, circles, arcs and dots, so it is
// crisp at any size (h9_cmdui.h's Ui::Icon strokes them; no texture). The names are the ones the painters use and the mockups show
// (export-weapons\strategy\previews\ui_v2\00_design_system_1920x1080.png).
#pragma once

namespace cmdui
{
// One drawing step. L: a polyline of n points (close: back to the first); C: a circle; D: a filled dot; R: a rectangle; A: an arc from a0 to
// a1 degrees (0 east, clockwise); E: an ellipse rx ry rotated rot degrees; H: a hexagon.
enum IconOp
{
	IO_END = 0,
	IO_L,
	IO_LC,
	IO_C,
	IO_D,
	IO_R,
	IO_A,
	IO_E,
	IO_H
};
struct IconStep
{
	int op;
	float v[20]; // L/LC: n, then x y pairs (at most 9 points); C/D: cx cy r; R: x y w h; A: cx cy r a0 a1; E: cx cy rx ry rot; H: cx cy r
};
struct IconDef
{
	const char* name;
	IconStep steps[10];
};

#define CI_L2(a, b, c, d) {IO_L, {2, a, b, c, d}}
#define CI_L3(a, b, c, d, e, f) {IO_L, {3, a, b, c, d, e, f}}
#define CI_L4(a, b, c, d, e, f, g, h) {IO_L, {4, a, b, c, d, e, f, g, h}}
#define CI_C(x, y, r) {IO_C, {x, y, r}}
#define CI_D(x, y, r) {IO_D, {x, y, r}}
#define CI_R(x, y, w, h) {IO_R, {x, y, w, h}}
#define CI_A(x, y, r, a0, a1) {IO_A, {x, y, r, a0, a1}}

static const IconDef kIcons[] = {
	{"map", {{IO_LC, {8, 3, 6, 9, 4, 15, 6, 21, 4, 21, 18, 15, 20, 9, 18, 3, 20}}, CI_L2(9, 4, 9, 18), CI_L2(15, 6, 15, 20)}},
	{"loadout", {CI_L3(2, 11, 20, 11, 22, 9), CI_L4(2, 11, 2, 15, 7, 13, 10, 13), CI_L4(12, 11, 11, 17, 14, 17, 15, 11), CI_L2(13, 8, 18, 8)}},
	{"spawn", {CI_L2(12, 3, 12, 14), CI_L3(7, 10, 12, 15, 17, 10), CI_L2(4, 20, 20, 20), CI_L2(7, 17, 17, 17)}},
	{"team", {CI_C(8, 8, 3), CI_C(16, 8, 3), CI_L4(2, 20, 3, 15, 8, 13, 11, 14), {IO_L, {5, 22, 20, 21, 15, 16, 13, 12, 15, 11, 20}}}},
	{"build", {CI_L3(5, 21, 5, 4, 21, 4), CI_L2(5, 9, 10, 4), CI_L2(17, 4, 17, 10), CI_L4(15, 10, 19, 10, 19, 13, 17, 14), CI_L2(2, 21, 10, 21)}},
	{"vehicles", {{IO_LC, {4, 2, 15, 4, 19, 20, 19, 22, 15}}, CI_L4(6, 15, 7, 11, 15, 11, 16, 15), CI_L2(15, 12, 22, 9)}},
	{"research", {CI_L2(8, 3, 16, 3), {IO_L, {8, 10, 3, 10, 9, 4, 19, 5, 21, 19, 21, 20, 19, 14, 9, 14, 3}}, CI_L2(7, 15, 17, 15)}},
	{"units", {CI_L3(5, 4, 12, 9, 19, 4), CI_L3(5, 10, 12, 15, 19, 10), CI_L3(5, 16, 12, 21, 19, 16)}},
	{"raze", {CI_L2(3, 9, 21, 9), CI_L4(5, 9, 5, 21, 19, 21, 19, 9), CI_L4(12, 9, 10, 13, 14, 15, 11, 21), CI_L3(9, 5, 12, 2, 15, 5)}},
	{"credits", {{IO_H, {12, 12, 9.5f}}, CI_A(12, 12, 4.5f, 40, 320), CI_L2(12, 5.5f, 12, 18.5f)}},
	{"zone", {CI_L2(6, 21, 6, 3), {IO_LC, {3, 6, 4, 19, 7.5f, 6, 11}}}},
	{"refinery", {CI_L2(3, 21, 21, 21), CI_R(4, 11, 8, 10), CI_R(14, 5, 6, 16), CI_L2(12, 15, 14, 15), CI_L2(17, 2, 17, 5)}},
	{"barracks", {{IO_LC, {5, 3, 21, 3, 11, 12, 5, 21, 11, 21, 21}}, CI_R(10, 15, 4, 6)}},
	{"armory", {{IO_LC, {6, 12, 3, 20, 6, 20, 12, 12, 21, 4, 12, 4, 6}}, CI_L2(12, 7, 12, 16), CI_L2(8, 11, 16, 11)}},
	{"lab", {CI_C(12, 12, 3), {IO_E, {12, 12, 9.5f, 4, 30}}, {IO_E, {12, 12, 9.5f, 4, 150}}, {IO_E, {12, 12, 9.5f, 4, 90}}}},
	{"factory", {{IO_LC, {7, 3, 21, 3, 11, 8, 7, 8, 11, 13, 7, 13, 11, 21, 11}}, CI_L4(21, 11, 21, 21, 3, 21, 3, 21), CI_L3(18, 11, 18, 3, 21, 3), CI_R(7, 15, 4, 6), CI_R(13, 15, 4, 6)}},
	{"depot", {CI_L2(5, 19, 14, 10), CI_A(16.5f, 7.5f, 4.2f, 170, 460), CI_L2(3.5f, 17.5f, 6.5f, 20.5f)}},
	{"tower", {CI_L4(8, 21, 10, 10, 14, 10, 16, 21), CI_R(7, 5, 10, 5), CI_L2(17, 7.5f, 22, 7.5f), CI_L2(9, 16, 15, 16)}},
	{"barricade", {CI_L2(4, 20, 16, 6), CI_L2(8, 6, 20, 20), CI_L2(3, 13, 21, 13)}},
	{"truck", {CI_R(2, 9, 12, 8), {IO_L, {5, 14, 11, 18, 11, 21, 14, 21, 17, 14, 17}}, CI_C(6, 19, 2), CI_C(17, 19, 2), CI_L2(5, 9, 5, 4)}},
	{"soldier", {CI_C(12, 6, 3), CI_L4(6, 21, 7, 13, 17, 13, 18, 21), CI_L2(9, 10.5f, 15, 10.5f)}},
	{"attack", {CI_C(12, 12, 7), CI_L2(12, 2, 12, 7), CI_L2(12, 17, 12, 22), CI_L2(2, 12, 7, 12), CI_L2(17, 12, 22, 12), CI_D(12, 12, 1.6f)}},
	{"defend", {{IO_LC, {6, 12, 3, 20, 6, 20, 12, 12, 21, 4, 12, 4, 6}}, CI_L3(8, 12, 11, 15, 16, 9)}},
	{"move", {CI_L2(4, 12, 19, 12), CI_L3(14, 7, 19, 12, 14, 17), CI_L2(4, 7, 4, 17)}},
	{"follow", {CI_L3(3, 7, 9, 12, 3, 17), CI_L3(10, 7, 16, 12, 10, 17), CI_L3(17, 7, 23, 12, 17, 17)}},
	{"hold", {CI_R(5, 5, 14, 14), CI_L2(10, 9, 10, 15), CI_L2(14, 9, 14, 15)}},
	{"release", {CI_A(12, 12, 8, 300, 600), CI_L2(12, 2, 12, 11)}},
	{"alert", {{IO_LC, {3, 12, 3, 22, 20, 2, 20}}, CI_L2(12, 9, 12, 14), CI_D(12, 17, 1.4f)}},
	{"medic", {CI_R(3, 3, 18, 18), CI_L2(12, 7, 12, 17), CI_L2(7, 12, 17, 12)}},
	{"repair", {CI_L2(5, 19, 14, 10), CI_A(16.5f, 7.5f, 4.2f, 170, 460)}},
	{"lock", {CI_R(5, 11, 14, 10), CI_A(12, 11, 4.5f, 180, 360), CI_L2(7.5f, 11, 7.5f, 9), CI_L2(16.5f, 11, 16.5f, 9), CI_D(12, 16, 1.4f)}},
	{"check", {CI_L3(4, 12, 10, 18, 20, 6)}},
	{"close", {CI_L2(5, 5, 19, 19), CI_L2(19, 5, 5, 19)}},
	{"chev", {CI_L3(9, 5, 16, 12, 9, 19)}},
	{"chat", {{IO_LC, {7, 3, 4, 21, 4, 21, 16, 11, 16, 6, 20, 6, 16, 3, 16}}, CI_L2(7, 9, 17, 9), CI_L2(7, 12, 14, 12)}},
	{"clock", {CI_C(12, 12, 9), CI_L3(12, 6, 12, 12, 16, 14)}},
	{"skull", {{IO_LC, {7, 5, 13, 5, 8, 8, 4, 16, 4, 19, 8, 19, 13, 16, 16}}, CI_L4(16, 16, 16, 20, 8, 20, 8, 16), CI_L2(5, 13, 8, 16), CI_D(9, 11, 1.8f), CI_D(15, 11, 1.8f)}},
	{"rifle", {CI_L3(1, 10, 19, 10, 23, 9), CI_L4(1, 10, 1, 14, 6, 12, 9, 12), CI_L4(11, 10, 10, 15, 13, 15, 14, 10)}},
	{"shell", {{IO_LC, {5, 12, 2, 16, 7, 16, 20, 8, 20, 8, 7}}, CI_L2(8, 16, 16, 16)}},
	{"blast", {{IO_LC, {6, 12, 2, 14, 8, 21, 6, 16, 11, 22, 16, 15, 15}}, {IO_L, {7, 15, 15, 12, 22, 10, 15, 3, 17, 8, 11, 2, 6, 10, 8, 12, 2}}}},
	{"radio", {CI_R(6, 9, 12, 12), CI_L2(9, 9, 9, 3), CI_C(12, 15, 2.5f), CI_A(9, 3, 3, 270, 360)}},
	{"power", {{IO_LC, {6, 13, 2, 6, 13, 12, 13, 10, 22, 18, 10, 12, 10}}}},
	{"eye", {{IO_LC, {7, 2, 12, 7, 7, 12, 5.5f, 17, 7, 22, 12, 17, 17, 12, 18.5f}}, CI_L2(12, 18.5f, 7, 17), CI_L2(7, 17, 2, 12), CI_C(12, 12, 3)}},
	{"mark", {{IO_LC, {7, 12, 21, 5, 11, 5, 7, 8, 3, 16, 3, 19, 7, 19, 11}}, CI_C(12, 8.5f, 2.5f)}},
	{"ping", {CI_C(12, 12, 2.5f), CI_A(12, 12, 7, 200, 340), CI_A(12, 12, 7, 20, 160), CI_A(12, 12, 11, 210, 330), CI_A(12, 12, 11, 30, 150)}},
	{"strike", {CI_L2(12, 2, 12, 13), CI_L3(8, 9, 12, 13, 16, 9), {IO_E, {12, 18, 8, 3, 0}}, CI_L2(4, 18, 7, 18), CI_L2(17, 18, 20, 18)}},
	{"seat", {CI_L4(7, 3, 7, 15, 18, 15, 18, 21), CI_L2(7, 15, 5, 21), CI_L2(10, 11, 17, 11)}},
	{"gunner", {CI_C(12, 12, 4), CI_L2(12, 2, 12, 6), CI_L2(12, 18, 12, 22), CI_L2(2, 12, 6, 12), CI_L2(18, 12, 22, 12)}},
	{"mouse", {CI_R(6, 2, 12, 20), CI_L2(12, 2, 12, 9), CI_L2(6, 9, 18, 9)}},
	{"key", {CI_R(3, 6, 18, 12), CI_L2(7, 10, 9, 10), CI_L2(11, 10, 13, 10), CI_L2(15, 10, 17, 10), CI_L2(8, 14, 16, 14)}},
	{"upgrade", {CI_L3(5, 13, 12, 6, 19, 13), CI_L3(5, 19, 12, 12, 19, 19)}},
	{"hq", {{IO_LC, {5, 3, 21, 3, 10, 12, 4, 21, 10, 21, 21}}, CI_L2(12, 4, 12, 1), CI_L3(12, 1, 16, 2.5f, 12, 4), CI_R(8, 13, 8, 8)}},
	{"info", {CI_C(12, 12, 9), CI_L2(12, 11, 12, 17), CI_D(12, 7.5f, 1.4f)}},
	{"skip", {CI_L3(5, 5, 13, 12, 5, 19), CI_L2(13, 5, 13, 19)}},
	{"heli", {CI_L2(3, 6, 21, 6), CI_L2(12, 6, 12, 9), {IO_LC, {5, 6, 9, 16, 9, 18, 13, 16, 16, 6, 16}}, CI_L2(6, 12, 2, 11), CI_L2(9, 19, 17, 19)}},
};
#undef CI_L2
#undef CI_L3
#undef CI_L4
#undef CI_C
#undef CI_D
#undef CI_R
#undef CI_A

inline const IconDef* FindIcon(const char* name)
{
	if (!name)
		return nullptr;
	for (const IconDef& d : kIcons)
		if (strcmp(d.name, name) == 0)
			return &d;
	return nullptr;
}
} // namespace cmdui
