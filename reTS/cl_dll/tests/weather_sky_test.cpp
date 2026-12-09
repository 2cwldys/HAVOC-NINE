// The weather's check at map start, over real maps (h9_weather_sky.h): weather_sky_test <folder of .bsp files> [only this map]
// Two maps are known: ts_lobby has a roof players reach (weather), ts_lobbyduel has sky only behind a window (none).
#include "../h9_weather_sky.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdio.h>

int main(int argc, char** argv)
{
	if (argc < 2)
		return 2;
	int bad = 0, known = 0;
	double worst = 0;
	std::vector<std::filesystem::path> files;
	for (const auto& e : std::filesystem::directory_iterator(argv[1]))
		if (e.path().extension() == ".bsp" && (argc < 3 || e.path().stem() == argv[2]))
			files.push_back(e.path());
	std::sort(files.begin(), files.end());
	for (const auto& f : files)
	{
		std::ifstream in(f, std::ios::binary);
		std::vector<unsigned char> d((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
		const auto t0 = std::chrono::steady_clock::now();
		wxsky::Map m;
		wxsky::Result r;
		if (m.Load(d.data(), d.size()))
			r = m.Walk(20000);
		const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
		worst = std::max(worst, ms);
		const std::string name = f.stem().string();
		printf("%-32s %-8s places %6d%s under sky %6d = %5.1f%%  spawns %3d  %6.1f ms  sky %s\n", name.c_str(), !r.read ? "unread" : r.AnySky() ? "weather" : "NONE", r.places,
			r.cut ? "+" : " ", r.open, r.Share() * 100.0f, m.Spawns(), ms, m.Sky().c_str());
		if (name == "ts_lobby" || name == "ts_lobbyduel")
		{
			known++;
			if (!r.read || r.places < 50 || r.AnySky() != (name == "ts_lobby"))
			{
				printf("FAIL %s\n", name.c_str());
				bad++;
			}
		}
	}
	printf("%d maps, the slowest %.0f ms; the two known maps: %s\n", (int)files.size(), worst, known == 2 && bad == 0 ? "right" : known < 2 ? "not both here" : "WRONG");
	return bad;
}
