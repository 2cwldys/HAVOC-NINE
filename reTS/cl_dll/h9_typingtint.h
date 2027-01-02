// ---- H9 VGUI: the typing bubble in the player's colour, the pictures --------------------------------------------------------------------
// sprites/tsm_typing.spr (the "..." over a player writing) has H9's purple in its pixels, and a sprite's render colour only darkens it. So with
// another colour of the panels (h9_theme.h) h9_chatbubble.cpp draws the bubble itself, from these pictures: a frame of the sprite file, moved to the
// player's colour. The whole bubble is H9's ink, so every colour in it is moved, whatever its hue (MoveAny): the dark body of the HD frames is a
// shade bluer than H9's purples.
//
// No engine here: tests\test_typingtint.cpp builds this file alone.
#pragma once

#include "h9_theme_math.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <vector>

namespace h9typing
{
const int FRAMES = 4;      // the lit dot walks along, then a blank beat
const int SIDE_MAX = 1024; // pixels

inline int Int32At(const uint8_t* p)
{
	return (int)((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
}

// One frame of an IDSP version 2 sprite as RGBA, top row first. In an alpha-test sprite (format 3) the palette's index 255 is clear.
inline bool ReadFrame(const uint8_t* f, size_t size, int frame, int& w, int& h, std::vector<uint8_t>& rgba)
{
	const size_t PALETTE = 42, FRAMES_AT = PALETTE + 256 * 3, FRAME_HEAD = 20;
	if (!f || size < FRAMES_AT + FRAME_HEAD || 0 != memcmp(f, "IDSP", 4) || Int32At(f + 4) != 2 || (f[40] | (f[41] << 8)) != 256)
		return false;
	if (frame < 0 || frame >= Int32At(f + 28))
		return false;
	const bool holes = Int32At(f + 12) == 3;
	size_t at = FRAMES_AT;
	for (int k = 0;; k++)
	{
		if (size - at < FRAME_HEAD || Int32At(f + at) != 0) // a group of frames is not read
			return false;
		w = Int32At(f + at + 12);
		h = Int32At(f + at + 16);
		at += FRAME_HEAD;
		if (w < 1 || h < 1 || w > SIDE_MAX || h > SIDE_MAX || size - at < (size_t)w * h)
			return false;
		if (k == frame)
			break;
		at += (size_t)w * h;
	}
	rgba.assign((size_t)w * h * 4, 0);
	for (size_t i = 0; i < (size_t)w * h; i++)
	{
		const int v = f[at + i];
		if (holes && v == 255)
			continue;
		memcpy(&rgba[i * 4], f + PALETTE + v * 3, 3);
		rgba[i * 4 + 3] = 255;
	}
	return true;
}

// Every colour of the picture moved to the player's; how clear a pixel is stays as it was.
inline void Recolour(const h9theme::Shift& sh, std::vector<uint8_t>& rgba)
{
	int last = -1, r = 0, g = 0, b = 0;
	for (size_t i = 0; i + 3 < rgba.size(); i += 4)
	{
		uint8_t* p = &rgba[i];
		if (p[3] == 0)
			continue;
		const int key = (p[0] << 16) | (p[1] << 8) | p[2];
		if (key != last) // neighbours are often the same
		{
			r = p[0], g = p[1], b = p[2];
			h9theme::MoveAny(sh, r, g, b);
			last = key;
		}
		p[0] = (uint8_t)r, p[1] = (uint8_t)g, p[2] = (uint8_t)b;
	}
}
} // namespace h9typing
