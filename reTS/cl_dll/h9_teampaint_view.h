// H9 Strategy: vehicles and buildings in their team's own colour (h9_teampaint.cpp, cl_h9_st_teamcolors)
#pragma once

struct cl_entity_s;
struct model_s;

void H9TeamPaint_Init();
void H9TeamPaint_VidInit(); // CHud::VidInit: the painted textures go with the map
// StudioDrawModel, around the draw of an entity: Begin puts its team's textures in the model's places and picks its skin, End puts both back.
void H9TeamPaint_Begin(struct cl_entity_s* ent, struct model_s* model, void* studiohdr);
void H9TeamPaint_End(void* studiohdr);

// h9_hands.cpp: a texture for a model, RGBA; `holes`: its alpha cuts. Free only frees what still has that name (a renderer started again hands its
// numbers out anew).
int H9Render_MakeSkinTexture(const char* name, int width, int height, const void* rgba, bool holes, bool mipmaps);
bool H9Render_IsStill(int texture, const char* name);
void H9Render_FreeIfStill(int texture, const char* name);
