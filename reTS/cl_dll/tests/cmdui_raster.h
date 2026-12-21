// A CPU stand-in for the game's TriAPI, for the Strategy UI's previews and tests: it fills the triangles h9_cmdui.h sends, with the
// vertex colours and alpha interpolated across them, textured from the uploaded atlases (bilinear, as the game's textures are filtered) and
// blended or added as the game blends them. Pictures in and out are binary PPM (P6), which tools turn to and from PNG.
#pragma once

#include "../h9_cmdui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

struct RasterGfx : cmdui::Gfx
{
	int W, H;
	std::vector<float> px; // RGB 0..255
	struct Tex
	{
		int w, h;
		std::vector<uint8_t> rgba;
	};
	std::vector<Tex> texs;
	std::string fontDir;
	bool plainMode = false;

	RasterGfx(int w, int h, const char* fonts) : W(w), H(h), px((size_t)w * h * 3, 0.0f), fontDir(fonts ? fonts : "") {}

	int Width() override { return W; }
	int Height() override { return H; }
	bool Plain() override { return plainMode; }
	int Upload(const char* name, int w, int h, const uint8_t* rgba) override
	{
		(void)name;
		texs.push_back({w, h, std::vector<uint8_t>(rgba, rgba + (size_t)w * h * 4)});
		return (int)texs.size();
	}
	bool LoadFile(const char* file, std::vector<uint8_t>& out) override
	{
		std::string p = fontDir + "/" + (strrchr(file, '/') ? strrchr(file, '/') + 1 : file);
		FILE* f = fopen(p.c_str(), "rb");
		if (!f)
			return false;
		fseek(f, 0, SEEK_END);
		const long n = ftell(f);
		fseek(f, 0, SEEK_SET);
		out.resize(n > 0 ? (size_t)n : 0);
		const size_t got = n > 0 ? fread(out.data(), 1, (size_t)n, f) : 0;
		fclose(f);
		return got == out.size() && n > 0;
	}
	void Sample(const Tex& t, float u, float v, float* out) const
	{
		float x = u * t.w - 0.5f, y = v * t.h - 0.5f;
		int x0 = (int)floorf(x), y0 = (int)floorf(y);
		const float fx = x - x0, fy = y - y0;
		auto P = [&](int xx, int yy, int c) {
			xx = xx < 0 ? 0 : (xx >= t.w ? t.w - 1 : xx);
			yy = yy < 0 ? 0 : (yy >= t.h ? t.h - 1 : yy);
			return t.rgba[((size_t)yy * t.w + xx) * 4 + c] / 255.0f;
		};
		for (int c = 0; c < 4; c++)
			out[c] = (P(x0, y0, c) * (1 - fx) + P(x0 + 1, y0, c) * fx) * (1 - fy) + (P(x0, y0 + 1, c) * (1 - fx) + P(x0 + 1, y0 + 1, c) * fx) * fy;
	}
	// a picture (PPM) as an opaque texture, for a test's backdrop or map
	int LoadPpmTexture(const char* path)
	{
		FILE* f = fopen(path, "rb");
		if (!f)
			return 0;
		int w, h, m;
		if (fscanf(f, "P6 %d %d %d", &w, &h, &m) != 3)
		{
			fclose(f);
			return 0;
		}
		fgetc(f);
		std::vector<uint8_t> b((size_t)w * h * 3), rgba((size_t)w * h * 4);
		const size_t got = fread(b.data(), 1, b.size(), f);
		fclose(f);
		for (size_t i = 0; i < (size_t)w * h && i * 3 + 2 < got; i++)
			rgba[i * 4] = b[i * 3], rgba[i * 4 + 1] = b[i * 3 + 1], rgba[i * 4 + 2] = b[i * 3 + 2], rgba[i * 4 + 3] = 255;
		return Upload("ppm", w, h, rgba.data());
	}
	void Tris(int tex, const cmdui::Vtx* v, int n, bool add) override
	{
		const Tex* t = (tex > 0 && tex <= (int)texs.size()) ? &texs[tex - 1] : nullptr;
		for (int i = 0; i + 2 < n; i += 3)
		{
			const cmdui::Vtx &a = v[i], &b = v[i + 1], &c = v[i + 2];
			const float area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
			if (fabsf(area) < 1e-6f)
				continue;
			int x0 = (int)floorf(fminf(a.x, fminf(b.x, c.x))), x1 = (int)ceilf(fmaxf(a.x, fmaxf(b.x, c.x)));
			int y0 = (int)floorf(fminf(a.y, fminf(b.y, c.y))), y1 = (int)ceilf(fmaxf(a.y, fmaxf(b.y, c.y)));
			x0 = x0 < 0 ? 0 : x0, y0 = y0 < 0 ? 0 : y0, x1 = x1 > W ? W : x1, y1 = y1 > H ? H : y1;
			for (int y = y0; y < y1; y++)
				for (int x = x0; x < x1; x++)
				{
					// pixel centres, top-left fill rule approximated with a small bias
					const float px_ = x + 0.5f, py_ = y + 0.5f;
					float w0 = ((b.x - px_) * (c.y - py_) - (c.x - px_) * (b.y - py_)) / area;
					float w1 = ((c.x - px_) * (a.y - py_) - (a.x - px_) * (c.y - py_)) / area;
					float w2 = 1.0f - w0 - w1;
					if (w0 < -1e-5f || w1 < -1e-5f || w2 < -1e-5f)
						continue;
					float al = (w0 * a.a + w1 * b.a + w2 * c.a) / 255.0f;
					float r = w0 * a.r + w1 * b.r + w2 * c.r, g = w0 * a.g + w1 * b.g + w2 * c.g, bb = w0 * a.b + w1 * b.b + w2 * c.b;
					if (t)
					{
						float tc[4];
						Sample(*t, w0 * a.u + w1 * b.u + w2 * c.u, w0 * a.v + w1 * b.v + w2 * c.v, tc);
						r *= tc[0], g *= tc[1], bb *= tc[2], al *= tc[3];
					}
					float* d = &px[((size_t)y * W + x) * 3];
					if (add)
					{
						d[0] = fminf(255.0f, d[0] + r * al), d[1] = fminf(255.0f, d[1] + g * al), d[2] = fminf(255.0f, d[2] + bb * al);
					}
					else
					{
						d[0] += (r - d[0]) * al, d[1] += (g - d[1]) * al, d[2] += (bb - d[2]) * al;
					}
				}
		}
	}
	// the plain (web client) path draws boxes for text, so a preview shows where it goes
	void PlainRect(int x, int y, int w, int h, cmdui::Rgb c, int a) override
	{
		cmdui::Vtx q[6] = {{(float)x, (float)y, 0, 0, c.r, c.g, c.b, (uint8_t)a}, {(float)(x + w), (float)y, 0, 0, c.r, c.g, c.b, (uint8_t)a},
			{(float)(x + w), (float)(y + h), 0, 0, c.r, c.g, c.b, (uint8_t)a}, {(float)x, (float)y, 0, 0, c.r, c.g, c.b, (uint8_t)a},
			{(float)(x + w), (float)(y + h), 0, 0, c.r, c.g, c.b, (uint8_t)a}, {(float)x, (float)(y + h), 0, 0, c.r, c.g, c.b, (uint8_t)a}};
		Tris(0, q, 6, false);
	}
	int PlainText(int x, int y, int maxX, const char* s, cmdui::Rgb c) override
	{
		const int w = (int)strlen(s) * 8;
		PlainRect(x, y + 2, (x + w > maxX ? maxX - x : w), 8, c, 160);
		return x + w;
	}

	bool LoadPpm(const char* path)
	{
		FILE* f = fopen(path, "rb");
		if (!f)
			return false;
		int w, h, m;
		if (fscanf(f, "P6 %d %d %d", &w, &h, &m) != 3 || w != W || h != H)
		{
			fclose(f);
			return false;
		}
		fgetc(f);
		std::vector<uint8_t> b((size_t)w * h * 3);
		const size_t got = fread(b.data(), 1, b.size(), f);
		fclose(f);
		for (size_t i = 0; i < got; i++)
			px[i] = b[i];
		return got == b.size();
	}
	bool SavePpm(const char* path) const
	{
		FILE* f = fopen(path, "wb");
		if (!f)
			return false;
		fprintf(f, "P6\n%d %d\n255\n", W, H);
		std::vector<uint8_t> b(px.size());
		for (size_t i = 0; i < px.size(); i++)
			b[i] = (uint8_t)(px[i] < 0 ? 0 : (px[i] > 255 ? 255 : px[i] + 0.5f));
		fwrite(b.data(), 1, b.size(), f);
		fclose(f);
		return true;
	}
};
