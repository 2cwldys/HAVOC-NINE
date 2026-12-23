//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose:
//
// $NoKeywords: $
//=============================================================================

#pragma once

#include <VGUI_Font.h>


// handle to an individual scheme
typedef int SchemeHandle_t;


// Register console variables, etc..
void Scheme_Init();

// H9: goes up each time the schemes' fonts are made again at a new size (CSchemeManager::H9FontPoll): a panel laid out before lays
// itself out again.
int H9Scheme_FontGen();
// H9: the factor the schemes' text is drawn at on this screen (cl_h9_fontscale, or the screen's own when it is 0)
float H9Scheme_TextScale(int xRes, int yRes);
// H9: how much bigger or smaller than the screen's own size the player has set the text (cl_h9_fontscale; 1 while it is 0): for the new look, whose letters
// come from the command UI's fonts and grow with the screen by themselves
float H9Scheme_TextStep(int xRes, int yRes);


//-----------------------------------------------------------------------------
// Purpose: Handles the loading of text scheme description from disk
//			supports different font/color/size schemes at different resolutions
//-----------------------------------------------------------------------------
class CSchemeManager
{
public:
	// initialization
	CSchemeManager(int xRes, int yRes);
	virtual ~CSchemeManager();

	// scheme handling
	SchemeHandle_t getSchemeHandle(const char* schemeName);

	// getting info from schemes
	vgui::Font* getFont(SchemeHandle_t schemeHandle);
	void getFgColor(SchemeHandle_t schemeHandle, int& r, int& g, int& b, int& a);
	void getBgColor(SchemeHandle_t schemeHandle, int& r, int& g, int& b, int& a);
	void getFgArmedColor(SchemeHandle_t schemeHandle, int& r, int& g, int& b, int& a);
	void getBgArmedColor(SchemeHandle_t schemeHandle, int& r, int& g, int& b, int& a);
	void getFgMousedownColor(SchemeHandle_t schemeHandle, int& r, int& g, int& b, int& a);
	void getBgMousedownColor(SchemeHandle_t schemeHandle, int& r, int& g, int& b, int& a);
	void getBorderColor(SchemeHandle_t schemeHandle, int& r, int& g, int& b, int& a);

	// H9: makes the fonts again when cl_h9_fontscale has changed since they were made; called every frame
	void H9FontPoll();

private:
	class CScheme;
	CScheme* m_pSchemeList;
	int m_iNumSchemes;

	// Resolution we were initted at.
	int m_xRes;
	int m_yRes;		   // H9
	float m_flFontSet; // H9: cl_h9_fontscale as the fonts were made

	CScheme* getSafeScheme(SchemeHandle_t schemeHandle);
};
