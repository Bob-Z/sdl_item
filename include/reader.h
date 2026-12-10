/*
 World of Gnome is a 2D multiplayer role playing game.
 Copyright (C) 2020 carabobz@gmail.com

 This program is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation; either version 3 of the License, or
 (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software Foundation,
 Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301  USA
 */

#ifndef MEDIA_READER_H
#define MEDIA_READER_H

#include <SDL.h>
#include <memory>
#include <string>

class SiAnim;
struct SdlContext;

// Load an animation/image/video from disk. Returns nullptr on load/decode failure.
// The returned animation is normalized (frame/delay consistency).
std::unique_ptr<SiAnim> anim_load(SdlContext & ctx, const std::string & filePath);

// Create a solid-color 1-frame animation. Width/height must be > 0.
std::unique_ptr<SiAnim> anim_create_color(const SdlContext & ctx, int width, int height, Uint32 color);

#endif // MEDIA_READER_H
