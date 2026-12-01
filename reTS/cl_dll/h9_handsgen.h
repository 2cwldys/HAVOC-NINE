// H9: the generated first-person hands, sleeves, pants and boots, without the engine (h9_handsgen.cpp). h9_hands.cpp
// feeds it the model files and puts its pictures on the view model; tests\test_handsgen.cpp runs it on model files as
// they are on disk.
#pragma once

#include <stddef.h>
#include <vector>

namespace h9hg
{
// what a bone, a vertex or a texel is part of
enum Region
{
	kNone = 0,
	kSkin = 1,   // the hand and the fingers (the skin, or the glove)
	kSleeve = 2, // the upper arm and the forearm
	kPants = 3,  // the hips and the legs
	kBoots = 4,  // the feet
	kTorso = 5,  // a view model's body over its legs: left as it is
	kRegions = 6
};

// the picture kinds a view model may have: the arms (every v_ model) and the kicking body (v_melee's)
enum Kind
{
	kArms = 0,
	kBody = 1
};

// a studio model's file and, when its textures lie in <name>T.mdl, that file's (tdata NULL: the textures are in data)
struct Model
{
	const unsigned char* data;
	int len;
	const unsigned char* tdata;
	int tlen;
};

// one region's colours on a player model
struct Stats
{
	int n;          // texels
	float mean[3];  // their mean colour
	float luma;     // their mean brightness
	float spread;   // the spread of their brightness (standard deviation)
	float tone[3];  // the dominant tone
};

struct PlayerColours
{
	Stats region[kRegions]; // by Region; n 0 where none was found
};

// A view model's arms or body picture as the file has it, and which region each texel is (labels, Region).
struct Picture
{
	int slot; // the texture's index in the model
	int width;
	int height;
	int flags; // the texture's STUDIO_NF_ flags
	std::vector<unsigned char> pixels;
	unsigned char palette[768];
	std::vector<unsigned char> labels;
	unsigned int crc; // of the pixels and the palette
};

// The generated picture of one kind: two copies of the whole view picture, one above the other, each recoloured as one
// region (arms: the skin above the sleeve; body: the pants above the boots), 8-bit with one palette.
struct Layers
{
	int width;
	int height; // of one copy
	std::vector<unsigned char> pixels; // width x (height * 2)
	unsigned char palette[768];
};

// The colours of a player model's hands, sleeves, pants and boots (see h9_handsgen.cpp). False when its skeleton has
// no neck (not a biped): nothing is generated for it.
bool PlayerColoursOf(const Model& m, PlayerColours& out);

// A view model's arms picture (kArms) or kicking body picture (kBody), found by the bones its triangles hang on. False
// when it has none.
bool ViewPicture(const Model& m, int kind, Picture& out);

// The generated picture for this view picture, in the player's colours. A region with fewer than 24 sampled texels on
// the player keeps the view picture's own colours.
void MakeLayers(const Picture& pic, int kind, const PlayerColours& pc, Layers& out);

// The view picture with its labelled texels taken from the layers: width x height x 4 bytes (RGBA; a masked texture's
// transparent index has alpha 0).
void Compose(const Picture& pic, int kind, const Layers& layers, unsigned char* rgba);

// Layers as an 8-bit BMP file, and back (false when the file is not a picture of those dimensions).
void EncodeBmp(const Layers& layers, std::vector<unsigned char>& out);
bool DecodeBmp(const unsigned char* data, size_t len, int width, int height, Layers& out);

unsigned int Crc32(unsigned int crc, const void* data, size_t len);

// The version of these rules, part of every generated file's key: a change to them makes every file again.
static const unsigned int kVersion = 1;
} // namespace h9hg
