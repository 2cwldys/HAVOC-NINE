// ---- MS implant meters ------------------------------------------------------------------------------------------------------------
// On an adventure map (msscript, HAVOC 9's Master Sword Classic plugin) a character can have implants installed in seven body slots
// (msscript/design/implants.md). This draws, to the right of the three ability meters and in their style, a meter for each active
// implant (up to two: its name, the cooldown filling, the effect while it runs, the key bound to "ms_implant use 1" or "use 2"), and a
// thin neural load bar over them: it fills with the load, turns red above 75 and flashes with the seconds left during an overload.
//
// The server (msscript's implants.cpp) sends the plugin-registered user message MSImp only to a game that says it reads it in the
// userinfo key _msimp (an unknown user message drops a TS client). Its ops are SHOW, HIDE and FX; FX (the Sandevistan's look and
// sound) is not drawn here but handed to whoever registered for it with MSImplantHud_SetFxHandler.
#pragma once

// From CHud::Init: hooks MSImp, registers _msimp, adds the HUD element.
void MSImplantHud_Init();
// From CHud::VidInit, by name (the elements that register through AddHudElem are not walked there): a map starts, the meters go.
void MSImplantHud_VidInit();
// The server shows implant meters or the load bar on this map
bool MSImplantHud_Shown();

// MSImp FX (op 3), for the Sandevistan's tint, pitch and screen trail (IM4's h9_implantfx): effect 1 the Sandevistan, on or off, the
// percent the others run at, and the seconds it lasts. The one message hook is here (a user message has one), so the effects register a
// function; nullptr lets go. Called from the message, in the client's frame.
typedef void (*MSImplantFxFn)(int effect, bool on, int rate, float seconds);
void MSImplantHud_SetFxHandler(MSImplantFxFn fn);

// A second listener, for the left hand's gestures when an implant is used (h9_implantpose.cpp): every SHOW with the state before it
// and the one just decoded (a use is read from the two), and every FX, beside the effects' handler above. nullptr lets go.
namespace msimp
{
struct State;
}
typedef void (*MSImplantShowFn)(const msimp::State& before, const msimp::State& after);
void MSImplantHud_SetUseListeners(MSImplantShowFn show, MSImplantFxFn fx);
// ---- end MS implant meters -------------------------------------------------------------------------------------------------------
