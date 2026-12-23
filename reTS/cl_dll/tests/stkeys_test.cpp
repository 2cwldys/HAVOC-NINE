// {key:...} in the notices and who gets F4 (h9_stkeys.h).  cl /std:c++17 /EHsc /I.. stkeys_test.cpp && stkeys_test.exe
#include "../h9_stkeys.h"
#include <stdio.h>
#include <string>

static int g_fail = 0;
static const char* Bound(const char* c, void* u) { return 0 == strcmp(c, (const char*)u) ? "g" : nullptr; }
static void Is(const char* in, const char* bound, const char* want, int cap = 128)
{
	char out[128];
	h9keys::Expand(in, out, cap, Bound, (void*)bound);
	if (0 != strcmp(out, want))
	{
		g_fail++;
		printf("FAIL \"%s\" (%s) -> \"%s\", wanted \"%s\"\n", in, bound, out, want);
	}
}
int main()
{
	const char* t = "Press {key:st_nearby|say .ai} for orders.";
	Is(t, "st_nearby", "Press G for orders.");
	Is(t, "say .ai", "Press G for orders.");
	Is(t, "x", "Press .ai for orders.");
	Is("{key:+use}", "+use", "G");
	Is("{key:+use}{key:+use}", "+use", "GG");
	Is("{key:}", "+use", "");
	Is("{key:|}", "+use", "");
	Is("no end {key:+use", "+use", "no end {key:+use");
	Is("plain", "+use", "plain");
	Is("", "+use", "");
	Is("abcdef", "+use", "abc", 4);
	Is("ab{key:+use}cd", "+use", "abG", 4);
	Is("{key:0123456789012345678901234567890123456789012345678901234567890123456789}", "+use", "0123456789012345678901234567890123456789012345678901234567890123456789");
	if (!h9keys::DefaultNearby("", nullptr) || !h9keys::DefaultNearby(nullptr, "") || h9keys::DefaultNearby("say hi", nullptr) || h9keys::DefaultNearby("", "j"))
		g_fail++, printf("FAIL DefaultNearby\n");
	printf("stkeys: %d failed\n", g_fail);
	return g_fail;
}
