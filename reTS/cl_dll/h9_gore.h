// H9 gore on the client (h9_gore.cpp, cl_h9_gore): limbs that come off with the killing blow or from a body, burst heads, wounds, blood.
// The server decides (dlls/h9_gore.cpp, h9_gore); with a server that has none of it nothing here runs.
#pragma once

struct cl_entity_s;
struct model_s;

void H9Gore_Init();    // CHud::Init: cl_h9_gore, the userinfo key _h9gore, the message H9Gore
void H9Gore_VidInit(); // CHud::VidInit: the last map's are gone, the pictures are loaded

// HUD_ProcessPlayerState: what a player's entity state says he lacks. The local player's own iuser4 is his stunt bits by then: his
// word is the one H9Gore_NoteOwnState kept
void H9Gore_NotePlayer(int player, int word, int solid);
// HUD_TxferLocalOverrides: the local player's entity state's iuser4 (sent) before his client data's (stunts) overwrites it, and his
// client data's health (h9gore::OwnWord): healed, he stops bleeding
void H9Gore_NoteOwnState(int ent, int sent, int stunts, float health);

// HUD_CreateEntities: one step of everything in the air, and the limbs into the frame
void H9Gore_CreateEntities();

// a limb H9Gore_CreateEntities added; drawn by CStudioModelRenderer::StudioDrawLimb (h9_gore.cpp)
bool H9Gore_IsLimb(const struct cl_entity_s* ent);

// Right before a model is drawn, its bones in the world: what its state says is gone is folded away, and its wounds are noted for the
// triangles. player: whose model it is (1..), his own or his body on the ground (corpse); 0 for anything else
void H9Gore_Pose(struct cl_entity_s* ent, struct model_s* model, void* header, float bones[][3][4], int player, bool corpse, int top, int bottom);

// What a player's model or his body lacks, as H9Gore_Pose folds it away (the Level of each part, and whether a pile is left); false
// when nothing is folded away (no state, or cl_h9_gore and the violence cvars draw no cuts). For h9_ragdoll.cpp
bool H9Gore_Lacks(const struct cl_entity_s* ent, int player, bool corpse, unsigned char* level, bool* pile);

// The bloody steps this entity's feet have left (cl_h9_gore_footprints), 0 none: the weather's footprints give way to them.
int H9Gore_BloodySteps(int ent);
// a gib of a burst head (Half-Life's gib models, thrown by HeadGibs): true, and the scale it is drawn at
bool H9Gore_GibScale(const struct cl_entity_s* ent, float* scale);

// h9_hands.cpp, right before the view model is drawn: the blood on this player's hands, on the view model's hands (h9_nr_bloodmodels)
void H9Gore_ViewHands(void* studiohdr);

void H9Gore_DrawSolid();       // HUD_DrawNormalTriangles: wounds, pieces, and the blood on walls and floors
void H9Gore_DrawTransparent(); // HUD_DrawTransparentTriangles: the wounds of bodies that fade, and what is in the air

// h9_hands.cpp, which has the engine's render interface: a texture of this picture (0: none), the one that has this name, and use it
int H9Render_MakeTexture(const char* name, int width, int height, const void* rgba, bool clamp);
int H9Render_FindTexture(const char* name);
bool H9Render_Bind(int texture);
