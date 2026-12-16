// Pictures of the gore with no game: the same limbs, wounds, shells, pools, sprays and streams as the client draws (cl_dll/h9_gore_mesh.h,
// h9_gore_blood.h), by a small software renderer, on a floor before a wall.
//   gore_pic <art folder (gfx/h9gore)> <out.tga> <seconds after the blow> <blood 0-3> <what> <model.mdl> [...]
// what: a word of parts to take off, one for each model (the last goes on): H head burst, h head cut, A a left and right arm, a one at the
// elbow, L a leg, l one at the knee, 0 nothing. The bodies lie in the last frame of a death sequence when the file has one.
#include "../h9_gore_blood.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

using namespace h9gore;

typedef std::vector<unsigned char> Blob;

static bool ReadWhole(const std::string& path, Blob& out)
{
	FILE* f = fopen(path.c_str(), "rb");
	if (f == nullptr)
		return false;
	fseek(f, 0, SEEK_END);
	out.resize(ftell(f));
	fseek(f, 0, SEEK_SET);
	const bool ok = fread(out.data(), 1, out.size(), f) == out.size();
	fclose(f);
	return ok;
}

struct Image
{
	int w = 0, h = 0;
	std::vector<unsigned char> rgba;
	void At(float u, float v, bool wrap, float* out) const
	{
		float x = u * w - 0.5f, y = v * h - 0.5f;
		const int x0 = (int)floorf(x), y0 = (int)floorf(y);
		const float fx = x - x0, fy = y - y0;
		out[0] = out[1] = out[2] = out[3] = 0;
		for (int k = 0; k < 4; k++)
		{
			int px = x0 + (k & 1), py = y0 + (k >> 1);
			px = wrap ? ((px % w) + w) % w : (px < 0 ? 0 : (px >= w ? w - 1 : px));
			py = wrap ? ((py % h) + h) % h : (py < 0 ? 0 : (py >= h ? h - 1 : py));
			const float q = ((k & 1) ? fx : 1 - fx) * ((k >> 1) ? fy : 1 - fy);
			for (int c = 0; c < 4; c++)
				out[c] += q * rgba[(py * w + px) * 4 + c] / 255.0f;
		}
	}
};

static bool LoadTga(const std::string& path, Image& im)
{
	Blob b;
	if (!ReadWhole(path, b) || b.size() < 18 || b[2] != 2 || b[16] != 32)
		return false;
	im.w = b[12] | b[13] << 8;
	im.h = b[14] | b[15] << 8;
	im.rgba.resize(im.w * im.h * 4);
	for (int i = 0; i < im.w * im.h; i++)
	{
		const unsigned char* p = &b[18 + i * 4];
		im.rgba[i * 4] = p[2], im.rgba[i * 4 + 1] = p[1], im.rgba[i * 4 + 2] = p[0], im.rgba[i * 4 + 3] = p[3];
	}
	return true;
}

// ---- the screen

static const int SS = 2, W = 1200 * SS, H = 750 * SS;
static std::vector<float> g_rgb(W* H * 3), g_z(W* H, 1e9f);
static V3 g_eye, g_fwd, g_right, g_up;
static float g_zoom;

static void Triangle(const V3* at, const float (*uv)[2], const Image* im, bool wrap, V3 colour, float alpha, bool write)
{
	float x[3], y[3], z[3];
	for (int i = 0; i < 3; i++)
	{
		const V3 r = Sub(at[i], g_eye);
		z[i] = Dot(r, g_fwd);
		if (z[i] < 4)
			return;
		x[i] = W * 0.5f + Dot(r, g_right) / z[i] * g_zoom * W;
		y[i] = H * 0.5f - Dot(r, g_up) / z[i] * g_zoom * W;
	}
	const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
	if (fabsf(area) < 1e-4f)
		return;
	const int x0 = (int)floorf(fmaxf(0, fminf(x[0], fminf(x[1], x[2])))), x1 = (int)ceilf(fminf(W - 1, fmaxf(x[0], fmaxf(x[1], x[2]))));
	const int y0 = (int)floorf(fmaxf(0, fminf(y[0], fminf(y[1], y[2])))), y1 = (int)ceilf(fminf(H - 1, fmaxf(y[0], fmaxf(y[1], y[2]))));
	for (int py = y0; py <= y1; py++)
		for (int px = x0; px <= x1; px++)
		{
			const float sx = px + 0.5f, sy = py + 0.5f;
			const float b = ((sx - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (sy - y[0])) / area, c = ((x[1] - x[0]) * (sy - y[0]) - (sx - x[0]) * (y[1] - y[0])) / area, a = 1 - b - c;
			if (a < 0 || b < 0 || c < 0)
				continue;
			const float iz = a / z[0] + b / z[1] + c / z[2], d = 1 / iz;
			const int i = py * W + px;
			if (d > g_z[i] + (write ? 0.0f : 0.02f))
				continue;
			float t[4] = {1, 1, 1, 1};
			if (im != nullptr && im->w > 0)
				im->At((a * uv[0][0] / z[0] + b * uv[1][0] / z[1] + c * uv[2][0] / z[2]) * d, (a * uv[0][1] / z[0] + b * uv[1][1] / z[1] + c * uv[2][1] / z[2]) * d, wrap, t);
			const float q = write ? 1.0f : t[3] * alpha;
			g_rgb[i * 3] = g_rgb[i * 3] * (1 - q) + t[0] * colour.x * q;
			g_rgb[i * 3 + 1] = g_rgb[i * 3 + 1] * (1 - q) + t[1] * colour.y * q;
			g_rgb[i * 3 + 2] = g_rgb[i * 3 + 2] * (1 - q) + t[2] * colour.z * q;
			if (write)
				g_z[i] = d;
		}
}

static float Lamp(V3 n)
{
	const V3 l = Unit(Vec(0.35f, -0.5f, 0.9f));
	const float d = Dot(n, l);
	static const float dark = getenv("DARK") ? (float)atof(getenv("DARK")) : 1.0f;
	return dark * 0.42f + dark * 0.62f * (d > 0 ? d : 0);
}

// ---- the world: a floor at 0 and a wall at y = 70

static const float WALL = 70.0f;
struct Room : Host
{
	bool Trace(V3 a, V3 b, V3& at, V3& n) override
	{
		float best = 2;
		if (a.z >= 0 && b.z < 0)
			best = a.z / (a.z - b.z), n = Vec(0, 0, 1);
		if (a.y <= WALL && b.y > WALL && (WALL - a.y) / (b.y - a.y) < best)
			best = (WALL - a.y) / (b.y - a.y), n = Vec(0, -1, 0);
		if (best > 1)
			return false;
		at = Add(a, Mul(Sub(b, a), best));
		return true;
	}
	void Sound(int, V3, float, int) override {}
	void Sparks(V3) override {}
	float dark = getenv("DARK") ? (float)atof(getenv("DARK")) : 1.0f; // the light of the place
	V3 Light(V3) override { return Vec(dark, dark, dark); }
	V3 Where(int) override { return Vec(0, 0, 0); }
} g_room;

// ---- a model

struct Model
{
	Blob data, texData;
	Skel s;
	std::vector<Image> tex;
	std::vector<Mat> bones;
	Bytes D() const { return Bytes{data.data(), (int)data.size()}; }
	Bytes T() const { return texData.empty() ? D() : Bytes{texData.data(), (int)texData.size()}; }

	bool Load(const std::string& path)
	{
		if (!ReadWhole(path, data) || !BuildSkel(data.data(), (int)data.size(), s))
			return false;
		DropBare(D(), s);
		if (D().I32(180) == 0)
			ReadWhole(path.substr(0, path.size() - 4) + "T.mdl", texData) || ReadWhole(path.substr(0, path.size() - 4) + "t.mdl", texData);
		const Bytes t = T();
		for (int i = 0; i < t.I32(180); i++)
		{
			const int o = t.I32(184) + i * 80, w = t.I32(o + 68), h = t.I32(o + 72), px = t.I32(o + 76);
			Image im;
			im.w = w;
			im.h = h;
			im.rgba.resize(w * h * 4, 255);
			for (int k = 0; k < w * h && t.Has(px, w * h + 768); k++)
				for (int c = 0; c < 3; c++)
					im.rgba[k * 4 + c] = t.p[px + w * h + t.p[px + k] * 3 + c];
			tex.push_back(im);
		}
		return true;
	}

	float Value(int at, int frame) const // a run-length channel, as the engine reads it
	{
		const Bytes d = D();
		while (d.Has(at, 4))
		{
			const int valid = d.p[at], total = d.p[at + 1];
			if (total == 0)
				return 0;
			if (frame < total)
				return d.I16(at + 2 * (frame < valid ? frame + 1 : valid));
			frame -= total;
			at += 2 * (valid + 1);
		}
		return 0;
	}

	// the last frame of a sequence whose name has die or dead in it, else the first frame of the first
	void Pose()
	{
		const Bytes d = D();
		bones.resize(s.numbones);
		int seq = 0, frame = 0;
		for (int i = 0; i < d.I32(HDR_NUMSEQ) && !getenv("STAND"); i++)
		{
			const int o = d.I32(HDR_SEQS) + i * SEQ_SIZE;
			const std::string name((const char*)d.p + o, strnlen((const char*)d.p + o, 32));
			if (d.I32(o + SEQ_SEQGROUP) == 0 && (name.find("die") != std::string::npos || name.find("dead") != std::string::npos || name.find("death") != std::string::npos))
			{
				seq = i;
				frame = d.I32(o + SEQ_NUMFRAMES) - 1;
				break;
			}
		}
		const int o = d.I32(HDR_SEQS) + seq * SEQ_SIZE, anim = d.I32(o + SEQ_ANIMINDEX), motion = d.I32(o + SEQ_MOTIONBONE), type = d.I32(o + SEQ_MOTIONTYPE);
		const bool in = d.I32(o + SEQ_SEQGROUP) == 0;
		for (int i = 0; i < s.numbones; i++)
		{
			float v[6];
			const int b = d.I32(HDR_BONES) + i * BONE_SIZE;
			for (int j = 0; j < 6; j++)
			{
				v[j] = d.F32(b + BONE_VALUE + j * 4);
				const int off = in ? (unsigned short)d.I16(anim + i * 12 + j * 2) : 0;
				if (off != 0)
					v[j] += Value(anim + i * 12 + off, frame) * d.F32(b + BONE_SCALE + j * 4);
				if (i == motion && j < 3 && (type & (1 << j)) != 0)
					v[j] = 0;
			}
			const Mat local = FromAngles(v, v + 3);
			bones[i] = s.parent[i] >= 0 ? Concat(bones[s.parent[i]], local) : local;
		}
	}

	const Image* Skin(int ref) const
	{
		const Bytes t = T();
		const int at = t.I32(200) + ref * 2; // skinindex
		const int i = t.Has(at, 2) ? t.I16(at) : 0;
		return i >= 0 && i < (int)tex.size() ? &tex[i] : nullptr;
	}

	void Draw(const Mat* b) const
	{
		const Bytes d = D();
		const int numparts = d.I32(HDR_NUMBODYPARTS);
		for (int bp = 0; bp < numparts; bp++)
		{
			const int mo = d.I32(d.I32(HDR_BODYPARTS) + bp * BODYPART_SIZE + BODYPART_MODELS);
			const int vb = d.I32(mo + MODEL_VERTBONES), verts = d.I32(mo + MODEL_VERTS);
			for (int k = 0; k < d.I32(mo + MODEL_NUMMESH); k++)
			{
				const int me = d.I32(mo + MODEL_MESHES) + k * MESH_SIZE;
				const Image* im = Skin(d.I32(me + 8));
				int t = d.I32(me + MESH_TRIS);
				for (int n; (n = d.I16(t)) != 0;)
				{
					t += 2;
					const bool fan = n < 0;
					n = abs(n);
					for (int j = 2; j < n; j++)
					{
						const int idx[3] = {fan ? 0 : (j % 2 == 0 ? j - 2 : j - 1), fan ? j - 1 : (j % 2 == 0 ? j - 1 : j - 2), j};
						V3 at[3];
						float uv[3][2];
						for (int c = 0; c < 3; c++)
						{
							const int o = t + idx[c] * 8, v = d.I16(o);
							at[c] = Apply(b[d.p[vb + v]], Vec(d.F32(verts + v * 12), d.F32(verts + v * 12 + 4), d.F32(verts + v * 12 + 8)));
							uv[c][0] = im != nullptr ? d.I16(o + 4) / (float)im->w : 0;
							uv[c][1] = im != nullptr ? d.I16(o + 6) / (float)im->h : 0;
						}
						const V3 nrm = Unit(Cross(Sub(at[2], at[0]), Sub(at[1], at[0])));
						const float l = Lamp(nrm);
						Triangle(at, uv, im, true, Vec(l, l, l), 1, true);
					}
					t += n * 8;
				}
			}
		}
	}
};

static Image g_solid[TEX_OPAQUE_N], g_blood[BT_ALL];

static void Solid(int tex, const Corner* c, V3 n)
{
	const V3 at[3] = {c[0].at, c[1].at, c[2].at};
	const float uv[3][2] = {{c[0].u, c[0].v}, {c[1].u, c[1].v}, {c[2].u, c[2].v}};
	const float l = Lamp(n) * 1.05f;
	Triangle(at, uv, &g_solid[tex], true, Vec(l, l, l), 1, true);
}

int main(int argc, char** argv)
{
	if (argc < 7)
	{
		printf("gore_pic <art folder> <out.tga> <seconds> <blood 0-3> <what> <model.mdl> ...\n");
		return 2;
	}
	const std::string art = std::string(argv[1]) + "/";
	const float seconds = (float)atof(argv[3]);
	const int blood = atoi(argv[4]);
	static const char* const solid[TEX_OPAQUE_N] = {"wound_red", "wound_green", "wound_metal", "wound_dry", "wound_yellow", "burst_red", "burst_green", "burst_metal", "burst_dry", "burst_yellow", "meat_red",
		"meat_green", "meat_metal", "meat_dry", "meat_yellow", "bone"};
	static const char* const liquid[BT_N] = {"splat1", "splat2", "splat3", "splat4", "spray1", "spray2", "stream1", "stream2", "stream3", "pool1", "pool2", "drop", "mist", "hole", "slash", "foot"};
	for (int i = 0; i < TEX_OPAQUE_N; i++)
		if (!LoadTga(art + solid[i] + ".tga", g_solid[i]))
			printf("no %s\n", solid[i]);
	for (int i = 0; i < BT_N; i++)
		if (!LoadTga(art + liquid[i] + ".tga", g_blood[i]))
			printf("no %s\n", liquid[i]);
	for (int i = 0; i < BT_DROP; i++)
		if (!LoadTga(art + liquid[i] + "_shine.tga", g_blood[BT_SHINE + i]))
			printf("no %s_shine\n", liquid[i]);

	const int models = argc - 6;
	const float spread = 95.0f, width = spread * models;
	// the camera over them
	const V3 look = Vec(getenv("LOOKX") ? (float)atof(getenv("LOOKX")) : 0.0f, getenv("LOOKY") ? (float)atof(getenv("LOOKY")) : 22.0f, getenv("LOOKZ") ? (float)atof(getenv("LOOKZ")) : 12.0f);
	g_eye = Vec(0, -60.0f - width * 0.62f, 60 + width * 0.26f);
	g_fwd = Unit(Sub(look, g_eye));
	g_right = Unit(Cross(g_fwd, Vec(0, 0, 1)));
	g_up = Cross(g_right, g_fwd);
	g_zoom = getenv("ZOOM") ? (float)atof(getenv("ZOOM")) : 1.0f;

	// the floor and the wall, in tiles
	for (int x = -30; x < 30; x++)
		for (int y = -30; y < 18; y++)
			for (int k = 0; k < 2; k++)
			{
				const float s = 16, a = x * s, b = k == 0 ? y * s : (y + 30) * s * 0.5f, c = 0.36f + 0.05f * ((x + y) & 1) + (k == 1 ? 0.08f : 0);
				if (k == 0 && b >= WALL)
					continue;
				const float b1 = k == 0 ? fminf(b + s, WALL) : b + s * 0.5f;
				const V3 p[4] = {k == 0 ? Vec(a, b, 0) : Vec(a, WALL, b), k == 0 ? Vec(a + s, b, 0) : Vec(a + s, WALL, b), k == 0 ? Vec(a + s, b1, 0) : Vec(a + s, WALL, b1),
					k == 0 ? Vec(a, b1, 0) : Vec(a, WALL, b1)};
				const float none[3][2] = {{0, 0}, {0, 0}, {0, 0}};
				const V3 t0[3] = {p[0], p[1], p[2]}, t1[3] = {p[0], p[2], p[3]}, col = Mul(Vec(c, c * 0.98f, c * 0.93f), g_room.dark);
				Triangle(t0, none, nullptr, false, col, 1, true);
				Triangle(t1, none, nullptr, false, col, 1, true);
			}

	static BloodShow show;
	show.host = &g_room;
	show.Clear();
	const Numbers stock = StockNumbers();
	(void)stock;
	struct Piece
	{
		int kind; // 0 limb, 1 shell
		Model* m;
		LimbShape l;
		Shell shell;
		Flight f;
		unsigned int seed;
		bool burst;
	};
	std::vector<Piece> pieces;
	std::vector<Wound> wounds;
	std::vector<Corner> holes[2];
	V3 firstTrunk = Vec(0, 0, 0);
	std::string parts = argv[5];

	for (int i = 0; i < models; i++)
	{
		Model* m = new Model;
		if (!m->Load(argv[6 + i]))
		{
			printf("%s: not read\n", argv[6 + i]);
			continue;
		}
		m->Pose();
		// the body on the floor, its middle where it belongs
		float lo = 1e9f;
		V3 sum = Vec(0, 0, 0);
		int n = 0;
		EachTriangle(m->D(), 0, [&](const V3* at, const int* b, int, int) {
			for (int c = 0; c < 3; c++)
			{
				const V3 p = Apply(m->bones[b[c]], at[c]);
				lo = p.z < lo ? p.z : lo;
				sum = Add(sum, p);
				n++;
			}
		});
		const float x = (i - (models - 1) * 0.5f) * spread;
		const V3 mid = Mul(sum, 1.0f / n);
		Mat place = About(Vec(0, 0, 1), 0.5f + i * 1.1f, Vec(0, 0, 0));
		const V3 turned = Turn(place, mid);
		place.m[0][3] = x - turned.x;
		place.m[1][3] = 4 - turned.y;
		place.m[2][3] = -lo;
		for (Mat& b : m->bones)
			b = Concat(place, b);

		const unsigned int seed = 4711 + i * 101;
		const V3 blow = Unit(Vec(0.15f, 1, 0.1f)); // towards the wall
		std::vector<std::pair<int, int>> cuts;
		// a hole in the chest and the thigh and a cut across the back, from where the picture is seen, while nothing is folded yet
		const auto hole = [&](int bone, bool slash, float off) {
			if (bone < 0)
				return;
			const V3 at = slash ? Mul(Add(Col(m->bones[bone], 3), Col(m->bones[m->s.pelvis], 3)), 0.5f) : Add(Col(m->bones[bone], 3), Vec(off, 0, 0)), way = Unit(Sub(at, Vec(at.x, g_eye.y, g_eye.z)));
			HoleMesh h;
			if (FindHole(m->D(), m->s, 0, m->bones.data(), Sub(at, Mul(way, 8)), way, slash ? 4.5f : 2.6f, seed + bone, h))
				DrawHole(h, m->bones.data(), [&](const Corner* c) { holes[slash ? 1 : 0].insert(holes[slash ? 1 : 0].end(), c, c + 3); });
			else
				printf("no hole at bone %d\n", bone);
		};
		if (getenv("HOLES"))
		{
			hole(m->s.neck, true, 0);
			hole(m->s.pelvis, false, 2);
			hole(m->s.cut[PART_LEGL][LEVEL_NEAR], false, 0);
			hole(m->s.cut[PART_LEGR][LEVEL_FAR], false, 0);
		}
		int lost = 0;
		const size_t from = parts.find(',');
		const std::string mine = parts.substr(0, from);
		if (from != std::string::npos)
			parts = parts.substr(from + 1);
		for (char c : mine)
		{
			if (c == 'H' || c == 'h')
				cuts.push_back({PART_HEAD, c == 'H' ? HEAD_BURST : HEAD_CUT});
			else if (c == 'A' || c == 'a')
				cuts.push_back({c == 'A' ? PART_ARML : PART_ARMR, c == 'A' ? LEVEL_NEAR : LEVEL_FAR});
			else if (c == 'L' || c == 'l')
				cuts.push_back({c == 'L' ? PART_LEGL : PART_LEGR, c == 'L' ? LEVEL_NEAR : LEVEL_FAR});
		}
		for (const auto& cut : cuts)
		{
			Piece p;
			p.m = m;
			p.kind = 0;
			p.seed = seed + cut.first * 7;
			p.burst = cut.first == PART_HEAD && cut.second == HEAD_BURST;
			BuildShape(m->D(), m->s, 0, cut.first, cut.second, p.l);
			if (!p.l.ok)
			{
				printf("%s: no part %d\n", argv[6 + i], cut.first);
				continue;
			}
			lost++;
			const V3 stand = getenv("STAND") ? Col(m->bones[p.l.cutBone], 3) : Add(Vec(x, -6, 0), Vec(0, 0, cut.first == PART_HEAD ? 62.0f : (cut.first < PART_LEGL ? 48.0f : 30.0f)));
			if (p.burst)
			{
				Shell shells[SHELLS];
				BuildShells(m->D(), m->s, 0, p.l.cutBone, p.seed, shells);
				for (int k = 0; k < SHELLS; k++)
				{
					if (shells[k].tris.empty())
						continue;
					Piece q = p;
					q.kind = 1;
					q.shell = shells[k];
					Dice dice(p.seed + 13 * k);
					Launch(q.f, dice, Add(stand, shells[k].mid), Unit(Add(blow, Mul(Unit(shells[k].mid), 0.6f))), 70, 0, Vec(0, 0, 0), shells[k].thick);
					pieces.push_back(q);
				}
				show.now = 0;
				show.Through(stand, blow, 180, blood, p.seed, true);
				show.Pieces(stand, blow, 120, blood, p.seed, 9, 1);
			}
			else
			{
				Dice dice(p.seed);
				Launch(p.f, dice, stand, blow, 60, i * 1.3f, p.l.longWay, p.l.thick);
				pieces.push_back(p);
				show.now = 0;
				show.Through(stand, blow, 90, blood, p.seed, true);
			}
			FoldBody(m->s, p.l, m->bones.data());
			Wound w;
			PlaceWound(p.l.lid[1], m->bones.data(), blood, p.burst, p.seed, w);
			wounds.push_back(w);
		}
		if (lost == 0)
			show.Through(Vec(x, -6, 45), blow, 60, blood, seed, false);
		m->Draw(m->bones.data());
		const V3 trunk = Mul(Add(Col(m->bones[m->s.pelvis >= 0 ? m->s.pelvis : 0], 3), Col(m->bones[m->s.neck >= 0 ? m->s.neck : 0], 3)), 0.5f);
		show.PoolUnder(i + 1, trunk, blood, 20.0f + 7.0f * lost, false);
		if (i == 0)
			firstTrunk = trunk;
	}

	const float dt = 1.0f / 60;
	for (float t = 0; t < seconds; t += dt)
	{
		show.now = t;
		for (int k = 1; k <= models; k++)
			show.PoolUnder(k, Vec(-9999, 0, 0), blood, 0, false); // not moved: their bodies lie
		for (const Wound& w : wounds)
			if (t < 3 && blood != BLOOD_NONE && (int)(t * 60) % 4 == 0)
				show.Jet(w.centre, w.out, (0.4f + 0.6f * fabsf(sinf(t * 7))) * (1 - t / 3.2f), blood, w.seed + (unsigned int)(t * 1000));
		show.Step(dt);
		for (Piece& p : pieces)
			Fly(
				p.f, dt, [&](V3 a, V3 b, V3& at, V3& n) { return g_room.Trace(a, b, at, n); },
				[&](V3 at, V3 n, float speed) {
					if (speed > 120)
						show.Splash(at, n, Unit(p.f.vel), p.kind == 0 ? 6.0f : 2.5f, blood, p.seed + (unsigned int)speed, false);
				});
	}
	// WALK=1: someone walks through the first pool and on, leaving bloody prints (CROUCH=1 walks slowly and neatly)
	if (getenv("WALK") != nullptr)
	{
		const bool crouch = getenv("CROUCH") != nullptr;
		const float speed = crouch ? 90.0f : 150.0f, y = firstTrunk.y + 4;
		const float from = firstTrunk.x - 90, to = firstTrunk.x + 260;
		for (float t = 0; t < (to - from) / speed; t += dt)
		{
			show.now = seconds + t;
			show.Walk(99, Vec(from + speed * t, y, 0.5f), 1, crouch);
			show.Step(dt);
		}
		show.now += 1;
		show.Step(dt);
		for (int k = 0; getenv("DUMP") != nullptr && k < MAX_PRINTS; k++)
			if (show.PrintAt(k)->strength > 0)
				printf("print %d: %.0f %.1f %s %.2f%s\n", k, show.PrintAt(k)->at.x, show.PrintAt(k)->at.y, show.PrintAt(k)->left ? "L" : "R", show.PrintAt(k)->strength, show.PrintAt(k)->smear ? " smear" : "");
	}
	for (Piece& p : pieces)
	{
		Mat at = p.f.rot;
		at.m[0][3] = p.f.pos.x, at.m[1][3] = p.f.pos.y, at.m[2][3] = p.f.pos.z;
		if (p.kind == 0)
		{
			std::vector<Mat> b(p.m->s.numbones);
			PoseLimb(p.m->s, p.l, p.seed, at, b.data());
			p.m->Draw(b.data());
			Wound w;
			PlaceWound(p.l.lid[0], b.data(), blood, false, p.seed, w);
			wounds.push_back(w);
			continue;
		}
		for (const ShellTri& t : p.shell.tris)
		{
			const Image* im = p.m->Skin(t.mesh);
			V3 v[3], in[3];
			float uv[3][2], iu[3][2];
			for (int c = 0; c < 3; c++)
			{
				v[c] = Apply(at, t.c[c].at);
				uv[c][0] = im != nullptr ? t.c[c].s / (float)im->w : 0;
				uv[c][1] = im != nullptr ? t.c[c].t / (float)im->h : 0;
				in[c] = Apply(at, Mul(t.c[c].at, 0.90f));
				iu[c][0] = t.c[c].at.x * 0.14f;
				iu[c][1] = t.c[c].at.y * 0.14f + t.c[c].at.z * 0.1f;
			}
			const V3 nrm = Unit(Cross(Sub(v[2], v[0]), Sub(v[1], v[0])));
			const float l = Lamp(nrm), l2 = Lamp(Mul(nrm, -1));
			const bool front = Dot(nrm, Sub(g_eye, v[0])) > 0;
			if (front)
				Triangle(v, uv, im, true, Vec(l, l, l), 1, true);
			else
				Triangle(in, iu, &g_solid[TEX_MEAT_RED + blood], true, Vec(l2, l2, l2), 1, true);
		}
	}
	for (const Wound& w : wounds)
		DrawWound(w, Solid);
	show.EachLump([&](const Lump& l) {
		Mat at = l.f.rot;
		at.m[0][3] = l.f.pos.x, at.m[1][3] = l.f.pos.y, at.m[2][3] = l.f.pos.z;
		DrawLump(l.seed, at, l.size, l.tex, Solid);
	});
	const auto liquidTri = [&](int tex, V3 c, float alpha, const BloodCorner* t) {
		const V3 at[3] = {t[0].at, t[1].at, t[2].at};
		const float uv[3][2] = {{t[0].u, t[0].v}, {t[1].u, t[1].v}, {t[2].u, t[2].v}};
		Triangle(at, uv, &g_blood[tex], false, Mul(c, 1.0f), alpha, false);
	};
	show.Draw(g_eye, g_right, g_up, 0, liquidTri);
	show.Draw(g_eye, g_right, g_up, 1, liquidTri);
	for (int k = 0; k < 2; k++)
		for (size_t i = 0; i + 2 < holes[k].size(); i += 3)
		{
			const BloodCorner t[3] = {{holes[k][i].at, holes[k][i].u, holes[k][i].v}, {holes[k][i + 1].at, holes[k][i + 1].u, holes[k][i + 1].v}, {holes[k][i + 2].at, holes[k][i + 2].u, holes[k][i + 2].v}};
			liquidTri(k == 0 ? BT_HOLE : BT_SLASH, HoleColour(blood), 1, t);
		}
	printf("%s: %d splashes, %d streams, %d pools, %d drops, %d lumps, %d limbs and shells, %d wounds, %d prints\n", argv[2], show.Count(0), show.Count(1), show.Count(2), show.Count(3), show.Count(4),
		(int)pieces.size(), (int)wounds.size(), show.Count(5));

	FILE* f = fopen(argv[2], "wb");
	if (f == nullptr)
		return 1;
	unsigned char head[18] = {0, 0, 2};
	head[12] = (W / SS) & 255, head[13] = (W / SS) >> 8, head[14] = (H / SS) & 255, head[15] = (H / SS) >> 8, head[16] = 24, head[17] = 0x20;
	fwrite(head, 1, 18, f);
	for (int y = 0; y < H / SS; y++)
		for (int x = 0; x < W / SS; x++)
			for (int c = 2; c >= 0; c--)
			{
				float v = 0;
				for (int k = 0; k < SS * SS; k++)
				{
					const float q = g_rgb[((y * SS + k / SS) * W + x * SS + k % SS) * 3 + c];
					v += (q > 1 ? 1 : q) / (SS * SS);
				}
				fputc((int)(powf(v, 0.8f) * 255), f);
			}
	fclose(f);
	return 0;
}
