// ---- H9 long texts: the scrolled text of the message of the day (vgui_MOTDWindow.cpp) and of the rally menus (vgui_H9RallyMenu.cpp) ----------------
// VGUI's scroll panel with the same bars, buttons, sizes and clicks in both looks: with the new look off, all of it is CTFScrollPanel's and TextPanel's
// own drawing; with it on, the text, the bar and its arrows are drawn with the command UI (h9_longtext_v2.h).
#pragma once

#include "VGUI_ScrollBar.h"
#include "VGUI_ScrollPanel.h"
#include "VGUI_TextImage.h"
#include "VGUI_TextPanel.h"

#include "h9_longtext_v2.h"
#include "vgui_TeamFortressViewport.h"

#include <string>

// When the new look is on, and what it is drawn with
struct H9LongLook
{
	bool (*on)();
	cmdui::Ui& (*frame)();
};

class CH9LongButton : public CTFScrollButton
{
public:
	CH9LongButton(const H9LongLook& look, int arrow) : CTFScrollButton(arrow, "", 0, 0, 16, 16), m_look(look), m_arrow(arrow) {}
	virtual void paint()
	{
		if (!m_look.on())
		{
			CTFScrollButton::paint();
			return;
		}
		longtext::Arrow(m_look.frame(), 0, 0, // while a panel paints, the engine counts from its corner: a place on the screen would be added twice
			 (float)getWide(), (float)getTall(), m_arrow, isArmed());
	}

private:
	H9LongLook m_look;
	int m_arrow;
};

class CH9LongSlider : public CTFSlider
{
public:
	CH9LongSlider(const H9LongLook& look, int x, int y, int wide, int tall, bool vertical) : CTFSlider(x, y, wide, tall, vertical), m_look(look) {}
	virtual void paintBackground()
	{
		if (!m_look.on())
		{
			CTFSlider::paintBackground();
			return;
		}
		int wide, tall, from, to;
		getPaintSize(wide, tall);
		getNobPos(from, to);
		longtext::Slider(m_look.frame(), 0, 0, (float)wide, (float)tall, (float)from, (float)to, isVertical());
	}

private:
	H9LongLook m_look;
};

// CTFScrollPanel with those two
class CH9LongScroll : public vgui::ScrollPanel
{
public:
	CH9LongScroll(const H9LongLook& look, int x, int y, int wide, int tall) : ScrollPanel(x, y, wide, tall)
	{
		for (int i = 0; i < 2; i++)
		{
			ScrollBar* bar = i ? getHorizontalScrollBar() : getVerticalScrollBar();
			bar->setButton(new CH9LongButton(look, i ? ARROW_LEFT : ARROW_UP), 0);
			bar->setButton(new CH9LongButton(look, i ? ARROW_RIGHT : ARROW_DOWN), 1);
			bar->setSlider(i ? new CH9LongSlider(look, tall, 0, wide - (tall * 2), tall, false) : new CH9LongSlider(look, 0, wide - 1, wide, (tall - (wide * 2)) + 2, true));
			bar->setPaintBorderEnabled(false);
			bar->setPaintBackgroundEnabled(false);
			bar->setPaintEnabled(false);
		}
	}
};

// The text in such a scroll panel
class CH9LongText : public vgui::TextPanel
{
public:
	CH9LongText(const H9LongLook& look, vgui::ScrollPanel* scroll) : TextPanel("", 0, 0, 64, 64), m_look(look), m_scroll(scroll) { setParent(scroll->getClient()); }
	void SetWords(const char* text)
	{
		m_words = text;
		setText(text);
	}
	// As big as its text: with today's look the stock window's way (the text's size when wrapped to what the scroll panel shows). The caller validates the
	// scroll panel afterwards.
	void Fit()
	{
		int wide, tall;
		if (m_look.on())
		{
			wide = Wide();
			tall = (int)ceilf(longtext::Lines(m_look.frame(), 0, 0, (float)wide, m_words.c_str(), cmdui::F_BODY, longtext::TEXT_PX, longtext::LINE_H, cmdui::TEXT, 0, 0, false));
		}
		else
		{
			getTextImage()->setSize(m_scroll->getClientClip()->getWide(), m_scroll->getClientClip()->getTall());
			getTextImage()->getTextSizeWrapped(wide, tall);
		}
		setSize(wide, tall);
	}

	// The widest of its lines before any is broken
	float Longest()
	{
		float most = 0;
		for (size_t i = 0; i < m_words.size();)
		{
			const size_t e = m_words.find('\n', i);
			const std::string line = m_words.substr(i, (e == std::string::npos ? m_words.size() : e) - i);
			most = fmaxf(most, (float)m_look.frame().TextW(line.substr(0, 255).c_str(), cmdui::F_BODY, longtext::TEXT_PX));
			i = e == std::string::npos ? m_words.size() : e + 1;
		}
		return most;
	}

protected:
	virtual void paint()
	{
		if (!m_look.on())
		{
			TextPanel::paint();
			return;
		}
		int x = 0, y = 0, cx = 0, cy = 0;
		localToScreen(x, y);
		m_scroll->getClientClip()->localToScreen(cx, cy);
		longtext::Lines(m_look.frame(), 0, 0, (float)Wide(), m_words.c_str(), cmdui::F_BODY, longtext::TEXT_PX, longtext::LINE_H, cmdui::TEXT, (float)(cy - y), (float)(cy - y + m_scroll->getClientClip()->getTall()));
	}

private:
	int Wide() { return m_scroll->getWide() - m_scroll->getVerticalScrollBar()->getWide() - 4; } // the bar may come or not: the lines stay
	H9LongLook m_look;
	vgui::ScrollPanel* m_scroll;
	std::string m_words;
};
