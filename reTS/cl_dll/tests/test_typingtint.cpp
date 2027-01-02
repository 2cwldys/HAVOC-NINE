// Tests of h9_typingtint.h: the typing sprite's frames read from its file, and moved to the player's colour. No engine.
//   test_typingtint <game's ts folder> [picture.ppm]: the picture shows the bubble in several colours, the sprite's above and the HD pack's below.
// Build: cl /std:c++17 /EHsc test_typingtint.cpp

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "../h9_typingtint.h"
#include "../h9_teamsel_pics.h" // ReadTga

#include <stdio.h>
#include <string>

static int g_checks = 0, g_fails = 0;
#define CHECK(cond) do { g_checks++; if (!(cond)) { g_fails++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

typedef std::vector<uint8_t> Bytes;

static Bytes Load(const std::string& path)
{
	Bytes b;
	if (FILE* f = fopen(path.c_str(), "rb"))
	{
		uint8_t part[4096];
		for (size_t n; (n = fread(part, 1, sizeof(part), f)) > 0;)
			b.insert(b.end(), part, part + n);
		fclose(f);
	}
	return b;
}

static void Put32(Bytes& b, size_t at, int v)
{
	for (int i = 0; i < 4; i++)
		b[at + i] = (uint8_t)((unsigned)v >> (8 * i));
}

// The bytes right before a page that cannot be read: a read past their end stops the test.
struct Guarded
{
	uint8_t* block;
	uint8_t* at;
	Guarded(const uint8_t* p, size_t n)
	{
		const size_t page = 4096, room = (n + page - 1) / page * page;
		DWORD old;
		block = (uint8_t*)VirtualAlloc(nullptr, room + page, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
		VirtualProtect(block + room, page, PAGE_NOACCESS, &old);
		at = block + room - n;
		memcpy(at, p, n);
	}
	~Guarded() { VirtualFree(block, 0, MEM_RELEASE); }
};

int main(int argc, char** argv)
{
	const std::string ts = argc > 1 ? argv[1] : "../../../H9XASH/ts";
	const Bytes spr = Load(ts + "/sprites/tsm_typing.spr");
	CHECK(!spr.empty());
	int w = 0, h = 0;
	Bytes px[h9typing::FRAMES];
	for (int i = 0; i < h9typing::FRAMES; i++)
	{
		CHECK(h9typing::ReadFrame(spr.data(), spr.size(), i, w, h, px[i]));
		CHECK(w == 128 && h == 96 && px[i].size() == 128u * 96 * 4);
	}
	if (g_fails)
		return printf("%d checks, %d failed\n", g_checks, g_fails), 1;
	CHECK(px[0] != px[1] && px[1] != px[2] && px[2] != px[3]); // the dot walks

	// what is not such a file is refused
	Bytes out;
	CHECK(!h9typing::ReadFrame(spr.data(), spr.size(), h9typing::FRAMES, w, h, out));
	CHECK(!h9typing::ReadFrame(spr.data(), spr.size(), -1, w, h, out));
	CHECK(!h9typing::ReadFrame(nullptr, 0, 0, w, h, out));
	for (size_t n = 0; n < spr.size(); n += n < 900 ? 1 : 997)
	{
		const Guarded cut(spr.data(), n);
		CHECK(!h9typing::ReadFrame(cut.at, n, 3, w, h, out));
	}
	for (int bad : {0, -1, 1025, 0x7fffffff, (int)0x80000000})
		for (size_t at : {(size_t)822, (size_t)826})
		{
			Bytes b = spr;
			Put32(b, at, bad);
			CHECK(!h9typing::ReadFrame(b.data(), b.size(), 0, w, h, out));
		}
	{
		Bytes b = spr;
		Put32(b, 810, 1); // a group of frames
		CHECK(!h9typing::ReadFrame(b.data(), b.size(), 0, w, h, out));
		b = spr;
		b[0] = 'X';
		CHECK(!h9typing::ReadFrame(b.data(), b.size(), 0, w, h, out));
	}

	// the colours: as shipped nothing moves; else the clear pixels stay clear and no purple is left
	std::vector<h9teamsel::Image> kinds(1);
	kinds[0].w = 128, kinds[0].h = 96, kinds[0].p = px[0];
	h9teamsel::Image hd;
	if (h9teamsel::ReadTga(Load(ts + "/materials/sprites/tsm_typing/frame00.tga"), hd))
		kinds.push_back(hd);
	else
		printf("no HD frames here: only the sprite's own are checked\n");
	const int colours[][3] = {{138, 66, 196}, {40, 160, 255}, {255, 140, 0}, {60, 200, 90}, {128, 128, 128}, {125, 150, 165}};
	const int N = 6, CW = 256, CH = 192;
	Bytes sheet((size_t)N * CW * kinds.size() * CH * 3, 90);
	for (size_t k = 0; k < kinds.size(); k++)
		for (int c = 0; c < N; c++)
		{
			const h9teamsel::Image& src = kinds[k];
			Bytes p = src.p;
			h9typing::Recolour(h9theme::ShiftFor(colours[c][0], colours[c][1], colours[c][2]), p);
			CHECK(c != 0 || p == src.p);
			size_t alpha = 0, purple = 0, moved = 0;
			for (size_t i = 0; i < p.size(); i += 4)
			{
				alpha += p[i + 3] != src.p[i + 3];
				moved += 0 != memcmp(&p[i], &src.p[i], 3);
				float hue, sat, l;
				h9theme::ToHsl(p[i], p[i + 1], p[i + 2], hue, sat, l);
				purple += p[i + 3] != 0 && sat > 0.2f && l > 0.15f && hue > 250.0f && hue < 284.0f;
			}
			CHECK(alpha == 0);
			CHECK(c == 0 ? purple > 0 && moved == 0 : purple == 0 && moved > 0);
			for (int y = 0; y < CH; y++)
				for (int x = 0; x < CW; x++)
				{
					const uint8_t* q = &p[((size_t)(y * src.h / CH) * src.w + x * src.w / CW) * 4];
					uint8_t* d = &sheet[((k * CH + y) * N * CW + c * CW + x) * 3];
					for (int i = 0; i < 3; i++)
						d[i] = (uint8_t)((q[i] * q[3] + d[i] * (255 - q[3])) / 255);
				}
		}
	if (argc > 2)
		if (FILE* f = fopen(argv[2], "wb"))
		{
			fprintf(f, "P6 %d %d 255\n", N * CW, (int)kinds.size() * CH);
			fwrite(sheet.data(), 1, sheet.size(), f);
			fclose(f);
		}
	printf("%d checks, %d failed\n", g_checks, g_fails);
	return g_fails ? 1 : 0;
}
