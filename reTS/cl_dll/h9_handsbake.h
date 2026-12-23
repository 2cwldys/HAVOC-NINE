// H9: the generated hands baked on a worker thread, without the engine (h9_handsbake.cpp). h9_hands.cpp asks it for the pictures a
// player model needs and takes finished ones back on the main thread, one a frame; tests\handsgen_test.cpp runs it on model files
// as they are on disk and times what the main thread pays.
#pragma once

#include <stddef.h>
#include <string>
#include <vector>

namespace h9hg
{
// what a view model has: its arms picture and its kicking body picture (Kind), and each one's place in the model
struct ViewInfo
{
	bool has[2];
	int slot[2], width[2], height[2], flags[2];
};

// a finished bake: the picture as RGBA for the texture, for a player model and a view model
struct BakeResult
{
	std::string player, view;
	int kind;
	bool ok;     // false: it could not be made (not a biped, a file missing): the view model stays as it is
	int width, height;
	std::vector<unsigned char> rgba;
};

class Baker
{
public:
	Baker();
	~Baker();

	// The folders the game's files lie in, the first that has a file winning (ts, ts_downloads, ts_addon, ts_hd), set before the
	// first request.
	void SetRoots(const std::vector<std::string>& roots);

	// Test only: where the baked pictures are kept and read, in place of the player model's own folder.
	void SetFilesFolder(const std::string& folder);

	// A new player model for the bakes that follow: work in flight for the one before is called off, and the new model's surface
	// is read first. A model read before (the last few are kept) is not read again unless its file changed size.
	void ChangePlayer(const std::string& name);

	// A view model (a path as the engine names it, models/matchmode/default/v_ak47.mdl) to be looked at; GetView answers once it
	// has been. Asking again is free.
	void WantView(const std::string& path);
	bool GetView(const std::string& path, ViewInfo& out);

	// A bake of this view model's picture of this kind for the current player model. Priority 0 runs before 1, and 1 before 2.
	// Asking again for one that is waiting moves it up when the new priority is before its own, and otherwise does nothing.
	void Request(const std::string& path, int kind, int priority);

	// One finished bake of the current player model, or false when there is none
	bool PopResult(BakeResult& out);

	// A file the worker could not read from the folders (it lies in an archive): the main thread reads it through the engine and
	// gives it back, empty when there is no such file.
	bool PopFileWanted(std::string& path);
	void ProvideFile(const std::string& path, const unsigned char* data, size_t length);

	// whether nothing is waiting or running (for the test)
	bool Idle();

	// false when the worker thread could not be started (the platform has no threads): nothing is ever baked
	bool Usable() const;

private:
	struct Impl;
	Impl* p;
	Baker(const Baker&);
	Baker& operator=(const Baker&);
};
} // namespace h9hg
