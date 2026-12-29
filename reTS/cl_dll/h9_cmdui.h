// ---- H9 Command UI: Strategy's look, its tokens and its drawing primitives ----------------------------------------------------------------
// The design system of Strategy mode's screens (export-weapons\strategy\previews\ui_v2\00_design_system_1920x1080.png): the colour tokens,
// the type (Orbitron, Rajdhani and Share Tech Mono, OFL, baked from their .ttf at the exact pixel size), and the primitives every Strategy
// painter draws with: filled and gradient convex shapes with a one-pixel feathered edge (so a 45 degree chamfer reads as crisply as a
// straight edge), strokes, arcs, a soft halo added along a shape's edge, text from a glyph atlas with a dark halo baked beside each glyph,
// and the line icons. Roleplay's windows never draw through this: their look is h9_arpctx_ui.h's and stays.
//
// Pure: no engine in it. It draws triangles through a Gfx (h9_cmdui.cpp's: TriAPI with per-vertex alpha and the render interface's
// textures; tests\render_cmdui.cpp's: a CPU rasteriser that writes the previews). A Gfx that cannot texture (no render interface, the web
// client) is "plain": text goes to its own HUD font and only rectangles are filled, so the screens still work.
//
// Sizes are given at the 1080p reference and scaled by Ui::S (the screen height / 1080 times cl_h9_st_uiscale); a hairline stays one pixel.
#pragma once

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <vector>

namespace cmdui
{
struct Rgb
{
	uint8_t r, g, b;
};

// ---- tokens: the brand hexes (tools\*\ui\theme.py, sampled from the menu art) -------------------------------------------------------------
constexpr Rgb VOIDC = {11, 7, 16};       // 0B0710 map wells, tooltips
constexpr Rgb BG = {21, 7, 27};          // 15071B the slab
constexpr Rgb SURFACE = {30, 14, 38};    // 1E0E26 rows, cards
constexpr Rgb RAISED = {43, 22, 54};     // 2B1636 hover
constexpr Rgb LINE = {58, 32, 72};       // 3A2048 rules
constexpr Rgb EDGE = {107, 63, 134};     // 6B3F86 the frame
constexpr Rgb PURPLE = {201, 107, 255};  // C96BFF selection, focus
constexpr Rgb PURPLE_DEEP = {138, 66, 196};
constexpr Rgb ORANGE = {255, 83, 20};    // FF5314 the action, live data
constexpr Rgb ORANGE_HOT = {255, 122, 60};
constexpr Rgb ORANGE_DIM = {168, 56, 14};
constexpr Rgb ON_ORANGE = {26, 14, 3};
constexpr Rgb TEXT = {242, 232, 247};
constexpr Rgb MUTED = {154, 134, 168};
constexpr Rgb FAINT = {94, 77, 107};
constexpr Rgb GOOD = {92, 255, 168};
constexpr Rgb WARN = {255, 200, 87};
constexpr Rgb BAD = {255, 92, 122};
constexpr Rgb SIDE1 = {76, 155, 255};  // the first side (the name comes from the server: tsm_team1_name_h9)
constexpr Rgb SIDE2 = {255, 64, 87};  // the second side
constexpr Rgb SIDE3 = {240, 216, 36}; // the third and the fourth, where a server plays more than two
constexpr Rgb SIDE4 = {112, 200, 58};
constexpr Rgb NEUTRAL = {175, 166, 184};
constexpr Rgb WHITE = {255, 255, 255};
constexpr Rgb BLACK = {0, 0, 0};
constexpr int PANEL_A = 228; // the slab over the world
constexpr int DIM_A = 96;    // the world behind a modal window

inline Rgb Mix(Rgb a, Rgb b, float t)
{
	return {(uint8_t)(a.r + (b.r - a.r) * t + 0.5f), (uint8_t)(a.g + (b.g - a.g) * t + 0.5f), (uint8_t)(a.b + (b.b - a.b) * t + 0.5f)};
}
// The sides' colours, the one place every window takes them from: these, until the server gives a side its own (H9StRadar LOOK).
struct SideColours
{
	Rgb c[5];
	bool given[5]; // the server sent this side's colour
	SideColours() { Reset(); }
	void Reset()
	{
		c[0] = NEUTRAL, c[1] = SIDE1, c[2] = SIDE2, c[3] = SIDE3, c[4] = SIDE4;
		given[0] = given[1] = given[2] = given[3] = given[4] = false;
	}
	// one too dark to read on the slabs is lifted
	void Set(int side, Rgb v)
	{
		if (side < 1 || side > 4)
			return;
		const float lum = v.r * 0.3f + v.g * 0.59f + v.b * 0.11f;
		c[side] = lum < 110.0f ? Mix(v, WHITE, (110.0f - lum) / (255.0f - lum)) : v;
		given[side] = true;
	}
};
inline SideColours& SideCols()
{
	static SideColours s;
	return s;
}
// Whether the server gave this side a colour: the older screens keep their own where it gave none.
inline bool SideGiven(int side)
{
	return side >= 1 && side <= 4 && SideCols().given[side];
}
inline Rgb SideCol(int side)
{
	return SideCols().c[side >= 1 && side <= 4 ? side : 0];
}

// The faces. Their files: resource/fonts/h9ui/<File> in the game folder.
enum Face
{
	F_DISPLAY = 0, // Orbitron Bold: titles, tabs, captions (capitals)
	F_BODY_MED,    // Rajdhani Medium: descriptions, chat
	F_BODY,        // Rajdhani SemiBold: row labels
	F_BODY_BOLD,   // Rajdhani Bold: names
	F_MONO,        // Share Tech Mono: numbers, keys, timers
	F_COUNT
};
inline const char* FaceFile(int f)
{
	static const char* const k[F_COUNT] = {"Orbitron-Bold.ttf", "Rajdhani-Medium.ttf", "Rajdhani-SemiBold.ttf", "Rajdhani-Bold.ttf", "ShareTechMono-Regular.ttf"};
	return (f >= 0 && f < F_COUNT) ? k[f] : k[0];
}

enum Align
{
	AL_LEFT = 0,
	AL_CENTRE,
	AL_RIGHT
};

struct Vtx
{
	float x, y, u, v;
	uint8_t r, g, b, a;
};

// ---- a glyph atlas: one face at one pixel size ---------------------------------------------------------------------------------------------
struct Glyph
{
	short x0, y0, x1, y1; // in the atlas (the halo's copy is haloDy lower)
	float xoff, yoff;     // from the pen on the baseline to the bitmap's top left
	float adv;
	bool has;
};
struct Atlas
{
	int face = -1, px = 0;
	int tex = 0; // the texture the Gfx knows it by; 0 while none
	int w = 0, h = 0, haloDy = 0;
	float ascent = 0, descent = 0;
	int capH = 0;      // the height of a capital H, the line the text is placed by
	Glyph g[256];
	float used = 0;    // when it was drawn from last (Ui::Now)
	std::vector<short> kern; // 96 x 96 pairs of printable ASCII, in 1/64 px; empty when the face has no kern table
	float Kern(unsigned char a, unsigned char b) const
	{
		if (kern.empty() || a < 32 || a > 127 || b < 32 || b > 127)
			return 0.0f;
		return kern[(a - 32) * 96 + (b - 32)] / 64.0f;
	}
};

// ---- what draws ------------------------------------------------------------------------------------------------------------------------------
struct Gfx
{
	virtual ~Gfx() {}
	virtual int Width() = 0;
	virtual int Height() = 0;
	// triangles (n a multiple of 3) blended by their vertex alpha; tex 0: untextured; add: added to the screen (the halo)
	virtual void Tris(int tex, const Vtx* v, int n, bool add) = 0;
	// a texture from a white-with-alpha RGBA picture: its handle, 0 when it cannot
	virtual int Upload(const char* name, int w, int h, const uint8_t* rgba) = 0;
	// gives such a texture back (the name it was uploaded under)
	virtual void Free(int tex, const char* name) { (void)tex, (void)name; }
	// the font file's bytes (resource/fonts/h9ui/<file>); false when it is not there
	virtual bool LoadFile(const char* file, std::vector<uint8_t>& out) = 0;
	// what is drawn from here on keeps its colours whatever colour the player gives H9's panels (an item's tier), until it is called with false
	virtual void Exact(bool on) { (void)on; }
	// plain: no triangles or textures (the web client); then only these are used
	virtual bool Plain() { return false; }
	virtual void PlainRect(int x, int y, int w, int h, Rgb c, int a) { (void)x, (void)y, (void)w, (void)h, (void)c, (void)a; }
	virtual int PlainText(int x, int y, int maxX, const char* s, Rgb c) { (void)y, (void)maxX, (void)s, (void)c; return x; }
	virtual int PlainTextW(const char* s) { return (int)strlen(s) * 8; }
	virtual int PlainCharH() { return 12; }
};

// Bakes an atlas from a .ttf (h9_cmdui_font.cpp; the tests link the same file). False when the font cannot be read.
bool BakeAtlas(const std::vector<uint8_t>& ttf, int face, int px, Atlas& out, std::vector<uint8_t>& rgba);

// ---- the painter -----------------------------------------------------------------------------------------------------------------------------
struct Pt
{
	float x, y;
};

class Ui
{
public:
	explicit Ui(Gfx& g) : gfx(g) {}

	// Each frame, before drawing: the scale from the screen's height and the player's cl_h9_st_uiscale.
	void Begin(float userScale = 1.0f, float time = 0.0f)
	{
		const int H = gfx.Height();
		float u = userScale < 0.75f ? 0.75f : (userScale > 1.5f ? 1.5f : userScale);
		s = (H > 0 ? H / 1080.0f : 1.0f) * u;
		if (s < 0.5f)
			s = 0.5f;
		now = time;
		plain = gfx.Plain();
		fade = 1.0f;
		if (sprName)
		{
			sprName = nullptr;
			std::vector<uint8_t>().swap(sprFile);
		}
	}
	// The scale itself in place of the one Begin took from the screen, until the next Begin: for a window that has worked out its own (h9_arpinv_v2.h).
	void ScaleTo(float scale) { s = scale < 0.5f ? 0.5f : scale; }
	float S(float v) const { return v * s; }
	int Si(float v) const { return (int)floorf(v * s + 0.5f); }
	float Hair() const { return s >= 1.5f ? 2.0f : 1.0f; }
	float Scale() const { return s; }
	float Now() const { return now; }
	bool PlainMode() const { return plain; }
	// what is drawn until the next Fade is at this part of its alpha (a notice coming up or going); Begin sets it to all of it
	void Fade(float f) { fade = f < 0 ? 0 : (f > 1 ? 1 : f); }
	float Faded() const { return fade; }
	Gfx& G() { return gfx; }
	// How solid the panels' grounds are (cl_h9_ui_opacity), 0.3 to 1: a ground's alpha, a thin frame's (half as much less). Everything else, text,
	// icons, bars and what is chosen, keeps its own; text over a thin ground gets its dark edge where it had none.
	void Solid(float f) { solid = f < 0.3f ? 0.3f : (f > 1 ? 1 : f); }
	int Ground(int a) const { return (int)(a * solid + 0.5f); }
	int Frame(int a) const { return (int)(a * (0.5f + 0.5f * solid) + 0.5f); }

	// ---- shapes -----------------------------------------------------------------------------------------------------------------------
	void Rect(float x, float y, float w, float h, Rgb c, int a)
	{
		if (w <= 0 || h <= 0 || a <= 0)
			return;
		if (plain)
		{
			gfx.PlainRect((int)x, (int)y, (int)(w + 0.5f), (int)(h + 0.5f), c, a);
			return;
		}
		Vtx v[6];
		Quad(v, x, y, x + w, y, x + w, y + h, x, y + h, c, a, c, a, c, a, c, a);
		Emit(0, v, 6, false);
	}
	// a quad whose colour and alpha go from one edge to the other (top to bottom, or left to right)
	void Grad(float x, float y, float w, float h, Rgb c0, int a0, Rgb c1, int a1, bool horizontal = false)
	{
		if (w <= 0 || h <= 0)
			return;
		if (plain)
		{
			gfx.PlainRect((int)x, (int)y, (int)w, (int)h, c0, (a0 + a1) / 2);
			return;
		}
		Vtx v[6];
		if (horizontal)
			Quad(v, x, y, x + w, y, x + w, y + h, x, y + h, c0, a0, c1, a1, c1, a1, c0, a0);
		else
			Quad(v, x, y, x + w, y, x + w, y + h, x, y + h, c0, a0, c0, a0, c1, a1, c1, a1);
		Emit(0, v, 6, false);
	}
	// a convex shape, filled, its edge feathered over one pixel. With c1 it is a top-to-bottom gradient from c0 to c1.
	void Poly(const Pt* p, int n, Rgb c, int a, const Rgb* c1 = nullptr, int a1 = -1)
	{
		if (n < 3 || a <= 0)
			return;
		if (plain)
		{
			float x0 = p[0].x, y0 = p[0].y, x1 = x0, y1 = y0;
			for (int i = 1; i < n; i++)
				x0 = fminf(x0, p[i].x), y0 = fminf(y0, p[i].y), x1 = fmaxf(x1, p[i].x), y1 = fmaxf(y1, p[i].y);
			gfx.PlainRect((int)x0, (int)y0, (int)(x1 - x0), (int)(y1 - y0), c, a);
			return;
		}
		float top = p[0].y, bot = p[0].y;
		for (int i = 1; i < n; i++)
			top = fminf(top, p[i].y), bot = fmaxf(bot, p[i].y);
		const int aa1 = a1 < 0 ? a : a1;
		auto col = [&](float y, Rgb& o, int& oa) {
			if (!c1)
			{
				o = c, oa = a;
				return;
			}
			const float t = bot > top ? (y - top) / (bot - top) : 0.0f;
			o = Mix(c, *c1, t);
			oa = (int)(a + (aa1 - a) * t);
		};
		buf.clear();
		// the fan
		Pt ctr = {0, 0};
		for (int i = 0; i < n; i++)
			ctr.x += p[i].x, ctr.y += p[i].y;
		ctr.x /= n, ctr.y /= n;
		Rgb cc;
		int ca;
		col(ctr.y, cc, ca);
		for (int i = 0; i < n; i++)
		{
			const Pt& A = p[i];
			const Pt& B = p[(i + 1) % n];
			Rgb ac, bc;
			int aa, ba;
			col(A.y, ac, aa), col(B.y, bc, ba);
			Push(ctr.x, ctr.y, cc, ca), Push(A.x, A.y, ac, aa), Push(B.x, B.y, bc, ba);
		}
		// the feather: one pixel outward from each edge, its alpha going to nothing, and a wedge at each corner
		const float f = 1.0f;
		const float wind = Winding(p, n);
		for (int i = 0; i < n; i++)
		{
			const Pt& A = p[i];
			const Pt& B = p[(i + 1) % n];
			Pt nrm = Normal(A, B, wind);
			Rgb ac, bc;
			int aa, ba;
			col(A.y, ac, aa), col(B.y, bc, ba);
			PushQuad(A.x, A.y, ac, aa, B.x, B.y, bc, ba, B.x + nrm.x * f, B.y + nrm.y * f, bc, 0, A.x + nrm.x * f, A.y + nrm.y * f, ac, 0);
			const Pt& C = p[(i + 2) % n];
			Pt n2 = Normal(B, C, wind);
			Push(B.x, B.y, bc, ba), Push(B.x + nrm.x * f, B.y + nrm.y * f, bc, 0), Push(B.x + n2.x * f, B.y + n2.y * f, bc, 0);
		}
		Emit(0, buf.data(), (int)buf.size(), false);
	}
	// a stroke along points, w pixels wide, feathered; closed joins the last to the first
	void Stroke(const Pt* p, int n, float w, Rgb c, int a, bool closed = false, bool add = false)
	{
		if (n < 2 || a <= 0)
			return;
		if (plain)
		{
			for (int i = 0; i + 1 < n || (closed && i < n); i++)
			{
				const Pt& A = p[i];
				const Pt& B = p[(i + 1) % n];
				if (fabsf(A.x - B.x) < 0.5f || fabsf(A.y - B.y) < 0.5f)
					gfx.PlainRect((int)fminf(A.x, B.x), (int)fminf(A.y, B.y), (int)fmaxf(1, fabsf(B.x - A.x) + w), (int)fmaxf(1, fabsf(B.y - A.y) + w), c, a);
			}
			return;
		}
		buf.clear();
		const int segs = closed ? n : n - 1;
		const float h = w * 0.5f;
		for (int i = 0; i < segs; i++)
		{
			const Pt& A = p[i];
			const Pt& B = p[(i + 1) % n];
			float dx = B.x - A.x, dy = B.y - A.y;
			const float len = sqrtf(dx * dx + dy * dy);
			if (len < 0.01f)
				continue;
			dx /= len, dy /= len;
			// extend each end by half the width so joints overlap into a square-ish corner
			const float ax = A.x - dx * h * 0.9f, ay = A.y - dy * h * 0.9f, bx = B.x + dx * h * 0.9f, by = B.y + dy * h * 0.9f;
			const float nx = -dy, ny = dx;
			// core
			PushQuad(ax + nx * h, ay + ny * h, c, a, bx + nx * h, by + ny * h, c, a, bx - nx * h, by - ny * h, c, a, ax - nx * h, ay - ny * h, c, a);
			// feathers
			PushQuad(ax + nx * h, ay + ny * h, c, a, bx + nx * h, by + ny * h, c, a, bx + nx * (h + 1), by + ny * (h + 1), c, 0, ax + nx * (h + 1), ay + ny * (h + 1), c, 0);
			PushQuad(ax - nx * h, ay - ny * h, c, a, bx - nx * h, by - ny * h, c, a, bx - nx * (h + 1), by - ny * (h + 1), c, 0, ax - nx * (h + 1), ay - ny * (h + 1), c, 0);
		}
		Emit(0, buf.data(), (int)buf.size(), add);
	}
	void Line(float x0, float y0, float x1, float y1, float w, Rgb c, int a)
	{
		Pt p[2] = {{x0, y0}, {x1, y1}};
		Stroke(p, 2, w, c, a);
	}
	void Outline(const Pt* p, int n, float w, Rgb c, int a) { Stroke(p, n, w, c, a, true); }
	// a soft halo along a closed shape's edge, added to the screen: alpha a at the edge, nothing r pixels out (and r/3 in)
	void Glow(const Pt* p, int n, Rgb c, int a, float r)
	{
		if (plain || n < 3 || a <= 0)
			return;
		buf.clear();
		const float wind = Winding(p, n);
		for (int i = 0; i < n; i++)
		{
			const Pt& A = p[i];
			const Pt& B = p[(i + 1) % n];
			const Pt nrm = Normal(A, B, wind);
			PushQuad(A.x, A.y, c, a, B.x, B.y, c, a, B.x + nrm.x * r, B.y + nrm.y * r, c, 0, A.x + nrm.x * r, A.y + nrm.y * r, c, 0);
			const float ri = r * 0.35f;
			PushQuad(A.x, A.y, c, a, B.x, B.y, c, a, B.x - nrm.x * ri, B.y - nrm.y * ri, c, 0, A.x - nrm.x * ri, A.y - nrm.y * ri, c, 0);
			const Pt& C = p[(i + 2) % n];
			const Pt n2 = Normal(B, C, wind);
			// the corner: a fan between the two normals
			const int k = 4;
			for (int j = 0; j < k; j++)
			{
				const float t0 = (float)j / k, t1 = (float)(j + 1) / k;
				Pt d0 = {nrm.x + (n2.x - nrm.x) * t0, nrm.y + (n2.y - nrm.y) * t0}, d1 = {nrm.x + (n2.x - nrm.x) * t1, nrm.y + (n2.y - nrm.y) * t1};
				const float l0 = sqrtf(d0.x * d0.x + d0.y * d0.y), l1 = sqrtf(d1.x * d1.x + d1.y * d1.y);
				if (l0 < 0.01f || l1 < 0.01f)
					continue;
				Push(B.x, B.y, c, a), Push(B.x + d0.x / l0 * r, B.y + d0.y / l0 * r, c, 0), Push(B.x + d1.x / l1 * r, B.y + d1.y / l1 * r, c, 0);
			}
		}
		Emit(0, buf.data(), (int)buf.size(), true);
	}
	void Circle(float cx, float cy, float r, Rgb c, int a)
	{
		Pt p[40];
		const int n = r > 30 ? 40 : (r > 10 ? 24 : 14);
		for (int i = 0; i < n; i++)
			p[i] = {cx + cosf(i * 6.2831853f / n) * r, cy + sinf(i * 6.2831853f / n) * r};
		Poly(p, n, c, a);
	}
	// an arc from degree a0 to a1 (0 = east, clockwise on screen)
	void Arc(float cx, float cy, float r, float a0, float a1, float w, Rgb c, int a)
	{
		Pt p[64];
		int n = (int)(fabsf(a1 - a0) / 8.0f) + 2;
		n = n > 64 ? 64 : n;
		for (int i = 0; i < n; i++)
		{
			const float t = (a0 + (a1 - a0) * i / (n - 1)) * 0.0174533f;
			p[i] = {cx + cosf(t) * r, cy + sinf(t) * r};
		}
		Stroke(p, n, w, c, a, false);
	}

	// ---- text ----------------------------------------------------------------------------------------------------------------------------
	// refPx: the size at 1080p. y: the top of the capitals (or with vcentre, the line their middle sits on).
	int TextW(const char* s, int face, float refPx, float track = 0.0f);
	int CapH(int face, float refPx);
	int Text(float x, float y, const char* s, int face, float refPx, Rgb c, int a = 255, int align = AL_LEFT, float track = 0.0f, bool vcentre = false,
		bool halo = true, float maxW = 0.0f);
	// the text cut with "..." to fit w pixels
	void Fit(char* out, size_t outLen, const char* s, int face, float refPx, float w, float track = 0.0f);

	// ---- icons ---------------------------------------------------------------------------------------------------------------------------
	// a line icon (h9_cmdui_icons.h) size pixels square at x, y; false for an unknown name
	bool Icon(const char* name, float x, float y, float size, Rgb c, int a = 255, float stroke = 2.0f);

	// A small picture from a file (an uncompressed 32-bit .tga, 64 px a side at most), times the colour, one of its pixels on `times` of the
	// screen's, its top left at x, y. False when there is no such picture (or no textures): the caller draws something else.
	bool Picture(const char* file, float x, float y, int times, Rgb c, int a);

	// One frame of a sprite file (.spr, 8 bit, single frames, 256 px a side at most), averaged down to px pixels square (128 at most), its top left
	// at x, y, in its own colours. False when there is no such frame (or no textures).
	bool SpriteFrame(const char* file, int frame, float x, float y, int px, int a);

	// The atlas of a face at a size. MAX_ATLASES are kept (h9_cmdui.cpp): over that the one not drawn from for the longest makes room, and while all
	// are in use the face's nearest size is given. k: what its measures are to be multiplied by then, else 1. Null only when the font cannot be read.
	Atlas* AtlasFor(int face, int px, float& k);
	// Gives every atlas's texture back: the painter is about to go.
	void Drop();
	int Atlases() const { return (int)atlases.size(); }

	// geometry helpers for the kit
	static void Chamfer(Pt* out, float x, float y, float w, float h, float tl, float tr, float br, float bl, int& n)
	{
		n = 0;
		auto add = [&](float px, float py) {
			if (n > 0 && fabsf(out[n - 1].x - px) < 0.01f && fabsf(out[n - 1].y - py) < 0.01f)
				return;
			out[n++] = {px, py};
		};
		add(x + tl, y), add(x + w - tr, y), add(x + w, y + tr), add(x + w, y + h - br), add(x + w - br, y + h), add(x + bl, y + h), add(x, y + h - bl), add(x, y + tl);
		if (n > 1 && fabsf(out[0].x - out[n - 1].x) < 0.01f && fabsf(out[0].y - out[n - 1].y) < 0.01f)
			n--;
	}

private:
	Gfx& gfx;
	float s = 1.0f;
	float now = 0.0f;
	bool plain = false;
	float fade = 1.0f, solid = 1.0f;
	std::vector<Vtx> buf;
	std::vector<Atlas*> atlases;
	bool missing[F_COUNT] = {};
	struct Pic
	{
		const char* file; // the caller's literal
		int tex, w, h;
	};
	std::vector<Pic> pics;
	struct Fra
	{
		const char* file; // the caller's literal
		int frame, px, tex;
	};
	std::vector<Fra> fras;
	const char* sprName = nullptr; // the sprite file read last in this frame: a window of forty pictures reads its sheet once
	std::vector<uint8_t> sprFile;

	void Emit(int tex, Vtx* v, int n, bool add)
	{
		if (fade < 1.0f)
			for (int i = 0; i < n; i++)
				v[i].a = (uint8_t)(v[i].a * fade);
		gfx.Tris(tex, v, n, add);
	}
	void Push(float x, float y, Rgb c, int a)
	{
		buf.push_back({x, y, 0.0f, 0.0f, c.r, c.g, c.b, (uint8_t)(a < 0 ? 0 : (a > 255 ? 255 : a))});
	}
	void PushQuad(float x0, float y0, Rgb c0, int a0, float x1, float y1, Rgb c1, int a1, float x2, float y2, Rgb c2, int a2, float x3, float y3, Rgb c3, int a3)
	{
		Push(x0, y0, c0, a0), Push(x1, y1, c1, a1), Push(x2, y2, c2, a2);
		Push(x0, y0, c0, a0), Push(x2, y2, c2, a2), Push(x3, y3, c3, a3);
	}
	static void Quad(Vtx* v, float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, Rgb c0, int a0, Rgb c1, int a1, Rgb c2, int a2, Rgb c3, int a3)
	{
		auto set = [](Vtx& o, float x, float y, Rgb c, int a) { o = {x, y, 0, 0, c.r, c.g, c.b, (uint8_t)(a < 0 ? 0 : (a > 255 ? 255 : a))}; };
		set(v[0], x0, y0, c0, a0), set(v[1], x1, y1, c1, a1), set(v[2], x2, y2, c2, a2);
		set(v[3], x0, y0, c0, a0), set(v[4], x2, y2, c2, a2), set(v[5], x3, y3, c3, a3);
	}
	static float Winding(const Pt* p, int n)
	{
		float s2 = 0;
		for (int i = 0; i < n; i++)
			s2 += p[i].x * p[(i + 1) % n].y - p[(i + 1) % n].x * p[i].y;
		return s2 >= 0 ? 1.0f : -1.0f;
	}
	// the outward normal of the edge A->B of a shape of this winding
	static Pt Normal(const Pt& A, const Pt& B, float wind)
	{
		float dx = B.x - A.x, dy = B.y - A.y;
		const float l = sqrtf(dx * dx + dy * dy);
		if (l < 0.0001f)
			return {0, 0};
		return {dy / l * wind, -dx / l * wind};
	}
};
} // namespace cmdui
