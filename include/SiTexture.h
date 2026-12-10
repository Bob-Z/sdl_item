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

#ifndef SDL_ITEM_TEXTURE_H_
#define SDL_ITEM_TEXTURE_H_

#include <SDL.h>
#include <memory>

struct SdlTextureDeleter
{
	void operator()(SDL_Texture * texture) const
	{
		if (texture != nullptr)
		{
			SDL_DestroyTexture(texture);
		}
	}
};

using SdlTexturePtr = std::unique_ptr<SDL_Texture, SdlTextureDeleter>;

class SiTexture
{
public:
	explicit SiTexture(SDL_Texture * texture);
	virtual ~SiTexture();

	SiTexture(const SiTexture&) = delete;
	SiTexture& operator=(const SiTexture&) = delete;
	SiTexture(SiTexture&&) noexcept = default;
	SiTexture& operator=(SiTexture&&) noexcept = default;

	SDL_Texture* getTexture() const;

private:
	SdlTexturePtr m_texture;
};

#endif /* SDL_ITEM_TEXTURE_H_ */
