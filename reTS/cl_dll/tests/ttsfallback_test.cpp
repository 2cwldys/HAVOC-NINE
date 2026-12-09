// ---- H9 text to speech: when the system voice may speak (h9_tts_fallback.h, and the mixer's KokoroSounding), with no engine ------------
//   wsl -d h9build -- bash -c 'cd /mnt/d/Downloads/TSM/reTS/cl_dll && g++ -std=c++17 -Wall -I. tests/ttsfallback_test.cpp -o /tmp/ttsfallback_test && /tmp/ttsfallback_test'
#include "h9_tts_fallback.h"
#include "h9_tts_mix.h"

#include <stdio.h>

using namespace h9tts;

static int s_fail = 0, s_pass = 0;
#define CHECK(c) do { if (c) s_pass++; else { s_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static short* Tone(int frames, short level)
{
	short* p = (short*)malloc((size_t)frames * 2);
	for (int i = 0; i < frames; i++)
		p[i] = level;
	return p;
}

static Clip MakeClip(int speaker, int frames, bool kokoro, int stream = 0, bool open = false)
{
	Clip c;
	memset(&c, 0, sizeof(c));
	c.speaker = speaker;
	c.pcm = Tone(frames, 1000);
	c.frames = frames;
	c.gainL = 1.0f;
	c.gainR = 1.0f;
	c.priority = 1.0f;
	c.limit = 4;
	c.stream = stream;
	c.open = open;
	c.kokoro = kokoro;
	return c;
}

static void Run(Mixer& m, int frames, unsigned now)
{
	short out[200];
	for (int at = 0; at < frames; at += 100)
		m.Mix(out, 100, now);
}

int main()
{
	// ---- WaitedMs: the start budget counts from the later of the arrival and the moment the helper was free
	CHECK(WaitedMs(1000, 0, 1500) == 500);          // the helper was never used: from the arrival
	CHECK(WaitedMs(1000, 900, 1500) == 500);        // free before the line came: from the arrival
	CHECK(WaitedMs(1000, 4000, 4300) == 300);       // the line waited behind a helper line that ended at 4000: from then
	CHECK(WaitedMs(1000, 4000, 3000) == 0);         // never negative
	CHECK(WaitedMs(0, 4000, 5000) == 0);            // a line that has only just come
	CHECK(WaitedMs(0xFFFFFF00u, 0x00000100u, 0x00000200u) == 256); // the clock wraps
	CHECK(WaitedMs(0xFFFFFF00u, 0u, 0x00000200u) == 0x300);

	// ---- StartLeftMs: the start rule's budget and the grace for a slow helper
	CHECK(StartLeftMs(3000, 0) == 3000 + kLateGraceMs);
	CHECK(StartLeftMs(3000, 2000) == 1000 + kLateGraceMs);
	CHECK(StartLeftMs(3000, 3000 + kLateGraceMs) == 0);
	// the line behind a helper line of 6 s still has all its time when the helper is free
	CHECK(StartLeftMs(3000, WaitedMs(1000, 7000, 7010)) == 3000 + kLateGraceMs - 10);

	// ---- SystemMayStart: not over a Kokoro voice, but never held for ever
	CHECK(SystemMayStart(0, false));
	CHECK(SystemMayStart(5000, false));
	CHECK(!SystemMayStart(0, true));
	CHECK(!SystemMayStart(3000, true));
	CHECK(!SystemMayStart(kFallbackHoldMaxMs - 1, true));
	CHECK(SystemMayStart(kFallbackHoldMaxMs, true));
	CHECK(SystemMayStart(8000, true));
	CHECK(kFallbackHoldMaxMs < kMixMaxWaitMs); // the speech thread drops a line at 8 s: the hold ends before that

	// ---- the mixer says whether a Kokoro voice is sounding
	{
		Mixer m;
		CHECK(!m.KokoroSounding());
		m.Submit(MakeClip(1, 4000, false), 0);   // a system voice line
		CHECK(!m.KokoroSounding());
		m.Submit(MakeClip(2, 4000, true), 0);    // a Kokoro line of another speaker
		CHECK(m.KokoroSounding());
		Run(m, 8000, 10);
		CHECK(!m.KokoroSounding());              // both have ended
	}
	{
		// a Kokoro line streamed open: sounding while it is open, even when it has played all that has arrived
		Mixer m;
		m.Submit(MakeClip(3, 300, true, 7, true), 0);
		Run(m, 1000, 10);
		CHECK(m.KokoroSounding());
		CHECK(m.Append(3, 7, Tone(200, 1000), 200, true));
		CHECK(m.KokoroSounding());
		Run(m, 1000, 10);
		CHECK(!m.KokoroSounding());
	}
	{
		// a Kokoro line that waits for its speaker's voice counts as sounding; one that is stopping does not
		Mixer m;
		m.Submit(MakeClip(4, 5000, false), 0);   // speaker 4 is speaking with the system voice
		m.Submit(MakeClip(4, 2000, true), 0);    // his next line is Kokoro's and waits for his voice
		CHECK(m.Waiting() == 1);
		CHECK(m.KokoroSounding());
		m.StopSpeaker(4);
		CHECK(!m.KokoroSounding());
		Run(m, 2000, 10);
		CHECK(m.Idle());
	}
	{
		// a Stop ends the wait
		Mixer m;
		m.Submit(MakeClip(5, 5000, true), 0);
		CHECK(m.KokoroSounding());
		m.StopAll();
		CHECK(!m.KokoroSounding());
	}

	printf("%d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
