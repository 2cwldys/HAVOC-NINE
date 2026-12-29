// A place far from the map's middle in a message of the game's own (common/h9_farspot.h), without the engine.
#include "../../common/h9_farspot.h"

#include <stdio.h>

using namespace h9far4k;

int main()
{
	int bad = 0, checks = 0;
	auto expect = [&](bool ok, const char* what, float v) {
		checks++;
		if (!ok)
			bad++, printf("FAIL: %s at %.3f\n", what, v);
	};
	expect(Wire(-21520) == -1040, "what the client was seen to read", -21520);
	for (float v = -32767; v < 32768; v += 3.625f)
	{
		expect(fabsf(Back(Wire(v), Out(v)) - v) < 0.13f, "a place comes back", v);
		expect(Out(v) > -9 && Out(v) < 9, "in a byte", v);
		if (v > -4096 && v < 4096)
			expect(Out(v) == 0, "the old message within 4096", v);
		for (float d = -1500; d <= 1500; d += 500)
			if (v + d > -32768 && v + d < 32767)
				expect(fabsf(Near(Wire(v + d), v) - (v + d)) < 0.13f, "a place near another", v);
	}
	const signed char msg[8] = {0, 0, 2, -5, 0, 1, 1, 1};
	float at[3] = {10, -1040, 5}, plain[3] = {10, 20, 30}, second[3] = {0, 0, 0};
	Fix(at, msg, 5, 2);
	expect(at[0] == 8202 && at[1] == -21520 && at[2] == 5, "read from the message's end", at[1]);
	Fix(plain, msg, 2, 2);
	expect(plain[0] == 10 && plain[1] == 20, "a message without it", plain[0]);
	Fix(second, msg, 8, 2, 1);
	expect(second[0] == 4096, "the second place's own", second[0]);
	printf("%d checks, %d wrong\n", checks, bad);
	return bad != 0;
}
