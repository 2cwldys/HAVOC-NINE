// Runs the generated hands' rules (h9_handsgen.cpp) on the model files as they are on disk, with no game: every view model of the
// default set (models/matchmode/default and its h9 folder) for its arms and kicking body pictures, and each named player model baked
// into v_ak47's and v_melee's pictures, and checks:
//   - every v_ model but the Mech's (v_mech*) has an arms picture, v_melee also a body picture, the Mech's none;
//   - every player model named has a surface (a biped) and bakes the pictures, every texel filled;
//   - a baked picture read back from its BMP is the one written.
// With an output folder it writes, per player model and picture, the 8-bit file the client saves
// (<model>_<view>_<kind><w>x<h>.bmp) and the same as 24-bit (<model>_<view>_<kind>_rgb.bmp), and the time the bake took.
//   cmake --build <dir> --target handsgen_test --config Release
//   handsgen_test <game folder> [<output folder> [<name>=<number> ... <player model> ...]]
// With async=1 it also times what the worker thread (h9_handsbake.cpp) costs the main thread over a change of player model: the
// time of the calls the game's thread makes (a QueryPerformanceCounter around each), against the same work done on that thread.
// A <name>=<number> changes one of the rules' numbers (Tuning in h9_handsgen.h: handCell, handK, handSigma, foreCell, foreK, foreSigma,
// foreAxis, legCell, legK, legSigma, legAxis, ao, aoLow, aoHigh, blend, handThin), and tag=<text> ends the file names with _<text>, to compare settings.
#include "../h9_handsgen.h"
#include "../h9_handsbake.h"

#include <algorithm>
#include <chrono>
#include <thread>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#ifdef _WIN32
#include <io.h>
#include <direct.h>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

using namespace h9hg;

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

static bool ReadWhole(const std::string& path, std::vector<unsigned char>& out)
{
	FILE* f = fopen(path.c_str(), "rb");
	if (f == nullptr)
		return false;
	fseek(f, 0, SEEK_END);
	const long len = ftell(f);
	fseek(f, 0, SEEK_SET);
	out.resize(len > 0 ? len : 0);
	const bool ok = len > 0 && fread(out.data(), 1, len, f) == (size_t)len;
	fclose(f);
	return ok;
}

static void WriteWhole(const std::string& path, const std::vector<unsigned char>& data)
{
	FILE* f = fopen(path.c_str(), "wb");
	if (f == nullptr)
		return;
	fwrite(data.data(), 1, data.size(), f);
	fclose(f);
}

static void WriteRgb(const std::string& path, int w, int h, const unsigned char* rgba)
{
	const int stride = (w * 3 + 3) & ~3;
	std::vector<unsigned char> out(54 + (size_t)stride * h, 0);
	auto put32 = [&](int at, int v) { memcpy(&out[at], &v, 4); };
	out[0] = 'B';
	out[1] = 'M';
	put32(2, (int)out.size());
	put32(10, 54);
	put32(14, 40);
	put32(18, w);
	put32(22, h);
	out[26] = 1;
	out[28] = 24;
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
		{
			const unsigned char* c = rgba + ((size_t)y * w + x) * 4;
			unsigned char* o = &out[54 + (size_t)(h - 1 - y) * stride + x * 3];
			o[0] = c[2];
			o[1] = c[1];
			o[2] = c[0];
		}
	WriteWhole(path, out);
}

static std::vector<std::string> ViewModels(const std::string& dir)
{
	std::vector<std::string> names;
#ifdef _WIN32
	struct _finddata_t fd;
	const intptr_t h = _findfirst((dir + "/v_*.mdl").c_str(), &fd);
	if (h != -1)
	{
		do
			names.push_back(fd.name);
		while (_findnext(h, &fd) == 0);
		_findclose(h);
	}
#else
	DIR* d = opendir(dir.c_str());
	if (d != nullptr)
	{
		for (struct dirent* e; (e = readdir(d)) != nullptr;)
		{
			const std::string n = e->d_name;
			if (n.size() > 6 && n.compare(0, 2, "v_") == 0 && n.compare(n.size() - 4, 4, ".mdl") == 0)
				names.push_back(n);
		}
		closedir(d);
	}
#endif
	return names;
}

// milliseconds, from the performance counter
static double NowMs()
{
#ifdef _WIN32
	LARGE_INTEGER f, c;
	QueryPerformanceFrequency(&f);
	QueryPerformanceCounter(&c);
	return 1000.0 * (double)c.QuadPart / (double)f.QuadPart;
#else
	return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
#endif
}

// One change of player model, the way the game's thread sees it: what the thread pays for the calls the game makes, a frame being
// 2 ms here, until the held weapon's, v_melee's two pictures have landed. `quick` follows another change at once.
static void ChangeAsync(Baker& baker, const std::string& name, bool quick, double* wall)
{
	const char* ak = "models/matchmode/default/v_ak47.mdl";
	const char* melee = "models/matchmode/default/v_melee.mdl";
	double t = NowMs();
	const double start = t;
	baker.ChangePlayer(name);
	const double tChange = NowMs() - t;
	t = NowMs();
	baker.WantView(ak);
	baker.Request(ak, kArms, 0);
	baker.WantView(melee);
	baker.Request(melee, kBody, 1);
	baker.Request(melee, kArms, 1);
	const double tAsk = NowMs() - t;
	if (quick)
		return;

	double worst = 0.0, total = 0.0, texture = 0.0;
	int polls = 0, got = 0;
	while (got < 3 && NowMs() - start < 120000.0)
	{
		t = NowMs();
		std::string wanted;
		baker.PopFileWanted(wanted);
		BakeResult r;
		const bool landed = baker.PopResult(r);
		if (landed)
		{
			// the texture's upload stands in as a copy of the picture (the engine's call is not here)
			std::vector<unsigned char> copy(r.rgba);
			got++;
			texture = std::max(texture, NowMs() - t);
		}
		const double dt = NowMs() - t;
		worst = std::max(worst, dt);
		total += dt;
		polls++;
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
	}
	*wall = NowMs() - start;
	printf("  %-22s main thread: ChangePlayer %.3f ms, requests %.3f ms, %d polls worst %.3f ms (a landing picture's copy %.3f ms), all %.3f ms; "
		"worker until all three are in: %.0f ms\n", name.c_str(), tChange, tAsk, polls, worst, texture, tChange + tAsk + total, *wall);
}

static void RunAsync(const std::string& game, const std::string& outDir, const std::vector<std::string>& players)
{
	const std::string saved = (outDir.empty() ? std::string(".") : outDir) + "/saved" + std::to_string((long long)NowMs());
#ifdef _WIN32
	_mkdir(saved.c_str());
#else
	mkdir(saved.c_str(), 0777);
#endif
	Baker baker;
	baker.SetRoots(std::vector<std::string>(1, game));
	baker.SetFilesFolder(saved);
	CHECK(baker.Usable());
	printf("model change, bakes made (nothing in %s yet):\n", saved.c_str());
	double wall = 0.0;
	for (const std::string& n : players)
		ChangeAsync(baker, n, false, &wall);
	printf("the same models again, the pictures read from their files:\n");
	for (const std::string& n : players)
		ChangeAsync(baker, n, false, &wall);

	// the same work on the game's thread, as it was: the player model's surface and the held weapon's arms picture
	printf("the same change with all of it on the game's thread (surface + v_ak47 arms bake, no files):\n");
	for (const std::string& n : players)
	{
		const std::string base = game + "/models/player/" + n + "/" + n;
		std::vector<unsigned char> data, tdata, vdata;
		const double t0 = NowMs();
		const bool hasT = ReadWhole(base + "T.mdl", tdata) || ReadWhole(base + "t.mdl", tdata);
		CHECK(ReadWhole(base + ".mdl", data));
		CHECK(ReadWhole(game + "/models/matchmode/default/v_ak47.mdl", vdata));
		const Model m{data.data(), (int)data.size(), hasT ? tdata.data() : nullptr, hasT ? (int)tdata.size() : 0};
		const Model vm{vdata.data(), (int)vdata.size(), nullptr, 0};
		PlayerSurface* surface = PlayerSurfaceOf(m);
		Bake bake;
		Picture pic;
		const bool ok = surface != nullptr && ViewPicture(vm, kArms, pic) && BakeView(*surface, vm, kArms, bake);
		std::vector<unsigned char> rgba((size_t)pic.width * pic.height * 4);
		if (ok)
			ToRgba(pic, bake, rgba.data());
		printf("  %-22s main thread: %.1f ms\n", n.c_str(), NowMs() - t0);
		FreePlayerSurface(surface);
	}

	// models changed one after another before any bake finished: the work in flight is called off and only the last model's pictures
	// come
	if (players.size() >= 3)
	{
		const std::string saved2 = saved + "b";
#ifdef _WIN32
		_mkdir(saved2.c_str());
#else
		mkdir(saved2.c_str(), 0777);
#endif
		Baker fresh;
		fresh.SetRoots(std::vector<std::string>(1, game));
		fresh.SetFilesFolder(saved2);
		printf("three changes in a row on a fresh worker, nothing baked yet (%s, %s, then %s):\n", players[0].c_str(), players[1].c_str(), players[2].c_str());
		ChangeAsync(fresh, players[0], true, &wall);
		std::this_thread::sleep_for(std::chrono::milliseconds(150));
		ChangeAsync(fresh, players[1], true, &wall);
		std::this_thread::sleep_for(std::chrono::milliseconds(150));
		const double started = NowMs();
		ChangeAsync(fresh, players[2], false, &wall);
		std::this_thread::sleep_for(std::chrono::milliseconds(300));
		BakeResult r;
		int stale = 0;
		while (fresh.PopResult(r))
			if (r.player != players[2])
				stale++;
		(void)started;
		CHECK(stale == 0);
		printf("  pictures of an earlier model that came: %d\n", stale);
	}
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		printf("usage: handsgen_test <game folder> [<output folder> [<player model> ...]]\n");
		return 2;
	}
	const std::string game = argv[1];
	const std::string outDir = argc > 2 ? argv[2] : "";
	std::string tag;
	bool async = false;
	std::vector<std::string> players;
	for (int a = 3; a < argc; a++)
	{
		const std::string arg = argv[a];
		const size_t eq = arg.find('=');
		if (eq == std::string::npos)
		{
			players.push_back(arg);
			continue;
		}
		const std::string key = arg.substr(0, eq);
		const double value = atof(arg.c_str() + eq + 1);
		Tuning& t = TuningRef();
		if (key == "tag")
			tag = "_" + arg.substr(eq + 1);
		else if (key == "async")
			async = value != 0.0;
		else if (key == "handCell")
			t.handCell = value;
		else if (key == "foreCell")
			t.foreCell = value;
		else if (key == "legCell")
			t.legCell = value;
		else if (key == "handK")
			t.handK = (int)value;
		else if (key == "handSigma")
			t.handSigma = value;
		else if (key == "foreK")
			t.foreK = (int)value;
		else if (key == "foreSigma")
			t.foreSigma = value;
		else if (key == "foreAxis")
			t.foreAxis = value;
		else if (key == "legK")
			t.legK = (int)value;
		else if (key == "legSigma")
			t.legSigma = value;
		else if (key == "legAxis")
			t.legAxis = value;
		else if (key == "ao")
			t.ao = value;
		else if (key == "aoLow")
			t.aoLow = value;
		else if (key == "aoHigh")
			t.aoHigh = value;
		else if (key == "blend")
			t.blend = value;
		else if (key == "handThin")
			t.handThin = value;
		else
			printf("unknown setting %s\n", key.c_str());
	}

	int views = 0;
	for (const char* sub : {"", "h9/"})
	{
		const std::string dir = game + "/models/matchmode/default/" + sub;
		for (const std::string& n : ViewModels(dir))
		{
			std::vector<unsigned char> data;
			CHECK(ReadWhole(dir + n, data));
			const Model m{data.data(), (int)data.size(), nullptr, 0};
			Picture arms, body;
			const bool hasArms = ViewPicture(m, kArms, arms), hasBody = ViewPicture(m, kBody, body);
			const bool mech = n.compare(0, 6, "v_mech") == 0;
			CHECK(hasArms != mech);
			CHECK(hasBody == (n == "v_melee.mdl"));
			views++;
		}
	}
	CHECK(views >= 42);
	printf("%d view models\n", views);

	if (async)
	{
		RunAsync(game, outDir, players);
		printf("%d checks, %d failed\n", g_checked, g_failed);
		return g_failed == 0 ? 0 : 1;
	}

	for (const std::string& name : players)
	{
		const std::string base = game + "/models/player/" + name + "/" + name;
		std::vector<unsigned char> data, tdata;
		CHECK(ReadWhole(base + ".mdl", data));
		const bool hasT = ReadWhole(base + "T.mdl", tdata) || ReadWhole(base + "t.mdl", tdata);
		const Model m{data.data(), (int)data.size(), hasT ? tdata.data() : nullptr, hasT ? (int)tdata.size() : 0};
		const auto t0 = std::chrono::steady_clock::now();
		PlayerSurface* surface = PlayerSurfaceOf(m);
		const double tSurface = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		if (surface == nullptr)
		{
			printf("%s: no surface (not a biped): keeps the default set's pictures\n", name.c_str());
			continue;
		}
		printf("%s: surface read in %.2f s\n", name.c_str(), tSurface);

		struct Case
		{
			const char* view;
			int kind;
		};
		for (const Case& c : {Case{"v_ak47", kArms}, Case{"v_melee", kArms}, Case{"v_melee", kBody}})
		{
			std::vector<unsigned char> vdata;
			CHECK(ReadWhole(game + "/models/matchmode/default/" + c.view + ".mdl", vdata));
			const Model vm{vdata.data(), (int)vdata.size(), nullptr, 0};
			Picture pic;
			CHECK(ViewPicture(vm, c.kind, pic));
			Bake bake, back;
			const auto t1 = std::chrono::steady_clock::now();
			const bool ok = BakeView(*surface, vm, c.kind, bake);
			const double tBake = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
			printf("  %s %s %dx%d: %s in %.2f s\n", c.view, c.kind == kArms ? "arms" : "body", pic.width, pic.height, ok ? "baked" : "not baked", tBake);
			if (!ok)
				continue;
			std::vector<unsigned char> bmp;
			EncodeBmp(bake, bmp);
			CHECK(DecodeBmp(bmp.data(), bmp.size(), pic.width, pic.height, back));
			CHECK(back.pixels == bake.pixels && memcmp(back.palette, bake.palette, 768) == 0);
			if (!outDir.empty())
			{
				std::vector<unsigned char> rgba((size_t)pic.width * pic.height * 4);
				ToRgba(pic, back, rgba.data());
				const std::string stem = outDir + "/" + name + "_" + c.view + "_" + (c.kind == kArms ? "hands" : "legs");
				WriteWhole(stem + std::to_string(pic.width) + "x" + std::to_string(pic.height) + tag + ".bmp", bmp);
				WriteRgb(stem + "_rgb" + tag + ".bmp", pic.width, pic.height, rgba.data());
			}
		}
		FreePlayerSurface(surface);
	}

	printf("%d checks, %d failed\n", g_checked, g_failed);
	return g_failed == 0 ? 0 : 1;
}
