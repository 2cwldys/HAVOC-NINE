// The sandstorm's numbers without a game: what the message gives, the fog's limits, the sky's veil, and how much of somebody far away its sand hides in a
// match, against the flakes of a blizzard, which are what a match already has.
#include "../h9_weather_sand_calc.h"

#include <stdio.h>

using namespace wx;

static int s_bad = 0;
static void Check(const char* what, bool ok)
{
	printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
	s_bad += ok ? 0 : 1;
}

// The mean alpha of the pictures modelling/make-weather-art.py makes: wx_flake, wx_snow, wx_sand, wx_streak.
const float MEAN_FLAKE = 0.22f, MEAN_SNOW = 0.01f, MEAN_SAND = 0.175f, MEAN_STREAK = 0.148f;

static float EdgeFade(const V3& p, const V3& eye, float half) { return 1.0f - Smooth(half * 0.7f, half, fmaxf(fabsf(p.x - eye.x), fabsf(p.y - eye.y))); }

// What an upright picture at `p`, half `w` wide and half `h` high, lets through of a look along +x from the eye to `far_`.
static float Through(const V3& p, const V3& eye, float far_, float w, float h, float alpha)
{
	const V3 to = p - eye;
	return to.x > 8.0f && to.x < far_ && fabsf(to.y) < w && fabsf(to.z) < h ? 1.0f - alpha : 1.0f;
}

const float MATCH_SNOW = 0.6f; // as h9_weather.cpp has it, with MAX_FLAKES 900 and MAX_SHEETS 150

static float Blizzard(float far_, int look)
{
	const Fall flakes = {360, 220, 300, 70, 0.5f, 9}, sheets = {900, 350, 550, 75, 0.3f, 0};
	const V3 eye(look * 37.0f, look * 91.0f, 64);
	const double t = look * 0.37;
	float out = 1;
	for (int i = 0; i < Count(900, MATCH_SNOW, 2); i++)
	{
		const Drop d = DropAt(flakes, 9, i, t, t * 200, 0, eye);
		const float size = 0.55f + 0.75f * (d.rnd & 255) / 255.0f;
		out *= Through(d.pos, eye, far_, size, size, 0.85f * MEAN_FLAKE * EdgeFade(d.pos, eye, flakes.half));
	}
	for (int i = 0; i < Count(150, MATCH_SNOW, 2); i++)
	{
		const Drop d = DropAt(sheets, 9 ^ 0x3c, i, t, t * 200, 0, eye);
		if (d.pos.x - eye.x > 260)
			out *= Through(d.pos, eye, far_, 70, 90, 0.30f * MEAN_SNOW * EdgeFade(d.pos, eye, sheets.half));
	}
	return out;
}

static float Sand(float far_, int look, bool match)
{
	const V3 eye(look * 37.0f, look * 91.0f, 64);
	const double t = look * 0.37;
	float out = 1;
	for (int i = 0; i < Count(wxsand::MAX_SHEETS, wxsand::Most(match), 2); i++)
	{
		const Drop d = DropAt(wxsand::SHEETS, 9 ^ 0x5d, i, t, t * 600, 0, eye);
		if (d.pos.x - eye.x > wxsand::SHEET_NEAR)
			out *= Through(d.pos, eye, far_, wxsand::SHEET_WIDE, wxsand::SHEET_HIGH, wxsand::SHEET_ALPHA * wxsand::Thin(match) * MEAN_SAND * EdgeFade(d.pos, eye, wxsand::SHEETS.half));
	}
	for (int i = 0; i < Count(wxsand::MAX_GRAINS, wxsand::Most(match), 2); i++)
	{
		const Drop d = DropAt(wxsand::GRAINS, 9 ^ 0x2b, i, t, t * 700, 0, eye);
		out *= Through(d.pos, eye, far_, 9, 0.5f, wxsand::GRAIN_ALPHA * MEAN_STREAK * EdgeFade(d.pos, eye, wxsand::GRAINS.half));
	}
	return out;
}

// The highest of the lowest twentieth of `n` numbers, which are moved to the front.
static float Worst(float* v, int n)
{
	for (int i = 0; i < n / 20; i++)
		for (int j = i + 1; j < n; j++)
			if (v[j] < v[i])
			{
				const float x = v[i];
				v[i] = v[j];
				v[j] = x;
			}
	return v[n / 20 - 1];
}

int main()
{
	printf("the message\n");
	const unsigned char b[MSG_BYTES] = {SANDSTORM, 255, 255, 255, 64 + 28, 230, 0, 80, 0, 9, 0, 0, TINT_SAND};
	const Message m = Decode(b);
	Check("a sandstorm: sand, and neither rain nor snow nor thunder", m.to.sand == 1 && m.to.rain == 0 && m.to.snow == 0 && m.to.thunder == 0 && m.to.tinted == 1);
	const State half = Blend(State(), m.to, 0.5f);
	Check("half way in, half of the sand and half of the colour", fabsf(half.sand - 0.5f) < 0.01f && fabsf(half.tinted - 0.5f) < 0.01f);
	for (int k = CLEAR; k < SANDSTORM; k++)
	{
		const unsigned char o[MSG_BYTES] = {(unsigned char)k, 255, 255, 255, 64, 0, 0, 0, 0, 9, 0, 0, 0};
		if (Decode(o).to.sand != 0 || (Decode(o).to.snow > 0) != (k >= SNOWLIGHT))
			Check("no other kind has sand", false);
	}

	printf("the fog\n");
	const float c[3] = {190, 155, 105};
	const FogLine thick = WeatherFog(1, true, c), sandMatch = WeatherFog(1, true, c, 1), rp = WeatherFog(1, false, c, 1), rpThick = WeatherFog(1, false, c);
	Check("in a match it is never thicker than the thickest other fog", sandMatch.start == thick.start && sandMatch.end == thick.end);
	Check("in a match at most a tenth at 1500 units and a quarter at 3000", sandMatch.At(1500) <= 0.101f && sandMatch.At(3000) <= 0.251f);
	printf("  (elsewhere all of it at %.0f units, a third at %.0f; the thickest other fog: %.0f)\n", rp.end, rp.start + (rp.end - rp.start) / 3, rpThick.end);
	Check("elsewhere thicker than the others, and somebody at 400 units is still seen well", rp.end < rpThick.end && rp.At(400) < 0.15f);
	Check("h9_weather_fog 0 leaves none", !WeatherFog(0, false, c, 1).On() && !WeatherFog(0, true, c, 1).On());

	printf("the sky\n");
	Check("the veil covers the sky from the horizon up, never all of it, and goes with the sand", wxsand::Veil(1, 0) > 0.9f && wxsand::Veil(1, 90) > 0.8f && wxsand::Veil(1, 0) < 1 && wxsand::Veil(0, 10) == 0);
	float day[3], night[3];
	wxsand::Color(150, 1, day);
	wxsand::Color(8, 1, night);
	Check("sand is sand coloured by day and dark at night", day[0] > day[1] && day[1] > day[2] && night[0] < 0.25f * day[0]);

	printf("what hides a player in a match (how much of him is seen through it, the mean and the worst twentieth of 4000 looks)\n");
	for (float far_ : {300.0f, 600.0f, 1000.0f})
	{
		const int N = 4000;
		static float snow[N], sand[N], free_[N];
		double a = 0, s = 0, f = 0;
		for (int i = 0; i < N; i++)
		{
			a += snow[i] = Blizzard(far_, i);
			s += sand[i] = Sand(far_, i, true);
			f += free_[i] = Sand(far_, i, false);
		}
		const float ws = Worst(snow, N), wd = Worst(sand, N), wf = Worst(free_, N);
		printf("  %4.0f units: blizzard %.3f / %.3f   sandstorm %.3f / %.3f   (outside a match %.3f / %.3f)\n", far_, a / N, ws, s / N, wd, f / N, wf);
		Check("the sand in the air hides at most 3 percent of him", s / N > 0.97);
		Check("and at the worst a tenth", wd > 0.90f);
	}
	printf("%s\n", s_bad ? "FAILED" : "ALL PASSED");
	return s_bad != 0;
}
