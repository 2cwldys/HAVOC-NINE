// H9: the generated first-person hands, sleeves and kick legs, baked from each player model's own texture, without the engine
// (h9_handsgen.cpp). h9_hands.cpp feeds it the model files and puts its pictures on the view model; tests\handsgen_test.cpp runs
// it on model files as they are on disk.
#pragma once

#include <stddef.h>
#include <atomic>
#include <vector>

namespace h9hg
{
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

// A view model's arms or body picture as the file has it.
struct Picture
{
	int slot; // the texture's index in the model
	int width;
	int height;
	int flags; // the texture's STUDIO_NF_ flags
	std::vector<unsigned char> pixels;
	unsigned char palette[768];
	unsigned int crc; // of the pixels and the palette
};

// A baked picture: the whole view picture, 8-bit with a palette of its own.
struct Bake
{
	int width;
	int height;
	std::vector<unsigned char> pixels;
	unsigned char palette[768];
};

// Work that can be called off: the generation number it was started for, and a pointer to the one that is current. The rules look
// at it now and then and give up (NULL, false) when the current one has moved on. A NULL Cancel is never called off.
struct Cancel
{
	const std::atomic<unsigned>* current;
	unsigned mine;
	bool Is() const { return current != nullptr && current->load() != mine; }
};

// A player model's surface for the bake: the colours of its hand, forearm and leg texels, each with where it lies on the model in
// a frame found from the skeleton's shape (see h9_handsgen.cpp).
struct PlayerSurface;

// NULL when the model has no neck (it is not a biped) or no hand, forearm or leg surface to take from.
PlayerSurface* PlayerSurfaceOf(const Model& player, const Cancel* cancel = nullptr);
void FreePlayerSurface(PlayerSurface* surface);

// A view model's arms picture (kArms) or kicking body picture (kBody), found by the bones its triangles hang on. False when it
// has none.
bool ViewPicture(const Model& view, int kind, Picture& out);

// The view picture of this view model with the texels of its hands and forearms (kArms) or legs and feet (kBody) taken from the
// player's own texture, every texel of the picture filled. False when the view model has no such picture or the player no such
// surface.
bool BakeView(const PlayerSurface& player, const Model& view, int kind, Bake& out, const Cancel* cancel = nullptr);

// The baked picture as RGBA, width x height x 4 bytes (a masked texture's transparent index has alpha 0).
void ToRgba(const Picture& pic, const Bake& bake, unsigned char* rgba);

// A baked picture as an 8-bit BMP file, and back (false when the file is not a picture of those dimensions).
void EncodeBmp(const Bake& bake, std::vector<unsigned char>& out);
bool DecodeBmp(const unsigned char* data, size_t len, int width, int height, Bake& out);

unsigned int Crc32(unsigned int crc, const void* data, size_t len);

// The rules' numbers. The test program changes them to compare; the client never does.
struct Tuning
{
	double handCell;     // the player's hand texels are first averaged in cells of this size (in the hand's own normalised
	int handK;           //   units); a hand texel then takes the colours of the nearest handK cells, weighed by a Gaussian
	double handSigma;    //   of handSigma
	double foreCell;     // the same for a forearm, with its axis shrunk by foreAxis so the neighbourhood reaches that much
	int foreK;           //   further along the arm than round it
	double foreSigma;
	double foreAxis;
	double legCell;      // and for the legs
	int legK;
	double legSigma;
	double legAxis;
	double ao;           // how much of the view picture's own shading is multiplied back (0 none, 1 all), held between
	double aoLow;        //   aoLow and aoHigh
	double aoHigh;
	double blend;        // half the width, in units along the arm, of the band at the wrist where hand and forearm are mixed
	double handThin;     // the hand's thin direction shrunk by this, so the back and the palm of a hand of two tones mix at their edge
};
Tuning& TuningRef();

// The version of these rules, part of every generated file's key: a change to them makes every file again.
static const unsigned int kVersion = 4;
} // namespace h9hg
