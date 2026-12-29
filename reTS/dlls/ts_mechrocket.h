/***
*  ts_mechrocket.h -- the Mech rocket launcher (weapon 41, TSW_MECHROCKET): the rocket entity and the
*  server-side helpers CTSGun and the precache lists call. Server only.
***/
#ifndef TS_MECHROCKET_H
#define TS_MECHROCKET_H

class CBasePlayer;
class Vector;

// Looks up the weapon's art on disk and precaches what is there; whatever is missing is replaced by stock
// assets (the M4A1's models for the weapon, Half-Life's rocket model, smoke and explosion sprites). Safe to
// call any number of times: it runs in both weapon precache lists and gives the same answer each time.
void TSMechRocketResolveAssets();

// Copies the cvars the shared weapon table carries (h9_mechrocket_clip, _rate, _reload, _salvo and _stagger) into the
// launcher's row, and tells every client the ones that changed (SrvSett ids 5 to 9), because the client's prediction of
// the launcher reads its own copy of the row. Called every rules think, so a change reaches the next give, the next
// reload and the next pull.
void TSMechRocketSyncCvars();

// Tells one client all five (InitHUD: a joiner's table is built from the defaults).
void TSMechRocketTellClient(CBasePlayer *pPlayer);

// h9_mechrocket_nodrop: the launcher is deleted where a drop would have made a world gun.
bool TSMechRocketNoDrop();

// Fires one rocket from pPlayer's eye along vecDir (a unit vector) and plays the launch sound at iPitch. The first rocket
// of a pull goes along vecDir; bFollow marks a later rocket of the salvo, which strays up to h9_mechrocket_spread degrees
// from vecDir and sounds on a channel of its own, so that the launch sounds of one salvo overlap and none cuts the last.
void TSMechRocketLaunch(CBasePlayer *pPlayer, const Vector &vecSrc, const Vector &vecDir, int iPitch, bool bFollow);

// Strategy's light rocket launcher (h9_rocket_light_has 1: this library has it; docs\STRATEGY.txt 8.23): the same weapon with one rocket loaded, one
// a pull and st_rocket_light_spare more, a slow reload, its own damage, never dropped and with no lock. The server command
// "h9_rocket_light <player> <0|1>" gives or fills it (1) or takes it (0); it is gone when he dies. The launcher's row is one for the whole
// server, so it is set to the numbers of the player whose turn it is (TSLightRocket_Turn), and his client is told them as its row.
void TSLightRocket_Init();
void TSLightRocket_NewMap();
bool TSLightRocket_Has(CBasePlayer *pPlayer);
void TSLightRocket_Turn(CBasePlayer *pPlayer); // before anything of his runs: PlayerPreThink, ClientCommand

// Strategy's own rocket launcher, the S-4 Quarrel (h9_fieldgear; docs\STRATEGY.txt 10.2a): the look, the name and the launch's sound of weapon 41
// in a man's hands on a Strategy map. A Mech keeps its arm's launcher and the light one its own. The numbers are the same.
bool TSMechRocket_Field(CBasePlayer *pPlayer);  // what he has, or would have, is it
void TSMechRocket_RowFor(CBasePlayer *pPlayer); // the row as his, out of his turn (what he drops when somebody kills him)

#endif // TS_MECHROCKET_H
