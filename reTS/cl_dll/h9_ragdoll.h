// H9 ragdolls on the client (h9_ragdoll.cpp, cl_h9_ragdoll; the server's h9_ragdoll): the bodies of dead players, bots and creatures of
// human shape fall as bodies do, seen by this game alone. The server's body (TS's deadcorpse, drawn as its player, or the creature's own
// entity) stays where the server has it; the ragdoll only moves its bones, near it.
#pragma once

struct cl_entity_s;
struct model_s;

void H9Ragdoll_Init();    // CHud::Init: cl_h9_ragdoll, cl_h9_ragdoll_max
void H9Ragdoll_VidInit(); // CHud::VidInit: the last map's bodies are gone

// HUD_CreateEntities: the steps of every body that falls, the newest cl_h9_ragdoll_max of them, near enough
void H9Ragdoll_Step();

// From the H9Gore message (h9_gore.cpp): a killing blow (what 2) or a hit on a body (what 3) on entity ent. flags: the message's first
// byte (a blast, a bullet, a blade); at: a place on the shot's line; dir: the way the blow went; force: its damage.
// 1: it struck the ragdoll on ent, at hit (where the line passes the ragdoll; a blast: its middle); 0: ent has a ragdoll and the line
// passes it (nothing to show of the hit); -1: no ragdoll on ent (yet)
int H9Ragdoll_Blow(int ent, int what, int flags, const float* at, const float* dir, float force, float* hit);

// Where the ragdoll on entity ent has the joint at which a part comes off (h9gore's Part and Level); false: no ragdoll on it
bool H9Ragdoll_Joint(int ent, int part, int level, float* out);

// Before a model is checked against the view (StudioCheckBBox, which puts the model's box through the draw's matrix): drawn is that
// matrix. 1: check is a matrix (no turn) that puts the model's box on a box holding both the box drawn would give and the ragdoll's, for
// the check alone; 0: a ragdoll is on it but no such matrix is (a flat box), and it is drawn unchecked; -1: no ragdoll on it, check as
// always. Writes nothing but check. player: whose model it is (1..), his own or his body (corpse); 0 for a creature drawn by
// StudioDrawModel
int H9Ragdoll_ViewBox(const struct cl_entity_s* ent, int player, bool corpse, const struct model_s* model, const void* header,
	const float drawn[3][4], float check[3][4]);

// Right after a model has its bones set up, in the world (player and corpse as for H9Ragdoll_Box): a ragdoll's bones over them, for
// the model and its light. A dying player starts one; so does a body that was not seen dying, a short while after the death, and a
// creature a killing blow was told of
void H9Ragdoll_Pose(struct cl_entity_s* ent, struct model_s* model, void* header, float bones[][3][4], float light[][3][4], int player, bool corpse, int frame);
