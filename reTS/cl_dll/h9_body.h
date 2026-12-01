// H9: your own legs and lower body in first person (h9_body.cpp, cl_h9_body)
#pragma once

struct cl_entity_s;

void H9Body_Init(); // from CHud::Init: cl_h9_body, cl_h9_body_back

// V_CalcRefdef: the entity the view is from this frame (a camera's when the server set one)
void H9Body_NoteView(int viewentity);

// HUD_CreateEntities: decides whether the body is shown this frame and, when it is, adds it to the frame
void H9Body_CreateEntities();

// whether the first-person body is shown this frame: cl_h9_body on, the server's custom hands on (the view model lies
// under models/matchmode/), alive, in first person from his own eyes, not spectating, not in a car. Decided once a
// frame in H9Body_CreateEntities; the body entity and the view model's kick legs both follow this one answer.
bool H9Body_Active();

// the entity H9Body_CreateEntities added: a copy of the local player's, drawn by the client as his body
bool H9Body_IsBody(const struct cl_entity_s* ent);

// the body's origin before the push back (the predicted origin): the gait is worked out from it
const float* H9Body_Origin();

// origin moved back along the view's yaw by cl_h9_body_back
void H9Body_PushBack(float* origin);

// A studio model's skeleton, read once from its bones' rest pose and kept (keyed by the model's header):
//  upper[i]  1 for the head, the neck and both arms with their hands: the bone with three or more children, two of
//            them limbs (three bones or more down), that stands highest (the neck: the head and two clavicles),
//            and everything under it. Where no such bone stands in the top 40% of the model's height, the bones
//            above 70% of its height and everything under them (shapeRule false).
//  vlegs[i]  1 for a view model's legs and the body over them: a bone with two children that each run down a
//            single chain at least two bones long, ending 24 units or more below it and more down than across,
//            with the bones over it that have no other child (v_melee's kicking body). hasVLegs when found.
//  anchor[i] the bone a collapsed bone is put on: the neck for the upper body, else the nearest bone kept above it.
#define H9BODY_MAXBONES 128
struct H9BodySkeleton
{
	const void* hdr;
	int length;
	int numbones;
	char name[64];
	int shoulder; // the neck found by the shape rule, -1 when the height rule was used
	bool shapeRule;
	bool hasUpper;
	bool hasVLegs;
	unsigned char upper[H9BODY_MAXBONES];
	unsigned char vlegs[H9BODY_MAXBONES];
	short upperAnchor[H9BODY_MAXBONES];
	short vlegsAnchor[H9BODY_MAXBONES];
};

// studiohdr is a studiohdr_t*; NULL when the model has no bones or too many
const H9BodySkeleton* H9Body_Skeleton(const void* studiohdr);

// The bone matrices just set up for a model (bones and light: the renderer's two transforms) with the head, neck and
// arms (H9Body_CollapseUpper) or a view model's legs (H9Body_CollapseViewLegs) folded to a point at their anchor: the
// triangles on those bones have no area left and draw nothing, attachments and followers on them go with them.
void H9Body_CollapseUpper(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4]);
void H9Body_CollapseViewLegs(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4]);
