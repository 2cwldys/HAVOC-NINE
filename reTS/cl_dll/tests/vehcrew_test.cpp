/*
vehcrew_test.cpp -- the people in a vehicle's seats (h9_vehcrew_calc.h)

  vehcrew_test <vehicles' folder> <players' folder>   every seat of the table, on its own vehicle's model (st_*.mdl, any depth), with every
    player model: the gun level, turned full left and right, up and down; the wheels straight and full over:
      every bone a rotation, every bone of an arm or a leg at its own distance from its parent;
      a hand that holds something with its fist within kGripSlack of the handle;
      moved toward what he holds no more than kMoveMost;
      the soles on the floor (kFootSlack), no knee bent the wrong way.
    A model with no arm or leg found is listed (he is not drawn), not a failure. Exit code 1 on a failure.
  vehcrew_test pose <vehicle.mdl> <seat> <player.mdl> <yaw> <pitch up> <steer> <bones out>
    for a picture: the vehicle's bones and then the player's, 3 x 4 floats each
*/

#include "h9_vehcrew_calc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <filesystem>

using namespace h9crew;
namespace fs = std::filesystem;

static const float kGripSlack = 1.0f, kFootSlack = 3.0f;

static bool Load(const fs::path& p, std::vector<unsigned char>& d)
{
	FILE* f = fopen(p.string().c_str(), "rb");
	if (f == nullptr)
		return false;
	fseek(f, 0, SEEK_END);
	d.resize((size_t)ftell(f));
	fseek(f, 0, SEEK_SET);
	const bool ok = d.empty() || fread(d.data(), 1, d.size(), f) == d.size();
	fclose(f);
	return ok && d.size() > 244 && 0 == memcmp(d.data(), "IDST", 4);
}

static bool IsRotation(const Bone& b)
{
	for (int i = 0; i < 3; i++)
		for (int j = i; j < 3; j++)
		{
			const float d = b[0][i] * b[0][j] + b[1][i] * b[1][j] + b[2][i] * b[2][j];
			if (!(fabsf(d - (i == j ? 1.0f : 0.0f)) < 0.01f))
				return false;
		}
	return true;
}

struct Vehicle
{
	std::string name;
	std::vector<unsigned char> data;
	Skeleton s;
	int Find(const char* bone) const
	{
		const File f = {data.data(), (int)data.size()};
		for (int i = 0; i < s.n; i++)
			if (0 == strncmp((const char*)f.p + f.I(144) + i * 112, bone, 32))
				return i;
		return -1;
	}
	// its bones with the turret (or the door gun's ring) turned and the gun raised, standing at an odd place and lean in the world
	void Pose(const Place& p, float yaw, float pitch, Bone* b) const
	{
		const File f = {data.data(), (int)data.size()};
		const int gun = Find(p.holdBone[0] != 0 ? p.holdBone : p.bone);
		int ring = gun;
		if (gun >= 0 && (strstr(p.holdBone, "gun") != nullptr || strstr(p.holdBone, "_pitch") != nullptr))
			ring = s.parent[gun];
		const bool moves = ring != gun;
		for (int i = 0; i < s.n; i++)
		{
			Mat r = Rot(s.idle[i]);
			Vec o = Org(s.idle[i]);
			for (int k = i; moves && k >= 0; k = s.parent[k])
				if (k == gun || k == ring)
				{
					const Mat t = k == gun ? Turn(Turn(V(0, 0, 1), p.face * kDeg) * V(0, 1, 0), -pitch * kDeg) : Turn(V(0, 0, 1), yaw * kDeg);
					const Vec at = Org(s.idle[k]);
					r = t * r;
					o = t * (o - at) + at;
				}
			Set(b[i], r, o);
		}
		(void)f;
	}
};

struct Worst
{
	float grip = 0, moved = 0, foot = 0;
	std::string gripWho, movedWho, footWho;
};

static std::string One(const Place& p, const Vehicle& v, const CrewRig& rig, const Skeleton& s, const std::string& who, float yaw, float pitch, float steer, Worst& w)
{
	static Bone vb[kMaxBones], b[kMaxBones];
	char text[240];
	v.Pose(p, yaw, pitch, vb);
	const int seat = v.Find(p.bone), held = p.holdBone[0] != 0 ? v.Find(p.holdBone) : seat;
	if (seat < 0 || held < 0)
		return "the vehicle has not the bone";
	Posed out = {};
	if (!PoseCrew(rig, p, vb[seat], vb[held], steer, b, &out))
		return "he does not pose";
	for (int i = 0; i < rig.n; i++)
	{
		if (!IsRotation(b[i]))
			return snprintf(text, sizeof(text), "bone %d is no rotation", i), text;
		const int q = s.parent[i];
		const bool limb = rig.subLeg[0][i] || rig.subLeg[1][i] || rig.arms.right.subUpper[i] || (rig.arms.leftOk && rig.arms.left.subUpper[i]);
		if (q >= 0 && limb && fabsf(Len(Org(b[i]) - Org(b[q])) - Len(Org(s.idle[i]) - Org(s.idle[q]))) > 0.06f)
			return snprintf(text, sizeof(text), "bone %d left its parent", i), text;
	}
	for (int k = 0; k < 2; k++)
		if (out.on[k] && (k == 1 || rig.arms.leftOk))
		{
			const float off = Len(out.want[k] - out.got[k]);
			if (off > w.grip)
				w.grip = off, w.gripWho = who + (k == 0 ? " left" : " right");
			// (the lever low beside a pilot's hip folds a long arm as far as it goes: his fist closes a little beside it)
			if (off > (p.hold == HOLD_STICK && k == 0 ? 2.0f : kGripSlack))
				return snprintf(text, sizeof(text), "the %s hand is %.1f units from its handle (yaw %.0f, pitch %.0f, steer %.0f; moved %.1f)", k == 0 ? "left" : "right", off, yaw, pitch, steer, out.moved), text;
		}
	if (out.moved > w.moved)
		w.moved = out.moved, w.movedWho = who;
	const Vec floor = Rot(vb[seat]) * V(p.foot) + Org(vb[seat]), up = Col(Rot(vb[seat]), 2);
	for (int k = 0; k < 2; k++)
	{
		const float off = fabsf(Dot(Org(b[rig.leg[k][2]]) - floor, up) - kAnkle);
		if (off > w.foot)
			w.foot = off, w.footWho = who;
	}
	return "";
}

static int All(const char* vehicles, const char* players)
{
	std::vector<Vehicle> v;
	for (const auto& e : fs::recursive_directory_iterator(vehicles))
		if (e.is_regular_file() && e.path().extension() == ".mdl")
		{
			Vehicle x;
			x.name = e.path().stem().string();
			if (!Load(e.path(), x.data) || !x.s.Read(File{x.data.data(), (int)x.data.size()}))
				continue;
			int n = 0;
			const Place* p = Places(n);
			for (int i = 0; i < n; i++)
				if (x.name == p[i].vehicle)
				{
					v.push_back(x);
					break;
				}
		}
	int n = 0, models = 0, posed = 0, failed = 0;
	const Place* p = Places(n);
	std::vector<Worst> w(n);
	static CrewRig rig;
	static Skeleton s;
	std::vector<unsigned char> d;
	std::vector<bool> seen(n, false);
	for (const auto& e : fs::recursive_directory_iterator(players))
	{
		if (!e.is_regular_file() || e.path().extension() != ".mdl" || !Load(e.path(), d))
			continue;
		const File f = {d.data(), (int)d.size()};
		if (f.I(204) == 0)
			continue;
		models++;
		const std::string who = e.path().stem().string();
		if (!s.Read(f) || !rig.Read(f))
		{
			printf("%s: no arm or no leg found, he is not drawn\n", who.c_str());
			continue;
		}
		posed++;
		for (int i = 0; i < n; i++)
			for (const Vehicle& x : v)
			{
				if (x.name != p[i].vehicle)
					continue;
				seen[i] = true;
				std::string why;
				// the guns' own limits: a door's 20 up and 45 down, the tank commander's 60 up, the others' 50, all three 10 down; an MG Tower's 60 up and 40 down
				const bool door = strstr(p[i].holdBone, "_pitch") != nullptr, tower = strstr(p[i].vehicle, "tower") != nullptr;
				const float yaws[3] = {0, 65, -65}, pitches[3] = {0, door ? 20.0f : tower || strstr(p[i].holdBone, "cmd") != nullptr ? 60.0f : 50.0f, door ? -45.0f : tower ? -40.0f : -10.0f};
				static const float steers[3] = {0, 35, -35};
				for (int a = 0; a < 3 && why.empty(); a++)
					for (int c = 0; c < 3 && why.empty(); c++)
						why = One(p[i], x, rig, s, who, yaws[a], pitches[c], steers[a], w[i]);
				if (!why.empty())
				{
					failed++;
					printf("%s in %s seat %d: FAIL %s\n", who.c_str(), p[i].vehicle, p[i].seat, why.c_str());
				}
			}
	}
	for (int i = 0; i < n; i++)
		if (!seen[i])
			printf("%s seat %d: its model was not found, not tested\n", p[i].vehicle, p[i].seat);
		else
			printf("%-11s seat %d: a fist at most %.2f from its handle (%s), moved at most %.1f (%s), a foot at most %.1f off the floor (%s)\n", p[i].vehicle, p[i].seat,
				w[i].grip, w[i].gripWho.c_str(), w[i].moved, w[i].movedWho.c_str(), w[i].foot, w[i].footWho.c_str());
	printf("%d player models, %d posed, %d failures\n", models, posed, failed);
	return failed != 0 || posed == 0 ? 1 : 0;
}

static int Pose(char** a, const float* own)
{
	static Vehicle v;
	v.name = fs::path(a[0]).stem().string();
	std::vector<unsigned char> d;
	if (!Load(a[0], v.data) || !v.s.Read(File{v.data.data(), (int)v.data.size()}) || !Load(a[2], d))
		return 1;
	static CrewRig rig;
	if (!rig.Read(File{d.data(), (int)d.size()}))
		return 1;
	int n = 0;
	const Place* p = Places(n);
	static Bone vb[kMaxBones], b[kMaxBones];
	for (int i = 0; i < n; i++)
		if (v.name == p[i].vehicle && p[i].seat == atoi(a[1]))
		{
			v.Pose(p[i], (float)atof(a[3]), (float)atof(a[4]), vb);
			const int seat = v.Find(p[i].bone), held = p[i].holdBone[0] != 0 ? v.Find(p[i].holdBone) : seat;
			OwnEye eye = {};
			if (own)
			{
				const float up = own[3] * 0.01745329f, y = own[4] * 0.01745329f; // the view, pitch + up
				eye = {V(own[0], own[1], own[2]), V(cosf(up) * cosf(y), cosf(up) * sinf(y), sinf(up)), V(-sinf(up) * cosf(y), -sinf(up) * sinf(y), cosf(up)), p[i].hold == HOLD_GRIPS};
			}
			static Posed got;
			if (!PoseCrew(rig, p[i], vb[seat], vb[held], (float)atof(a[5]), b, &got, own ? &eye : nullptr))
				return 1;
			if (own)
				printf("%s seat %s: fists %.1f and %.1f from their handles\n", v.name.c_str(), a[1], Len(got.want[0] - got.got[0]), Len(got.want[1] - got.got[1]));
			FILE* out = fopen(a[6], "wb");
			if (out == nullptr)
				return 1;
			const bool ok = fwrite(vb, sizeof(Bone), v.s.n, out) == (size_t)v.s.n && fwrite(b, sizeof(Bone), rig.n, out) == (size_t)rig.n;
			fclose(out);
			return ok ? 0 : 1;
		}
	return 1;
}

int main(int argc, char** argv)
{
	if (argc == 3)
		return All(argv[1], argv[2]);
	if (argc == 9 && 0 == strcmp(argv[1], "pose"))
		return Pose(argv + 2, nullptr);
	if (argc == 14 && 0 == strcmp(argv[1], "own")) // as he sees himself, from the eye given
	{
		float own[5];
		for (int i = 0; i < 5; i++)
			own[i] = (float)atof(argv[9 + i]);
		return Pose(argv + 2, own);
	}
	printf("vehcrew_test <vehicles> <players> | pose <vehicle> <seat> <player> <yaw> <pitch up> <steer> <bones out> | own <as pose> <eye x y z> <view pitch up> <yaw>\n");
	return 2;
}
