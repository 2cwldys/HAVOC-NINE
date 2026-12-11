// Armed walkers (cl_dll/h9_npcgait.h) with no game:
//   npcgait_test                            a weapon's grip from TS's anim extension and fire type, the pose for each grip, the walking
//                                           sequences, the spine bone, and the split of the walk's pose from the aim's
//   npcgait_test models <folder or .mdl>    every .mdl under them: whether it is a TS player model the split works on (walk2, run2,
//                                           the five poses and a spine bone); the last line is N of M
// The exit code is the number of failed checks.
#include "../h9_npcgait.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using namespace h9npcgait;

static int g_failed = 0, g_checked = 0;
#define CHECK(what) \
	do \
	{ \
		g_checked++; \
		if (!(what)) \
		{ \
			g_failed++; \
			printf("FAILED line %d: %s\n", __LINE__, #what); \
		} \
	} while (0)

// the engine's (cl_dll/studio_util.cpp), as they are there
static void AngleQuaternion(float* angles, float* quaternion)
{
	float angle = angles[2] * 0.5f;
	const float sy = sinf(angle), cy = cosf(angle);
	angle = angles[1] * 0.5f;
	const float sp = sinf(angle), cp = cosf(angle);
	angle = angles[0] * 0.5f;
	const float sr = sinf(angle), cr = cosf(angle);
	quaternion[0] = sr * cp * cy - cr * sp * sy;
	quaternion[1] = cr * sp * cy + sr * cp * sy;
	quaternion[2] = cr * cp * sy - sr * sp * cy;
	quaternion[3] = cr * cp * cy + sr * sp * sy;
}

static void QuaternionMatrix(const float* q, float (*m)[4])
{
	m[0][0] = 1.0f - 2.0f * q[1] * q[1] - 2.0f * q[2] * q[2];
	m[1][0] = 2.0f * q[0] * q[1] + 2.0f * q[3] * q[2];
	m[2][0] = 2.0f * q[0] * q[2] - 2.0f * q[3] * q[1];
	m[0][1] = 2.0f * q[0] * q[1] - 2.0f * q[3] * q[2];
	m[1][1] = 1.0f - 2.0f * q[0] * q[0] - 2.0f * q[2] * q[2];
	m[2][1] = 2.0f * q[1] * q[2] + 2.0f * q[3] * q[0];
	m[0][2] = 2.0f * q[0] * q[2] + 2.0f * q[3] * q[1];
	m[1][2] = 2.0f * q[1] * q[2] - 2.0f * q[3] * q[0];
	m[2][2] = 1.0f - 2.0f * q[0] * q[0] - 2.0f * q[1] * q[1];
}

static void QuaternionAngles(float* q, float* angles)
{
	float m[3][4];
	QuaternionMatrix(q, m);
	float sp = -m[2][0];
	sp = sp < -1.0f ? -1.0f : (sp > 1.0f ? 1.0f : sp);
	angles[1] = asinf(sp);
	if (fabsf(fabsf(angles[1]) - 1.5707963f) < 0.01f)
	{
		angles[0] = 0.0f;
		angles[2] = atan2f(-m[0][1], m[1][1]);
	}
	else
	{
		angles[0] = atan2f(m[2][1], m[2][2]);
		angles[2] = atan2f(m[1][0], m[0][0]);
	}
}

static void Grips()
{
	CHECK(KindOf("onehanded", 8) == K_ONE);
	CHECK(KindOf("twohanded", 9) == K_TWO);
	CHECK(KindOf("akimbo", 4) == K_AKIMBO);
	CHECK(KindOf("", 3) == K_KNIFE);     // the combat knife and the seal knife: no extension
	CHECK(KindOf("", 10) == K_KATANA);   // the katana's fire type
	CHECK(KindOf(nullptr, 3) == K_KNIFE);
	CHECK(KindOf("grenade", 0) == K_NONE); // an extension of no gun: nothing
	CHECK(0 == strcmp(AimOf(K_ONE), "aim_onehanded") && 0 == strcmp(AimOf(K_TWO), "aim_twohanded") && 0 == strcmp(AimOf(K_AKIMBO), "aim_akimbo"));
	CHECK(0 == strcmp(AimOf(K_KNIFE), "knife_idle") && 0 == strcmp(AimOf(K_KATANA), "katana_idle"));
	CHECK(AimOf(K_NONE) == nullptr && AimOf(K_N) == nullptr);
	CHECK(Walking("walk2") && Walking("run2") && !Walking("idle_twohanded") && !Walking("crawl") && !Walking(nullptr));
	CHECK(SpineBone("Bip01 Spine") && SpineBone("Bip01 Dorso") && !SpineBone("Bip01 Dorso1") && !SpineBone("Bip01 Pelvis"));
}

// a skeleton of 12 bones, the spine the fifth: the walk's pose and the aim's, the aim's root turned 40 degrees from the walk's
static void TheSplit()
{
	const int N = 12, SPINE = 4;
	float pos[N][3], q[N][4], pos2[N][3], q2[N][4];
	for (int i = 0; i < N; i++)
	{
		float a[3] = {0.1f * i, 0.05f * i, 0.2f};
		AngleQuaternion(a, q[i]);
		pos[i][0] = (float)i, pos[i][1] = 1.0f, pos[i][2] = 2.0f;
		float b[3] = {0.3f, -0.02f * i, i == 0 ? 0.2f + 0.6981f : 0.5f};
		AngleQuaternion(b, q2[i]);
		pos2[i][0] = 10.0f + i, pos2[i][1] = -1.0f, pos2[i][2] = 3.0f;
	}
	float walkQ[N][4], walkPos[N][3];
	memcpy(walkQ, q, sizeof(q));
	memcpy(walkPos, pos, sizeof(pos));
	Split(N, SPINE, pos, q, pos2, q2, QuaternionAngles, AngleQuaternion);
	// before the spine: the walk's, untouched
	CHECK(0 == memcmp(q, walkQ, sizeof(float) * 4 * SPINE) && 0 == memcmp(pos, walkPos, sizeof(float) * 3 * SPINE));
	// after it: the aim's
	CHECK(0 == memcmp(q[SPINE + 1], q2[SPINE + 1], sizeof(float) * 4 * (N - SPINE - 1)) && 0 == memcmp(pos[SPINE], pos2[SPINE], sizeof(float) * 3 * (N - SPINE)));
	// the spine: the aim's with its roll turned by the aim root's yaw less the walk root's
	float got[3], want[3], root[3], legs[3];
	QuaternionAngles(q[SPINE], got);
	QuaternionAngles(q2[SPINE], want);
	QuaternionAngles(q2[0], root);
	QuaternionAngles(walkQ[0], legs);
	printf("split: the spine's roll went from %.4f to %.4f (the roots' yaws %.4f and %.4f)\n", want[0], got[0], root[2], legs[2]);
	CHECK(fabsf(got[0] - (want[0] + root[2] - legs[2])) < 1e-3f);
	CHECK(fabsf(got[1] - want[1]) < 1e-3f && fabsf(got[2] - want[2]) < 1e-3f);
	// roots that face the same way: the spine is the aim's as it is
	float q3[N][4], pos3[N][3];
	memcpy(q3, walkQ, sizeof(q3));
	memcpy(pos3, walkPos, sizeof(pos3));
	float same[4];
	memcpy(same, q2[0], sizeof(same));
	memcpy(q3[0], same, sizeof(same));
	Split(N, SPINE, pos3, q3, pos2, q2, QuaternionAngles, AngleQuaternion);
	float g2[3];
	QuaternionAngles(q3[SPINE], g2);
	CHECK(fabsf(g2[0] - want[0]) < 1e-3f && fabsf(g2[1] - want[1]) < 1e-3f && fabsf(g2[2] - want[2]) < 1e-3f);
	// no spine found, or the root itself: nothing changes
	float q4[N][4], pos4[N][3];
	memcpy(q4, walkQ, sizeof(q4));
	memcpy(pos4, walkPos, sizeof(pos4));
	Split(N, -1, pos4, q4, pos2, q2, QuaternionAngles, AngleQuaternion);
	Split(N, 0, pos4, q4, pos2, q2, QuaternionAngles, AngleQuaternion);
	Split(N, N, pos4, q4, pos2, q2, QuaternionAngles, AngleQuaternion);
	CHECK(0 == memcmp(q4, walkQ, sizeof(q4)) && 0 == memcmp(pos4, walkPos, sizeof(pos4)));
}

// ---- model files -------------------------------------------------------------------------------------------------------------------------

static int I32(const std::vector<unsigned char>& d, size_t at) { return at + 4 <= d.size() ? *(const int*)(d.data() + at) : 0; }

static std::string Label(const std::vector<unsigned char>& d, size_t at)
{
	std::string s;
	for (size_t i = 0; i < 32 && at + i < d.size() && d[at + i] != 0; i++)
		s += (char)d[at + i];
	return s;
}

static int Models(int argc, char** argv)
{
	std::vector<std::string> files;
	for (int i = 2; i < argc; i++)
	{
		std::error_code ec;
		if (std::filesystem::is_directory(argv[i], ec))
		{
			for (auto& e : std::filesystem::recursive_directory_iterator(argv[i], ec))
			{
				std::string p = e.path().string(), low = p;
				std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return (char)tolower(c); });
				if (low.size() > 4 && low.compare(low.size() - 4, 4, ".mdl") == 0 && low.find("t.mdl", low.size() - 5) == std::string::npos)
					files.push_back(p);
			}
		}
		else
			files.push_back(argv[i]);
	}
	std::sort(files.begin(), files.end());
	int ok = 0, all = 0;
	for (const std::string& f : files)
	{
		FILE* fp = fopen(f.c_str(), "rb");
		if (fp == nullptr)
			continue;
		std::vector<unsigned char> d;
		fseek(fp, 0, SEEK_END);
		const long len = ftell(fp);
		fseek(fp, 0, SEEK_SET);
		d.resize(len > 0 ? len : 0);
		const bool read = len > 244 && fread(d.data(), 1, len, fp) == (size_t)len;
		fclose(fp);
		if (!read || memcmp(d.data(), "IDST", 4) != 0)
			continue;
		all++;
		const int numbones = I32(d, 140), boneindex = I32(d, 144), numseq = I32(d, 164), seqindex = I32(d, 168);
		bool walk = false, run = false, aims[K_N] = {};
		int spine = -1;
		for (int i = 0; i < numseq; i++)
		{
			const std::string l = Label(d, seqindex + (size_t)i * 176);
			walk |= l == "walk2";
			run |= l == "run2";
			for (int k = K_ONE; k < K_N; k++)
				aims[k] |= l == AimOf(k);
		}
		for (int i = 0; i < numbones && spine < 0; i++)
			if (SpineBone(Label(d, boneindex + (size_t)i * 112).c_str()))
				spine = i;
		bool every = walk && run && spine > 0;
		for (int k = K_ONE; k < K_N; k++)
			every = every && aims[k];
		ok += every ? 1 : 0;
		if (!every)
			printf("  no    %s (walk2 %d, run2 %d, poses %d%d%d%d%d, spine %d)\n", f.c_str(), walk, run, aims[1], aims[2], aims[3], aims[4], aims[5], spine);
	}
	printf("%d of %d model files walk holding a weapon\n", ok, all);
	return 0;
}

int main(int argc, char** argv)
{
	if (argc >= 2 && strcmp(argv[1], "models") == 0)
		return Models(argc, argv);
	Grips();
	TheSplit();
	printf("%d of %d checks passed\n", g_checked - g_failed, g_checked);
	return g_failed;
}
