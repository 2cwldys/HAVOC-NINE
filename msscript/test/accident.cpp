// When a stray blow at somebody peaceful is let be (src/plugin/accident_calc.h). Built as soldier_aim.cpp is.
#include <cstdio>
#include "../src/plugin/accident_calc.h"

static int s_Bad, s_All;
static void Check(bool Ok, const char *pszWhat)
{
	s_All++;
	if (!Ok)
		printf("FAIL %s\n", pszWhat);
	s_Bad += !Ok;
}

extern "C" int main(int, char **)
{
	bool First;
	msaccident_t A;
	Check(MSAccident_LetBe(A, 0.5f, First) && First, "the first blow of a map does nothing, and he is told");
	msaccident_t B;
	Check(MSAccident_LetBe(B, 100, First) && First, "the first blow does nothing");
	for (int i = 1; i <= 7; i++)
		Check(MSAccident_LetBe(B, 100 + i * 0.05f, First) && !First, "a shotgun's other pellets neither, told once");
	Check(!MSAccident_LetBe(B, 102, First), "the second blow counts");
	Check(!MSAccident_LetBe(B, 102.1f, First) && !MSAccident_LetBe(B, 125, First) && !MSAccident_LetBe(B, 150, First), "and all after it while he goes on");
	Check(MSAccident_LetBe(B, 181, First) && First, "half a minute of peace, and it is an accident again");
	msaccident_t C;
	MSAccident_LetBe(C, 100, First);
	Check(MSAccident_LetBe(C, 161, First) && First, "over a minute later: another accident");
	Check(!MSAccident_LetBe(C, 172, First), "eleven seconds after that: he keeps doing it, meant");
	msaccident_t D;
	MSAccident_LetBe(D, 100, First);
	Check(!MSAccident_LetBe(D, 159, First), "one blow a minute less a second: meant too");
	printf("%s: %d checks, %d failed\n", s_Bad ? "FAIL" : "PASS", s_All, s_Bad);
	return s_Bad != 0;
}
