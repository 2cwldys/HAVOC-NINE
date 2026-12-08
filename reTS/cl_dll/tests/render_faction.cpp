// Draws the faction window into pictures (24-bit BMP) with the very code the game draws it with, over a canvas of Windows' own drawing with the fonts the
// game takes. No window is opened. An uncompressed 24-bit BMP of the screen's size is the background, where there is one.
//   cl /std:c++17 /EHsc render_faction.cpp gdi32.lib user32.lib && render_faction.exe <output folder> [<background folder>: <w>x<h>.bmp]

#include "faction_msgs.h"

#include <windows.h>

#undef TextOut

using namespace h9fac;

struct Gdi : h9fac::Canvas
{
	int w, h;
	HDC dc;
	HBITMAP bmp;
	unsigned char* px;
	HFONT font[FONTS];
	float made = 0; // the scale the fonts are for

	Gdi(int ww, int hh, const char* back) : w(ww), h(hh)
	{
		dc = CreateCompatibleDC(nullptr);
		BITMAPINFO bi = {};
		bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		bi.bmiHeader.biWidth = w;
		bi.bmiHeader.biHeight = -h;
		bi.bmiHeader.biPlanes = 1;
		bi.bmiHeader.biBitCount = 32;
		bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&px, nullptr, 0);
		SelectObject(dc, bmp);
		memset(px, 40, w * h * 4);
		FILE* f = fopen(back, "rb");
		if (f)
		{
			const int row = (w * 3 + 3) & ~3;
			std::vector<unsigned char> line(row);
			fseek(f, 54, SEEK_SET);
			for (int y = h - 1; y >= 0 && fread(line.data(), 1, row, f) == (size_t)row; y--)
				for (int x = 0; x < w; x++)
					memcpy(px + (y * w + x) * 4, &line[x * 3], 3);
			fclose(f);
		}
		SetBkMode(dc, TRANSPARENT);
	}
	void Fonts()
	{
		if (made == scale)
			return;
		for (int i = 0; i < FONTS; i++)
		{
			if (made)
				DeleteObject(font[i]);
			float em = FONT_DEF[i].size * scale;
			if (em < 9.0f)
				em = 9.0f;
			font[i] = CreateFontA((int)(em * 1.215f + 0.5f), 0, 0, 0, FONT_DEF[i].bold ? 700 : 400, 0, 0, 0, ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Verdana");
		}
		made = scale;
	}
	void Fill(int x, int y, int ww, int hh, const Col& c, int a) override
	{
		GdiFlush();
		for (int j = y < 0 ? 0 : y; j < y + hh && j < h; j++)
			for (int i = x < 0 ? 0 : x; i < x + ww && i < w; i++)
			{
				unsigned char* p = px + (j * w + i) * 4;
				p[0] = (unsigned char)((p[0] * (255 - a) + c.b * a) / 255);
				p[1] = (unsigned char)((p[1] * (255 - a) + c.g * a) / 255);
				p[2] = (unsigned char)((p[2] * (255 - a) + c.r * a) / 255);
			}
	}
	void Text(int f, int x, int y, const char* s, const Col& c) override
	{
		Fonts();
		SelectObject(dc, font[f]);
		SetTextColor(dc, RGB(c.r, c.g, c.b));
		TextOutA(dc, x, y, s, (int)strlen(s));
	}
	int TextW(int f, const char* s) override
	{
		SIZE z = {};
		Fonts();
		SelectObject(dc, font[f]);
		GetTextExtentPoint32A(dc, s, (int)strlen(s), &z);
		return z.cx;
	}
	int Width() override { return w; }
	int Height() override { return h; }
	void Save(const std::string& path)
	{
		GdiFlush();
		const int row = (w * 3 + 3) & ~3, size = row * h;
		BITMAPFILEHEADER fh = {0x4D42, (DWORD)(54 + size), 0, 0, 54};
		BITMAPINFOHEADER ih = {40, w, h, 1, 24, 0, (DWORD)size};
		FILE* f = fopen(path.c_str(), "wb");
		if (!f)
			return;
		fwrite(&fh, 1, 14, f);
		fwrite(&ih, 1, 40, f);
		std::vector<unsigned char> line(row);
		for (int y = h - 1; y >= 0; y--)
		{
			for (int x = 0; x < w; x++)
				memcpy(&line[x * 3], px + (y * w + x) * 4, 3);
			fwrite(line.data(), 1, row, f);
		}
		fclose(f);
	}
};

static std::string s_out, s_back;

static void Shot(const char* name, Ui& ui, const Model& m, int w = 1280, int h = 720)
{
	char size[32];
	snprintf(size, sizeof(size), "%dx%d.bmp", w, h);
	Gdi c(w, h, (s_back + "/" + size).c_str());
	ui.Draw(c, m, 11.0f);
	c.Save(s_out + "/" + name + ".bmp");
	printf("%s\n", name);
}

int main(int argc, char** argv)
{
	s_out = argc > 1 ? argv[1] : ".";
	s_back = argc > 2 ? argv[2] : ".";
	Model m;
	Ui ui;
	ui.own = true;

	// as in the drawing: a captain with the pilot picked and the cursor on PROMOTE, and the leader at the ranks
	Drawn(m, 1);
	ui.sel = 4;
	ui.mx = 840;
	ui.my = 310;
	Shot("members", ui, m);
	ui.mx = ui.my = -1;
	Drawn(m, 0);
	ui.tab = 1;
	ui.rsel = 1;
	Shot("ranks", ui, m);
	Shot("ranks_1920x1080", ui, m, 1920, 1080);
	Shot("ranks_800x600", ui, m, 800, 600);
	m.head.flags |= HF_HIDDEN;
	Shot("ranks_hidden", ui, m);
	ui.tab = 0;
	Shot("members_hidden", ui, m);
	m.head.flags &= ~HF_HIDDEN;
	Shot("members_leader", ui, m);
	ui.tab = 1;
	Drawn(m, 3);
	ui.rsel = -1;
	Shot("ranks_a_member", ui, m);
	Drawn(m, 0, true, 0);
	Shot("ranks_without_pay", ui, m);
	Drawn(m, 0);
	ui.rsel = 1;
	ui.popup = POP_RPAY;
	snprintf(ui.popName, sizeof(ui.popName), "Captain");
	snprintf(ui.typed, sizeof(ui.typed), "150");
	Shot("popup_pay", ui, m);
	ui.popup = POP_RNAME;
	snprintf(ui.popName, sizeof(ui.popName), "Quartermaster");
	snprintf(ui.typed, sizeof(ui.typed), "Quartermaster");
	Shot("popup_rename", ui, m);
	ui.popup = POP_RDEL;
	Shot("popup_remove_rank", ui, m);
	ui.popup = POP_END;
	snprintf(ui.popName, sizeof(ui.popName), "The Black Sun Traders");
	snprintf(ui.typed, sizeof(ui.typed), "The Black");
	Shot("popup_end", ui, m);
	ui.popup = POP_RADD;
	snprintf(ui.typed, sizeof(ui.typed), "Smug");
	Shot("popup_add_rank", ui, m);

	ui.tab = 0;
	ui.sel = 4;
	ui.popup = POP_DISMISS;
	snprintf(ui.popName, sizeof(ui.popName), "Juno Pike");
	Shot("popup_dismiss", ui, m);
	ui.popup = POP_LEADER;
	Shot("popup_leader", ui, m);
	Msg k;
	k.Byte(7).Byte(1).Byte(1).Byte(11);
	const char* people[] = {"Orla Finn", "Cass Mercer", "Jett Alder", "Petra Lun", "Silas Crow", "Noor Haddad", "Gideon Pryce", "Wren Castell", "Tobias Reed", "Yuki Arden", "Marco Bell"};
	for (int i = 0; i < 11; i++)
		k.Short(i + 1).Str(people[i]);
	k.To(m);
	ui.popup = POP_INVITE;
	ui.mx = 600;
	ui.my = 280;
	Shot("popup_invite", ui, m);
	ui.popup = POP_NONE;
	ui.mx = ui.my = -1;

	// a hundred members, scrolled, with what the server said
	std::vector<Who> crowd;
	static char names[100][32];
	for (int i = 0; i < 100; i++)
	{
		snprintf(names[i], 32, i == 45 ? "Maximiliana Wolfeschlegelstein" : "Member %d", i + 1);
		crowd.push_back({names[i], i == 0 ? 0 : i < 5 ? 1 : 2, i % 4 == 0});
	}
	Faction(m, "The Middle Sea Salvagers", 4 | 8, 1, {{"Leader", 31}, {"Officer", 11}, {"Member", 8}}, crowd, 1250000, true);
	Msg().Byte(8).Str("Orla Finn is invited, for 5 minutes.").To(m, 9.0f);
	Msg().Byte(8).Str("Member 7 is now Officer of The Middle Sea Salvagers.").To(m, 10.0f);
	ui.Follow(m);
	ui.scroll = 25;
	ui.sel = 46;
	Shot("members_100", ui, m);
	Shot("members_100_640x480", ui, m, 640, 480);

	// in no faction
	Model o;
	Ui u;
	Msg().Byte(1).Byte(1 | 2).Byte(0).Byte(0).Byte(6).Byte(0).Short(0).Long(0).Long(100000).Long(500).Long(1).Str("").To(o);
	Msg().Byte(6).Byte(2).Long(7).Str("The Black Sun Traders").Long(3).Str("Rust & Co.").To(o);
	Msg().Byte(3).Byte(1).Byte(0).To(o);
	Msg().Byte(4).Byte(3).Byte(1).To(o);
	Shot("no_faction", u, o);
	u.popup = POP_FOUND;
	snprintf(u.typed, sizeof(u.typed), "Deep Sky Salvage");
	Shot("popup_found", u, o);
	return 0;
}
