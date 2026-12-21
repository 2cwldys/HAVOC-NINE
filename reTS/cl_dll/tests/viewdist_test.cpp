// The view distance without a game (h9_viewdist_calc.h, client.dll item 340): the limit from sv_zmax and cl_h9_viewdist, and the fog
// pulled in to it, or brought by the player's own distance where the map has none. Exit 1 on a fault.
#include "../h9_viewdist_calc.h"

#include <math.h>
#include <stdio.h>

static int bad = 0;
static void Check(const char* what, bool ok)
{
	printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
	bad += !ok;
}
static bool Near(float a, float b) { return fabsf(a - b) < 0.5f; }

int main()
{
	using namespace h9vd;
	printf("limits\n");
	Check("nothing holds: 0", Limit(0, 0) == 0);
	Check("the server's alone: 1.73 x sv_zmax", Near(Limit(4096, 0), 4096 * 1.73f));
	Check("the player's nearer one holds", Near(Limit(18500, 20000), 20000));
	Check("the player's farther one does not", Near(Limit(18500, 60000), 18500 * 1.73f));
	Check("the player's alone without a server's", Near(Limit(0, 9000), 9000));
	Check("no nearer than 2048", Near(Limit(65536, 100), MIN_OWN));
	Check("the commander's view: 4 times as far", Near(Limit(18500, 20000, 4.0f), 80000));
	Check("own holds when nearer", OwnHolds(18500, 20000) && !OwnHolds(18500, 40000) && !OwnHolds(18500, 0) && OwnHolds(0, 5000));

	const float sky[3] = {200, 150, 100};
	printf("the fog\n");
	{
		// Rustwater: its haze 10,000 to 45,000, the server's view distance 32,000
		float c[3] = {140, 120, 99}, s = 10000, e = 45000;
		int how = Apply(32000, false, 1, c, s, e, sky);
		Check("a map's haze past the limit ends at it", Near(e, 32000) && Near(s, 10000) && how == FOG_VIEWDIST && c[0] == 140);
	}
	{
		// a Strategy map at st_viewdist 90,000: its 10,000 to 45,000 haze pushed out to 20,000 to 90,000
		float c[3] = {140, 120, 99}, s = 10000, e = 45000;
		int how = Apply(90000, true, 1, c, s, e, sky, true);
		Check("a Strategy haze is pushed out to a farther limit", Near(e, 90000) && Near(s, 20000) && how == FOG_VIEWDIST && c[0] == 140);
	}
	{
		// the same limit without stretch (another map): the haze keeps its own end
		float c[3] = {140, 120, 99}, s = 10000, e = 45000;
		int how = Apply(90000, true, 1, c, s, e, sky, false);
		Check("without stretch a nearer haze stays", Near(e, 45000) && Near(s, 10000) && how == 1);
	}
	{
		// a sandstorm's fog (200 to 6,200) is never pushed out
		float c[3] = {140, 120, 99}, s = 200, e = 6200;
		int how = Apply(90000, true, 2, c, s, e, sky, true);
		Check("a storm's fog is not pushed out", Near(e, 6200) && Near(s, 200) && how == 2);
	}
	{
		float c[3] = {140, 120, 99}, s = 10000, e = 45000;
		int how = Apply(12000, true, 1, c, s, e, sky);
		Check("a near limit starts the fog sooner too", Near(e, 12000) && Near(s, 12000 * START_SHARE) && how == FOG_VIEWDIST);
	}
	{
		// an ordinary map: a fog to 6,000 with sv_zmax 4096 (far clip 7,086) is left as it was
		float c[3] = {90, 90, 90}, s = 500, e = 6000;
		int how = Apply(Limit(4096, 0), false, 1, c, s, e, sky);
		Check("a fog inside the far clip is left alone", Near(e, 6000) && Near(s, 500) && how == 1);
	}
	{
		// the weather's own fog (kind 2) shortened by the limit: the sky goes into it
		float c[3] = {176, 142, 104}, s = 200, e = 30000;
		int how = Apply(20000, false, 2, c, s, e, sky);
		Check("the weather's fog shortened: kind 3", Near(e, 20000) && how == FOG_VIEWDIST);
	}
	{
		// no fog: the server's limit alone brings none
		float c[3] = {0, 0, 0}, s = 0, e = 0;
		int how = Apply(Limit(4096, 0), OwnHolds(4096, 0), 0, c, s, e, sky);
		Check("no fog and only the server's limit: still none", how == 0 && e == 0);
	}
	{
		// no fog: the player's own distance brings one in the sky's colour
		float c[3] = {0, 0, 0}, s = 0, e = 0;
		int how = Apply(Limit(65536, 16000), OwnHolds(65536, 16000), 0, c, s, e, sky);
		Check("no fog and the player's own (or a Strategy map): a fog of the sky's colour", how == FOG_VIEWDIST && Near(e, 16000) && Near(s, 16000 * NEW_START) && c[0] == 200 && c[2] == 100);
	}
	{
		float c[3] = {1, 2, 3}, s = 100, e = 900;
		int how = Apply(0, false, 1, c, s, e, sky);
		Check("no limit: the fog as it was", how == 1 && Near(e, 900));
	}
	printf(bad ? "%d FAILED\n" : "all passed\n", bad);
	return bad ? 1 : 0;
}
