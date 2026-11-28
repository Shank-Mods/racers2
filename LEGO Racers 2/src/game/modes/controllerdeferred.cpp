#include "game/modes/controllerdeferred.h"

#include "core/debug/diagnostics.h"
#include "game/controller/gamecontrollerinitialization.h"
#include "render/core/renderer.h"
#include "render/draw/rendererdrawpacketview.h"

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
// Per-frame update of the 0x684-byte effect at EffectsManager +0x68; takes the
// update argument.
// STUB: LEGORACERS2 0x0046fb50
void __fastcall UpdateEffectUnk0x684(void*, void*, LegoU32)
{
	UnfinishedControllerFunction(0x0046fb50);
}
// Effect systems the effects manager sets up; see effectsystems.cpp.
// Stand-in for every unrecovered slot of the five-slot effect tables.
void __fastcall UnfinishedEffectSystemSlot(void*, void*)
{
	UnfinishedControllerFunction(0x00532a3c);
}
// Explosion elements and the boulder model object; see effectexplosions.cpp.
// Stand-in for every unrecovered slot of the six-slot explosion element tables.
void __fastcall UnfinishedExplosionElementSlot(void*, void*)
{
	UnfinishedControllerFunction(0x00532db0);
}
// Boulder model object slots +0x30 and +0x34 (table 0x00532e48). The addresses
// are missing from the function inventory.
void __fastcall DrawExplosionBoulderObject(GameObject*, void*)
{
	UnfinishedControllerFunction(0x00472d60);
}
void __fastcall ExplosionBoulderObjectSlot0x34(GameObject*, void*, LegoU32)
{
	UnfinishedControllerFunction(0x00472e20);
}
// Boulder physical-state slot +0x3c (table 0x00532df8).
// STUB: LEGORACERS2 0x00473ae0
void __cdecl ExplosionBoulderLifecycleSlot0x3c()
{
	UnfinishedControllerFunction(0x00473ae0);
}
// Weapon class of 0x4f0 bytes (four objects).
// STUB: LEGORACERS2 0x00481910
GameObject* __fastcall ConstructWeapon0x4f0(void*, void*, GameObjectTemplate*)
{
	UnfinishedControllerFunction(0x00481910);
}

// Corkscrew weapon, 0x5bc bytes (two objects).
// STUB: LEGORACERS2 0x00483a50
GameObject* __fastcall ConstructWeaponCorkscrew(void*, void*, GameObjectTemplate*)
{
	UnfinishedControllerFunction(0x00483a50);
}

// Weapon class of 0x9f8 bytes (eight objects).
// STUB: LEGORACERS2 0x00485c90
GameObject* __fastcall ConstructWeapon0x9f8(void*, void*, GameObjectTemplate*)
{
	UnfinishedControllerFunction(0x00485c90);
}

// Weapon class of 0x45a8 bytes (two objects).
// STUB: LEGORACERS2 0x00486b90
GameObject* __fastcall ConstructWeapon0x45a8(void*, void*, GameObjectTemplate*)
{
	UnfinishedControllerFunction(0x00486b90);
}

// Weapon class of 0x220 bytes (eight objects).
// STUB: LEGORACERS2 0x00488970
GameObject* __fastcall ConstructWeapon0x220(void*, void*, GameObjectTemplate*)
{
	UnfinishedControllerFunction(0x00488970);
}

// PS2 WeaponShockwave, 0x6bc bytes (two objects).
// STUB: LEGORACERS2 0x00489ae0
GameObject* __fastcall ConstructWeaponShockwave(void*, void*, GameObjectTemplate*)
{
	UnfinishedControllerFunction(0x00489ae0);
}

// PS2 WeaponSlizer, 0x2cb8 bytes (eight objects).
// STUB: LEGORACERS2 0x0048b850
GameObject* __fastcall ConstructWeaponSlizer(void*, void*, GameObjectTemplate*)
{
	UnfinishedControllerFunction(0x0048b850);
}

// Weapon class of 0x1b0 bytes (four objects).
// STUB: LEGORACERS2 0x0048db50
GameObject* __fastcall ConstructWeapon0x1b0(void*, void*, GameObjectTemplate*)
{
	UnfinishedControllerFunction(0x0048db50);
}

// Weapon class of 0x258 bytes (four objects).
// STUB: LEGORACERS2 0x0048e4f0
GameObject* __fastcall ConstructWeapon0x258(void*, void*, GameObjectTemplate*)
{
	UnfinishedControllerFunction(0x0048e4f0);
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

// Renderer routine that builds the weapon pickup shell's draw packet.
// STUB: LEGORACERS2 0x004be8d0
void __fastcall BuildRendererShellPacket(
	DisplayRenderer*,
	void*,
	RendererDrawPacketView**,
	LegoS32,
	LegoS32,
	LegoS32,
	LegoFloat,
	LegoFloat
)
{
	UnfinishedControllerFunction(0x004be8d0);
}
