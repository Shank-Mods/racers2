#include "game/race/legomechracer.h"

#include "audio/service/audioservice.h"
#include "frontend/foyer/foyercachemodeltemplate.h"
#include "game/character/charactervisualbehavior.h"
#include "game/character/characterwalker.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameanimatedobject.h"
#include "game/objects/gameeventnames.h"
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
#include "scene/scripts/foyerscenecontrolleractions.h"

#include <new.h>
#include <string.h>
#include "game/race/legoracer.h"

// LegoMechRacer, the Mars boss (retail 0x00445ec0-0x00447180). The body's
// action setters 0x00446410 (6) and 0x004464c0 (7) live in
// game/character/charactervisualbodylifecycle.cpp.

void __fastcall ConfigureCharacterShadowBounds(ModelShadowData*, void*, ModelBounds*, LegoFloat, LegoFloat);
void __fastcall ResetModelShadowCenter(ModelShadowData* p_shadow, void*);
void __fastcall ApplyFoyerControllerSceneAction(GameObject*, void*, GameObject* p_old, GameObject* p_new); // 4496d0
void __fastcall FUN_00446410(void* p_this, void*); // m_action = 6
void __fastcall LegoMechRacerInitModeRunning(void* p_this, void*); // m_action = 7

static void __fastcall InitializeLegoMechRacer(GameObject*, void*);
static LegoU32 __fastcall UpdateLegoMechRacer(GameObject*, void*, LegoFloat);
static void __fastcall RemoveLegoMechRacer(GameObject*, void*);
static void __fastcall EnterLegoMechRacerBody(GameObject*, void*);
static void __fastcall HitLegoMechRacer(GameObject*, void*, LegoS32, LegoFloat, const void*);

// Retail table 0x0053175c. Slots +0x6c and +0x74 are the folded one-argument
// leaf 0x004ef550 and +0x78 the bare `ret` 0x00479030.
// GLOBAL: LEGORACERS2 0x0053175c
static const LegoRacerDispatch g_legoMechRacerDispatch = {
	{&GameObjectBaseDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeLegoMechRacer,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateLegoMechRacer,
	 &RemoveLegoMechRacer,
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
	&EnterLegoMechRacerBody,
	(LegoRacerDispatch::OneArgument) &UpdateCharacterPassiveAnimation,
	&SecondaryFxManagerDraw,
	&SetLegoWalkerRacerIgnoreControllerInputs,
	&HitLegoMechRacer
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

static inline PhysicalLifecycleState* BodyTransform(BossWalkerBody* p_body)
{
	return &p_body->m_physical;
}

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

static inline LegoBool32 IsWalkerMessage(LegoU32 p_name, const CharBuffer24* p_message)
{
	return strncmp((const LegoChar*) p_name, p_message->m_data, sizeof(CharBuffer24)) == 0;
}

static void SetLegoMechRacerAction(LegoMechRacer* p_racer, LegoS32 p_action);
static void UpdateLegoMechRacerStanding(LegoMechRacer* p_racer, LegoFloat p_elapsed);
static void UpdateLegoMechRacerWalking(LegoMechRacer* p_racer, LegoFloat p_elapsed);
static void LoadLegoMechRacerSounds(LegoMechRacer* p_racer);
static void ReleaseLegoMechRacerSounds(LegoMechRacer* p_racer);

// The mech's walking body: the walker with the boss body tables.
// STUB: LEGORACERS2 0x00445ec0
static BossWalkerBody* ConstructMechWalkerBody(void* p_storage, GameObjectTemplate* p_template)
{
	BossWalkerBody* body = new (p_storage) BossWalkerBody(p_template);
	body->m_vtable = &g_mechWalkerBodyDispatch.m_object;
	body->m_physical.m_base.m_vtable = (const GameLifecycleDispatchView*) &g_mechWalkerBodyLifecycleDispatch;
	return body;
}

extern const LegoFloat g_mechRacerMinimumRunSpeed;

// FUNCTION: LEGORACERS2 0x00445ef0
LegoMechRacer* LegoMechRacer::ConstructLegoMechRacer(GameObjectTemplate* p_template)
{
#if defined(_MSC_VER)
	this->LegoRacer::LegoRacer((LegoRacerTemplate*) p_template);
#else
	// An explicit constructor call is Microsoft C++; elsewhere the same
	// construction in place.
	new (((LegoRacer*) this)) LegoRacer((LegoRacerTemplate*) p_template);
#endif
	m_vtable = &g_legoMechRacerDispatch.m_base;
	return this;
}

// Retail 0x00445f30 (slot +0x50; inside the inventory entry at 0x00445ef0).
LegoU32 __fastcall GetLegoMechRacerSize(GameObject*, void*)
{
	return sizeof(LegoMechRacer);
}

// Slot +0x10. On the first set-up builds the walking body (with the mech's
// model) and its sounds; sets the body up as the racer's mobile with a mini
// shadow, asks for a cMechAIObject, starts the idle and run loops, runs the
// LegoRacer set-up and steps into the body.
// Retail 0x00445f40 (inside the inventory entry at 0x00445ef0).
static void __fastcall InitializeLegoMechRacer(GameObject* p_object, void*)
{
	LegoMechRacer* racer = (LegoMechRacer*) p_object;
	LegoBool32 created = FALSE;
	if ((racer->m_flags & 0x800000) == 0) {
		created = TRUE;
		void* storage = AllocateHeapMemory(sizeof(BossWalkerBody));
		racer->m_body = storage != NULL ? ConstructMechWalkerBody(storage, GetMechRacerBodyTemplate()) : NULL;
		racer->m_body->m_flags |= 0x400000;
		racer->m_body->m_racer = racer;
		LoadLegoMechRacerSounds(racer);
	}

	BossWalkerBody* body = racer->m_body;
	DecompThiscallVoid(&body->m_vtable->m_initialize, (GameObject*) body);
	racer->m_mobile = racer->m_body;
	if (created == TRUE) {
		GameObjectModelBinding* binding = (GameObjectModelBinding*) racer->m_mobile->m_unk0x48;
		ModelResource* model = (ModelResource*) binding->m_model;
		binding->ReleaseCharacterVisualModelBinding(1, (LegoU32) "game data\\common\\effects\\shadow\\mini_shadow.tga", 0);
		ConfigureCharacterShadowBounds((ModelShadowData*) model->m_unk0x28, NULL, model->m_bounds, 1.5f, 1.25f);
		ResetModelShadowCenter((ModelShadowData*) model->m_unk0x28, NULL);
	}

	racer->m_body->m_flags = (racer->m_body->m_flags & 0xffe0dfff) | 0xc000;
	AttachCollisionProxy(WalkerField<CollisionProxy*>(racer->m_body, 0x60));
	racer->m_aiClassName = CharBuffer24("cMechAIObject");

	FoyerAnimationControllerView* animation = (FoyerAnimationControllerView*) racer->m_body->m_animationChild;
	racer->m_animation = animation;
	animation->m_enabled = 1;
	racer->m_idleTrack = racer->m_animation->FindFoyerAnimationTrack("IDLE_LOOP", 1);
	racer->m_runTrack = racer->m_animation->FindFoyerAnimationTrack("SUPERRUN_LOOP", 1);
	racer->m_animation->ApplyFoyerAnimationTrack(racer->m_idleTrack, 0);
	racer->m_animation->ApplyFoyerAnimationTrack(racer->m_runTrack, 1);
	SetFoyerAnimationLayerValues(racer->m_animation, NULL, 0, FloatWord(1.0f), FloatWord(1.0f), 0);
	SetFoyerAnimationLayerValues(racer->m_animation, NULL, 1, FloatWord(1.0f), 0, 0);
	racer->m_runSpeed = g_mechRacerMinimumRunSpeed;
	racer->m_unk0x214.m_x = 0.0f;
	racer->m_unk0x214.m_y = 0.0f;
	racer->m_unk0x214.m_z = 0.0f;
	racer->m_runBlend = 0.0f;
	BindCharacterVisualBodyTemplate(racer->m_body, NULL, racer, 1);

	InitializeLegoRacer(racer, NULL);
	if (racer->CanUseShield() == 1) {
		g_gameController.RegisterCharacterVisualBindingAssociation(racer->m_body->m_unk0x48, 0.0f);
	}
	SetClipPlanesForFoyerTarget(racer->m_body->m_unk0x48, NULL, 0);
	DecompThiscallVoid(&((const LegoRacerDispatch*) racer->m_vtable)->m_enterCar, (GameObject*) racer);
}

// Slot +0x1c: the LegoRacer clean-up, then the body's shadow, the body, its
// sounds and the body itself.
// STUB: LEGORACERS2 0x00446180
static void __fastcall RemoveLegoMechRacer(GameObject* p_object, void*)
{
	LegoMechRacer* racer = (LegoMechRacer*) p_object;
	if (racer->CanUseShield() == 1) {
		g_gameController.UnregisterCharacterVisualBindingAssociation(racer->m_body->m_unk0x48);
	}
	racer->LegoRacer::Remove();
	((GameObjectModelBinding*) racer->m_mobile->m_unk0x48)->ReleaseCharacterVisualModelBinding(0, 0, 1);
	BossWalkerBody* body = racer->m_body;
	DecompThiscallVoid(&body->m_vtable->m_remove, (GameObject*) body);
	ReleaseLegoMechRacerSounds(racer);
	body = racer->m_body;
	if (body != NULL) {
		DecompThiscall(&body->m_vtable->m_destroy, (GameObject*) body, (LegoU32) 1);
	}
}

// Slot +0x18: the LegoRacer update, the shield overlay on the body, the walk
// state, then turns the body by the steering (100 either way past a tenth of
// the axis) and moves it.
// STUB: LEGORACERS2 0x004461e0
static LegoU32 __fastcall UpdateLegoMechRacer(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	LegoMechRacer* racer = (LegoMechRacer*) p_object;
	LegoU32 result = ((LegoRacer*) racer)->Update(p_elapsed);
	if (racer->CanUseShield() == 1) {
		GameObjectModelBinding* binding = (GameObjectModelBinding*) racer->m_body->m_unk0x48;
		binding->m_boundMinimumX = (LegoS16) racer->m_overlayMaterial;
		if (binding->m_boundMinimumX == -1 && binding->m_boundMinimumY == -1) {
			binding->m_flags &= ~0x10;
		}
		else {
			binding->m_flags |= 0x10;
		}
		((GameObjectModelBinding*) racer->m_body->m_unk0x48)->UpdateCharacterVisualBindingTransform((const LegoS32*) &racer->m_overlay);
		((GameObjectModelBinding*) racer->m_body->m_unk0x48)->m_flags |= 0x20;
		if (racer->m_shieldDuration > 0.0f) {
			g_gameController.SetCharacterVisualBindingAssociationValue(racer->m_body->m_unk0x48, racer->m_shieldAlpha);
		}
	}

	switch (racer->m_action) {
	case 6:
		UpdateLegoMechRacerStanding(racer, p_elapsed);
		break;
	case 7:
		UpdateLegoMechRacerWalking(racer, p_elapsed);
		break;
	case 8:
		// Retail calls the empty one-argument leaf 0x004ef550 here.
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
	TurnCharacterBody(racer->m_body, NULL, turn);
	ApplyCharacterBodyMotion(racer->m_body, NULL, 1.0f, 0);
	return result;
}

// Body slot +0x44: the follow camera at 20 units.
// Retail 0x00446350 (inside the inventory entry at 0x004461e0).
LegoU32 __fastcall UpdateMechWalkerBodyCamera(GameObject* p_body, void*, LegoU32 p_camera, LegoU32 p_input)
{
	LegoRacerProcessNormalRacerCamera(
		((BossWalkerBody*) p_body)->m_racer,
		NULL,
		(GameObject*) p_camera,
		(LegoU32*) p_input,
		20.0f,
		1.0f
	);
	return 1;
}

// Switches m_action to 6 (standing), 7 (walking) or 8.
// STUB: LEGORACERS2 0x00446380
static void SetLegoMechRacerAction(LegoMechRacer* p_racer, LegoS32 p_action)
{
	switch (p_action) {
	case 6:
		DecompThiscallFunctionVoid(&FUN_00446410, p_racer);
		break;
	case 7:
		DecompThiscallFunctionVoid(&LegoMechRacerInitModeRunning, p_racer);
		break;
	case 8:
		p_racer->SetAction8();
		break;
	}
}


// Slot +0x70: the body takes the racer's orientation and becomes the current
// mobile; the mech stands.
// Retail 0x004463b0 (inside the inventory entry at 0x00446380).
static void __fastcall EnterLegoMechRacerBody(GameObject* p_object, void*)
{
	LegoMechRacer* racer = (LegoMechRacer*) p_object;
	Quaternion orientation =
		*DecompThiscall(&((const LegoRacerDispatch*) racer->m_vtable)->m_orientation, (GameObject*) racer);
	((GameAnimatedObject*) racer->m_body)->UpdateFacing(&orientation.m_x);
	ApplyFoyerControllerSceneAction(racer, NULL, racer->m_mobile, racer->m_body);
	DecompThiscallFunctionVoid(&FUN_00446410, racer);
}

extern const LegoFloat g_mechRacerRunBlendRate;

// Standing (action 6): the accelerator starts the walk; the run loop fades
// out at 1.2 a second.
// STUB: LEGORACERS2 0x00446420
static void UpdateLegoMechRacerStanding(LegoMechRacer* p_racer, LegoFloat p_elapsed)
{
	if (LR2_LE_WORD(*((LegoRacer*) p_racer)->GetCharacterControllerInput(0)) & 0x100) {
		SetLegoMechRacerAction(p_racer, 7);
	}
	if (p_racer->m_runBlend > 0.0f) {
		p_racer->m_runBlend -= g_mechRacerRunBlendRate * p_elapsed;
		if (p_racer->m_runBlend < 0.0f) {
			p_racer->m_runBlend = 0.0f;
		}
	}
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, p_racer->m_animation, 0, FloatWord(1.0f), FloatWord(1.0f - p_racer->m_runBlend), 0);
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, p_racer->m_animation, 1, FloatWord(p_racer->m_runSpeed), FloatWord(p_racer->m_runBlend), 0);
}

extern const LegoFloat g_mechRacerMaximumRunSpeed;

extern const LegoFloat g_mechRacerRunAcceleration;

// Walking (action 7): the run loop fades in at 1.2 a second; the accelerator
// raises its rate by 0.05 a frame up to 1.3, the brake lowers it by 0.15 and
// coasting by 0.01. Below 0.6 the mech stands again. Footsteps while moving.
// STUB: LEGORACERS2 0x004464d0
static void UpdateLegoMechRacerWalking(LegoMechRacer* p_racer, LegoFloat p_elapsed)
{
	if (p_racer->m_runBlend < 1.0f) {
		p_racer->m_runBlend += g_mechRacerRunBlendRate * p_elapsed;
		if (p_racer->m_runBlend > 1.0f) {
			p_racer->m_runBlend = 1.0f;
		}
		DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, p_racer->m_animation, 0, FloatWord(1.0f), FloatWord(1.0f - p_racer->m_runBlend), 0);
	}

	LegoU32 input = LR2_LE_WORD(*((LegoRacer*) p_racer)->GetCharacterControllerInput(0));
	if ((input & 0x200) != 0) {
		p_racer->m_runSpeed -= g_mechRacerRunAcceleration * 3.0f;
	}
	else if ((input & 0x100) != 0) {
		if (p_racer->m_runSpeed < g_mechRacerMaximumRunSpeed) {
			p_racer->m_runSpeed += g_mechRacerRunAcceleration;
			if (p_racer->m_runSpeed > g_mechRacerMaximumRunSpeed) {
				p_racer->m_runSpeed = g_mechRacerMaximumRunSpeed;
			}
		}
	}
	else {
		p_racer->m_runSpeed -= g_mechRacerRunAcceleration * 0.2f;
	}
	if (p_racer->m_runSpeed < g_mechRacerMinimumRunSpeed) {
		p_racer->m_runSpeed = g_mechRacerMinimumRunSpeed;
		SetLegoMechRacerAction(p_racer, 6);
	}
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, p_racer->m_animation, 1, FloatWord(p_racer->m_runSpeed), FloatWord(p_racer->m_runBlend), 0);
	if (p_racer->m_runSpeed > 0.0f) {
		DecompThiscallFunctionVoid(&UpdateCharacterFootstepAudio, p_racer->m_body, 1);
	}
}

// m_action = 8.
// FUNCTION: LEGORACERS2 0x00446620
void LegoMechRacer::SetAction8()
{
	m_action = 8;
}

// Slot +0x7c.
// Retail 0x00446630 (inside the inventory entry at 0x00446620).
void __fastcall SetLegoWalkerRacerIgnoreControllerInputs(GameObject* p_object, void*, LegoU32 p_ignore)
{
	SetFoyerControllerActive(p_object, NULL, p_ignore);
}

// Slot +0x5c: places the body, and with p_updateRacer the racer's own
// position (the body's plus the mobile offset).
// Retail 0x00446640 (inside the inventory entry at 0x00446620).
void __fastcall SetLegoWalkerRacerPosition(
	GameObject* p_object,
	void*,
	const Vector3* p_position,
	LegoU32 p_updateRacer
)
{
	LegoMechRacer* racer = (LegoMechRacer*) p_object;
	DecompThiscallVoid(&BodyTransformDispatch(racer->m_body)->m_setPosition, BodyTransform(racer->m_body), p_position);
	if (p_updateRacer != 0) {
		racer->m_position =
			*DecompThiscall(&BodyTransformDispatch(racer->m_body)->m_position, BodyTransform(racer->m_body));
		racer->m_position.m_x += racer->m_mobileOffset.m_x;
		racer->m_position.m_y += racer->m_mobileOffset.m_y;
		racer->m_position.m_z += racer->m_mobileOffset.m_z;
	}
}

// Slot +0x80: any weapon hit raises a five second shield.
// Retail 0x004466b0 (inside the inventory entry at 0x00446620).
static void __fastcall HitLegoMechRacer(GameObject* p_object, void*, LegoS32, LegoFloat, const void*)
{
	((LegoRacer*) p_object)->ActivateShield(5.0f);
}

// Body slot +0x3c: the weapon events the body receives become hits on its
// racer (when that is the mech, type 2): a corkscrew (kind 4, 255), a slizer
// (kind 5, which is also told to stop) and a bloodhound (kind 3, 170).
// Retail 0x004466c0 (inside the inventory entry at 0x00446620).
void __fastcall HandleMechWalkerBodyEvent(GameObject* p_body, void*, LegoU32 p_name, LegoU32 p_value)
{
	LegoRacer* racer = WalkerField<LegoRacer*>(p_body, 0x2a4);
	if (racer == NULL || racer->m_type != 2) {
		return;
	}
	if (IsWalkerMessage(p_name, &g_hitByCorkScrewEventName)) {
		DecompThiscallVoid(&((const LegoRacerDispatch*) racer->m_vtable)->m_hit, (GameObject*) racer, 4, 255.0f, (const void*) NULL);
	}
	if (IsWalkerMessage(p_name, &g_hitBySlizerEventName)) {
		racer = WalkerField<LegoRacer*>(p_body, 0x2a4);
		DecompThiscallVoid(&((const LegoRacerDispatch*) racer->m_vtable)->m_hit, (GameObject*) racer, 5, 0.0f, (const void*) NULL);
		GameObject* slizer = (GameObject*) p_value;
		typedef void(__fastcall * SlizerStop)(GameObject*, void*);
		DecompThiscallVoid((const SlizerStop*) ((const LegoU8*) slizer->m_vtable + 0x60), slizer);
	}
	if (IsWalkerMessage(p_name, &g_hitByBloodhoundEventName)) {
		racer = WalkerField<LegoRacer*>(p_body, 0x2a4);
		DecompThiscallVoid(&((const LegoRacerDispatch*) racer->m_vtable)->m_hit, (GameObject*) racer, 3, 170.0f, (const void*) NULL);
	}
}

// The mech's six footstep sounds (retail 0x0056e920, 0x0056e6c8, 0x0056e498,
// 0x0056ea38, 0x0056e5b0, 0x0056e7e8; function-local statics with the guard
// 0x0056e918).
static CharacterFootstepAudioDefinition g_mechFootstepAudio[6];
static LegoU32 g_mechFootstepAudioInitialized;

static const LegoChar* const g_mechFootstepNames[6] = {"Thud", "Piston", "Swivel", "Thud2", "Piston2", "Swivel2"};
static const LegoChar* const g_mechFootstepPaths[6] = {
	"game data\\sounds\\mars\\bluemech\\foot.vag",
	"game data\\sounds\\mars\\bluemech\\pressure.vag",
	"game data\\sounds\\mars\\bluemech\\turner.vag",
	"game data\\sounds\\mars\\bluemech\\foot.vag",
	"game data\\sounds\\mars\\bluemech\\pressure.vag",
	"game data\\sounds\\mars\\bluemech\\turner.vag"
};

// The cues: at frames 0, 2, 5, 15, 17 and 20 of the walk the sounds play in
// turn (the thuds at value 8).
static const CharacterFootstepCue g_mechFootstepCues[6] = {
	{0.0f, 8.0f, 0},
	{2.0f, 0.0f, 1},
	{5.0f, 0.0f, 2},
	{15.0f, 8.0f, 3},
	{17.0f, 0.0f, 4},
	{20.0f, 0.0f, 5}
};

// Registers the six walk sounds with the audio service for the body and sets
// up the body's footstep cues.
// STUB: LEGORACERS2 0x00446790
static void LoadLegoMechRacerSounds(LegoMechRacer* p_racer)
{
	BossWalkerBody* body = p_racer->m_body;
	WalkerField<LegoU32>(body, 0x304) = 1;
	AudioService* audio = GetAudioService(1);
	LegoS32 index;
	for (index = 0; index < 6; index++) {
		if ((g_mechFootstepAudioInitialized & (1 << index)) == 0) {
			g_mechFootstepAudioInitialized |= 1 << index;
			CharacterFootstepAudioDefinition* definition = &g_mechFootstepAudio[index];
			definition->m_ownerName = p_racer->m_body->m_first;
			definition->m_name = CharBuffer24(g_mechFootstepNames[index]);
			definition->m_path = CharBuffer128(g_mechFootstepPaths[index]);
			definition->m_secondaryName = CharBuffer24("Empty");
			definition->m_gainA = definition->m_gainB = definition->m_maximumGain = 1.0f;
			definition->m_musicFlag = 0;
			definition->m_spatialFlag = definition->m_distanceFlag = 1;
			definition->m_lowFlags = 5;
			definition->m_falloff = 30.0f;
			definition->m_range = 150.0f;
			memset(definition->m_values, 0, sizeof(definition->m_values));
		}
	}
	for (index = 0; index < 6; index++) {
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &g_mechFootstepAudio[index], (LegoU32) p_racer->m_body, 0);
	}
	AudioSourceRecord** sources = &WalkerField<AudioSourceRecord*>(body, 0x30c);
	for (index = 0; index < 6; index++) {
		sources[index] =
			DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_racer->m_body, CharBuffer24(g_mechFootstepNames[index]).m_data);
	}
	WalkerField<LegoU32>(body, 0x308) = 6;
	AudioSourceRecord** source = sources;
	for (index = 6; index != 0; index--) {
		DecompThiscallVoid(&(*source)->m_vtable->m_setPlaybackGains, *source, 0.5f, 0.5f);
		DecompThiscallVoid(&(*source)->m_vtable->m_setMaximumGain, *source, 1.0f);
		DecompThiscallVoid(&(*source)->m_vtable->m_setFlagsHigh, *source, 0x80);
		DecompThiscallVoid(&(*source)->m_vtable->m_clearSourceFlag, *source);
		source++;
	}
	WalkerField<LegoU32>(body, 0x338) = 6;
	CharacterFootstepCue* cues = &WalkerField<CharacterFootstepCue>(body, 0x33c);
	for (index = 0; index < 6; index++) {
		cues[index] = g_mechFootstepCues[index];
	}
}

// Releases the six walk sounds, last first.
// STUB: LEGORACERS2 0x00447120
static void ReleaseLegoMechRacerSounds(LegoMechRacer* p_racer)
{
	AudioService* audio = GetAudioService(1);
	AudioSourceRecord** sources = &WalkerField<AudioSourceRecord*>(p_racer->m_body, 0x30c);
	for (LegoS32 index = 5; index >= 0; index--) {
		DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, sources[index]);
	}
}

// Slowest walking pace of the Mech boss.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x005316a8
extern const LegoFloat g_mechRacerMinimumRunSpeed = 0.6f;

// Fastest walking pace.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x005316ac
extern const LegoFloat g_mechRacerMaximumRunSpeed = 1.3f;

// Walking pace change per update.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x005316b0
extern const LegoFloat g_mechRacerRunAcceleration = 0.05f;

// Run animation blend per second.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x005316b4
extern const LegoFloat g_mechRacerRunBlendRate = 1.2f;
