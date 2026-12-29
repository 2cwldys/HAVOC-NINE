// Checks the Strategy screen's pure parts with no game (h9_strategy_calc.h, h9_strategy_draw.h): reading the H9StRadar feed and refusing what is
// malformed, the world-to-radar transform turned and north up, clipping to the rim, the spotting hold and its fade, the world markers' size and
// fade, the chat lines' kinds, routes and name colours, the team chat window's rows, the typed keys, the gates that keep it all off outside
// Strategy, and the layout (the radar on the screen, the kill feed left of it, nothing drawn outside the radar's disc). Given a folder, it
// draws previews there with the very Painter the game draws with, the icons read from sprites/h9_st_markers.spr:
//   cmake --build <dir> --target strategy_test --config Release
//   strategy_test [<folder for the pictures> <h9_st_markers.spr>]
#include "../h9_strategy_draw.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

using namespace h9st;

static int g_failed = 0, g_checked = 0;
#define CHECK(what) \
	do \
	{ \
		g_checked++; \
		if (!(what)) \
		{ \
			g_failed++; \
			printf("FAILED line %d: %s\n", __LINE__, #what); \
		} \
	} while (0)

static bool Near(float a, float b, float eps = 0.01f) { return fabsf(a - b) <= eps; }

// ---- a message, as the plugin writes it ---------------------------------------------------------------------------------------------

struct Msg
{
	std::vector<unsigned char> b;
	Msg& Byte(int v)
	{
		b.push_back((unsigned char)(v & 255));
		return *this;
	}
	Msg& Short(int v)
	{
		b.push_back((unsigned char)(v & 255));
		b.push_back((unsigned char)((v >> 8) & 255));
		return *this;
	}
	bool To(Model& m, float now = 0.0f) const { return Apply(m, b.data(), (int)b.size(), now); }
};

static Msg Hello(int flags, int side, int hold = 5, int version = VERSION)
{
	Msg m;
	m.Byte(OP_HELLO).Byte(version).Byte(flags).Byte(side).Byte(hold);
	return m;
}

// ---- canvases -----------------------------------------------------------------------------------------------------------------------

// Keeps the box round everything drawn.
struct Bounds : Canvas
{
	int w, h, x0 = 1 << 30, y0 = 1 << 30, x1 = -(1 << 30), y1 = -(1 << 30), fills = 0, icons = 0;
	Bounds(int W, int H) : w(W), h(H) {}
	void Take(int x, int y, int fw, int fh)
	{
		x0 = x < x0 ? x : x0;
		y0 = y < y0 ? y : y0;
		x1 = x + fw > x1 ? x + fw : x1;
		y1 = y + fh > y1 ? y + fh : y1;
	}
	void Fill(int x, int y, int fw, int fh, int, int, int, int) override
	{
		fills++;
		Take(x, y, fw, fh);
	}
	void Icon(int, int cx, int cy, int side, int, int, int, int) override
	{
		icons++;
		Take(cx - side / 2, cy - side / 2, side, side);
	}
	int Width() override { return w; }
	int Height() override { return h; }
};

struct Sprite
{
	int w = 0, h = 0;
	std::vector<std::vector<unsigned char>> frames;
	unsigned char pal[256][3];
	bool Load(const char* path)
	{
		FILE* f = fopen(path, "rb");
		if (!f)
			return false;
		std::vector<unsigned char> d;
		unsigned char buf[4096];
		size_t n;
		while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
			d.insert(d.end(), buf, buf + n);
		fclose(f);
		auto i32 = [&](size_t at) { return (int)(d[at] | (d[at + 1] << 8) | (d[at + 2] << 16) | (d[at + 3] << 24)); };
		if (d.size() < 40 || memcmp(d.data(), "IDSP", 4) != 0)
			return false;
		const int count = i32(28);
		size_t at = 40;
		const int colours = d[at] | (d[at + 1] << 8);
		at += 2;
		memcpy(pal, &d[at], (size_t)colours * 3);
		at += (size_t)colours * 3;
		for (int k = 0; k < count; k++)
		{
			at += 4; // single frame
			at += 8; // origin
			w = i32(at);
			h = i32(at + 4);
			at += 8;
			if (at + (size_t)w * h > d.size())
				return false;
			frames.emplace_back(d.begin() + at, d.begin() + at + (size_t)w * h);
			at += (size_t)w * h;
		}
		return !frames.empty();
	}
};

struct Picture : Canvas
{
	int w, h;
	std::vector<unsigned char> rgb;
	const Sprite* spr;
	Picture(int W, int H, const Sprite* s) : w(W), h(H), rgb((size_t)W * H * 3), spr(s) {}
	unsigned char* At(int x, int y) { return &rgb[((size_t)y * w + x) * 3]; }
	void Fill(int x, int y, int fw, int fh, int r, int g, int b, int a) override
	{
		for (int yy = y < 0 ? 0 : y; yy < y + fh && yy < h; yy++)
			for (int xx = x < 0 ? 0 : x; xx < x + fw && xx < w; xx++)
			{
				unsigned char* p = At(xx, yy);
				p[0] = (unsigned char)((p[0] * (255 - a) + r * a) / 255);
				p[1] = (unsigned char)((p[1] * (255 - a) + g * a) / 255);
				p[2] = (unsigned char)((p[2] * (255 - a) + b * a) / 255);
			}
	}
	void Add(int x, int y, float r, float g, float b)
	{
		if (x < 0 || y < 0 || x >= w || y >= h)
			return;
		unsigned char* p = At(x, y);
		const float add[3] = {r, g, b};
		for (int k = 0; k < 3; k++)
		{
			const float v = p[k] + add[k];
			p[k] = (unsigned char)(v > 255 ? 255 : v);
		}
	}
	// the sprite's frame, scaled to side (nearest sample of a 2x2 average), added in the colour: what TriAPI's kRenderTransAdd does
	void Icon(int frame, int cx, int cy, int side, int r, int g, int b, int a) override
	{
		if (!spr || frame < 0 || frame >= (int)spr->frames.size() || side <= 0)
			return;
		const std::vector<unsigned char>& f = spr->frames[frame];
		for (int y = 0; y < side; y++)
			for (int x = 0; x < side; x++)
			{
				const float u = (x + 0.5f) / side * spr->w, v = (y + 0.5f) / side * spr->h;
				const int sx = (int)u, sy = (int)v;
				if (sx >= spr->w || sy >= spr->h)
					continue;
				const float lum = spr->pal[f[sy * spr->w + sx]][0] / 255.0f * a / 255.0f;
				Add(cx - side / 2 + x, cy - side / 2 + y, r * lum, g * lum, b * lum);
			}
	}
	int Width() override { return w; }
	int Height() override { return h; }
};

static unsigned int Crc(const unsigned char* data, size_t n, unsigned int crc)
{
	static unsigned int table[256];
	static bool made = false;
	if (!made)
	{
		for (unsigned int i = 0; i < 256; i++)
		{
			unsigned int c = i;
			for (int k = 0; k < 8; k++)
				c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
			table[i] = c;
		}
		made = true;
	}
	crc = ~crc;
	for (size_t i = 0; i < n; i++)
		crc = table[(crc ^ data[i]) & 255] ^ (crc >> 8);
	return ~crc;
}

static void Put32(std::vector<unsigned char>& out, unsigned int v)
{
	for (int s = 24; s >= 0; s -= 8)
		out.push_back((unsigned char)(v >> s));
}

static void Chunk(std::vector<unsigned char>& out, const char* type, const std::vector<unsigned char>& data)
{
	Put32(out, (unsigned int)data.size());
	std::vector<unsigned char> body(type, type + 4);
	body.insert(body.end(), data.begin(), data.end());
	out.insert(out.end(), body.begin(), body.end());
	Put32(out, Crc(body.data(), body.size(), 0));
}

static bool WritePng(const std::string& path, const Picture& pic)
{
	std::vector<unsigned char> raw;
	for (int y = 0; y < pic.h; y++)
	{
		raw.push_back(0);
		raw.insert(raw.end(), pic.rgb.begin() + (size_t)y * pic.w * 3, pic.rgb.begin() + (size_t)(y + 1) * pic.w * 3);
	}
	std::vector<unsigned char> z = {0x78, 0x01};
	unsigned int a = 1, b = 0;
	for (size_t at = 0; at < raw.size();)
	{
		const size_t n = raw.size() - at < 65535 ? raw.size() - at : 65535;
		z.push_back(at + n >= raw.size() ? 1 : 0);
		z.push_back((unsigned char)(n & 255));
		z.push_back((unsigned char)(n >> 8));
		z.push_back((unsigned char)(~n & 255));
		z.push_back((unsigned char)((~n >> 8) & 255));
		for (size_t i = 0; i < n; i++)
		{
			a = (a + raw[at + i]) % 65521;
			b = (b + a) % 65521;
			z.push_back(raw[at + i]);
		}
		at += n;
	}
	Put32(z, (b << 16) | a);
	std::vector<unsigned char> png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
	std::vector<unsigned char> ihdr;
	Put32(ihdr, (unsigned int)pic.w);
	Put32(ihdr, (unsigned int)pic.h);
	ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});
	Chunk(png, "IHDR", ihdr);
	Chunk(png, "IDAT", z);
	Chunk(png, "IEND", {});
	FILE* f = fopen(path.c_str(), "wb");
	if (!f)
		return false;
	fwrite(png.data(), 1, png.size(), f);
	fclose(f);
	return true;
}

// ---- the checks ---------------------------------------------------------------------------------------------------------------------

static void CheckFeed()
{
	Model m;
	Clear(m);

	// nothing is read before HELLO says the mode is on, and HELLO of another version leaves it off
	Msg zones;
	zones.Byte(OP_ZONES).Byte(1).Byte(1).Byte('A').Short(100).Short(-200).Short(30).Short(512);
	CHECK(!zones.To(m));
	CHECK(!m.zones[1].have);
	CHECK(!Hello(7, 1, 5, VERSION4 + 1).To(m));
	CHECK(!m.on && !Radar(m));
	CHECK(Hello(0, 1).To(m));
	CHECK(!m.on && !Radar(m) && !Markers(m));
	CHECK(!zones.To(m)); // the mode off: still nothing

	CHECK(Hello(FLAG_ON | FLAG_RADAR | FLAG_MARKERS, 2, 7).To(m));
	CHECK(m.on && Radar(m) && Markers(m) && m.side == 2 && m.hold == 7);
	CHECK(zones.To(m));
	CHECK(m.zones[1].have && m.zones[1].letter == 'A' && Near(m.zones[1].x, 100) && Near(m.zones[1].y, -200) && Near(m.zones[1].radius, 512));

	// a zone's state: holder, taker, base, defended
	Msg zs;
	zs.Byte(OP_ZSTATE).Byte(1).Byte(1).Byte(2 | (1 << 2) | 64).Byte(40).Byte(3);
	CHECK(zs.To(m));
	CHECK(m.zones[1].owner == 2 && m.zones[1].taker == 1 && m.zones[1].defended && m.zones[1].defenders == 3 && m.zones[1].progress == 40);
	Msg zs2;
	zs2.Byte(OP_ZSTATE).Byte(1).Byte(1).Byte(1 | (1 << 4)).Byte(255).Byte(9);
	CHECK(zs2.To(m));
	CHECK(m.zones[1].owner == 1 && m.zones[1].base == 1 && !m.zones[1].defended && m.zones[1].defenders == 0 && m.zones[1].progress == -1);

	// a zone handle out of the table is passed over; a message cut short is refused, what came before it kept
	Msg zbad;
	zbad.Byte(OP_ZONES).Byte(2).Byte(40).Byte('Q').Short(0).Short(0).Short(0).Short(9).Byte(2).Byte('B').Short(7);
	CHECK(!zbad.To(m));
	CHECK(!m.zones[2].have);

	// nodes
	Msg nodes;
	nodes.Byte(OP_NODES).Byte(1).Byte(3).Short(-1000).Short(2000).Short(64).Byte(1).Byte(0);
	CHECK(nodes.To(m));
	CHECK(m.nodes[3].have && Near(m.nodes[3].x, -1000) && m.nodes[3].zone == 1);
	Msg ns;
	ns.Byte(OP_NSTATE).Byte(1).Byte(3).Byte(2 | (NODE_CUTOFF << 2));
	CHECK(ns.To(m));
	CHECK(m.nodes[3].owner == 2 && m.nodes[3].state == NODE_CUTOFF);
	bool cut = false;
	CHECK(NodeIcon(m.nodes[3], cut) == ICON_REFINERY && cut);
	m.nodes[3].state = NODE_FRAME;
	CHECK(NodeIcon(m.nodes[3], cut) == ICON_FRAME && !cut);
	m.nodes[3].owner = 0;
	m.nodes[3].state = NODE_STANDING;
	CHECK(NodeIcon(m.nodes[3], cut) == ICON_NODE && !cut);

	// buildings come and go by handle
	Msg bld;
	bld.Byte(OP_BUILD).Byte(2).Short(300).Byte(4).Byte(2 | (BLD_STANDING << 2)).Short(10).Short(20).Short(301).Byte(5).Byte(1 | ((BLD_STANDING | BLD_FRAME) << 2)).Short(30).Short(40);
	CHECK(bld.To(m));
	CHECK(m.nBuildings == 2 && FindBuilding(m, 300) && FindBuilding(m, 301)->flags == (BLD_STANDING | BLD_FRAME));
	Msg gone;
	gone.Byte(OP_BUILD).Byte(1).Short(300).Byte(4).Byte(2).Short(0).Short(0);
	CHECK(gone.To(m));
	CHECK(m.nBuildings == 1 && !FindBuilding(m, 300) && FindBuilding(m, 301));

	// units come as a set in parts; the set changes when its last part comes, a part without its first is refused
	Msg u1, u2, orphan;
	u1.Byte(OP_UNITS).Byte(1).Short(1000).Short(-1000).Byte(2);
	u1.Byte(5).Byte(UNIT_MATE | (0 << 3)).Byte(10).Byte((unsigned char)-5).Byte(64);
	u1.Byte(0).Byte(UNIT_TRUCK).Byte(0).Byte(0).Byte(0);
	u2.Byte(OP_UNITS).Byte(2).Short(1000).Short(-1000).Byte(1);
	u2.Byte(9).Byte(UNIT_ENEMY | (1 << 3) | (3 << 4)).Byte(1).Byte(1).Byte(128);
	CHECK(u1.To(m, 10.0f));
	CHECK(m.nUnits == 0); // not yet: the set is not whole
	CHECK(u2.To(m, 10.2f));
	CHECK(m.nUnits == 3 && Near(m.unitsAt, 10.2f));
	CHECK(m.units[0].player == 5 && Near(m.units[0].x, 1000 + 640) && Near(m.units[0].y, -1000 - 320) && Near(m.units[0].yaw, 90.0f));
	CHECK(m.units[2].kind == UNIT_ENEMY && m.units[2].side == 2 && m.units[2].age == 3 && Near(m.units[2].yaw, 180.0f));
	orphan.Byte(OP_UNITS).Byte(2).Short(0).Short(0).Byte(0);
	CHECK(!orphan.To(m, 11.0f));
	CHECK(m.nUnits == 3);
	// a mutant is of no side and no player's; an AI soldier of the other side; a zone's own (255) of none; all three fade as the seen do
	Msg u4;
	u4.Byte(OP_UNITS).Byte(3).Short(0).Short(0).Byte(3);
	u4.Byte(0).Byte(UNIT_MUTANT | 8 | (4 << 4)).Byte(1).Byte(2).Byte(0);
	u4.Byte(0).Byte(UNIT_FOEAI | 8).Byte(3).Byte(4).Byte(0);
	u4.Byte(255).Byte(UNIT_FOEAI).Byte(5).Byte(6).Byte(0);
	CHECK(u4.To(m, 12.0f) && m.nUnits == 3);
	CHECK(m.units[0].kind == UNIT_MUTANT && m.units[0].side == 0 && m.units[0].player == 0 && Near(UnitAlpha(m.units[0], 0.5f, 5), 0.5f));
	CHECK(m.units[1].kind == UNIT_FOEAI && m.units[1].side == 2 && m.units[1].player == 0);
	CHECK(m.units[2].kind == UNIT_FOEAI && m.units[2].side == 0 && m.units[2].player == 0 && Near(UnitAlpha(m.units[2], 5.0f, 5), 0.0f));

	// marks take the place of the last ones
	Msg marks;
	marks.Byte(OP_MARKS).Byte(2).Byte(1).Byte(MARK_ATTACK).Short(5).Short(6).Short(7).Byte(2).Byte(99).Short(0).Short(0).Short(0);
	CHECK(marks.To(m));
	CHECK(m.nMarks == 2 && m.marks[0].kind == MARK_ATTACK && m.marks[1].kind == MARK_MOVE);

	// the sides' names and tags (NAMES): "Side n" until told, then the cvars', a control byte dropped, the tag falling back to the name
	CHECK(!strcmp(SideName(m, 1), "Side 1") && !strcmp(SideTag(m, 2), "Side 2") && !strcmp(SideName(m, 0), ""));
	Msg names;
	names.Byte(OP_NAMES).Byte(2);
	const char* n1 = "Middle Sea Republic";
	names.Byte((int)strlen(n1));
	for (const char* c = n1; *c; c++)
		names.Byte(*c);
	names.Byte(3).Byte('M').Byte('S').Byte('R');
	names.Byte(5).Byte('R').Byte(7).Byte('e').Byte('d').Byte('s').Byte(0);
	CHECK(names.To(m));
	CHECK(!strcmp(SideName(m, 1), "Middle Sea Republic") && !strcmp(SideTag(m, 1), "MSR"));
	CHECK(!strcmp(SideName(m, 2), "Reds") && !strcmp(SideTag(m, 2), "Reds"));

	// how a side looks (LOOK), and four names: two sides until told, a file name that is not a plain one is none, a short message changes nothing
	auto text = [](Msg& o, const char* s) {
		o.Byte((int)strlen(s));
		for (; *s; s++)
			o.Byte(*s);
	};
	CHECK(m.sides == 2 && !m.look[1].have && !strcmp(SideName(m, 4), "Side 4") && !strcmp(SideName(m, 5), ""));
	Msg look;
	look.Byte(OP_LOOK).Byte(3).Byte(4).Byte(1).Byte(10).Byte(20).Byte(255);
	text(look, "a_model-1"), text(look, "ring"), text(look, "../x");
	CHECK(look.To(m) && m.sides == 4 && m.look[3].have && m.look[3].colour && m.look[3].rgb[0] == 10 && m.look[3].rgb[2] == 255);
	CHECK(!strcmp(m.look[3].model, "a_model-1") && !strcmp(m.look[3].emblem, "ring") && !m.look[3].picture[0] && !m.look[4].have);
	Msg torn;
	torn.Byte(OP_LOOK).Byte(3).Byte(2).Byte(0).Byte(0).Byte(0).Byte(0).Byte(9).Byte('x');
	CHECK(!torn.To(m) && m.sides == 4 && !strcmp(m.look[3].model, "a_model-1"));
	Msg wide;
	wide.Byte(OP_LOOK).Byte(1).Byte(9).Byte(0).Byte(0).Byte(0).Byte(0);
	text(wide, "a_name_of_forty_letters_which_is_too_long"), text(wide, ""), text(wide, "own");
	CHECK(wide.To(m) && m.sides == 2 && m.look[1].have && !m.look[1].colour && !m.look[1].model[0] && !strcmp(m.look[1].picture, "own"));
	Msg four;
	four.Byte(OP_NAMES).Byte(4);
	const char* const w4[8] = {"One", "ONE", "Two", "TWO", "The Third", "TRD", "The Fourth", "FTH"};
	for (const char* s : w4)
		text(four, s);
	CHECK(four.To(m) && !strcmp(SideName(m, 3), "The Third") && !strcmp(SideTag(m, 4), "FTH") && !strcmp(SideName(m, 1), "One"));

	// an unknown op, an empty and a too large message are refused
	Msg odd;
	odd.Byte(99);
	CHECK(!odd.To(m));
	CHECK(!Apply(m, nullptr, 0, 0.0f));
	std::vector<unsigned char> big(MAX_MSG + 1, 0);
	big[0] = OP_MARKS;
	CHECK(!Apply(m, big.data(), (int)big.size(), 0.0f));

	// HELLO again clears everything
	CHECK(Hello(FLAG_ON | FLAG_RADAR, 1).To(m));
	CHECK(!m.zones[1].have && m.nBuildings == 0 && m.nUnits == 0 && m.nMarks == 0 && !Markers(m));
}

static void CheckRadarMath()
{
	const RadarBox b = PlaceRadar(1920, 1080, 22);
	CHECK(b.radius == 118 && b.cx + b.radius == 1920 - EDGE_MARGIN && b.cy - b.radius == EDGE_MARGIN);
	View v = {0, 0, 0, 4000, false};
	float px, py;
	// north up: +y up, +x right
	CHECK(ToRadar(v, b, 0, 2000, px, py) && Near(px, (float)b.cx) && Near(py, b.cy - b.radius * 0.5f));
	CHECK(ToRadar(v, b, 4000, 0, px, py) && Near(px, (float)b.cx + b.radius) && Near(py, (float)b.cy));
	CHECK(!ToRadar(v, b, 3000, 3000, px, py)); // 4243 away
	// turned: what lies ahead is up, whatever the yaw
	v.rotate = true;
	for (int yaw = 0; yaw < 360; yaw += 45)
	{
		v.yaw = (float)yaw;
		const float a = yaw * 3.14159265f / 180.0f;
		CHECK(ToRadar(v, b, cosf(a) * 2000, sinf(a) * 2000, px, py) && Near(px, (float)b.cx, 0.05f) && Near(py, b.cy - b.radius * 0.5f, 0.05f));
		// and what lies to the right (yaw - 90) is to the right
		const float r = (yaw - 90) * 3.14159265f / 180.0f;
		CHECK(ToRadar(v, b, cosf(r) * 1000, sinf(r) * 1000, px, py) && Near(px, b.cx + b.radius * 0.25f, 0.05f) && Near(py, (float)b.cy, 0.05f));
	}
	// relative to the player's place
	v = {500, -500, 90, 2000, true};
	CHECK(ToRadar(v, b, 500, 500, px, py) && Near(px, (float)b.cx, 0.05f) && Near(py, b.cy - b.radius * 0.5f, 0.05f));

	// the rim: a point beyond it comes onto it, in its direction; one inside stays
	px = (float)b.cx + 1000;
	py = (float)b.cy;
	CHECK(ClipToRim(b, 4, px, py) && Near(px, (float)b.cx + b.radius - 4) && Near(py, (float)b.cy));
	px = (float)b.cx - 300;
	py = (float)b.cy - 300;
	CHECK(ClipToRim(b, 0, px, py) && Near(sqrtf((px - b.cx) * (px - b.cx) + (py - b.cy) * (py - b.cy)), (float)b.radius, 0.05f) && px < b.cx && py < b.cy);
	px = (float)b.cx + 10;
	py = (float)b.cy + 10;
	CHECK(!ClipToRim(b, 4, px, py) && Near(px, (float)b.cx + 10));

	// headings: turned, a mate facing the way I look points up; north up, yaw 0 (east) points right
	v = {0, 0, 30, 4000, true};
	CHECK(Near(ScreenHeading(v, 30), 0.0f) && Near(ScreenHeading(v, 120), 270.0f) && Near(ScreenHeading(v, -60), 90.0f));
	v.rotate = false;
	CHECK(Near(ScreenHeading(v, 0), 90.0f) && Near(ScreenHeading(v, 90), 0.0f) && Near(NorthAngle(v), 0.0f));
	v.rotate = true;
	v.yaw = 0; // looking east: north is to the left
	CHECK(Near(NorthAngle(v), 270.0f));

	// the cvars and the zoom
	CHECK(SizePercent(0) == RADAR_SIZE_DEFAULT && SizePercent(5) == RADAR_SIZE_MIN && SizePercent(90) == RADAR_SIZE_MAX);
	CHECK(Range(0) == RANGE_DEFAULT && Range(50) == RANGE_MIN && Range(20000) == RANGE_MAX);
	CHECK(NextZoom(2000) == 4000 && NextZoom(4000) == 8000 && NextZoom(8000) == 2000 && NextZoom(3000) == 4000);

	// the kill feed ends left of the radar while it is drawn, at the edge when not
	CHECK(FeedRight(1920, true, b) == b.cx - b.radius - FEED_GAP && FeedRight(1920, false, b) == 1920);
	for (int pct = RADAR_SIZE_MIN; pct <= RADAR_SIZE_MAX; pct++)
	{
		const int sizes[][2] = {{640, 480}, {1280, 720}, {1920, 1080}, {2560, 1080}, {3840, 2160}};
		for (auto& s : sizes)
		{
			const RadarBox r = PlaceRadar(s[0], s[1], pct);
			CHECK(r.cx - r.radius >= s[0] / 2 && r.cx + r.radius <= s[0] && r.cy - r.radius >= 0 && r.cy + r.radius < s[1] / 2);
		}
	}
}

static void CheckSpotting()
{
	CHECK(SpotHeld(10.0f, 10.0f, 5.0f) && SpotHeld(10.0f, 15.0f, 5.0f) && !SpotHeld(10.0f, 15.1f, 5.0f) && !SpotHeld(-1.0f, 3.0f, 5.0f));
	CHECK(Near(SpotAlpha(0, 5), 1.0f) && Near(SpotAlpha(4, 5), 1.0f) && Near(SpotAlpha(4.5f, 5), 0.5f) && Near(SpotAlpha(5, 5), 0.0f) && Near(SpotAlpha(6, 5), 0.0f));
	float last = 2.0f;
	for (float age = 0; age <= 6; age += 0.25f)
	{
		const float a = SpotAlpha(age, 5);
		CHECK(a <= last && a >= 0.0f && a <= 1.0f); // it never comes back brighter as it ages
		last = a;
	}
	CHECK(Near(SetAlpha(0), 1.0f) && Near(SetAlpha(1.4f), 1.0f) && Near(SetAlpha(2.0f), 0.5f) && Near(SetAlpha(UNIT_LIFE), 0.0f));
	Unit mate = {1, UNIT_MATE, 1, 0, 0, 0, 0}, foe = {2, UNIT_ENEMY, 2, 4, 0, 0, 0};
	CHECK(Near(UnitAlpha(mate, 0.5f, 5), 1.0f));
	CHECK(Near(UnitAlpha(foe, 0.0f, 5), 1.0f) && Near(UnitAlpha(foe, 0.5f, 5), 0.5f) && Near(UnitAlpha(foe, 1.0f, 5), 0.0f));
}

static void CheckMarkers()
{
	CHECK(Near(MarkerAlpha(500), 1.0f) && Near(MarkerAlpha(FADE_FROM), 1.0f) && Near(MarkerAlpha(14000), 0.5f) && Near(MarkerAlpha(FADE_TO), 0.0f) && Near(MarkerAlpha(30000), 0.0f));
	int last = 1 << 30;
	for (float d = 0; d <= 20000; d += 250)
	{
		const int z = MarkerPixels(d, 1080, false), n = MarkerPixels(d, 1080, true);
		CHECK(z <= last && z >= 8 && n < z);
		last = z;
	}
	CHECK(MarkerPixels(0, 1080, false) == RoundI(ZONE_ICON * 1080) && MarkerPixels(50000, 1080, false) == RoundI(ZONE_ICON_MIN * 1080));
	CHECK(!MarkerIcons(0) && MarkerIcons(1) && MarkerIcons(2) && MarkerGlow(1) && !MarkerGlow(2) && !MarkerGlow(0));
}

static void CheckChat()
{
	ChatLine t = ParseSay("\x02(TEAM) Rook: hold B\n", 3, "Rook", 1);
	CHECK(t.kind == CHAT_TEAM && t.nameLen == 4 && 0 == strcmp(t.text, "Rook: hold B") && t.team == 1);
	ChatLine a = ParseSay("\x02Vex: gg\n", 4, "Vex", 2);
	CHECK(a.kind == CHAT_ALL && a.nameLen == 3 && 0 == strcmp(a.text, "Vex: gg"));
	ChatLine s = ParseSay("[AMXX] The map changes in 1 minute\n", 0, nullptr, 0);
	CHECK(s.kind == CHAT_OTHER);
	ChatLine noName = ParseSay("\x02(TEAM) Who: there", 5, "", 2); // the scoreboard does not know him yet: up to ": "
	CHECK(noName.kind == CHAT_TEAM && noName.nameLen == 3);
	ChatLine spec = ParseSay("\x02Ghost: hi", 6, "Ghost", 0);
	CHECK(NameColour(spec).r == NEUTRAL.r && NameColour(t).b == MSR.b && NameColour(a).r == INS.r);

	// the ping: another player's line only, team chat alone with 2, one in half a second; off, or a host's no, the game's own sound
	float last = -10.0f;
	CHECK(ChatSound(CHAT_ALL, false, false, false, 1, false, 5.0f, last) == SOUND_PING && last == 5.0f);
	CHECK(ChatSound(CHAT_TEAM, false, false, false, 1, false, 5.4f, last) == SOUND_NONE && last == 5.0f);
	CHECK(ChatSound(CHAT_TEAM, false, false, false, 1, false, 5.5f, last) == SOUND_PING);
	CHECK(ChatSound(CHAT_ALL, false, false, false, 1, false, 0.2f, last) == SOUND_PING); // a new map's clock
	CHECK(ChatSound(CHAT_ALL, true, false, false, 1, false, 9.0f, last) == SOUND_NONE);
	CHECK(ChatSound(CHAT_ALL, false, true, false, 1, false, 9.0f, last) == SOUND_NONE);
	CHECK(ChatSound(CHAT_ALL, false, false, true, 1, false, 9.0f, last) == SOUND_NONE);
	CHECK(ChatSound(CHAT_ALL, false, false, false, 2, false, 9.0f, last) == SOUND_NONE && ChatSound(CHAT_TEAM, false, false, false, 2, false, 9.0f, last) == SOUND_PING);
	CHECK(ChatSound(CHAT_OTHER, false, false, false, 1, false, 20.0f, last) == SOUND_GAME && ChatSound(CHAT_ALL, false, false, false, 0, false, 20.0f, last) == SOUND_GAME);
	CHECK(ChatSound(CHAT_ALL, false, false, false, 1, true, 20.0f, last) == SOUND_GAME);

	// the routes: with the window up team chat goes to it alone; global too with cl_h9_teamchat_global 1, else it stays in the chat area
	ChatRoute r = Route(CHAT_TEAM, true, false);
	CHECK(r.window && !r.chatArea);
	r = Route(CHAT_ALL, true, true);
	CHECK(r.window && !r.chatArea);
	r = Route(CHAT_ALL, true, false);
	CHECK(!r.window && r.chatArea);
	r = Route(CHAT_OTHER, true, true);
	CHECK(!r.window && r.chatArea);
	r = Route(CHAT_TEAM, false, true); // no window: as it always was
	CHECK(!r.window && r.chatArea);

	// the window: Strategy only as shipped; other team modes only with 2
	CHECK(WindowWanted(1, true, true) && !WindowWanted(1, false, true) && WindowWanted(2, false, true) && !WindowWanted(2, false, false) && !WindowWanted(0, true, true));
	// on the screen only while typing or just after a line: never a box standing open (the first in-game pictures had it in every frame)
	CHECK(!WindowShown(true, false, -1.0f) && WindowShown(true, true, -1.0f) && WindowShown(true, false, 0.0f) && WindowShown(true, false, WINDOW_SHOW_SECS - 0.1f));
	CHECK(!WindowShown(true, false, WINDOW_SHOW_SECS) && !WindowShown(true, false, 60.0f) && WindowShown(true, true, 60.0f));
	CHECK(!WindowShown(false, true, 0.0f) && !WindowShown(false, false, 1.0f));

	// the log: a message again right after itself is counted, and the rows carry the tag and the name
	ChatLog log;
	memset(&log, 0, sizeof(log));
	ChatAdd(log, t);
	ChatAdd(log, t);
	ChatAdd(log, a);
	ChatAdd(log, s); // not a say: not kept
	CHECK(log.n == 2 && log.msgs[0].count == 2);
	auto wide = [](const char* x) { return racehud::TextW(x, 1); };
	ChatRow rows[16];
	int n = ChatRows(log, 400, 6, 2, wide, rows, 16);
	CHECK(n == 2 && 0 == strcmp(rows[0].text, "Rook: hold B (x2)") && rows[0].tagLen == 0 && rows[0].nameLen == 4);
	CHECK(0 == strcmp(rows[1].text, "[ALL] Vex: gg") && rows[1].tagLen == ALL_TAG_LEN && rows[1].nameLen == 3 && rows[1].team == 2);
	// many messages: only the newest that fit, each in at most two rows
	for (int i = 0; i < 30; i++)
	{
		char text[64];
		snprintf(text, sizeof(text), "\x02(TEAM) Rook: order number %d goes to the far ridge now", i);
		ChatAdd(log, ParseSay(text, 3, "Rook", 1));
	}
	CHECK(log.n == WINDOW_MSGS);
	n = ChatRows(log, 100, 6, 2, wide, rows, 16);
	CHECK(n <= 6 && n >= 5 && strstr(rows[n - 2].text, "Rook:") && strstr(rows[n - 1].text, "...") != nullptr);

	// typing
	CHECK(KeyChar('a', false) == 'a' && KeyChar('a', true) == 'A' && KeyChar('1', true) == '!' && KeyChar('\'', true) == '"' && KeyChar('/', true) == '?');
	CHECK(KeyChar('`', false) == 0 && KeyChar(13, false) == 0 && KeyChar(200, false) == 0);
	char safe[32];
	SafeSay("go \"now\"; quit", safe, sizeof(safe));
	CHECK(0 == strcmp(safe, "go 'now', quit"));

	// its place: the left column, clear of the top
	int x, y;
	ChatPlace(1920, 1080, 480, 200, x, y);
	CHECK(x == CHAT_MARGIN && y + 200 == 1080 * CHAT_BOTTOM / 100);
	ChatPlace(640, 480, 160, 400, x, y);
	CHECK(y == 480 * CHAT_TOP / 100);
}

static void CheckGates()
{
	Model m;
	Clear(m);
	CHECK(StrategyMap("maps/h9_st_rustwater.bsp") && StrategyMap("h9_st_x") && !StrategyMap("maps/h9_as_dam.bsp") && !StrategyMap(nullptr));
	// nothing without the server's HELLO, whatever the cvars say
	CHECK(!RadarWanted(1, m, true) && !RadarWanted(2, m, true) && !MarkersWanted(1, m, true));
	CHECK(Hello(FLAG_ON | FLAG_RADAR | FLAG_MARKERS, 1).To(m));
	CHECK(RadarWanted(1, m, true) && !RadarWanted(0, m, true) && !RadarWanted(1, m, false) && RadarWanted(2, m, false));
	CHECK(MarkersWanted(1, m, true) && MarkersWanted(2, m, true) && !MarkersWanted(0, m, true) && !MarkersWanted(1, m, false));
	CHECK(Hello(FLAG_ON, 1).To(m)); // the server allows neither
	CHECK(!RadarWanted(1, m, true) && !MarkersWanted(1, m, true));
	// the fair haze: a Strategy map's fog whatever gl_fog says; elsewhere gl_fog 0 still turns it off; never without the map's fog or the hardware renderer
	CHECK(MapFogOn(true, true, 0, true) && !MapFogOn(true, true, 0, false) && MapFogOn(true, true, 1, false) && !MapFogOn(false, true, 1, true) && !MapFogOn(true, false, 1, true));
}

// ---- the sample scene -------------------------------------------------------------------------------------------------------------

static void SampleModel(Model& m)
{
	Clear(m);
	Hello(FLAG_ON | FLAG_RADAR | FLAG_MARKERS, 1, 5).To(m);
	struct Z
	{
		int id;
		char letter;
		int x, y, r, owner, taker, base, prog, def;
	};
	const Z zones[] = {
		{1, 'A', -3000, -2600, 900, 1, 0, 1, 0, 0},
		{2, 'B', 1500, 1900, 560, 0, 0, 0, 0, 4},
		{3, 'C', 3300, -400, 600, 2, 1, 0, 62, 0},
		{4, 'D', -600, 4300, 520, 1, 0, 0, 0, 0},
		{5, 'E', 9000, 6200, 560, 2, 0, 0, 0, 0},
		{6, 'F', -6200, 3200, 520, 0, 2, 0, 255, 0},
	};
	for (const Z& z : zones)
	{
		Msg a, s;
		a.Byte(OP_ZONES).Byte(1).Byte(z.id).Byte(z.letter).Short(z.x).Short(z.y).Short(0).Short(z.r);
		s.Byte(OP_ZSTATE).Byte(1).Byte(z.id).Byte(z.owner | (z.taker << 2) | (z.base << 4) | (z.def ? 64 : 0)).Byte(z.prog).Byte(z.def);
		a.To(m);
		s.To(m);
	}
	struct N
	{
		int id, x, y, zone, owner, state;
	};
	const N nodes[] = {
		{1, -2700, -2250, 1, 1, NODE_STANDING}, {2, 1650, 2050, 2, 0, NODE_STANDING}, {3, 3450, -250, 3, 2, NODE_CUTOFF},
		{4, -450, 4100, 4, 1, NODE_FRAME},      {5, 2600, 3600, 0, 0, NODE_STANDING},
	};
	for (const N& n : nodes)
	{
		Msg a, s;
		a.Byte(OP_NODES).Byte(1).Byte(n.id).Short(n.x).Short(n.y).Short(0).Byte(n.zone).Byte(0);
		s.Byte(OP_NSTATE).Byte(1).Byte(n.id).Byte(n.owner | (n.state << 2));
		a.To(m);
		s.To(m);
	}
	Msg bld;
	bld.Byte(OP_BUILD).Byte(4);
	bld.Short(1).Byte(1).Byte(1 | (BLD_STANDING << 2)).Short(-3300).Short(-2950);
	bld.Short(2).Byte(2).Byte(1 | (BLD_STANDING << 2)).Short(-2700).Short(-2250);
	bld.Short(3).Byte(3).Byte(1 | ((BLD_STANDING | BLD_FRAME) << 2)).Short(-2850).Short(-3150);
	bld.Short(9).Byte(9).Byte(2 | ((BLD_STANDING | BLD_SEEN) << 2)).Short(3650).Short(-700);
	bld.To(m);

	// the units round the player at (0, 0): eight mates, the commander, the truck, a buggy, three spotted enemies of ages 0, 2 and 4
	Msg u;
	u.Byte(OP_UNITS).Byte(3).Short(0).Short(0).Byte(15);
	const int units[][5] = {
		{2, UNIT_MATE, 12, 9, 40},   {3, UNIT_MATE, 15, 6, 20},   {4, UNIT_MATE, 22, -2, 250}, {5, UNIT_MATE, -8, 14, 64},
		{6, UNIT_MATE, -20, -18, 0}, {7, UNIT_MATE, 4, 30, 70},   {8, UNIT_MATE, 30, 12, 10},  {10, UNIT_MATE, -2, -9, 128},
		{11, UNIT_COMMANDER, -47, -40, 30}, {0, UNIT_TRUCK, -48, -41, 0}, {0, UNIT_VEHICLE, 18, 22, 32},
		{20, UNIT_ENEMY | 8, 45, -3, 160}, {21, UNIT_ENEMY | 8 | (2 << 4), 48, -9, 150}, {22, UNIT_ENEMY | 8 | (4 << 4), 41, 4, 170},
		{23, UNIT_AI, -12, 2, 0},
	};
	for (auto& k : units)
		u.Byte(k[0]).Byte(k[1]).Byte(k[2]).Byte(k[3]).Byte(k[4]);
	u.To(m, 100.0f);
	Msg marks;
	marks.Byte(OP_MARKS).Byte(3).Byte(1).Byte(MARK_ATTACK).Short(3300).Short(-400).Short(0).Byte(2).Byte(MARK_MOVE).Short(7000).Short(-6000).Short(0);
	marks.Byte(3).Byte(MARK_ORDER).Short(1500).Short(1900).Short(0);
	marks.To(m);
}

// A dusk over the wasteland: a sky running from ochre at the horizon to a dark rust above, a dun plain with rows of ridges, for the
// previews to stand on.
static void Backdrop(Picture& p)
{
	const int horizon = p.h * 46 / 100;
	for (int y = 0; y < p.h; y++)
		for (int x = 0; x < p.w; x++)
		{
			unsigned char* q = p.At(x, y);
			if (y < horizon)
			{
				const float t = (float)y / horizon;
				q[0] = (unsigned char)(60 + 150 * t);
				q[1] = (unsigned char)(42 + 92 * t);
				q[2] = (unsigned char)(40 + 40 * t);
			}
			else
			{
				const float t = (float)(y - horizon) / (p.h - horizon);
				const int ridge = (int)(18 * sinf(x * 0.011f) + 10 * sinf(x * 0.037f + 1.0f));
				const bool far = y < horizon + 40 + ridge;
				const int grain = ((x * 7 + y * 13) % 11) - 5;
				q[0] = (unsigned char)((far ? 92 : 118 - 50 * t) + grain);
				q[1] = (unsigned char)((far ? 70 : 92 - 42 * t) + grain);
				q[2] = (unsigned char)((far ? 58 : 66 - 30 * t) + grain);
			}
		}
}

// A simple camera for the previews: the eye, its yaw, a 90-degree view across the width; true and the pixel when the point is ahead.
struct Camera
{
	float x, y, z, yaw;
	bool Project(int W, int H, float wx, float wy, float wz, float& sx, float& sy) const
	{
		const float a = yaw * 3.14159265f / 180.0f, dx = wx - x, dy = wy - y, dz = wz - z;
		const float ahead = dx * cosf(a) + dy * sinf(a), right = dx * sinf(a) - dy * cosf(a);
		if (ahead < 16.0f)
			return false;
		const float f = W * 0.5f; // tan(45) = 1
		sx = W * 0.5f + right / ahead * f;
		sy = H * 0.5f - dz / ahead * f;
		return sx > -64 && sx < W + 64 && sy > -64 && sy < H + 64;
	}
};

// The glow the game draws in the world under a marker: an added soft ellipse on the ground.
static void Glow(Picture& p, const Camera& cam, float wx, float wy, float radius, const Rgb& c, float strength)
{
	float sx, sy, ex, ey;
	if (!cam.Project(p.w, p.h, wx, wy, 0, sx, sy) || !cam.Project(p.w, p.h, wx + radius * sinf(cam.yaw * 3.14159265f / 180.0f), wy - radius * cosf(cam.yaw * 3.14159265f / 180.0f), 0, ex, ey))
		return;
	const float rx = fminf(fabsf(ex - sx) + 2, p.w * 0.25f), ry = rx * 0.22f + 2;
	for (int y = (int)(sy - ry); y <= (int)(sy + ry); y++)
		for (int x = (int)(sx - rx); x <= (int)(sx + rx); x++)
		{
			const float d = sqrtf(((x - sx) / rx) * ((x - sx) / rx) + ((y - sy) / ry) * ((y - sy) / ry));
			if (d >= 1.0f)
				continue;
			const float k = (1 - d) * (1 - d) * strength;
			p.Add(x, y, c.r * k, c.g * k, c.b * k);
		}
}

// The kill feed as the game draws it, with the dot font standing in for the console's: four notices ending at FeedRight.
static void KillFeed(Painter& pt, int right, int ps)
{
	struct Line
	{
		const char *killer, *weapon, *victim;
		Rgb kc, vc;
	};
	const Line lines[] = {
		{"Rook", "M4A1", "Vex", MSR, INS},
		{"Grit", "Mech rockets", "Halloran", INS, MSR},
		{"Sable", "Frag grenade", "Kite", MSR, INS},
		{"Ash", "MP5SD", "Brander", INS, MSR},
	};
	const Rgb orange = {255, 128, 51};
	int y = 20 * ps / 2;
	for (const Line& l : lines)
	{
		const int s = ps > 1 ? ps - 1 : 1;
		const int wk = racehud::TextW(l.killer, s), ww = racehud::TextW(l.weapon, s), wv = racehud::TextW(l.victim, s);
		int x = right - wv - ww - wk - 10 * s;
		pt.Text(x + wk / 2, y + 4 * s, l.killer, s, l.kc, 255);
		x += wk + 5 * s;
		pt.Text(x + ww / 2, y + 4 * s, l.weapon, s, orange, 255);
		x += ww + 5 * s;
		pt.Text(x + wv / 2, y + 4 * s, l.victim, s, l.vc, 255);
		y += 12 * s;
	}
}

// The team chat window as the game lays it out (ARP's OOC frame, h9_arphud_layout.h), drawn plain: a dark box with the rail's purple frame,
// the "[TEAM]" title over its rail, the rows with the tag, the name in its team's colour and the text, and the line being typed.
static void ChatWindow(Painter& pt, int W, int H, const char* typing)
{
	ChatLog log;
	memset(&log, 0, sizeof(log));
	const char* says[][3] = {
		{"\x02(TEAM) Rook: refinery on B once the defenders are down", "Rook", "1"},
		{"\x02Vex: you will never hold C", "Vex", "2"},
		{"\x02(TEAM) Sable: two of them on the ridge east of C", "Sable", "1"},
		{"\x02(TEAM) Sable: two of them on the ridge east of C", "Sable", "1"},
		{"\x02Halloran: gg so far", "Halloran", "1"},
		{"\x02(TEAM) Cmdr Ash: barracks up at A, respawn there", "Cmdr Ash", "1"},
	};
	for (auto& s : says)
		ChatAdd(log, ParseSay(s[0], 3, s[1], atoi(s[2])));
	const int scale = H >= 1000 ? 2 : 1;
	const int rowTall = 7 * scale + 7 * scale / 2 + 2;
	const int wide = h9hud::OocWide(W, 16, h9hud::OOC_WIDE_DEFAULT);
	const int in = 8 * scale;
	int linesShown = 6;
	const int tall = h9hud::OocTall(rowTall, rowTall + rowTall / 3, in, in + rowTall, h9hud::OOC_LINES_DEFAULT, H * 55 / 100, &linesShown);
	int x, y;
	ChatPlace(W, H, wide, tall, x, y);
	pt.Fill(x, y, wide, tall, pt.look.dark, 200);
	pt.Fill(x, y, wide, scale, pt.look.rail, 255);
	pt.Fill(x, y + tall - scale, wide, scale, pt.look.rail, 255);
	pt.Fill(x, y, scale, tall, pt.look.rail, 255);
	pt.Fill(x + wide - scale, y, scale, tall, pt.look.rail, 255);
	const int availW = wide - 2 * in;
	auto textWide = [scale](const char* t) { return racehud::TextW(t, scale); };
	auto left = [&](int lx, int ly, const char* t, int n, const Rgb& c) {
		char part[h9hud::OOC_ROW_LEN];
		snprintf(part, sizeof(part), "%.*s", n, t);
		pt.Text(lx + racehud::TextW(part, scale) / 2, ly, part, scale, c, 255, false);
		return lx + racehud::TextW(part, scale) + (n > 0 ? 6 * scale : 0) * 0;
	};
	int ty = y + in + rowTall / 2;
	left(x + in, ty, "[TEAM]", 6, pt.look.lit);
	pt.Fill(x + in, y + in + rowTall + rowTall / 8, availW, scale, pt.look.rail, 255);
	ty += rowTall + rowTall / 3;
	ChatRow rows[16];
	const int n = ChatRows(log, availW, linesShown, h9hud::OOC_MSG_DEFAULT, textWide, rows, 16);
	for (int i = 0; i < n; i++)
	{
		const ChatRow& r = rows[i];
		int lx = x + in;
		const int len = (int)strlen(r.text);
		lx = left(lx, ty, r.text, r.tagLen, pt.look.det);
		lx = left(lx, ty, r.text + r.tagLen, r.nameLen, SideColour(r.team));
		left(lx, ty, r.text + r.tagLen + r.nameLen, len - r.tagLen - r.nameLen, pt.look.text);
		ty += rowTall;
	}
	// the typing row at the bottom
	const int by = y + tall - in - rowTall / 2;
	pt.Fill(x + in - 2, by - rowTall / 2, availW + 4, rowTall, pt.look.rail, typing ? 70 : 30);
	char line[160];
	snprintf(line, sizeof(line), typing ? "> %s_" : "%s", typing ? typing : "U: team chat");
	left(x + in, by, line, (int)strlen(line), typing ? pt.look.text : pt.look.det);
}

static void Scene(const char* folder, const Sprite& spr, int W, int H, const char* tag, bool rotate, int range, const char* typing)
{
	Picture pic(W, H, &spr);
	Backdrop(pic);
	Model m;
	SampleModel(m);
	const Camera cam = {0, 0, 64, 35};
	const float now = 100.4f;

	// the glows on the ground, then the icons (each through walls, as in the game)
	for (int i = 1; i <= MAX_ZONES; i++)
		if (m.zones[i].have)
			Glow(pic, cam, m.zones[i].x, m.zones[i].y, m.zones[i].radius * 0.8f, SideColour(m.zones[i].owner), 0.55f * MarkerAlpha(sqrtf(m.zones[i].x * m.zones[i].x + m.zones[i].y * m.zones[i].y)));
	for (int i = 1; i <= MAX_NODES; i++)
		if (m.nodes[i].have)
			Glow(pic, cam, m.nodes[i].x, m.nodes[i].y, 140, SideColour(m.nodes[i].owner), 0.6f);
	Painter pt(pic, Look());
	for (int i = 1; i <= MAX_NODES; i++)
	{
		const Node& n = m.nodes[i];
		float sx, sy;
		if (!n.have || !cam.Project(W, H, n.x, n.y, n.z + NODE_LIFT, sx, sy))
			continue;
		const float d = sqrtf(n.x * n.x + n.y * n.y);
		pt.NodeMarker(n, RoundI(sx), RoundI(sy), MarkerPixels(d, H, true), MarkerAlpha(d), now);
	}
	for (int i = 1; i <= MAX_ZONES; i++)
	{
		const Zone& z = m.zones[i];
		float sx, sy;
		if (!z.have || !cam.Project(W, H, z.x, z.y, z.z + ZONE_LIFT, sx, sy))
			continue;
		const float d = sqrtf(z.x * z.x + z.y * z.y);
		pt.ZoneMarker(z, RoundI(sx), RoundI(sy), MarkerPixels(d, H, false), MarkerAlpha(d), now);
	}

	const RadarBox b = PlaceRadar(W, H, RADAR_SIZE_DEFAULT);
	const View v = {0, 0, cam.yaw, (float)range, rotate};
	pt.Radar(m, v, b, now);
	KillFeed(pt, FeedRight(W, true, b), H >= 1000 ? 3 : 2);
	ChatWindow(pt, W, H, typing);

	char name[512];
	snprintf(name, sizeof(name), "%s/strategy-%s-%dx%d.png", folder, tag, W, H);
	if (WritePng(name, pic))
		printf("wrote %s\n", name);
	else
	{
		printf("FAILED to write %s\n", name);
		g_failed++;
	}
}

// A close look: the radar large on the left, and on the right every state of a zone's and a node's icon at the size it has near by.
static void Legend(const char* folder, const Sprite& spr)
{
	const int W = 1500, H = 820;
	Picture pic(W, H, &spr);
	Backdrop(pic);
	Model m;
	SampleModel(m);
	Painter pt(pic, Look());
	RadarBox b;
	b.cx = 400;
	b.cy = 400;
	b.radius = 360;
	const View v = {0, 0, 35, 4000, true};
	pt.Radar(m, v, b, 100.4f);

	struct Z
	{
		char letter;
		int owner, taker, prog, def;
		const char* label;
	};
	const Z zones[] = {{'A', 1, 0, 0, 0, "MSR"}, {'B', 0, 0, 0, 4, "DEFENDED 4"}, {'C', 2, 1, 62, 0, "TAKEN 62%"}, {'F', 0, 2, -1, 0, "TAKEN ?"}, {'E', 2, 0, 0, 0, "INS"}};
	int x = 900;
	for (const Z& z : zones)
	{
		Zone zz;
		memset(&zz, 0, sizeof(zz));
		zz.have = true;
		zz.letter = z.letter;
		zz.owner = z.owner;
		zz.taker = z.taker;
		zz.progress = z.prog;
		zz.defended = z.def > 0;
		zz.defenders = z.def;
		pt.ZoneMarker(zz, x, 200, 96, 1.0f, 100.4f);
		pt.Text(x, 290, z.label, 2, pt.look.det, 255);
		x += 130;
	}
	struct N
	{
		int owner, st;
		const char* label;
	};
	const N nodes[] = {{0, NODE_STANDING, "FREE"}, {1, NODE_STANDING, "OURS"}, {2, NODE_STANDING, "THEIRS"}, {1, NODE_CUTOFF, "CUT OFF"}, {1, NODE_FRAME, "FRAME"}};
	x = 900;
	for (const N& n : nodes)
	{
		Node nn;
		memset(&nn, 0, sizeof(nn));
		nn.have = true;
		nn.owner = n.owner;
		nn.state = n.st;
		pt.NodeMarker(nn, x, 470, 68, 1.0f, 100.4f);
		pt.Text(x, 545, n.label, 2, pt.look.det, 255);
		x += 130;
	}
	pt.Text(1150, 640, "WORLD MARKERS NEAR BY", 2, pt.look.lit, 255);
	pt.Text(400, 790, "RADAR 4000, TURNED WITH THE VIEW", 2, pt.look.lit, 255);
	char name[512];
	snprintf(name, sizeof(name), "%s/strategy-legend.png", folder);
	if (WritePng(name, pic))
		printf("wrote %s\n", name);
	else
		g_failed++;
}

static void CheckDrawing()
{
	Model m;
	SampleModel(m);
	const int sizes[][2] = {{640, 480}, {1280, 720}, {1920, 1080}};
	for (auto& s : sizes)
		for (int rot = 0; rot < 2; rot++)
			for (int range : ZOOMS)
			{
				Bounds bd(s[0], s[1]);
				Painter pt(bd, Look());
				const RadarBox b = PlaceRadar(s[0], s[1], RADAR_SIZE_DEFAULT);
				const View v = {0, 0, 35, (float)range, rot == 1};
				pt.Radar(m, v, b, 100.4f);
				// everything inside the radar's box (its rim, its edge, the range under it) and on the screen
				CHECK(bd.x0 >= b.cx - b.radius - 8 && bd.x1 <= s[0] && bd.y0 >= 0 && bd.y1 <= b.cy + b.radius + 40);
				CHECK(bd.fills > 100 && bd.fills < 12000);
				// and the kill feed's end is left of all of it
				CHECK(FeedRight(s[0], true, b) < bd.x0);
			}
	// a marker draws its icon, with its plate and letter, and nothing when faded out
	Bounds bd(1920, 1080);
	Painter pt(bd, Look());
	pt.ZoneMarker(m.zones[3], 500, 400, 48, 1.0f, 0.0f);
	CHECK(bd.icons == 1 && bd.fills > 24);
	Bounds none(1920, 1080);
	Painter pn(none, Look());
	pn.ZoneMarker(m.zones[3], 500, 400, 48, 0.0f, 0.0f);
	pn.NodeMarker(m.nodes[1], 500, 400, 32, 0.0f, 0.0f);
	CHECK(none.icons == 0 && none.fills == 0);
	Bounds def(1920, 1080);
	Painter pd(def, Look());
	pd.ZoneMarker(m.zones[2], 500, 400, 48, 1.0f, 0.0f); // defended: the skull too
	CHECK(def.icons == 2);
}

// The overview's .txt and transform (docs\STRATEGY.txt 15.9, item 230): "edge" alone is a square round the world's origin, as before;
// "centre x y" moves it; the map tab's view follows; tools\radar_maker writes the same.
static void CheckOverview()
{
	Overview o;
	o.have = true;
	o.edge = OverviewEdge("// h9_st_rustwater\nedge 27904\n");
	CHECK(Near(o.edge, 27904.0f) && !OverviewCentre("// h9_st_rustwater\nedge 27904\n", o.cx, o.cy) && o.cx == 0.0f && o.cy == 0.0f);
	float u, v;
	OverviewUV(o, -27904.0f, 27904.0f, u, v);
	CHECK(Near(u, 0.0f) && Near(v, 0.0f));
	OverviewUV(o, 0.0f, 0.0f, u, v);
	CHECK(Near(u, 0.5f) && Near(v, 0.5f));
	const char* moved = "// ts_metro\nedge 2102\ncentre 792 1432\n";
	o.edge = OverviewEdge(moved);
	CHECK(Near(o.edge, 2102.0f) && OverviewCentre(moved, o.cx, o.cy) && Near(o.cx, 792.0f) && Near(o.cy, 1432.0f));
	OverviewUV(o, 792.0f, 1432.0f, u, v);
	CHECK(Near(u, 0.5f) && Near(v, 0.5f));
	OverviewUV(o, 792.0f + 2102.0f, 1432.0f - 2102.0f, u, v); // the south-east corner
	CHECK(Near(u, 1.0f) && Near(v, 1.0f));
	Model none;
	Clear(none);
	const View mv = MapView(none, o);
	CHECK(Near(mv.ox, 792.0f) && Near(mv.oy, 1432.0f) && Near(mv.range, 2102.0f));
	float cx, cy;
	CHECK(OverviewCentre("center -100 50", cx, cy) && Near(cx, -100.0f) && Near(cy, 50.0f));
	CHECK(Near(OverviewEdge("edge 300"), 300.0f) && OverviewEdge("edge 100") == 0.0f); // a small map's square; below 256 refused
}

// Version 2 of the feed (three and four sides), byte by byte, and the same ops in version 1 after it.
static void CheckFourSides()
{
	static Model m;
	Clear(m);
	cmdui::SideCols().Set(1, {10, 200, 10});
	cmdui::SideCols().Set(3, {200, 100, 250});
	CHECK(SideColour(1).g == 200 && SideColour(3).b == 250 && SideColour(2).r == INS.r);
	cmdui::SideCols().Reset();
	CHECK(SideColour(1).g == MSR.g && !cmdui::SideGiven(1));
	CHECK(SideColour(3).r == SIDE3_MAP.r && SideColour(4).g == SIDE4_MAP.g && SideColour(5).r == NEUTRAL.r && SideColour(2).r == INS.r);
	CHECK(Hello(7, 4, 5, VERSION4).To(m));
	CHECK(m.on && m.v4 && m.side == 4);
	Msg z;
	z.Byte(OP_ZSTATE).Byte(1).Byte(1).Byte(3 | (4 << 3) | 64).Byte(4).Byte(60).Byte(7);
	CHECK(z.To(m));
	CHECK(m.zones[1].owner == 3 && m.zones[1].taker == 4 && m.zones[1].base == 4 && m.zones[1].progress == 60 && m.zones[1].defenders == 7);
	Msg n;
	n.Byte(OP_NODES).Byte(1).Byte(2).Short(1).Short(2).Short(3).Byte(0).Byte(4);
	CHECK(n.To(m) && m.nodes[2].home == 4);
	Msg s;
	s.Byte(OP_NSTATE).Byte(1).Byte(2).Byte(4 | (NODE_CUTOFF << 3));
	CHECK(s.To(m) && m.nodes[2].owner == 4 && m.nodes[2].state == NODE_CUTOFF);
	Msg b;
	b.Byte(OP_BUILD).Byte(1).Short(9).Byte(3).Byte(4 | ((BLD_STANDING | BLD_SEEN) << 3)).Short(10).Short(20);
	CHECK(b.To(m) && m.nBuildings == 1 && m.buildings[0].side == 4 && m.buildings[0].flags == (BLD_STANDING | BLD_SEEN) && m.buildings[0].y == 20);
	Msg u;
	u.Byte(OP_UNITS).Byte(3).Short(0).Short(0).Byte(2);
	u.Byte(5).Byte(UNIT_MATE | (2 << 4)).Byte(3).Byte(1).Byte(-1).Byte(64);
	u.Byte(0).Byte(UNIT_MUTANT).Byte(0).Byte(2).Byte(2).Byte(0);
	CHECK(u.To(m) && m.nUnits == 2);
	CHECK(m.units[0].player == 5 && m.units[0].side == 3 && m.units[0].age == 2 && m.units[0].x == UNIT_STEP && m.units[0].y == -UNIT_STEP);
	CHECK(m.units[1].side == 0 && m.units[1].x == 2 * UNIT_STEP);
	// a version 1 HELLO: the two-side forms again, and no side past 2
	CHECK(Hello(7, 4).To(m));
	CHECK(!m.v4 && m.side == 0);
	Msg z1;
	z1.Byte(OP_ZSTATE).Byte(1).Byte(1).Byte(2 | (1 << 2) | (2 << 4) | 64).Byte(10).Byte(3);
	CHECK(z1.To(m) && m.zones[1].owner == 2 && m.zones[1].taker == 1 && m.zones[1].base == 2 && m.zones[1].progress == 10 && m.zones[1].defenders == 3);
	Msg b1;
	b1.Byte(OP_BUILD).Byte(1).Short(9).Byte(3).Byte(2 | (BLD_STANDING << 2)).Short(1).Short(2);
	CHECK(b1.To(m) && m.buildings[0].side == 2 && m.buildings[0].flags == BLD_STANDING);
}

static void CheckSquad()
{
	Squad s;
	Msg m;
	m.Byte(OP_SQUAD).Byte(2).Byte(3).Byte(100).Byte(3).Byte(2).Short(-1200).Short(4000).Short(64);
	CHECK(ParseSquad(m.b.data(), (int)m.b.size(), s) && s.mates.Has(3) && s.mates.Has(100) && !s.mates.Has(4) && !s.mates.Has(0) && s.leader == 3 && s.order == 2 && s.x == -1200 && s.y == 4000 && s.z == 64);
	CHECK(!ParseSquad(m.b.data(), (int)m.b.size() - 1, s) && s.order == 2); // cut short: the last one stands
	Msg far;
	far.Byte(OP_SQUAD).Byte(1).Byte(129).Byte(1).Byte(0);
	CHECK(!ParseSquad(far.b.data(), (int)far.b.size(), s));
	s.at = 100;
	CHECK(s.Shown(101) && !s.Shown(100 + SQUAD_LIFE) && !s.Shown(50));
	static Model d;
	Clear(d);
	d.nMarks = MAX_MARKS;
	PutSquad(d, s, 101);
	CHECK(d.nMarks == MAX_MARKS && d.marks[MAX_MARKS - 1].kind == MARK_SQUAD_DEFEND && d.marks[MAX_MARKS - 1].x == -1200);
	Unit mate = {3, UNIT_MATE, 1, 0, 0, 0, 0, 0}, other = {4, UNIT_MATE, 1, 0, 0, 0, 0, 0}, foe = {3, UNIT_ENEMY, 2, 0, 0, 0, 0, 0}, car = {201, UNIT_VEHICLE, 1, 0, 0, 0, 0, 0};
	CHECK(OfSquad(d, mate) && !OfSquad(d, other) && !OfSquad(d, foe) && !OfSquad(d, car));
	Msg none;
	none.Byte(OP_SQUAD).Byte(0).Byte(0).Byte(0);
	CHECK(ParseSquad(none.b.data(), (int)none.b.size(), s) && !s.Shown(0));
	PutSquad(d, s, 0);
	CHECK(!d.squad.Any());
}

int main(int argc, char** argv)
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	CheckFeed();
	CheckFourSides();
	CheckSquad();
	CheckRadarMath();
	CheckSpotting();
	CheckMarkers();
	CheckChat();
	CheckGates();
	CheckDrawing();
	CheckOverview();
	if (argc >= 3)
	{
		Sprite spr;
		if (!spr.Load(argv[2]))
		{
			printf("FAILED to read %s\n", argv[2]);
			g_failed++;
		}
		else
		{
			CHECK(spr.frames.size() == ICON_COUNT && spr.w == 64 && spr.h == 64);
			Scene(argv[1], spr, 1920, 1080, "hud", true, 4000, nullptr);
			Scene(argv[1], spr, 1280, 720, "hud", true, 4000, "push to C with the buggy");
			Scene(argv[1], spr, 1920, 1080, "northup-8000", false, 8000, "push to C with the buggy");
			Legend(argv[1], spr);
		}
	}
	printf("%d checks, %d failed\n", g_checked, g_failed);
	return g_failed ? 1 : 0;
}
