// H9: weather under the open sky (h9_weather.cpp). The server says what it is (H9Weather, from h9_weather.sma); this game makes the drops, the flakes,
// the clouds, the fog, the sounds and the breath. The arithmetic is in h9_weather_calc.h and h9_weather_sky.h (no engine, tested by tests/weather_*).
// Without the message none of it does anything.
#pragma once

struct ref_params_s;
struct cl_entity_s;
struct model_s;

void H9Weather_Init();    // the message, cl_h9_weather (0 none, 1 few, 2 all particles), cl_h9_weather_volume, cl_h9_breath, cl_h9_weather_screen, the userinfo key _h9wx
void H9Weather_VidInit(); // a map change: the weather of the last map is forgotten
// From the end of V_CalcRefdef, before the fog: the frame's camera; all the work that is not drawing.
void H9Weather_View(struct ref_params_s* pparams);
// From TS_ApplyFog: the map's fog (`on`, colour 0 to 255) and the weather's together. Returns what pTriAPI->Fog takes as its last argument:
// 0 no fog, 1 the map's (gl_fog is its switch), 2 the weather's alone (part of the game, whatever gl_fog says; the sky is left to the clouds).
int H9Weather_Fog(bool on, float color[3], float& start, float& end);
float H9Weather_FogBefore(float dist); // how much of the frame's fog lies before a point so many units off, 0 to 1
void H9Weather_NoFog(); // this frame has none (the commander's view from above)
// From TS_ApplyFog, the view distance (client.dll item 340, h9_viewdist_calc.h): the colour (0 to 255) of a fog it brings where the map has
// none (the sky's horizon, greyer), and the fog as it was given at last, so the weather's "fog on again" gives that one.
void H9Weather_SkyFogColor(const char* skyName, float color[3]);
void H9Weather_FogGiven(const float color[3], float start, float end, int how);
// From CHud::Redraw, under every element: what lands on the screen out in the weather (cl_h9_weather_screen), the flash as the weather turns (cl_h9_weather_notice).
void H9Weather_DrawHud();
// From HUD_DrawNormalTriangles: the clouds, over the sky and behind everything else.
void H9Weather_DrawClouds();
// From HUD_DrawTransparentTriangles: what falls, the splashes, the breath.
void H9Weather_Draw();
// From the studio renderer, with the bones of a model about to be drawn: a human out in the cold breathes, and snow and rain gather on him. `header` is the studiohdr_t, `bones` its
// bones in the world. `player`: a living player's own model.
void H9Weather_Body(struct cl_entity_s* ent, const void* header, float (*bones)[3][4], bool player);
// From TSP_BloodSpray: a blow at this place shakes the snow off whoever stands there.
void H9Weather_Hit(const float* point);
// From the TSFrags message: a pane of glass with its middle here has shattered.
void H9Weather_Shatter(const float* middle);
// For the gore (h9_gore.cpp): what falls and lies now, 0 to 1 each (snow, sand and water lying; rain, acid and snow falling), all 0 without
// weather; the sky over a point, as far as the columns round the camera know; a rain puddle of the weather's at a point under the sky.
void H9Weather_Amounts(float* rain, float* snow, float* sand, float* water, float* acid, float* snowing);
bool H9Weather_Sky(const float* point);
bool H9Weather_Puddle(const float* point);
// Prints of feet, these and the bloody ones: does this model leave any (h9_feet_calc.h: none from a vehicle worn as a player model)? `header` its
// studiohdr_t. OwnPrints: this player's, whatever he is drawn as. Cheap: a model is looked at once.
bool H9Weather_LeavesPrints(const struct model_s* model, const void* header, bool player);
bool H9Weather_OwnPrints();
// For the vehicles' dust (h9_vehdust.cpp): what the weather has laid on the ground at a point (false: nothing); the wind, units a second; and
// drops off a wet ground there, `size` 1 a boot's.
bool H9Weather_Lies(const float* point, bool* snow, bool* sand, bool* puddle, bool* wet);
void H9Weather_Wind(float* x, float* y);
void H9Weather_Spray(const float* point, const float* velocity, float size, bool ring);
