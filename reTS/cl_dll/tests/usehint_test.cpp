// "Press E to use" beside the crosshair: the rules (h9_usehint_calc.h). usehint_test
#include "../h9_usehint_calc.h"
using namespace h9usehint;
static int s_failed = 0, s_checks = 0;
#define CHECK(x) do { s_checks++; if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); s_failed++; } } while (0)

static bool Takes(const char* in, const char* left, const char* rest)
{
	char t[128], r[WORDS] = "";
	snprintf(t, sizeof(t), "%s", in);
	const bool took = Take(t, r, sizeof(r));
	const bool ok = took && !strcmp(t, left) && !strcmp(r, rest);
	if (!ok)
		printf("  '%s' left '%s' rest '%s'\n", in, t, r);
	return ok;
}

int main()
{
	CHECK(Takes("Water fountain\nPress use (default e) to drink", "Water fountain", "to drink"));
	CHECK(Takes("Press use (default e) to use", "", "to use"));
	CHECK(Takes("Doc\nPress use (default e) for implants, 200 credits\nDuck and press use: cure", "Doc\nDuck and press use: cure", "for implants, 200 credits"));
	CHECK(Takes("Hive\nPress E to travel", "Hive", "to travel"));
	char t[64] = "Status: Locked\nSay /buy to purchase", r[WORDS];
	CHECK(!Take(t, r, sizeof(r)) && !strcmp(t, "Status: Locked\nSay /buy to purchase"));
	char longer[160] = "Press use (default e) ";
	memset(longer + 22, 'x', 100), longer[122] = 0;
	CHECK(!Take(longer, r, sizeof(r)));

	Said s[SOURCES];
	CHECK(!Pick(s, 0));
	Set(s[FROM_TEXT], USABLE, "to drink", 10);
	CHECK(Pick(s, 9) == &s[FROM_TEXT] && !Pick(s, 10));
	Set(s[FROM_GAME], USABLE, "to use");
	CHECK(Pick(s, 9) == &s[FROM_GAME]);
	Set(s[FROM_PLUGIN], LOCKED, "Locked");
	CHECK(Pick(s, 9) == &s[FROM_PLUGIN]);
	Set(s[FROM_PLUGIN], NOTHING, "");
	CHECK(Pick(s, 9) == &s[FROM_GAME]);
	Set(s[FROM_GAME], USABLE, ""); // no words: nothing
	CHECK(Pick(s, 9) == &s[FROM_TEXT]);
	Set(s[FROM_GAME], 7, "to use");
	CHECK(s[FROM_GAME].state == NOTHING);
	Set(s[FROM_GAME], USABLE, "to\n%s use");
	CHECK(!strcmp(s[FROM_GAME].words, "tos use"));

	char k[24];
	KeyName("e", k, sizeof(k));
	CHECK(!strcmp(k, "E"));
	KeyName("mouse3", k, sizeof(k));
	CHECK(!strcmp(k, "MOUSE3"));
	KeyName("<NOT BOUND>", k, sizeof(k));
	CHECK(!k[0]);
	KeyName(nullptr, k, sizeof(k));
	CHECK(!k[0]);
	CHECK(CoreSays("to use") && !CoreSays("to drink"));
	float a = 0;
	for (int i = 0; i < 20; i++)
		a = Ease(a, true, 0.02f);
	CHECK(a == 1);
	for (int i = 0; i < 20; i++)
		a = Ease(a, false, 0.02f);
	CHECK(a == 0);
	printf("%d checks, %d failed\n", s_checks, s_failed);
	return s_failed ? 1 : 0;
}
