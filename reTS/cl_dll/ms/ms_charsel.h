// ---- MS character screen ---------------------------------------------------------------------------------------------------------
// Master Sword's character selection screen on an adventure map (msscript, HAVOC 9's Master Sword Classic plugin), ported from Master
// Sword Rebirth's client (MSRevive/MasterSwordRebirth, src/game/client/ui/ms/vgui_choosecharacter.cpp and .h; Half-Life SDK license,
// as reTS). As Classic's: a title, the map being entered, a figure for each of the player's characters standing in front of
// the view (its player model, the gun it holds), its name, level, class and title under it, Delete with a question first, and Create
// New for an empty slot; a new character's page has a male and a female figure (the classes too, where the server has them on)
// and a name box. The mouse is the player's while it
// is up; a figure under the mouse is lit and raises its gun, a chosen one plays an animation before the choice goes out.
//
// The server (msscript's charwindow.cpp) sends the plugin-registered user message MSChar, and takes the console commands
// "ms_charsel ..." back. A server sends MSChar only to a game that says it reads it (an unknown user message drops a TS client):
// the userinfo key _mschar is the protocol, 2. Set to 0 in the console (_mschar 0) the server shows its H9 VGUI panel with number
// keys instead, as it does for a game without this screen.
#pragma once

struct cl_entity_s;
struct model_s;

// From CHud::Init: hooks MSChar, registers the userinfo key _mschar, adds the HUD element.
void MSCharSel_Init();
// From CHud::VidInit, by name (the elements that register through AddHudElem are not walked there): a map starts, the screen goes.
void MSCharSel_VidInit();
// True while the screen is up: the cursor is the player's and the clicks are the screen's.
bool MSCharSel_IsUp();
// From CHud::Redraw: the words and the buttons.
void MSCharSel_Draw();
// From IN_MouseEvent while the cursor is up and no VGUI window owns it: the mouse buttons as the engine sees them.
void MSCharSel_HandleMouse(int buttons);
// From TeamFortressViewport::KeyInput: true when the screen took the key (the game does not see it).
bool MSCharSel_KeyInput(bool down, int keynum);
// From HUD_DrawNormalTriangles: the room, the pedestals and the beam, behind the figures.
void MSCharSel_DrawBackdrop();
// From HUD_CreateEntities: the figures added to this frame's entities.
void MSCharSel_CreateEntities();

// The renderer's part (ms_charsel_figure.cpp, CStudioModelRenderer::StudioDrawMSFigure): whether an entity is one of the figures,
// and where it stands this frame, relative to the view.
bool MSCharSel_IsFigure(const struct cl_entity_s* ent);
struct MSCharSelPose
{
	float dist, right, up; // in front of the eye, to its right, above it, in world units
	float scale;           // of the model
	float yaw;             // degrees turned from facing the eye (to the figure's own left)
	float ambient, shade;  // its light
	bool ghost;            // an empty slot's: violet, lit evenly
	struct model_s* gun;   // the gun's p_ model on its bones, or null
};
bool MSCharSel_FigurePose(const struct cl_entity_s* ent, MSCharSelPose& pose);
// ---- end MS character screen -------------------------------------------------------------------------------------------------------
