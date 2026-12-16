// spotlight_test: the flashlight cone rules alone (h9_spotlight.h).
//   cmake --build <dir> --target spotlight_test --config Release, then run spotlight_test
#include "h9_spotlight.h"

#include <stdio.h>
#include <math.h>

static int g_fail, g_pass;

static void Check(bool ok, const char* what)
{
	if (ok)
		g_pass++;
	else
	{
		g_fail++;
		printf("FAIL: %s\n", what);
	}
}

static bool Near(const float* a, float x, float y, float z)
{
	return fabsf(a[0] - x) < 1.0e-4f && fabsf(a[1] - y) < 1.0e-4f && fabsf(a[2] - z) < 1.0e-4f;
}

// a frame's players, as ts_attachments.cpp walks them: how many spots come out
struct Player
{
	int attach, effects;
	bool hasMuzzle;
	float muzzle[3], eye[3], fwd[3];
};

static int Frame(const Player* p, int n, h9spot::Spot* out)
{
	int count = 0;
	for (int i = 0; i < n; i++)
	{
		if (h9spot::Make(i + 1, p[i].attach, p[i].effects, p[i].hasMuzzle ? p[i].muzzle : nullptr, p[i].eye, p[i].fwd, out[count]))
			count++;
	}
	return count;
}

int main()
{
	using namespace h9spot;
	const float muzzle[3] = {10.0f, 20.0f, 30.0f};
	const float eye[3] = {0.0f, 0.0f, 64.0f};
	const float fwd[3] = {0.0f, 2.0f, 0.0f}; // not unit: the spot's way is
	Spot s;

	// the gun's flashlight: one spot, from the muzzle, along the view
	Check(KindOf(kFlashBit, 0) == kGun, "attach bit 4 is the gun's light");
	Check(Make(5, kFlashBit, 0, muzzle, eye, fwd, s), "attach bit 4 gives a spot");
	Check(Near(s.origin, 10.0f, 20.0f, 30.0f), "the gun's spot starts at the muzzle");
	Check(Near(s.dir, 0.0f, 1.0f, 0.0f), "the gun's spot points the way the view does, unit length");
	Check(s.key == 5 && s.owner == 5, "keyed and owned by the player");
	Check(s.cone == kGunCone && s.range == kGunRange, "the gun's cone and reach");
	Check(s.colour[0] >= s.colour[1] && s.colour[1] >= s.colour[2] && s.colour[2] > 0.5f, "a warm white");

	// no muzzle (no gun model in view): a little ahead of the eye
	Check(Make(5, kFlashBit, 0, nullptr, eye, fwd, s), "the gun's light without a muzzle");
	Check(Near(s.origin, 0.0f, kGunAhead, 64.0f), "without a muzzle it starts ahead of the eye");

	// the hand light (EF_DIMLIGHT): from the eye, wider
	Check(KindOf(0, kDimLight) == kHand, "EF_DIMLIGHT is the hand light");
	Check(Make(7, 0, kDimLight, muzzle, eye, fwd, s), "EF_DIMLIGHT gives a spot");
	Check(Near(s.origin, 0.0f, kHandAhead, 64.0f), "the hand light starts at the eye, not the gun");
	Check(Near(s.dir, 0.0f, 1.0f, 0.0f), "the hand light points the way the view does");
	Check(s.cone == kHandCone && s.range == kHandRange, "the hand light's cone and reach");
	Check(kHandCone > kGunCone && kHandRange < kGunRange, "the hand light is wider and shorter");

	// both: one spot, the gun's
	Check(KindOf(kFlashBit, kDimLight) == kGun, "both: the gun's light wins");
	Check(Make(3, kFlashBit | 2, kDimLight | 1, muzzle, eye, fwd, s) && Near(s.origin, 10.0f, 20.0f, 30.0f), "both: from the muzzle");

	// none
	Check(!Make(3, 0, 0, muzzle, eye, fwd, s), "no light, no spot");
	Check(!Make(3, 2, 0, muzzle, eye, fwd, s), "the laser bit alone gives no spot");
	Check(!Make(3, 0, 4 | 2 | 1, muzzle, eye, fwd, s), "other effects give no spot");
	const float zero[3] = {0.0f, 0.0f, 0.0f};
	Check(!Make(3, kFlashBit, 0, muzzle, eye, zero, s), "no view direction, no spot");

	// a frame: each player with a light gives exactly one spot, keys apart
	{
		Player p[4] = {};
		for (int i = 0; i < 4; i++)
		{
			for (int j = 0; j < 3; j++)
			{
				p[i].muzzle[j] = muzzle[j] + i;
				p[i].eye[j] = eye[j];
				p[i].fwd[j] = fwd[j];
			}
			p[i].hasMuzzle = true;
		}
		p[0].attach = kFlashBit;
		p[1].effects = kDimLight;
		p[2].attach = kFlashBit;
		p[2].effects = kDimLight;
		// p[3] has none
		Spot out[4];
		const int n = Frame(p, 4, out);
		Check(n == 3, "three of four players with a light: three spots");
		Check(out[0].key != out[1].key && out[1].key != out[2].key && out[0].key != out[2].key, "one key a player");
		Check(Near(out[0].origin, 10.0f, 20.0f, 30.0f) && Near(out[2].origin, 12.0f, 22.0f, 32.0f), "each from its own muzzle");
		Check(Near(out[1].origin, 0.0f, kHandAhead, 64.0f), "the hand light from the eye");
	}

	// the glare of a lens at the origin pointing along +x
	{
		using namespace h9spot;
		const float o[3] = {0.0f, 0.0f, 0.0f}, x[3] = {1.0f, 0.0f, 0.0f};
		const float ahead[3] = {200.0f, 0.0f, 0.0f}, near[3] = {20.0f, 0.0f, 0.0f}, far[3] = {2000.0f, 0.0f, 0.0f};
		const float behind[3] = {-200.0f, 0.0f, 0.0f}, side[3] = {0.0f, 200.0f, 0.0f}, at[3] = {0.5f, 0.0f, 0.0f};
		const float edge[3] = {200.0f * cosf(0.6f), 200.0f * sinf(0.6f), 0.0f}; // 34 degrees off the beam
		const Glare a = GlareOf(o, x, ahead), n = GlareOf(o, x, near), f = GlareOf(o, x, far);
		Check(a.strength > 0.9f && a.strength < 1.0f, "looking into the lens from 200 units: a glare of 0.35 + 120 / 200");
		Check(n.strength == 4.0f, "from very near: the glare at its most, 4");
		Check(f.strength > 0.35f && f.strength < a.strength, "from far: weaker, never under 0.35 looking straight in");
		Check(GlareOf(o, x, behind).strength == 0.0f && GlareOf(o, x, side).strength == 0.0f, "behind or beside the lens: none");
		Check(GlareOf(o, x, at).strength == 0.0f, "the eye at the lens itself: none");
		const Glare e = GlareOf(o, x, edge);
		Check(e.strength > 0.0f && e.strength < a.strength, "past 25 degrees off the beam it fades, gone by 50");
		Check(fabsf(a.size - 6.0f) < 1.0e-3f && f.size > a.size, "the glow grows slowly with distance: 2 + 0.02 a unit");
	}

	printf("spotlight_test: %d passed, %d failed\n", g_pass, g_fail);
	return g_fail ? 1 : 0;
}
