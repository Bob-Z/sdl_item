/*
 sdl_item is a graphical library based on SDL.
 Copyright (C) 2013-2020 carabobz@gmail.com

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

#ifndef SDL_ITEM_SDL_H_
#define SDL_ITEM_SDL_H_

#include "reader.h"
#include "SdlItem.h"
#include "SiKeyCallback.h"
#include "SiMouseEvent.h"
#include <functional>
#include <memory>
#include <SDL2/SDL.h>
#include <SiAnim.h>
#include <string>
#include <vector>

// The client's display list owns its items. Non-owning raw pointers are still
// available through SdlItem* (e.g. focusedItem, userPtr).
using ItemArray = std::vector<std::unique_ptr<SdlItem>>;

#define SDL_OPAQUE 0xff
#define SDL_TRANSPARENT 0x00

#define RMASK 0x00ff0000
#define GMASK 0x0000ff00
#define BMASK 0x000000ff
#define AMASK 0xff000000

#define FRAME_DELAY 20

#define VIRTUAL_ANIM_DURATION 150
#define VIRTUAL_CAMERA_ANIM_DURATION 150

//#define PAL_TO_RGB(x) x.r<<2,x.g<<2,x.b<<2,SDL_OPAQUE
#define PAL_TO_RGB(x) x.r,x.g,x.b,SDL_OPAQUE

#define MOUSE_MOTION		0
#define MOUSE_BUTTON_UP		1
#define MOUSE_BUTTON_DOWN	2
#define MOUSE_WHEEL_UP		3
#define MOUSE_WHEEL_DOWN	4

struct SdlSize
{
	int w = 0;
	int h = 0;
};

// SDL runtime state. Owns the window/renderer and input/camera/animation state
// for one UI context. Initialize with sdl_init() and release with sdl_cleanup().
// The caller owns the SdlContext object; do not destroy SDL resources manually.
struct SdlContext
{
	int fullscreen = 0;

	std::function<void(std::string)> keyboard_text_cb;
	SdlItem * focusedItem = nullptr; // Non-owning pointer to the currently focused editable item.

	int virtual_x = 0;
	int virtual_y = 0;
	double virtual_z = 1.0;
	int old_vx = 0;
	int old_vy = 0;
	double old_vz = 1.0;
	int current_vx = 0;
	int current_vy = 0;
	double currentVz = 1.0;
	Uint32 virtual_tick = 0;
	int mouseX = 0;
	int mouseY = 0;
	bool isAppHasFocus = true;
	Uint32 globalTick = 0;

	std::vector<SiKeyCallback> keyCbArray;
	std::vector<SiMouseEvent> globalMouseEventArray;

	SDL_Window * window = nullptr;   // Owned by this context after sdl_init().
	SDL_Renderer * renderer = nullptr; // Owned by this context after sdl_init().

	// Cached renderer output size in pixels. Refreshed on sdl_init() and on
	// window resize events; avoids querying SDL for every item/blit.
	int output_w = 0;
	int output_h = 0;
};

// Lifecycle: sdl_init() creates SDL/window/renderer state in ctx and returns false on failure.
// sdl_cleanup() releases owned SDL resources and resets ctx; safe to call after failed/partial init.
bool sdl_init(SdlContext & ctx, const std::string & title, const bool vsync);
void sdl_cleanup(SdlContext & ctx);
SDL_Renderer * sdl_get_renderer(const SdlContext & ctx); // Non-owning pointer, valid until sdl_cleanup().

void sdl_set_pixel(SDL_Surface *surface, int x, int y, Uint32 R, Uint32 G, Uint32 B, Uint32 A);
Uint32 sdl_get_pixel(SDL_Surface *surface, int x, int y);

// Return true if a mouse event has been detected
bool sdl_mouse_manager(SdlContext & ctx, SDL_Event * event, ItemArray & itemArray);

void sdl_mouse_position_manager(const SdlContext & ctx, ItemArray & itemArray);
int sdl_screen_manager(SdlContext & ctx, SDL_Event * event);
void sdl_loop_manager(SdlContext & ctx);
void sdl_blit_tex(SdlContext & ctx, SDL_Texture * tex, SDL_Rect * rect, double angle, double zoomX, double zoomY, int flip, int overlay);
int sdl_anim_frame(const SdlContext & ctx, const SiAnim & anim, const bool isLoop, const Uint32 animStartTick);
int sdl_blit_anim(SdlContext & ctx, const SiAnim & anim, SDL_Rect * rect, const double angle, const double zoomX, const double zoomY, const bool isFlip, const bool isLoop,
		const bool isOverlay, const Uint32 animStartTick);
SdlSize sdl_get_string_size(TTF_Font * font, const std::string & text);
void sdl_print_item(SdlContext & ctx, SdlItem & item);
int sdl_blit_item(SdlContext & ctx, SdlItem & item);
void sdl_blit_item_list(SdlContext & ctx, std::vector<SdlItem> & itemArray);
void sdl_keyboard_text_init(std::string * buf, const std::function<void(std::string)>& editCb);
void sdl_init_screen(SdlContext & ctx);
const std::string & sdl_keyboard_text_get_buf();

// Return true is a key event has been detected
bool sdl_keyboard_manager(SdlContext & ctx, SDL_Event * event);

void sdl_blit_to_screen(SdlContext & ctx);
void sdl_set_virtual_x(SdlContext & ctx, int x);
void sdl_set_virtual_y(SdlContext & ctx, int y);
void sdl_set_virtual_z(SdlContext & ctx, double z);
int sdl_get_virtual_x(const SdlContext & ctx);
int sdl_get_virtual_y(const SdlContext & ctx);
double sdl_get_virtual_z(const SdlContext & ctx);
void sdl_force_virtual_x(SdlContext & ctx, int x);
void sdl_force_virtual_y(SdlContext & ctx, int y);
void sdl_force_virtual_z(SdlContext & ctx, double z);
void sdl_add_down_key_cb(SdlContext & ctx, const SDL_Scancode code, const std::function<void()> & downCb);
void sdl_add_up_key_cb(SdlContext & ctx, const SDL_Scancode code, const std::function<void()> & upCb);
void sdl_clean_key_cb(SdlContext & ctx);
void sdl_add_mousecb(SdlContext & ctx, Uint32 event_type, std::function<void()> callBack);
void sdl_free_mousecb(SdlContext & ctx);
Uint32 sdl_get_global_time(const SdlContext & ctx);
std::unique_ptr<SiAnim> sdl_get_minimal_anim(SdlContext & ctx);
void sdl_set_background_color(SdlContext & ctx, int R, int G, int B, int A);
SdlSize sdl_get_output_size(const SdlContext & ctx);
void sdl_clear(SdlContext & ctx);

#endif
