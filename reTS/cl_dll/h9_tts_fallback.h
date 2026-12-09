// ---- H9 text to speech: when the system voice may speak a line the Kokoro voices did not ------------------------------------
// No engine and no platform code in here, so a test program builds it alone (tests\ttsfallback_test.cpp).
//
// With cl_h9_tts_engine auto a line the Kokoro helper cannot start in time is spoken by the system voice. Two rules keep that from being
// heard as the system voice talking over, or instead of, the Kokoro lines:
//
//   the system voice waits   it does not start while a Kokoro voice is still sounding (a line the helper is making, a piece of one that is
//                            queued at the mixer, a line of the pack), until that voice has ended: SystemMayStart. A line that has waited
//                            kFallbackHoldMaxMs is spoken anyway, so a busy chat never loses a line to the wait.
//   the helper is given time a line that was queued behind a line the helper was making is not late for that: its start budget counts from
//                            the moment the helper was free (WaitedMs), and a helper that is slow, not broken, gets kLateGraceMs more
//                            than the start rule's budget (StartLeftMs) before the line is cancelled and handed to the system voice.
//
// docs\TEXT_TO_SPEECH.txt (3e, the start rule) is the guide.
#pragma once

namespace h9tts
{
const int kFallbackHoldMaxMs = 6500; // a line this long after its arrival is spoken by the system voice whatever else sounds (the speech thread drops a line at 8 s)
const int kLateGraceMs = 1500;       // a slow helper may take this much longer than the start budget to send the first piece

// How long the line has been waiting, in milliseconds, counted from the later of its arrival and the moment the helper was last free (0: never
// used, or the line has only just come). Clocks are in milliseconds and may wrap: only differences are read.
inline int WaitedMs(unsigned arrived, unsigned helperFreeAt, unsigned now)
{
	if (!arrived)
		return 0;
	unsigned from = arrived;
	if (helperFreeAt && (int)(helperFreeAt - arrived) > 0)
		from = helperFreeAt;
	const int waited = (int)(now - from);
	return waited < 0 ? 0 : waited;
}

// What is left of the time the helper has to start a line: the start budget and the grace for a slow helper, less the time waited.
inline int StartLeftMs(int budgetMs, int waitedMs)
{
	return budgetMs + kLateGraceMs - waitedMs;
}

// Whether the system voice may start a line now: nothing of Kokoro is sounding, or the line has waited as long as a line may.
inline bool SystemMayStart(int ageMs, bool kokoroSounding)
{
	return !kokoroSounding || ageMs >= kFallbackHoldMaxMs;
}
} // namespace h9tts
