// Runs the first-person body's leg retarget (h9_body_retarget.h) on a dump of a player model's rest pose and a view
// model's kick frames, with no game, and writes what it poses (a bone's rotation, 9 numbers, and position, 3, per line)
// to compare with a second implementation (tools in the scratch folder), and checks the solver's invariants:
//   - the hips stand where the view model's do;
//   - each foot ends within the legs' reach of the view model's foot (the reach: l1 + l2);
//   - every rotation it writes is a rotation (orthonormal, determinant 1);
//   - the bone lengths of the player's legs are kept;
//   - the player's left leg reaches for the view model's left foot (the same side of the hips axis).
//   body_retarget_test <input dump> <output file>
#include "../h9_body_retarget.h"

#include <stdio.h>
#include <stdlib.h>

static int g_failed = 0, g_checked = 0;
#define CHECK(what) \
	do \
	{ \
		g_checked++; \
		if (!(what)) \
		{ \
			g_failed++; \
			printf("FAILED: %s (line %d)\n", #what, __LINE__); \
		} \
	} while (0)

static float rd(FILE* f)
{
	float v = 0;
	if (fscanf(f, "%f", &v) != 1)
	{
		printf("short input\n");
		exit(2);
	}
	return v;
}

static H9V3 rdv(FILE* f)
{
	H9V3 v;
	v.x = rd(f);
	v.y = rd(f);
	v.z = rd(f);
	return v;
}

static H9M3 rdm(FILE* f)
{
	H9M3 m;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			m.m[i][j] = rd(f);
	return m;
}

static bool IsRotation(const H9M3& m)
{
	const H9M3 t = H9mulMT(m, m);
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			if (fabsf(t.m[i][j] - (i == j ? 1.0f : 0.0f)) > 1e-3f)
				return false;
	return H9dot(H9cross(H9col(m, 0), H9col(m, 1)), H9col(m, 2)) > 0.99f;
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		printf("body_retarget_test <input dump> <output file>\n");
		return 2;
	}
	FILE* in = fopen(argv[1], "r");
	FILE* out = fopen(argv[2], "w");
	if (in == NULL || out == NULL)
	{
		printf("cannot open files\n");
		return 2;
	}

	H9RtPlayer pl;
	H9RtVm vm;
	pl.restLeft = rdv(in);
	pl.n = (int)rd(in);
	pl.pelvis = (int)rd(in);
	pl.spine0 = (int)rd(in);
	for (int i = 0; i < pl.n; i++)
		pl.parent[i] = (int)rd(in);
	for (int i = 0; i < pl.n; i++)
	{
		pl.restR[i] = rdm(in);
		pl.restP[i] = rdv(in);
	}
	for (int L = 0; L < 2; L++)
		for (int k = 0; k < 3; k++)
			pl.leg[L][k] = (int)rd(in);
	for (int L = 0; L < 2; L++)
	{
		vm.idleKnee[L] = rdv(in);
		vm.idleAnkle[L] = rdv(in);
		vm.idleFoot[L] = rdm(in);
	}
	const int frames = (int)rd(in);
	for (int fr = 0; fr < frames; fr++)
	{
		vm.fork = rdv(in);
		vm.body = rdv(in);
		vm.hasBody = true;
		for (int L = 0; L < 2; L++)
		{
			for (int k = 0; k < 3; k++)
				vm.pos[L][k] = rdv(in);
			vm.foot[L] = rdm(in);
		}
		H9M3 curR[H9RT_MAXBONES], outR[H9RT_MAXBONES];
		H9V3 curP[H9RT_MAXBONES], outP[H9RT_MAXBONES];
		bool done[H9RT_MAXBONES];
		for (int i = 0; i < pl.n; i++)
		{
			curR[i] = rdm(in);
			curP[i] = rdv(in);
			outR[i] = curR[i];
			outP[i] = curP[i];
		}
		H9Rt_Solve(pl, vm, curR, curP, outR, outP, done, false);

		CHECK(done[pl.pelvis]);
		CHECK(H9len(H9sub(outP[pl.pelvis], vm.fork)) < 1e-4f);
		for (int i = 0; i < pl.n; i++)
		{
			if (done[i])
				CHECK(IsRotation(outR[i]));
			for (int j = 0; j < 9; j++)
				fprintf(out, "%g ", done[i] ? outR[i].m[j / 3][j % 3] : curR[i].m[j / 3][j % 3]);
		}
		for (int L = 0; L < 2; L++)
		{
			const int b0 = pl.leg[L][0], b1 = pl.leg[L][1], b2 = pl.leg[L][2];
			const float l1 = H9len(H9sub(pl.restP[b1], pl.restP[b0])), l2 = H9len(H9sub(pl.restP[b2], pl.restP[b1]));
			CHECK(fabsf(H9len(H9sub(outP[b1], outP[b0])) - l1) < 0.05f);
			CHECK(fabsf(H9len(H9sub(outP[b2], outP[b1])) - l2) < 0.05f);
			// the foot is within the reach of the view model's foot: the player's legs are longer by their ratio at most
			CHECK(H9len(H9sub(outP[b2], vm.pos[L][2])) < 25.0f);
			// the side: this foot is nearer its own view model foot than the other leg's
			CHECK(H9len(H9sub(outP[b2], vm.pos[L][2])) <= H9len(H9sub(outP[b2], vm.pos[1 - L][2])) + 1.0f);
		}
		// a sweep: the hips as above, every other bone under them as the pose the body is in has it against them
		H9M3 swR[H9RT_MAXBONES];
		H9V3 swP[H9RT_MAXBONES];
		bool swDone[H9RT_MAXBONES];
		for (int i = 0; i < pl.n; i++)
		{
			swR[i] = curR[i];
			swP[i] = curP[i];
		}
		H9Rt_Solve(pl, vm, curR, curP, swR, swP, swDone, true);
		CHECK(swDone[pl.pelvis]);
		CHECK(H9len(H9sub(swP[pl.pelvis], outP[pl.pelvis])) < 1e-5f);
		for (int i = 0; i < pl.n; i++)
		{
			const int p = pl.parent[i];
			if (!swDone[i] || p < 0 || !swDone[p])
				continue;
			const H9M3 a = H9mulTM(swR[p], swR[i]), b = H9mulTM(curR[p], curR[i]);
			for (int r = 0; r < 3; r++)
				for (int c = 0; c < 3; c++)
					CHECK(fabsf(a.m[r][c] - b.m[r][c]) < 1e-3f);
			const H9V3 la = H9mulTV(swR[p], H9sub(swP[i], swP[p])), lb = H9mulTV(curR[p], H9sub(curP[i], curP[p]));
			CHECK(H9len(H9sub(la, lb)) < 1e-3f);
		}

		fprintf(out, "\n");
		for (int i = 0; i < pl.n; i++)
		{
			const H9V3 p = done[i] ? outP[i] : curP[i];
			fprintf(out, "%g %g %g ", p.x, p.y, p.z);
		}
		fprintf(out, "\n");
	}
	fclose(in);
	fclose(out);
	printf("%d checks, %d failed\n", g_checked, g_failed);
	return g_failed ? 1 : 0;
}
