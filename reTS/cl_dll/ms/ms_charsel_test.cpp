// ---- MS character screen: the rules alone (ms_charsel_calc.h), with no engine ---------------------------------------------------
//   cmake --build <dir> --target ms_charsel_test --config Release, then run ms_charsel_test [<game folder>]
// Given the game's folder (the one that holds models/player), every animation the figures play is looked up in the class models.
#include "ms_charsel_calc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace mscharsel;

static int s_fail = 0, s_pass = 0;
#define CHECK(c)                                                          \
	do                                                                    \
	{                                                                     \
		if (c)                                                            \
			s_pass++;                                                     \
		else                                                              \
		{                                                                 \
			s_fail++;                                                     \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);           \
		}                                                                 \
	} while (0)

static bool Near(float a, float b, float eps = 0.01f)
{
	return fabsf(a - b) <= eps;
}

static int FakeW(const char* s)
{
	return (int)strlen(s) * 7;
}

static bool Inside(const Rect& in, const Rect& out)
{
	return in.x >= out.x && in.y >= out.y && in.R() <= out.R() && in.B() <= out.B();
}

static bool Overlap(const Rect& a, const Rect& b)
{
	return a.x < b.R() && b.x < a.R() && a.y < b.B() && b.y < a.B();
}

static void TestProjection()
{
	// a 4:3 screen at 90 degrees: the edges are at 45 degrees both ways... the height a 4:3 view keeps
	Projection p = MakeProjection(90.0f, 640, 480);
	CHECK(Near(p.tanX, 1.0f));
	CHECK(Near(p.tanY, 0.75f));
	// a 16:9 screen keeps the 4:3 height and widens (Xash3D's V_AdjustFov)
	p = MakeProjection(90.0f, 1920, 1080);
	CHECK(Near(p.tanY, 0.75f));
	CHECK(Near(p.tanX, 0.75f * 1920.0f / 1080.0f));
	// a 5:4 screen keeps the width
	p = MakeProjection(90.0f, 1280, 1024);
	CHECK(Near(p.tanX, 1.0f));
	CHECK(Near(p.tanY, 1024.0f / 1280.0f));
	// a nonsense field of view is 90
	CHECK(Near(MakeProjection(0.0f, 640, 480).tanX, 1.0f));

	p = MakeProjection(80.0f, 1920, 1080);
	float r, u;
	ScreenToView(p, 1920, 1080, 960, 540, 6.0f, r, u);
	CHECK(Near(r, 0) && Near(u, 0));
	ScreenToView(p, 1920, 1080, 1920, 0, 6.0f, r, u);
	CHECK(Near(r, p.tanX * 6.0f) && Near(u, p.tanY * 6.0f));
	// back to the screen: the point a figure stands at is the point it was asked for
	ScreenToView(p, 1920, 1080, 400, 700, 6.0f, r, u);
	const float sx = 960 + r / (p.tanX * 6.0f) * 960, sy = 540 - u / (p.tanY * 6.0f) * 540;
	CHECK(Near(sx, 400, 0.5f) && Near(sy, 700, 0.5f));
	// the scale shows the model as high as asked: 72 units at that scale, at 6 units, cover 400 pixels of 1080
	const float s = FigureScale(p, 1080, 400.0f, 6.0f, 72.0f);
	const float px = (72.0f * s) / (p.tanY * 6.0f) * 540.0f;
	CHECK(Near(px, 400.0f, 0.5f));
	CHECK(s > 0.005f && s < 0.1f); // near Classic's 0.025 at 5 units
	CHECK(FigureScale(p, 0, 400, 6, 72) == 0.0f);
}

static void TestLayout()
{
	const int sizes[][2] = {{640, 480}, {800, 600}, {1280, 720}, {1920, 1080}, {2560, 1080}, {3840, 2160}, {1280, 1024}};
	for (const auto& sz : sizes)
	{
		const int W = sz[0], H = sz[1];
		const int lineH = H >= 1000 ? 18 : 12;
		for (int page = 0; page < 3; page++)
		{
			const Layout L = BuildLayout(page, W, H, lineH, FakeW);
			const Rect screen = {0, 0, W, H};
			for (int i = 0; i < SLOTS; i++)
			{
				CHECK(Inside(L.col[i], screen));
				CHECK(Inside(L.fig[i], L.col[i]));
				CHECK(Inside(L.line[i][LINES - 1], L.col[i]));
				CHECK(L.fig[i].h > H / 4);
				if (i > 0)
					CHECK(!Overlap(L.col[i - 1], L.col[i]));
				if (page == PAGE_SLOTS)
					CHECK(Inside(L.del[i], L.col[i]));
				// the text stays above the note and the buttons
				CHECK(L.line[i][LINES - 1].B() <= L.note.y);
				CHECK(!Overlap(L.col[i], L.ok));
			}
			CHECK(Inside(L.ok, screen));
			CHECK(L.title.B() <= L.fig[0].y);
			CHECK(Inside(L.confirm, screen));
			CHECK(Inside(L.yes, L.confirm) && Inside(L.no, L.confirm) && !Overlap(L.yes, L.no));
			if (page == PAGE_NEW)
			{
				CHECK(Inside(L.nameBox, screen));
				CHECK(L.nameBox.B() <= L.fig[0].y);
				CHECK(L.info.B() <= L.nameBox.y);
				CHECK(!Overlap(L.back, L.ok));
			}
		}
	}
}

static void TestHits()
{
	Model md;
	md.Clear();
	Ui ui;
	ui.Reset();
	md.open = true;
	md.page = PAGE_SLOTS;
	md.slots[0].state = 1;           // a character
	md.slots[1].state = 0;           // empty: Create New
	md.slots[2].state = 2;           // unreadable
	const Layout L = BuildLayout(PAGE_SLOTS, 1280, 720, 12, FakeW);
	const Rect& c0 = L.col[0];
	HitResult h = HitTest(L, md, ui, c0.x + c0.w / 2, c0.y + 20);
	CHECK(h.what == HIT_COLUMN && h.index == 0);
	h = HitTest(L, md, ui, L.col[1].x + 5, L.col[1].y + 5);
	CHECK(h.what == HIT_COLUMN && h.index == 1); // an empty slot is clicked to make one
	h = HitTest(L, md, ui, L.col[2].x + 5, L.col[2].y + 5);
	CHECK(h.what == HIT_NONE); // an unreadable one is never chosen
	h = HitTest(L, md, ui, L.del[0].x + 2, L.del[0].y + 2);
	CHECK(h.what == HIT_DELETE && h.index == 0);
	h = HitTest(L, md, ui, L.del[1].x + 2, L.del[1].y + 2);
	CHECK(h.what == HIT_COLUMN); // no Delete on an empty slot
	md.slots[0].flags = 1;               // being played
	h = HitTest(L, md, ui, L.del[0].x + 2, L.del[0].y + 2);
	CHECK(h.what == HIT_COLUMN);         // no Delete on the one being played
	CHECK(!HasDelete(md, 0) && HasDelete(md, 2));
	h = HitTest(L, md, ui, L.ok.x + 2, L.ok.y + 2);
	CHECK(h.what == HIT_OK);
	h = HitTest(L, md, ui, 1, 1);
	CHECK(h.what == HIT_NONE);
	// the delete question takes every click
	ui.confirmDel = 2;
	h = HitTest(L, md, ui, c0.x + c0.w / 2, c0.y + 20);
	CHECK(h.what == HIT_NONE);
	h = HitTest(L, md, ui, L.yes.x + 2, L.yes.y + 2);
	CHECK(h.what == HIT_YES);
	h = HitTest(L, md, ui, L.no.x + 2, L.no.y + 2);
	CHECK(h.what == HIT_NO);
	// the new character's page: the classes the server named, the name box, Back
	ui.Reset();
	md.page = PAGE_NEW;
	md.classes[0].have = md.classes[1].have = true;
	const Layout N = BuildLayout(PAGE_NEW, 1280, 720, 12, FakeW);
	h = HitTest(N, md, ui, N.col[1].x + 5, N.col[1].y + 5);
	CHECK(h.what == HIT_COLUMN && h.index == 1);
	h = HitTest(N, md, ui, N.col[2].x + 5, N.col[2].y + 5);
	CHECK(h.what == HIT_NONE); // a class the server did not send
	h = HitTest(N, md, ui, N.nameBox.x + 3, N.nameBox.y + 3);
	CHECK(h.what == HIT_NAME);
	h = HitTest(N, md, ui, N.back.x + 3, N.back.y + 3);
	CHECK(h.what == HIT_BACK);
	h = HitTest(N, md, ui, N.del[0].x + 2, N.del[0].y + 2);
	CHECK(h.what != HIT_DELETE); // no Delete on a class
}

static void TestName()
{
	char n[32] = "";
	const int BS = 127;
	CHECK(!TypeName(n, sizeof(n), ' ', false, BS)); // no leading space
	CHECK(TypeName(n, sizeof(n), 'b', true, BS) && !strcmp(n, "B"));
	CHECK(TypeName(n, sizeof(n), 'o', false, BS) && TypeName(n, sizeof(n), 'b', false, BS) && !strcmp(n, "Bob"));
	CHECK(TypeName(n, sizeof(n), ' ', false, BS) && TypeName(n, sizeof(n), '1', true, BS) && !strcmp(n, "Bob !"));
	CHECK(!TypeName(n, sizeof(n), '\'', true, BS)); // shift ' is " : refused
	CHECK(!TypeName(n, sizeof(n), ';', false, BS));
	CHECK(!TypeName(n, sizeof(n), '5', true, BS)); // %
	CHECK(!TypeName(n, sizeof(n), '`', false, BS));
	CHECK(TypeName(n, sizeof(n), BS, false, BS) && !strcmp(n, "Bob "));
	CHECK(!TypeName(n, sizeof(n), 200, false, BS)); // a key with no character
	n[0] = 0;
	for (int i = 0; i < 40; i++)
		TypeName(n, sizeof(n), 'a', false, BS);
	CHECK((int)strlen(n) == NAME_LETTERS);
	n[0] = 0;
	CHECK(!TypeName(n, sizeof(n), BS, false, BS));

	char c[32];
	CleanName("  Sir \"Bob\"; quit  ", c, sizeof(c));
	CHECK(!strcmp(c, "Sir Bob quit"));
	CleanName("", c, sizeof(c));
	CHECK(c[0] == 0);
	CleanName("\x01\x7f\xe9", c, sizeof(c));
	CHECK(c[0] == 0);
	CleanName("abcdefghijklmnopqrstuvwxyz0123456789", c, sizeof(c));
	CHECK((int)strlen(c) == NAME_LETTERS);

	char cmd[160];
	CmdNew(cmd, sizeof(cmd), 1, 2, "Bob the Brave");
	CHECK(!strcmp(cmd, "ms_charsel new 2 2 \"Bob the Brave\""));
	CmdNew(cmd, sizeof(cmd), 0, 0, "x\";rcon_password a;\"");
	CHECK(!strcmp(cmd, "ms_charsel new 1 0 \"xrcon_password a\""));
	CmdLoad(cmd, sizeof(cmd), 2);
	CHECK(!strcmp(cmd, "ms_charsel load 3"));
	CmdDelete(cmd, sizeof(cmd), 0);
	CHECK(!strcmp(cmd, "ms_charsel delete 1"));
	CmdClass(cmd, sizeof(cmd), 1);
	CHECK(!strcmp(cmd, "ms_charsel class 1"));
}

static void TestTextAndPaths()
{
	char lines[3][192];
	int n = Wrap("Armoured line holder: takes blows, slow on its feet, heals when the fight pauses.", 140, FakeW, lines, 3);
	CHECK(n >= 2);
	for (int i = 0; i < n; i++)
		CHECK(FakeW(lines[i]) <= 140);
	CHECK(!strncmp(lines[0], "Armoured line", 13));
	n = Wrap("one two three four five six seven eight nine ten eleven twelve thirteen fourteen", 70, FakeW, lines, 2);
	CHECK(n == 2);
	CHECK(strstr(lines[1], "...") != nullptr && FakeW(lines[1]) <= 70);
	n = Wrap("", 100, FakeW, lines, 3);
	CHECK(n == 0);
	n = Wrap("Supercalifragilisticexpialidocious", 70, FakeW, lines, 3);
	CHECK(n >= 3 && FakeW(lines[0]) <= 70); // a word wider than a line is cut

	char m[32];
	MapTitle("adv_test", m, sizeof(m));
	CHECK(!strcmp(m, "Adv_test"));

	char path[96];
	CHECK(PlayerModelPath("RepuHeavyW", path, sizeof(path)) && !strcmp(path, "models/player/RepuHeavyW/RepuHeavyW.mdl"));
	CHECK(!PlayerModelPath("../../x", path, sizeof(path)));
	CHECK(!PlayerModelPath("a/b", path, sizeof(path)));
	CHECK(!PlayerModelPath("", path, sizeof(path)));
	CHECK(GunModelPath("models/p_ak47.mdl", path, sizeof(path)));
	CHECK(GunModelPath("models/h9/p_laserrifle.mdl", path, sizeof(path)));
	CHECK(!GunModelPath("models/../../x.mdl", path, sizeof(path)));
	CHECK(!GunModelPath("C:/x/models/p.mdl", path, sizeof(path)));
	CHECK(!GunModelPath("models/p_ak47.spr", path, sizeof(path)));
	CHECK(!GunModelPath("sound/x.mdl", path, sizeof(path)));
	CHECK(!GunModelPath("", path, sizeof(path)));

	CHECK(!strcmp(AnimName(ANIM_IDLE, 2), "idle_twohanded"));
	CHECK(!strcmp(AnimName(ANIM_CHOSEN, 0), "circkick"));
	CHECK(!strcmp(AnimName(ANIM_HIGHLIGHT, 9), "aim_akimbo")); // a hold out of range is held to 3
}

// Every animation name the figures play, in a real TS player model (its sequence labels, studio.h's mstudioseqdesc_t: 176 bytes each,
// the label first)
static void TestModel(const char* game, const char* model)
{
	char path[512];
	snprintf(path, sizeof(path), "%s/models/player/%s/%s.mdl", game, model, model);
	FILE* f = fopen(path, "rb");
	if (!f)
	{
		printf("(skipped %s: not found)\n", path);
		return;
	}
	fseek(f, 0, SEEK_END);
	const long size = ftell(f);
	fseek(f, 0, SEEK_SET);
	unsigned char* buf = (unsigned char*)malloc(size);
	const bool read = fread(buf, 1, size, f) == (size_t)size;
	fclose(f);
	CHECK(read && size > 172);
	int numseq = 0, seqindex = 0;
	memcpy(&numseq, buf + 164, 4);
	memcpy(&seqindex, buf + 168, 4);
	for (int anim = ANIM_IDLE; anim <= ANIM_CHOSEN; anim++)
		for (int hold = 0; hold < 4; hold++)
		{
			const char* want = AnimName(anim, hold);
			bool found = false;
			for (int i = 0; i < numseq && seqindex + i * 176 + 32 <= size; i++)
				if (!strncmp((const char*)buf + seqindex + i * 176, want, 32))
					found = true;
			if (!found)
				printf("FAIL %s has no sequence %s\n", model, want);
			CHECK(found);
		}
	free(buf);
}

int main(int argc, char** argv)
{
	TestProjection();
	TestLayout();
	TestHits();
	TestName();
	TestTextAndPaths();
	if (argc > 1)
	{
		const char* models[] = {"repuheavyw_stripped", "RepuHeavyW", "repughillie", "repuheavy_recon", "RepuHeavyGld", "RepuHeavyGld_stripped"};
		for (const char* m : models)
			TestModel(argv[1], m);
	}
	printf("ms_charsel_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
