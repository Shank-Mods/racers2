#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "decomp.h"
#include "game/character/charactervisual.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "render/models/modelresource.h"
#include "render/models/modelshadow.h"
#include "scene/animation/foyeranimationcontroller.h"
#include "scene/effects/effectsmanager.h"
#include "scene/effects/effectsystems.h"
#include "scene/objects/foyertemplateinstance.h"

#include <new.h>
#include <string.h>

// A stomping animated mech of the Mars and Dino tracks ("cLegoStomperMech";
// PS2 LegoStomperMech): a skeleton model object (cSkeleton) that plays its
// animation and, at set frames of each loop, plays a sound and optionally
// shakes nearby cameras. The kind of mech comes from the start of the
// object's name: BLUE (the blue mech, six events), HOPPER (four), BEAST,
// TREX and STEG (two each). Any other name gives a mech with no events.

void __fastcall ConfigureCharacterShadowBounds(ModelShadowData*, void*, ModelBounds*, LegoFloat, LegoFloat);
void __fastcall ReleaseCharacterVisualModelBinding(GameObjectModelBinding*, void*, LegoU32, LegoU32, LegoU32);
void __fastcall ResetModelShadowCenter(ModelShadowData* p_shadow, void*);

// One timed event of the animation loop.
struct LegoStomperEvent {
	LegoFloat m_shake;          // 0x00, camera shake strength; 0 for none
	AudioSourceRecord* m_sound; // 0x04
	LegoFloat m_frame;          // 0x08, animation frame (30 per second)
};
DECOMP_SIZE_ASSERT(LegoStomperEvent, 0x0c);

struct LegoStomperMech : FoyerTemplateInstance {
	LegoStomperMech(GameObjectTemplate* p_template);

	LegoS32 m_kind;                     // 0x2a4, 1 BLUE, 2 HOPPER, 3 BEAST, 4 TREX, 5 STEG; set up by the setup
	LegoS32 m_eventCount;               // 0x2a8
	LegoS32 m_eventIndex;               // 0x2ac, the next event
	LegoU32 m_unk0x2b0;                 // 0x2b0, cleared by the constructor only
	LegoStomperEvent m_events[6];       // 0x2b4
	undefined m_unk0x2fc[0x314 - 0x2fc];
	LegoU32 m_waitForLoop;              // 0x314, all events played; wait for the animation to restart
	LegoFloat m_lastEventFrame;         // 0x318, the frame of the last event
};
DECOMP_SIZE_ASSERT(LegoStomperMech, 0x31c);
DECOMP_STATIC_ASSERT(offsetof(LegoStomperMech, m_kind) == 0x2a4);
DECOMP_STATIC_ASSERT(offsetof(LegoStomperMech, m_events) == 0x2b4);
DECOMP_STATIC_ASSERT(offsetof(LegoStomperMech, m_waitForLoop) == 0x314);

static void __fastcall InitializeLegoStomperMech(GameObject* p_object, void*);
static LegoU32 __fastcall UpdateLegoStomperMech(GameObject* p_object, void*, LegoFloat p_step);
static void __fastcall RemoveLegoStomperMech(GameObject* p_object, void*);
static LegoU32 __fastcall GetLegoStomperMechObjectSize(GameObject*, void*);

// Retail table 0x0053423c: the skeleton's table (0x00536550) with this
// class's setup, update, shutdown and size.
static const FoyerTemplateInstanceDispatch g_legoStomperMechDispatch = {
	{&DestroyCharacterVisualHead,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeLegoStomperMech,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateLegoStomperMech,
	 &RemoveLegoStomperMech,
	 &IntegrateFoyerTemplateMotion,
	 &ApplyFoyerTemplateForces,
	 &GameObjectBaseNoOp,
	 &UpdateFoyerTemplateAttachment,
	 &DrawFoyerModelRenderObject,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GetFoyerTemplateObjectCategory,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 (GameObjectDispatchView::Update) &UpdateFoyerModelRenderRegion},
	&GetLegoStomperMechObjectSize
};

// The sound records, each filled once (with the first mech's name as owner)
// by the setup. Retail keeps them as function statics with these guard bits.
// GLOBAL: LEGORACERS2 0x00577bb8
static LegoU32 g_legoStomperSoundsReady;
// GLOBAL: LEGORACERS2 0x00577630
static LegoU32 g_legoStomperSoundsReady2;
// GLOBAL: LEGORACERS2 0x00577518
static AudioSourceTemplate g_legoStomperBlueThud;
// GLOBAL: LEGORACERS2 0x00577ce0
static AudioSourceTemplate g_legoStomperBluePiston;
// GLOBAL: LEGORACERS2 0x00577638
static AudioSourceTemplate g_legoStomperBlueSwivel;
// GLOBAL: LEGORACERS2 0x005771a8
static AudioSourceTemplate g_legoStomperBlueThud2;
// GLOBAL: LEGORACERS2 0x00577988
static AudioSourceTemplate g_legoStomperBluePiston2;
// GLOBAL: LEGORACERS2 0x00577f28
static AudioSourceTemplate g_legoStomperBlueSwivel2;
// GLOBAL: LEGORACERS2 0x005773f8
static AudioSourceTemplate g_legoStomperHopperLift;
// GLOBAL: LEGORACERS2 0x00577868
static AudioSourceTemplate g_legoStomperHopperThud;
// GLOBAL: LEGORACERS2 0x00577bc0
static AudioSourceTemplate g_legoStomperHopperLift2;
// GLOBAL: LEGORACERS2 0x005772c0
static AudioSourceTemplate g_legoStomperHopperThud2;
// GLOBAL: LEGORACERS2 0x00577750
static AudioSourceTemplate g_legoStomperBeastHop;
// GLOBAL: LEGORACERS2 0x00577090
static AudioSourceTemplate g_legoStomperBeastThud;
// GLOBAL: LEGORACERS2 0x00577aa0
static AudioSourceTemplate g_legoStomperTrexFoot;
// GLOBAL: LEGORACERS2 0x00577e10
static AudioSourceTemplate g_legoStomperStegFoot;

static const LegoChar c_legoStomperFootPath[] = "game data\\sounds\\mars\\bluemech\\foot.vag";
static const LegoChar c_legoStomperPressurePath[] = "game data\\sounds\\mars\\bluemech\\pressure.vag";
static const LegoChar c_legoStomperTurnerPath[] = "game data\\sounds\\mars\\bluemech\\turner.vag";
static const LegoChar c_legoStomperLegPath[] = "game data\\sounds\\mars\\scorleg.vag";

// Fills one sound record the first time its guard bit is clear. Retail
// writes this out in line for each record.
static void PrepareLegoStomperSound(
	AudioSourceTemplate* p_sound,
	LegoU32* p_guard,
	LegoU32 p_bit,
	GameObject* p_owner,
	const LegoChar* p_name,
	const LegoChar* p_path
)
{
	if ((*p_guard & p_bit) != 0) {
		return;
	}
	*p_guard |= p_bit;
	*p_sound = MakeAudioSourceTemplate(p_owner->m_first, CharBuffer24(p_name), CharBuffer128(p_path));
}

static void AddLegoStomperSound(AudioService* p_audio, AudioSourceTemplate* p_sound, GameObject* p_owner)
{
	DecompThiscallVoid(&p_audio->m_vtable->m_addSource, p_audio, (const LegoU32*) p_sound, (LegoU32) p_owner, 0);
}

static AudioSourceRecord* FindLegoStomperSound(AudioService* p_audio, GameObject* p_owner, const LegoChar* p_name)
{
	CharBuffer24 name(p_name);
	return DecompThiscall(&p_audio->m_vtable->m_findSource, p_audio, (LegoU32) p_owner, (LPCSTR) name.m_data);
}

static void SetLegoStomperEvent(LegoStomperEvent* p_event, LegoFloat p_shake, AudioSourceRecord* p_sound, LegoFloat p_frame)
{
	p_event->m_shake = p_shake;
	p_event->m_sound = p_sound;
	p_event->m_frame = p_frame;
}

// Retail 0x00491a60 is the constructor (the PS2 symbol suggestion
// "InitialiseObject" belongs to the setup at 0x00491ab0). The physical
// lifecycle table it installs, 0x005341ec, has the same entries as the
// skeleton's (0x00536500), which is used here.
// STUB: LEGORACERS2 0x00491a60
LegoStomperMech::LegoStomperMech(GameObjectTemplate* p_template) : FoyerTemplateInstance(p_template)
{
	m_vtable = &g_legoStomperMechDispatch.m_object;
	m_eventCount = 0;
	m_eventIndex = 0;
	m_unk0x2b0 = 0;
	m_waitForLoop = 0;
	*(LegoU32*) &m_lastEventFrame = 0;
	m_physical.m_base.m_vtable = (const GameLifecycleDispatchView*) &g_foyerTemplateLifecycleDispatch;
}

// Retail 0x00491aa0 (size slot +0x50; inside the inventory entry at 0x00491a60).
static LegoU32 __fastcall GetLegoStomperMechObjectSize(GameObject*, void*)
{
	return 0x31c;
}

// The mech kind from the start of the (upper-cased) object name.
static LegoS32 GetLegoStomperKind(const LegoChar* p_name)
{
	if (p_name[0] == 'B') {
		if (p_name[1] == 'L') {
			if (p_name[2] == 'U' && p_name[3] == 'E') {
				return 1;
			}
			return 0;
		}
		if (p_name[1] == 'E' && p_name[2] == 'A' && p_name[3] == 'S' && p_name[4] == 'T') {
			return 3;
		}
		return 0;
	}
	if (p_name[0] == 'H') {
		if (p_name[1] == 'O' && p_name[2] == 'P' && p_name[3] == 'P' && p_name[4] == 'E' && p_name[5] == 'R') {
			return 2;
		}
		return 0;
	}
	if (p_name[0] == 'T') {
		if (p_name[1] == 'R' && p_name[2] == 'E' && p_name[3] == 'X') {
			return 4;
		}
		return 0;
	}
	if (p_name[0] == 'S' && p_name[1] == 'T' && p_name[2] == 'E' && p_name[3] == 'G') {
		return 5;
	}
	return 0;
}

// PS2 LegoStomperMech::InitialiseObject. Picks the kind from the name,
// registers its sounds and event table, sets the skeleton up and gives the
// model the small round shadow.
// Retail 0x00491ab0 (slot +0x10; inside the inventory entry at 0x00491a60).
static void __fastcall InitializeLegoStomperMech(GameObject* p_object, void*)
{
	LegoStomperMech* mech = (LegoStomperMech*) p_object;
	LegoBool32 created = FALSE;
	if ((mech->m_flags & 0x800000) == 0) {
		created = TRUE;
		AudioService* audio = GetAudioService(1);
		LegoChar name[0x80];
		strcpy(name, mech->m_first.m_data);
		_strupr(name);
		mech->m_kind = GetLegoStomperKind(name);
		switch (mech->m_kind) {
		case 1: {
			mech->m_eventCount = 6;
			PrepareLegoStomperSound(&g_legoStomperBlueThud, &g_legoStomperSoundsReady, 1, mech, "Thud", c_legoStomperFootPath);
			PrepareLegoStomperSound(
				&g_legoStomperBluePiston,
				&g_legoStomperSoundsReady,
				2,
				mech,
				"Piston",
				c_legoStomperPressurePath
			);
			PrepareLegoStomperSound(
				&g_legoStomperBlueSwivel,
				&g_legoStomperSoundsReady,
				4,
				mech,
				"Swivel",
				c_legoStomperTurnerPath
			);
			PrepareLegoStomperSound(&g_legoStomperBlueThud2, &g_legoStomperSoundsReady, 8, mech, "Thud2", c_legoStomperFootPath);
			PrepareLegoStomperSound(
				&g_legoStomperBluePiston2,
				&g_legoStomperSoundsReady,
				0x10,
				mech,
				"Piston2",
				c_legoStomperPressurePath
			);
			PrepareLegoStomperSound(
				&g_legoStomperBlueSwivel2,
				&g_legoStomperSoundsReady,
				0x20,
				mech,
				"Swivel2",
				c_legoStomperTurnerPath
			);
			AddLegoStomperSound(audio, &g_legoStomperBlueThud, mech);
			AddLegoStomperSound(audio, &g_legoStomperBluePiston, mech);
			AddLegoStomperSound(audio, &g_legoStomperBlueSwivel, mech);
			AddLegoStomperSound(audio, &g_legoStomperBlueThud2, mech);
			AddLegoStomperSound(audio, &g_legoStomperBluePiston2, mech);
			AddLegoStomperSound(audio, &g_legoStomperBlueSwivel2, mech);
			AudioSourceRecord* thud = FindLegoStomperSound(audio, mech, "Thud");
			AudioSourceRecord* piston = FindLegoStomperSound(audio, mech, "Piston");
			AudioSourceRecord* swivel = FindLegoStomperSound(audio, mech, "Swivel");
			AudioSourceRecord* thud2 = FindLegoStomperSound(audio, mech, "Thud2");
			AudioSourceRecord* piston2 = FindLegoStomperSound(audio, mech, "Piston2");
			AudioSourceRecord* swivel2 = FindLegoStomperSound(audio, mech, "Swivel2");
			SetLegoStomperEvent(&mech->m_events[0], 8.0f, thud, 0.0f);
			SetLegoStomperEvent(&mech->m_events[1], 0.0f, piston, 2.0f);
			SetLegoStomperEvent(&mech->m_events[2], 0.0f, swivel, 5.0f);
			SetLegoStomperEvent(&mech->m_events[3], 8.0f, thud2, 15.0f);
			SetLegoStomperEvent(&mech->m_events[4], 0.0f, piston2, 17.0f);
			SetLegoStomperEvent(&mech->m_events[5], 0.0f, swivel2, 20.0f);
			break;
		}
		case 2: {
			mech->m_eventCount = 4;
			PrepareLegoStomperSound(
				&g_legoStomperHopperLift,
				&g_legoStomperSoundsReady,
				0x40,
				mech,
				"BLift",
				c_legoStomperLegPath
			);
			PrepareLegoStomperSound(
				&g_legoStomperHopperThud,
				&g_legoStomperSoundsReady,
				0x80,
				mech,
				"BThud",
				c_legoStomperFootPath
			);
			PrepareLegoStomperSound(
				&g_legoStomperHopperLift2,
				&g_legoStomperSoundsReady2,
				1,
				mech,
				"BLift2",
				c_legoStomperLegPath
			);
			PrepareLegoStomperSound(
				&g_legoStomperHopperThud2,
				&g_legoStomperSoundsReady2,
				2,
				mech,
				"BThud2",
				c_legoStomperFootPath
			);
			AddLegoStomperSound(audio, &g_legoStomperHopperLift, mech);
			AddLegoStomperSound(audio, &g_legoStomperHopperThud, mech);
			AddLegoStomperSound(audio, &g_legoStomperHopperLift2, mech);
			AddLegoStomperSound(audio, &g_legoStomperHopperThud2, mech);
			AudioSourceRecord* lift = FindLegoStomperSound(audio, mech, "BLift");
			AudioSourceRecord* thud = FindLegoStomperSound(audio, mech, "BThud");
			AudioSourceRecord* lift2 = FindLegoStomperSound(audio, mech, "BLift2");
			AudioSourceRecord* thud2 = FindLegoStomperSound(audio, mech, "BThud2");
			SetLegoStomperEvent(&mech->m_events[0], 0.0f, lift, 1.0f);
			SetLegoStomperEvent(&mech->m_events[1], 10.0f, thud, 40.0f);
			SetLegoStomperEvent(&mech->m_events[2], 0.0f, lift2, 51.0f);
			SetLegoStomperEvent(&mech->m_events[3], 10.0f, thud2, 90.0f);
			break;
		}
		case 3: {
			mech->m_eventCount = 2;
			PrepareLegoStomperSound(
				&g_legoStomperBeastHop,
				&g_legoStomperSoundsReady2,
				4,
				mech,
				"FHop",
				"game data\\sounds\\mars\\froghop.vag"
			);
			PrepareLegoStomperSound(
				&g_legoStomperBeastThud,
				&g_legoStomperSoundsReady2,
				8,
				mech,
				"FThud",
				"game data\\sounds\\mars\\frogfoot.vag"
			);
			AddLegoStomperSound(audio, &g_legoStomperBeastHop, mech);
			AddLegoStomperSound(audio, &g_legoStomperBeastThud, mech);
			AudioSourceRecord* hop = FindLegoStomperSound(audio, mech, "FHop");
			AudioSourceRecord* thud = FindLegoStomperSound(audio, mech, "FThud");
			SetLegoStomperEvent(&mech->m_events[0], 0.0f, hop, 16.0f);
			SetLegoStomperEvent(&mech->m_events[1], 4.0f, thud, 30.0f);
			break;
		}
		case 4: {
			mech->m_eventCount = 2;
			PrepareLegoStomperSound(
				&g_legoStomperTrexFoot,
				&g_legoStomperSoundsReady2,
				0x10,
				mech,
				"Foot",
				c_legoStomperFootPath
			);
			AddLegoStomperSound(audio, &g_legoStomperTrexFoot, mech);
			AudioSourceRecord* foot = FindLegoStomperSound(audio, mech, "Foot");
			SetLegoStomperEvent(&mech->m_events[0], 5.0f, foot, 3.0f);
			SetLegoStomperEvent(&mech->m_events[1], 5.0f, foot, 17.0f);
			break;
		}
		case 5: {
			mech->m_eventCount = 2;
			PrepareLegoStomperSound(
				&g_legoStomperStegFoot,
				&g_legoStomperSoundsReady2,
				0x20,
				mech,
				"Foot",
				c_legoStomperFootPath
			);
			AddLegoStomperSound(audio, &g_legoStomperStegFoot, mech);
			AudioSourceRecord* foot = FindLegoStomperSound(audio, mech, "Foot");
			SetLegoStomperEvent(&mech->m_events[0], 6.0f, foot, 0.0f);
			SetLegoStomperEvent(&mech->m_events[1], 6.0f, foot, 30.0f);
			break;
		}
		default:
			mech->m_eventCount = 0;
			break;
		}
	}
	mech->FoyerTemplateInstance::Initialize();
	if (created == TRUE) {
		GameObjectModelBinding* binding = (GameObjectModelBinding*) mech->m_unk0x48;
		ModelResource* model = (ModelResource*) binding->m_model;
		ReleaseCharacterVisualModelBinding(
			binding,
			NULL,
			1,
			(LegoU32) "game data\\common\\effects\\shadow\\mini_shadow.tga",
			0
		);
		ConfigureCharacterShadowBounds((ModelShadowData*) model->m_unk0x28, NULL, model->m_bounds, 1.5f, 1.25f);
		ResetModelShadowCenter((ModelShadowData*) model->m_unk0x28, NULL);
	}
}

// PS2 LegoStomperMech::ShutDownObject.
// STUB: LEGORACERS2 0x00493240
static void __fastcall RemoveLegoStomperMech(GameObject* p_object, void*)
{
	LegoStomperMech* mech = (LegoStomperMech*) p_object;
	ReleaseCharacterVisualModelBinding((GameObjectModelBinding*) mech->m_unk0x48, NULL, 0, 0, 1);
	mech->FoyerTemplateInstance::Remove();
}

// Runs the skeleton's update, then plays the next event once the animation
// reaches its frame. After the last event of a loop it waits until the
// animation frame drops below that event's frame (the loop restarted).
// Shakes are local (kind 3): 0.2 seconds within 45 units of the mech.
// STUB: LEGORACERS2 0x00493260
static LegoU32 __fastcall UpdateLegoStomperMech(GameObject* p_object, void*, LegoFloat p_step)
{
	LegoStomperMech* mech = (LegoStomperMech*) p_object;
	LegoU32 result = UpdateFoyerTemplateInstance(mech, NULL, p_step);
	if (mech->m_kind == 0) {
		return result;
	}
	FoyerAnimationPlayer* player = ((FoyerAnimationController*) mech->m_animationChild)->m_players[0];
	LegoFloat phase = player->m_pose.m_phase;
	LegoFloat rate = player->m_track != NULL ? player->m_track->m_frameRate : 30.0f;
	LegoFloat frame = 30.0f / rate * phase;
	if (mech->m_waitForLoop != 0 && frame < mech->m_lastEventFrame) {
		mech->m_waitForLoop = 0;
	}
	// Retail also converts the frame to an integer here and never uses it.
	LegoStomperEvent* event = &mech->m_events[mech->m_eventIndex];
	if (!(frame < event->m_frame) && mech->m_waitForLoop == 0) {
		Vector3 position = *mech->m_physical.GetTransformDispatch()->m_position(&mech->m_physical, NULL);
		mech->m_eventIndex++;
		if (mech->m_eventIndex >= mech->m_eventCount) {
			mech->m_eventIndex = 0;
			mech->m_waitForLoop = 1;
			mech->m_lastEventFrame = frame;
		}
		AudioSourceRecord* sound = event->m_sound;
		if (sound != NULL) {
			DecompThiscallVoid(&sound->m_vtable->m_resetPlaybackState, sound);
		}
		LegoFloat shake = event->m_shake;
		if (shake != 0.0f) {
			EffectsManager* effects = (EffectsManager*) g_gameController.m_effectsManager;
			AddEffectCameraShake(effects->m_unk0x68, NULL, 3, &position, 0.2f, 45.0f, shake, 0);
		}
	}
	return 1;
}

static const LegoChar* __fastcall GetLegoStomperMechFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004933f0 (factory slot +0x04; inside the inventory entry at 0x004933d0).
static GameObject* __fastcall ConstructLegoStomperMech(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(LegoStomperMech));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) LegoStomperMech(p_template);
}

// Retail table 0x00534290.
static const GameObjectFactoryDispatch g_legoStomperMechFactoryDispatch = {
	&GetLegoStomperMechFactoryClassName,
	&ConstructLegoStomperMech,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct LegoStomperMechFactoryRegistration : GameObjectFactoryEntry {
	LegoStomperMechFactoryRegistration() : GameObjectFactoryEntry("cLegoStomperMech")
	{
		m_vtable = &g_legoStomperMechFactoryDispatch;
	}
};

// Registered by the static initializer at 0x004933d0.
// GLOBAL: LEGORACERS2 0x005773d8
static LegoStomperMechFactoryRegistration g_legoStomperMechFactoryRegistration;

// Clears the shadow's projected centre. Only the stomper calls it; it sits
// with the model shadow code in retail.
// FUNCTION: LEGORACERS2 0x004c7700
void __fastcall ResetModelShadowCenter(ModelShadowData* p_shadow, void*)
{
	Vector3 zero;
	zero.m_x = 0.0f;
	zero.m_y = 0.0f;
	zero.m_z = 0.0f;
	p_shadow->m_center = zero;
}
