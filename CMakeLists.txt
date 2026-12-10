cmake_minimum_required(VERSION 3.10)
project(sdl_item VERSION 0.0.0 LANGUAGES C CXX)

find_package(PkgConfig REQUIRED)

# SDL2: prefer config package, fall back to pkg-config.
find_package(SDL2 QUIET CONFIG)
if(NOT TARGET SDL2::SDL2)
	pkg_search_module(SDL2 REQUIRED sdl2)
	add_library(SDL2::SDL2 INTERFACE IMPORTED)
	set_target_properties(SDL2::SDL2 PROPERTIES
		INTERFACE_INCLUDE_DIRECTORIES "${SDL2_INCLUDE_DIRS}"
		INTERFACE_LINK_LIBRARIES "${SDL2_LIBRARIES}")
endif()

pkg_search_module(SDL2TTF REQUIRED SDL2_ttf>=2.0.12)
add_library(SDL2_ttf::SDL2_ttf INTERFACE IMPORTED)
set_target_properties(SDL2_ttf::SDL2_ttf PROPERTIES
	INTERFACE_INCLUDE_DIRECTORIES "${SDL2TTF_INCLUDE_DIRS}"
	INTERFACE_LINK_LIBRARIES "${SDL2TTF_LIBRARIES}")

pkg_search_module(LIBAVFORMAT REQUIRED libavformat>=53.21.1)
pkg_search_module(LIBAVCODEC REQUIRED libavcodec>=53.35.0)
pkg_search_module(LIBAVUTIL REQUIRED libavutil)
pkg_search_module(LIBSWSCALE REQUIRED libswscale>=2.1.0)
pkg_search_module(LIBPNG REQUIRED libpng)
pkg_search_module(LIBZIP REQUIRED libzip)
find_library(GIF_LIBRARY gif)

add_library(${PROJECT_NAME} SHARED
	SiAnim.cpp
	sdl.cpp
	SdlItem.cpp
	SiKeyCallback.cpp
	SiMouseEvent.cpp
	SiTexture.cpp
	media/reader.cpp
	media/si_gif.cpp
	media/si_libav.cpp
	media/si_png.cpp
	media/si_zip.cpp
)

target_include_directories(${PROJECT_NAME}
	PUBLIC
		${CMAKE_CURRENT_SOURCE_DIR}
		${CMAKE_CURRENT_SOURCE_DIR}/include
		${CMAKE_CURRENT_SOURCE_DIR}/media
	PRIVATE
		${LIBAVFORMAT_INCLUDE_DIRS}
		${LIBAVCODEC_INCLUDE_DIRS}
		${LIBAVUTIL_INCLUDE_DIRS}
		${LIBSWSCALE_INCLUDE_DIRS}
		${LIBPNG_INCLUDE_DIRS}
		${LIBZIP_INCLUDE_DIRS}
)

target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)

target_link_libraries(${PROJECT_NAME}
	PUBLIC
		SDL2::SDL2
		SDL2_ttf::SDL2_ttf
	PRIVATE
		${LIBAVFORMAT_LIBRARIES}
		${LIBAVCODEC_LIBRARIES}
		${LIBAVUTIL_LIBRARIES}
		${LIBSWSCALE_LIBRARIES}
		${LIBPNG_LIBRARIES}
		${LIBZIP_LIBRARIES}
		${GIF_LIBRARY}
)

option(SDL_ITEM_BUILD_TESTS "Build sdl_item tests" ON)

if(SDL_ITEM_BUILD_TESTS)
	enable_testing()
	add_executable(test_sdl_item
		tests/test_sdl_item.cpp
	)
	target_link_libraries(test_sdl_item
		PRIVATE
			${PROJECT_NAME}
			SDL2::SDL2
			SDL2_ttf::SDL2_ttf
	)
	add_test(NAME sdl_item COMMAND test_sdl_item)
endif()
