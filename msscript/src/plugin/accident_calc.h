// msscript: when a stray blow at somebody peaceful is let be (accident.cpp; Apollo RP's ARP_H9Wanted has the same rule for the bots). No engine.
#pragma once

#define ACC_BURST 0.4f	// seconds in which what lands is still the first blow (a shotgun's pellets)
#define ACC_AGAIN 60.0f // a second blow within so many seconds is meant
#define ACC_KEEP 30.0f	// and so is every one until so many seconds after the last

struct msaccident_t
{
	float At = -1000;	 // the first blow, let be
	float Meant = -1000; // until then his blows are meant
};

// A blow at Now. True: it was none he meant, and does nothing; First: the first of them, he is told
static inline bool MSAccident_LetBe(msaccident_t &A, float Now, bool &First)
{
	First = false;
	if (Now < A.Meant)
	{
		A.Meant = Now + ACC_KEEP;
		return false;
	}
	if (Now - A.At < ACC_BURST)
		return true;
	if (Now - A.At < ACC_AGAIN)
	{
		A.Meant = Now + ACC_KEEP;
		return false;
	}
	A.At = Now;
	First = true;
	return true;
}
