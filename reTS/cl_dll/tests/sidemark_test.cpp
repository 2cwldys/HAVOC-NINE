// The side mark on Strategy's soldiers (h9_sidemark_calc.h) and how their side is sent (dlls/h9_sentside.h), without the engine.
#include "../h9_sidemark_calc.h"
#include "h9_sentside.h"

#include <stdio.h>

using namespace h9mark;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}

// a box of a bone, its normals outward
static void Box(Body& b, int bone, V3 lo, V3 hi)
{
	const V3 at = b.bones[bone].at;
	const int first = (int)b.verts.size();
	for (int i = 0; i < 8; i++)
	{
		const V3 p = {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z}, n = p - (lo + hi) * 0.5f;
		b.verts.push_back({bone, p - at, n * (1 / Length(n)), p});
	}
	const int f[12][3] = {{0, 1, 3}, {0, 3, 2}, {4, 6, 7}, {4, 7, 5}, {0, 4, 5}, {0, 5, 1}, {2, 3, 7}, {2, 7, 6}, {0, 2, 6}, {0, 6, 4}, {1, 5, 7}, {1, 7, 3}};
	for (const auto& t : f)
		for (int k : t)
			b.tris.push_back(first + k);
}

// a man of boxes: x forward, y left, z up
static Body Man(bool italian)
{
	const char* const eng[] = {"Bip01", "Bip01 Spine", "Bip01 Head", "Bip01 L UpperArm", "Bip01 L Forearm", "Bip01 R UpperArm", "Bip01 R Forearm", "Bip01 L Thigh", "Bip01 L Calf", "Bip01 R Thigh", "Bip01 R Calf", "Pack"};
	const char* const ita[] = {"Bip01", "Bip01 Dorso", "Bip01 Testa", "Bip01 SX Braccio superiore", "Bip01 SX Avambraccio", "Bip01 DX Braccio superiore", "Bip01 DX Avambraccio", "Bip01 SX Coscia", "Bip01 SX Polpaccio", "Bip01 DX Coscia", "Bip01 DX Polpaccio", "Pack"};
	const int parent[] = {-1, 0, 1, 1, 3, 1, 5, 0, 7, 0, 9, 1};
	const V3 at[] = {{0, 0, 0}, {0, 0, 2}, {0, 0, 24}, {0, 8, 20}, {0, 8, 9}, {0, -8, 20}, {0, -8, 9}, {0, 4, 0}, {0, 4, -17}, {0, -4, 0}, {0, -4, -17}, {-6, 0, 12}};
	Body b;
	for (int i = 0; i < 12; i++)
	{
		Part p = PartOf(italian ? ita[i] : eng[i]);
		b.bones.push_back({p == P_UNKNOWN ? b.bones[parent[i]].part : p, parent[i], at[i]});
	}
	Box(b, 1, {-4, -6, 0}, {4, 6, 22});
	Box(b, 2, {-4, -3, 24}, {4, 3, 34});
	Box(b, 3, {-2, 6.5f, 9}, {2, 10, 22});
	Box(b, 5, {-2, -10, 9}, {2, -6.5f, 22});
	Box(b, 7, {-3, 1, -17}, {3, 7, 0});
	Box(b, 9, {-3, -7, -17}, {3, -1, 0});
	Box(b, 11, {-9, -4, 4}, {-4, 4, 20});
	return b;
}

struct Size
{
	V3 lo = {1e9f, 1e9f, 1e9f}, hi = {-1e9f, -1e9f, -1e9f};
	float area = 0;
};
static V3 At(const Mark& m, size_t i)
{
	const Corner& c = m.corners[m.tris[i]];
	return m.verts[c.v[0]].rest * c.w[0] + m.verts[c.v[1]].rest * c.w[1] + m.verts[c.v[2]].rest * c.w[2];
}
static Size SizeOf(const Mark& m, int edge = -1)
{
	Size s;
	for (size_t t = 0; t + 2 < m.tris.size(); t += 3)
	{
		if (edge >= 0 && m.edge[t / 3] != edge)
			continue;
		const V3 a = At(m, t), b = At(m, t + 1), c = At(m, t + 2);
		s.area += Length(Cross(b - a, c - a)) * 0.5f;
		for (V3 p : {a, b, c})
			s.lo = {fminf(s.lo.x, p.x), fminf(s.lo.y, p.y), fminf(s.lo.z, p.z)}, s.hi = {fmaxf(s.hi.x, p.x), fmaxf(s.hi.y, p.y), fmaxf(s.hi.z, p.z)};
	}
	return s;
}
static bool Near(float a, float b, float e) { return fabsf(a - b) <= e; }

int main()
{
	Expect(PartOf("Bip01 L UpperArm") == P_ARM_L && PartOf("Bip01 DX Braccio superiore") == P_ARM_R, "arms in both languages");
	Expect(PartOf("Bip01 R Hand") == P_NONE && PartOf("Bip01 SX Mano") == P_NONE, "hands wear nothing");
	Expect(PartOf("Bip01 Dorso3") == P_TORSO && PartOf("Bip01 Spine2") == P_TORSO, "the back");
	Expect(PartOf("holster") == P_UNKNOWN && PartOf("Bip01 R Finger01") == P_UNKNOWN, "a name that says nothing");

	const Body eng = Man(false), ita = Man(true);
	for (int kind = 1; kind < KINDS; kind++)
	{
		const Mark plain = Make(eng, kind, false), hem = Make(eng, kind, true), other = Make(ita, kind, false);
		const Size s = SizeOf(plain), h = SizeOf(hem), o = SizeOf(other);
		Expect(!plain.Empty(), "every side has one");
		Expect(plain.tris.size() % 3 == 0 && plain.edge.size() * 3 == plain.tris.size() && plain.corners.size() < plain.tris.size(), "whole triangles");
		Expect(Near(s.area, h.area, 0.01f * s.area), "the hem is part of the cloth");
		Expect(Near(s.area, o.area, 0.01f * s.area), "the same with Italian names");
		Expect(SizeOf(hem, 1).area > 0 && SizeOf(hem, 1).area < 0.4f * h.area, "a hem, no more");
		Expect(s.area > 60, "enough of it to be seen far away");
		for (size_t t = 0; t < plain.edge.size(); t++)
			Expect(plain.edge[t] == 0, "no hem on the plain one");
		for (const Corner& c : hem.corners)
		{
			Expect(Near(c.w[0] + c.w[1] + c.w[2], 1, 1e-4f) && c.w[0] >= -1e-5f && c.w[1] >= -1e-5f && c.w[2] >= -1e-5f, "a corner lies on its triangle");
			Expect(c.v[0] < (int)hem.verts.size() && c.v[1] < (int)hem.verts.size() && c.v[2] < (int)hem.verts.size(), "of vertices it has");
		}
		// the faces still look out
		int out = 0, all = 0;
		for (size_t t = 0; t + 2 < plain.tris.size(); t += 3)
		{
			const V3 a = At(plain, t), b = At(plain, t + 1), c = At(plain, t + 2), n = Cross(b - a, c - a);
			if (Length(n) < 1e-3f)
				continue;
			const float side = kind == 1 || kind == 4 ? (a.y > 0 ? 1.0f : -1.0f) : 0; // out of the box it was cut from
			const V3 mid = kind == 1 ? V3{0, side * 8.25f, 15.5f} : kind == 4 ? V3{0, side * 4, -8.5f} : kind == 3 ? V3{0, 0, 29} : plain.verts[plain.corners[plain.tris[t]].v[0]].bone == 11 ? V3{-6.5f, 0, 12} : V3{0, 0, 11};
			const V3 at = (a + b + c) * (1 / 3.0f);
			all++, out += Dot(n, at - mid) > 0;
		}
		Expect(all > 0 && (out == all || out == 0), "every face looks the same way: out");
		// far away
		const Mark ring = Ring(eng, kind, plain);
		const Size r = SizeOf(ring);
		Expect((int)ring.tris.size() == (kind == 1 || kind == 4 ? 2 * LIMB_SECTORS : BODY_SECTORS) * 6 && ring.edge.size() * 3 == ring.tris.size(), "a ring for each piece");
		Expect(Near(r.hi.z, s.hi.z, 2.5f) && Near(r.lo.z, s.lo.z, 2.5f) && Near(r.hi.y, s.hi.y, 2) && Near(r.lo.y, s.lo.y, 2) && Near(r.hi.x, s.hi.x, 2) && Near(r.lo.x, s.lo.x, 2), "where the mark is, as big");
		for (const Vert& v : ring.verts)
			Expect(Length(eng.bones[v.bone].at + v.local - v.rest) < 0.01f && Near(Length(v.normal), 1, 0.01f), "on its bone");
		int with = 0;
		for (size_t t = 0; t + 2 < ring.tris.size(); t += 3)
		{
			const V3 a = At(ring, t), n = Cross(At(ring, t + 2) - a, At(ring, t + 1) - a);
			with += Length(n) < 1e-3f || Dot(n, ring.verts[ring.corners[ring.tris[t]].v[0]].normal) > 0;
		}
		Expect(with * 3 == (int)ring.tris.size(), "its faces look out");
	}
	// each in its own place
	const Size arms = SizeOf(Make(eng, 1, false)), sash = SizeOf(Make(eng, 2, false)), head = SizeOf(Make(eng, 3, false)), legs = SizeOf(Make(eng, 4, false)), belt = SizeOf(Make(eng, NEUTRAL, false));
	Expect(arms.hi.y > 9 && arms.lo.y < -9 && arms.lo.z > 9 && arms.hi.z < 20, "the arms' bands");
	Expect(sash.hi.z > 18 && sash.lo.z < 5 && sash.hi.z - sash.lo.z > 2.0f * (belt.hi.z - belt.lo.z), "the sash runs the length of the body");
	Expect(head.lo.z > 24 && head.hi.z < 34, "the head's band");
	Expect(legs.hi.z < 0 && legs.lo.z > -17, "the thighs'");
	Expect(belt.lo.z > 6 && belt.hi.z < 20, "the belt");
	{
		// the sash goes from the left shoulder to the right hip
		const Mark m = Make(eng, 2, false);
		float high = 0, low = 0;
		int nh = 0, nl = 0;
		for (size_t i = 0; i < m.tris.size(); i++)
		{
			const V3 p = At(m, i);
			if (p.z > 16)
				high += p.y, nh++;
			if (p.z < 6)
				low += p.y, nl++;
		}
		Expect(nh > 0 && nl > 0 && high / nh > 1 && low / nl < -1, "from the left shoulder to the right hip");
	}
	{
		Body none;
		none.bones.push_back({P_TORSO, -1, {0, 0, 0}});
		Box(none, 0, {-5, -5, -5}, {5, 5, 5});
		for (int kind = 0; kind < KINDS; kind++)
			Expect(Make(none, kind, true).Empty() && Ring(none, kind, Make(none, kind, false)).Empty(), "a thing without limbs wears none");
	}

	// who wears it
	const int XRAY = 64;
	Expect(Whole(0, 0, 0, XRAY) && Whole(0, 255, 0, XRAY) && Whole(0, 255, XRAY, XRAY), "a man drawn whole");
	Expect(!Whole(2, 30, 0, XRAY) && !Whole(2, 255, 0, XRAY) && !Whole(5, 255, 0, XRAY), "not a cloaked one");
	Expect(!Whole(0, 16, XRAY, XRAY), "nor the faint body of a scan");
	Expect(Lift(0, false) > 0 && Lift(9000, true) < 6 && Lift(3000, true) > Lift(500, true) && Dye(0) > 0 && Dye(1500) <= 1 && Dye(1500) > Dye(100), "it lies on the cloth");
	Expect(Lit(0, 0, 1) == 0 && Lit(255, 100, 1) == 1 && Lit(20, 100, -1) < Lit(20, 100, 1), "no light, no colour");

	// how the server says it
	using namespace h9sentside;
	const char* man = "models/player/soldier/soldier.mdl";
	for (int s = 1; s <= 4; s++)
		Expect(Soldier(SoldierToSend(s, man, 0)) == s && Side(SoldierToSend(s, man, 0)) == 0 && Colours(SoldierToSend(s, man, 0)) == 0, "a soldier's side");
	Expect(Soldier(SoldierToSend(99, man, 0)) == 5, "a neutral defender's");
	Expect(SoldierToSend(0, man, 0) == 0 && SoldierToSend(100, man, 0) == 0 && SoldierToSend(1, "models/h9/strategy/st_tank.mdl", 0) == 0 && SoldierToSend(1, nullptr, 0) == 0, "nobody else's");
	Expect(SoldierToSend(2, man, 0x1234) == 0x1234 && Soldier(0x1234) == 0 && Colours(0x1234) == 0x1234, "colours stay colours");
	for (int c = 0; c < 65536; c++)
		if (Soldier(c) != 0 && (c < (0x5400 | 1) || c > (0x5400 | 5)))
			Expect(false, "another colormap read as a soldier's");
	Expect(Soldier(ToSend(3, "models/h9/strategy/x.mdl", 0)) == 0 && Soldier(0x5406) == 0, "a building is no soldier");
	printf("sidemark_test: %d checks, %d bad\n", s_checks, s_bad);
	return s_bad != 0;
}
