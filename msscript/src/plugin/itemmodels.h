// msscript: the models of some Classic items that TS has no model for (itemmodels.cpp).
#pragma once

// At the map's start on an adventure map (while models can be precached): every model of the table
void MSItemModels_Precache();
// An item's model lying on the ground ("models/msscript/w_apple.mdl"), or NULL: the item's own script says it
const char *MSItemModels_World(const char *pszScript);
// Every frame for a living player: pszItem is the item script of the weapon held (NULL: none or not ours to dress),
// Stand the TS weapon it is shown as (34 katana, 35 seal knife). Puts the item's own view and third-person models
// on the player in place of the stand-in's, and the stand-in's back when the item has none
void MSItemModels_Hold(edict_t *pEdict, const char *pszItem, int Stand);
// The item whose own view model this is ("models/msscript/v_club.mdl" gives "blunt_club"), or NULL
const char *MSItemModels_ItemOfView(const char *pszView);
// The item's name and description in HAVOC 9's setting, for the inventory to show in place of the Classic script's
// (inventory.cpp reads names from the scripts, which are Classic's and carry no setting). False: no text of ours
bool MSItemModels_Text(const char *pszScript, const char **ppszName, const char **ppszDesc);
// The kind of damage the item's blows deal in HAVOC 9's setting, Classic's name ("lightning" for the Shock Baton), for
// the inventory's element (inventory.h msitemkind_t::Element). NULL: none of ours
const char *MSItemModels_Element(const char *pszScript);
