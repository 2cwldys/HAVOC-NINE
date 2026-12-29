// ---- H9 Strategy: whose a vehicle or a building is, as the server sends it -----------------------------------------------------------------------
// The models of models/h9/strategy have skins for two sides; a thing of side 3 or 4 is sent in nobody's skin and the client paints it (cl_dll/
// h9_teampaint.cpp). An entity's team is not sent (delta.lst has it for players only), so AddToFullPack puts the side in the entity's colormap: it is
// in every delta.lst, 16 bits, and nothing else uses it for these models (it recolours a model's "remap" textures; they have none). An older client
// shows them unpainted, and so does this one on an older server. (mp.dll change 166; tools/strategy/st_paint_sent.test.mjs and render_teampaint.cpp)
#pragma once
#include <string.h>

namespace h9sentside
{
const char FOLDER[] = "models/h9/strategy/";
const int MARK = 0x5300; // no colormap of the game: a player's is his number, a body's the two colours of its owner

// The colormap to send for an entity that is no player: as it is, but for a thing of side 3 or 4.
inline int ToSend(int team, const char* model, int colormap)
{
	return (team == 3 || team == 4) && colormap == 0 && model && 0 == strncmp(model, FOLDER, sizeof(FOLDER) - 1) ? MARK | team : colormap;
}
// The side a colormap says, 3 or 4; else 0.
inline int Side(int colormap) { return colormap == (MARK | 3) ? 3 : colormap == (MARK | 4) ? 4 : 0; }

// The side of an AI soldier in play, in a player's model: the client puts the side's mark on him (cl_dll/h9_sidemark.cpp). `post`: 1 to 4 a side, 99 a zone's
// neutral defenders (msscript's guards.cpp), sent as 5. A man of no side, a dead one and one with colours of his own are sent as they are.
const char PEOPLE[] = "models/player/";
const int MARK_MAN = 0x5400;
inline int SoldierToSend(int post, const char* model, int colormap)
{
	const int side = post >= 1 && post <= 4 ? post : post == 99 ? 5 : 0;
	return side != 0 && colormap == 0 && model && 0 == strncmp(model, PEOPLE, sizeof(PEOPLE) - 1) ? MARK_MAN | side : colormap;
}
// The side such a colormap says, 1 to 4, 5 neutral; else 0.
inline int Soldier(int colormap) { return (colormap & ~7) == MARK_MAN && (colormap & 7) <= 5 ? colormap & 7 : 0; }
// The colours of a colormap: a soldier's mark is none.
inline int Colours(int colormap) { return (colormap & ~7) == MARK_MAN ? 0 : colormap; }
} // namespace h9sentside
