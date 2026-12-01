// H9: your own legs and lower body in first person (h9_body.cpp, cl_h9_body)
#pragma once

struct cl_entity_s;

void H9Body_Init(); // from CHud::Init: cl_h9_body, cl_h9_body_back, cl_h9_body_cut

// V_CalcRefdef: the entity the view is from this frame (a camera's when the server set one)
void H9Body_NoteView(int viewentity);

// HUD_CreateEntities: decides whether the body is shown this frame and, when it is, adds it to the frame
void H9Body_CreateEntities();

// whether the first-person body is shown this frame: cl_h9_body on, the server's custom hands on (the view model lies
// under models/matchmode/), alive, in first person from his own eyes, not spectating, not in a car. Decided once a
// frame in H9Body_CreateEntities; the body entity and the view model's hidden kick legs both follow this one answer.
bool H9Body_Active();

// the entity H9Body_CreateEntities added: a copy of the local player's, drawn by the client as his body
bool H9Body_IsBody(const struct cl_entity_s* ent);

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
//  upper[i]  the height rule's fold where the shape rule found no neck: the bones above 70% of the model's height and
//            everything under them, each on the nearest kept bone above it (upperAnchor).
//  vlegs[i]  a view model's legs: a bone with two children that each run down a single chain at least two bones long,
//            ending 24 units or more below it and more down than across, with the bones over it that have no other
//            child (v_melee's kicking body and legs).
//  legMesh   the view model's meshes every vertex of which hangs on those bones: the meshes left out of its draw.
#define H9BODY_MAXBONES 128
#define H9BODY_MAXSPINE 32
#define H9BODY_MAXLEGMESH 8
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
	bool hasUpper;
	bool hasVLegs;
	unsigned char upper[H9BODY_MAXBONES];
	short upperAnchor[H9BODY_MAXBONES];
	unsigned char vlegs[H9BODY_MAXBONES];
	int numLegMesh;
	int legMesh[H9BODY_MAXLEGMESH];      // a mstudiomesh_t's offset from the header
	int legMeshTri[H9BODY_MAXLEGMESH];   // its own triangle list's offset
	int legMeshEmpty[H9BODY_MAXLEGMESH]; // the offset of that list's end (a count of 0): no triangles
};

// studiohdr is a studiohdr_t*; NULL when the model has no bones or too many
H9BodySkeleton* H9Body_Skeleton(const void* studiohdr);

// The bone matrices just set up for the body (bones and light: the renderer's two transforms), folded: the head, the
// neck, the arms and every spine bone standing above eye[2] - cl_h9_body_cut, and any part of the body that comes
// within 10 units of the eye, each gathered to one point at the top of what is kept below it. The triangles on folded
// bones have no area left and draw nothing; attachments and followers on them go with them.
void H9Body_FoldUpper(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], const float* eye);

// The view model's own legs (legMesh) left out of its draw (hide true), and put back (hide false) right after it.
void H9Body_HideViewLegs(void* studiohdr, bool hide);
