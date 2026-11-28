#include "game/modes/controllerdeferred.h"

#include "core/debug/diagnostics.h"
#include "game/controller/gamecontrollerinitialization.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

// Deliberately unfinished post-menu boundary. GameController::Initialize leaves
// m_state=0. Its first-menu Update case0 calls only SecondaryManager::BeginStartup.
// The functions below are used after a menu action requests a scene/race, or by
// the battle state machine after its constructor's idle state8 is changed.
// They must never be reported as recovered behavior or promoted to FUNCTION.
// Project scaffolding with no retail counterpart: the address is also appended
// to %TEMP%\lr2-unfinished.log, because the fullscreen game can hide or lose
// the error dialog.
static __declspec(noreturn) void UnfinishedControllerFunction(LegoU32 p_originalAddress)
{
	LegoChar path[MAX_PATH + 32];
	DWORD length = GetTempPath(MAX_PATH, path);
	if (length != 0 && length < MAX_PATH) {
		strcat(path, "lr2-unfinished.log");
		FILE* log = fopen(path, "a");
		if (log != NULL) {
			fprintf(log, "Unfinished post-menu controller function at original VA 0x%08x\n", p_originalAddress);
			// Stack words that point into this executable's code: mostly the
			// return addresses of the callers (stale words can appear too).
			// tools/fork/resolve_stack.py names them from the linker map.
			IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*) GetModuleHandle(NULL);
			IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*) ((LegoU8*) dos + dos->e_lfanew);
			LegoU32 codeStart = (LegoU32) dos + nt->OptionalHeader.BaseOfCode;
			LegoU32 codeEnd = codeStart + nt->OptionalHeader.SizeOfCode;
			MEMORY_BASIC_INFORMATION region;
			LegoU32* word = (LegoU32*) &region;
			if (VirtualQuery(word, &region, sizeof(region)) != 0) {
				LegoU32* end = (LegoU32*) ((LegoU8*) region.BaseAddress + region.RegionSize);
				LegoS32 found = 0;
				fprintf(log, "stack:");
				for (; word < end && found < 48; ++word) {
					if (*word >= codeStart && *word < codeEnd) {
						fprintf(log, " %08x", *word);
						++found;
					}
				}
				fprintf(log, "\n");
			}
			fclose(log);
		}
	}
	ReportFatalError("Unfinished post-menu controller function at original VA 0x%08x", p_originalAddress);
	abort();
}
void __fastcall RunDeferredBattleState(GameObject*, void*, LegoU32)
{
	UnfinishedControllerFunction(0x004060b0);
}

// STUB: LEGORACERS2 0x00406960
void __fastcall FinishSecondaryBattle(void*, void*)
{
	UnfinishedControllerFunction(0x00406960);
}
// STUB: LEGORACERS2 0x00408910
void* __fastcall BuildControllerModeTemplate(GameController*, void*, LegoS32)
{
	UnfinishedControllerFunction(0x00408910);
}
// STUB: LEGORACERS2 0x004091e0
void __fastcall RefreshControllerSelection(GameController*, void*)
{
	UnfinishedControllerFunction(0x004091e0);
}
// STUB: LEGORACERS2 0x00409440
void __fastcall UpdateControllerScene(GameController*, void*)
{
	UnfinishedControllerFunction(0x00409440);
}
// STUB: LEGORACERS2 0x00409550
void __fastcall ResetControllerSelectionWidgets(GameController*, void*)
{
	UnfinishedControllerFunction(0x00409550);
}
// STUB: LEGORACERS2 0x0040b9c0
GameObject* __fastcall ConstructRaceManager(void*, void*, GameObjectTemplate*)
{
	UnfinishedControllerFunction(0x0040b9c0);
}
// STUB: LEGORACERS2 0x0040e8e0
void __fastcall FinishSecondaryRace(void*, void*, LegoU32)
{
	UnfinishedControllerFunction(0x0040e8e0);
}
// STUB: LEGORACERS2 0x0040eb40
void __fastcall FUN_0040eb40(GameObject*, void*)
{
	UnfinishedControllerFunction(0x0040eb40);
}
// STUB: LEGORACERS2 0x00432e40
void* __fastcall ConstructControllerHudManager(void*, void*, GameObjectTemplate*)
{
	UnfinishedControllerFunction(0x00432e40);
}
// STUB: LEGORACERS2 0x004487b0
LegoU32 __cdecl SelectControllerSceneRecord(LegoU32)
{
	UnfinishedControllerFunction(0x004487b0);
}
// STUB: LEGORACERS2 0x0044abd0
void __fastcall SetControllerMenuMode(void*, void*, LegoU32)
{
	UnfinishedControllerFunction(0x0044abd0);
}
// Retail: mov eax, dword ptr [esp + 4] ; mov edx, dword ptr [eax] ; mov dword ptr [ecx + 0x1c4], edx ; mov eax, dword ptr [eax + 4] ; mov dword ptr [ecx + 0x1c8], eax ; ret 4
// FUNCTION: LEGORACERS2 0x0044ace0
void __fastcall FUN_0044ace0(void* p_this, void*, const LegoU32* p_pair)
{
	*(LegoU32*) ((LegoU8*) p_this + 0x1c4) = p_pair[0];
	*(LegoU32*) ((LegoU8*) p_this + 0x1c8) = p_pair[1];
}

// Retail: mov eax, dword ptr [esp + 4] ; mov dword ptr [ecx + 0x1cc], eax ; ret 4
// FUNCTION: LEGORACERS2 0x0044ad00
void __fastcall FUN_0044ad00(void* p_this, void*, LegoS32 p_value)
{
	*(LegoS32*) ((LegoU8*) p_this + 0x1cc) = p_value;
}

// Retail: mov dword ptr [ecx + 0x1cc], 0xffffffff ; ret
// FUNCTION: LEGORACERS2 0x0044ad30
void __fastcall FUN_0044ad30(void* p_this, void*)
{
	*(LegoS32*) ((LegoU8*) p_this + 0x1cc) = -1;
}

// The in-game managers created at 0x00408bf0. Their constructors and tables are
// in effectsmanager.cpp and weaponsmanager.cpp; these are the unrecovered slots.
// Effect systems the effects manager sets up; see effectsystems.cpp.
// Stand-in for every unrecovered slot of the five-slot effect tables.
void __fastcall UnfinishedEffectSystemSlot(void*, void*)
{
	UnfinishedControllerFunction(0x00532a3c);
}
// STUB: LEGORACERS2 0x00470f50
void __fastcall EffectsManagerRemove(GameObject*, void*)
{
	UnfinishedControllerFunction(0x00470f50);
}
// STUB: LEGORACERS2 0x00471080
LegoU32 __fastcall EffectsManagerUpdate(GameObject*, void*, LegoU32)
{
	UnfinishedControllerFunction(0x00471080);
}
// STUB: LEGORACERS2 0x00471100
void __fastcall EffectsManagerDraw(GameObject*, void*)
{
	UnfinishedControllerFunction(0x00471100);
}
// PS2 ExplosionManager::Initialise.
// STUB: LEGORACERS2 0x00473250
void __fastcall InitializeEffectExplosions(void*, void*)
{
	UnfinishedControllerFunction(0x00473250);
}
// PS2 FireWork::Initialise is mapped here, but the call site uses it as the
// constructor of the 0x470-byte object.
// STUB: LEGORACERS2 0x00474330
void* __fastcall ConstructFireWork(void*, void*)
{
	UnfinishedControllerFunction(0x00474330);
}
// Constructor of the 0x4440-byte flame trail system (PS2 EffectFlameTrails).
// STUB: LEGORACERS2 0x00475c90
void* __fastcall ConstructEffectFlameTrails(void*, void*)
{
	UnfinishedControllerFunction(0x00475c90);
}
// STUB: LEGORACERS2 0x00476f30
void __fastcall EffectUnk0x1818Initialize(void*, void*)
{
	UnfinishedControllerFunction(0x00476f30);
}
// Constructor of the 0x298-byte geyser object (PS2 GeyserObject).
// STUB: LEGORACERS2 0x00477550
void* __fastcall ConstructGeyserObject(void*, void*)
{
	UnfinishedControllerFunction(0x00477550);
}
// Retail 0x0048fea0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall WeaponsManagerInitialize(GameObject*, void*)
{
	UnfinishedControllerFunction(0x0048fea0);
}
// Retail 0x0048ff30. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall WeaponsManagerRemove(GameObject*, void*)
{
	UnfinishedControllerFunction(0x0048ff30);
}
// STUB: LEGORACERS2 0x0048ff80
LegoU32 __fastcall WeaponsManagerUpdate(GameObject*, void*, LegoU32)
{
	UnfinishedControllerFunction(0x0048ff80);
}
// Retail 0x0048ffb0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall WeaponsManagerSlot0x3c(GameObject*, void*, LegoU32, LegoU32)
{
	UnfinishedControllerFunction(0x0048ffb0);
}
// Stand-ins for every slot of the two dispatch tables embedded in
// WeaponsManager; they report the retail table address.
void __fastcall UnfinishedWeaponPickupBandSlot(void*, void*)
{
	UnfinishedControllerFunction(0x005341b8);
}
void __fastcall UnfinishedWeaponsManagerPartSlot(void*, void*)
{
	UnfinishedControllerFunction(0x005341a4);
}
// PS2 BonusGameManager::InitialiseObject. Takes the session's selected mode and
// returns the manager stored in GameController +0xbc.
// STUB: LEGORACERS2 0x00496760
GameObject* __cdecl CreateBonusGameManager(LegoS32)
{
	UnfinishedControllerFunction(0x00496760);
}
// STUB: LEGORACERS2 0x0049ae10
void* __fastcall ConstructControllerModeMenu(void*, void*, void*)
{
	UnfinishedControllerFunction(0x0049ae10);
}
// STUB: LEGORACERS2 0x0049b190
void __fastcall AddControllerSceneLabel(void*, void*, const CharBuffer24*, LegoU32)
{
	UnfinishedControllerFunction(0x0049b190);
}
// STUB: LEGORACERS2 0x0049b340
void __fastcall SetControllerSceneProgressRange(void*, void*, LegoFloat, LegoFloat)
{
	UnfinishedControllerFunction(0x0049b340);
}
