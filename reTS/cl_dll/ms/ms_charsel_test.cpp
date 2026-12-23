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
		const Rect screen = {0, 0, W, H};
		for (int page = 0; page < 3; page++)
			for (int n = 1; n <= (page == PAGE_SLOTS ? SLOTS : CLASSES); n++)
			{
				const Layout L = BuildLayout(page, W, H, n);
				for (int i = 0; i < n; i++)
				{
					CHECK(Inside(L.col[i], screen));
					CHECK(L.fig[i].y >= 0 && L.fig[i].B() <= L.col[i].B());
					CHECK(L.fig[i].h > 0);
					if (i > 0)
						CHECK(!Overlap(L.col[i - 1], L.col[i]));
					CHECK(!Overlap(L.col[i], L.ok) && !Overlap(L.col[i], L.back));
					if (page == PAGE_NEW)
						CHECK(L.nameBox.B() <= L.fig[i].y);
				}
				// the columns stand in the middle
				CHECK(abs((L.col[0].x + L.col[n - 1].R()) / 2 - W / 2) <= 2);
				CHECK(Inside(L.ok, screen) && Inside(L.back, screen) && !Overlap(L.ok, L.back));
				if (page == PAGE_SLOTS)
					CHECK(Inside(L.delBtn, screen) && !Overlap(L.delBtn, L.ok) && !Overlap(L.delBtn, L.back));
				if (page == PAGE_SLOTS)
				{
					const Layout P = BuildLayout(page, W, H, n, true); // with a character in play
					const Rect* const row[] = {&P.ok, &P.delBtn, &P.leave, &P.back};
					for (int a = 0; a < 4; a++)
					{
						CHECK(Inside(*row[a], screen) && !Overlap(P.col[0], *row[a]) && !Overlap(P.col[n - 1], *row[a]));
						if (a > 0)
							CHECK(!Overlap(*row[a - 1], *row[a]));
					}
				}
				CHECK(L.leave.w == 0);
				CHECK(Inside(L.confirm, screen));
				CHECK(Inside(L.yes, L.confirm) && Inside(L.no, L.confirm) && !Overlap(L.yes, L.no));
			}
	}
}

static int Mid(const Rect& r)
{
	return r.x + r.w / 2;
}

static void TestHits()
{
	Model md;
	md.Clear();
	Ui ui;
	ui.Reset();
	md.open = true;
	md.page = PAGE_SLOTS;
	md.count = 4;
	md.slots[0].state = 1; // a character
	md.slots[1].state = 0; // empty
	md.slots[2].state = 2; // unreadable
	md.slots[3].state = 1; // in play on another server
	md.slots[3].flags = 4;
	const Layout L = BuildLayout(PAGE_SLOTS, 1280, 720, Columns(md));
	for (int i = 0; i < 3; i++)
	{
		const HitResult c = HitTest(L, md, ui, Mid(L.col[i]), L.col[i].y + 20);
		CHECK(c.what == HIT_COLUMN && c.index == i);
	}
	HitResult h = HitTest(L, md, ui, Mid(L.col[3]), L.col[3].y + 20);
	CHECK(h.what == HIT_NONE); // another server holds it
	CHECK(CanPlay(md, 0) && !CanPlay(md, 1) && !CanPlay(md, 2) && !CanPlay(md, 3) && !CanPlay(md, -1) && !CanPlay(md, 4));
	CHECK(CanDelete(md, 0) && !CanDelete(md, 1) && CanDelete(md, 2) && !CanDelete(md, 3) && !CanDelete(md, -1));
	md.slots[0].flags = 1; // being played
	CHECK(CanPlay(md, 0) && !CanDelete(md, 0));
	ui.selSlot = 2;
	h = HitTest(L, md, ui, Mid(L.delBtn), L.delBtn.y + 2);
	CHECK(h.what == HIT_DELETE && h.index == 2); // Delete is for the one picked
	h = HitTest(L, md, ui, L.ok.x + 2, L.ok.y + 2);
	CHECK(h.what == HIT_OK);
	h = HitTest(L, md, ui, 1, 1);
	CHECK(h.what == HIT_NONE);
	md.flags = 1; // a character is in play
	CHECK(CanLeave(md));
	const Layout P = BuildLayout(PAGE_SLOTS, 1280, 720, Columns(md), true);
	h = HitTest(P, md, ui, Mid(P.leave), P.leave.y + 2);
	CHECK(h.what == HIT_LEAVE);
	md.flags = 0;
	CHECK(!CanLeave(md));
	CHECK(MustChoose(md));
	md.page = PAGE_RECLASS;
	CHECK(!MustChoose(md)); // a loaded character without a class: Later
	md.page = PAGE_SLOTS;
	md.flags = 1;
	CHECK(!MustChoose(md));
	md.flags = 0;
	// the delete question takes every click
	ui.confirmDel = 2;
	h = HitTest(L, md, ui, Mid(L.col[0]), L.col[0].y + 20);
	CHECK(h.what == HIT_NONE);
	h = HitTest(L, md, ui, L.yes.x + 2, L.yes.y + 2);
	CHECK(h.what == HIT_YES);
	h = HitTest(L, md, ui, L.no.x + 2, L.no.y + 2);
	CHECK(h.what == HIT_NO);
	// a new character: a man and a woman, the man picked until the other is clicked
	ui.Reset();
	md.page = PAGE_NEW;
	CHECK(Columns(md) == GENDERS && Selected(md, ui) == 0);
	const Layout N = BuildLayout(PAGE_NEW, 1280, 720, Columns(md));
	h = HitTest(N, md, ui, Mid(N.col[1]), N.col[1].y + 20);
	CHECK(h.what == HIT_COLUMN && h.index == 1);
	ui.gender = 1;
	CHECK(Selected(md, ui) == 1);
	CHECK(!strcmp(GenderModel(0), "proletarian_healthy") && !strcmp(GenderModel(1), "prole_fem"));
	CHECK(ColumnGender(md, 1) == 1 && ColumnLook(md, 1) == 0); // a server that takes no base look: the two genders
	// a server that takes a base look: four columns, a man in either look and a woman in either, the first look picked
	md.flags = 8;
	ui.Reset();
	CHECK(LookPage(md) && Columns(md) == LOOKS && Selected(md, ui) == 0);
	CHECK(ColumnGender(md, 0) == 0 && ColumnLook(md, 0) == 0 && ColumnGender(md, 1) == 0 && ColumnLook(md, 1) == 1);
	CHECK(ColumnGender(md, 2) == 1 && ColumnLook(md, 2) == 0 && ColumnGender(md, 3) == 1 && ColumnLook(md, 3) == 1);
	CHECK(!strcmp(PlainModel(0, 0), "proletarian_healthy") && !strcmp(PlainModel(0, 1), "proletarian"));
	CHECK(!strcmp(PlainModel(1, 0), "prole_fem") && !strcmp(PlainModel(1, 1), "prole_bfem"));
	CHECK(!strcmp(LookName(1, 1), "Blonde"));
	const Layout F = BuildLayout(PAGE_NEW, 1280, 720, Columns(md));
	h = HitTest(F, md, ui, Mid(F.col[3]), F.col[3].y + 20);
	CHECK(h.what == HIT_COLUMN && h.index == 3);
	ui.gender = 1;
	ui.look = 1;
	CHECK(Selected(md, ui) == 3);
	md.flags = 0;
	ui.look = 0;
	h = HitTest(N, md, ui, N.nameBox.x + 3, N.nameBox.y + 3);
	CHECK(h.what == HIT_NAME);
	h = HitTest(N, md, ui, N.back.x + 3, N.back.y + 3);
	CHECK(h.what == HIT_BACK);
	// while the server has classes: the ones it named
	md.flags = 4;
	md.classes[0].have = md.classes[1].have = true;
	CHECK(Columns(md) == CLASSES && Selected(md, ui) == -1);
	const Layout C = BuildLayout(PAGE_NEW, 1280, 720, Columns(md));
	h = HitTest(C, md, ui, Mid(C.col[1]), C.col[1].y + 20);
	CHECK(h.what == HIT_COLUMN && h.index == 1);
	h = HitTest(C, md, ui, Mid(C.col[2]), C.col[2].y + 20);
	CHECK(h.what == HIT_NONE); // a class the server did not send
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
	CmdNew(cmd, sizeof(cmd), 1, 2, 0, "Bob the Brave");
	CHECK(!strcmp(cmd, "ms_charsel new 2 2 0 \"Bob the Brave\""));
	CmdNew(cmd, sizeof(cmd), 0, -1, 1, "x\";rcon_password a;\"");
	CHECK(!strcmp(cmd, "ms_charsel new 1 -1 1 \"xrcon_password a\""));
	CmdNew(cmd, sizeof(cmd), 0, -1, 1, "Ann", 1);
	CHECK(!strcmp(cmd, "ms_charsel new 1 -1 1 \"Ann\" 1"));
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
		const char* models[] = {"repuheavyw_stripped", "RepuHeavyW", "repughillie", "repuheavy_recon", "RepuHeavyGld", "RepuHeavyGld_stripped", "proletarian_healthy", "prole_fem"};
		for (const char* m : models)
			TestModel(argv[1], m);
	}
	printf("ms_charsel_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
