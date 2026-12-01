// H9: your own legs and lower body in first person (h9_body.cpp, cl_h9_body)
#pragma once

struct cl_entity_s;

void H9Body_Init(); // from CHud::Init: cl_h9_body, cl_h9_body_back, cl_h9_body_cut

// V_CalcRefdef: the entity the view is from this frame (a camera's when the server set one), the eyes' height over the
// origin and the ground entity (-1 in the air)
void H9Body_NoteView(int viewentity, float viewheight, int onground);

// HUD_CreateEntities: decides whether the body is added this frame and, when it is, adds it to the frame
void H9Body_CreateEntities();

// whether the first-person body is added this frame: cl_h9_body on, the server's custom hands on (the view model lies
// under models/matchmode/), alive, in first person from his own eyes, not spectating, not in a car. Decided once a
// frame in H9Body_CreateEntities.
bool H9Body_Active();

// the entity H9Body_CreateEntities added: a copy of the local player's, drawn by the client as his body
bool H9Body_IsBody(const struct cl_entity_s* ent);

// EV_TSCloseCombat, the local player's own close-combat event: move 2 and 3 are the kicks (a punch is 1, a block 0)
void H9Body_NoteKickEvent(int move);

// A kick while crouched on the ground is not one of these: v_melee has no crouch kick (the server's duck kick plays its
// plain "kick"), so the body shows its own, the sequence the server sends, with the cut, the push back and the fold
// near the eyes of any sequence that plays the legs.
//
// Whether a kick is on, for the whole kick: the body's hips and legs follow the view model's kick legs (v_melee's), the
// view model's own leg mesh left out of its draw (H9Body_Retarget); with no legs on the view model to follow (a gun
// out) the body is not drawn. A kick starts with any of: the local player's kick event (the client's prediction, at the
// press);
// the view model's legs coming in front of the eyes (H9Body_NoteViewModel); the body's legs played by its sequence
// (the gait cleared) with a sequence that kicks by its shape (a foot swung out to the side of the hips and up while
// the other stays down, H9Body_Skeleton's seqKick). It lasts while any holds (the kick event while the gait it clears
// stays cleared, up to 1.5 s) and three frames more.
// H9Body_KickFrame decides it once a frame at the body's first draw, and how far the legs follow the kick (three frames
// in, three out); it returns whether the body is not drawn this frame (a kick, and no legs to follow).
bool H9Body_KickFrame(int framecount, const void* studiohdr, int sequence, int gaitsequence);

// whether the view model's own leg mesh is left out of its draw: the body shows, with no kick on or its legs following one
bool H9Body_HidesViewLegs();

// a model following the local player (MOVETYPE_FOLLOW, aiment) is left out while the body is not drawn for a kick
bool H9Body_HidesFollower(int aiment);

// the body's origin before the push back (the predicted origin): the gait is worked out from it
const float* H9Body_Origin();

// the view's yaw, which the body faces (the torso; the gait turns the legs to the movement)
float H9Body_Yaw();

// origin moved back along the view's yaw by cl_h9_body_back, and up to 6 units more looking down past 45 degrees
void H9Body_PushBack(float* origin);

// A studio model's skeleton, read once from its bones' rest pose and kept (keyed by the model's header):
//  shoulder  the bone with three or more children, two of them limbs (three bones or more down), that stands highest:
//            the neck (the head and two clavicles). -1 when none stands in the top 40% of the model's height.
//  spine     the bones from the one over the hips up to the neck: the neck's ancestors with one child each, bottom
//            first, the neck last. The upper body is folded from the lowest of them over the cut (H9Body_FoldUpper).
//  pelvis    the bone the spine stands on; feet: the ends of its other children's chains (the legs).
//  plLeg     the legs: the first three bones of the two chains under the hips that are not the spine, left then right
//            (told in the animated stance, the first sequence's first frame: the bind pose is turned a quarter from it
//            and its two thighs stand level); plRestLeft the bind pose's left axis; restW its world transforms.
//  seqKick   per sequence, 0 not read yet, 1 not a kick, 2 a kick (H9Body_KickFrame).
//  upper[i]  the height rule's fold where the shape rule found no neck: the bones above 70% of the model's height and
//            everything under them, each on the nearest kept bone above it (upperAnchor).
//  vlegs[i]  a view model's legs: a bone with two children that each run down a single chain at least two bones long,
//            ending 24 units or more below it and more down than across, with the bones over it that have no other
//            child (v_melee's kicking body and legs).
//  legMesh   the view model's meshes every vertex of which hangs on those bones: the meshes left out of its draw.
//  vmLeg     the view model's legs to follow: the first three bones of the fork's two chains, left then right as the
//            first sequence's first frame stands them; vmFork the hips, vmBody the bone over them; vmIdle* the knees,
//            ankles and feet in that pose (vmReady when found).
#define H9BODY_MAXBONES 128
#define H9BODY_MAXSPINE 32
#define H9BODY_MAXLEGMESH 8
#define H9BODY_MAXSEQ 512
struct H9BodySkeleton
{
	const void* hdr;
	int length;
	int numbones;
	char name[64];
	int shoulder;
	int numSpine;
	short spine[H9BODY_MAXSPINE];
	int foldFrom; // the spine index folded from last time (-1 none yet): the cut's hysteresis
	int pelvis;
	int numFeet;
	short feet[4];
	float legLength; // the rest pose's hips over its lowest foot
	bool plLegsOk;
	short plLeg[2][3];
	float plRestLeft[3];
	float restW[H9BODY_MAXBONES][3][4];
	bool hasUpper;
	bool hasVLegs;
	bool vmReady;
	int vmFork, vmBody;
	short vmLeg[2][3];
	float vmIdleKnee[2][3], vmIdleAnkle[2][3], vmIdleFoot[2][3][3];
	unsigned char upper[H9BODY_MAXBONES];
	short upperAnchor[H9BODY_MAXBONES];
	unsigned char vlegs[H9BODY_MAXBONES];
	int numLegMesh;
	int legMesh[H9BODY_MAXLEGMESH];      // a mstudiomesh_t's offset from the header
	int legMeshTri[H9BODY_MAXLEGMESH];   // its own triangle list's offset
	int legMeshEmpty[H9BODY_MAXLEGMESH]; // the offset of that list's end (a count of 0): no triangles
	unsigned char seqKick[H9BODY_MAXSEQ];
};

// studiohdr is a studiohdr_t*; NULL when the model has no bones or too many
H9BodySkeleton* H9Body_Skeleton(const void* studiohdr);

// The bone matrices just set up for the body (bones and light: the renderer's two transforms), folded: the head, the
// neck, the arms and every spine bone standing above eye[2] - cl_h9_body_cut, gathered to one point at the top of
// what is kept below it; with a nearRadius over 0 (the body's legs played by its sequence: a dive, a roll, a jump, a
// crouch kick) also any joint that comes within that many units of the eye (and, from 10 up, any bone whose middle
// does); with follow (the legs follow a kick: the hips are under the eyes) the cut is 22 units under them. The
// triangles on folded bones have no area left and draw nothing; attachments and followers on them go with them.
void H9Body_FoldUpper(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], const float* eye,
	float nearRadius, bool follow);

// A crouch kick plays the legs from the body's own sequence, and that kick raises the hips to the eyes' height: the
// whole body is put lower, by up to 14 units, until its hips and legs stand 10 units from the eyes (what sinks under
// the floor is hidden by it); the caller then folds what is still within 6 units. Only while crouched on the ground;
// true when it lowered the body.
bool H9Body_LowerFromEyes(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], const float* eye);

// The body's hips and legs posed from the view model's legs as of their last draw (H9Rt_Solve), blended with the pose
// they are in by how far the kick has come in; org and the axes are the view's. False, with the bones as they were,
// when no kick is on, or the view model has no legs to follow, or the legs are far from alike in length.
bool H9Body_Retarget(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], const float* org,
	const float* forward, const float* right, const float* up);

// The view model's bones just set up: when its legs (vlegs) are in front of the eyes, a kick is on (H9Body_Kicking).
// org and the axes are the view's.
void H9Body_NoteViewModel(const void* studiohdr, float (*bones)[3][4], int framecount, const float* org,
	const float* forward, const float* right, const float* up);

// The view model's own legs (legMesh) left out of its draw (hide true), and put back (hide false) right after it.
void H9Body_HideViewLegs(void* studiohdr, bool hide);
