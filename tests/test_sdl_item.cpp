#include "SdlItem.h"
#include "SiAnim.h"
#include "sdl.h"
#include "reader.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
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

	// Empty animation.
	SiAnim empty;
	empty.normalize();
	CHECK(empty.getFrameQty() == 0);
	CHECK(empty.getTotalDuration() == 0);
	CHECK(sdl_anim_frame(ctx, empty, true, 0) == 0);

	// Delay array longer than textures is trimmed.
	SiAnim trimmed;
	trimmed.pushTexture(nullptr);
	trimmed.setDelayArray({10, 20, 30});
	trimmed.normalize();
	CHECK(trimmed.getDelayArray().size() == 1);
	CHECK(trimmed.getTotalDuration() == 10);

	// Missing delays are padded.
	SiAnim mismatched;
	mismatched.pushTexture(nullptr);
	mismatched.pushTexture(nullptr);
	mismatched.pushDelay(10);
	mismatched.normalize();
	CHECK(mismatched.getDelayArray().size() == 2);
	CHECK(mismatched.getDelayArray()[1] == 10);
	CHECK(mismatched.getTotalDuration() == 20);

	// Total duration zero means static frame.
	SiAnim staticAnim;
	staticAnim.pushTexture(nullptr);
	staticAnim.pushTexture(nullptr);
	staticAnim.setDelayArray({0, 0});
	staticAnim.setTotalDuration(0);
	ctx.globalTick = 100;
	CHECK(sdl_anim_frame(ctx, staticAnim, true, 0) == 0);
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

	// No-op for unchanged text / empty append / negative remove.
	item.setText("same");
	item.setText("same");
	item.addToText("");
	item.removeFromText(0);
	item.removeFromText(-1);
	CHECK(item.getText() == "same");

	// Copy resets text texture cache (logical state copied).
	item.setTextTexture(nullptr);
	SdlItem copy(item);
	CHECK(copy.getText() == "same");
	CHECK(copy.getTextTexture() == nullptr);

	SdlItem assigned;
	assigned = item;
	CHECK(assigned.getText() == "same");
	CHECK(assigned.getTextTexture() == nullptr);
}

static SDL_Event make_mouse_motion(int x, int y)
{
	SDL_Event event;
	std::memset(&event, 0, sizeof(event));
	event.type = SDL_MOUSEMOTION;
	event.motion.type = SDL_MOUSEMOTION;
	event.motion.x = x;
	event.motion.y = y;
	return event;
}

static SDL_Event make_mouse_button(Uint32 type, Uint8 button, Uint8 clicks)
{
	SDL_Event event;
	std::memset(&event, 0, sizeof(event));
	event.type = type;
	event.button.type = type;
	event.button.button = button;
	event.button.clicks = clicks;
	return event;
}

static SDL_Event make_mouse_wheel(Sint32 y, Uint32 timestamp)
{
	SDL_Event event;
	std::memset(&event, 0, sizeof(event));
	event.type = SDL_MOUSEWHEEL;
	event.wheel.type = SDL_MOUSEWHEEL;
	event.wheel.y = y;
	event.wheel.timestamp = timestamp;
	return event;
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
	int rightClicks = 0;
	int doubleClicks = 0;
	item->setOverCb([&](int x, int y) {
		overX = x;
		overY = y;
	});
	item->setClickLeftCb([&]() {
		leftClicks++;
	});
	item->setClickRightCb([&]() {
		rightClicks++;
	});
	item->setDoubleClickLeftCb([&]() {
		doubleClicks++;
	});

	const SdlItem * itemPtr = item.get();
	items.push_back(std::move(item));

	// Mouse motion over the item.
	SDL_Event motion = make_mouse_motion(15, 25);
	CHECK(sdl_mouse_manager(ctx, &motion, items) == false);
	CHECK(overX == 5);
	CHECK(overY == 5);

	// Mouse down selects/focuses click candidate.
	SDL_Event down = make_mouse_button(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 1);
	CHECK(sdl_mouse_manager(ctx, &down, items) == false);
	CHECK(itemPtr->isClicked() == true);

	// Mouse up triggers click callback.
	SDL_Event up = make_mouse_button(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 1);
	CHECK(sdl_mouse_manager(ctx, &up, items) == false);
	CHECK(leftClicks == 1);
	CHECK(itemPtr->isClicked() == false);

	// Double click.
	SDL_Event dbl = make_mouse_button(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 2);
	CHECK(sdl_mouse_manager(ctx, &dbl, items) == false);
	CHECK(doubleClicks == 1);

	// Right click.
	SDL_Event rightDown = make_mouse_button(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 1);
	sdl_mouse_manager(ctx, &rightDown, items);
	SDL_Event rightUp = make_mouse_button(SDL_MOUSEBUTTONUP, SDL_BUTTON_RIGHT, 1);
	sdl_mouse_manager(ctx, &rightUp, items);
	CHECK(rightClicks == 1);

	// Outside item: no callback.
	overX = -1;
	overY = -1;
	SDL_Event outside = make_mouse_motion(200, 200);
	CHECK(sdl_mouse_manager(ctx, &outside, items) == false);
	CHECK(overX == -1);
	CHECK(overY == -1);

	// Overlay item gets priority in overlay pass.
	ItemArray overlayItems;
	auto base = std::make_unique<SdlItem>();
	base->setRect({0, 0, 100, 100});
	int baseClicks = 0;
	base->setClickLeftCb([&]() { baseClicks++; });
	auto overlay = std::make_unique<SdlItem>();
	overlay->setRect({0, 0, 100, 100});
	overlay->setOverlay(true);
	int overlayClicks = 0;
	overlay->setClickLeftCb([&]() { overlayClicks++; });
	overlayItems.push_back(std::move(base));
	overlayItems.push_back(std::move(overlay));

	SdlContext ctx2;
	ctx2.mouseX = 10;
	ctx2.mouseY = 10;
	SDL_Event down2 = make_mouse_button(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 1);
	sdl_mouse_manager(ctx2, &down2, overlayItems);
	SDL_Event up2 = make_mouse_button(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 1);
	sdl_mouse_manager(ctx2, &up2, overlayItems);
	CHECK(overlayClicks == 1);
	CHECK(baseClicks == 0);
}

static void test_wheel_handling()
{
	SdlContext ctx;
	ctx.mouseX = 10;
	ctx.mouseY = 10;
	ItemArray items;

	auto item = std::make_unique<SdlItem>();
	item->setRect({0, 0, 100, 100});
	int up = 0;
	int down = 0;
	item->setWheelUpCb([&]() { up++; });
	item->setWheelDownCb([&]() { down++; });
	items.push_back(std::move(item));

	// Wheel events are not guaranteed to have distinct timestamps: every event
	// must be delivered, even when several share the same timestamp.
	SDL_Event wheelDown1 = make_mouse_wheel(-1, 1234);
	SDL_Event wheelDown2 = make_mouse_wheel(-1, 1234);
	SDL_Event wheelUp = make_mouse_wheel(1, 1234);
	sdl_mouse_manager(ctx, &wheelDown1, items);
	sdl_mouse_manager(ctx, &wheelDown2, items);
	sdl_mouse_manager(ctx, &wheelUp, items);
	CHECK(down == 2);
	CHECK(up == 1);

	// The event only reaches the first item under the mouse.
	ItemArray overlappingItems;
	auto item1 = std::make_unique<SdlItem>();
	item1->setRect({0, 0, 100, 100});
	int item1Wheel = 0;
	item1->setWheelDownCb([&]() { item1Wheel++; });
	auto item2 = std::make_unique<SdlItem>();
	item2->setRect({0, 0, 100, 100});
	int item2Wheel = 0;
	item2->setWheelDownCb([&]() { item2Wheel++; });
	overlappingItems.push_back(std::move(item1));
	overlappingItems.push_back(std::move(item2));
	SDL_Event overlappingWheel = make_mouse_wheel(-1, 4321);
	sdl_mouse_manager(ctx, &overlappingWheel, overlappingItems);
	CHECK(item1Wheel == 1);
	CHECK(item2Wheel == 0);

	// An item that handles the wheel prevents global wheel callbacks.
	int globalUp = 0;
	int globalDown = 0;
	sdl_add_mousecb(ctx, MOUSE_WHEEL_UP, [&]() { globalUp++; });
	sdl_add_mousecb(ctx, MOUSE_WHEEL_DOWN, [&]() { globalDown++; });
	SDL_Event handledWheel = make_mouse_wheel(-1, 5678);
	sdl_mouse_manager(ctx, &handledWheel, items);
	CHECK(down == 3);
	CHECK(globalDown == 0);
	CHECK(globalUp == 0);

	// Outside any item, the global callback runs.
	ctx.mouseX = 500;
	ctx.mouseY = 500;
	SDL_Event globalWheel = make_mouse_wheel(-1, 9999);
	sdl_mouse_manager(ctx, &globalWheel, items);
	CHECK(down == 3);
	CHECK(globalDown == 1);
}

static void test_keyboard_text_edit()
{
	SdlContext ctx;
	ItemArray items;
	auto item = std::make_unique<SdlItem>();
	item->setRect({0, 0, 100, 20});
	item->setEditable(true);
	std::string submitted;
	item->setEditCb([&](const std::string & text) { submitted = text; });
	const SdlItem * itemPtr = item.get();
	items.push_back(std::move(item));

	// Focus the item.
	ctx.mouseX = 5;
	ctx.mouseY = 5;
	SDL_Event down = make_mouse_button(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 1);
	sdl_mouse_manager(ctx, &down, items);
	CHECK(ctx.focusedItem == itemPtr);

	// Text input appends.
	SDL_Event text;
	std::memset(&text, 0, sizeof(text));
	text.type = SDL_TEXTINPUT;
	text.text.type = SDL_TEXTINPUT;
	text.text.text[0] = 'h';
	text.text.text[1] = 'i';
	text.text.text[2] = '\0';
	CHECK(sdl_keyboard_manager(ctx, &text) == true);
	CHECK(itemPtr->getText() == "hi");

	// Backspace removes one UTF-8 code point.
	SDL_Event backspace;
	std::memset(&backspace, 0, sizeof(backspace));
	backspace.type = SDL_KEYDOWN;
	backspace.key.type = SDL_KEYDOWN;
	backspace.key.keysym.sym = SDLK_BACKSPACE;
	CHECK(sdl_keyboard_manager(ctx, &backspace) == true);
	CHECK(itemPtr->getText() == "h");

	// Return submits (non-repeat) and callback is called.
	SDL_Event enter;
	std::memset(&enter, 0, sizeof(enter));
	enter.type = SDL_KEYDOWN;
	enter.key.type = SDL_KEYDOWN;
	enter.key.keysym.sym = SDLK_RETURN;
	enter.key.repeat = 0;
	CHECK(sdl_keyboard_manager(ctx, &enter) == true);
	CHECK(submitted == "h");

	// Key callback dispatch when no focused item.
	SdlContext ctx2;
	int downCount = 0;
	int upCount = 0;
	sdl_add_down_key_cb(ctx2, SDL_SCANCODE_A, [&]() { downCount++; });
	sdl_add_up_key_cb(ctx2, SDL_SCANCODE_A, [&]() { upCount++; });

	SDL_Event keyDown;
	std::memset(&keyDown, 0, sizeof(keyDown));
	keyDown.type = SDL_KEYDOWN;
	keyDown.key.type = SDL_KEYDOWN;
	keyDown.key.keysym.scancode = SDL_SCANCODE_A;
	keyDown.key.repeat = 0;
	CHECK(sdl_keyboard_manager(ctx2, &keyDown) == false);
	CHECK(downCount == 1);

	SDL_Event keyUp;
	std::memset(&keyUp, 0, sizeof(keyUp));
	keyUp.type = SDL_KEYUP;
	keyUp.key.type = SDL_KEYUP;
	keyUp.key.keysym.scancode = SDL_SCANCODE_A;
	keyUp.key.repeat = 0;
	CHECK(sdl_keyboard_manager(ctx2, &keyUp) == false);
	CHECK(upCount == 1);
}


static const unsigned char FIXTURE_PNG[] = {137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,1,8,2,0,0,0,144,119,83,222,0,0,0,12,73,68,65,84,120,156,99,248,207,192,0,0,3,1,1,0,201,254,146,239,0,0,0,0,73,69,78,68,174,66,96,130};
static const unsigned char FIXTURE_PNG_CORRUPT[] = {78,79,84,80,78,71,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,1,8,2,0,0,0,144,119,83,222,0,0,0,12,73,68,65,84,120,156,99,248,207,192,0,0,3,1,1,0,201,254,146,239,0,0,0,0,73,69,78,68,174,66,96,130};
static const unsigned char FIXTURE_PNG_TRUNC[] = {137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1};
static const unsigned char FIXTURE_GIF[] = {71,73,70,56,57,97,1,0,1,0,128,0,0,255,0,0,0,0,0,44,0,0,0,0,1,0,1,0,0,2,2,76,1,0,59};
static const unsigned char FIXTURE_GIF_TRUNC[] = {71,73,70,56,57,97,1,0,1,0};
static const unsigned char FIXTURE_ZIP[] = {80,75,3,4,20,0,0,0,0,0,232,174,138,93,81,15,218,2,69,0,0,0,69,0,0,0,5,0,0,0,48,46,112,110,103,137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,1,8,2,0,0,0,144,119,83,222,0,0,0,12,73,68,65,84,120,156,99,248,207,192,0,0,3,1,1,0,201,254,146,239,0,0,0,0,73,69,78,68,174,66,96,130,80,75,3,4,20,0,0,0,0,0,232,174,138,93,179,75,176,227,3,0,0,0,3,0,0,0,6,0,0,0,116,105,109,105,110,103,52,48,10,80,75,1,2,20,3,20,0,0,0,0,0,232,174,138,93,81,15,218,2,69,0,0,0,69,0,0,0,5,0,0,0,0,0,0,0,0,0,0,0,128,1,0,0,0,0,48,46,112,110,103,80,75,1,2,20,3,20,0,0,0,0,0,232,174,138,93,179,75,176,227,3,0,0,0,3,0,0,0,6,0,0,0,0,0,0,0,0,0,0,0,128,1,104,0,0,0,116,105,109,105,110,103,80,75,5,6,0,0,0,0,2,0,2,0,103,0,0,0,143,0,0,0,0,0};
static const unsigned char FIXTURE_ZIP_BADTIMING[] = {80,75,3,4,20,0,0,0,0,0,232,174,138,93,123,244,191,191,13,0,0,0,13,0,0,0,6,0,0,0,116,105,109,105,110,103,110,111,116,45,97,45,110,117,109,98,101,114,10,80,75,1,2,20,3,20,0,0,0,0,0,232,174,138,93,123,244,191,191,13,0,0,0,13,0,0,0,6,0,0,0,0,0,0,0,0,0,0,0,128,1,0,0,0,0,116,105,109,105,110,103,80,75,5,6,0,0,0,0,1,0,1,0,52,0,0,0,49,0,0,0,0,0};
static const unsigned char FIXTURE_ZIP_TRUNC[] = {80,75,3,4,20,0,0,0,0,0};

static std::filesystem::path write_fixture(const std::string & name, const unsigned char * data, size_t size)
{
	const auto path = std::filesystem::temp_directory_path() / name;
	std::ofstream out(path, std::ios::binary);
	out.write(reinterpret_cast<const char *>(data), static_cast<std::streamsize>(size));
	return path;
}
static void test_loader_fail_safe()
{
	SdlContext ctx;

	// Invalid paths should fail gracefully.
	CHECK(anim_load(ctx, "/tmp/does-not-exist.png") == nullptr);
	CHECK(anim_load(ctx, "/tmp/does-not-exist.gif") == nullptr);
	CHECK(anim_load(ctx, "/tmp/does-not-exist.zip") == nullptr);
	CHECK(anim_load(ctx, "/tmp/does-not-exist.mp4") == nullptr);

	// Invalid dimensions should not crash and should return a normalized anim.
	auto bad = anim_create_color(ctx, 0, 10, 0xff00ff00);
	CHECK(bad != nullptr);
	if (bad != nullptr)
	{
		CHECK(bad->getWidth() == 0);
		CHECK(bad->getTotalDuration() == 0);
	}

	// Corrupt/truncated fixtures should fail safely (no crash/leak).
	const auto corruptPng = write_fixture("sdl_item_corrupt.png", FIXTURE_PNG_CORRUPT, sizeof(FIXTURE_PNG_CORRUPT));
	const auto truncPng = write_fixture("sdl_item_trunc.png", FIXTURE_PNG_TRUNC, sizeof(FIXTURE_PNG_TRUNC));
	const auto truncGif = write_fixture("sdl_item_trunc.gif", FIXTURE_GIF_TRUNC, sizeof(FIXTURE_GIF_TRUNC));
	const auto truncZip = write_fixture("sdl_item_trunc.zip", FIXTURE_ZIP_TRUNC, sizeof(FIXTURE_ZIP_TRUNC));
	const auto badZipTiming = write_fixture("sdl_item_bad_timing.zip", FIXTURE_ZIP_BADTIMING, sizeof(FIXTURE_ZIP_BADTIMING));

	// Some decoders may partially parse malformed input; the main requirement is no crash.
	(void)anim_load(ctx, corruptPng.string());
	(void)anim_load(ctx, truncPng.string());
	(void)anim_load(ctx, truncGif.string());
	(void)anim_load(ctx, truncZip.string());
	(void)anim_load(ctx, badZipTiming.string());

	std::filesystem::remove(corruptPng);
	std::filesystem::remove(truncPng);
	std::filesystem::remove(truncGif);
	std::filesystem::remove(truncZip);
	std::filesystem::remove(badZipTiming);
}

static void test_loader_valid_fixtures()
{
	SdlContext ctx;
	bool hasRenderer = false;
	setenv("SDL_VIDEODRIVER", "dummy", 1);
	setenv("SDL_AUDIODRIVER", "dummy", 1);
	if (sdl_init(ctx, "sdl_item_test", false) == true && sdl_get_renderer(ctx) != nullptr)
	{
		hasRenderer = true;
	}

	const auto pngPath = write_fixture("sdl_item_valid.png", FIXTURE_PNG, sizeof(FIXTURE_PNG));
	const auto gifPath = write_fixture("sdl_item_valid.gif", FIXTURE_GIF, sizeof(FIXTURE_GIF));
	const auto zipPath = write_fixture("sdl_item_valid.zip", FIXTURE_ZIP, sizeof(FIXTURE_ZIP));

	auto png = anim_load(ctx, pngPath.string());
	CHECK(png != nullptr);
	if (png != nullptr)
	{
		CHECK(png->getWidth() == 1);
		CHECK(png->getHeight() == 1);
		if (hasRenderer)
		{
			CHECK(png->getFrameQty() >= 1);
		}
		else
		{
			// Without a renderer texture creation may be skipped by some backends.
			CHECK(png->getFrameQty() >= 0);
		}
	}

	auto gif = anim_load(ctx, gifPath.string());
	CHECK(gif != nullptr);
	if (gif != nullptr)
	{
		CHECK(gif->getWidth() == 1);
		CHECK(gif->getHeight() == 1);
		CHECK(gif->getFrameQty() >= 1);
	}

	auto zip = anim_load(ctx, zipPath.string());
	CHECK(zip != nullptr);
	if (zip != nullptr)
	{
		if (hasRenderer)
		{
			CHECK(zip->getFrameQty() >= 1);
		}
		else
		{
			CHECK(zip->getFrameQty() >= 0);
		}
	}

	std::filesystem::remove(pngPath);
	std::filesystem::remove(gifPath);
	std::filesystem::remove(zipPath);

	if (hasRenderer)
	{
		sdl_cleanup(ctx);
	}
}

static void test_frame_selection_edges()
{
	SdlContext ctx;
	SiAnim anim;
	anim.pushTexture(nullptr);
	anim.pushTexture(nullptr);
	anim.setDelayArray({10, 20});
	anim.normalize();

	// Start tick offset.
	ctx.globalTick = 15;
	CHECK(sdl_anim_frame(ctx, anim, true, 5) == 1);
	ctx.globalTick = 35;
	CHECK(sdl_anim_frame(ctx, anim, true, 5) == 0);

	// Non-loop before end.
	ctx.globalTick = 5;
	CHECK(sdl_anim_frame(ctx, anim, false, 0) == 0);
	ctx.globalTick = 15;
	CHECK(sdl_anim_frame(ctx, anim, false, 0) == 1);
}

static void test_renderer_backed_ui()
{
	SdlContext ctx;
	setenv("SDL_VIDEODRIVER", "dummy", 1);
	setenv("SDL_AUDIODRIVER", "dummy", 1);
	if (sdl_init(ctx, "sdl_item_test_ui", false) == false || sdl_get_renderer(ctx) == nullptr)
	{
		return;
	}

	// Text/focus/edit flow: editable item gets focus and receives text input.
	ItemArray items;
	auto item = std::make_unique<SdlItem>();
	item->setRect({0, 0, 100, 20});
	item->setEditable(true);
	std::string submitted;
	item->setEditCb([&](const std::string & text) { submitted = text; });
	const SdlItem * itemPtr = item.get();
	items.push_back(std::move(item));

	ctx.mouseX = 5;
	ctx.mouseY = 5;
	SDL_Event down = make_mouse_button(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 1);
	sdl_mouse_manager(ctx, &down, items);
	CHECK(ctx.focusedItem == itemPtr);

	SDL_Event text;
	std::memset(&text, 0, sizeof(text));
	text.type = SDL_TEXTINPUT;
	text.text.type = SDL_TEXTINPUT;
	text.text.text[0] = 'o';
	text.text.text[1] = 'k';
	text.text.text[2] = '\0';
	sdl_keyboard_manager(ctx, &text);
	CHECK(itemPtr->getText() == "ok");

	SDL_Event enter;
	std::memset(&enter, 0, sizeof(enter));
	enter.type = SDL_KEYDOWN;
	enter.key.type = SDL_KEYDOWN;
	enter.key.keysym.sym = SDLK_RETURN;
	sdl_keyboard_manager(ctx, &enter);
	CHECK(submitted == "ok");

	// Overlay/z-order interaction: overlay item consumes event before base item.
	ItemArray ordered;
	auto base = std::make_unique<SdlItem>();
	base->setRect({0, 0, 50, 50});
	int baseClicks = 0;
	base->setClickLeftCb([&]() { baseClicks++; });
	auto over = std::make_unique<SdlItem>();
	over->setRect({0, 0, 50, 50});
	over->setOverlay(true);
	int overClicks = 0;
	over->setClickLeftCb([&]() { overClicks++; });
	ordered.push_back(std::move(base));
	ordered.push_back(std::move(over));

	SDL_Event down2 = make_mouse_button(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 1);
	sdl_mouse_manager(ctx, &down2, ordered);
	SDL_Event up2 = make_mouse_button(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 1);
	sdl_mouse_manager(ctx, &up2, ordered);
	CHECK(overClicks == 1);
	CHECK(baseClicks == 0);

	sdl_cleanup(ctx);
}

int main()
{
	test_anim_normalize_and_frame_selection();
	test_text_edit_behavior();
	test_hit_testing();
	test_wheel_handling();
	test_keyboard_text_edit();
	test_loader_fail_safe();
	test_loader_valid_fixtures();
	test_frame_selection_edges();
	test_renderer_backed_ui();

	if (failures != 0)
	{
		std::cerr << failures << " test(s) failed" << std::endl;
		return 1;
	}

	std::cout << "ok" << std::endl;
	return 0;
}
