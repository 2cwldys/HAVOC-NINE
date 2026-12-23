// ---- H9 Strategy: the medpack's heal effects (weapon 49; export-weapons/medpack, docs/STRATEGY.txt 10.3) -------------------------
// What a heal looks like and sounds like on the client. The plugin st_medic decides every heal and plays events/h9_stwork.sc with
// TS_STWORK_HEAL_START / _DONE / _STOP / _DENIED (dlls/ts_weapon_info.h); ev_ts.cpp's EV_H9StWork hands those here:
//   START   a green beam from the medic's medpack to the patient's chest with motes riding it, for the channel's seconds, and the
//           channel's hum; the medic and the patient see a progress bar under the crosshair (a self-heal: motes round the medic)
//   DONE    the chime at the patient, a burst of green motes and a light there; the patient's screen flashes green and he, and the
//           medic, see the health given rise as a number ("+25 HP") under the crosshair
//   STOP    beam, motes and hum stop
//   DENIED  the medic's buzz (st_medic tells him why in words)
// and the medpack's back screen in first person: the charges as bars, amber while cooling down, empty in red (H9StMed).
// The arithmetic is h9_medpack_calc.h (tests/medpack_test.cpp).
#pragma once

struct event_args_s;
struct cl_entity_s;
struct model_s;

// From CHud::Init: the message H9StMed (st_medic: the holder's charges and cooldown, for the medpack's back screen).
void H9Medpack_Init();
// From the studio renderer, before the view model is drawn: on v_medpack.mdl (and its team hands copies) the bodypart
// "medpack_status" shows the charges and the cooldown (submodel bars + 5 while cooling); any other model is left as it is.
void H9Medpack_ViewBody(struct cl_entity_s* ent, struct model_s* model, void* studioHeader);

// From CHud::VidInit: no channel, flash or number carries over to the next map.
void H9Medpack_VidInit();
// From EV_H9StWork (ev_ts.cpp) for TS_STWORK_HEAL_START to TS_STWORK_HEAL_DENIED.
void H9Medpack_Event(struct event_args_s* args);
// From HUD_CreateEntities: the beams and motes of the channels running.
void H9Medpack_CreateEntities();
// From CHud::Redraw, under the HUD's elements: the green flash, the number and the progress bar.
void H9Medpack_DrawScreen();
// ---- end H9 Strategy: the medpack's heal effects -------------------------------------------------------------------------------
