// ---- H9 VGUI: the panels -----------------------------------------------------------------------
// What h9_vgui.cpp shows for a server: the twin of an AMX text menu (CH9MenuPanel), a notice
// (CH9NoticePanel) and a plugin's own layout (CH9ServerPanel). Each draws its art, the
// sprites/tsm_panel.spr or sprites/tsm_banner.spr frame through a nine-slice, and its text in the
// textscheme fonts, and none of them ever takes the mouse or the keyboard (docs\H9_VGUI.txt).
#pragma once

#include <VGUI_Panel.h>
#include <VGUI_Bitmap.h>
#include <VGUI_Font.h>
#include <VGUI_Color.h>

#include "h9_vgui.h"
#include "h9_panel_v2.h"

// A built-in art: frame 0 of a sprite as RGBA, and where its text goes, in art pixels.
struct CH9Art
{
	int wide;
	int tall;
	unsigned char* rgba; // wide * tall * 4
	int insetL, insetT, insetR, insetB; // the content box: inside the rail and the brackets
	int corner;                         // the nine-slice corner: chamfer, rim and a bracket's arm

	// "#panel" or "#banner", read from the sprite once; NULL when the sprite is missing or broken.
	static const CH9Art* Find(const char* name);
};

// An art stretched to a panel of any size as a nine-slice: the corners keep their shape, the edges are stretched along their length, the
// middle both ways. The nine pieces are textures made once (H9ArtBitmap), since VGUI1 frees none. Draw it right after H9ArtBitmap gave it:
// there is one of each art, fitted to the size asked for last.
class CH9ArtBitmap : public vgui::Image
{
public:
	explicit CH9ArtBitmap(const CH9Art* art);
	void Fit(int wide, int tall, float scale);
	void Remake() { m_bMade = false; } // in the player's new colour, at the next paint
	void SetAlpha(int alpha); // 255 opaque

protected:
	void paint(vgui::Panel* panel) override;

private:
	int Corner() const;
	bool Make(vgui::Panel* panel);

	const CH9Art* m_pArt;
	int m_iIds[9];
	bool m_bMade;
	int m_iDcx, m_iDcy; // a corner on the panel
};
CH9ArtBitmap* H9ArtBitmap(const CH9Art* art, int wide, int tall, float scale);

// The new look of a server's menus, notices and panels (h9_panel_v2.h) and of Apollo RP's HUD (h9_arphud_v2.h) on Roleplay and Adventure: H9PanelV2_Arp says
// whether it is worn here (cl_h9_arp_ui, on a map with characters or a server that sends Apollo RP's HUD), H9PanelV2_ArpFrame is its painter: the command UI's,
// at the size the player gives these panels (cl_h9_vgui_scale and cl_h9_fontscale: h9_hud_scale and h9_text_scale go on working).
bool H9PanelV2_Arp();
// cl_h9_vgui_scale, held to what the panels take
float H9PanelV2_UserScale();
// The window of a long text (vgui_MOTDWindow.cpp) takes the look on or off, once a frame.
void H9TextWindow_Look();
cmdui::Ui& H9PanelV2_ArpFrame();
// The painter of the panels where they are: Strategy's own, or the one above.
cmdui::Ui& H9PanelV2_Frame();

// The base of every H9 panel: its art behind it, its text in the scheme fonts, deaf to input.
class CH9Surface : public vgui::Panel
{
public:
	CH9Surface();

	void SetArt(const CH9Art* art, float scale); // NULL for a plain dark box
	void SetAlpha(int alpha);                    // 255 opaque
	void ContentBox(int& x0, int& y0, int& x1, int& y1);

	// H9: the UI v2 look (h9_panel_v2.h). The panels then keep their place and their input and paint nothing themselves; h9_vgui.cpp draws them
	// from the HUD with DrawV2. A panel is laid out again when it changes.
	static bool V2() { return s_bV2; }
	static void SetV2(bool on) { s_bV2 = on; }

	// Never under the cursor, so a click always reaches what is behind it.
	vgui::Panel* isWithinTraverse(int x, int y) override;

	// H9: the boxes at the right of a title's row (h9_minimize.h), each a bit: the "X" rightmost, the "_" and the "^" left of it. A panel that
	// wants them says which, how tall its title's row is, and whether it is rolled up; paints them last; and asks which one a point of the
	// screen is on (0 none). hot: that box is lit, the mouse is on it.
	enum { TB_CLOSE = 1, TB_MIN = 2, TB_ROLL = 4 };
	void SetTitleBoxes(int boxes, int rowTall, bool rolled, bool window);
	int TitleBoxHit(int mx, int my);
	void SetTitleBoxHot(int box) { m_iTbHot = box; }
	// What the boxes take of the row's width, with the room before them
	int TitleBoxesWide() const;

protected:
	void paintBackground() override;

	void Text(vgui::Font* font, int x, int y, const char* text, int r, int g, int b);
	void Box(int x0, int y0, int x1, int y1, int r, int g, int b, int alpha);
	void Frame(int x0, int y0, int x1, int y1, int r, int g, int b, int alpha);
	void PaintTitleBoxes();
	bool TitleBoxAt(int box, int& x0, int& y0, int& x1, int& y1);

	void DrawTitleBoxesV2(h9panel::Painter& p);
	static bool s_bV2;
	int m_iInX = 14, m_iInY = 10; // the v2 content box's margins

	const CH9Art* m_pArt;
	int m_iTb = 0, m_iTbRow = 16, m_iTbHot = 0; // the title's boxes, its row's height, the lit box
	bool m_bTbRolled = false, m_bTbWindow = false;
	float m_flScale;
	int m_iAlpha;
	bool m_bPlainBox; // without art: a dark box behind (a menu, a panel), or nothing (a notice)
};

// The pictures of Apollo RP's items for the panels: sprites/h9_arpicons.spr, a sheet of 32 x 32 frames, and sprites/h9_arpicons.txt, which
// names them, a line for each (the item's name, a bar, the frame); modelling/arpicons makes both. H9ItemPicture is the frame of an item's
// picture, -1 for none (a name the sheet does not have, or no sheet).
int H9ItemPicture(const char* itemName);

// A picture on its own: a frame of the sheet at a whole number of times its size, with nothing behind it.
class CH9PicturePanel : public CH9Surface
{
public:
	CH9PicturePanel();
	bool SetPicture(int frame, int times); // false when the frame cannot be had; the panel is then to stay hidden
	int Side() const { return m_iSide; }

protected:
	void paintBackground() override {}
	void paint() override;

private:
	int m_iFrame;
	int m_iTimes;
	int m_iSide;
};

// The fonts every panel draws in: the textscheme's schemes, stepped down when text must fit.
vgui::Font* H9Font(int which, int step);
int H9TextWide(vgui::Font* font, const char* text);
int H9FontTall(vgui::Font* font);

// The twin of an AMX text menu: a title, numbered rows with details, a footer, on the panel art.
class CH9MenuPanel : public CH9Surface
{
public:
	CH9MenuPanel();
	void SetMenu(const H9MenuDef& def);
	void Layout(); // size from the art and the text, place in the left column of the safe area
	const char* Id() const { return m_Def.id; }
	// H9: its "_" in the title's row (h9_minimize.h), in the panel's own pixels; false while it has none (cl_h9_minimize 0)
	bool MinBox(int& x0, int& y0, int& x1, int& y1);
	void SetMinHot(bool hot) { m_bMinHot = hot; }
	// H9: its "^" left of the "_", a "V" while it is rolled up; false while it has none (cl_h9_minimize 0)
	bool RollBox(int& x0, int& y0, int& x1, int& y1);
	void SetRollHot(bool hot) { m_bRollHot = hot; }
	// Rolled up, the panel is its title's row alone, where it stands; rolled down, all of it again
	void SetRolled(bool rolled);
	bool Rolled() const { return m_bRolled; }
	// H9: the key of the pressable row under a point of the screen, 0 for none (h9_vgui_mouse.h); the row under the mouse is lit, the one
	// a first click marked more so
	int RowAt(int mx, int my);
	void SetRowHot(int key) { m_iRowHot = key; }
	void SetRowMarked(int key) { m_iRowMarked = key; }
	void DrawV2(cmdui::Ui& ui);

protected:
	void paint() override;

private:
	H9MenuDef m_Def;
	int m_iRowHot = 0;    // the key of the row under the mouse, 0 none
	int m_iRowMarked = 0; // the key of the row a first click marked, 0 none
	vgui::Font* m_pFont;
	vgui::Font* m_pDetail;
	int m_iRowTall;
	int m_iDetailTall;
	int m_iNumberWide;
	bool m_bFooter;
	bool m_bMinHot = false; // the mouse is on its "_"
	bool m_bRollHot = false; // on its "^"
	bool m_bRolled = false;
	int m_iFullTall = 0;     // its height rolled down
	int RolledTall();
	h9panel::MenuFit m_Fit;
	void StandAt(int wide, int tall); // the left column of the safe area
};

// A notice: one to six lines on the banner art, plain, large (a flash) or over a progress bar.
class CH9NoticePanel : public CH9Surface
{
public:
	CH9NoticePanel();
	void SetNotice(const H9NoticeDef& def);
	void Layout(int maxTall); // its size; a banner's scale comes down to keep within maxTall (0: none)
	const H9NoticeDef& Def() const { return m_Def; }
	void DrawV2(cmdui::Ui& ui);

protected:
	void paint() override;

private:
	H9NoticeDef m_Def;
	vgui::Font* m_pFont;
	int m_iLineTall;
	int m_iLines;
	char m_szLines[6][H9V_NOTICE_LEN]; // the rows as drawn: a line of the text wider than the panel may be takes more than one
	int m_iLineOf[6];                  // the line of the text each belongs to
	h9panel::NoticeFit m_Fit;
};

// A plugin's own panel: labels, built-in images, buttons on number keys and progress bars.
class CH9ServerPanel : public CH9Surface
{
public:
	CH9ServerPanel();
	void SetDef(const H9PanelDef& def);
	void Layout();
	// H9: rolled up, the panel is its title's row alone, where it stands; boxes: CH9Surface's title boxes it has
	void SetChrome(int boxes, bool rolled);
	const H9PanelDef& Def() const { return m_Def; }
	H9PanelDef& EditDef() { return m_Def; }
	// H9: the control of the enabled, visible button under a point of the screen, 0 for none; the one under the mouse is lit, the one a
	// first click marked more so
	int ButtonAt(int mx, int my);
	void SetButtonHot(int ctl) { m_iBtnHot = ctl; }
	void SetButtonMarked(int ctl) { m_iBtnMarked = ctl; }
	void DrawV2(cmdui::Ui& ui);

protected:
	void paint() override;

private:
	int m_iBtnHot = 0;
	int m_iBtnMarked = 0;
	void CtrlRect(const H9CtrlDef& c, int& x0, int& y0, int& x1, int& y1);
	const H9CtrlDef* TitleCtrl() const; // the label its title is
	H9PanelDef m_Def;
	float m_flUnit; // pixels a virtual unit
	int m_iBoxes = 0;
	bool m_bRolled = false;
};
// ---- end H9 VGUI ------------------------------------------------------------------------------
