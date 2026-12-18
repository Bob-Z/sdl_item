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

#include "reader.h"
#include "sdl.h"
#include "SdlItem.h"
#include "SiAnim.h"
#include "SiKeyCallback.h"
#include "SiMouseEvent.h"
#include <assert.h>
#include <functional>
#include <iostream>
#include <math.h>
#include <memory>
#include <string>
#include <vector>


static constexpr int DEFAULT_SCREEN_W = 1024;
static constexpr int DEFAULT_SCREEN_H = 768;

/*****************************************************************************/
SDL_Renderer * sdl_get_renderer(const SdlContext & ctx)
{
	return ctx.renderer;
}

/******************************************************************************
  Query the renderer output size and store it in the context cache.
  Return true when the cached size changed.
 *****************************************************************************/
static bool refresh_output_size(SdlContext & ctx)
{
	int w = 0;
	int h = 0;

	if (ctx.renderer != nullptr)
	{
		SDL_GetRendererOutputSize(ctx.renderer, &w, &h);
	}

	const bool changed = (w != ctx.output_w) || (h != ctx.output_h);
	ctx.output_w = w;
	ctx.output_h = h;
	return changed;
}

/******************************************************************************
  Read the cached output size, falling back to a direct SDL query if the
  cache was never initialized (e.g. context built without sdl_init()).
 *****************************************************************************/
static void get_output_size(const SdlContext & ctx, int & width_px, int & height_px)
{
	width_px = ctx.output_w;
	height_px = ctx.output_h;

	if ((width_px <= 0 || height_px <= 0) && ctx.renderer != nullptr)
	{
		SDL_GetRendererOutputSize(ctx.renderer, &width_px, &height_px);
	}
}

/*****************************************************************************/
//You must SDL_LockSurface(surface); then SDL_UnlockSurface(surface); before calling this function
void sdl_set_pixel(SDL_Surface *surface, int x, int y, Uint32 R, Uint32 G, Uint32 B, Uint32 A)
{
	if (surface == nullptr || surface->pixels == nullptr || surface->format == nullptr)
	{
		return;
	}
	if (x < 0 || y < 0 || x >= surface->w || y >= surface->h)
	{
		return;
	}
	if (surface->format->BytesPerPixel != 4)
	{
		return;
	}

	Uint32 color = (A << 24) + (R << 16) + (G << 8) + (B);
	Uint8 *target_pixel = static_cast<Uint8*>(surface->pixels) + y * surface->pitch + x * surface->format->BytesPerPixel;
	*reinterpret_cast<Uint32*>(target_pixel) = color;
}

/*****************************************************************************/
//You must SDL_LockSurface(surface); then SDL_UnlockSurface(surface); before calling this function
Uint32 sdl_get_pixel(SDL_Surface *surface, int x, int y)
{
	if (surface == nullptr || surface->pixels == nullptr || surface->format == nullptr)
	{
		return 0;
	}
	if (x < 0 || y < 0 || x >= surface->w || y >= surface->h)
	{
		return 0;
	}
	if (surface->format->BytesPerPixel != 4)
	{
		return 0;
	}

	Uint8 *target_pixel = static_cast<Uint8*>(surface->pixels) + y * surface->pitch + x * surface->format->BytesPerPixel;
	return *reinterpret_cast<Uint32*>(target_pixel);
}

/*****************************************************************************/
void sdl_cleanup(SdlContext & ctx)
{
	if (SDL_WasInit(0) != 0U)
	{
		SDL_StopTextInput();
	}

	ctx.keyCbArray.clear();
	ctx.globalMouseEventArray.clear();
	ctx.focusedItem = nullptr;

	if (ctx.renderer != nullptr)
	{
		SDL_DestroyRenderer(ctx.renderer);
		ctx.renderer = nullptr;
	}
	if (ctx.window != nullptr)
	{
		SDL_DestroyWindow(ctx.window);
		ctx.window = nullptr;
	}

	if (TTF_WasInit() != 0)
	{
		TTF_Quit();
	}
	if (SDL_WasInit(0) != 0U)
	{
		SDL_Quit();
	}

	ctx = SdlContext{};
}

/*****************************************************************************/
bool sdl_init(SdlContext & ctx, const std::string & title, const bool vsync)
{
	ctx = SdlContext{};

	if (SDL_Init(SDL_INIT_EVERYTHING) < 0)
	{
		return false;
	}

	if (TTF_Init() == -1)
	{
		sdl_cleanup(ctx);
		return false;
	}

	ctx.window = SDL_CreateWindow(title.c_str(),
	SDL_WINDOWPOS_UNDEFINED,
	SDL_WINDOWPOS_UNDEFINED, DEFAULT_SCREEN_W, DEFAULT_SCREEN_H, SDL_WINDOW_RESIZABLE);
	if (ctx.window == nullptr)
	{
		sdl_cleanup(ctx);
		return false;
	}

	Uint32 flags = SDL_RENDERER_ACCELERATED;
	if (vsync == true)
	{
		flags |= SDL_RENDERER_PRESENTVSYNC;
	}

	ctx.renderer = SDL_CreateRenderer(ctx.window, -1, flags);
	if (ctx.renderer == nullptr)
	{
		sdl_cleanup(ctx);
		return false;
	}

	SDL_RenderSetLogicalSize(ctx.renderer, DEFAULT_SCREEN_W, DEFAULT_SCREEN_H);
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
	refresh_output_size(ctx);
	SDL_StartTextInput();

	/* atexit cleanup not supported for explicit contexts; caller must call sdl_cleanup(ctx). */
	return true;
}

/*****************************************************************************/
void sdl_init_screen(SdlContext & ctx)
{
	ctx.focusedItem = nullptr;
}

/*****************************************************************************/
static void get_virtual(const SdlContext & ctx, int & virtual_x_px, int & virtual_y_px, int & width_px, int & height_px)
{
	get_output_size(ctx, width_px, height_px);

	if (ctx.currentVz == 0.0)
	{
		virtual_x_px = -ctx.current_vx;
		virtual_y_px = -ctx.current_vy;
		return;
	}

	virtual_x_px = static_cast<int>((static_cast<double>(width_px) / ctx.currentVz / 2.0) - ctx.current_vx);
	virtual_y_px = static_cast<int>((static_cast<double>(height_px) / ctx.currentVz / 2.0) - ctx.current_vy);
}

/*****************************************************************************/
void sdl_mouse_position_manager(const SdlContext & ctx, ItemArray & itemArray)
{
	/*
	 if (ctx.isAppHasFocus == false)
	 {
	 return;
	 }
	 */

	int mx;
	int my;
	int vx = 0;
	int vy = 0;
	int width = 0;
	int height = 0;
	int zoomedX;
	int zoomedY;
	int zoomedW;
	int zoomedH;

	// Output size does not depend on the item: compute the virtual origin once
	// instead of querying the renderer for every item.
	get_virtual(ctx, vx, vy, width, height);
	const Uint32 mouseState = SDL_GetMouseState(nullptr, nullptr);

	for (auto && item : itemArray)
	{
		if (item->isOverlay() == true)
		{
			mx = ctx.mouseX;
			my = ctx.mouseY;
			zoomedX = item->getRect().x;
			zoomedY = item->getRect().y;
			zoomedW = item->getRect().w;
			zoomedH = item->getRect().h;
		}
		else
		{
			mx = ctx.mouseX - (vx * ctx.currentVz);
			my = ctx.mouseY - (vy * ctx.currentVz);
			zoomedX = item->getRect().x * ctx.currentVz;
			zoomedY = item->getRect().y * ctx.currentVz;
			zoomedW = item->getRect().w * ctx.currentVz;
			zoomedH = item->getRect().h * ctx.currentVz;
		}

		item->clearAnimOver();
		item->clearAnimClick();

		if ((zoomedX <= mx) && ((zoomedX + zoomedW) > mx) && (zoomedY <= my) && ((zoomedY + zoomedH) > my))
		{
			item->setAnimOver(item->getDefaultAnimOver());

			// Display clicked anim
			if (mouseState)
			{
				item->setAnimClick(item->getDefaultAnimClick());
			}
		}
	}
}

/*****************************************************************************/
bool sdl_mouse_manager_with_overlay(SdlContext & ctx, const SDL_Event * event, ItemArray & itemArray, bool isOverlay, bool & wheelHandled)
{
	ctx.focusedItem = nullptr;

	int vx = 0;
	int vy = 0;
	int width = 0;
	int height = 0;
	get_virtual(ctx, vx, vy, width, height);

	bool itemFound = false;

	for (auto && item : itemArray)
	{
		if (item->isOverlay() != isOverlay)
		{
			continue;
		}

		int mx = 0;
		int my = 0;
		int zoomedX = 0;
		int zoomedY = 0;
		int zoomedW = 0;
		int zoomedH = 0;

		if (isOverlay == true)
		{
			mx = ctx.mouseX;
			my = ctx.mouseY;
			zoomedX = item->getRect().x;
			zoomedY = item->getRect().y;
			zoomedW = item->getRect().w;
			zoomedH = item->getRect().h;
		}
		else
		{
			mx = ctx.mouseX - static_cast<int>(vx * ctx.currentVz);
			my = ctx.mouseY - static_cast<int>(vy * ctx.currentVz);
			zoomedX = static_cast<int>(item->getRect().x * ctx.currentVz);
			zoomedY = static_cast<int>(item->getRect().y * ctx.currentVz);
			zoomedW = static_cast<int>(item->getRect().w * ctx.currentVz);
			zoomedH = static_cast<int>(item->getRect().h * ctx.currentVz);
		}

		// Manage event related to mouse position
		if ((zoomedX <= mx) && (mx < (zoomedX + zoomedW)) && (zoomedY <= my) && (my < (zoomedY + zoomedH)))
		{
			itemFound = true;

			switch (event->type)
			{
			case SDL_MOUSEMOTION:
				if (bool(item->getOverCb()) == true)
				{
					/* x,y is the mouse pointer position relative to the item itself.
					 i.e. 0,0 is the mouse pointer is in the upper-left corner of the item */
					item->getOverCb()(mx - item->getRect().x, my - item->getRect().y);
				}
				break;
			case SDL_MOUSEBUTTONDOWN:
				ctx.focusedItem = nullptr;

				if (item->isEditable() == true)
				{
					ctx.focusedItem = item.get();
				}

				if ((bool(item->getClickLeftCb()) == true) && (event->button.button == SDL_BUTTON_LEFT))
				{
					item->setClicked(true);
				}
				if ((bool(item->getClickRightCb()) == true) && (event->button.button == SDL_BUTTON_RIGHT))
				{
					item->setClicked(true);
				}
				break;
			case SDL_MOUSEBUTTONUP:
				item->setClicked(false);
				if ((bool(item->getClickLeftCb()) == true) && (event->button.button == SDL_BUTTON_LEFT) && (event->button.clicks == 1))
				{
					item->getClickLeftCb()();
				}
				if ((bool(item->getClickRightCb()) == true) && (event->button.button == SDL_BUTTON_RIGHT) && (event->button.clicks == 1))
				{
					item->getClickRightCb()();
				}
				if ((bool(item->getDoubleClickLeftCb()) == true) && (event->button.button == SDL_BUTTON_LEFT) && (event->button.clicks == 2))
				{
					item->getDoubleClickLeftCb()();
				}
				if ((bool(item->getDoubleClickRightCb()) == true) && (event->button.button == SDL_BUTTON_RIGHT) && (event->button.clicks == 2))
				{
					item->getDoubleClickRightCb()();
				}
				break;
			case SDL_MOUSEWHEEL:
				// Only one item handles a given wheel event. The event timestamp
				// cannot be used to detect duplicates: several wheel events can
				// carry the same timestamp, which used to swallow all but the
				// first one.
				if (wheelHandled == true)
				{
					break;
				}
				if ((event->wheel.y > 0) && (bool(item->getWheelUpCb()) == true))
				{
					wheelHandled = true;
					item->getWheelUpCb()();
				}
				if ((event->wheel.y < 0) && (bool(item->getWheelDownCb()) == true))
				{
					wheelHandled = true;
					item->getWheelDownCb()();
				}
				break;
			}
		}
	}

	return itemFound;
}

/*****************************************************************************/
bool sdl_mouse_manager(SdlContext & ctx, SDL_Event * event, ItemArray & itemArray)
{
	// Set when an item consumed the wheel event, so global wheel callbacks
	// (e.g. camera zoom) do not run for the same event. Reset for every event.
	bool wheelHandled = false;

	if (event->type == SDL_WINDOWEVENT)
	{
		switch (event->window.event)
		{
		case SDL_WINDOWEVENT_ENTER:
		case SDL_WINDOWEVENT_FOCUS_GAINED:
			ctx.isAppHasFocus = true;
			break;
		case SDL_WINDOWEVENT_LEAVE:
		case SDL_WINDOWEVENT_FOCUS_LOST:
			ctx.isAppHasFocus = false;
			break;
		default:
			break;
		}
	}

	if (ctx.isAppHasFocus == false)
	{
		return false;
	}

	if (event->type == SDL_MOUSEMOTION)
	{
		ctx.mouseX = event->motion.x;
		ctx.mouseY = event->motion.y;
	}

	if (sdl_mouse_manager_with_overlay(ctx, event, itemArray, true, wheelHandled) == false)
	{
		sdl_mouse_manager_with_overlay(ctx, event, itemArray, false, wheelHandled);
	}

	for (auto && mouseEvent : ctx.globalMouseEventArray)
	{
		switch (event->type)
		{
		case SDL_MOUSEMOTION:
			if (mouseEvent.getEventType() != MOUSE_MOTION)
			{
				continue;
			}
			mouseEvent.getCallBack()();
			break;
		case SDL_MOUSEBUTTONDOWN:
			if (mouseEvent.getEventType() != MOUSE_BUTTON_DOWN)
			{
				continue;
			}
			mouseEvent.getCallBack()();
			break;
		case SDL_MOUSEBUTTONUP:
			if (mouseEvent.getEventType() != MOUSE_BUTTON_UP)
			{
				continue;
			}
			mouseEvent.getCallBack()();
			break;
		case SDL_MOUSEWHEEL:
			if ((mouseEvent.getEventType() != MOUSE_WHEEL_UP) && (mouseEvent.getEventType() != MOUSE_WHEEL_DOWN))
			{
				continue;
			}
			if (wheelHandled == true)
			{
				continue;
			}
			if ((event->wheel.y > 0) && (mouseEvent.getEventType() == MOUSE_WHEEL_UP))
			{
				mouseEvent.getCallBack()();
			}
			if ((event->wheel.y < 0) && (mouseEvent.getEventType() == MOUSE_WHEEL_DOWN))
			{
				mouseEvent.getCallBack()();
			}
			break;
		}
	}

	return false;
}

/******************************************************************************
 Take care of system's windowing event
 return 1 if caller need to redraw it's screen
 *****************************************************************************/
int sdl_screen_manager(SdlContext & ctx, SDL_Event * event)
{
	const Uint8 *keystate = nullptr;

	switch (event->type)
	{
	case SDL_WINDOWEVENT:
		switch (event->window.event)
		{
		case SDL_WINDOWEVENT_RESIZED:
			SDL_RenderSetLogicalSize(ctx.renderer, event->window.data1, event->window.data2);
			refresh_output_size(ctx);
			return 1;
		case SDL_WINDOWEVENT_SIZE_CHANGED:
			// Also fired on fullscreen changes, where RESIZED is not sent.
			return refresh_output_size(ctx) ? 1 : 0;
		}
		break;
	case SDL_KEYDOWN:
		switch (event->key.keysym.sym)
		{
		case SDLK_RETURN:
			keystate = SDL_GetKeyboardState(nullptr);

			if (keystate[SDL_SCANCODE_RALT] || keystate[SDL_SCANCODE_LALT])
			{
				if (!ctx.fullscreen)
				{
					ctx.fullscreen = SDL_WINDOW_FULLSCREEN_DESKTOP;
				}
				else
				{
					ctx.fullscreen = 0;
				}
				SDL_SetWindowFullscreen(ctx.window, ctx.fullscreen);
				break;
			}
			break;
		default:
			break;
		}
		break;
	case SDL_QUIT:
		// The caller owns application shutdown.
		break;
	default:
		break;
	}

	return 0;
}

/*****************************************************************************/
void sdl_loop_manager(SdlContext & ctx)
{
	static Uint32 oldTimer = 0U;

	if (oldTimer == 0)
	{
		oldTimer = SDL_GetTicks();
	}

	ctx.globalTick = SDL_GetTicks();
#if 0
	if( timer < oldTimer + FRAME_DELAY )
	{
		SDL_Delay(oldTimer + FRAME_DELAY - timer);
	}
#endif

	if (ctx.virtual_tick + VIRTUAL_CAMERA_ANIM_DURATION > ctx.globalTick)
	{
		ctx.current_vx = (int) ((double) ctx.old_vx + (double) (ctx.virtual_x - ctx.old_vx) * (double) (ctx.globalTick - ctx.virtual_tick) / (double) VIRTUAL_CAMERA_ANIM_DURATION);
		ctx.current_vy = (int) ((double) ctx.old_vy + (double) (ctx.virtual_y - ctx.old_vy) * (double) (ctx.globalTick - ctx.virtual_tick) / (double) VIRTUAL_CAMERA_ANIM_DURATION);
		ctx.currentVz = (double) ctx.old_vz + (double) (ctx.virtual_z - ctx.old_vz) * (double) (ctx.globalTick - ctx.virtual_tick) / (double) VIRTUAL_CAMERA_ANIM_DURATION;
	}
	else
	{
		ctx.old_vx = ctx.virtual_x;
		ctx.current_vx = ctx.virtual_x;

		ctx.old_vy = ctx.virtual_y;
		ctx.current_vy = ctx.virtual_y;

		ctx.old_vz = ctx.virtual_z;
		ctx.currentVz = ctx.virtual_z;
	}
}

/******************************************************************************
 flip is one of SDL_FLIP_NONE, SDL_FLIP_HORIZONTAL, SDL_FLIP_VERTICAL
 *****************************************************************************/
static bool sdl_compute_render_rect(const SdlContext & ctx, const SDL_Rect & rect, double zoom_x, double zoom_y, int overlay, SDL_Rect & out)
{
	int width_px = 0;
	int height_px = 0;

	if (overlay == 1)
	{
		get_output_size(ctx, width_px, height_px);
		out.x = rect.x;
		out.y = rect.y;
	}
	else
	{
		int vx = 0;
		int vy = 0;
		get_virtual(ctx, vx, vy, width_px, height_px);
		out.x = rect.x + vx;
		out.y = rect.y + vy;
	}

	out.w = static_cast<int>(rect.w * zoom_x);
	out.h = static_cast<int>(rect.h * zoom_y);

	if (overlay == 0)
	{
		// Virtual zoom
		out.x = static_cast<int>(ceil(static_cast<double>(out.x) * ctx.currentVz));
		out.y = static_cast<int>(ceil(static_cast<double>(out.y) * ctx.currentVz));
		out.w = static_cast<int>(ceil(static_cast<double>(out.w) * ctx.currentVz));
		out.h = static_cast<int>(ceil(static_cast<double>(out.h) * ctx.currentVz));
	}

	// Crop
	if ((out.x > width_px) || ((out.x + out.w) < 0) || (out.y > height_px) || ((out.y + out.h) < 0))
	{
		return false;
	}

	return true;
}

void sdl_blit_tex(SdlContext & ctx, SDL_Texture * tex, SDL_Rect * rect, double angle, double zoom_x, double zoom_y, int flip, int overlay)
{
	SDL_Rect r = { 0, 0, 0, 0 };

	if (tex == nullptr || rect == nullptr || ctx.renderer == nullptr)
	{
		return;
	}

	if (sdl_compute_render_rect(ctx, *rect, zoom_x, zoom_y, overlay, r) == false)
	{
		return;
	}

	SDL_RenderCopyEx(ctx.renderer, tex, nullptr, &r, angle, nullptr, (SDL_RendererFlip) flip);
}

/*****************************************************************************/
int sdl_anim_frame(const SdlContext & ctx, const SiAnim & anim, const bool isLoop, const Uint32 startTick)
{
	const int frameQty = anim.getFrameQty();
	if (frameQty <= 0)
	{
		return 0;
	}

	const Uint32 totalDuration = anim.getTotalDuration();
	const auto & delays = anim.getDelayArray();
	if (totalDuration == 0U || delays.empty() == true)
	{
		return 0;
	}

	if (isLoop == true)
	{
		const Uint32 tick = (ctx.globalTick - startTick) % totalDuration;
		Uint32 currentDelay = 0;
		int frameIndex = 0;
		for (auto && delay : delays)
		{
			currentDelay += delay;
			if (tick < currentDelay)
			{
				return (frameIndex < frameQty) ? frameIndex : (frameQty - 1);
			}
			frameIndex++;
		}
		return frameQty - 1;
	}

	if (ctx.globalTick >= startTick + totalDuration)
	{
		return frameQty - 1;
	}

	const Uint32 elapsed = ctx.globalTick - startTick;
	Uint32 currentDelay = 0;
	int frameIndex = 0;
	for (auto && delay : delays)
	{
		currentDelay += delay;
		if (elapsed < currentDelay)
		{
			return (frameIndex < frameQty) ? frameIndex : (frameQty - 1);
		}
		frameIndex++;
	}

	return frameQty - 1;
}
/******************************************************************************
 return 0 if blit OK
 return -1 if blit NOK
 *****************************************************************************/
int sdl_blit_anim(SdlContext & ctx, const SiAnim & anim, SDL_Rect * rect, const double angle, const double zoomX, const double zoomY, const bool isFlip, const bool isLoop,
		const bool isOverlay, const Uint32 animStartTick)
{
	if (anim.getTextureArray().size() == 0)
	{
		return -1;
	}

	int current_frame = sdl_anim_frame(ctx, anim, isLoop, animStartTick);

	// A malformed animation can have more delays than textures; never index
	// past the texture array.
	if ((current_frame < 0) || (current_frame >= anim.getFrameQty()))
	{
		return -1;
	}

	auto texture = anim.getTexture(current_frame);
	if (!texture || !texture->getTexture())
	{
		return -1;
	}

	sdl_blit_tex(ctx, texture->getTexture(), rect, angle, zoomX, zoomY, isFlip, isOverlay);

	return 0;
}

/*****************************************************************************/
SdlSize sdl_get_string_size(TTF_Font * font, const std::string & text)
{
	SdlSize size;
	if (font == nullptr)
	{
		return size;
	}

	if (TTF_SizeText(font, text.c_str(), &size.w, &size.h) != 0)
	{
		size.w = 0;
		size.h = 0;
	}
	return size;
}

/*****************************************************************************/
void sdl_print_item(SdlContext & ctx, SdlItem & item)
{
	if (item.getText().empty() == true)
	{
		return;
	}

	if (item.getFont() == nullptr)
	{
		return;
	}

	const SdlSize textSize = sdl_get_string_size(item.getFont(), item.getText());
	const int textWidth = textSize.w;
	const int textHeight = textSize.h;
	if (textWidth <= 0 || textHeight <= 0)
	{
		return;
	}

	int backgroundWidth = item.getRect().w;
	int backgroundHeight = item.getRect().h;

	if (backgroundWidth < textWidth)
	{
		backgroundWidth = textWidth;
	}

	if (backgroundHeight < textHeight)
	{
		backgroundHeight = textHeight;
	}

	SDL_Rect rect =
	{ 0, 0, 0, 0 };

	rect.x = item.getRect().x;
	rect.y = item.getRect().y;

	if (item.getBackGroudColor() != 0)
	{
		rect.w = backgroundWidth;
		rect.h = backgroundHeight;
		if (item.getAngle() == 0.0 && item.getFlip() == SDL_FLIP_NONE && ctx.renderer != nullptr)
		{
			SDL_Rect r = { 0, 0, 0, 0 };
			if (sdl_compute_render_rect(ctx, rect, item.getZoomX(), item.getZoomY(), item.isOverlay(), r) == true)
			{
				const Uint32 c = item.getBackGroudColor();
				Uint8 prevR = 0;
				Uint8 prevG = 0;
				Uint8 prevB = 0;
				Uint8 prevA = 0;
				SDL_GetRenderDrawColor(ctx.renderer, &prevR, &prevG, &prevB, &prevA);
				SDL_SetRenderDrawColor(ctx.renderer, (c >> 24) & 0xff, (c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff);
				SDL_RenderFillRect(ctx.renderer, &r);
				SDL_SetRenderDrawColor(ctx.renderer, prevR, prevG, prevB, prevA);
			}
		}
		else
		{
			if (item.m_bgAnim == nullptr || item.m_bgColor != item.getBackGroudColor() || item.m_bgW != rect.w || item.m_bgH != rect.h)
			{
				item.m_bgAnim = anim_create_color(ctx, rect.w, rect.h, item.getBackGroudColor());
				item.m_bgColor = item.getBackGroudColor();
				item.m_bgW = rect.w;
				item.m_bgH = rect.h;
			}
			if (item.m_bgAnim != nullptr)
			{
				sdl_blit_anim(ctx, *item.m_bgAnim, &rect, item.getAngle(), item.getZoomX(), item.getZoomY(), item.getFlip(), false, item.isOverlay(), 0);
			}
		}
	}

	if (item.getTextTexture() == nullptr)
	{
		SDL_Color fg =
		{ 0xff, 0xff, 0xff, 0xff };

		SDL_Surface * surf = TTF_RenderText_Blended(item.getFont(), item.getText().c_str(), fg);
		if (surf != nullptr)
		{
			SDL_Texture * texture = SDL_CreateTextureFromSurface(ctx.renderer, surf);
			SDL_FreeSurface(surf);
			if (texture != nullptr)
			{
				item.setTextTexture(texture);
			}
		}
	}

	rect.w = textWidth;
	rect.h = textHeight;
	sdl_blit_tex(ctx, item.getTextTexture(), &rect, item.getAngle(), item.getZoomX(), item.getZoomY(), item.getFlip(), item.isOverlay());
}

/*****************************************************************************/
static void sdl_blit_anim_array(SdlContext & ctx, const SdlItem & item, const std::vector<std::shared_ptr<SiAnim>> & animArray)
{
	int max_width = 0;
	int max_height = 0;

	if (item.getLayout() == SdlItem::Layout::CENTER)
	{
		for (auto && anim : animArray)
		{
			if (anim == nullptr)
			{
				continue;
			}
			if (anim->getWidth() > max_width)
			{
				max_width = anim->getWidth();
			}
			if (anim->getHeight() > max_height)
			{
				max_height = anim->getHeight();
			}
		}
	}

	SDL_Rect rect =
	{ 0, 0, 0, 0 };

	for (const auto & anim : animArray)
	{
		if (anim == nullptr)
		{
			continue;
		}
		switch (item.getLayout())
		{
		case SdlItem::Layout::CENTER:
			rect.x = item.getRect().x + ((max_width - anim->getWidth()) / 2);
			rect.y = item.getRect().y + ((max_height - anim->getHeight()) / 2);
			break;

		case SdlItem::Layout::TOP_LEFT:
		default:
			rect.x = item.getRect().x;
			rect.y = item.getRect().y;
			break;
		}

		rect.w = anim->getWidth();
		rect.h = anim->getHeight();

		sdl_blit_anim(ctx, *anim, &rect, item.getAngle(), item.getZoomX(), item.getZoomY(), item.getFlip(), item.isAnimLoop(), item.isOverlay(),
				item.getAnimStartTick());
	}
}

/*****************************************************************************/
int sdl_blit_item(SdlContext & ctx, SdlItem & item)
{
	sdl_blit_anim_array(ctx, item, item.getAnim());
	sdl_blit_anim_array(ctx, item, item.getAnimClick());
	sdl_blit_anim_array(ctx, item, item.getAnimOver());

	sdl_print_item(ctx, item);

	return 0;
}

/*****************************************************************************/
void sdl_blit_item_list(SdlContext & ctx, std::vector<SdlItem> & itemArray)
{
	for (auto && item : itemArray)
	{
		sdl_blit_item(ctx, item);
	}
}

/*****************************************************************************/
bool sdl_keyboard_manager(SdlContext & ctx, SDL_Event * event)
{
	switch (event->type)
	{
	case SDL_TEXTINPUT:
		if (ctx.focusedItem != nullptr)
		{
			ctx.focusedItem->addToText(std::string(event->text.text));
			return true;
		}
		break;
	case SDL_KEYUP:
		if (event->key.repeat == 0)
		{
			for (auto && key : ctx.keyCbArray)
			{
				if (event->key.keysym.scancode == key.getCode())
				{
					if (bool(key.getUpCallBack()) == true)
					{
						key.getUpCallBack()();
					}
				}
			}
		}
		break;
	case SDL_KEYDOWN:
		if (ctx.focusedItem != nullptr)
		{
			if (event->key.keysym.sym == SDLK_RETURN || event->key.keysym.sym == SDLK_KP_ENTER)
			{
				if (event->key.repeat == 0 && bool(ctx.focusedItem->getEditCb()) == true)
				{
					ctx.focusedItem->getEditCb()(ctx.focusedItem->getText());
				}
				return true;
			}

			if (event->key.keysym.sym == SDLK_BACKSPACE || event->key.keysym.sym == SDLK_DELETE)
			{
				ctx.focusedItem->removeFromText(1);
				return true;
			}

			// Swallow other key presses while an editable item is focused so
			// global shortcuts do not trigger while typing.
			return true;
		}

		if (event->key.repeat == 0)
		{
			for (auto && key : ctx.keyCbArray)
			{
				if (event->key.keysym.scancode == key.getCode())
				{
					if (bool(key.getDownCallBack()) == true)
					{
						key.getDownCallBack()();
					}
				}
			}
		}
		break;
	default:
		break;
	}

	return false;
}

/*****************************************************************************/
void sdl_blit_to_screen(SdlContext & ctx)
{
	if (ctx.renderer == nullptr)
	{
		return;
	}
	SDL_RenderPresent(ctx.renderer);
}

/*****************************************************************************/
void sdl_set_virtual_x(SdlContext & ctx, int x)
{
	ctx.old_vx = ctx.current_vx;
	if (x != ctx.virtual_x)
	{
		ctx.virtual_x = x;
		ctx.virtual_tick = ctx.globalTick;
	}
}

/*****************************************************************************/
void sdl_set_virtual_y(SdlContext & ctx, int y)
{
	ctx.old_vy = ctx.current_vy;
	if (y != ctx.virtual_y)
	{
		ctx.virtual_y = y;
		ctx.virtual_tick = ctx.globalTick;
	}
}

/*****************************************************************************/
void sdl_set_virtual_z(SdlContext & ctx, double z)
{
	if (z != ctx.virtual_z)
	{
		ctx.old_vz = ctx.currentVz;
		ctx.virtual_z = z;
		ctx.virtual_tick = ctx.globalTick;
	}
}

/*****************************************************************************/
int sdl_get_virtual_x(const SdlContext & ctx)
{
	return ctx.virtual_x;
}

/*****************************************************************************/
int sdl_get_virtual_y(const SdlContext & ctx)
{
	return ctx.virtual_y;
}

/*****************************************************************************/
double sdl_get_virtual_z(const SdlContext & ctx)
{
	return ctx.virtual_z;
}

/*****************************************************************************/
void sdl_force_virtual_x(SdlContext & ctx, int x)
{
	ctx.virtual_x = x;
	ctx.current_vx = x;
	ctx.old_vx = x;
}

/*****************************************************************************/
void sdl_force_virtual_y(SdlContext & ctx, int y)
{
	ctx.virtual_y = y;
	ctx.current_vy = y;
	ctx.old_vy = y;
}

/*****************************************************************************/
void sdl_force_virtual_z(SdlContext & ctx, double z)
{
	ctx.virtual_z = z;
	ctx.currentVz = z;
	ctx.old_vz = z;
}

/*****************************************************************************/
void sdl_add_down_key_cb(SdlContext & ctx, const SDL_Scancode code, const std::function<void()> & downCb)
{
	struct SiKeyCallback key;

	key.setCode(code);
	key.setDownCallBack(downCb);

	ctx.keyCbArray.push_back(key);
}

/*****************************************************************************/
void sdl_add_up_key_cb(SdlContext & ctx, const SDL_Scancode code, const std::function<void()> & upCb)
{
	struct SiKeyCallback key;

	key.setCode(code);
	key.setUpCallBack(upCb);

	ctx.keyCbArray.push_back(key);
}

/*****************************************************************************/
void sdl_clean_key_cb(SdlContext & ctx)
{
	ctx.keyCbArray.clear();
}

/*****************************************************************************/
void sdl_add_mousecb(SdlContext & ctx, Uint32 eventType, std::function<void()> callBack)
{
	SiMouseEvent mouseEvent;
	mouseEvent.setEventType(eventType);
	mouseEvent.setCallBack(callBack);

	ctx.globalMouseEventArray.push_back(mouseEvent);
}

/*****************************************************************************/
void sdl_free_mousecb(SdlContext & ctx)
{
	ctx.globalMouseEventArray.clear();
}

/*****************************************************************************/
Uint32 sdl_get_global_time(const SdlContext & ctx)
{
	return ctx.globalTick;
}

/*****************************************************************************/
std::unique_ptr<SiAnim> sdl_get_minimal_anim(SdlContext & ctx)
{
	auto def_anim = std::make_unique<SiAnim>();

	SDL_Texture * tex = nullptr;
	if (ctx.renderer != nullptr)
	{
		tex = SDL_CreateTexture(ctx.renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, 1, 1);
	}

	def_anim->pushTexture(tex);
	def_anim->setWidth(1);
	def_anim->setHeight(1);
	def_anim->pushDelay(0U);
	def_anim->setTotalDuration(0U);

	return def_anim;
}

/*****************************************************************************/
void sdl_set_background_color(SdlContext & ctx, int R, int G, int B, int A)
{
	if (ctx.renderer == nullptr)
	{
		return;
	}
	SDL_SetRenderDrawColor(ctx.renderer, R, G, B, A);
}

/*****************************************************************************/
SdlSize sdl_get_output_size(const SdlContext & ctx)
{
	SdlSize size;
	if (ctx.renderer == nullptr)
	{
		return size;
	}
	get_output_size(ctx, size.w, size.h);
	return size;
}

/*****************************************************************************/
void sdl_clear(SdlContext & ctx)
{
	if (ctx.renderer == nullptr)
	{
		return;
	}
	SDL_RenderClear(ctx.renderer);
}

