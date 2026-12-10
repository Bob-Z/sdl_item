#include "SdlItem.h"
#include "SiAnim.h"
#include "sdl.h"

#include <cassert>
#include <iostream>
#include <memory>
#include <string>

static int failures = 0;

#define CHECK(cond) do { \
	if (!(cond)) { \
		std::cerr << "FAIL: " << __FILE__ << ":" << __LINE__ << " " << #cond << std::endl; \
		++failures; \
	} \
} while (0)

static void test_anim_normalize_and_frame_selection()
{
	SiAnim anim;
	anim.pushTexture(nullptr);
	anim.pushTexture(nullptr);
	anim.pushTexture(nullptr);
	anim.setDelayArray({0, 0, 0});
	anim.normalize();

	CHECK(anim.getFrameQty() == 3);
	CHECK(anim.getDelayArray().size() == 3);
	CHECK(anim.getDelayArray()[0] == 40);
	CHECK(anim.getDelayArray()[1] == 40);
	CHECK(anim.getDelayArray()[2] == 40);
	CHECK(anim.getTotalDuration() == 120);

	SdlContext ctx;
	ctx.globalTick = 0;
	CHECK(sdl_anim_frame(ctx, anim, true, 0) == 0);

	ctx.globalTick = 39;
	CHECK(sdl_anim_frame(ctx, anim, true, 0) == 0);

	ctx.globalTick = 40;
	CHECK(sdl_anim_frame(ctx, anim, true, 0) == 1);

	ctx.globalTick = 119;
	CHECK(sdl_anim_frame(ctx, anim, true, 0) == 2);

	ctx.globalTick = 120;
	CHECK(sdl_anim_frame(ctx, anim, true, 0) == 0);

	// Non-looping clamps to last frame.
	ctx.globalTick = 999;
	CHECK(sdl_anim_frame(ctx, anim, false, 0) == 2);

	// Mismatched manual data is padded by normalize().
	SiAnim mismatched;
	mismatched.pushTexture(nullptr);
	mismatched.pushTexture(nullptr);
	mismatched.pushDelay(10);
	mismatched.normalize();
	CHECK(mismatched.getDelayArray().size() == 2);
	CHECK(mismatched.getTotalDuration() == 20);
}

static void test_text_edit_behavior()
{
	SdlItem item;
	item.setText("hello");
	CHECK(item.getText() == "hello");

	item.addToText(" world");
	CHECK(item.getText() == "hello world");

	item.removeFromText(6);
	CHECK(item.getText() == "hello");

	// Underflow/over-remove clamps to empty.
	item.removeFromText(999);
	CHECK(item.getText().empty());

	// UTF-8 backspace removes one code point.
	item.setText(std::string("a") + "\xC3\xA9" + "b");
	item.removeFromText(1);
	CHECK(item.getText() == (std::string("a") + "\xC3\xA9"));
	item.removeFromText(1);
	CHECK(item.getText() == "a");

	// No-op for unchanged text / empty append.
	item.setText("same");
	item.setText("same");
	item.addToText("");
	CHECK(item.getText() == "same");
}

static void test_hit_testing()
{
	SdlContext ctx;
	ItemArray items;

	auto item = std::make_unique<SdlItem>();
	item->setRect({10, 20, 30, 40});

	int overX = -1;
	int overY = -1;
	int leftClicks = 0;
	item->setOverCb([&](int x, int y) {
		overX = x;
		overY = y;
	});
	item->setClickLeftCb([&]() {
		leftClicks++;
	});

	SdlItem * itemPtr = item.get();
	items.push_back(std::move(item));

	// Mouse motion over the item.
	SDL_Event motion;
	motion.type = SDL_MOUSEMOTION;
	motion.motion.x = 15;
	motion.motion.y = 25;
	CHECK(sdl_mouse_manager(ctx, &motion, items) == false);
	CHECK(overX == 5);
	CHECK(overY == 5);

	// Mouse down selects/focuses click candidate.
	SDL_Event down;
	down.type = SDL_MOUSEBUTTONDOWN;
	down.button.button = SDL_BUTTON_LEFT;
	down.button.clicks = 1;
	CHECK(sdl_mouse_manager(ctx, &down, items) == false);
	CHECK(itemPtr->isClicked() == true);

	// Mouse up triggers click callback.
	SDL_Event up;
	up.type = SDL_MOUSEBUTTONUP;
	up.button.button = SDL_BUTTON_LEFT;
	up.button.clicks = 1;
	CHECK(sdl_mouse_manager(ctx, &up, items) == false);
	CHECK(leftClicks == 1);
	CHECK(itemPtr->isClicked() == false);

	// Outside item: no callback.
	overX = -1;
	overY = -1;
	SDL_Event outside;
	outside.type = SDL_MOUSEMOTION;
	outside.motion.x = 200;
	outside.motion.y = 200;
	CHECK(sdl_mouse_manager(ctx, &outside, items) == false);
	CHECK(overX == -1);
	CHECK(overY == -1);
}

int main()
{
	test_anim_normalize_and_frame_selection();
	test_text_edit_behavior();
	test_hit_testing();

	if (failures != 0)
	{
		std::cerr << failures << " test(s) failed" << std::endl;
		return 1;
	}

	std::cout << "ok" << std::endl;
	return 0;
}
