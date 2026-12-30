// Where a shooter's picture had a soldier, a player or a vehicle (common/h9_unlag.h), without the engine: a client is played beside the server, which
// gets some of the packets late and draws by its own rules, and the server must name the same place from the picture's moment alone.
#include "../../common/h9_unlag.h"

#include <stdio.h>

#include <vector>

using namespace h9unlag;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}
static bool Is(float a, float b, float e = 0.6f) { return fabsf(a - b) <= e; }

struct Packet
{
	float sent, anim, x, yaw;
};
// the client's own rules, written from what the packets give it (StudioSetUpTransform; the engine's history; h9veh::Track)
static float Steps(const std::vector<Packet>& p, float got, float at = 0)
{
	const float now = at > 0 ? at : got; // `got`: the packets up to this clock; `at`: the picture's moment
	const Packet* last = nullptr;
	const Packet* prev = nullptr;
	for (const Packet& q : p)
		if (q.sent <= got && (last == nullptr || q.anim > last->anim + 0.0015f))
			prev = last, last = &q;
	if (prev == nullptr)
		return last->x;
	const float f = (now - last->anim) / (last->anim - prev->anim) - 1;
	return last->x + (last->x - prev->x) * f;
}
static float History(const std::vector<Packet>& p, float got, float late, bool on, float at = 0)
{
	const float now = at > 0 ? at : got;
	const Packet* to = nullptr;
	const Packet* from = nullptr;
	for (const Packet& q : p)
		if (q.sent <= got)
		{
			if (to == nullptr || to->anim < now - late)
				from = to, to = &q;
		}
	if (from == nullptr)
		return to->x;
	float f = (now - late - from->anim) / (to->anim - from->anim);
	f = f < 0 ? 0 : f > (on ? 1.2f : 1) ? (on ? 1.2f : 1) : f;
	return from->x + (to->x - from->x) * f;
}
static float Way(float t) { return 250 * (fabsf(fmodf(t, 3.2f) - 1.6f)); } // to and fro at a run

int main()
{
	float o[3] = {}, a[3] = {}, p[3], q[3];
	{
		Track r;
		Expect(!Shown(r, GLIDES, 5, 5, 0.1f, p, q), "nothing sent, no place");
	}
	// server frames of several lengths, twenty packets a second or one a frame, clients of any frame rate
	for (float frame : {0.01f, 0.022f, 0.04f, 0.061f})
		for (float gap : {0.0f, 0.05f})
		{
			Track walks, player, car;
			std::vector<Packet> w, pl, c;
			float step = 0, wx = Way(10), next = 0;
			for (float t = 10; t < 20; t += frame)
			{
				if (t >= step + 0.099f)
					step = t, wx = Way(t);
				if (t < next)
					continue;
				next = t + gap;
				const float sent = t + 0.01f; // the packet's clock is a little past the game's
				o[0] = wx;
				Record(walks, sent, step, o, a), w.push_back({sent, step, wx, 0});
				o[0] = Way(t);
				Record(player, sent, t, o, a), pl.push_back({sent, t, o[0], 0});
				Record(car, sent, sent, o, a), c.push_back({sent, sent, o[0], 0});
				if (t < 11)
					continue;
				for (float back = 0; back < 0.45f; back += 0.037f)
				{
					const float m = sent - back;
					Expect(Shown(walks, GLIDES, m, m, 0.1f, p, q) && Is(p[0], Steps(w, m + 0.003f, m + 0.0015f), 1), "a soldier where the picture had him");
					Expect(Shown(walks, STANDS, m, m, 0.1f, p, q), "or where the last word put him");
					Expect(Shown(player, PLAYER, m, m, 0.1f, p, q) && Is(p[0], History(pl, m + 0.003f, 0.1f, true, m + 0.0015f), 1), "a player");
					Expect(Shown(player, PLAYER, m, m, 0.05f, p, q) && Is(p[0], History(pl, m + 0.003f, 0.05f, true, m + 0.0015f), 1), "a player, half the ex_interp");
					Expect(Shown(car, VEHICLE, m, m, 0.1f, p, q) && Is(p[0], History(c, m + 0.003f, 0.1f, false, m + 0.0015f), 1), "a vehicle");
				}
			}
		}
	{
		// turning through north, and who was put somewhere is never between
		Track r;
		a[1] = 350;
		o[0] = 0;
		Record(r, 10, 10, o, a);
		a[1] = 10;
		o[0] = 20;
		Record(r, 10.1f, 10.1f, o, a);
		Expect(Shown(r, GLIDES, 10.15f, 10.15f, 0, p, q) && Is(p[0], 10) && Is(Turn(0, q[1], 1), 0), "half a step, half the turn");
		Expect(Shown(r, STANDS, 10.15f, 10.15f, 0, p, q) && Is(p[0], 20) && Is(Turn(0, q[1], 1), 0), "one whose legs do not carry him only turns");
		Expect(Shown(r, GLIDES, 11.5f, 11.5f, 0, p, q) == false, "not sent for a while: he was not in the picture");
		Record(r, 11.5f, 10.1f, o, a);
		Expect(r.n == 2 && Shown(r, GLIDES, 11.5f, 11.5f, 0, p, q) && Is(p[0], 0), "sent again with the old time: no new place, and the client leaves him at the one before");
		o[0] = 5000;
		Record(r, 11.6f, 11.6f, o, a);
		for (float t = 11.2f; t < 11.8f; t += 0.007f)
			Expect(Shown(r, GLIDES, t, t, 0, p, q) && (p[0] < 61 || p[0] == 5000) && Shown(r, PLAYER, t, t, 0.1f, p, q) && (p[0] < 61 || p[0] == 5000), "put somewhere: never between");
		Record(r, 3, 3, o, a);
		Expect(r.n == 1, "a clock begun anew forgets");
	}
	{
		// 200 frames a second still leave more than st_unlag_max and ex_interp together
		Track r;
		for (int i = 0; i <= 1000; i++)
			o[0] = i * 1.0f, Record(r, 10 + i * 0.005f, 10 + i * 0.005f, o, a);
		Expect(Shown(r, PLAYER, 14.5f, 14.5f, 0.1f, p, q) && Is(p[0], 880, 1.5f), "at 200 frames a second as well");
	}
	{
		// uneven latency: packets come late and in lumps, his clock runs on past the newest; he says how old that was
		Track walks, player, car;
		std::vector<Packet> w, pl, c;
		std::vector<float> come;
		float last = 0;
		int seed = 7;
		for (float t = 10; t < 40; t += 0.05f)
		{
			const float step = floorf(t * 10) * 0.1f;
			seed = (seed * 1103515245 + 12345) & 0x7fffffff;
			last = fmaxf(last, t + (seed >> 8) % 120 * 0.001f); // in order, up to 120 ms late
			come.push_back(last);
			o[0] = Way(step), Record(walks, t, step, o, a), w.push_back({t, step, o[0], 0});
			o[0] = Way(t), Record(player, t, t, o, a), Record(car, t, t, o, a), pl.push_back({t, t, o[0], 0}), c.push_back({t, t, o[0], 0});
			if (t < 11)
				continue;
			// the picture drawn now, his clock 20 ms behind the server's: it has what has come
			size_t n = come.size();
			while (come[n - 1] > t)
				n--;
			const std::vector<Packet> gw(w.begin(), w.begin() + n), gp(pl.begin(), pl.begin() + n);
			const float m = t - 0.02f, news = gp.back().sent;
			const float age = NewsOfCmd(NewsToCmd(m - news));
			Expect(Is(age, m - news, 0.001f), "the age of his news comes back from the command");
			Expect(Shown(walks, GLIDES, m, m - age, 0.1f, p, q) && Is(p[0], Steps(gw, 99, m), 1), "late news: a soldier");
			Expect(Shown(player, PLAYER, m, m - age, 0.1f, p, q) && Is(p[0], History(gp, 99, 0.1f, true, m), 1), "late news: a player");
			Expect(Shown(car, VEHICLE, m, m - age, 0.1f, p, q) && Is(p[0], History(gp, 99, 0.1f, false, m), 1), "late news: a vehicle");
		}
	}
	{
		// two people at once, one with every packet of the frame and one with 12 a second: who passed over a step is drawn from the one before it
		Track walks, player, car;
		std::vector<Packet> w[2], pl[2], c[2];
		float next = 0;
		int passed = 0;
		for (int i = 1000; i < 3000; i++)
		{
			const float t = i * 0.01f, step = floorf(i * 0.1f) * 0.1f;
			for (int who = 0; who < 2; who++)
			{
				if (who == 1 && t < next)
					continue;
				if (who == 1)
					next = t + 0.082f + i % 7 * 0.01f;
				o[0] = Way(step), Record(walks, t, step, o, a, who * 40), w[who].push_back({t, step, o[0], 0});
				o[0] = Way(t), Record(player, t, t, o, a, who * 40), Record(car, t, t, o, a, who * 40), pl[who].push_back({t, t, o[0], 0}), c[who].push_back({t, t, o[0], 0});
			}
			if (t < 11)
				continue;
			const size_t n = w[1].size();
			if (w[1][n - 1].anim - w[1][n - 2].anim > 0.15f)
				passed++;
			for (int who = 0; who < 2; who++)
				for (float back = 0; back < 0.45f; back += 0.09f)
				{
					const float m = t - back;
					float news = 0;
					for (const Packet& k : w[who])
						if (k.sent <= m + 0.003f)
							news = k.sent;
					Expect(Shown(walks, GLIDES, m, news, 0.1f, p, q, who * 40) && Is(p[0], Steps(w[who], news, m), 1), "each by his own packets: a soldier");
					Expect(Shown(player, PLAYER, m, news, 0.1f, p, q, who * 40) && Is(p[0], History(pl[who], news, 0.1f, true, m), 1), "each by his own packets: a player");
					Expect(Shown(car, VEHICLE, m, news, 0.1f, p, q, who * 40) && Is(p[0], History(c[who], news, 0.1f, false, m), 1), "each by his own packets: a vehicle");
				}
		}
		Expect(passed > 50, "(steps were passed over)");
		Expect(!Shown(walks, GLIDES, 29.9f, 29.9f, 0.1f, p, q, 3), "a third, who was sent nothing of it");
		for (int i = 3000; i < 3100; i++)
			Record(walks, i * 0.01f, i * 0.01f, o, a, 0);
		Expect(Shown(walks, GLIDES, 30.9f, 30.9f, 0.1f, p, q, 0) && !Shown(walks, GLIDES, 30.9f, 30.9f, 0.1f, p, q, 40), "out of one's sight, in the other's");
	}
	Expect(NewsOfCmd(0) == 0 && NewsOfCmd(1024) == 0 && NewsOfCmd(-3000) == 0 && NewsOfCmd(NewsToCmd(5)) == 1, "no word about the news, or a seat's aim there");
	float ago = -1;
	for (float clock = 0.3f; clock < 5000; clock = clock * 1.37f + 0.111f)
		for (float back = -0.2f; back < 0.29f; back += 0.07f)
			Expect(Ago(ToCmd(clock - back), clock, 0.5f, ago) && Is(ago, back, 0.0021f), "the moment of his picture comes back from the command, a little ahead of the clock too");
	Expect(!Ago(0, 100, 0.5f, ago) && !Ago(3, 100, 0.5f, ago) && !Ago(-4001, 100, 0.5f, ago), "nothing said, or nonsense");
	Expect(Ago(ToCmd(98), 100, 0.5f, ago) && ago == 0.5f, "never past the cap");
	Expect(ToCmd(3.9999f) <= -1 && ToCmd(3.999f) == -4000 && ToCmd(4) == -1, "it fits the command's field (16 bits in eighths)");
	Expect(Late(GLIDES, 0.1f) == 0 && Late(PLAYER, 0.05f) == 0.05f && Late(PLAYER, 9) == 0.1f && Late(PLAYER, -1) == 0 && Late(VEHICLE, 0.05f) == 0.05f && Late(VEHICLE, 0.01f) == 0.03f && Late(VEHICLE, 1) == 0.1f, "how far behind each is drawn");
	const float src[3] = {0, 0, 0}, dir[3] = {1, 0, 0}, on[3] = {500, 30, 0}, off[3] = {500, 90, 0}, behind[3] = {-90, 0, 0}, past[3] = {1090, 0, 0};
	Expect(Near(src, dir, 1000, on, 40) && !Near(src, dir, 1000, off, 40) && !Near(src, dir, 1000, behind, 40) && !Near(src, dir, 1000, past, 40), "only what the round passes");
	printf("unlag_test: %d checks, %d bad\n", s_checks, s_bad);
	return s_bad != 0;
}
