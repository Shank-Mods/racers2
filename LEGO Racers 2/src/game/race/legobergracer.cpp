#include "game/race/legobergracer.h"

#include "audio/service/audioservice.h"
#include "game/character/charactervisualbehavior.h"
#include "game/character/characterwalker.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameanimatedobject.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "math/clipplanes.h"
#include "math/quaternion.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisionservice.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/models/modelresource.h"
#include "render/models/modelshadow.h"
#include "scene/animation/foyeranimation.h"
#include "scene/camera/controllercamera.h"
#include "scene/effects/secondaryfxmanager.h"
#include "scene/objects/foyermodelrender.h"

#include <new.h>
#include <string.h>
#include "game/race/legoracer.h"

// LegoBergRacer, the Arctic boss (retail 0x0043dee0-0x0043e9d0). The body's
// action setters 0x0043e500 (9) and 0x0043e5b0 (10) and the walker lifecycle
// bridges 0x0043e9d0 / 0x0043e9e0 live in
// game/character/charactervisualbodylifecycle.cpp.

void __fastcall ConfigureCharacterShadowBounds(ModelShadowData*, void*, ModelBounds*, LegoFloat, LegoFloat);
void __fastcall ResetModelShadowCenter(ModelShadowData* p_shadow, void*);
void __fastcall ApplyFoyerControllerSceneAction(GameObject*, void*, GameObject* p_old, GameObject* p_new); // 4496d0
void __fastcall FUN_0043e500(void* p_this, void*); // m_action = 9
void __fastcall FUN_0043e5b0(void* p_this, void*); // m_action = 10

static void __fastcall InitializeLegoBergRacer(GameObject*, void*);
static LegoU32 __fastcall UpdateLegoBergRacer(GameObject*, void*, LegoFloat);
static void __fastcall RemoveLegoBergRacer(GameObject*, void*);
static void __fastcall EnterLegoBergRacerBody(GameObject*, void*);
static void __fastcall IgnoreLegoBergRacerHit(GameObject*, void*, LegoS32, LegoFloat, const void*);
static void SetLegoBergRacerAction(LegoBergRacer* p_racer, LegoS32 p_action);
static void UpdateLegoBergRacerStanding(LegoBergRacer* p_racer, LegoFloat p_elapsed);
static void UpdateLegoBergRacerWalking(LegoBergRacer* p_racer, LegoFloat p_elapsed);
static void LegoBergRacerSetupFootsteps(LegoBergRacer* p_racer);
static void __fastcall ReleaseLegoBergRacerSounds(LegoBergRacer* p_racer, void*);

// Retail table 0x005313c4: LegoMechRacer's (0x0053175c) apart from the
// set-up, update, removal, entry and hit slots.
// GLOBAL: LEGORACERS2 0x005313c4
static const LegoRacerDispatch g_legoBergRacerDispatch = {
	{&GameObjectBaseDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeLegoBergRacer,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateLegoBergRacer,
	 &RemoveLegoBergRacer,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &LegoRacerProcessMessage,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&GetLegoMechRacerSize,
	&GetLegoRacerPosition,
	&GetLegoRacerOrientation,
	&SetLegoWalkerRacerPosition,
	&SetLegoWalkerRacerOrientation,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOpOneArgument,
	(LegoRacerDispatch::FloatArgument) &UpdateCharacterPassiveAnimation,
	&EnterLegoBergRacerBody,
	(LegoRacerDispatch::OneArgument) &UpdateCharacterPassiveAnimation,
	&SecondaryFxManagerDraw,
	&SetLegoWalkerRacerIgnoreControllerInputs,
	&IgnoreLegoBergRacerHit
};

// The transform slots of the body's physical state (+0x58).
struct WalkerTransformDispatch {
	undefined m_unk0x00[0x14];
	const Vector3*(__fastcall* m_position)(PhysicalLifecycleState*, void*);                // 0x14
	const Matrix3*(__fastcall* m_rotation)(PhysicalLifecycleState*, void*);                // 0x18
	const Quaternion*(__fastcall* m_orientation)(PhysicalLifecycleState*, void*);          // 0x1c
	void(__fastcall* m_setPosition)(PhysicalLifecycleState*, void*, const Vector3*);       // 0x20
	void(__fastcall* m_setOrientation)(PhysicalLifecycleState*, void*, const Quaternion*); // 0x24
};

static inline const WalkerTransformDispatch* BodyTransformDispatch(BossWalkerBody* p_body)
{
	return (const WalkerTransformDispatch*) p_body->m_physical.m_base.m_vtable;
}

template <class T>
static inline T& WalkerField(void* p_body, LegoU32 p_offset)
{
	return *(T*) ((LegoU8*) p_body + p_offset);
}

// SetFoyerAnimationLayerValues takes its floats as raw words.
static LegoU32 FloatWord(LegoFloat p_value)
{
	return *(LegoU32*) &p_value;
}

// The Berg's body template ("BIG BERG RACER"), built by its start-up
// initialiser (staticinitializers.h).
// GLOBAL: LEGORACERS2 0x0056cdb8
static SkinnedModelTemplate g_bergRacerBodyTemplate = SkinnedModelTemplate(
	FoyerModelRenderTemplate(
		GameObjectTemplate(0, CharBuffer24("BIG BERG RACER")),
		PhysicalLifecycleParameters(
			AtomPhysicsParameters(
				Vector3Value(0.0f, 0.0f, 0.0f),
				QuaternionValue(Vector3Value(0.0f, 0.0f, 0.0f), 1.0f),
				0.8f,
				0.1f,
				0
			),
			1000.0f,
			Vector3Value(0.005f, 0.005f, 0.005f)
		),
		"game data\\animation\\theberg\\theberg.md2",
		FALSE
	),
	"game data\\animation\\theberg\\theberg.bsb",
	"game data\\animation\\theberg\\theberg.skn"
);

static inline GameObjectTemplate* GetBergRacerBodyTemplate()
{
	return &g_bergRacerBodyTemplate.m_base;
}

// The Berg's walking body: the walker with the Berg body tables.
// STUB: LEGORACERS2 0x0043e0c0
static BossWalkerBody* ConstructBergWalkerBody(void* p_storage, GameObjectTemplate* p_template)
{
	BossWalkerBody* body = new (p_storage) BossWalkerBody(p_template);
	body->m_vtable = &g_bergWalkerBodyDispatch.m_object;
	body->m_physical.m_base.m_vtable = (const GameLifecycleDispatchView*) &g_bergWalkerBodyLifecycleDispatch;
	return body;
}

extern const LegoFloat g_bergRacerMinimumRunSpeed;

// FUNCTION: LEGORACERS2 0x0043e0e0
LegoBergRacer* __fastcall ConstructLegoBergRacer(LegoBergRacer* p_this, void*, GameObjectTemplate* p_template)
{
#if defined(_MSC_VER)
	((LegoRacer*) p_this)->LegoRacer::LegoRacer((LegoRacerTemplate*) p_template);
#else
	// An explicit constructor call is Microsoft C++; elsewhere the same
	// construction in place.
	new (((LegoRacer*) p_this)) LegoRacer((LegoRacerTemplate*) p_template);
#endif
	p_this->m_vtable = &g_legoBergRacerDispatch.m_base;
	return p_this;
}

// Slot +0x10: as LegoMechRacer's, with the Berg's body, a smaller shadow, the
// racer's controller bits on the body (+0xf4), a cBergAIObject, the RUN_LOOP,
// no shield and no racer link on the body.
// Retail 0x0043e100 (inside the inventory entry at 0x0043e0e0).
static void __fastcall InitializeLegoBergRacer(GameObject* p_object, void*)
{
	LegoBergRacer* racer = (LegoBergRacer*) p_object;
	LegoBool32 created = FALSE;
	if ((racer->m_flags & 0x800000) == 0) {
		created = TRUE;
		void* storage = AllocateHeapMemory(sizeof(BossWalkerBody));
		racer->m_body = storage != NULL ? ConstructBergWalkerBody(storage, GetBergRacerBodyTemplate()) : NULL;
		racer->m_body->m_flags |= 0x400000;
		racer->m_body->m_racer = racer;
		LegoBergRacerSetupFootsteps(racer);
	}

	BossWalkerBody* body = racer->m_body;
	DecompThiscallVoid(&body->m_vtable->m_initialize, (GameObject*) body);
	racer->m_mobile = racer->m_body;
	if (created == TRUE) {
		GameObjectModelBinding* binding = (GameObjectModelBinding*) racer->m_mobile->m_unk0x48;
		ModelResource* model = (ModelResource*) binding->m_model;
		binding->ReleaseCharacterVisualModelBinding(1, (LegoU32) "game data\\common\\effects\\shadow\\mini_shadow.tga", 0);
		ConfigureCharacterShadowBounds((ModelShadowData*) model->m_unk0x28, NULL, model->m_bounds, 0.8f, 1.25f);
		ResetModelShadowCenter((ModelShadowData*) model->m_unk0x28, NULL);
	}
	WalkerField<LegoU32>(racer->m_body, 0xf4) = racer->m_unk0x60;

	racer->m_body->m_flags = (racer->m_body->m_flags & 0xffe0dfff) | 0xc000;
	AttachCollisionProxy(WalkerField<CollisionProxy*>(racer->m_body, 0x60));
	racer->m_aiClassName = CharBuffer24("cBergAIObject");

	FoyerAnimationControllerView* animation = (FoyerAnimationControllerView*) racer->m_body->m_animationChild;
	racer->m_animation = animation;
	animation->m_enabled = 1;
	racer->m_idleTrack = racer->m_animation->FindFoyerAnimationTrack("IDLE_LOOP", 1);
	racer->m_runTrack = racer->m_animation->FindFoyerAnimationTrack("RUN_LOOP", 1);
	racer->m_animation->ApplyFoyerAnimationTrack(racer->m_idleTrack, 0);
	racer->m_animation->ApplyFoyerAnimationTrack(racer->m_runTrack, 1);
	SetFoyerAnimationLayerValues(racer->m_animation, NULL, 0, FloatWord(1.0f), FloatWord(1.0f), 0);
	SetFoyerAnimationLayerValues(racer->m_animation, NULL, 1, FloatWord(1.0f), 0, 0);
	racer->m_runSpeed = g_bergRacerMinimumRunSpeed;
	racer->m_unk0x214.m_x = 0.0f;
	racer->m_unk0x214.m_y = 0.0f;
	racer->m_unk0x214.m_z = 0.0f;
	racer->m_runBlend = 0.0f;
	BindCharacterVisualBodyTemplate(racer->m_body, NULL, NULL, 0);

	InitializeLegoRacer(racer, NULL);
	DecompThiscallVoid(&((const LegoRacerDispatch*) racer->m_vtable)->m_enterCar, (GameObject*) racer);
	SetClipPlanesForFoyerTarget(racer->m_body->m_unk0x48, NULL, 0);
}

// Slot +0x1c: the LegoRacer clean-up, then the body's shadow, the body, its
// sound and the body itself.
// STUB: LEGORACERS2 0x0043e330
static void __fastcall RemoveLegoBergRacer(GameObject* p_object, void*)
{
	LegoBergRacer* racer = (LegoBergRacer*) p_object;
	racer->LegoRacer::Remove();
	((GameObjectModelBinding*) racer->m_mobile->m_unk0x48)->ReleaseCharacterVisualModelBinding(0, 0, 1);
	BossWalkerBody* body = racer->m_body;
	DecompThiscallVoid(&body->m_vtable->m_remove, (GameObject*) body);
	DecompThiscallFunctionVoid(&ReleaseLegoBergRacerSounds, racer);
	body = racer->m_body;
	if (body != NULL) {
		DecompThiscall(&body->m_vtable->m_destroy, (GameObject*) body, (LegoU32) 1);
	}
}

// Slot +0x18: the LegoRacer update, the walk state, then turns the body by
// the steering and moves it (3.5 times as far as the mech), and places the
// racer where the body is.
// STUB: LEGORACERS2 0x0043e370
static LegoU32 __fastcall UpdateLegoBergRacer(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	LegoBergRacer* racer = (LegoBergRacer*) p_object;
	LegoU32 result = ((LegoRacer*) racer)->Update(p_elapsed);
	switch (racer->m_action) {
	case 9:
		UpdateLegoBergRacerStanding(racer, p_elapsed);
		break;
	case 10:
		UpdateLegoBergRacerWalking(racer, p_elapsed);
		break;
	}

	LegoFloat steering = ((const RacerControlData*) ((LegoRacer*) racer)->GetCharacterControllerInput(0))->m_axes[0] *
						 (1.0f / 127.0f);
	LegoFloat turn = 0.0f;
	if (steering > 0.1f) {
		turn = 100.0f;
	}
	else if (steering < -0.1f) {
		turn = -100.0f;
	}
	DecompThiscallFunctionVoid(&TurnCharacterBody, racer->m_body, turn);
	DecompThiscallFunctionVoid(&ApplyCharacterBodyMotion, racer->m_body, 3.5f, 0);

	const LegoRacerDispatch* slots = (const LegoRacerDispatch*) racer->m_vtable;
	BossWalkerBody* body = racer->m_body;
	DecompThiscallVoid(
		&slots->m_setPosition,
		(GameObject*) racer,
		DecompThiscall(&BodyTransformDispatch(body)->m_position, &body->m_physical),
		(LegoU32) 1
	);
	body = racer->m_body;
	DecompThiscallVoid(
		&slots->m_setOrientation,
		(GameObject*) racer,
		DecompThiscall(&BodyTransformDispatch(body)->m_orientation, &body->m_physical),
		(LegoU32) 1
	);
	return result;
}

// Body slot +0x44: the follow camera at 8 units.
// Retail 0x0043e450 (inside the inventory entry at 0x0043e370).
LegoU32 __fastcall UpdateBergWalkerBodyCamera(GameObject* p_body, void*, LegoU32 p_camera, LegoU32 p_input)
{
	LegoRacerProcessNormalRacerCamera(
		((BossWalkerBody*) p_body)->m_racer,
		NULL,
		(GameObject*) p_camera,
		(LegoU32*) p_input,
		8.0f,
		1.0f
	);
	return 1;
}

// Switches m_action to 10 (walking) or else 9 (standing).
// STUB: LEGORACERS2 0x0043e480
static void SetLegoBergRacerAction(LegoBergRacer* p_racer, LegoS32 p_action)
{
	if (p_action == 10) {
		DecompThiscallFunctionVoid(&FUN_0043e5b0, p_racer);
	}
	else {
		DecompThiscallFunctionVoid(&FUN_0043e500, p_racer);
	}
}

// Slot +0x70: the body takes the racer's orientation and becomes the current
// mobile; the Berg stands.
// Retail 0x0043e4a0 (inside the inventory entry at 0x0043e480).
static void __fastcall EnterLegoBergRacerBody(GameObject* p_object, void*)
{
	LegoBergRacer* racer = (LegoBergRacer*) p_object;
	Quaternion orientation =
		*DecompThiscall(&((const LegoRacerDispatch*) racer->m_vtable)->m_orientation, (GameObject*) racer);
	((GameAnimatedObject*) racer->m_body)->UpdateFacing(&orientation.m_x);
	ApplyFoyerControllerSceneAction(racer, NULL, racer->m_mobile, racer->m_body);
	DecompThiscallFunctionVoid(&FUN_0043e500, racer);
}

extern const LegoFloat g_bergRacerRunBlendRate;

// Standing (action 9): as the mech's; the accelerator starts the walk.
// STUB: LEGORACERS2 0x0043e510
static void UpdateLegoBergRacerStanding(LegoBergRacer* p_racer, LegoFloat p_elapsed)
{
	if (LR2_LE_WORD(*((LegoRacer*) p_racer)->GetCharacterControllerInput(0)) & 0x100) {
		SetLegoBergRacerAction(p_racer, 10);
	}
	if (p_racer->m_runBlend > 0.0f) {
		p_racer->m_runBlend -= g_bergRacerRunBlendRate * p_elapsed;
		if (p_racer->m_runBlend < 0.0f) {
			p_racer->m_runBlend = 0.0f;
		}
	}
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, p_racer->m_animation, 0, FloatWord(1.0f), FloatWord(1.0f - p_racer->m_runBlend), 0);
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, p_racer->m_animation, 1, FloatWord(p_racer->m_runSpeed), FloatWord(p_racer->m_runBlend), 0);
}

extern const LegoFloat g_bergRacerMaximumRunSpeed;

extern const LegoFloat g_bergRacerRunAcceleration;

// Walking (action 10): as the mech's, with the run loop's rate between 0.3
// and 1.1 and footsteps above 0.1.
// STUB: LEGORACERS2 0x0043e5c0
static void UpdateLegoBergRacerWalking(LegoBergRacer* p_racer, LegoFloat p_elapsed)
{
	if (p_racer->m_runBlend < 1.0f) {
		p_racer->m_runBlend += g_bergRacerRunBlendRate * p_elapsed;
		if (p_racer->m_runBlend > 1.0f) {
			p_racer->m_runBlend = 1.0f;
		}
		DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, p_racer->m_animation, 0, FloatWord(1.0f), FloatWord(1.0f - p_racer->m_runBlend), 0);
	}

	LegoU32 input = LR2_LE_WORD(*((LegoRacer*) p_racer)->GetCharacterControllerInput(0));
	if ((input & 0x200) != 0) {
		p_racer->m_runSpeed -= g_bergRacerRunAcceleration * 3.0f;
	}
	else if ((input & 0x100) != 0) {
		if (p_racer->m_runSpeed < g_bergRacerMaximumRunSpeed) {
			p_racer->m_runSpeed += g_bergRacerRunAcceleration;
			if (p_racer->m_runSpeed > g_bergRacerMaximumRunSpeed) {
				p_racer->m_runSpeed = g_bergRacerMaximumRunSpeed;
			}
		}
	}
	else {
		p_racer->m_runSpeed -= g_bergRacerRunAcceleration * 0.2f;
	}
	if (p_racer->m_runSpeed < g_bergRacerMinimumRunSpeed) {
		p_racer->m_runSpeed = g_bergRacerMinimumRunSpeed;
		SetLegoBergRacerAction(p_racer, 9);
	}
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, p_racer->m_animation, 1, FloatWord(p_racer->m_runSpeed), FloatWord(p_racer->m_runBlend), 0);
	if (p_racer->m_runSpeed > 0.1f) {
		DecompThiscallFunctionVoid(&UpdateCharacterFootstepAudio, p_racer->m_body, 1);
	}
}

// Slot +0x60 of both walking bosses: turns the body, and with p_updateRacer
// the racer's own orientation (the body's times the mobile tilt).
// Retail 0x0043e710 (inside the inventory entry at 0x0043e5c0).
void __fastcall SetLegoWalkerRacerOrientation(
	GameObject* p_object,
	void*,
	const Quaternion* p_orientation,
	LegoU32 p_updateRacer
)
{
	LegoMechRacer* racer = (LegoMechRacer*) p_object;
	BossWalkerBody* body = racer->m_body;
	DecompThiscallVoid(&BodyTransformDispatch(body)->m_setOrientation, &body->m_physical, p_orientation);
	if (p_updateRacer != 0) {
		body = racer->m_body;
		racer->m_orientation = *DecompThiscall(&BodyTransformDispatch(body)->m_orientation, &body->m_physical);
		racer->m_orientation.MultiplyRight(&racer->m_mobileTilt);
	}
}

// The Berg's footstep sound (retail 0x0056cfd8, a function-local static with
// the guard 0x0056cfb8).
static CharacterFootstepAudioDefinition g_bergFootstepAudio;
static LegoU32 g_bergFootstepAudioInitialized;

// Registers the Berg's "Thud" with the audio service for the body; it plays at
// frames 0 and 15 of the walk.
// PS2 cLegoBergRacer::SetupFootsteps.
// STUB: LEGORACERS2 0x0043e770
static void LegoBergRacerSetupFootsteps(LegoBergRacer* p_racer)
{
	BossWalkerBody* body = p_racer->m_body;
	WalkerField<LegoU32>(body, 0x304) = 1;
	AudioService* audio = GetAudioService(1);
	if ((g_bergFootstepAudioInitialized & 1) == 0) {
		g_bergFootstepAudioInitialized |= 1;
		CharacterFootstepAudioDefinition* definition = &g_bergFootstepAudio;
		definition->m_ownerName = p_racer->m_body->m_first;
		definition->m_name = CharBuffer24("Thud");
		definition->m_path = CharBuffer128("game data\\sounds\\footstep\\grass07.vag");
		definition->m_secondaryName = CharBuffer24("Empty");
		definition->m_gainA = definition->m_gainB = definition->m_maximumGain = 1.0f;
		definition->m_musicFlag = 0;
		definition->m_spatialFlag = definition->m_distanceFlag = 1;
		definition->m_lowFlags = 5;
		definition->m_falloff = 30.0f;
		definition->m_range = 150.0f;
		memset(definition->m_values, 0, sizeof(definition->m_values));
	}
	DecompThiscallVoid(
		&audio->m_vtable->m_addSource,
		audio,
		(const LegoU32*) &g_bergFootstepAudio,
		(LegoU32) p_racer->m_body,
		0
	);
	AudioSourceRecord* thud =
		audio->m_vtable->m_findSource(audio, NULL, (LegoU32) p_racer->m_body, CharBuffer24("Thud").m_data);
	WalkerField<AudioSourceRecord*>(body, 0x30c) = thud;
	WalkerField<LegoU32>(body, 0x308) = 1;
	DecompThiscallVoid(&thud->m_vtable->m_setPlaybackGains, thud, 0.5f, 0.5f);
	thud = WalkerField<AudioSourceRecord*>(body, 0x30c);
	DecompThiscallVoid(&thud->m_vtable->m_setMaximumGain, thud, 1.0f);
	thud = WalkerField<AudioSourceRecord*>(body, 0x30c);
	DecompThiscallVoid(&thud->m_vtable->m_setFlagsHigh, thud, 0x80);
	thud = WalkerField<AudioSourceRecord*>(body, 0x30c);
	DecompThiscallVoid(&thud->m_vtable->m_clearSourceFlag, thud);

	WalkerField<LegoU32>(body, 0x338) = 2;
	CharacterFootstepCue* cues = &WalkerField<CharacterFootstepCue>(body, 0x33c);
	cues[0].m_frame = 0.0f;
	cues[0].m_value = 1.0f;
	cues[0].m_source = 0;
	cues[1].m_frame = 15.0f;
	cues[1].m_value = 1.0f;
	cues[1].m_source = 0;
}

// FUNCTION: LEGORACERS2 0x0043e980
static void __fastcall ReleaseLegoBergRacerSounds(LegoBergRacer* p_racer, void*)
{
	AudioService* audio = GetAudioService(1);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, WalkerField<AudioSourceRecord*>(p_racer->m_body, 0x30c));
}

// Slot +0x80: weapon hits do nothing to the Berg. Retail's slot is the shared
// three-argument leaf 0x004c1d20 (frontend/secondary/secondarymanagerlifecycle.cpp,
// static there).
static void __fastcall IgnoreLegoBergRacerHit(GameObject*, void*, LegoS32, LegoFloat, const void*)
{
}

// Slowest walking pace of the Berg boss.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00531310
extern const LegoFloat g_bergRacerMinimumRunSpeed = 0.3f;

// Fastest walking pace.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00531314
extern const LegoFloat g_bergRacerMaximumRunSpeed = 1.1f;

// Walking pace change per update.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00531318
extern const LegoFloat g_bergRacerRunAcceleration = 0.05f;

// Run animation blend per second.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x0053131c
extern const LegoFloat g_bergRacerRunBlendRate = 1.2f;
