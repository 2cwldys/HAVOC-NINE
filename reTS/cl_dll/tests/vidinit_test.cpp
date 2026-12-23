// a new size of the window is told from a new map (cl /std:c++17 /EHsc vidinit_test.cpp)
#include "../h9_vidinit.h"
#include <stdio.h>
int main()
{
	using h9vid::IsResize;
	int bad = 0, n = 0;
	const auto is = [&](bool got, bool want, const char* what) { n++; if (got != want) { bad++; printf("FAIL %s\n", what); } };
	const char *a = "maps/h9_st_rustwater.bsp", *b = "maps/ts_lobby.bsp";
	is(IsResize(a, 120.0f, a, 120.0f), true, "the window made larger in the middle of a match");
	is(IsResize(a, 121.5f, a, 120.0f), true, "a slow restart of the video");
	is(IsResize(a, 0.0f, "", 0.0f), false, "the first map");
	is(IsResize(b, 0.0f, a, 500.0f), false, "another map");
	is(IsResize(a, 0.0f, a, 500.0f), false, "the same map again, or another server on it");
	is(IsResize(a, 3.0f, a, 500.0f), false, "the same map, its clock back");
	is(IsResize(a, 900.0f, a, 500.0f), false, "another server on the same map, its clock far ahead");
	is(IsResize("", 5.0f, "", 5.0f), false, "in the main menu");
	is(IsResize(nullptr, 5.0f, a, 5.0f), false, "no map name");
	is(IsResize(a, 0.0f, a, 0.0f), false, "still loading");
	printf("%d of %d checks passed\n", n - bad, n);
	return bad;
}
