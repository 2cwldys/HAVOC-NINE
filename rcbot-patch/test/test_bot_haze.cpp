// Golden cases for bot_haze.h. No game and no HL SDK needed.
//   cl /nologo /std:c++17 /EHsc /W4 /I<rcbot dlls folder> test_bot_haze.cpp
#include "bot_haze.h"

#include <cmath>
#include <cstdio>

static int g_fail = 0;
static int g_checks = 0;

#define CHECK(cond) do { g_checks++; if (!(cond)) { g_fail++; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

int main()
{
	CHECK(!haze::hides(0.0f, 99999.0f));
	CHECK(!haze::hides(1500.0f, 1500.0f));
	CHECK(haze::hides(1500.0f, 1501.0f));
	CHECK(haze::blur(0.0f, 5000.0f) == 1.0f);
	CHECK(haze::blur(1500.0f, 899.0f) == 1.0f);
	CHECK(std::fabs(haze::blur(1500.0f, 1200.0f) - 1.5f) < 0.001f);
	CHECK(haze::blur(1500.0f, 9000.0f) == 2.0f);
	CHECK(haze::pause(0.0f, 5000.0f) == 0.0f);
	CHECK(haze::pause(1500.0f, 500.0f) == 0.0f);
	CHECK(std::fabs(haze::pause(1500.0f, 1500.0f) - 0.6f) < 0.001f);

	const float o[3] = { 0, 0, 0 }, to[3] = { 1000, 0, 0 }, mid[3] = { 500, 100, 50 }, side[3] = { 500, 220, 0 }, past[3] = { 1300, 0, 0 }, at[3] = { 1100, 0, 0 };
	CHECK(haze::throughCloud(o, to, mid));
	CHECK(!haze::throughCloud(o, to, side));
	CHECK(!haze::throughCloud(o, to, past));
	CHECK(haze::throughCloud(o, to, at));   // he stands in it
	CHECK(haze::throughCloud(o, to, o));    // the bot does
	CHECK(!haze::throughCloud(o, o, to));
	std::printf("%d checks, %d failed\n", g_checks, g_fail);
	return g_fail ? 1 : 0;
}
