// H9: a player's own weapon models over the server's custom hands copies (h9_ownweapons.cpp)
#pragma once

struct model_s;

// cl_h9_ownweapons, archived (hud.cpp at init)
void H9OwnWeapons_Init();

// StudioDrawModel, for the view model: the model to draw in place of the one the server sent. A copy of the custom hands
// (models/matchmode/<set>/<file>) becomes the player's own models/<file> when that file is not the stock one; any other
// model, and every model with cl_h9_ownweapons 0, is returned as it is.
struct model_s* H9OwnWeapons_ViewModel(struct model_s* model);
