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

#include "sdl.h"
#include "si_gif.h"
#include "si_libav.h"
#include "si_png.h"
#include "si_zip.h"
#include "SiAnim.h"
#include <memory>
#include <string>

/*****************************************************************************/
std::unique_ptr<SiAnim> anim_load(SdlContext & ctx, const std::string & filePath)
{
	std::unique_ptr<SiAnim> ret;

	ret = giflib_load(ctx, filePath);
	if (ret == nullptr)
	{
		ret = libpng_load(ctx, filePath);
		if (ret == nullptr)
		{
			ret = libzip_load(ctx, filePath);
			if (ret == nullptr)
			{
				ret = libav_load(ctx, filePath);
			}
		}
	}

	if (ret != nullptr)
	{
		Uint32 totalDuration = 0U;

		for (auto && delay : ret->getDelayArray())
		{
			totalDuration += delay;
		}

		ret->setTotalDuration(totalDuration);
	}

	return ret;
}

/******************************************************************************
 color is RGBA
 *****************************************************************************/
std::unique_ptr<SiAnim> anim_create_color(SdlContext & ctx, int width, int height, Uint32 color)
{
	auto anim = std::make_unique<SiAnim>();

	anim->setWidth(width);
	anim->setHeight(height);
	anim->pushDelay(0U);

	if (width <= 0 || height <= 0)
	{
		anim->setTotalDuration(0U);
		return anim;
	}

	SDL_Surface* surf = SDL_CreateRGBSurface(0, width, height, 32, 0xff000000, 0x00ff0000, 0x0000ff00, 0x000000ff);
	if (surf == nullptr)
	{
		anim->setTotalDuration(0U);
		return anim;
	}

	Uint32 * to_fill = static_cast<Uint32*>(surf->pixels);
	if (to_fill != nullptr)
	{
		for (int i = 0; i < width * height; i++)
		{
			to_fill[i] = color;
		}
	}

	SDL_Texture * texture = SDL_CreateTextureFromSurface(sdl_get_renderer(ctx), surf);
	SDL_FreeSurface(surf);

	if (texture != nullptr)
	{
		anim->pushTexture(texture);
	}

	anim->setTotalDuration(0U);
	return anim;
}
