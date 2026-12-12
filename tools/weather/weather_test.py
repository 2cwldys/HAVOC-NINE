"""The weather's schedule without a game: h9_weather_calc.inc itself, turned into C++, run through a year.

  python weather_test.py <clang or g++> [folder for the build]      (more flags: CXXFLAGS)

Four places (Germany, Australia, Saudi Arabia, Singapore) and every zone: the season each month has, how often something
falls against the zone's table, no snow where it is never cold, how long a kind lasts, and how many messages a day it makes.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
# beside tools in the plugins' own folder, under src in the repository
INC = next((p for p in (os.path.join(HERE, "..", "..", *d, "include", "h9_weather_calc.inc") for d in ((), ("src",))) if os.path.exists(p)), None)


def to_cpp(t):
    t = re.sub(r"/\*.*?\*/", "", t, flags=re.S)
    t = re.sub(r"(?m)^#(if|endif|define _h9|\s*endinput).*$|^\s*#endinput.*$", "", t)
    t = re.sub(r"stock const (\w+)\[", r"static const int \1[", t)

    def head(m):
        args = ", ".join(a.replace("const ", "const int ") if a.startswith("const ") else "float &" + a[7:] if a.startswith("&Float:") else
                         "float " + a[6:] if a.startswith("Float:") else "int " + a for a in re.split(r",\s*", m[3]) if a)
        body = t[m.end():t.index("\n}", m.end())]
        return "static %s %s(%s)\n{" % ("float" if m[1] else "int" if "return" in body else "void", m[2], args)

    t = re.sub(r"stock (Float:)?(\w+)\(([^)]*)\)\s*\n\{", head, t)
    t = t.replace("new Float:", "float ").replace("new ", "int ")
    t = re.sub(r"(\d+\.\d+)(?!f)", r"\1f", t)
    assert "stock" not in t and "Float:" not in t, "something here is not turned into C++"
    return t


MAIN = r'''
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>
#define floatround_floor 0
static int floatround(float v, int) { return (int)floorf(v); }
static int Wx_Shr(int v, int n) { return (int)((unsigned)v >> n); }
static float Wx_Exp(float v) { return expf(v); }
static float Wx_Cos(float v) { return cosf(v); }
@CALC@
static int bad = 0;
static void check(const char* what, bool ok) { printf("  %s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad++; }
const char* KIND[] = {"clear","overcast","fog","drizzle","rain","storm","light snow","snow","blizzard","sandstorm","acid rain"};
const char* ZONE[] = {"polar","cold","temperate","oceanic","continental","mediterranean","desert","steppe","subtropical","monsoon","tropical"};
const int Y2027 = 1798761600; // 2027-01-01 00:00 UTC
static const int MDAYS[12] = {31,28,31,30,31,30,31,31,30,31,30,31};

struct Year { float share[12][WX_KINDS]; float temp[12]; int lo, hi; int messages; float meanrun; };

static Year Run(int zone, int south, float lon, int seed, int rate10, int years, bool sand = false)
{
	Year y; memset(&y, 0, sizeof y); y.lo = 99; y.hi = -99;
	int prev[WXO_SIZE], runs = 0, kind = -1, n = 0; memset(prev, 0, sizeof prev);
	for (int yr = 0; yr < years; yr++)
	{
		int t = Y2027 + yr * 365 * 86400;
		for (int m = 0; m < 12; m++)
		{
			int c = 0;
			for (int d = 0; d < MDAYS[m]; d++)
				for (int s = 0; s < 86400; s += 300, t += 300)
				{
					int o[WXO_SIZE];
					Wx_At(zone, south, lon, t, rate10, seed, o);
					if (sand) Wx_Sand(zone, south, t, rate10, seed, o);
					y.share[m][o[WXO_KIND]]++; y.temp[m] += o[WXO_TEMP]; c++; n++;
					if (o[WXO_TEMP] < y.lo) y.lo = o[WXO_TEMP];
					if (o[WXO_TEMP] > y.hi) y.hi = o[WXO_TEMP];
					if (o[WXO_KIND] != kind) { runs++; kind = o[WXO_KIND]; }
					if (memcmp(o, prev, sizeof o)) { y.messages++; memcpy(prev, o, sizeof o); }
				}
			if (yr == years - 1)
				{ for (int k = 0; k < WX_KINDS; k++) y.share[m][k] /= c * years; y.temp[m] /= c * years; }
		}
	}
	y.meanrun = n * 5.0f / runs;
	y.messages /= 365 * years;
	return y;
}
static float Snow(const Year& y, int m) { return y.share[m][6] + y.share[m][7] + y.share[m][8]; }
static float Rain(const Year& y, int m) { return y.share[m][3] + y.share[m][4] + y.share[m][5]; }

int main()
{
	struct { const char* name; int zone, south; float lon; } P[4] = {
		{"Germany (temperate, north)", WXZ_TEMPERATE, 0, 10}, {"Australia (subtropical, south)", WXZ_SUBTROPICAL, 1, 148},
		{"Saudi Arabia (desert)", WXZ_DESERT, 0, 46}, {"Singapore (tropical)", WXZ_TROPICAL, 0, 104}};
	Year R[4];
	for (int i = 0; i < 4; i++)
	{
		R[i] = Run(P[i].zone, P[i].south, P[i].lon, 4711 + i, 10, 1);
		printf("%s: one year, every 5 minutes; %d to %d degrees; a kind lasts %.0f minutes; %d changes sent a day\n  month  temp", P[i].name, R[i].lo, R[i].hi, R[i].meanrun, R[i].messages);
		for (int k = 0; k < WX_KINDS; k++) printf(" %10s", KIND[k]);
		printf("\n");
		for (int m = 0; m < 12; m++)
		{
			printf("  %5d %5.1f", m + 1, R[i].temp[m]);
			for (int k = 0; k < WX_KINDS; k++) printf(" %9.1f%%", R[i].share[m][k] * 100);
			printf("\n");
		}
	}
	float wj = Snow(R[0],0)+Snow(R[0],1)+Snow(R[0],11), sj = Snow(R[0],5)+Snow(R[0],6)+Snow(R[0],7);
	check("Germany: snow in winter, none from June to August", wj > 0.05f && sj == 0);
	check("Australia: January is warmer than July", R[1].temp[0] > R[1].temp[6] + 10);
	float any = 0; for (int i = 2; i < 4; i++) for (int m = 0; m < 12; m++) any += Snow(R[i], m);
	check("no snow in the desert or the tropics in the whole year", any == 0);
	float dr = 0, tr = 0; for (int m = 0; m < 12; m++) { dr += Rain(R[2], m) / 12; tr += Rain(R[3], m) / 12; }
	check("rain is rare in the desert (under 5% of the time) and common in the tropics (over 15%)", dr < 0.05f && tr > 0.15f);
	check("a kind lasts between 20 minutes and 5 hours on average", R[0].meanrun > 20 && R[0].meanrun < 300);
	check("at most 288 changes a day (one every 5 minutes)", R[0].messages <= 288);

	printf("every zone over 20 years against its table (share of the time something falls, percent):\n");
	for (int z = 0; z < WXZ_COUNT; z++)
	{
		Year y = Run(z, 0, 0, 900 + z, 10, 20);
		float got = 0, want = 0;
		for (int m = 0; m < 12; m++) { got += (Rain(y, m) + Snow(y, m)) * 100 / 12; want += WX_WET[z * 12 + m] / 12.0f; }
		bool ok = fabsf(got - want) < 2.0f + want * 0.15f;
		printf("  %s %-14s table %5.1f  got %5.1f  lowest %d highest %d\n", ok ? "ok  " : "FAIL", ZONE[z], want, got, y.lo, y.hi);
		if (!ok) bad++;
	}

	int a[WXO_SIZE], b[WXO_SIZE], same = 1, jump = 0;
	for (int t = Y2027; t < Y2027 + 86400 * 30; t += 60)
	{
		Wx_At(2, 0, 10, t, 10, 5, a); Wx_At(2, 0, 10, t, 10, 5, b);
		if (memcmp(a, b, sizeof a)) same = 0;
		if (t > Y2027) { Wx_At(2, 0, 10, t - 60, 10, 5, b); if (abs(a[WXO_COVER] - b[WXO_COVER]) > 90 || abs(a[WXO_TEMP] - b[WXO_TEMP]) > 2) jump++; }
	}
	check("the same moment has the same weather", same);
	printf("  (%d of 43200 minutes with a big step in cloud or temperature)\n", jump);
	check("from one minute to the next the sky changes softly", jump < 43);
	Year q = Run(2, 0, 10, 5, 100, 1), n = Run(2, 0, 10, 5, 10, 1);
	printf("  a kind lasts %.0f minutes at rate 1 and %.0f at rate 10\n", n.meanrun, q.meanrun);
	check("a higher rate changes the weather faster", q.meanrun < n.meanrun / 3);
	int ok = 1;
	for (int k = 0; k < WX_KINDS; k++) for (int t0 = -30; t0 < 40; t0 += 5)
	{
		int o[WXO_SIZE] = {0, 0, 0, 0, t0, 60, 0, 0};
		Wx_Make(k, o);
		if (o[WXO_KIND] != k || (k >= 6 && k <= 8 && o[WXO_TEMP] > 0) || (((k >= 3 && k <= 5) || k == WX_ACIDRAIN) && o[WXO_TEMP] < 1) || (k >= 3) != (o[WXO_STRENGTH] > 0)) ok = 0;
		int r[WXO_SIZE], s[WXO_SIZE]; memcpy(r, o, sizeof o); memcpy(s, o, sizeof o);
		Wx_Hold(WX_HOLD_RAIN, r); Wx_Hold(WX_HOLD_SNOW, s);
		if ((r[WXO_KIND] < 3 || r[WXO_KIND] > 5) && r[WXO_KIND] != WX_ACIDRAIN) ok = 0; // acid rain is rain
		if (s[WXO_KIND] < 6 || s[WXO_KIND] > 8) ok = 0;
	}
	check("every kind can be set by hand; a map's own rain holds it to rain, its own snow to snow", ok);
	printf("a sand map (sandstorms turned on): the share of the time, percent\n");
	float all[WXZ_COUNT], warmest = 0, coldest = 0, other = 0, lasts = 0;
	for (int z = 0; z < WXZ_COUNT; z++)
	{
		Year y = Run(z, 0, 0, 900 + z, 10, 8, true);
		all[z] = 0;
		for (int m = 0; m < 12; m++) { all[z] += y.share[m][WX_SANDSTORM] * 100 / 12; for (int k = 1; k < WX_SANDSTORM; k++) other += y.share[m][k]; }
		printf("  %-14s storm %4.1f  in January %4.1f  in July %4.1f\n", ZONE[z], all[z], y.share[0][WX_SANDSTORM] * 100, y.share[6][WX_SANDSTORM] * 100);
		if (z == WXZ_DESERT) { warmest = y.share[6][WX_SANDSTORM]; coldest = y.share[0][WX_SANDSTORM]; }
	}
	int starts = 0, len = 0, longest = 0, shorter = 0, mins = 0, plain = 0, weak = 0, hazy = 0, clearm = 0;
	for (int t = Y2027; t < Y2027 + 86400 * 365; t += 60)
	{
		int o[WXO_SIZE];
		Wx_At(WXZ_DESERT, 0, 46, t, 10, 77, o);
		int wind = o[WXO_WIND], fell = o[WXO_KIND] >= WX_DRIZZLE;
		Wx_Sand(WXZ_DESERT, 0, t, 10, 77, o);
		if (o[WXO_KIND] == WX_SANDSTORM)
		{
			len++; mins++;
			if (fell || o[WXO_THUNDER] || o[WXO_TINT] != WX_TINT_SAND || o[WXO_STRENGTH] < 100) plain++;
			if (wind < 68 || o[WXO_WIND] < 200) weak++; // 0.60 * 0.60 * 0.75 of 255
		}
		else
		{
			if (len) { starts++; longest = len > longest ? len : longest; if (len < 5) shorter++; }
			len = 0; clearm++; if (o[WXO_FOG] > 10) hazy++;
		}
	}
	lasts = starts ? (float)mins / starts : 0;
	printf("  in the desert: %d storms a year, %.0f minutes each, the longest %d, %d shorter than 5 minutes; hazy %d%% of the rest\n", starts, lasts, longest, shorter, hazy * 100 / clearm);
	int rare = 1; for (int z = 0; z < WXZ_COUNT; z++) if (all[z] < 1.0f || all[z] > 8.0f) rare = 0;
	check("sandstorms are rare everywhere (1 to 8% of the time), and nothing but them and a clear sky is there", rare && other == 0);
	check("more of them in the desert's summer than in its winter", warmest > coldest);
	check("one lasts 10 to 45 minutes on average and at most 60", lasts >= 10 && lasts <= 45 && longest <= 60);
	check("only in a strong wind, never with rain or thunder", plain == 0 && weak == 0 && mins > 0);
	int s1[WXO_SIZE] = {WX_SANDSTORM, 255, 255, 255, 22, 255, 0, 0, 7}, c1[WXO_SIZE] = {WX_CLEAR, 0, 0, 0, 22, 0, 0, 0, 0};
	float sn = 0, we = 1, sn2 = 0, we2 = 1;
	for (int i = 0; i < 5; i++) { Wx_Ground(s1, 1, 1, sn, we); Wx_Ground(c1, 1, 1, sn2, we2); }
	check("a sandstorm lays no snow and dries faster than the sun", sn == 0 && we < we2);
	float snow = 0, wet = 0;
	int b1[WXO_SIZE] = {WX_BLIZZARD, 255, 255, 0, -5, 0, 0, 0}, cold[WXO_SIZE] = {WX_CLEAR, 0, 0, 0, -5, 0, 0, 0}, mild[WXO_SIZE] = {WX_CLEAR, 0, 0, 0, 6, 0, 0, 0};
	int st[WXO_SIZE] = {WX_STORM, 255, 255, 0, 18, 0, 0, 0}, sun[WXO_SIZE] = {WX_CLEAR, 0, 0, 0, 22, 0, 0, 0};
	int up = 0, gone = 0, soaked = 0, dried = 0;
	while (snow < 1 && up < 999) { Wx_Ground(b1, 1, 1, snow, wet); up++; }
	for (int i = 0; i < 60; i++) Wx_Ground(cold, 1, 1, snow, wet);
	float kept = snow;
	while (snow > 0 && gone < 999) { Wx_Ground(mild, 1, 1, snow, wet); gone++; }
	float melted = wet;
	wet = 0;
	while (wet < 1 && soaked < 999) { Wx_Ground(st, 1, 1, snow, wet); soaked++; }
	while (wet > 0 && dried < 999) { Wx_Ground(sun, 1, 1, snow, wet); dried++; }
	printf("  snow lies fully after %d minutes of blizzard, %.0f%% of it after an hour of frost, gone after %d minutes at 6 degrees;\n  water lies fully after %d minutes of storm and is dry after %d at 22 degrees\n", up, kept * 100, gone, soaked, dried);
	check("what lies on the ground builds up over minutes, stays in the frost, melts to water, dries", up >= 20 && up <= 30 && kept > 0.9f && gone > 15 && gone < 60 && melted > 0.2f && soaked >= 3 && soaked <= 8 && dried > 10 && dried < 45);
	printf("%s\n", bad ? "FAILED" : "ALL PASSED");
	return bad != 0;
}
'''


def main():
    if INC is None:
        sys.exit("h9_weather_calc.inc is neither in include nor in src/include")
    cxx = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else HERE
    src, exe = os.path.join(out, "weather_test.cpp"), os.path.join(out, "weather_test.exe")
    with open(INC, encoding="ascii") as f:
        calc = to_cpp(f.read())
    with open(src, "w", encoding="ascii") as f:
        f.write(MAIN.replace("@CALC@", calc))
    subprocess.run([cxx, "-O2", "-fwrapv", "-w", *os.environ.get("CXXFLAGS", "").split(), src, "-o", exe], check=True)
    sys.exit(subprocess.run([exe]).returncode)


if __name__ == "__main__":
    main()
