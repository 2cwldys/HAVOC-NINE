// The team paint (h9_teampaint.h) on the models as they are on disk: every model's skins are read, every texture of the first two sides is painted in
// six colours, and a sheet of a few models is drawn. render_teampaint <models/h9/strategy folder> <gfx/vgui/h9_sides folder> <out folder>
// Whose a thing is goes through what the server really sends: dlls/h9_sentside.h, as AddToFullPack does, then the fields and widths of entity_state_t in
// the mod's delta.lst (<models/h9/strategy folder>/../../../delta.lst). Exit code 0: every model painted for two sides can be painted for any.
#include "../h9_mdlpic.h"
#include "../h9_teamsel_pics.h"
#include "../h9_teampaint.h"
#include "../h9_teampaint_marks.h"
#include "../../dlls/h9_sentside.h"

#include <chrono>
#include <filesystem>
#include <map>
#include <stdio.h>
#include <string>

using namespace h9paint;
typedef std::vector<uint8_t> Bytes;

static int s_bad;
static void Expect(bool ok, const std::string& what)
{
	if (!ok)
		s_bad++, printf("  WRONG  %s\n", what.c_str());
}
static Bytes ReadAll(const std::string& path)
{
	Bytes o;
	if (FILE* f = fopen(path.c_str(), "rb"))
	{
		fseek(f, 0, SEEK_END), o.resize(ftell(f)), fseek(f, 0, SEEK_SET);
		if (fread(o.data(), 1, o.size(), f) != o.size())
			o.clear();
		fclose(f);
	}
	return o;
}
static int At(const Bytes& f, size_t o) { int v; memcpy(&v, &f[o], 4); return v; }

// What the client gets of a field of an entity: its bits as delta.lst has them, nothing when delta.lst does not send it.
static std::map<std::string, int> s_sent;
static void ReadDelta(const std::string& path)
{
	const Bytes f = ReadAll(path);
	std::string t(f.begin(), f.end());
	const size_t from = t.find("\nentity_state_t "), to = t.find("\n}", from == std::string::npos ? 0 : from);
	if (from == std::string::npos || to == std::string::npos)
		return;
	t = t.substr(from, to - from);
	for (size_t at = 0, end; at < t.size(); at = end + 1)
	{
		end = t.find('\n', at);
		if (end == std::string::npos)
			end = t.size();
		char field[64], kind[64];
		int bits;
		if (sscanf(t.substr(at, end - at).c_str(), " DEFINE_DELTA( %63[^,], %63[^,], %d", field, kind, &bits) == 3)
			s_sent[field] = bits;
	}
}
static int Wire(const char* field, int value) { return s_sent.count(field) ? value & ((1 << s_sent[field]) - 1) : 0; }

struct Mdl
{
	Bytes f;
	Layout l;
	const char* Name(int t) const { return (const char*)&f[At(f, 184) + t * 80]; }
	int Field(int t, int k) const { return At(f, At(f, 184) + t * 80 + 64 + k * 4); } // 0 flags, 1 width, 2 height, 3 pixels
	bool Load(const std::string& path)
	{
		f = ReadAll(path);
		if (f.size() < 244 || At(f, 180) <= 0)
			return false;
		l = LayoutOf(At(f, 196), At(f, 192), (const short*)&f[At(f, 200)], [&](int t) { return Name(t); });
		return true;
	}
	// one texture painted; the seconds it took are added
	bool Paint(int b, int r, Rgb c, const Emblem* e, bool own, Bytes& out, double& took) const
	{
		const auto t0 = std::chrono::steady_clock::now();
		const int w = Field(b, 1), h = Field(b, 2), fl = Field(b, 0);
		Bytes x, y;
		Expect(w == Field(r, 1) && h == Field(r, 2), std::string(Name(b)) + ": the two sides' pictures have two sizes");
		Expect(PixelsOf(f, Name(b), w, h, (fl & 64) != 0, x) && PixelsOf(f, Name(r), w, h, (fl & 64) != 0, y), std::string(Name(b)) + " is not read");
		if (x.empty() || x.size() != y.size())
			return false;
		const bool did = Repaint(x.data(), y.data(), 4, w, h, c, (fl & 4) != 0 || strstr(Name(b), "glow"), own ? std::vector<Badge>() : MarksOf(Name(b)), e, out);
		took += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		return did;
	}
	// a skin of the file painted: the first side's textures get the colours (256 of them, for the painter of h9_mdlpic.h)
	void PaintSkin(const Worn& w, Rgb c, const Emblem* e, bool own)
	{
		std::map<int, Bytes> done;
		double took = 0;
		for (int i = 0; i < l.refs; i++)
			if (l.At(w.blue, i) != l.At(w.red, i) && !done.count(l.At(w.blue, i)))
				Paint(l.At(w.blue, i), l.At(w.red, i), c, e, own, done[l.At(w.blue, i)], took);
		for (auto& d : done)
		{
			if (d.second.empty())
				continue;
			const size_t n = d.second.size() / 4;
			uint8_t* px = &f[Field(d.first, 3)];
			// 256 colours for it: some of its pixels, moved to the middle of what is nearest to them, three times
			float c3[256][3];
			for (int i = 0; i < 256; i++)
				for (int k = 0; k < 3; k++)
					c3[i][k] = d.second[(n * i / 256 + i * 37 % 61) % n * 4 + k];
			auto near = [&](const uint8_t* q) {
				int best = 0;
				float least = 1e9f;
				for (int i = 0; i < 256; i++)
				{
					const float x = q[0] - c3[i][0], y = q[1] - c3[i][1], z = q[2] - c3[i][2], e2 = x * x + y * y + z * z;
					if (e2 < least)
						least = e2, best = i;
				}
				return best;
			};
			for (int pass = 0; pass < 3; pass++)
			{
				float sum[256][4] = {};
				for (size_t o = pass; o < n; o += std::max<size_t>(1, n / 8192))
				{
					const uint8_t* q = &d.second[o * 4];
					float* s = sum[near(q)];
					s[0] += q[0], s[1] += q[1], s[2] += q[2], s[3]++;
				}
				for (int i = 0; i < 256; i++)
					for (int k = 0; k < 3 && sum[i][3] > 0; k++)
						c3[i][k] = sum[i][k] / sum[i][3];
			}
			for (int i = 0; i < 256; i++)
				for (int k = 0; k < 3; k++)
					px[n + i * 3 + k] = (uint8_t)(c3[i][k] + 0.5f);
			for (size_t o = 0; o < n; o++)
				px[o] = (uint8_t)near(&d.second[o * 4]);
		}
	}
};

int main(int argc, char** argv)
{
	if (argc < 4)
		return printf("render_teampaint <models/h9/strategy folder> <gfx/vgui/h9_sides folder> <out folder>\n"), 2;
	const std::string models = std::string(argv[1]) + "/", sides = std::string(argv[2]) + "/", outDir = std::string(argv[3]) + "/";

	// the skins: a vehicle of side 3 comes unpainted, a building of side 3 or 4 in a skin its model has not
	{
		const short v[30] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
		const char* const vn[10] = {"a.bmp", "a_msr.bmp", "a_ins.bmp", "a_neutral_d1.bmp", "a_msr_d1.bmp", "a_ins_d1.bmp", "a_neutral_d2.bmp", "a_msr_d2.bmp", "a_ins_d2.bmp", "a_burnt.bmp"};
		const Layout veh = LayoutOf(10, 1, v, [&](int t) { return vn[t]; });
		Worn w = WornOf(veh, 3, 3);
		Expect(veh.kind == K_VEHICLE && w.side == 3 && w.blue == 4 && w.red == 5 && w.plain == 3 && !w.own, "a damaged vehicle of side 3");
		w = WornOf(veh, 8, 2);
		Expect(w.side == 2 && w.blue == 7 && w.red == 8 && w.plain == 8, "a vehicle of side 2");
		Expect(WornOf(veh, 9, 4).side == 0 && WornOf(veh, 0, 0).side == 0 && WornOf(veh, 0, 7).side == 0, "burnt out, nobody's");
		Layout b = veh;
		b.kind = K_BUILDING, b.families = 9;
		w = WornOf(b, 13, 4);
		Expect(w.side == 4 && w.blue == 4 && w.red == 7 && w.plain == 1 && !w.own, "a damaged building of side 4");
		w = WornOf(b, 5, 1);
		Expect(w.side == 1 && w.blue == 5 && w.plain == 5 && w.own, "a wrecked building of side 1");
		Expect(WornOf(b, 2, 0).side == 0 && WornOf(b, 2, 0).plain == 2, "nobody's building");
		b.families = 15;
		w = WornOf(b, 13, 4);
		Expect(w.own && w.plain == 13 && w.blue == 4, "a building with skins for four sides");
		w = WornOf(b, 1, 3);
		Expect(w.side == 3 && w.own && w.plain == 10 && w.blue == 4 && w.red == 7, "the same, sent in nobody's skin");
		b.kind = K_FLAG, b.families = 3;
		w = WornOf(b, 4, 0);
		Expect(w.side == 4 && w.blue == 1 && w.red == 2 && w.plain == 0, "side 4's beacon");
		Expect(WornOf(b, 0, 3).side == 3 && WornOf(b, 0, 3).plain == 0, "side 3's canopy");
		const char* const bn[3] = {"b.bmp", "b_dmg.bmp", "b_wreck.bmp"};
		Expect(LayoutOf(3, 1, v, [&](int t) { return bn[t]; }).kind == K_NONE, "a barricade's skins are its damage");
	}

	ReadDelta(models + "../../../delta.lst");
	Expect(s_sent.count("skin") && s_sent.count("colormap"), "delta.lst is not read, or sends no skin or colormap");

	const Rgb colours[6] = {{240, 216, 36}, {112, 200, 58}, {160, 60, 220}, {10, 10, 12}, {250, 250, 250}, {240, 120, 20}};
	Emblem emblem;
	h9teamsel::Image pic;
	if (h9teamsel::ReadTga(ReadAll(sides + "emblem_hel.tga"), pic))
	{
		emblem.n = pic.w;
		for (size_t i = 3; i < pic.p.size(); i += 4)
			emblem.a.push_back(pic.p[i]);
	}
	Expect(emblem.n >= 8, "no emblem was read");

	int painted = 0, alike = 0, kinds[5] = {};
	size_t bytes = 0;
	double took = 0, most = 0;
	std::map<std::string, int> rows;
	for (const auto& e : std::filesystem::directory_iterator(models))
	{
		Mdl m;
		if (e.path().extension() != ".mdl" || !m.Load(e.path().string()))
			continue;
		kinds[m.l.kind]++;
		if (m.l.kind == K_NONE)
			continue;
		std::map<int, int> pairs;
		for (int s = 0; s < m.l.families; s++)
		{
			const Worn w = WornOf(m.l, s, 3);
			if (w.side == 0)
				continue;
			Expect(w.blue < m.l.families && w.red < m.l.families, e.path().stem().string() + ": a skin it has not");
			for (int i = 0; i < m.l.refs; i++)
				if (m.l.At(w.blue, i) != m.l.At(w.red, i))
					pairs[m.l.At(w.blue, i)] = m.l.At(w.red, i);
		}
		// a thing of each side, whole and damaged, as st_build and mp.dll send it: sides 3 and 4 in nobody's skin
		const std::string path = "models/h9/strategy/" + e.path().filename().string();
		for (int side = 0; side <= 4; side++)
			for (int stage = 0; stage < (m.l.kind == K_WRECK || m.l.kind == K_FLAG ? 1 : 3); stage++)
			{
				const int look = side <= 2 ? side : 0;
				const int skin = m.l.kind == K_BUILDING ? 3 * look + stage : m.l.kind == K_VEHICLE ? look + 3 * stage : m.l.kind == K_WRECK ? 1 + look : look;
				const Worn w = WornOf(m.l, Wire("skin", skin), h9sentside::Side(Wire("colormap", h9sentside::ToSend(side, path.c_str(), 0))));
				Expect(w.side == side, e.path().stem().string() + " of side " + std::to_string(side) + ", stage " + std::to_string(stage) + ": the client takes it for side " + std::to_string(w.side));
			}
		int own = 0;
		for (auto& p : pairs)
		{
			for (const MarkRow& r : MARKS)
				rows[r.stem] += 0 == strncmp(m.Name(p.first), r.stem, strlen(r.stem));
			for (int c = 0; c < 6; c++)
			{
				Bytes out;
				double t = 0;
				const bool did = m.Paint(p.first, p.second, colours[c], c % 2 ? nullptr : &emblem, false, out, t);
				took += t, most = std::max(most, t);
				if (did)
					Expect(out.size() == (size_t)m.Field(p.first, 1) * m.Field(p.first, 2) * 4, "the size of a painted picture"), own += c == 0, painted++, bytes += c == 0 ? out.size() / 3 * 4 : 0;
				else
					alike++;
			}
		}
		Expect(own > 0, e.path().stem().string() + " has nothing to paint");
		printf("  %-20s kind %d, %2d skins, %3d textures of a side, %3d painted\n", e.path().stem().string().c_str(), m.l.kind, m.l.families, (int)pairs.size(), own);
	}
	for (auto& r : rows)
		if (r.second == 0)
			printf("  no texture here for the badges of %s\n", r.first.c_str());
	printf("%d vehicles, %d buildings, %d wrecks, %d flags; %d textures painted, %d alike; %.1f ms each, %.1f the slowest; one side's all together %.1f MB\n", kinds[K_VEHICLE], kinds[K_BUILDING],
		kinds[K_WRECK], kinds[K_FLAG], painted, alike, took * 1000 / std::max(1, painted + alike), most * 1000, bytes / 1048576.0);

	// the sheet: rows of models, columns: as shipped for side 1, then painted
	const struct { const char* model; int skin; } show[] = {{"st_tank", 4}, {"st_heli", 1}, {"st_barracks", 4}, {"st_radar_dish", 3}, {"st_parachute", 1}, {"st_beacon", 1}, {"st_rtower", 3}, {"st_apc_wreck", 2}, {"st_atgun", 3}, {"st_atgun", 4}, {"st_atgun", 5}, {"st_aatower", 3}, {"st_arty", 1}, {"st_truck", 1}, {"st_supply", 1}, {"st_apc", 1}, {"st_buggy", 1}};
	const int W = 260, H = 200, rowsN = (int)(sizeof(show) / sizeof(show[0]));
	Bytes sheet((size_t)W * 5 * H * rowsN * 3, 60);
	for (int r = 0; r < rowsN; r++)
		for (int c = 0; c < 5; c++)
		{
			Mdl m;
			if (!m.Load(models + show[r].model + ".mdl"))
			{
				printf("  %s is not here\n", show[r].model);
				break;
			}
			const Worn w = WornOf(m.l, show[r].skin, 1);
			if (c > 0)
				m.PaintSkin(w, colours[c == 4 ? 5 : c - 1], &emblem, c == 3);
			h9mdlpic::Model p;
			h9mdlpic::View v;
			v.yaw = 35, v.pitch = 20, v.skin = w.blue, v.shine = true;
			Bytes o;
			if (!p.Load(m.f.data(), m.f.size()) || !p.Draw(W, H, v, o))
			{
				Expect(false, std::string(show[r].model) + " is not drawn");
				continue;
			}
			for (int y = 0; y < H; y++)
				for (int x = 0; x < W; x++)
				{
					const uint8_t* q = &o[((size_t)y * W + x) * 4];
					uint8_t* t = &sheet[((size_t)(r * H + y) * W * 5 + c * W + x) * 3];
					for (int i = 0; i < 3; i++)
						t[i] = (uint8_t)(t[i] + (q[i] - t[i]) * q[3] / 255);
				}
		}
	if (FILE* f = fopen((outDir + "teampaint.ppm").c_str(), "wb"))
		fprintf(f, "P6\n%d %d\n255\n", W * 5, H * rowsN), fwrite(sheet.data(), 1, sheet.size(), f), fclose(f);
	printf(s_bad ? "%d WRONG\n" : "all right\n", s_bad);
	return s_bad ? 1 : 0;
}
