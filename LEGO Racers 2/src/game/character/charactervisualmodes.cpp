#include "frontend/preview/secondarycarselector.h"
#include "frontend/secondary/secondarymanager.h"
#include "game/character/charactervisualbehavior.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameanimatedobject.h"
#include "game/race/legoracer.h"
#include "game/session/gamecontrollersession.h"
#include "game/state/gamerandom.h"
#include "math/matrix3.h"
#include "physics/collision/collisionservice.h"
#include "physics/dynamics/physicallifecycle.h"
#include "scene/animation/foyeranimation.h"
#include "scene/camera/controllercamera.h"

template <class T>
static T& CharacterField(void* p_object, LegoU32 p_offset)
{
	return *(T*) ((LegoU8*) p_object + p_offset);
}

static LegoU32 CharacterFloatBits(LegoFloat p_value)
{
	return *(LegoU32*) &p_value;
}

static inline FoyerAnimationControllerView* CharacterAnimation(CharacterVisual* p_visual)
{
	return ((GameAnimatedObject*) p_visual->m_body)->m_animation;
}

inline static PhysicalLifecycleState* CharacterTransform(GameObject* p_object)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
}

// Retail's other in-line form: the table read through the transform.
inline static void SetTransformPosition(PhysicalLifecycleState* p_transform, const Vector3* p_position)
{
	p_transform->GetTransformDispatch()->m_setPosition(p_transform, NULL, p_position);
}

// These take the transform as `this` first and read its table through the
// object again (the same pointer), as retail's in-line copies do.
static inline void SetCharacterPosition(GameObject* p_object, const Vector3* p_position)
{
	PhysicalLifecycleState* transform = CharacterTransform(p_object);
	DecompThiscallVoid(&CharacterTransform(p_object)->GetTransformDispatch()->m_setPosition, transform, p_position);
}

static inline void SetCharacterOrientation(GameObject* p_object, const Quaternion* p_orientation)
{
	PhysicalLifecycleState* transform = CharacterTransform(p_object);
	typedef void(__fastcall * SetOrientation)(PhysicalLifecycleState*, void*, const Quaternion*);
	const SetOrientation* dispatch = (const SetOrientation*) CharacterTransform(p_object)->m_base.m_vtable;
	DecompThiscallVoid(&dispatch[9], transform, p_orientation);
}

static inline LegoFloat CharacterRandom()
{
	GameFloatRandom* stream = &GetGameRandomState()->m_floatStreams[1];
	stream->m_frame = stream->m_frame * stream->m_multiplier + stream->m_increment;
	LegoU32 bits = (stream->m_mantissaMask & stream->m_frame) | stream->m_state;
	// This stream uses its rolling state at +24 and exponent bits at +1c.
	return *(LegoFloat*) &bits - 1.0f;
}


// STUB: LEGORACERS2 0x0044f6e0
void __fastcall SetCharacterVisualMode(CharacterVisual* p_visual, void*, LegoU32 p_mode)
{
	GameAnimatedObject* body = (GameAnimatedObject*) p_visual->m_body;
	body->SetFrozen(p_mode == 5);
	if (p_mode == 5) {
		p_visual->m_head->m_flags |= 8;
	}
	else if ((p_visual->m_head->m_flags & 8) != 0) {
		p_visual->m_head->m_flags &= ~8;
		p_visual->m_head->m_flags |= 0x02000000;
	}
	body->m_transform.m_stateFlags &= ~1;
	switch (p_mode) {
	case 1:
		p_visual->ModeInitDriving();
		break;
	case 2:
		p_visual->EnterCharacterRunningMode();
		break;
	case 3:
		p_visual->EnterCharacterIdleMode();
		break;
	case 4:
		p_visual->EnterCharacterSelectionMode();
		break;
	case 6:
		p_visual->EnterIdlePreviewMode();
		break;
	default:
		p_visual->EnterHiddenMode();
		break;
	}
}

// Moves the minifigure: while driving (mode 1) the body follows its racer's
// seat at the new place, otherwise the body is put there directly; the head
// follows the body either way. PS2 LegoMiniFig::SetPosition.
// FUNCTION: LEGORACERS2 0x0044f7c0
void CharacterVisual::SetCharacterVisualPosition(const Vector3* p_position)
{
	Vector3 position = *p_position;
	if (m_mode == 1) {
		SynchronizeCharacterBody(&position);
		SynchronizeHead();
		return;
	}
	SetCharacterPosition(m_body, p_position);
	SynchronizeHead();
}

// STUB: LEGORACERS2 0x0044f820
void CharacterVisual::SynchronizeCharacterBody(const Vector3* p_position)
{
	void* controller = CharacterField<void*>(this, 0x5c);
	typedef const Quaternion*(__fastcall * GetOrientation)(void*, void*);
	typedef const Vector3*(__fastcall * GetPosition)(void*, void*);
	const void** dispatch = *(const void***) controller;
	Quaternion orientation = ((GetOrientation) dispatch[0x58 / 4])(controller, NULL)[0];
	LegoU32 index = CharacterField<LegoU32>(controller, 0x58);
	Vector3 position = CharacterField<Vector3>(g_gameControllerSession, index * 0x344 + 0x360);
	position.m_y += 0.2f;
	position.m_z -= 0.1f;
	Matrix3 rotation;
	rotation.FUN_004a4d30(&orientation.m_x);
	position.FUN_004a4e00(&rotation);
	if (p_position == NULL) {
		p_position = ((GetPosition) dispatch[0x54 / 4])(controller, NULL);
	}
	position.Add(p_position);
	SetTransformPosition(CharacterTransform(m_body), &position);
	SetCharacterOrientation(m_body, &orientation);
}

// FUNCTION: LEGORACERS2 0x0044f920
void CharacterVisual::SynchronizeHead()
{
	Vector3 position;
	Quaternion orientation;
	DecompThiscallFunctionVoid(&GetCharacterBodyHeadTransform, m_body, &position, &orientation);
	SetCharacterPosition(m_head, &position);
	SetCharacterOrientation(m_head, &orientation);
}

// PS2 cLegoMiniFig::ModeInitDriving.
// STUB: LEGORACERS2 0x0044f960
void CharacterVisual::ModeInitDriving()
{
	m_mode = 1;
	CharacterField<LegoU32>(this, 0xec) = 0;
	CharacterField<LegoU32>(this, 0xe4) = 0;
	CharacterField<LegoU32>(this, 0xe8) = 0;
	CharacterField<LegoU32>(this, 0x10c) = 0;
	CharacterField<LegoU32>(this, 0x108) = 0;
	FoyerAnimationControllerView* animation = CharacterAnimation(this);
	animation->m_enabled = 1;
	CharacterField<LegoU32>(this, 0xf8) = animation->FindFoyerAnimationTrack("CRASH_FRONT", 1);
	CharacterField<LegoU32>(this, 0xfc) = animation->FindFoyerAnimationTrack("CRASH_REAR", 1);
	CharacterField<LegoU32>(this, 0x100) = animation->FindFoyerAnimationTrack("DRIVE_LEFT", 1);
	CharacterField<LegoU32>(this, 0x104) = animation->FindFoyerAnimationTrack("DRIVE_RIGHT", 1);
	CharacterField<LegoU32>(this, 0x118) = animation->FindFoyerAnimationTrack("RUN_LOOP", 1);
	CharacterField<LegoU32>(this, 0x110) = animation->FindFoyerAnimationTrack("RUN_LEFTTURN_LOOP", 1);
	CharacterField<LegoU32>(this, 0x114) = animation->FindFoyerAnimationTrack("RUN_RIGHTTURN_LOOP", 1);
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, "DRIVE_CENTRE", 0);
	animation->ApplyFoyerAnimationTrack(CharacterField<LegoU32>(this, 0x104), 1);
	animation->ApplyFoyerAnimationTrack(CharacterField<LegoU32>(this, 0xf8), 2);
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, animation, 0, 0x3f800000, 0x3f800000, 0);
	for (LegoU32 i = 1; i < 4; ++i) {
		SetFoyerAnimationLayerValues(animation, NULL, i, 0x3f800000, 0, 0);
	}
	CharacterField<LegoU32>(this, 0xf4) = 1;
	CharacterField<LegoU32>(this, 0xf0) = 1;
	CharacterField<LegoU32>(m_body, 0xf4) =
		CharacterField<LegoU32>(CharacterField<void*>(this, 0x5c), 0x60);
	DetachCollisionProxy(((GameAnimatedObject*) m_body)->m_transform.m_collisionProxy);
}

// STUB: LEGORACERS2 0x0044fac0
void CharacterVisual::UpdateCharacterDrivingAnimation(LegoFloat p_elapsed)
{
	SynchronizeCharacterBody(NULL);
	SynchronizeHead();
	UpdateLookTarget();
	FoyerAnimationControllerView* animation = CharacterAnimation(this);
	const LegoU32* input = ((LegoRacer*) (CharacterField<void*>(this, 0x5c)))->GetCharacterControllerInput(0);
	LegoFloat steer = (LegoS8) (LR2_LE_WORD(*input) >> 16) * 0.007874015718698502f;
	LegoFloat& turn = CharacterField<LegoFloat>(this, 0xe4);
	if (steer < 0.0f) {
		turn -= p_elapsed * 4.0f;
		if (turn < -1.0f) {
			turn = -1.0f;
		}
	}
	else if (steer > 0.0f) {
		turn += p_elapsed * 4.0f;
		if (turn > 1.0f) {
			turn = 1.0f;
		}
	}
	LegoS32& turnLayer = CharacterField<LegoS32>(this, 0xf4);
	if (turn < 0.0f) {
		if (turnLayer != 0) {
			animation->ApplyFoyerAnimationTrack(CharacterField<LegoU32>(this, 0x100), 1);
			turnLayer = 0;
		}
		turn += p_elapsed;
		if (turn > 0.0f) {
			turn = 0.0f;
			DecompThiscallFunctionVoid(&ResetFoyerAnimationLayer, animation, 1);
			turnLayer = -1;
		}
	}
	else if (turn > 0.0f) {
		if (turnLayer != 1) {
			animation->ApplyFoyerAnimationTrack(CharacterField<LegoU32>(this, 0x104), 1);
			turnLayer = 1;
		}
		turn -= p_elapsed;
		if (turn < 0.0f) {
			turn = 0.0f;
			DecompThiscallFunctionVoid(&ResetFoyerAnimationLayer, animation, 1);
			turnLayer = -1;
		}
	}
	LegoFloat& collision = CharacterField<LegoFloat>(this, 0xe8);
	LegoFloat& collisionTime = CharacterField<LegoFloat>(this, 0x10c);
	if (collisionTime > 0.0f) {
		collisionTime -= p_elapsed;
		if (collisionTime < 0.0f) {
			collisionTime = 0.0f;
		}
		collision += CharacterField<LegoFloat>(this, 0x108);
		if (collision < -1.0f) {
			collision = -1.0f;
		}
		else if (collision > 1.0f) {
			collision = 1.0f;
		}
	}
	LegoS32& collisionLayer = CharacterField<LegoS32>(this, 0xf0);
	if (collision < 0.0f) {
		if (collisionLayer != 0) {
			animation->ApplyFoyerAnimationTrack(CharacterField<LegoU32>(this, 0xfc), 2);
			collisionLayer = 0;
		}
		collision += p_elapsed * 4.0f;
		if (collision > 0.0f) {
			collision = 0.0f;
			DecompThiscallFunctionVoid(&ResetFoyerAnimationLayer, animation, 2);
			collisionLayer = -1;
		}
	}
	else if (collision > 0.0f) {
		if (collisionLayer != 1) {
			animation->ApplyFoyerAnimationTrack(CharacterField<LegoU32>(this, 0xf8), 2);
			collisionLayer = 1;
		}
		collision -= p_elapsed * 4.0f;
		if (collision < 0.0f) {
			collision = 0.0f;
			DecompThiscallFunctionVoid(&ResetFoyerAnimationLayer, animation, 2);
			collisionLayer = -1;
		}
	}
	LegoFloat amount = turn < 0.0f ? -turn : turn;
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValueReordered, animation, CharacterFloatBits(1.0f - amount), 0);
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValueReordered, animation, CharacterFloatBits(amount), 1);
	amount = collision < 0.0f ? -collision : collision;
	if (amount > 0.0f) {
		LegoFloat first = animation->GetFoyerAnimationLayerValue(0);
		LegoFloat second = animation->GetFoyerAnimationLayerValue(1);
		DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValueReordered, animation, CharacterFloatBits((1.0f - amount) * first), 0);
		DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValueReordered, animation, CharacterFloatBits(second * (1.0f - amount)), 1);
	}
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValueReordered, animation, CharacterFloatBits(amount), 2);
}

// Starts the driving minifigure's collision lean (consumed by the driving
// animation above): it leans one way for a hit with a positive z and the
// other way otherwise, for 0.2 seconds.
// FUNCTION: LEGORACERS2 0x0044fe60
void __fastcall StartCharacterCollisionLean(CharacterVisual* p_visual, void*, const Vector3* p_direction)
{
	Vector3 direction = *p_direction;
	if (direction.m_z > 0.0f) {
		CharacterField<LegoFloat>(p_visual, 0x108) = 0.2f;
		CharacterField<LegoFloat>(p_visual, 0x10c) = 0.2f;
	}
	else {
		CharacterField<LegoFloat>(p_visual, 0x108) = -0.2f;
		CharacterField<LegoFloat>(p_visual, 0x10c) = 0.2f;
	}
}

// STUB: LEGORACERS2 0x0044fec0
void CharacterVisual::EnterCharacterIdleMode()
{
	m_mode = 3;
	FoyerAnimationControllerView* animation = CharacterAnimation(this);
	animation->m_enabled = 1;
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, "IDLE_LOOP", 0);
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, animation, 0, 0x3f800000, 0, 0);
	SetFoyerAnimationLayerValues(animation, NULL, 1, 0x3f800000, 0x3f800000, 0);
	DecompThiscallFunctionVoid(&SetFoyerAnimationBlend, animation, 0.0f);
	Vector3 zero;
	zero.m_x = zero.m_y = zero.m_z = 0.0f;
	SetCharacterPosition(m_body, &zero);
	SynchronizeHead();
	CharacterField<LegoU32>(this, 0x148) = 0;
	CharacterField<const LegoChar*>(this, 0x140) = NULL;
	CharacterField<LegoU32>(this, 0x144) = 1;
	CharacterField<LegoFloat>(this, 0x138) = 100.0f;
	CharacterField<LegoU32>(this, 0x16c) = 0;
	StartCharacterIdleAnimation("IDLE_LOOP", 1.0f, 1);
	CharacterField<LegoU32>(this, 0x14c) = 0;
	CharacterField<LegoFloat>(this, 0x150) = 0.0f;
	CharacterField<LegoFloat>(this, 0x154) = 1.0f;
	CharacterField<LegoFloat>(this, 0x164) = 0.0f;
	CharacterField<LegoFloat>(this, 0x168) = 1.3f;
	LegoFloat y = CharacterRandom();
	LegoFloat x = CharacterRandom();
	CharacterField<LegoFloat>(m_body, 0x1cc) = 1.0f;
	CharacterField<LegoFloat>(m_body, 0x19c) = x * 0.5f - 0.25f;
	CharacterField<LegoFloat>(m_body, 0x1a0) = y * 0.3f - 0.25f;
	CharacterField<LegoFloat>(m_body, 0x1a4) = 1.0f;
	DetachCollisionProxy(((GameAnimatedObject*) m_body)->m_transform.m_collisionProxy);
}

// STUB: LEGORACERS2 0x00450070
void CharacterVisual::UpdateCharacterIdleAnimation(LegoFloat p_elapsed)
{
	FoyerAnimationControllerView* animation = CharacterAnimation(this);
	LegoFloat& elapsed = CharacterField<LegoFloat>(this, 0x138);
	elapsed += p_elapsed;
	if (!(elapsed > 0.25f)) {
		LegoFloat blend = elapsed * 4.0f;
		if (CharacterField<LegoU32>(this, 0x144) != 1) {
			blend = 1.0f - blend;
		}
		DecompThiscallFunctionVoid(&SetFoyerAnimationBlend, animation, blend);
	}
	else if (!(elapsed >= CharacterField<LegoFloat>(this, 0x13c))) {
		if (CharacterField<const LegoChar*>(this, 0x140) != NULL) {
			const LegoChar* queued = CharacterField<const LegoChar*>(this, 0x140);
			CharacterField<const LegoChar*>(this, 0x140) = NULL;
			StartCharacterIdleAnimation(queued, 1.0f, 0);
		}
	}
	else {
		StartCharacterIdleAnimation("IDLE_LOOP", 1.0f, 1);
	}
	LegoFloat& blinkTime = CharacterField<LegoFloat>(this, 0x150);
	blinkTime += p_elapsed;
	if (blinkTime > CharacterField<LegoFloat>(this, 0x154)) {
		LegoU32& blink = CharacterField<LegoU32>(this, 0x14c);
		blinkTime = 0.0f;
		blink = blink == 0;
		SetFaceVariant(blink);
		if (blink == 1) {
			CharacterField<LegoFloat>(this, 0x154) = CharacterRandom() * 0.5f + 0.25f;
		}
		else {
			LegoFloat random = CharacterRandom();
			CharacterField<LegoFloat>(this, 0x154) = random + random + 1.0f;
		}
	}
	LegoFloat& lookTime = CharacterField<LegoFloat>(this, 0x164);
	lookTime += p_elapsed;
	if (lookTime > CharacterField<LegoFloat>(this, 0x168)) {
		lookTime = 0.0f;
		LegoFloat y = CharacterRandom();
		LegoFloat x = CharacterRandom();
		CharacterField<LegoFloat>(m_body, 0x1cc) = 1.0f;
		CharacterField<LegoFloat>(m_body, 0x19c) = x * 0.5f - 0.25f;
		CharacterField<LegoFloat>(m_body, 0x1a0) = y * 0.3f - 0.25f;
		CharacterField<LegoFloat>(m_body, 0x1a4) = 1.0f;
		CharacterField<LegoFloat>(this, 0x168) = CharacterRandom() * 1.5f + 0.5f;
	}
	SynchronizeHead();
}

// STUB: LEGORACERS2 0x00450300
void CharacterVisual::StartCharacterIdleAnimation(
	const LegoChar* p_name,
	LegoFloat p_speed,
	LegoU32 p_enableTransform
)
{
	if (CharacterField<LegoFloat>(this, 0x138) <= g_animationShortBlendTime) {
		CharacterField<const LegoChar*>(this, 0x140) = p_name;
		return;
	}
	FoyerAnimationControllerView* animation = CharacterAnimation(this);
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, p_name, CharacterField<LegoU32>(this, 0x144));
	DecompThiscallFunctionVoid(
		&SetFoyerAnimationBlend,
		animation,
		CharacterField<LegoU32>(this, 0x144) == 1 ? 1.0f : 0.0f
	);
	const void* track = animation->m_layers[CharacterField<LegoU32>(this, 0x144)]->m_track;
	CharacterField<LegoFloat>(this, 0x138) = 0.0f;
	CharacterField<LegoFloat>(this, 0x13c) =
		CharacterField<LegoFloat>((void*) track, 0x144) / p_speed - g_animationShortBlendTime;
	DecompThiscallFunctionVoid(
		&SetFoyerAnimationLayerValue,
		animation,
		CharacterField<LegoU32>(this, 0x144),
		CharacterFloatBits(p_speed)
	);
	CharacterField<LegoU32>(this, 0x144) = CharacterField<LegoU32>(this, 0x144) == 0;
	if (p_enableTransform != CharacterField<LegoU32>(this, 0x16c)) {
		((GameAnimatedObject*) m_body)->SetAnimationTransformEnabled(p_enableTransform);
		CharacterField<LegoU32>(this, 0x16c) = p_enableTransform;
	}
}

// STUB: LEGORACERS2 0x004503e0
void CharacterVisual::EnterCharacterSelectionMode()
{
	m_mode = 4;
	FoyerAnimationControllerView* animation = CharacterAnimation(this);
	animation->m_enabled = 1;
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, "DRIVE_CENTRE", 0);
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, animation, 0, 0x3f800000, 0x3f800000, 0);
	for (LegoU32 i = 1; i < 4; ++i) {
		DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, animation, i, 0x3f800000, 0, 0);
	}
	Vector3 zero;
	zero.m_x = zero.m_y = zero.m_z = 0.0f;
	SetCharacterPosition(m_body, &zero);
	SynchronizeHead();
	DetachCollisionProxy(((GameAnimatedObject*) m_body)->m_transform.m_collisionProxy);
}

// STUB: LEGORACERS2 0x004504a0
void CharacterVisual::UpdateCharacterSelectionAnimation(LegoFloat)
{
	Vector3 position;
	((SecondaryManager*) g_gameController.m_secondaryManager)->m_carSelection->GetCharacterSelectionPosition(&position);
	position.m_y += 0.16f;
	position.m_z -= 0.1f;
	SetTransformPosition(CharacterTransform(m_body), &position);
	SynchronizeHead();
}

// STUB: LEGORACERS2 0x00450500
void CharacterVisual::EnterCharacterRunningMode()
{
	m_mode = 2;
	FoyerAnimationControllerView* animation = CharacterAnimation(this);
	animation->m_enabled = 1;
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, "IDLE_LOOP", 0);
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, "INAIR_LOOP", 1);
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, animation, 0, 0x3f800000, 0x3f800000, 0);
	DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, animation, 1, 0x3f800000, 0, 0);
	DecompThiscallFunctionVoid(&SetFoyerAnimationBlend, animation, 0.0f);
	CharacterField<LegoU32>(this, 0x11c) = 1;
	CharacterField<LegoFloat>(this, 0x120) = 0.0f;
	CharacterField<LegoFloat>(this, 0x128) = 0.0f;
	void* controller = CharacterField<void*>(this, 0x5c);
	const void** dispatch = *(const void***) controller;
	typedef const Vector3*(__fastcall * GetPosition)(void*, void*);
	typedef const Quaternion*(__fastcall * GetOrientation)(void*, void*);
	Vector3 position = *((GetPosition) dispatch[0x54 / 4])(controller, NULL);
	position.m_y += 1.0f;
	SetCharacterPosition(m_body, &position);
	Quaternion orientation = *((GetOrientation) dispatch[0x58 / 4])(controller, NULL);
	Matrix3 rotation;
	rotation.FUN_004a4d30(&orientation.m_x);
	Vector3 facing;
	facing.m_x = rotation.m_values[0][2];
	facing.m_y = 0.0f;
	facing.m_z = rotation.m_values[2][2];
	if (facing.m_x == 0.0f && facing.m_z == 0.0f) {
		facing.m_z = 1.0f;
	}
	facing.Normalize();
	CharacterField<Vector3>(m_body, 0x2b8) = facing;
	CharacterField<LegoU32>(m_body, 0x18c) |= 0x60000;
	Vector3 force;
	force.m_x = force.m_z = 0.0f;
	force.m_y = 20000.0f;
	CharacterField<Vector3>(m_body, 0x288) = force;
	CharacterField<LegoU32>(m_body, 0x18c) |= 0x20000;
	Vector3 zero;
	zero.m_x = zero.m_y = zero.m_z = 0.0f;
	CharacterField<Vector3>(m_body, 0x118) = zero;
	CharacterField<Vector3>(m_body, 0x100) = zero;
	AttachCollisionProxy(((GameAnimatedObject*) m_body)->m_transform.m_collisionProxy);
}

// STUB: LEGORACERS2 0x00450720
void CharacterVisual::UpdateCharacterRunningAnimation(LegoFloat p_elapsed)
{
	LegoFloat angle;
	FoyerAnimationControllerView* animation = CharacterAnimation(this);
	LegoU32 input;
	input = LR2_LE_WORD(*((LegoRacer*) (CharacterField<void*>(this, 0x5c)))->GetCharacterControllerInput(0));
	LegoU32& state = CharacterField<LegoU32>(this, 0x11c);
	if (state != 2) {
		if (state == 3) {
			LegoFloat mode;
			LegoFloat& run = CharacterField<LegoFloat>(this, 0x124);
			if (input & 0x100) {
				run += 0.05f;
				if (run > 1.0f) {
					run = 1.0f;
				}
			}
			else {
				run -= 0.03f;
				if (run < 0.0f) {
					run = 0.0f;
				}
			}
			LegoFloat& turn = CharacterField<LegoFloat>(this, 0x128);
			LegoFloat steer = (LegoS8) (input >> 16) * 0.007874015718698502f;
			angle = 0.0f;
			LegoFloat delta = 3.0f * p_elapsed;
			if (steer > 0.1f) {
				turn -= delta;
				angle = 100.0f;
				if (turn < -1.0f) {
					turn = -1.0f;
				}
			}
			else if (steer < -0.1f) {
				turn += delta;
				angle = -100.0f;
				if (turn > 1.0f) {
					turn = 1.0f;
				}
			}
			else if (turn < 0.0f) {
				turn += delta;
				if (turn > 0.0f) {
					turn = 0.0f;
				}
			}
			else if (turn > 0.0f) {
				turn -= delta;
				if (turn < 0.0f) {
					turn = 0.0f;
				}
			}
			LegoFloat right;
			LegoFloat left = run * turn;
			right = -left;
			if (left < 0.0f) {
				left = 0.0f;
			}
			if (right < 0.0f) {
				right = 0.0f;
			}
			DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValueReordered, animation, CharacterFloatBits(left), 2);
			DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValueReordered, animation, CharacterFloatBits(right), 3);
			DecompThiscallFunctionVoid(&SetFoyerAnimationBlend, animation, 1.0f - run);
			if (angle) {
				DecompThiscallFunctionVoid(&TurnCharacterBody, m_body, angle);
			}
			mode = CharacterField<LegoFloat>(CharacterField<void*>(this, 0x5c), 0x194);
			LegoFloat& speed = CharacterField<LegoFloat>(this, 0x12c);
			if (mode) {
				speed += p_elapsed + p_elapsed;
				LegoFloat maximum = mode == 0.25f ? 3.0f : 4.0f;
				if (speed > maximum) {
					speed = maximum;
				}
				Matrix3 rotation;
				rotation.FUN_004a4d30(&CharacterField<Quaternion>(m_body->m_unk0x48, 0x8c).m_x);
				Vector3 direction;
				direction.m_x = rotation.m_values[0][1];
				direction.m_y = rotation.m_values[1][1];
				direction.m_z = rotation.m_values[2][1];
				if (direction.m_y > 0.25f) {
					Vector3 position = CharacterField<Vector3>(this, 0x18c);
					position.m_y += 0.2f;
					DecompThiscallFunctionVoid(&AddCharacterFootstepTrail, CharacterField<void*>((void*) g_gameController.m_effectsManager, 0x88), &position, &direction, m_object.m_lifecycle0x54, 1);
				}
			}
			else {
				speed -= p_elapsed * 5.0f;
				if (speed < 1.25f) {
					speed = 1.25f;
				}
			}
			DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValue, animation, 1, CharacterFloatBits(speed));
			DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValue, animation, 2, CharacterFloatBits(speed));
			DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValue, animation, 3, CharacterFloatBits(speed));
			DecompThiscallFunctionVoid(&ApplyCharacterBodyMotion, m_body, ((1.75f + 1.25f) / (speed + 1.75f)) * 5.0f, 1);
			if (run > 0.05f) {
				DecompThiscallFunctionVoid(&UpdateCharacterFootstepAudio, m_body, 1);
			}
		}
		else if (CharacterField<LegoU32>(m_body, 0x2a8) & 4) {
			state = 2;
			CharacterField<LegoFloat>(this, 0x124) = 0.0f;
			CharacterField<LegoFloat>(this, 0x12c) = 1.25f;
			CharacterField<LegoFloat>(this, 0x120) = 0.0f;
		}
	}
	else {
		LegoFloat& blend = CharacterField<LegoFloat>(this, 0x120);
		blend += p_elapsed * 3.0f;
		DecompThiscallFunctionVoid(&SetFoyerAnimationBlend, animation, blend);
		if (blend > 1.0f) {
			animation->ApplyFoyerAnimationTrack(CharacterField<LegoU32>(this, 0x118), 1);
			animation->ApplyFoyerAnimationTrack(CharacterField<LegoU32>(this, 0x110), 2);
			animation->ApplyFoyerAnimationTrack(CharacterField<LegoU32>(this, 0x114), 3);
			DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, animation, 1, CharacterFloatBits(1.25f), 0, 0);
			DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, animation, 2, CharacterFloatBits(1.25f), 0, 0);
			DecompThiscallFunctionVoid(&SetFoyerAnimationLayerValues, animation, 3, CharacterFloatBits(1.25f), 0, 0);
			DecompThiscallFunctionVoid(&SetFoyerAnimationBlend, animation, 1.0f);
			state = 3;
			blend = 0.0f;
			CharacterField<LegoU32>(m_body, 0xf4) =
				CharacterField<LegoU32>(CharacterField<void*>(this, 0x5c), 0x60) + 1;
		}
	}
	SynchronizeHead();
	UpdateLookTarget();
}

// STUB: LEGORACERS2 0x00450d10
void CharacterVisual::UpdateCharacterHiddenAnimation(LegoFloat)
{
	SynchronizeHead();
	if (g_gameController.m_state == 6 && g_gameControllerSession->m_selectedMode == 0 &&
		CharacterField<void*>(this, 0x5c) == NULL) {
		LegoU32 state = CharacterField<LegoU32>(g_gameController.m_bonusGameManager, 0xf8);
		if (state == 1 || state == 2) {
			DecompThiscallFunctionVoid(&ApplyCharacterBodyMotion, m_body, 1.0f, 1);
		}
	}
}

// STUB: LEGORACERS2 0x00450d60
void CharacterVisual::UpdateLookTarget()
{
	GameAnimatedObject* body = (GameAnimatedObject*) m_body;
	body->SetAnimationTransformEnabled(0);
	Vector3 position;
	if (g_gameController.m_state == 3) {
		if (!DecompThiscallFunction(&GetCharacterRaceLookTarget, g_gameController.m_foyerManager, &position)) {
			return;
		}
		CharacterField<Vector3>(body, 0x19c) = position;
		CharacterField<LegoFloat>(body, 0x1cc) = 1.0f;
		body->SetAnimationTransformEnabled(1);
	}
	else if (g_gameController.m_state == 4) {
		void* action = CharacterField<void*>(CharacterField<void*>(this, 0x5c), 0x120);
		if (action == NULL) {
			return;
		}
		void* race = CharacterField<void*>(g_gameController.m_raceManager, 0x64);
		LegoU32 index = CharacterField<LegoU32>(action, 0x14);
		if (index == 0) {
			index = CharacterField<LegoU32>(race, 0x134);
		}
		void* target = CharacterField<void*>(race, 0x68 + index * 4);
		position = CharacterField<Vector3>(target, 0x168);
		body->SetAnimationTransformEnabled(1);
		CharacterField<LegoFloat>(body, 0x1cc) = 1.0f;
		CharacterField<Vector3>(body, 0x19c) = position;
	}
}

// FUNCTION: LEGORACERS2 0x004ef550 FOLDED
void __fastcall UpdateCharacterPassiveAnimation(CharacterVisual*, void*, LegoFloat)
{
}
