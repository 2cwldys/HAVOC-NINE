// ---- H9 Command UI: text, icons and the glyph atlases (h9_cmdui.h) -----------------------------------------------------------------------
// Pure: the game (client.dll) and the previews (tests\render_cmdui.cpp) compile this same file. The atlases are baked from the .ttf with
// stb_truetype (third_party\stb_truetype.h, public domain or MIT) at the exact pixel size each screen asks for, with a soft dark halo baked
// beside every glyph so text reads over the bright desert without a box behind it.
#include "h9_cmdui.h"
#include "h9_cmdui_icons.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "third_party/stb_truetype.h"

#include <stdlib.h>

namespace cmdui
{
namespace
{
const int PAD = 3;         // around each glyph in the atlas: room for its halo
const int ATLAS_W = 512;
const int MAX_ATLASES = 96;   // a face at a size each; Strategy's windows and HUD together ask for more than 48 at some screens and window sizes
const float ATLAS_REST = 2.0f; // seconds one has not been drawn from before it may make room

void AtlasName(char* out, size_t len, int face, int px)
{
	snprintf(out, len, "h9ui_f%d_%d", face, px);
}

// the glyph a byte stands for: Latin-1, with the middle dot drawn as the bullet where the face has no dot
int CodeFor(const stbtt_fontinfo& f, unsigned char c)
{
	if (c < 32 || (c >= 127 && c < 160))
		return 0;
	if (stbtt_FindGlyphIndex(&f, c))
		return c;
	if (c == 0xB7 && stbtt_FindGlyphIndex(&f, 0x2022))
		return 0x2022;
	return 0;
}
} // namespace

bool BakeAtlas(const std::vector<uint8_t>& ttf, int face, int px, Atlas& out, std::vector<uint8_t>& rgba)
{
	if (ttf.size() < 64 || px < 4 || px > 200)
		return false;
	stbtt_fontinfo f;
	if (!stbtt_InitFont(&f, ttf.data(), stbtt_GetFontOffsetForIndex(ttf.data(), 0)))
		return false;
	const float scale = stbtt_ScaleForMappingEmToPixels(&f, (float)px);
	int asc, desc, gap;
	stbtt_GetFontVMetrics(&f, &asc, &desc, &gap);
	out.face = face, out.px = px;
	out.ascent = asc * scale, out.descent = desc * scale;
	{
		int x0, y0, x1, y1;
		stbtt_GetCodepointBitmapBox(&f, 'H', scale, scale, &x0, &y0, &x1, &y1);
		out.capH = y1 - y0 > 0 ? y1 - y0 : px * 2 / 3;
	}
	// shelf-pack every glyph's cell (the glyph and PAD around it)
	struct Cell
	{
		int code, x0, y0, x1, y1, cx, cy;
	};
	std::vector<Cell> cells;
	int cx = 0, cy = 0, rowH = 0;
	for (int c = 0; c < 256; c++)
	{
		out.g[c] = Glyph{0, 0, 0, 0, 0, 0, 0, false};
		const int code = CodeFor(f, (unsigned char)c);
		if (!code)
			continue;
		int adv, lsb;
		stbtt_GetCodepointHMetrics(&f, code, &adv, &lsb);
		out.g[c].adv = adv * scale;
		out.g[c].has = true;
		int x0, y0, x1, y1;
		stbtt_GetCodepointBitmapBox(&f, code, scale, scale, &x0, &y0, &x1, &y1);
		const int w = x1 - x0 + 2 * PAD, h = y1 - y0 + 2 * PAD;
		if (cx + w > ATLAS_W)
			cx = 0, cy += rowH, rowH = 0;
		cells.push_back({c, x0, y0, x1, y1, cx, cy});
		cx += w, rowH = h > rowH ? h : rowH;
	}
	const int glyphH = cy + rowH;
	out.w = ATLAS_W;
	out.haloDy = glyphH;
	out.h = glyphH * 2;
	rgba.assign((size_t)out.w * out.h * 4, 0);
	for (size_t i = 0; i < rgba.size(); i += 4)
		rgba[i] = rgba[i + 1] = rgba[i + 2] = 255;
	std::vector<uint8_t> cov, dil;
	for (const Cell& c : cells)
	{
		const int gw = c.x1 - c.x0, gh = c.y1 - c.y0;
		const int W = gw + 2 * PAD, H = gh + 2 * PAD;
		cov.assign((size_t)W * H, 0);
		if (gw > 0 && gh > 0)
			stbtt_MakeCodepointBitmap(&f, &cov[(size_t)PAD * W + PAD], gw, gh, W, scale, scale, CodeFor(f, (unsigned char)c.code));
		// the glyph
		for (int y = 0; y < H; y++)
			for (int x = 0; x < W; x++)
				rgba[(((size_t)(c.cy + y) * out.w) + c.cx + x) * 4 + 3] = cov[(size_t)y * W + x];
		// its halo: grown by a pixel, then softened
		dil.assign((size_t)W * H, 0);
		for (int y = 0; y < H; y++)
			for (int x = 0; x < W; x++)
			{
				int m = 0;
				for (int dy = -1; dy <= 1; dy++)
					for (int dx = -1; dx <= 1; dx++)
					{
						const int xx = x + dx, yy = y + dy;
						if (xx >= 0 && yy >= 0 && xx < W && yy < H && cov[(size_t)yy * W + xx] > m)
							m = cov[(size_t)yy * W + xx];
					}
				dil[(size_t)y * W + x] = (uint8_t)m;
			}
		for (int y = 0; y < H; y++)
			for (int x = 0; x < W; x++)
			{
				int sum = 0, n = 0;
				for (int dy = -1; dy <= 1; dy++)
					for (int dx = -1; dx <= 1; dx++)
					{
						const int xx = x + dx, yy = y + dy;
						if (xx >= 0 && yy >= 0 && xx < W && yy < H)
							sum += dil[(size_t)yy * W + xx];
						n++;
					}
				rgba[(((size_t)(c.cy + out.haloDy + y) * out.w) + c.cx + x) * 4 + 3] = (uint8_t)(sum / n);
			}
		Glyph& g = out.g[c.code];
		g.x0 = (short)(c.cx + PAD), g.y0 = (short)(c.cy + PAD), g.x1 = (short)(c.cx + PAD + gw), g.y1 = (short)(c.cy + PAD + gh);
		g.xoff = (float)c.x0, g.yoff = (float)c.y0;
	}
	// kerning of printable ASCII from the kern table (a face with only GPOS kerning keeps none)
	out.kern.clear();
	bool any = false;
	std::vector<short> k(96 * 96, 0);
	for (int a = 32; a < 128; a++)
		for (int b = 32; b < 128; b++)
		{
			const int v = stbtt_GetCodepointKernAdvance(&f, a, b);
			if (v)
			{
				k[(a - 32) * 96 + (b - 32)] = (short)floorf(v * scale * 64.0f + 0.5f);
				any = true;
			}
		}
	if (any)
		out.kern.swap(k);
	return true;
}

Atlas* Ui::AtlasFor(int face, int px, float& k)
{
	const int want = px;
	k = 1.0f;
	if (face < 0 || face >= F_COUNT || missing[face])
		return nullptr;
	Atlas* nearest = nullptr; // the face's nearest size that has its texture
	for (Atlas* a : atlases)
	{
		if (a->used > now) // the clock started again
			a->used = now;
		if (a->face != face)
			continue;
		if (a->px == px && a->tex)
		{
			a->used = now;
			return a;
		}
		if (a->tex && (!nearest || abs(a->px - want) < abs(nearest->px - want)))
			nearest = a;
		if (a->px == px) // this size could not be made
			px = -1;
	}
	char name[48];
	if (px > 0 && (int)atlases.size() >= MAX_ATLASES)
	{
		size_t old = 0;
		for (size_t i = 1; i < atlases.size(); i++)
			if (atlases[i]->used < atlases[old]->used)
				old = i;
		if (now - atlases[old]->used < ATLAS_REST)
			px = -1;
		else
		{
			Atlas* a = atlases[old];
			AtlasName(name, sizeof(name), a->face, a->px);
			if (a->tex)
				gfx.Free(a->tex, name);
			if (nearest == a)
				nearest = nullptr;
			delete a;
			atlases.erase(atlases.begin() + old);
		}
	}
	if (px <= 0)
	{
		if (nearest)
		{
			nearest->used = now;
			k = (float)want / nearest->px;
		}
		return nearest;
	}
	std::vector<uint8_t> ttf;
	char path[96];
	snprintf(path, sizeof(path), "resource/fonts/h9ui/%s", FaceFile(face));
	if (!gfx.LoadFile(path, ttf))
	{
		missing[face] = true;
		return nullptr;
	}
	Atlas* a = new Atlas();
	std::vector<uint8_t> rgba;
	if (BakeAtlas(ttf, face, px, *a, rgba))
	{
		AtlasName(name, sizeof(name), face, px);
		a->tex = gfx.Upload(name, a->w, a->h, rgba.data());
	}
	a->face = face, a->px = px; // kept even when it failed, so it is not baked again every frame
	a->used = now;
	atlases.push_back(a);
	if (a->tex)
		return a;
	if (nearest)
		k = (float)want / nearest->px;
	return nearest;
}

void Ui::Drop()
{
	for (Atlas* a : atlases)
	{
		char name[48];
		AtlasName(name, sizeof(name), a->face, a->px);
		if (a->tex)
			gfx.Free(a->tex, name);
		delete a;
	}
	atlases.clear();
}

bool Ui::Picture(const char* file, float x, float y, int times, Rgb c, int a)
{
	const int SIDE = 64; // the texture's, a power of two; the picture in its corner
	if (plain || a <= 0 || times < 1)
		return false;
	const Pic* got = nullptr;
	for (const Pic& p : pics)
		if (!strcmp(p.file, file))
			got = &p;
	if (!got)
	{
		Pic p = {file, 0, 0, 0};
		std::vector<uint8_t> f;
		if (gfx.LoadFile(file, f) && f.size() > 18 && f[1] == 0 && f[2] == 2 && f[16] == 32)
		{
			const int w = f[12] | f[13] << 8, h = f[14] | f[15] << 8;
			const size_t at = 18 + (size_t)f[0];
			if (w > 0 && h > 0 && w <= SIDE && h <= SIDE && f.size() >= at + (size_t)w * h * 4)
			{
				std::vector<uint8_t> rgba((size_t)SIDE * SIDE * 4, 0);
				for (int yy = 0; yy < h; yy++)
					for (int xx = 0; xx < w; xx++)
					{
						const uint8_t* s4 = &f[at + ((size_t)((f[17] & 0x20) ? yy : h - 1 - yy) * w + xx) * 4];
						uint8_t* d = &rgba[((size_t)yy * SIDE + xx) * 4];
						d[0] = s4[2], d[1] = s4[1], d[2] = s4[0], d[3] = s4[3];
					}
				char name[48];
				const char* tail = strrchr(file, '/');
				snprintf(name, sizeof(name), "h9ui_%s", tail ? tail + 1 : file);
				p.tex = gfx.Upload(name, SIDE, SIDE, rgba.data()), p.w = w, p.h = h;
			}
		}
		pics.push_back(p); // kept even when it failed, so it is not looked for every frame
		got = &pics.back();
	}
	if (!got->tex)
		return false;
	const float x0 = floorf(x + 0.5f), y0 = floorf(y + 0.5f), x1 = x0 + got->w * times, y1 = y0 + got->h * times, u = (float)got->w / SIDE, v = (float)got->h / SIDE;
	Vtx q[6];
	Quad(q, x0, y0, x1, y0, x1, y1, x0, y1, c, a, c, a, c, a, c, a);
	q[1].u = q[2].u = q[4].u = u;
	q[2].v = q[4].v = q[5].v = v;
	Emit(got->tex, q, 6, false);
	return true;
}

bool Ui::SpriteFrame(const char* file, int frame, float x, float y, int px, int a)
{
	const int SIDE = px > 64 ? 128 : 64;
	if (plain || a <= 0 || frame < 0 || px < 4 || px > SIDE)
		return false;
	int tex = -1;
	for (const Fra& f : fras)
		if (f.frame == frame && f.px == px && !strcmp(f.file, file))
			tex = f.tex;
	if (tex < 0)
	{
		tex = 0;
		if (!sprName || strcmp(sprName, file))
		{
			sprFile.clear();
			gfx.LoadFile(file, sprFile);
			sprName = file;
		}
		const std::vector<uint8_t>& f = sprFile;
		auto I = [&](size_t at) { return at + 4 <= f.size() ? (int)(f[at] | f[at + 1] << 8 | f[at + 2] << 16 | (unsigned)f[at + 3] << 24) : 0; };
		if (f.size() > 42 && !memcmp(f.data(), "IDSP", 4) && I(4) == 2)
		{
			const bool holes = I(12) == 3; // the palette's last colour is nothing
			const int colours = f[40] | f[41] << 8;
			const uint8_t* pal = &f[42];
			size_t at = 42 + (size_t)colours * 3;
			for (int k = 0, n = I(28); k < n && at + 20 <= f.size(); k++)
			{
				const int w = I(at + 12), h = I(at + 16);
				if (I(at) != 0 || w < 1 || h < 1 || w > 256 || h > 256 || at + 20 + (size_t)w * h > f.size())
					break;
				if (k == frame)
				{
					std::vector<uint8_t> rgba((size_t)SIDE * SIDE * 4, 0);
					const uint8_t* src = &f[at + 20];
					const int big = w > h ? w : h;
					for (int yy = 0; yy < px; yy++)
						for (int xx = 0; xx < px; xx++)
						{
							// 8 by 8 looks inside the pixel; the clear ones give it no colour
							int c[3] = {0, 0, 0}, got = 0;
							for (int j = 0; j < 64; j++)
							{
								const int sx = (int)((xx + ((j & 7) + 0.5f) / 8) * big / px) - (big - w) / 2, sy = (int)((yy + ((j >> 3) + 0.5f) / 8) * big / px) - (big - h) / 2;
								const int i = sx < 0 || sy < 0 || sx >= w || sy >= h ? -1 : src[sy * w + sx];
								if (i < 0 || i >= colours || (holes && i == 255))
									continue;
								for (int q = 0; q < 3; q++)
									c[q] += pal[i * 3 + q];
								got++;
							}
							uint8_t* d = &rgba[((size_t)yy * SIDE + xx) * 4];
							for (int q = 0; q < 3; q++)
								d[q] = (uint8_t)(got ? c[q] / got : 0);
							d[3] = (uint8_t)(got * 255 / 64);
						}
					char name[48];
					const char* tail = strrchr(file, '/');
					snprintf(name, sizeof(name), "h9ui_%s_%d_%d", tail ? tail + 1 : file, frame, px);
					tex = gfx.Upload(name, SIDE, SIDE, rgba.data());
					break;
				}
				at += 20 + (size_t)w * h;
			}
		}
		fras.push_back({file, frame, px, tex}); // kept even when there is none, so it is not looked for every frame
	}
	if (!tex)
		return false;
	const float x0 = floorf(x + 0.5f), y0 = floorf(y + 0.5f), x1 = x0 + px, y1 = y0 + px, u = (float)px / SIDE;
	const Rgb white = {255, 255, 255};
	Vtx q[6];
	Quad(q, x0, y0, x1, y0, x1, y1, x0, y1, white, a, white, a, white, a, white, a);
	q[1].u = q[2].u = q[4].u = u;
	q[2].v = q[4].v = q[5].v = u;
	Emit(tex, q, 6, false);
	return true;
}

int Ui::TextW(const char* s, int face, float refPx, float track)
{
	if (!s || !*s)
		return 0;
	if (plain)
		return gfx.PlainTextW(s);
	float k;
	Atlas* a = AtlasFor(face, (int)floorf(refPx * this->s + 0.5f), k);
	if (!a)
		return gfx.PlainTextW(s);
	float w = 0;
	const float tr = track * this->s;
	for (const unsigned char* p = (const unsigned char*)s; *p; p++)
	{
		w += a->g[*p].adv * k + (p[1] ? a->Kern(p[0], p[1]) * k + tr : 0.0f);
	}
	return (int)ceilf(w);
}

int Ui::CapH(int face, float refPx)
{
	if (plain)
		return gfx.PlainCharH() * 2 / 3;
	float k;
	Atlas* a = AtlasFor(face, (int)floorf(refPx * s + 0.5f), k);
	return a ? (int)(a->capH * k + 0.5f) : gfx.PlainCharH() * 2 / 3;
}

int Ui::Text(float x, float y, const char* s, int face, float refPx, Rgb c, int a, int align, float track, bool vcentre, bool halo, float maxW)
{
	if (!s || !*s || a <= 0)
		return (int)x;
	const int w = TextW(s, face, refPx, track);
	if (align == AL_RIGHT)
		x -= w;
	else if (align == AL_CENTRE)
		x -= w / 2;
	float k = 1.0f;
	Atlas* at = plain ? nullptr : AtlasFor(face, (int)floorf(refPx * this->s + 0.5f), k);
	if (!at)
	{
		const int ch = gfx.PlainCharH();
		const int top = (int)(vcentre ? y - ch / 2 : y - (ch - CapH(face, refPx)) / 2);
		const int maxX = maxW > 0 ? (int)(x + maxW) : gfx.Width();
		return gfx.PlainText((int)x, top, maxX, s, c);
	}
	const float base = floorf(vcentre ? y + at->capH * k * 0.5f + 0.5f : y + at->capH * k + 0.5f);
	const float tr = track * this->s;
	const float limit = maxW > 0 ? x + maxW : 1e9f;
	x = floorf(x + 0.5f);
	const float iw = 1.0f / at->w, ih = 1.0f / at->h;
	if (solid < 0.9f && c.r + c.g + c.b > 300) // (dark text stands on a bright, solid ground)
		halo = true;
	for (int pass = (halo ? 0 : 1); pass < 2; pass++)
	{
		buf.clear();
		float pen = x;
		const Rgb col = pass == 0 ? BLACK : c;
		const int al = pass == 0 ? (a * 205) / 255 : a;
		for (const unsigned char* p = (const unsigned char*)s; *p; p++)
		{
			const Glyph& g = at->g[*p];
			if (g.has && g.x1 > g.x0)
			{
				float gx = floorf(pen + g.xoff * k + 0.5f), gy = base + g.yoff * k;
				float u0 = g.x0, v0 = g.y0, u1 = g.x1, v1 = g.y1;
				if (pass == 0) // the halo: the cell around the glyph, a pixel lower
				{
					gx -= PAD * k, gy -= (PAD - 1) * k;
					u0 -= PAD, v0 -= PAD - 0, u1 += PAD, v1 += PAD;
					v0 += at->haloDy, v1 += at->haloDy;
				}
				const float gw = (u1 - u0) * k, gh = (v1 - v0) * k;
				if (gx + gw - (pass == 0 ? PAD : 0) > limit)
					break;
				const uint8_t aa = (uint8_t)(al < 0 ? 0 : (al > 255 ? 255 : al));
				Vtx q[6] = {{gx, gy, u0 * iw, v0 * ih, col.r, col.g, col.b, aa}, {gx + gw, gy, u1 * iw, v0 * ih, col.r, col.g, col.b, aa},
					{gx + gw, gy + gh, u1 * iw, v1 * ih, col.r, col.g, col.b, aa}, {gx, gy, u0 * iw, v0 * ih, col.r, col.g, col.b, aa},
					{gx + gw, gy + gh, u1 * iw, v1 * ih, col.r, col.g, col.b, aa}, {gx, gy + gh, u0 * iw, v1 * ih, col.r, col.g, col.b, aa}};
				buf.insert(buf.end(), q, q + 6);
			}
			pen += g.adv * k + (p[1] ? at->Kern(p[0], p[1]) * k + tr : 0.0f);
		}
		if (!buf.empty())
			Emit(at->tex, buf.data(), (int)buf.size(), false);
	}
	return (int)(x + w);
}

void Ui::Fit(char* out, size_t outLen, const char* s, int face, float refPx, float w, float track)
{
	if (!outLen)
		return;
	snprintf(out, outLen, "%s", s ? s : "");
	if (TextW(out, face, refPx, track) <= w)
		return;
	size_t n = strlen(out);
	while (n > 0)
	{
		out[--n] = 0;
		char tmp[512];
		snprintf(tmp, sizeof(tmp), "%s...", out);
		if (TextW(tmp, face, refPx, track) <= w)
		{
			snprintf(out, outLen, "%s", tmp);
			return;
		}
	}
}

bool Ui::Icon(const char* name, float x, float y, float size, Rgb c, int a, float stroke)
{
	const IconDef* d = FindIcon(name);
	if (!d || a <= 0)
		return false;
	const float k = size / 24.0f;
	const float sw = fmaxf(1.2f, stroke * k);
	auto P = [&](float px, float py) { return Pt{x + px * k, y + py * k}; };
	Pt pts[64];
	for (const IconStep& st : d->steps)
	{
		const float* v = st.v;
		switch (st.op)
		{
		case IO_L:
		case IO_LC:
		{
			const int n = (int)v[0];
			for (int i = 0; i < n && i < 9; i++)
				pts[i] = P(v[1 + i * 2], v[2 + i * 2]);
			Stroke(pts, n, sw, c, a, st.op == IO_LC);
			break;
		}
		case IO_C:
			Arc(x + v[0] * k, y + v[1] * k, v[2] * k, 0, 360, sw, c, a);
			break;
		case IO_D:
			Circle(x + v[0] * k, y + v[1] * k, fmaxf(v[2] * k, 1.0f), c, a);
			break;
		case IO_R:
			pts[0] = P(v[0], v[1]), pts[1] = P(v[0] + v[2], v[1]), pts[2] = P(v[0] + v[2], v[1] + v[3]), pts[3] = P(v[0], v[1] + v[3]);
			Stroke(pts, 4, sw, c, a, true);
			break;
		case IO_A:
			Arc(x + v[0] * k, y + v[1] * k, v[2] * k, v[3], v[4], sw, c, a);
			break;
		case IO_E:
		{
			const int n = 32;
			const float cr = cosf(v[4] * 0.0174533f), sr = sinf(v[4] * 0.0174533f);
			for (int i = 0; i < n; i++)
			{
				const float t = i * 6.2831853f / n;
				const float ex = v[2] * cosf(t), ey = v[3] * sinf(t);
				pts[i] = P(v[0] + ex * cr - ey * sr, v[1] + ex * sr + ey * cr);
			}
			Stroke(pts, n, sw, c, a, true);
			break;
		}
		case IO_H:
			for (int i = 0; i < 6; i++)
			{
				const float t = (60.0f * i + 30.0f) * 0.0174533f;
				pts[i] = P(v[0] + v[2] * cosf(t), v[1] + v[2] * sinf(t));
			}
			Stroke(pts, 6, sw, c, a, true);
			break;
		default:
			break;
		}
	}
	return true;
}
} // namespace cmdui
