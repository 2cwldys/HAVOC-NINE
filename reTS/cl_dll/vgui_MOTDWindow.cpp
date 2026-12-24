//=========== (C) Copyright 1996-2002 Valve, L.L.C. All rights reserved. ===========
//
// The copyright to the contents herein is the property of Valve, L.L.C.
// The contents may be used and/or copied only with the written permission of
// Valve, L.L.C., or in accordance with the terms and conditions stipulated in
// the agreement/contract under which the contents have been supplied.
//
// Purpose:
//
// $Workfile:     $
// $Date:         $
//
//-----------------------------------------------------------------------------
// $Log: $
//
// $NoKeywords: $
//=============================================================================

#include "VGUI_Font.h"
#include "VGUI_ScrollPanel.h"
#include "VGUI_TextImage.h"

#include <VGUI_StackLayout.h>

#include "hud.h"
#include "cl_util.h"
#include "camera.h"
#include "kbutton.h"
#include "const.h"

#include "vgui_int.h"
#include "vgui_TeamFortressViewport.h"
#include "vgui_H9Panel.h"	// H9PanelV2_Arp
#include "h9_cmdui_engine.h" // H9CmdUi_ArpFrame
#include "vgui_H9LongText.h"

#define MOTD_TITLE_X XRES(16)
#define MOTD_TITLE_Y YRES(16)

#define MOTD_WINDOW_X XRES(112)
#define MOTD_WINDOW_Y YRES(80)
#define MOTD_WINDOW_SIZE_X XRES(424)
#define MOTD_WINDOW_SIZE_Y YRES(312)

// H9: on a Roleplay or an Adventure map the window wears the new look (cl_h9_arp_ui 1; h9_longtext_v2.h): the same places, button and keys, only the
// drawing is another. Everywhere else, and with 0, the pieces below draw as the stock ones do.
namespace
{
const H9LongLook LOOK = {H9PanelV2_Arp, H9CmdUi_ArpFrame};

class CTextWindowBack : public CTransparentPanel
{
public:
	CTextWindowBack(int trans, const char* title) : CTransparentPanel(trans, MOTD_WINDOW_X, MOTD_WINDOW_Y, MOTD_WINDOW_SIZE_X, MOTD_WINDOW_SIZE_Y) { snprintf(m_title, sizeof(m_title), "%s", title ? title : ""); }
	void paintBackground() override
	{
		if (!LOOK.on())
		{
			CTransparentPanel::paintBackground();
			return;
		}
		int wide, tall;
		getSize(wide, tall);
		longtext::Frame(LOOK.frame(), 0, 0, // from the panel's own corner: the engine adds its place while it paints
			 (float)wide, (float)tall, m_title);
	}

private:
	char m_title[96];
};
class CTextWindowBorder : public LineBorder
{
public:
	CTextWindowBorder(Color c) : LineBorder(c) {}

protected:
	void paint(Panel* panel) override
	{
		if (!LOOK.on())
			LineBorder::paint(panel);
	}
};
class CTextWindowTitle : public Label // the new look has it in the window's head
{
public:
	CTextWindowTitle(int x, int y) : Label("", x, y) {}

protected:
	void paint() override
	{
		if (!LOOK.on())
			Label::paint();
	}
	void paintBackground() override
	{
		if (!LOOK.on())
			Label::paintBackground();
	}
};
class CTextWindowButton : public CommandButton
{
public:
	CTextWindowButton(const char* text, int x, int y, int wide, int tall) : CommandButton(text, x, y, wide, tall) { snprintf(m_words, sizeof(m_words), "%s", text ? text : ""); }
	void paint() override
	{
		if (!LOOK.on())
		{
			CommandButton::paint();
			return;
		}
		int wide, tall;
		getSize(wide, tall);
		longtext::Button(LOOK.frame(), 0, 0, (float)wide, (float)tall, m_words, isArmed());
	}
	void paintBackground() override
	{
		if (!LOOK.on())
			CommandButton::paintBackground();
	}

private:
	char m_words[MAX_BUTTON_SIZE];
};
} // namespace

//-----------------------------------------------------------------------------
// Purpose: Displays the MOTD and basic server information
//-----------------------------------------------------------------------------
class CMessageWindowPanel : public CMenuPanel
{
public:
	CMessageWindowPanel(const char* szMOTD, const char* szTitle, bool iShadeFullScreen, bool iRemoveMe, int x, int y, int wide, int tall);
	void Look(); // H9: the text's size again when the look has changed while the window is up

private:
	CTransparentPanel* m_pBackgroundPanel;
	ScrollPanel* m_pScroll;
	CH9LongText* m_pText;
	float m_flLook; // the new look's scale the text was laid out for, 0 the stock look
	void Fit();
	void Place(int wide, int tall); // the window that big, in the middle of the screen
	Label* m_pTitle;
	CommandButton* m_pButton;
};
static CMessageWindowPanel* s_pLatest = nullptr; // the window made last

// From the server panels' every frame (h9_vgui.cpp), never from a paint. The message of the day opens before the server's first Roleplay message says what
// kind of map this is, so the look may come a moment after the window.
void H9TextWindow_Look()
{
	if (s_pLatest && s_pLatest->isVisible())
		s_pLatest->Look();
}

//-----------------------------------------------------------------------------
// Purpose: Creates a new CMessageWindowPanel
// Output : CMenuPanel - interface to the panel
//-----------------------------------------------------------------------------
CMenuPanel* CMessageWindowPanel_Create(const char* szMOTD, const char* szTitle, bool iShadeFullscreen, bool iRemoveMe, int x, int y, int wide, int tall)
{
	return new CMessageWindowPanel(szMOTD, szTitle, iShadeFullscreen, iRemoveMe, x, y, wide, tall);
}

//-----------------------------------------------------------------------------
// Purpose: Constructs a message panel
//-----------------------------------------------------------------------------
CMessageWindowPanel::CMessageWindowPanel(const char* szMOTD, const char* szTitle, bool iShadeFullscreen, bool iRemoveMe, int x, int y, int wide, int tall) : CMenuPanel(iShadeFullscreen ? 100 : 255, iRemoveMe, x, y, wide, tall)
{
	// Get the scheme used for the Titles
	CSchemeManager* pSchemes = gViewPort->GetSchemeManager();

	// schemes
	SchemeHandle_t hTitleScheme = pSchemes->getSchemeHandle("Title Font");
	SchemeHandle_t hMOTDText = pSchemes->getSchemeHandle("Briefing Text");

	// color schemes
	int r, g, b, a;

	// Create the window
	m_pBackgroundPanel = new CTextWindowBack(iShadeFullscreen ? 255 : 100, szTitle);
	m_pBackgroundPanel->setParent(this);
	m_pBackgroundPanel->setBorder(new CTextWindowBorder(Color(255 * 0.7, 170 * 0.7, 0, 0)));
	m_pBackgroundPanel->setVisible(true);

	int iXSize, iYSize, iXPos, iYPos;
	m_pBackgroundPanel->getPos(iXPos, iYPos);
	m_pBackgroundPanel->getSize(iXSize, iYSize);

	// Create the title
	Label* pLabel = new CTextWindowTitle(iXPos + MOTD_TITLE_X, iYPos + MOTD_TITLE_Y);
	pLabel->setParent(this);
	pLabel->setFont(pSchemes->getFont(hTitleScheme));
	pLabel->setFont(Scheme::sf_primary1);

	pSchemes->getFgColor(hTitleScheme, r, g, b, a);
	pLabel->setFgColor(r, g, b, a);
	pLabel->setFgColor(Scheme::sc_primary1);
	pSchemes->getBgColor(hTitleScheme, r, g, b, a);
	pLabel->setBgColor(r, g, b, a);
	pLabel->setContentAlignment(vgui::Label::a_west);
	pLabel->setText("%s", szTitle);
	m_pTitle = pLabel;

	// Create the Scroll panel
	ScrollPanel* pScrollPanel = new CH9LongScroll(LOOK, iXPos + XRES(16), iYPos + MOTD_TITLE_Y * 2 + YRES(16), iXSize - XRES(32), iYSize - (YRES(48) + BUTTON_SIZE_Y * 2));
	pScrollPanel->setParent(this);

	//force the scrollbars on so clientClip will take them in account after the validate
	pScrollPanel->setScrollBarAutoVisible(false, false);
	pScrollPanel->setScrollBarVisible(true, true);
	pScrollPanel->validate();

	// Create the text panel
	CH9LongText* pText = new CH9LongText(LOOK, pScrollPanel); // its parent is the scroll panel's client

	// get the font and colors from the scheme
	pText->setFont(pSchemes->getFont(hMOTDText));
	pSchemes->getFgColor(hMOTDText, r, g, b, a);
	pText->setFgColor(r, g, b, a);
	pSchemes->getBgColor(hMOTDText, r, g, b, a);
	pText->setBgColor(r, g, b, a);
	pText->SetWords(szMOTD);
	m_pScroll = pScrollPanel;
	m_pText = pText;

	// Get the total size of the MOTD text and resize the text panel (CH9LongText::Fit)
	// First, set the size so that the client's wdith is correct at least because the
	//  width is critical for getting the "wrapped" size right.
	// You'll see a horizontal scroll bar if there is a single word that won't wrap in the
	//  specified width.
	m_flLook = LOOK.on() ? LOOK.frame().Scale() : 0.0f;

	CommandButton* pButton = new CTextWindowButton(CHudTextMessage::BufferedLocaliseTextString("#Menu_OK"), iXPos + XRES(16), iYPos + iYSize - YRES(16) - BUTTON_SIZE_Y, CMENU_SIZE_X, BUTTON_SIZE_Y);
	pButton->addActionSignal(new CMenuHandler_TextWindow(HIDE_TEXTWINDOW));
	pButton->setParent(this);
	m_pButton = pButton;
	Fit();
	s_pLatest = this;
}

// The scroll bars are on when the text is measured, so that it is wrapped beside them; then they show when there is something to scroll
void CMessageWindowPanel::Fit()
{
	const int most = XRES(424), high = MOTD_WINDOW_SIZE_Y, beside = XRES(32), around = YRES(48) + BUTTON_SIZE_Y * 2;
	if (m_flLook > 0.0f) // the new look: as big as its text needs, up to the stock window's size
	{
		const int bar = m_pScroll->getVerticalScrollBar()->getWide() + 8;
		Place(V_min(most, V_max((int)XRES(220), (int)m_pText->Longest() + bar + beside)), high);
		m_pScroll->validate();
		m_pText->Fit();
		int wide, tall, words, lines;
		m_pBackgroundPanel->getSize(wide, tall);
		m_pText->getSize(words, lines);
		Place(wide, V_min(high, V_max((int)YRES(150), lines + around + (int)YRES(8))));
		m_pScroll->validate();
	}
	else
		Place(most, high);
	m_pText->Fit();
	m_pScroll->setScrollBarAutoVisible(true, true);
	m_pScroll->setScrollBarVisible(false, false);
	m_pScroll->validate();
}

void CMessageWindowPanel::Place(int wide, int tall)
{
	const int x = wide == (int)XRES(424) ? (int)MOTD_WINDOW_X : (ScreenWidth - wide) / 2, y = tall == (int)MOTD_WINDOW_SIZE_Y ? (int)MOTD_WINDOW_Y : (ScreenHeight - tall) / 2;
	m_pBackgroundPanel->setBounds(x, y, wide, tall);
	m_pTitle->setPos(x + MOTD_TITLE_X, y + MOTD_TITLE_Y);
	m_pScroll->setBounds(x + XRES(16), y + MOTD_TITLE_Y * 2 + YRES(16), wide - XRES(32), tall - (YRES(48) + BUTTON_SIZE_Y * 2));
	m_pButton->setPos(x + XRES(16), y + tall - YRES(16) - BUTTON_SIZE_Y);
	if (m_flLook > 0.0f) // from one side of the text to the other
		m_pButton->setSize(wide - XRES(32), m_pButton->getTall());
}

void CMessageWindowPanel::Look()
{
	const float look = LOOK.on() ? LOOK.frame().Scale() : 0.0f;
	if (look == m_flLook)
		return;
	m_flLook = look;
	m_pScroll->setScrollBarAutoVisible(false, false);
	m_pScroll->setScrollBarVisible(true, true);
	m_pScroll->validate();
	Fit();
}
