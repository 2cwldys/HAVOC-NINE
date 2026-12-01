// Runs the generated hands' rules (h9_handsgen.cpp) on the model files as they are on disk, with no game: every view model
// of the default set (models/matchmode/default and its h9 folder) for its arms and kicking body pictures, and each named
// player model for its colours, and checks:
//   - every v_ model but the Mech's (v_mech*) has an arms picture, v_melee also a body picture, the Mech's none;
//   - every player model named is read (a region with too few sampled texels is printed: it keeps the default colours);
//   - a generated picture read back from its BMP is the one written.
// With an output folder it writes, per player model, the generated pictures (<model>_<kind><w>x<h>.bmp, the 8-bit file
// the client saves) and each composed with v_ak47's and v_melee's labels (<model>_<view>_<kind>.bmp, 24-bit).
//   cmake --build <dir> --target handsgen_test --config Release
//   handsgen_test <game folder> [<output folder> [<player model> ...]]
#include "../h9_handsgen.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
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
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((dir + "\\v_*.mdl").c_str(), &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
			names.push_back(fd.cFileName);
		while (FindNextFileA(h, &fd));
		FindClose(h);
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

struct View
{
	std::string name;
	bool hasArms, hasBody;
	Picture arms, body;
};

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		printf("usage: handsgen_test <game folder> [<output folder> [<player model> ...]]\n");
		return 2;
	}
	const std::string game = argv[1];
	const std::string outDir = argc > 2 ? argv[2] : "";

	std::vector<View> views;
	for (const char* sub : {"", "h9/"})
	{
		const std::string dir = game + "/models/matchmode/default/" + sub;
		for (const std::string& n : ViewModels(dir))
		{
			std::vector<unsigned char> data;
			CHECK(ReadFile(dir + n, data));
			View v;
			v.name = std::string(sub) + n;
			const Model m{data.data(), (int)data.size(), nullptr, 0};
			v.hasArms = ViewPicture(m, kArms, v.arms);
			v.hasBody = ViewPicture(m, kBody, v.body);
			const bool mech = n.compare(0, 6, "v_mech") == 0;
			printf("%-24s arms %s  body %s\n", v.name.c_str(),
				v.hasArms ? (std::to_string(v.arms.slot) + " " + std::to_string(v.arms.width) + "x" + std::to_string(v.arms.height)).c_str() : "-",
				v.hasBody ? (std::to_string(v.body.slot) + " " + std::to_string(v.body.width) + "x" + std::to_string(v.body.height)).c_str() : "-");
			CHECK(v.hasArms != mech);
			CHECK(v.hasBody == (n == "v_melee.mdl"));
			views.push_back(v);
		}
	}
	CHECK(views.size() >= 42);

	for (int a = 3; a < argc; a++)
	{
		const std::string name = argv[a];
		const std::string base = game + "/models/player/" + name + "/" + name;
		std::vector<unsigned char> data, tdata;
		CHECK(ReadFile(base + ".mdl", data));
		const bool hasT = ReadFile(base + "T.mdl", tdata) || ReadFile(base + "t.mdl", tdata);
		const Model m{data.data(), (int)data.size(), hasT ? tdata.data() : nullptr, hasT ? (int)tdata.size() : 0};
		PlayerColours pc;
		CHECK(PlayerColoursOf(m, pc));
		static const char* names[] = {"", "skin", "sleeve", "pants", "boots"};
		for (int r = kSkin; r <= kBoots; r++)
		{
			const Stats& s = pc.region[r];
			printf("%s %-6s texels %6d  mean %3.0f %3.0f %3.0f  luma %3.0f  spread %3.0f  tone %3.0f %3.0f %3.0f\n", name.c_str(), names[r],
				s.n, s.mean[0], s.mean[1], s.mean[2], s.luma, s.spread, s.tone[0], s.tone[1], s.tone[2]);
			if (s.n < 24)
				printf("%s %-6s keeps the default set's colours\n", name.c_str(), names[r]);
		}

		for (const View& v : views)
		{
			if (v.name != "v_ak47.mdl" && v.name != "v_melee.mdl")
				continue;
			for (int kind = kArms; kind <= kBody; kind++)
			{
				const Picture& pic = kind == kArms ? v.arms : v.body;
				if (!(kind == kArms ? v.hasArms : v.hasBody))
					continue;
				Layers layers, back;
				MakeLayers(pic, kind, pc, layers);
				std::vector<unsigned char> bmp;
				EncodeBmp(layers, bmp);
				CHECK(DecodeBmp(bmp.data(), bmp.size(), pic.width, pic.height, back));
				CHECK(back.pixels == layers.pixels && memcmp(back.palette, layers.palette, 768) == 0);
				std::vector<unsigned char> rgba((size_t)pic.width * pic.height * 4);
				Compose(pic, kind, back, rgba.data());
				if (!outDir.empty())
				{
					const char* k = kind == kArms ? "hands" : "legs";
					char tag[64];
					snprintf(tag, sizeof(tag), "%s%dx%d", k, pic.width, pic.height);
					WriteFile(outDir + "/" + name + "_" + tag + ".bmp", bmp);
					WriteRgb(outDir + "/" + name + "_" + v.name.substr(0, v.name.size() - 4) + "_" + k + ".bmp", pic.width, pic.height, rgba.data());
				}
			}
		}
	}

	printf("%d checks, %d failed\n", g_checked, g_failed);
	return g_failed == 0 ? 0 : 1;
}
