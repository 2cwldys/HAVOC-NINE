// The aim's way back after a kick (ts_recoil_calc.h). cmake --build <dir> --target recoil_test --config Release, then run recoil_test
#include "ts_recoil_calc.h"
#include <stdio.h>

static int s_failed = 0;
static void Check(bool ok, const char* what)
{
	printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
	if (!ok)
		s_failed++;
}
static bool Near(float a, float b, float by = 0.02f) { return fabsf(a - b) <= by; }

// The view as view.cpp runs it: the climb eased at 15 a second, then the way back. hand: degrees a second the player pulls.
struct Sim
{
	TSKickReturn r;
	float pitch = 0.0f, yaw = 0.0f, pending[2] = {0.0f, 0.0f}, top = 0.0f, low = 0.0f;
	void Shot(float kick, float side, float part)
	{
		pending[0] -= kick;
		pending[1] += side;
		r.Kick(-kick, side, part);
	}
	void Frame(float dt, float hand)
	{
		pitch += hand * dt;
		const float e = dt * 15.0f > 1.0f ? 1.0f : dt * 15.0f;
		const float d[2] = {pending[0] * e, pending[1] * e};
		pending[0] -= d[0];
		pending[1] -= d[1];
		pitch += d[0];
		yaw += d[1];
		r.Climbed(d[0], d[1]);
		if (r.Owes())
		{
			float back[2];
			if (r.Frame(dt, pitch, yaw, back))
			{
				pitch += back[0];
				yaw += back[1];
			}
			r.Left(pitch, yaw);
		}
		top = pitch < top ? pitch : top;
		low = pitch > low ? pitch : low;
	}
	// shots at rate, then rest seconds with the hand still
	void Burst(int shots, float rate, float kick, float part, float hand, float fps, float rest)
	{
		const float dt = 1.0f / fps;
		float next = 0.0f, t = 0.0f;
		for (int n = 0; n < shots || t < next;)
		{
			if (n < shots && t >= next)
			{
				Shot(kick, kick * -0.1f, part);
				next += rate;
				n++;
			}
			Frame(dt, hand);
			t += dt;
		}
		for (float s = 0.0f; s < rest; s += dt)
			Frame(dt, 0.0f);
	}
};

int main()
{
	const float K = 0.55f * 0.85f; // the Halcyon's kick as view.cpp takes it
	{
		Sim s;
		s.Burst(10, 0.085f, K, 0.0f, 0.0f, 100.0f, 2.0f);
		Check(Near(s.pitch, -10 * K) && !s.r.Owes(), "a TS gun (0): the whole kick stays, nothing is owed");
	}
	{
		Sim s;
		s.Burst(10, 0.085f, K, 0.8f, 0.0f, 100.0f, 2.0f);
		Check(Near(s.pitch, -2 * K, 0.05f), "0.8: a fifth of ten shots' climb stays");
		Check(s.top < -8.5f * K, "but the burst itself climbs all the way: nothing comes back between two shots");
		Check(!s.r.Owes(), "and it ends");
	}
	{
		Sim s;
		s.Burst(10, 0.085f, K, 1.0f, 0.0f, 100.0f, 2.0f);
		Check(Near(s.pitch, 0.0f, 0.05f) && Near(s.yaw, 0.0f, 0.05f), "1: the aim is back where it was, the side kick too");
	}
	{
		// he pulls down exactly as fast as it climbs
		Sim s;
		s.Burst(10, 0.085f, K, 1.0f, K / 0.085f, 100.0f, 2.0f);
		Check(s.low < 0.6f, "a player who holds the climb down is not dragged below his aim afterwards");
	}
	const float rates[] = {20.0f, 60.0f, 300.0f};
	for (float fps : rates)
	{
		Sim s;
		s.Burst(5, 0.085f, K, 0.8f, 0.0f, fps, 2.0f);
		char what[96];
		snprintf(what, sizeof what, "the same end at %.0f frames a second (%.3f)", fps, s.pitch);
		Check(Near(s.pitch, -1 * K, 0.06f), what);
	}
	{
		TSKickReturn r;
		float back[2];
		r.Kick(-2.0f, 0.0f, 1.0f);
		r.Left(-2.0f, 179.9f);
		r.Frame(0.01f, -2.0f, -179.9f, back);
		Check(r.Owes() && Near(r.owed[0], 2.0f), "turning past 180 degrees is a small turn");
		r.Left(-2.0f, 0.0f);
		Check(!r.Frame(0.01f, 40.0f, 170.0f, back) && !r.Owes(), "a view the game sets (a spawn) owes nothing");
		r.Kick(-2.0f, 0.0f, 1.0f);
		Check(!r.Frame(0.0f, 0.0f, 0.0f, back) && r.Owes(), "a paused frame changes nothing");
		r.Clear();
		Check(!r.Owes(), "a new life owes nothing");
	}
	printf(s_failed ? "%d FAILED\n" : "PASS\n", s_failed);
	return s_failed != 0;
}
