#include "core/debug/profiler.h"

#include "core/application/commandline.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "memory/memoryheap.h"
#include "platform/timing/systemclock.h"
#include "render/fonts/bitmapfont.h"

// The on-screen time bars (PS2 "TimeBar"). Each named range the frame code
// opens with BeginProfileRange and closes with EndProfileRange ("Total Time",
// "Move All Time", "Update All Time", "Update Sound Time", ...) gets one row:
// its name and a bar whose length is the time the range took. The full width
// of the bar area (x 0.05 to 0.95 of the screen) is the configured scale in
// milliseconds (66.67 ms, four frames at 60 Hz); the 16 tick marks along the
// top (y 0.25) mark every frame (16.67 ms), half frame and quarter frame.
// Retail's TimeBar_UserFunc_SetParams always answers "disabled", so none of it
// runs; the fork's "/profiler" option turns it on (see below).

// Fork option, not in retail: "/profiler" on the command line turns the time
// bars on. It is read once, on the first call, so it holds from the very
// first frame (a range must not be ended after the bars were switched on
// half-way through it). Without "/profiler" nothing changes.
static LegoU32 IsTestProfilerEnabled()
{
	static LegoS32 s_enabled = -1;
	if (s_enabled < 0) {
		s_enabled = FUN_004b4a60((LegoChar*) "/profiler") != FALSE ? 1 : 0;
	}
	return s_enabled;
}

// STUB: LEGORACERS2 0x0049adc0
void TimeBar_UserFunc_SetParams(LegoFloat* p_scale, LegoU32* p_enabled, CharBuffer128* p_font)
{
	*p_enabled = IsTestProfilerEnabled(); // retail: 0
	*p_scale = 66.66666412353515625f;   // Original immediate: 0x42855555.
	CharBuffer128 font("game data\\fonts\\print_font.tga");
	*p_font = font;
}

// One row of the time bars (0x34 bytes).
struct ProfileRange {
	ProfileRange() { m_used = 0; }

	CharBuffer24 m_name;          // 0x00
	LegoS32 m_startSeconds;       // 0x18
	LegoS32 m_startMicroseconds;  // 0x1c
	LegoFloat m_length;           // 0x20, bar length in screen units
	LegoU32 m_running;            // 0x24
	LegoU32 m_used;               // 0x28
	GlobalOverlaySprite* m_bar;   // 0x2c
	GlobalOverlayRecord* m_label; // 0x30
};
DECOMP_SIZE_ASSERT(ProfileRange, 0x34);

// Retail 0x007025a0 (guard 0x00702594), built on the first enabled call.
class TimeBarProfiler {
public:
	TimeBarProfiler();
	~TimeBarProfiler() {}

	// The same layout pass opens both BeginProfileRange and EndProfileRange:
	// the tick marks follow the current scale.
	void PlaceTicks(LegoFloat p_scale)
	{
		m_scale = p_scale;
		LegoS32 index;
		LegoFloat position[2];
		LegoFloat size[2];
		for (index = 0; index < 4; index++) {
			position[0] = (0.95f - 0.05f) * (index * 16.666666f / m_scale) + 0.05f;
			position[1] = 0.25f;
			m_frameTicks[index]->SetPosition(position);
			size[0] = 0.01f;
			size[1] = 0.02f;
			m_frameTicks[index]->SetSize(size);
		}
		for (index = 0; index < 4; index++) {
			position[0] = (0.95f - 0.05f) * ((index * 16.666666f + 8.333333f) / m_scale) + 0.05f;
			position[1] = 0.25f;
			m_halfTicks[index]->SetPosition(position);
			size[0] = 0.005f;
			size[1] = 0.02f;
			m_halfTicks[index]->SetSize(size);
		}
		GlobalOverlaySprite** tick = m_quarterTicks;
		for (index = 0; index < 4; index++) {
			LegoFloat frame = index * 16.666666f;
			for (LegoS32 half = 0; half < 2; half++) {
				position[0] = (0.95f - 0.05f) * ((half * 8.333333f + frame + 4.1666665f) / m_scale) + 0.05f;
				position[1] = 0.25f;
				(*tick)->SetPosition(position);
				size[0] = 0.005f;
				size[1] = 0.01f;
				(*tick)->SetSize(size);
				tick++;
			}
		}
	}

	ProfileRange m_ranges[10];              // 0x000
	LegoFloat m_scale;                      // 0x208, milliseconds across the bar area
	BitmapFont* m_font;                     // 0x20c
	GlobalOverlaySprite* m_frameTicks[4];   // 0x210
	GlobalOverlaySprite* m_halfTicks[4];    // 0x220
	GlobalOverlaySprite* m_quarterTicks[8]; // 0x230
	GlobalOverlaySprite* m_spareTicks[4];   // 0x250, created but never placed
};
DECOMP_SIZE_ASSERT(TimeBarProfiler, 0x260);

inline TimeBarProfiler* GetTimeBarProfiler()
{
	static TimeBarProfiler s_profiler;
	return &s_profiler;
}

// STUB: LEGORACERS2 0x004e71c0
void* BeginProfileRange(const CharBuffer24* p_name)
{
	CharBuffer128 font;
	LegoFloat scale;
	LegoU32 enabled;
	TimeBar_UserFunc_SetParams(&scale, &enabled, &font);
	if (enabled == 0) {
		return NULL;
	}
	TimeBarProfiler* profiler = GetTimeBarProfiler();
	profiler->PlaceTicks(scale);
	ProfileRange* range = NULL;
	ProfileRange* entry = profiler->m_ranges;
	for (; entry < profiler->m_ranges + 10; entry++) {
		if (entry->m_used == 0) {
			continue;
		}
		LegoS32 index;
		for (index = 0; index < 24; index++) {
			if (p_name->m_data[index] != entry->m_name.m_data[index]) {
				break;
			}
			if (entry->m_name.m_data[index] == '\0') {
				index = 24;
			}
		}
		if (index >= 24) {
			range = entry;
			break;
		}
	}
	if (range == NULL) {
		// A new name takes the first free row. With all ten rows in use
		// retail goes on with a NULL row and crashes.
		for (LegoS32 free = 0; free < 10; free++) {
			if (profiler->m_ranges[free].m_used == 0) {
				range = &profiler->m_ranges[free];
				range->m_used = 1;
				range->m_name = *p_name;
				break;
			}
		}
	}
	if (range->m_label != NULL) {
		range->m_label->InitializeNarrowText(range->m_name.m_data, 0, 0.0f);
	}
	SystemClock* clock = GetSystemClock();
	DecompThiscallVoid(&clock->m_vtable->m_queryTime, clock, &range->m_startSeconds, &range->m_startMicroseconds);
	range->m_running = 1;
	return range;
}

// Creates the ten rows (name text and bar) and the 20 tick sprites, and loads
// the configured font at a small print size.
// STUB: LEGORACERS2 0x004e74c0
TimeBarProfiler::TimeBarProfiler()
{
	CharBuffer128 fontName;
	LegoFloat scale;
	LegoU32 enabled;
	TimeBar_UserFunc_SetParams(&scale, &enabled, &fontName);
	BitmapFont* font = (BitmapFont*) AllocateHeapMemory(sizeof(BitmapFont));
	if (font != NULL) {
		font->Load(0x62, fontName.m_data, NULL, 0x2e, 0);
	}
	m_font = font;
	font->m_scaleX = 0.00046875f; // 0x39f5c290
	font->m_scaleY = 0.000625f;   // 0x3a23d70b

	// The sprite description: a pale blue, almost transparent quad.
	LegoU32 spriteParameters[21];
	spriteParameters[0] = 0;
	spriteParameters[1] = 0;
	spriteParameters[2] = 0;
	spriteParameters[3] = 0;
	spriteParameters[4] = 0;
	spriteParameters[5] = 0;
	spriteParameters[6] = 0x3f800000;
	spriteParameters[7] = 0x3f800000;
	spriteParameters[10] = 0x10ff8080;
	spriteParameters[11] = 0xffffffff;
	spriteParameters[16] = 0;
	spriteParameters[17] = 2;
	spriteParameters[18] = 0;
	spriteParameters[19] = 0;
	spriteParameters[20] = 0;

	// The text description: the print font, white.
	LegoU32 recordParameters[13];
	recordParameters[0] = (LegoU32) m_font;
	recordParameters[1] = 0xffffffff;
	recordParameters[4] = 0;
	recordParameters[5] = 0;
	recordParameters[6] = 0x3f800000;
	recordParameters[7] = 0x3f800000;
	recordParameters[8] = 0;
	recordParameters[9] = 0;
	recordParameters[10] = 0x3f800000;
	recordParameters[11] = 0;
	recordParameters[12] = 0;

	// Rows from y 0.3 down, 0.07 apart; the name sits just above its bar.
	LegoFloat left = 0.05f;
	LegoFloat y = 0.25f + 0.05f;
	LegoFloat position[2];
	LegoFloat size[2];
	ProfileRange* range = m_ranges;
	for (LegoS32 row = 10; row != 0; row--) {
		range->m_bar = g_globalOverlayManager.AllocateSprite(spriteParameters);
		range->m_bar->SetVisible(0);
		position[0] = 0.05f;
		position[1] = y;
		range->m_bar->SetPosition(position);
		size[0] = 0.0f;
		size[1] = 0.07f * 0.5f;
		range->m_bar->SetSize(size);
		LegoFloat textY = y - 0.07f * 0.5f;
		*(LegoFloat*) &recordParameters[2] = left;
		*(LegoFloat*) &recordParameters[3] = textY;
		range->m_label = g_globalOverlayManager.AllocateRecord(recordParameters, -1);
		range++;
		y += 0.07f;
	}

	GlobalOverlaySprite** tick = m_frameTicks;
	for (LegoS32 count = 20; count != 0; count--) {
		*tick = g_globalOverlayManager.AllocateSprite(spriteParameters);
		(*tick)->SetVisible(1);
		position[0] = 0.0f;
		position[1] = 0.25f;
		(*tick)->SetPosition(position);
		size[0] = 0.01f;
		size[1] = 0.01f;
		(*tick)->SetSize(size);
		tick++;
	}
}

// STUB: LEGORACERS2 0x004e77f0
void EndProfileRange(void* p_range)
{
	CharBuffer128 font;
	LegoFloat scale;
	LegoU32 enabled;
	TimeBar_UserFunc_SetParams(&scale, &enabled, &font);
	if (enabled == 0) {
		return;
	}
	TimeBarProfiler* profiler = GetTimeBarProfiler();
	profiler->PlaceTicks(scale);
	LegoS32 seconds;
	LegoS32 microseconds;
	SystemClock* clock = GetSystemClock();
	DecompThiscallVoid(&clock->m_vtable->m_queryTime, clock, &seconds, &microseconds);
	// No NULL check, as retail: the range must come from BeginProfileRange.
	ProfileRange* range = (ProfileRange*) p_range;
	LegoS32 elapsed = (seconds - range->m_startSeconds) * 1000000 - range->m_startMicroseconds + microseconds;
	range->m_length = elapsed / (profiler->m_scale * 1000.0f);
	range->m_running = 0;
	range->m_length = (0.95f - 0.05f) * range->m_length;
	LegoFloat size[2];
	size[0] = range->m_length;
	size[1] = 0.07f * 0.5f;
	range->m_bar->SetSize(size);
	range->m_bar->SetVisible(1);
}
