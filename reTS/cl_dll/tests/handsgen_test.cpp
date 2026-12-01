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
// A <name>=<number> changes one of the rules' numbers (Tuning in h9_handsgen.h: handCell, handK, handSigma, foreCell, foreK, foreSigma,
// foreAxis, legCell, legK, legSigma, legAxis, ao, aoLow, aoHigh, blend, handThin), and tag=<text> ends the file names with _<text>, to compare settings.
#include "../h9_handsgen.h"

#include <chrono>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#ifdef _WIN32
#include <io.h>
#else
#include <dirent.h>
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

static bool ReadFile(const std::string& path, std::vector<unsigned char>& out)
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

static void WriteFile(const std::string& path, const std::vector<unsigned char>& data)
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
	WriteFile(path, out);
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
			CHECK(ReadFile(dir + n, data));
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

	for (const std::string& name : players)
	{
		const std::string base = game + "/models/player/" + name + "/" + name;
		std::vector<unsigned char> data, tdata;
		CHECK(ReadFile(base + ".mdl", data));
		const bool hasT = ReadFile(base + "T.mdl", tdata) || ReadFile(base + "t.mdl", tdata);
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
			CHECK(ReadFile(game + "/models/matchmode/default/" + c.view + ".mdl", vdata));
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
				WriteFile(stem + std::to_string(pic.width) + "x" + std::to_string(pic.height) + tag + ".bmp", bmp);
				WriteRgb(stem + "_rgb" + tag + ".bmp", pic.width, pic.height, rgba.data());
			}
		}
		FreePlayerSurface(surface);
	}

	printf("%d checks, %d failed\n", g_checked, g_failed);
	return g_failed == 0 ? 0 : 1;
}
