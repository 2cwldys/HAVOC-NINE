// What lies on the ground and on people, the client's arithmetic without a game (h9_weather_ground_calc.h, h9_weather_body_calc.h): how much is covered, the
// steps, how long a print lasts; how snow and water come to a body and leave it.
#include "../h9_weather_ground_calc.h"
#include "../h9_weather_body_calc.h"
#include "../h9_weather_glass_calc.h"
#include "../h9_feet_calc.h"

#include <stdio.h>
#include <filesystem>
#include <string>
#include <vector>

using namespace wxground;

static int bad = 0;
static void Check(const char* what, bool ok)
{
	printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
	bad += !ok;
}

static float Life(float falling, float temp, bool match)
{
	Print p;
	p.deep = 1;
	float t = 0;
	for (; p.Shows(match) > 0 && t < 2000; t += 0.02f)
		p.Age(0.02f, falling, temp, match);
	return t;
}

// Seconds of this at 50 frames a second.
static void Live(wxbody::Body& b, float& t, V3& at, float seconds, float speed, bool open, float snow, float rain, float temp)
{
	b.around.snow = snow;
	b.around.rain = rain;
	b.around.temp = temp;
	for (int i = 0; i < (int)(seconds * 50); i++)
	{
		t += 0.02f;
		at.x += speed * 0.02f;
		b.Go(at, t);
		if (t - b.asked > 0.3f || !b.known)
			b.Answer(open, t);
	}
}

static void Bodies()
{
	wxbody::Body b;
	float t = 10;
	V3 at(0, 0, 36);
	b.known = true; // somebody who has just come
	Live(b, t, at, 10, 0, true, 1, 0, -5);
	const float ten = b.cover.snow;
	Live(b, t, at, 50, 0, true, 1, 0, -5);
	const float minute = b.cover.snow;
	b.flakes = 0;
	Live(b, t, at, 10, 280, true, 1, 0, -5);
	const float ran = b.cover.snow, flakes = b.flakes;
	Live(b, t, at, 60, 0, true, 1, 0, -5);
	const float frost = b.cover.snow;
	Live(b, t, at, 60, 0, true, 0, 0, -5);
	const float stays = b.cover.snow;
	Live(b, t, at, 10, 0, false, 1, 0, -5);
	const float roof10 = b.cover.snow, melted = b.cover.water;
	Live(b, t, at, 50, 0, false, 1, 0, -5);
	printf("  snow in a blizzard: %.2f after 10 s, %.2f after 60 s, %.2f after 10 s of running (%.0f flakes), %.2f after 10 s under a roof (water %.2f), %.2f after 60 s\n", ten, minute, ran, flakes, roof10, melted, b.cover.snow);
	Check("it gathers, running shakes it off, the roof melts it", ten > 0.25f && minute > 0.9f && ran < 0.4f && flakes > 5 && roof10 < 0.5f * stays && b.cover.snow < 0.02f);
	Check("in frost without snowfall it stays on one who stands", stays > frost - 0.02f);
	Check("what melts is wet", melted > 0.1f);

	Live(b, t, at, 20, 0, true, 1, 0, -5);
	const float before = b.cover.snow;
	for (int i = 0; i < 40; i++) // up at 250, down again
	{
		t += 0.02f;
		at.z += i < 20 ? 5.0f : -5.0f;
		b.Go(at, t);
	}
	printf("  a jump: %.2f to %.2f\n", before, b.cover.snow);
	Check("a jump shakes a part off", b.cover.snow < 0.75f * before && b.cover.snow > 0.2f * before);
	b.Go(at + V3(3000, 0, 0), t + 0.02f);
	Check("none after a teleport", b.cover.snow == 0 && b.cover.water == 0);

	at.x += 3000;
	t += 0.02f;
	Live(b, t, at, 10, 0, true, 0, 1, 6);
	const float wet = b.cover.water;
	Live(b, t, at, 60, 0, false, 0, 1, 6);
	printf("  water in a storm: %.2f after 10 s, %.2f after a minute under a roof\n", wet, b.cover.water);
	Check("rain wets at once and dries slowly", wet > 0.7f && b.cover.water < 0.35f * wet && b.cover.water > 0.02f);

	wxbody::Cover one, many;
	wxbody::Around a;
	a.open = true;
	a.snow = 0.6f;
	one.Go(30, a);
	for (int i = 0; i < 3000; i++)
		many.Go(0.01f, a);
	Check("half a minute out of sight is as half a minute in sight", fabsf(one.snow - many.snow) < 0.01f);
	many.snow = 1;
	many.water = 0.5f;
	const int p = (int)many.Pack(1);
	Check("the renderer's number", (p & 255) == 255 && p >> 8 == 128 && p < 65536);
	many.sand = 0.25f;
	const int ps = (int)many.Pack(1);
	Check("sand is the third amount", (ps & 255) == 255 && (ps >> 8 & 255) == 128 && ps >> 16 == 64);

	wxbody::Cover still, running, roof, rain;
	wxbody::Around storm;
	storm.open = true;
	storm.sand = 1;
	still.Go(120, storm);
	storm.speed = 300;
	running.Go(120, storm);
	storm.speed = 0;
	storm.open = false;
	roof.sand = still.sand;
	roof.Go(120, storm);
	storm.open = true;
	storm.sand = 0;
	storm.rain = 1;
	rain.sand = still.sand;
	rain.Go(20, storm);
	printf("  sand after two minutes: %.2f standing, %.2f running, %.2f two minutes under a roof, %.2f after 20 s of rain\n", still.sand, running.sand, roof.sand, rain.sand);
	Check("a sandstorm covers who stands in it", still.sand > 0.7f);
	Check("running shakes sand off", running.sand < 0.5f * still.sand);
	Check("sand goes indoors, slowly", roof.sand < still.sand && roof.sand > 0.02f);
	Check("rain washes sand off", rain.sand < 0.1f * still.sand);
	Check("no sand without a sandstorm", many.Go(60, a) >= 0 && one.sand == 0);
}

// A house with a glass roof at 200, open ground round it, the sky at 2000.
struct GlassHouse : Tracer
{
	bool whole = true;
	static bool Under(const V3& p) { return fabsf(p.x) < 96 && fabsf(p.y) < 96; }
	bool Trace(const V3& a, const V3& b, V3& hit, bool& sky, bool& inside) override
	{
		inside = false;
		const bool up = b.z > a.z, roof = whole && Under(a) && (up ? a.z < 200 : a.z > 204);
		hit = V3(a.x, a.y, up ? (roof ? 200.0f : 2000.0f) : (roof ? 204.0f : 0.0f));
		sky = up && !roof;
		return true;
	}
	bool Water(const V3&) override { return false; }
};

static void Glass()
{
	GlassHouse h;
	static Field f;
	f.Clear();
	const V3 eye(10, 10, 64), in(32, 32, 100), over(32, 32, 260);
	for (int i = 0; i < 200; i++)
		f.Update(eye, (float)i, 8, h);
	const bool dry = !f.Falls(in), lands = f.Falls(over) && f.At(32, 32)->floor == 204.0f;
	Check("under whole glass it is dry, and on top of it the rain ends", dry && lands);
	h.whole = false;
	f.Ask(V3(-96, -96, 200), V3(96, 96, 204));
	f.Update(eye, 300, 16, h);
	Check("broken: the next look lets the rain in", f.Falls(in));
	h.whole = true;
	f.Ask(V3(-96, -96, 200), V3(96, 96, 204));
	f.Update(eye, 301, 16, h);
	Check("back again: dry", !f.Falls(in));

	wxglass::Pane roof;
	roof.index = 7;
	roof.lo = V3(-96, -96, 200);
	roof.hi = V3(96, 96, 204);
	roof.open = true;
	roof.flat = 1;
	wxglass::Pane window = roof;
	window.flat = 0;
	window.lo = V3(0, 0, 40);
	window.hi = V3(64, 4, 120);
	Check("a roof lies, a window does not", roof.Lies() && !window.Lies());
	float t = 10;
	roof.Here(t, 0.1f, 1);
	const int p = (int)roof.Pack(1, 0.5f, 0.25f);
	Check("the renderer's number", (p & 255) == 255 && (p >> 8 & 255) == 128 && p >> 16 == 64 && (float)(int)roof.Pack(1, 1, 1) == 16777215.0f);
	const int many = roof.Pieces(1), few = roof.Pieces(0.2f), pane = window.Pieces(1);
	printf("  out of a roof of 192 by 192: %d pieces with all on it, %d with a fifth; out of a window %d\n", many, few, pane);
	Check("more falls with more on it, little from a window, nothing from a clean one", many > few && few > 0 && pane > 0 && pane <= 5 && roof.Pieces(0) == 0);
	Check("one lost look breaks nothing", !roof.Missing(t += 0.1f, 0.1f) && !roof.broken);
	roof.Here(t += 0.1f, 0.1f, 1);
	roof.Missing(t += 0.1f, 0.1f);
	Check("gone for longer: broken, once", roof.Missing(t += 0.1f, 0.1f) && roof.broken && !roof.Missing(t += 0.1f, 0.1f) && roof.Pack(1, 1, 1) == 0);
	window.told = t;
	Check("what the game says shattered is broken at once", window.Missing(t + 0.05f, 0.05f));

	roof.floor = 0;
	const int n = wxglass::InHole(roof, wxglass::RAIN_THICK, 1);
	bool inside = true, moves = false;
	for (int k = 0; k < 400; k++)
		for (int i = 0; i < n; i++)
		{
			const V3 d = wxglass::DropInHole(roof, i, 5000.0 + k * 0.01, wxglass::RAIN_SPEED, 3);
			inside = inside && d.x >= -96 && d.x <= 96 && d.y >= -96 && d.y <= 96 && d.z >= 0 && d.z <= 200;
			moves = moves || d.z < 60;
		}
	printf("  through that hole: %d drops, %d flakes, %d grains at a time\n", n, wxglass::InHole(roof, wxglass::SNOW_THICK, 1), wxglass::InHole(roof, wxglass::SAND_THICK, 1));
	Check("the drops stay under the hole and reach the floor", n > 0 && inside && moves);

	const bool back = roof.Here(t += 5, 0.1f, 1);
	const float clean = roof.share;
	for (int i = 0; i < 450; i++)
		roof.Here(t += 0.1f, 0.1f, 1);
	const float half = roof.share;
	for (int i = 0; i < 600; i++)
		roof.Here(t += 0.1f, 0.1f, 1);
	Check("back: clean, half of it after 45 seconds, then all", back && clean == 0 && fabsf(half - 0.5f) < 0.02f && roof.share == 1);

	float sand = 0, minute = 0;
	for (int i = 0; i < 6000; i++)
	{
		sand = wxglass::SandLies(sand, 1, 0, 0.02f);
		if (i == 2999)
			minute = sand;
	}
	const float full = sand, later = wxglass::SandLies(sand, 0, 0, 120), washed = wxglass::SandLies(sand, 0, 1, 60);
	printf("  sand in a storm: %.2f after a minute, %.2f after two; two minutes later %.2f, after a minute of rain %.2f\n", minute, full, later, washed);
	Check("sand gathers, stays a while, and rain washes it off", minute > 0.6f && full > minute && later > 0.6f * full && washed < 0.1f);
}

// A studio model of one part whose mesh hangs on the bone `on` of two: as much of the file as the rule reads.
static std::vector<unsigned char> Mdl(const char* bone0, const char* bone1, int on, int verts = 30)
{
	std::vector<unsigned char> d(244 + 2 * 112 + 76 + 112 + verts, 0);
	const auto Put = [&](int at, int v) { memcpy(&d[at], &v, 4); };
	memcpy(&d[0], "IDST", 4);
	Put(140, 2), Put(144, 244), Put(204, 1), Put(208, 468);
	strcpy((char*)&d[244], bone0);
	strcpy((char*)&d[356], bone1);
	Put(468 + 64, 1), Put(468 + 72, 544);
	Put(544 + 80, verts), Put(544 + 84, 656);
	for (int i = 0; i < verts; i++)
		d[656 + i] = (unsigned char)on;
	return d;
}

// Whose model leaves prints (h9_feet_calc.h). `folder`: models/player, counted: every one of them leaves prints but the named ones.
static void Feet(const char* folder)
{
	using namespace h9feet;
	bool yes = true, no = true;
	for (const char* n : {"cm_truck", "fcm_sedan", "FCM_Sedan", "xx_cm_a", "v_car", "V_Car", "veh_tank", "my_veh_tank", "old-v_car", "models/player/fcm_x/fcm_x.mdl", "models\\player\\v_x\\v_x.mdl"})
		if (!VehicleName(n))
			yes = false, printf("  not taken for a vehicle: %s\n", n);
	for (const char* n : {"adv_guard", "dev_x", "V-Sniper", "V-NVA1", "vrd_recon", "hel_recon_mud", "gordon", "cmando", "moveh_x", "", "models/player/cm_pack/gordon.mdl", "models/v_x/gordon.mdl"})
		if (VehicleName(n))
			no = false, printf("  taken for a vehicle: %s\n", n);
	Check("a vehicle's name: cm_ anywhere (fcm_ too), v_ and veh_ at the start or after what is no letter, any case", yes);
	Check("adv_guard, dev_x, V-Sniper and a folder's name are none", no && !VehicleName(nullptr));
	const auto Leaves = [](const char* name, const std::vector<unsigned char>& d, bool player = true) { return LeavesPrints(name, d.data(), (int)d.size(), player); };
	const auto man = Mdl("Bip01", "Bip01 L Foot", 1), italian = Mdl("Bip01", "Bip01 SX Piede", 1), car = Mdl("Bip01", "Bip01 L Foot", 0), bike = Mdl("body", "handlebar", 1);
	Check("a man leaves prints, with English bones and with Italian ones", Leaves("gordon", man) && Leaves("soldier", italian));
	Check("a car on a man's skeleton leaves none: no mesh on its feet", !Leaves("sedan", car) && !Leaves("bike", bike));
	Check("a vehicle by its name leaves none, whatever its bones", !Leaves("models/player/fcm_x/fcm_x.mdl", man));
	Check("a monster is not judged by its bones", Leaves("models/h9/slug.mdl", car, false));
	auto broken = man;
	broken[544 + 82] = 0x7f; // far more vertices than the file holds
	Check("what cannot be read leaves prints as before: no model, a cut one, one without a mesh", LeavesPrints("gordon", nullptr, 0, true) && LeavesPrints("gordon", car.data(), 200, true) &&
		Leaves("gordon", broken) && Leaves("gordon", Mdl("Bip01", "Bip01 L Foot", 0, 0)));
	Check("no print in snow, sand or with wet boots then", PrintFor(FOOT_SNOW, false, Leaves("sedan", car)) == -1 && PrintFor(FOOT_SAND, false, Leaves("sedan", car)) == -1 &&
		PrintFor(FOOT_WET, false, Leaves("sedan", car)) == -1 && PrintFor(FOOT_SNOW, false, Leaves("gordon", man)) == PRINT_SNOW);
	if (folder == nullptr)
		return;
	int models = 0, byName = 0, none = 0, known = 0;
	for (const auto& dir : std::filesystem::directory_iterator(folder))
	{
		const std::string name = dir.path().filename().string();
		const std::filesystem::path file = dir.path() / (name + ".mdl");
		FILE* f = std::filesystem::exists(file) ? fopen(file.string().c_str(), "rb") : nullptr;
		if (f == nullptr)
			continue;
		std::vector<unsigned char> d((size_t)std::filesystem::file_size(file));
		const bool read = fread(d.data(), 1, d.size(), f) == d.size();
		fclose(f);
		models += read;
		byName += VehicleName(name.c_str());
		if (!read || Leaves(name.c_str(), d))
			continue;
		none++;
		known += name == "MCPDgunship" || name == "sentry";
		printf("  leaves no prints: %s\n", name.c_str());
	}
	printf("  player models: %d, a vehicle by the name %d, without prints %d\n", models, byName, none);
	Check("of the shipped player models only the gunship and the turret leave none", models > 400 && byName == 0 && none == 2 && known == 2);
}

int main(int argc, char** argv)
{
	Feet(argc > 1 ? argv[1] : nullptr);
	Bodies();
	Glass();
	float white[5], pud[5], last = -1, lastp = -1;
	bool more = true, morep = true;
	for (int i = 0; i < 5; i++)
	{
		const float v = i * 0.25f;
		int n = 0, p = 0, all = 0;
		for (float y = -6000; y < 6000; y += 37)
			for (float x = -6000; x < 6000; x += 37, all++)
			{
				n += SnowAt(x, y, v) > 0.5f;
				p += PuddleAt(x, y, v);
			}
		white[i] = 100.0f * n / all;
		pud[i] = 100.0f * p / all;
		printf("  lying %.2f: snow covers %.1f%%, puddles %.1f%%\n", v, white[i], pud[i]);
		more = more && white[i] >= last;
		morep = morep && pud[i] >= lastp;
		last = white[i];
		lastp = pud[i];
	}
	Check("no snow lies at 0, all is white at 1", white[0] == 0 && white[4] > 99.9f);
	Check("more snow covers more", more);
	Check("no puddles up to a quarter, 5 to 35% of the ground at 1", pud[0] == 0 && pud[1] == 0 && pud[4] > 5 && pud[4] < 35);
	Check("more water, more puddles", morep);

	Walker w;
	Step s;
	int steps = 0, left = 0;
	float t = 10;
	for (int i = 0; i <= 600; i++, t += 0.01f) // 6 seconds at 250 units a second
		if (w.Go(V3(i * 2.5f, 0, 36), t, 1, s))
		{
			steps++;
			left += s.left;
			if (fabsf(s.yaw) > 0.01f || fabsf(fabsf(s.from.y) - 4.5f) > 0.01f || (s.from.y > 0) != s.left || fabsf(s.speed - 250) > 5)
				bad++;
		}
	printf("  %d steps over 1500 units, %d left\n", steps, left);
	Check("a step every 36 units, left and right in turn, beside his way", steps >= 40 && steps <= 42 && left >= steps / 2 && left <= steps / 2 + 1 && bad == 0);
	Check("no step where he appears somewhere else", !w.Go(V3(5000, 0, 36), t, 1, s) && !w.Go(V3(5030, 0, 36), t + 0.01f, 1, s));
	steps = 0;
	for (int i = 0; i < 500; i++)
		steps += w.Go(V3(5030, 0, 36), t + 0.02f + i * 0.01f, 1, s);
	Check("no steps of one who stands", steps == 0);

	const float still = Life(0, -5, false), blizzard = Life(1, -5, false), light = Life(0.3f, -2, false), thaw = Life(0, 6, false), match = Life(0, -5, true);
	printf("  a print lasts %.0f s in frost, %.0f s in light snow, %.0f s in a blizzard, %.0f s at 6 degrees, %.0f s in a match\n", still, light, blizzard, thaw, match);
	Check("it fills faster the more falls", blizzard < 45 && light > blizzard && still > light && still <= 601);
	Check("it melts", thaw < still);
	Check("in a match 12 seconds", match > 11.5f && match < 12.1f);

	float v = 0;
	for (int i = 0; i < 4500; i++)
		v = Follow(v, 0.5f, 0.01f);
	Check("half of it in 45 seconds, and it stays there", fabsf(v - 0.5f) < 0.01f && Follow(0.5f, 0.5f, 1) == 0.5f && Follow(1, 0, 9) < 0.91f);
	printf("prints of every footing, and splashes\n");
	{
		// a place in the open where snow lies at 0.8, one where sand does, a puddle at 0.8 water, and one dry
		float sx = 0, sy = 0, ax = 0, ay = 0, px = 0, py = 0;
		bool snowy = false, sandy = false, wet = false;
		for (int i = 0; i < 4000 && !(snowy && sandy && wet); i++)
		{
			const float x = (float)(i % 63) * 97.0f, y = (float)(i / 63) * 89.0f;
			if (!snowy && SnowAt(x, y, 0.8f) > 0.5f)
				sx = x, sy = y, snowy = true;
			if (!sandy && SandAt(x, y, 0.8f, 0.0f) > 0.5f)
				ax = x, ay = y, sandy = true;
			if (!wet && PuddleAt(x, y, 0.8f))
				px = x, py = y, wet = true;
		}
		Check("snow, sand and a puddle are found to step on", snowy && sandy && wet);
		Check("a step on snow presses a snow print; with no snow lying, or under a roof, none", FootAt(sx, sy, true, 0.8f, 0, 0, 0) == FOOT_SNOW &&
			FootAt(sx, sy, true, 0, 0, 0, 0) == FOOT_NONE && FootAt(sx, sy, false, 0.8f, 0, 0, 0) == FOOT_NONE);
		Check("a step on sand ground leaves a sand print", FootAt(ax, ay, true, 0, 0.8f, 0, 0) == FOOT_SAND && FootAt(ax, ay, true, 0, 0, 0, 0) == FOOT_NONE);
		Check("a step in a puddle wets the boots and leaves no print there", FootAt(px, py, true, 0, 0, 0.8f, 0) == FOOT_PUDDLE &&
			PrintFor(FOOT_PUDDLE, false, true) == -1);

		// out of the puddle, indoors: WET_STEPS wet prints, each fainter, then none
		int wetSteps = WET_STEPS, prints = 0;
		float first = 0, last = 0;
		for (int step = 0; step < 30; step++)
		{
			const int foot = FootAt(5000, 5000, false, 0, 0, 0, wetSteps);
			if (PrintFor(foot, false, true) == PRINT_WET)
			{
				const float s = WetStrength(wetSteps);
				first = prints == 0 ? s : first;
				last = s;
				prints++;
			}
			if (foot == FOOT_WET)
				wetSteps--;
		}
		printf("  a puddle gives %d wet prints, %.2f to %.2f strong\n", prints, first, last);
		Check("a puddle gives 8 to 12 wet steps, carried indoors, the first the strongest", prints >= 8 && prints <= 12 && first > last && last > 0.25f);
		Print w;
		w.kind = PRINT_WET;
		w.deep = 1;
		w.strength = 1;
		float t = 0;
		for (; w.Shows(false) > 0 && t < 600; t += 0.1f)
			w.Age(0.1f, 0, 15, false);
		Print h = Print();
		h.kind = PRINT_WET;
		h.deep = 1;
		h.strength = 1;
		float hot = 0;
		for (; h.Shows(false) > 0 && hot < 600; hot += 0.1f)
			h.Age(0.1f, 0, 35, false);
		printf("  a wet print dries in %.0f s at 15 degrees, %.0f s at 35\n", t, hot);
		Check("a wet print dries in about a minute, faster in heat", t > 40 && t < 90 && hot < 0.7f * t);
		Check("where the rain falls on it a wet print shows less, but plainly; indoors in full", UnderRain(true, 0.8f) > 0.5f && UnderRain(true, 0.8f) < 0.8f && UnderRain(false, 0.8f) == 1.0f);
		{
			// dead or spectating: no prints and nothing kept; back on his feet: clean
			Walker d;
			d.wet = 7;
			d.acid = 0.5f;
			d.index = 1;
			d.seen = 50;
			d.falling = 49;
			Check("on his feet only when alive, not spectating, on the ground and out of water", OnFoot(100, 0, 1, 0) && !OnFoot(0, 0, 1, 0) && !OnFoot(100, 1, 1, 0) &&
				!OnFoot(100, 2, 1, 0) && !OnFoot(100, 0, 0, 0) && !OnFoot(100, 0, 1, 1));
			Check("dead or spectating, nothing of his feet is kept", !Lives(0, 0) && !Lives(100, 1) && Lives(100, 0));
			d = Walker(); // what ForgetWalker does
			Check("after a death a walker has no wet boots, no acid, no old place or fall", d.wet == 0 && d.acid == 0 && d.index == 0 && d.falling < -50 && d.gone == 0);
			Step sd;
			Check("and its first frame after the respawn makes no step, even a long way from where he died", !d.Go(V3(900, 900, 36), 60, 1, sd) && !d.Go(V3(900, 900, 36), 60.01f, 1, sd));
			Check("a body not seen for a second starts clean when seen again; a seen one does not", Gone(60, 58) && !Gone(60, 59.5f) && Gone(10, 11));
			bool prints = false;
			for (int i = 0; i < 20; i++) // dead: the foot's place is never asked for: FootAt with the wet steps 0 and nothing lying makes no print
				prints = prints || PrintFor(FootAt(5000, 5000, false, 0, 0, 0, d.wet), false, true) >= 0;
			Check("no prints after death: wet 0 and nothing lying", !prints);
		}
		Check("the first wet print is strong and the tenth still clearly there", WetStrength(WET_STEPS) > 0.99f && WetStrength(1) > 0.5f);
		Check("a remote player whose solid is 0 still walks; a dead body, a hidden one and a monster that does not step do not", BodyWalks(true, 0, false, false, false) && BodyWalks(true, 3, false, false, false) &&
			!BodyWalks(true, 0, true, false, false) && !BodyWalks(true, 0, false, true, false) && BodyWalks(false, 0, false, false, true) && !BodyWalks(false, 0, false, false, false));
		float clean[3], acid[3];
		WetColour(0, clean);
		WetColour(1, acid);
		Check("acid rain's wet prints are tinted yellow-green", acid[1] > clean[1] + 0.08f && acid[1] > acid[2] + 0.1f && acid[0] > acid[2]);
		Check("bloody boots print blood, not snow or water", PrintFor(FOOT_SNOW, true, true) == -1 && PrintFor(FOOT_WET, true, true) == -1 && PrintFor(FOOT_SNOW, false, true) == PRINT_SNOW);
		Check("cl_h9_footprints 0 stops them", PrintFor(FOOT_SNOW, false, false) == -1 && PrintFor(FOOT_SAND, false, false) == -1 && PrintFor(FOOT_WET, false, false) == -1);
		int next = 0, most = 0;
		for (int i = 0; i < 5000; i++)
		{
			const int k = NextPrint(next, 256);
			most = k > most ? k : most;
		}
		Check("the list of prints stays bounded", most == 255);
		Print a;
		a.kind = PRINT_SAND;
		a.deep = 0.8f;
		Print b = a;
		float still = 0, storm = 0;
		for (; a.Shows(false) > 0 && still < 2000; still += 0.1f)
			a.Age(0.1f, 0, 20, false, 0, 0);
		for (; b.Shows(false) > 0 && storm < 2000; storm += 0.1f)
			b.Age(0.1f, 0, 20, false, 300, 1);
		printf("  a sand print lasts %.0f s in still air, %.0f s in a sandstorm\n", still, storm);
		Check("wind and a sandstorm smooth sand prints away faster", storm < 0.25f * still && storm > 5);

		const float crouch = h9gore::SplashStrength(80, true, false), walk = h9gore::SplashStrength(150, false, false), run = h9gore::SplashStrength(250, false, false),
					land = h9gore::SplashStrength(0, false, true);
		printf("  splashes: crouched %.2f (%d drops), walking %.2f (%d), running %.2f (%d), landing %.2f (%d)\n", crouch, h9gore::SplashDrops(crouch), walk,
			h9gore::SplashDrops(walk), run, h9gore::SplashDrops(run), land, h9gore::SplashDrops(land));
		Check("a step in a puddle splashes; on dry ground or snow it does not", SplashFor(FOOT_PUDDLE, walk, true) > 0 && SplashFor(FOOT_NONE, walk, true) == 0 &&
			SplashFor(FOOT_SNOW, run, true) == 0);
		Check("running splashes more than walking, crouching almost none, a landing most", SplashFor(FOOT_PUDDLE, run, true) > SplashFor(FOOT_PUDDLE, walk, true) &&
			SplashFor(FOOT_PUDDLE, crouch, true) <= 1 && land >= run);
		Check("cl_h9_splashes 0 stops them", SplashFor(FOOT_PUDDLE, run, false) == 0);

		Walker j;
		Step s;
		float tt = 0;
		V3 at(0, 0, 100);
		j.Go(at, tt, 1, s);
		bool landed = false;
		for (int i = 1; i <= 40 && !landed; i++)
		{
			tt += 0.02f;
			at.z = i < 20 ? 100.0f - 8.0f * i : 0.0f; // falls 400 units a second, then stands
			landed = j.Go(at, tt, 1, s) && s.landing;
		}
		Check("a landing from a jump is a step at once", landed);

		// steps standing, walking, running and crouched, at 60 and 144 frames a second: a step every stride, whatever the speed or the frame rate
		{
			const float speeds[] = {70.0f, 135.0f, 250.0f, 320.0f}; // crouched, walking, running, sprinting
			const float rates[] = {1.0f / 60.0f, 1.0f / 144.0f};
			const float size[] = {1.0f, 1.0f, 1.0f, 1.0f};
			bool all = true;
			for (int k = 0; k < 4; k++)
				for (float dtf : rates)
				{
					Walker m;
					m.index = 3;
					Step sm;
					int n = 0;
					const float run = 2000.0f; // units walked
					float tm = 5, x = 0;
					for (; x < run; x += speeds[k] * dtf, tm += dtf)
						n += m.Go(V3(x, 0, 36 - (k == 0 ? 18.0f : 0.0f)), tm, size[k], sm);
					const int want = (int)(run / 36.0f);
					printf("  %.0f units a second at %.0f fps: %d steps (%d walked)\n", speeds[k], 1.0f / dtf, n, want);
					all = all && n >= want - 2 && n <= want + 1;
				}
			Check("standing walking, running and crouched steps all come, one in 36 units, at 60 and 144 frames a second", all);
		}

		// a remote foot far from the camera finds a puddle through the same open-sky columns, and a puddle smaller than a stride between two steps still wets him
		{
			struct Flat : Tracer
			{
				bool Trace(const V3& from, const V3& to, V3& hit, bool& sky, bool& inside) override
				{
					inside = from.z <= 0 || from.z >= 2000;
					sky = to.z > from.z;
					hit = V3(from.x, from.y, to.z > from.z ? 2000.0f : 0.0f);
					return true;
				}
				bool Water(const V3&) override { return false; }
			} flat;
			static Field fld;
			fld.Clear();
			const V3 eye(0, 0, 64);
			for (int i = 0; i < 400; i++)
				fld.Update(eye, i / 60.0f, 8, flat);
			float fx = 0, fy = 0, cx = 0, cy = 0;
			bool far = false, small = false;
			for (int i = 0; i < 40000 && !(far && small); i++)
			{
				const float x = -650.0f + (float)(i % 200) * 6.5f, y = -650.0f + (float)(i / 200) * 6.5f;
				if (!far && sqrtf(x * x + y * y) > 450 && sqrtf(x * x + y * y) < 690 && PuddleAt(x, y, 0.8f))
					fx = x, fy = y, far = true;
				if (!small && PuddleAt(x, y, 0.8f) && !PuddleAt(x - 18, y, 0.8f) && !PuddleAt(x + 18, y, 0.8f) && !PuddleAt(x - 18, y + 5, 0.8f) && !PuddleAt(x + 18, y + 5, 0.8f) &&
					!PuddleAt(x - 18, y - 5, 0.8f) && !PuddleAt(x + 18, y - 5, 0.8f) && !PuddleAt(x - 23, y, 0.8f) && !PuddleAt(x + 23, y, 0.8f) && !PuddleAt(x - 13, y, 0.8f) &&
					!PuddleAt(x + 13, y, 0.8f) && !PuddleAt(x - 18, y - 0, 0.8f))
					cx = x, cy = y, small = true;
			}
			Check("a far puddle and one smaller than a stride are found to step on", far && small);
			Check("a remote foot 450 to 700 units from the camera has the open sky over it, with the ground 30 under the column's floor too",
				fld.Shows(V3(fx, fy, 4), 40.0f) && fld.Shows(V3(fx, fy, -30), 40.0f));
			Check("and steps in the puddle there, as a foot beside the camera does", FootAcross(fx, fy, false, 0, 0, fld.Shows(V3(fx, fy, 4), 40.0f), 0, 0, 0.8f, 0) == FOOT_PUDDLE);
			Check("a puddle a stride wide between two steps wets him", FootAt(cx - 18, cy, true, 0, 0, 0.8f, 0) != FOOT_PUDDLE && FootAt(cx + 18, cy, true, 0, 0, 0.8f, 0) != FOOT_PUDDLE &&
				FootAcross(cx + 18, cy, true, cx - 18, cy, true, 0, 0, 0.8f, 0) == FOOT_PUDDLE);
			Check("no puddles lie at 0.2 water, under a roof, or in snow", FootAcross(fx, fy, true, fx - 30, fy, true, 0, 0, 0.2f, 0) != FOOT_PUDDLE &&
				FootAcross(fx, fy, true, fx - 30, fy, false, 0, 0, 0.8f, 0) != FOOT_PUDDLE && FootAcross(fx, fy, false, 0, 0, true, 0.9f, 0, 0.8f, 0) != FOOT_PUDDLE);
		}

		// somebody else's walker (entity 7, not this player's slot 0): the same steps, the same puddle, the same wet prints
		Walker o;
		o.index = 7;
		int puddles = 0, wetPrints = 0, other = 0;
		float to = 0;
		for (int i = 0; i <= 200; i++, to += 0.02f) // 4 seconds at 200 units a second, in the puddle, then on to the dry floor under a roof
		{
			const bool inPuddle = i < 40;
			Step so;
			if (!o.Go(V3(5.0f * i, 0, 36), to, 1, so)) // he runs on at 250 units a second; the foot's place is the puddle, then a floor under a roof
				continue;
			const int foot = FootAt(px, py, inPuddle, 0, 0, 0.8f, o.wet);
			if (foot == FOOT_PUDDLE)
			{
				o.wet = WET_STEPS;
				puddles++;
			}
			else
			{
				const int kind = PrintFor(foot, false, true);
				if (foot == FOOT_WET)
					o.wet--;
				wetPrints += kind == PRINT_WET;
				other += kind >= 0 && kind != PRINT_WET;
			}
		}
		printf("  another player: %d steps in the puddle, %d wet prints after, %d others\n", puddles, wetPrints, other);
		Check("another body's step in a puddle splashes and wets his boots, as this player's does", puddles > 0 && o.index == 7);
		Check("he then leaves wet prints, WET_STEPS of them and no more, and no other kind", wetPrints == WET_STEPS && other == 0 && o.wet == 0);
	}

	printf(bad ? "FAILED\n" : "ALL PASSED\n");
	return bad != 0;
}
