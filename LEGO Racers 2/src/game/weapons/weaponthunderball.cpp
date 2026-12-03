#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/race/legoracer.h"
#include "game/state/gamerandom.h"
#include "game/weapons/weaponcommon.h"
#include "game/weapons/weaponslothelpers.h"
#include "math/matrix3.h"
#include "memory/memoryblock.h"
#include "memory/memoryheap.h"
#include "physics/timing/simulationtiming.h"
#include "render/models/modelrendering.h"
#include "scene/camera/controllercamera.h"
#include "scene/effects/effectsmanager.h"
#include "scene/objects/foyermodelrender.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"

#include <math.h>
#include <new.h>
#include <string.h>

// The thunder ball (PS2 WeaponThunderBall): a bubble, a 17 x 17 vertex sphere
// drawn with a bubble texture and the default sky box as a second texture.
//   +0x1ac  fade factor applied to the two material colours
//   +0x1dc  draw packet            +0x1e0  material record
//   +0x1e4  material               +0x1e8  bubble texture
//   +0x1ec  sky box texture        +0x1f0  colour (0.75, 0.75, 0.75, 0)
//   +0x200  colour (1, 1, 1, 0)    +0x218  position copied from the physical state
//   +0x224  zero vector            +0x230  vector (0, 0.05, 0.025)
//   +0x23c  identity quaternion    +0x24c  the Fire, Drop and Charge sound records

// A sixteenth of a full turn and of a half turn, set at start-up from this
// file's pi (markers in core/runtime/staticinitializers.h).
// GLOBAL: LEGORACERS2 0x00576f20
static LegoFloat g_thunderBallSliceStep = (g_pi + g_pi) * 0.0625f;
// GLOBAL: LEGORACERS2 0x00576a48
static LegoFloat g_thunderBallStackStep = g_pi * 0.0625f;

void __fastcall FillThunderBallVertices(GameObject*, void*, LegoFloat, LegoU32);
void __fastcall DestructWeaponThunderBall(GameObject*, void*);

// Gameplay fields (see the slot routines below):
//   +0x184  state (5 deployed, 4 exploding)   +0x190  the racer that fired it
//   +0x19c  seconds since it was deployed     +0x1a0  radius
//   +0x1a8  radius growth per update while exploding (shrinks by 2% a step)
//   +0x1b0  mode: 2 charging, 3 exploding, 4 expanding
//   +0x1b4  button: 2 held, 1 let go after a full charge (dropped), 0 let go early
//   +0x1b8  phase of the surface ripple       +0x1bc  per-racer "already hit" flags
//   +0x210, +0x214  the two explosion colours
static const LegoFloat g_thunderBallLifetime = 4.5f; // retail 0x00533e64

static inline LegoFloat& ThunderBallCharge(GameObject* p_weapon)
{
	return WeaponField<LegoFloat>(p_weapon, 0x19c);
}

static inline LegoFloat& ThunderBallRadius(GameObject* p_weapon)
{
	return WeaponField<LegoFloat>(p_weapon, 0x1a0);
}

static inline LegoFloat& ThunderBallFade(GameObject* p_weapon)
{
	return WeaponField<LegoFloat>(p_weapon, 0x1ac);
}

static inline LegoS32& ThunderBallMode(GameObject* p_weapon)
{
	return WeaponField<LegoS32>(p_weapon, 0x1b0);
}

static inline LegoS32& ThunderBallButton(GameObject* p_weapon)
{
	return WeaponField<LegoS32>(p_weapon, 0x1b4);
}

static inline LegoU32* ThunderBallHitFlags(GameObject* p_weapon)
{
	return &WeaponField<LegoU32>(p_weapon, 0x1bc);
}

static inline Vector3& ThunderBallPosition(GameObject* p_weapon)
{
	return WeaponField<Vector3>(p_weapon, 0x218);
}

static inline AudioSourceRecord* ThunderBallSound(GameObject* p_weapon, LegoS32 p_index)
{
	return (&WeaponField<AudioSourceRecord*>(p_weapon, 0x24c))[p_index];
}

enum {
	e_thunderBallFireSound = 0,
	e_thunderBallDropSound = 1,
	e_thunderBallChargeSound = 2
};

// Slot +0x54: the weapon's duration.
// Retail 0x0048e520. Not annotated: the address is inside the inventory entry
// at 0x0048e510.
LegoFloat __fastcall GetWeaponThunderBallDuration(GameObject*, void*)
{
	return g_thunderBallLifetime;
}

// Slot +0x00.
// FUNCTION: LEGORACERS2 0x0048e530
GameObject* __fastcall DestroyWeaponThunderBall(GameObject* p_weapon, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&DestructWeaponThunderBall, p_weapon);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_weapon);
	}
	return p_weapon;
}

// FUNCTION: LEGORACERS2 0x0048e550
void __fastcall DestructWeaponThunderBall(GameObject* p_weapon, void*)
{
	SetWeaponTables(p_weapon, &g_weaponThunderBallObjectDispatch, &g_weaponThunderBallLifecycleDispatch);
	((FoyerModelRenderObject*) p_weapon)->Destruct();
}

// Retail keeps the three sound paths and templates as function-local statics
// (0x00576a50..0x00576f1f, guard byte 0x00576d80). The material record's mode
// factor (+0x44) is left unset in retail; this draft clears it.
// STUB: LEGORACERS2 0x0048e570
void __fastcall InitializeWeaponThunderBall(GameObject* p_weapon, void*)
{
	if ((p_weapon->m_flags & 0x800000) == 0) {
		WeaponField<LegoU32>(p_weapon, 0x180) = 6;
		RendererDrawPacketView* packet = (RendererDrawPacketView*) AllocateHeapMemory(sizeof(RendererDrawPacketView));
		if (packet != NULL) {
			packet->m_primitiveCount = 0;
			packet->m_vertexCount = 0;
			packet->m_auxiliaryRecord = 0;
			packet->m_flags = 0;
			packet->m_payload = NULL;
			packet->m_vertices = NULL;
			packet->m_indices = NULL;
			new (&packet->m_defaults) RendererDefaultRecord;
		}
		WeaponField<RendererDrawPacketView*>(p_weapon, 0x1dc) = packet;

		// Physical-state slot +0x14 returns the object's position.
		void* physical = &WeaponField<const PhysicalLifecycleDispatch*>(p_weapon, 0x58);
		typedef const Vector3*(__fastcall* GetPosition)(void*, void*);
		const Vector3* position = DecompThiscall(
			(const GetPosition*) &WeaponField<const PhysicalLifecycleDispatch*>(p_weapon, 0x58)->m_slots[0x14 / 4],
			physical
		);
		WeaponField<Vector3>(p_weapon, 0x218) = *position;
		Quaternion* orientation = &WeaponField<Quaternion>(p_weapon, 0x23c);
		orientation->m_x = 0.0f;
		orientation->m_y = 0.0f;
		orientation->m_z = 0.0f;
		orientation->m_w = 1.0f;
		Vector3* zero = &WeaponField<Vector3>(p_weapon, 0x224);
		zero->m_x = 0.0f;
		zero->m_y = 0.0f;
		zero->m_z = 0.0f;
		Vector3* vector = &WeaponField<Vector3>(p_weapon, 0x230);
		vector->m_x = 0.0f;
		vector->m_y = 0.05f;
		vector->m_z = 0.025f;

		LegoS32 bubbleTexture = g_displayRenderer
									->CreateTextureResource("game data\\common\\weapons\\common\\textures\\bubble.tga", 0, -1, 1, 1);
		WeaponField<LegoS32>(p_weapon, 0x1e8) = bubbleTexture;
		WeaponField<LegoS32>(p_weapon, 0x1ec) = g_displayRenderer->CreateTextureResource(
			"game data\\common\\skybox\\default sky box.tga",
			9,
			bubbleTexture,
			1,
			1
		);

		LegoFloat* firstColor = &WeaponField<LegoFloat>(p_weapon, 0x1f0);
		firstColor[0] = 0.75f;
		firstColor[1] = 0.75f;
		firstColor[2] = 0.75f;
		firstColor[3] = 0.0f;
		LegoFloat* secondColor = &WeaponField<LegoFloat>(p_weapon, 0x200);
		secondColor[0] = 1.0f;
		secondColor[1] = 1.0f;
		secondColor[2] = 1.0f;
		secondColor[3] = 0.0f;

		RendererAuxiliaryResourceRecord record;
		LegoS32 component;
		for (component = 0; component < 4; component++) {
			record.m_color0[component] = firstColor[component];
			record.m_color1[component] = secondColor[component];
			record.m_color2[component] = 0.0f;
			record.m_scaledColor1[component] = 0.0f;
		}
		record.m_power = 0.0f;
		record.m_modeFactor = 0.0f;
		record.m_mode = 2;
		record.m_path[0] = 0;
		record.m_callback = NULL;
		LegoS32 material = g_displayRenderer->AcquireAuxiliaryResource(&record, 0);
		WeaponField<LegoS32>(p_weapon, 0x1e4) = material;

		packet = WeaponField<RendererDrawPacketView*>(p_weapon, 0x1dc);
		packet->m_auxiliaryRecord = (LegoS16) material;
		packet->m_primitiveCount = 0x200;
		packet->m_vertexCount = 0x121;
		const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		packet->m_vertices = DecompThiscall(&renderer->m_createVertexBuffer, g_displayRenderer, 0xb, 0x121, 1, 1);
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		packet->m_indices = DecompThiscall(&renderer->m_createIndexBuffer, g_displayRenderer, 0, 0x600);
		RendererDefaultRecord* defaults = &packet->m_defaults;
		defaults->m_unk0x00 = 0;
		defaults->m_unk0x04 = 0;
		defaults->m_unk0x07 = 1;
		if ((LegoS16) defaults->m_unk0x04 < 4) {
			RendererDefaultSlot* slot = &defaults->m_slots[(LegoS16) defaults->m_unk0x04];
			defaults->m_unk0x04++;
			slot->m_value = 0;
			slot->m_mask = (LegoU16) WeaponField<LegoS32>(p_weapon, 0x1e8);
			slot->m_kind = 0;
			slot->m_flags = 3;
			defaults->m_unk0x00 |= 1;
		}
		if ((LegoS16) defaults->m_unk0x04 < 4) {
			RendererDefaultSlot* slot = &defaults->m_slots[(LegoS16) defaults->m_unk0x04];
			defaults->m_unk0x04++;
			slot->m_value = 9;
			slot->m_mask = (LegoU16) WeaponField<LegoS32>(p_weapon, 0x1ec);
			slot->m_kind = 1;
			slot->m_flags = 0;
			defaults->m_unk0x00 |= 0x200;
		}
		packet->m_flags |= 0x20;
		DecompThiscallFunctionVoid(&FillThunderBallVertices, p_weapon, p_weapon->m_unk0x50, 0);

		RendererIndexBuffer* indices = packet->m_indices;
		const RendererIndexBufferDispatch* indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
		if (DecompThiscall(&indexDispatch->m_lock, indices, 0, 0x600, 1) == 1) {
			LegoU16* scratch = (LegoU16*) GetMemoryHeap()->AllocateFromEnd(0xc00, "Temp indices");
			LegoS32 count = 0;
			for (LegoS32 row = 0; row < 0x110; row += 0x11) {
				for (LegoS32 column = 0; column < 0x10; column++) {
					scratch[count++] = (LegoU16) (column + row);
					scratch[count++] = (LegoU16) (column + row + 0x12);
					scratch[count++] = (LegoU16) (column + row + 1);
					scratch[count++] = (LegoU16) (column + row);
					scratch[count++] = (LegoU16) (column + row + 0x11);
					scratch[count++] = (LegoU16) (column + row + 0x12);
				}
			}
			CopyMemoryBlock(indices->m_writtenEnd, scratch, 0xc00);
			indices->m_writtenEnd += 0xc00;
			GetMemoryHeap()->Free(scratch);
			indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
			DecompThiscallVoid(&indexDispatch->m_unlock, indices, 1, 1);
		}
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(
			&renderer->m_prepareDrawPlan,
			g_displayRenderer,
			(RendererStagePlanRequest*) WeaponField<RendererDrawPacketView*>(p_weapon, 0x1dc)
		);

		AudioService* audio = GetAudioService(1);
		AudioSourceRecord** sounds = &WeaponField<AudioSourceRecord*>(p_weapon, 0x24c);
		CharBuffer24 fireName("Fire");
		CharBuffer24 dropName("Drop");
		CharBuffer24 chargeName("Charge");
		static CharBuffer128 firePath("Game Data\\sounds\\weapons\\tbfire.vag");
		static CharBuffer128 dropPath("Game Data\\sounds\\weapons\\tbdrop.vag");
		static CharBuffer128 chargePath("Game Data\\sounds\\weapons\\loops\\tbcharge.vag");
		static AudioSourceTemplate fire = MakeAudioSourceTemplate(p_weapon->m_first, fireName, firePath);
		static AudioSourceTemplate drop = MakeAudioSourceTemplate(p_weapon->m_first, dropName, dropPath);
		static AudioSourceTemplate charge = MakeAudioSourceTemplate(p_weapon->m_first, chargeName, chargePath);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &fire, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &drop, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &charge, (LegoU32) p_weapon, 0);
		const CharBuffer24* names[3];
		names[0] = &fireName;
		names[1] = &dropName;
		names[2] = &chargeName;
		for (LegoS32 index = 0; index < 3; index++) {
			AudioSourceRecord* sound =
				DecompThiscallTable(
					audio->m_vtable,
					&AudioServiceDispatch::m_findSource,
					audio,
					(LegoU32) p_weapon,
					(LPCSTR) names[index]->m_data
				);
			sounds[index] = sound;
			DecompThiscallVoid(&sound->m_vtable->m_setPlaybackGains, sound, 1.0f, 1.0f);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_setMaximumGain, sound, 1.0f);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_setFlagsHigh, sound, index == 2 ? 0x5c0 : 0x1c0);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_clearSourceFlag, sound);
		}
	}
	if ((p_weapon->m_flags & 8) != 8) {
		p_weapon->m_flags |= 8;
	}
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	DecompThiscallFunctionVoid(&InitializeWeapon, p_weapon);
	p_weapon->m_flags &= 0xffe01fff;
}

// Slot +0x1c: removes the model object and releases the three sounds, the
// material, both textures and the draw packet.
// FUNCTION: LEGORACERS2 0x0048efc0
void __fastcall RemoveWeaponThunderBall(GameObject* p_weapon, void*)
{
	DecompThiscallFunctionVoid(&RemoveThePits, p_weapon);
	AudioService* audio = GetAudioService(1);
	ReleaseWeaponSound(audio, ThunderBallSound(p_weapon, e_thunderBallFireSound));
	ReleaseWeaponSound(audio, ThunderBallSound(p_weapon, e_thunderBallDropSound));
	ReleaseWeaponSound(audio, ThunderBallSound(p_weapon, e_thunderBallChargeSound));
	g_displayRenderer->ReleaseAuxiliaryResource(WeaponField<LegoS32>(p_weapon, 0x1e4));
	g_displayRenderer->ReleaseTextureResourceReference(WeaponField<LegoS32>(p_weapon, 0x1ec), 1);
	g_displayRenderer->ReleaseTextureResourceReference(WeaponField<LegoS32>(p_weapon, 0x1e8), 1);
	RendererDrawPacketView* packet = WeaponField<RendererDrawPacketView*>(p_weapon, 0x1dc);
	if (packet != NULL) {
		packet->ReleaseRendererDrawPacket();
		FreeHeapMemory(packet);
		WeaponField<RendererDrawPacketView*>(p_weapon, 0x1dc) = NULL;
	}
}

// Slot +0x58: fires the weapon with a radius of 2 and sets the explosion
// colours (bytes ff 80 80 80 and ff 10 10 80).
// Retail 0x0048f060. Not annotated: the address is inside the inventory entry
// at 0x0048efc0.
void __fastcall FireWeaponThunderBall(GameObject* p_weapon, void*, void* p_owner)
{
	DecompThiscallFunctionVoid(&FireWeapon, p_weapon, p_owner);
	ThunderBallRadius(p_weapon) = 2.0f;
	WeaponField<LegoU32>(p_weapon, 0x214) = 0x801010ff;
	WeaponField<LegoU32>(p_weapon, 0x210) = 0x808080ff;
	WeaponField<LegoS32>(p_weapon, 0x1b8) = 0;
	ThunderBallMode(p_weapon) = 0;
}

// Slot +0x5c: deploys the ball on the owner's car, charging, with the fire
// button held; the charge loop starts.
// STUB: LEGORACERS2 0x0048f0d0
void __fastcall DeployWeaponThunderBall(GameObject* p_weapon, void*)
{
	WeaponField<LegoU32>(p_weapon, 0x184) = 5;
	ShowWeaponObject(p_weapon);
	LegoU32* hitFlags = ThunderBallHitFlags(p_weapon);
	for (LegoS32 index = 0; index < GetSessionRacerCount(); index++) {
		hitFlags[index] = 0;
	}
	ThunderBallCharge(p_weapon) = 0.0f;
	ThunderBallMode(p_weapon) = 2;
	ThunderBallButton(p_weapon) = 2;
	PlayWeaponSound(ThunderBallSound(p_weapon, e_thunderBallChargeSound));
	ThunderBallPosition(p_weapon) = *GetRacerMobilePosition(GetWeaponOwner(p_weapon));
	WeaponField<LegoFloat>(p_weapon, 0x1a8) = 1.2f;
	ThunderBallFade(p_weapon) = 0.0f;
}

// Slot +0x60: hides and stops the weapon.
// FUNCTION: LEGORACERS2 0x0048f190
void __fastcall StopWeaponThunderBall(GameObject* p_weapon, void*)
{
	HideWeaponObject(p_weapon);
	DecompThiscallFunctionVoid(&StopWeapon, p_weapon);
	ThunderBallMode(p_weapon) = 0;
}

LegoU32 __fastcall HitRacersInThunderBall(GameObject* p_weapon, void*, LegoS32 p_mode, LegoS32 p_strength);

// Slot +0x18. While the fire button is held the ball rides on the owner's car
// and charges (rumbling a person's controller); letting go after a second
// drops it where it is, letting go earlier keeps it on the car. After 4.5
// seconds, or when a dropped ball touches a racer, it explodes: a ball still
// held hits its own owner. The explosion then grows to a radius of 50,
// hitting every racer it reaches once, more weakly as it fades.
// STUB: LEGORACERS2 0x0048f1d0
LegoU32 __fastcall UpdateWeaponThunderBall(GameObject* p_weapon, void*, LegoFloat p_elapsed)
{
	LegoU32 result = DecompThiscallFunction(&UpdateWeapon, p_weapon, p_elapsed);
	LegoU32 hit = 0;
	LegoRacer* owner = GetWeaponOwner(p_weapon);
	const LegoU8* control = (const LegoU8*) ((LegoRacer*) owner)->GetCharacterControllerInput(0);
	LegoU8 buttons = control[1];
	InputDeviceRecord* device = GetRacerActiveInputDevice(owner);

	LegoFloat& charge = ThunderBallCharge(p_weapon);
	LegoFloat& radius = ThunderBallRadius(p_weapon);
	LegoFloat& fade = ThunderBallFade(p_weapon);
	LegoS32& mode = ThunderBallMode(p_weapon);
	LegoS32& button = ThunderBallButton(p_weapon);
	Vector3& position = ThunderBallPosition(p_weapon);

	if (button == 2 && (buttons & 8) == 0) {
		if (!(charge < 1.0f)) {
			PlayWeaponSound(ThunderBallSound(p_weapon, e_thunderBallDropSound));
			button = 1;
		}
		else {
			button = 0;
		}
	}
	charge += p_elapsed;
	Vector3& angles = WeaponField<Vector3>(p_weapon, 0x224);
	const Vector3& spin = WeaponField<Vector3>(p_weapon, 0x230);
	angles.m_x += spin.m_x;
	angles.m_y += spin.m_y;
	angles.m_z += spin.m_z;

	PhysicalLifecycleState* physical = GetWeaponPhysical(p_weapon);
	switch (mode) {
	case 2: {
		if (button != 1) {
			// Ride on the car, moving with it.
			GameObject* mobile = owner->m_mobile;
			Vector3 velocity = ((PhysicalLifecycleState*) ((LegoU8*) mobile + 0x58))->m_linearVelocity;
			position = *GetObjectPhysicalPosition(mobile);
			SetObjectPhysicalPosition(p_weapon, &position);
			physical->m_linearMomentum.m_x = velocity.m_x * physical->m_mass;
			physical->m_linearMomentum.m_y = velocity.m_y * physical->m_mass;
			physical->m_linearMomentum.m_z = velocity.m_z * physical->m_mass;
			physical->UpdateAndClampVelocities();
			LegoFloat rumble = charge * 0.5f / g_thunderBallLifetime;
			if (device != NULL) {
				StartDeviceRumble(device, rumble < 0.2f ? 0.2f : rumble);
			}
		}
		else {
			// Dropped: stay put and hit whoever touches it.
			if (device != NULL) {
				StopDeviceRumble(device);
			}
			SetObjectPhysicalPosition(p_weapon, &position);
			physical->m_linearMomentum.m_x = 0.0f;
			physical->m_linearMomentum.m_y = 0.0f;
			physical->m_linearMomentum.m_z = 0.0f;
			physical->UpdateAndClampVelocities();
			hit = HitRacersInThunderBall(p_weapon, NULL, mode, RoundWeaponValue(fade * 255.0f));
		}

		AudioSourceRecord* chargeSound = ThunderBallSound(p_weapon, e_thunderBallChargeSound);
		if (charge < 2.0f) {
			LegoFloat gain = charge * 0.25f + 0.5f;
			DecompThiscallVoid(&chargeSound->m_vtable->m_setPlaybackGains, chargeSound, gain, gain);
		}
		else {
			DecompThiscallVoid(&chargeSound->m_vtable->m_setPlaybackGains, chargeSound, 1.0f, 1.0f);
		}
		AudioSourceRecord* fireSound = ThunderBallSound(p_weapon, e_thunderBallFireSound);
		LegoFloat maximum = charge < 4.0f ? charge * 0.125f + 0.5f : 1.0f;
		DecompThiscallVoid(&chargeSound->m_vtable->m_setMaximumGain, chargeSound, maximum);
		DecompThiscallVoid(&fireSound->m_vtable->m_setMaximumGain, fireSound, maximum);

		FillThunderBallVertices(p_weapon, NULL, radius, 1);
		if (fade < 1.0f) {
			fade += 1.0f / ((LegoFloat) (LegoS32) g_simulationFrameRate * 2.0f);
		}
		if (fade > 1.0f) {
			fade = 1.0f;
		}
		radius += 0.005f;
		if (!(charge < g_thunderBallLifetime) || hit != 0) {
			if (device != NULL) {
				StopDeviceRumble(device);
			}
			mode = 3;
			charge = g_thunderBallLifetime;
		}
		return result;
	}
	case 3:
		// A ring in the ball's two explosion colours.
		((EffectsManager*) g_gameController.m_effectsManager)
			->m_explosions->AddRing(
				&WeaponField<Vector3>(p_weapon, 0x218),
				1.0f,
				15.0f,
				2.65f,
				0.0f,
				WeaponField<LegoU32>(p_weapon, 0x210),
				WeaponField<LegoU32>(p_weapon, 0x214),
				NULL
			);
		if (device != NULL) {
			JoltDevice(device, 1.0f);
		}
		PlayWeaponSound(ThunderBallSound(p_weapon, e_thunderBallFireSound));
		StopWeaponSound(ThunderBallSound(p_weapon, e_thunderBallChargeSound));
		if (button == 2) {
			HitRacer(owner, 6, 255.0f, NULL);
		}
		WeaponField<LegoU32>(p_weapon, 0x184) = 4;
		mode = 4;
		// Fall through.
	case 4: {
		FillThunderBallVertices(p_weapon, NULL, radius, 2);
		LegoFloat& growth = WeaponField<LegoFloat>(p_weapon, 0x1a8);
		radius += growth;
		growth *= 0.98f;
		if (radius > 50.0f) {
			CallWeaponStopSlot(p_weapon);
		}
		fade = 1.0f - radius * 0.02f;
		HitRacersInThunderBall(p_weapon, NULL, mode, RoundWeaponValue(fade * 255.0f));
		return result;
	}
	}
	return result;
}

// Hits every other racer whose car is inside the ball (once each), with kind
// 6 at p_strength (doubled before the explosion). Returns 1 if any was hit.
// STUB: LEGORACERS2 0x0048f710
LegoU32 __fastcall HitRacersInThunderBall(GameObject* p_weapon, void*, LegoS32 p_mode, LegoS32 p_strength)
{
	LegoU32 hit = 0;
	LegoU32* hitFlags = ThunderBallHitFlags(p_weapon);
	for (LegoS32 index = 0; index < GetSessionRacerCount(); index++) {
		LegoRacer* racer = GetSessionRacer(index);
		if (racer == NULL || racer == GetWeaponOwner(p_weapon)) {
			continue;
		}
		Vector3 offset = ThunderBallPosition(p_weapon);
		const Vector3* target = GetRacerMobilePosition(racer);
		offset.m_x -= target->m_x;
		offset.m_y -= target->m_y;
		offset.m_z -= target->m_z;
		LegoFloat distance =
			(LegoFloat) sqrt(offset.m_z * offset.m_z + offset.m_y * offset.m_y + offset.m_x * offset.m_x);
		if (distance > ThunderBallRadius(p_weapon) || hitFlags[index] != 0) {
			continue;
		}
		hitFlags[index] = 1;
		LegoFloat strength = (LegoFloat) p_strength;
		HitRacer(racer, 6, p_mode < 3 ? strength + strength : strength, NULL);
		hit = 1;
	}
	return hit;
}

// Scales the two material colours by the fade factor and writes the sphere's
// 17 x 17 vertices for the given radius. Mode 0 builds the sphere; modes 1
// and 2 rescale the vertices already written along their normals.
// STUB: LEGORACERS2 0x0048f850
void __fastcall FillThunderBallVertices(GameObject* p_weapon, void*, LegoFloat p_radius, LegoU32 p_mode)
{
	RendererVertexBuffer* vertices = WeaponField<RendererDrawPacketView*>(p_weapon, 0x1dc)->m_vertices;
	RendererAuxiliaryResourceRecord* record =
		g_displayRenderer->GetAuxiliaryResource(WeaponField<LegoS32>(p_weapon, 0x1e4));
	WeaponField<RendererAuxiliaryResourceRecord*>(p_weapon, 0x1e0) = record;
	LegoFloat fade = WeaponField<LegoFloat>(p_weapon, 0x1ac);
	const LegoFloat* firstColor = &WeaponField<LegoFloat>(p_weapon, 0x1f0);
	const LegoFloat* secondColor = &WeaponField<LegoFloat>(p_weapon, 0x200);
	LegoS32 component;
	for (component = 0; component < 4; component++) {
		record->m_color0[component] = firstColor[component] * fade;
	}
	fade = WeaponField<LegoFloat>(p_weapon, 0x1ac);
	record = WeaponField<RendererAuxiliaryResourceRecord*>(p_weapon, 0x1e0);
	for (component = 0; component < 4; component++) {
		record->m_color1[component] = secondColor[component] * fade;
	}

	const RendererVertexBufferDispatch* dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	if (DecompThiscall(&dispatch->m_lock, vertices, 0, 0x121, 1, 0) != 1) {
		return;
	}
	dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	DecompThiscallVoid(&dispatch->m_setCursor, vertices, 0);
	if (p_mode != 0) {
		// Rescale the existing sphere along its normals: mode 2 to the plain
		// radius, mode 1 with a ripple. The ripple raises each vertex by up
		// to an eighth of the radius in a triangle wave (period 16) that
		// steps along each ring, starts each ring at a random offset and
		// shifts by one every call; the poles stay level.
		LegoFloat inset = p_radius * 0.0625f;
		LegoFloat rippleStep = inset * 0.03125f;
		LegoS32 ripple = WeaponField<LegoS32>(p_weapon, 0x1b8);
		for (LegoS32 ring = 0; ring <= 0x10; ring++) {
			ripple &= 0xf;
			LegoS32 level;
			LegoBool32 wholeRing;
			if (ring == 0x10) {
				level = WeaponField<LegoS32>(p_weapon, 0x1b8);
				wholeRing = TRUE;
			}
			else {
				level = ripple;
				wholeRing = ring == 0;
			}
			for (LegoS32 point = 0; point <= 0x10; point++) {
				LegoS32 height = (point == 0x10 || wholeRing) ? level : ripple;
				if (height >= 8) {
					height = 0x10 - height;
				}
				dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
				Vector3 position = *DecompThiscall(&dispatch->m_getCurrentNormal, vertices);
				LegoFloat scale = p_mode == 2 ? p_radius : (LegoFloat) height * rippleStep + (p_radius - inset);
				position.m_x *= scale;
				position.m_y *= scale;
				position.m_z *= scale;
				dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
				DecompThiscallVoid(&dispatch->m_setCurrentPosition, vertices, &position);
				dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
				DecompThiscallVoid(&dispatch->m_advanceCursor, vertices);
				ripple = (ripple + 1) & 0xf;
			}
			GameIntegerRandom* random = &GetGameRandomState()->m_integerStreams[1];
			random->m_state = random->m_state * random->m_multiplier + random->m_increment;
			ripple += random->m_state & 7;
		}
		LegoS32& phase = WeaponField<LegoS32>(p_weapon, 0x1b8);
		phase++;
		if (phase > 0x10) {
			phase = 0;
		}
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(&dispatch->m_unlock, vertices, 1);
		return;
	}
	RendererTextureCoordinate coordinate;
	coordinate.m_v = 0.0f;
	for (LegoS32 row = 0; row <= 0x10; row++) {
		LegoFloat rowPosition = (LegoFloat) row;
		LegoFloat ringRadius = (LegoFloat) sin(rowPosition * g_thunderBallStackStep) * p_radius;
		coordinate.m_u = 0.0f;
		for (LegoS32 column = 0; column <= 0x10; column++) {
			LegoFloat angle = (LegoFloat) column * g_thunderBallSliceStep;
			Vector3 point;
			point.m_x = (LegoFloat) sin(angle) * ringRadius;
			point.m_y = -((LegoFloat) cos(g_thunderBallStackStep * rowPosition) * p_radius);
			point.m_z = -((LegoFloat) cos(angle) * ringRadius);
			dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&dispatch->m_setCurrentPosition, vertices, &point);
			point.Normalize();
			dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&dispatch->m_setCurrentNormal, vertices, &point);
			dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&dispatch->m_setCurrentTextureCoordinate, vertices, 0, &coordinate);
			dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&dispatch->m_advanceCursor, vertices);
			coordinate.m_u += 1.0f / 17.0f;
		}
		coordinate.m_v += 1.0f / 17.0f;
	}
	dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	DecompThiscallVoid(&dispatch->m_unlock, vertices, 1);
}

// Slot +0x30: queues the ball (sorted draw kind 5, which calls slot +0x34)
// unless it lies wholly behind one of the camera's view planes.
// Retail 0x0048fbf0. Not annotated: the address is inside the inventory entry
// at 0x0048f850.
void __fastcall QueueWeaponThunderBallDraw(GameObject* p_weapon, void*)
{
	const Vector3* position = &ThunderBallPosition(p_weapon);
	LegoFloat limit = -ThunderBallRadius(p_weapon);
	LegoU8* camera = (LegoU8*) g_unk0x00679ef0;
	LegoU8* end = *(LegoU8**) (camera + 0x300);
	for (LegoU8* plane = camera + 0x270; plane < end; plane += 0x0c) {
		const LegoFloat* normal = (const LegoFloat*) plane;
		const LegoFloat* point = (const LegoFloat*) (plane + 0x48);
		LegoFloat distance = (position->m_x - point[0]) * normal[0] + (position->m_y - point[1]) * normal[1] +
							 (position->m_z - point[2]) * normal[2];
		if (!(distance > limit)) {
			return;
		}
	}
	LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, position) - 10;
	if (sortKey < 0) {
		sortKey = 0;
	}
	QueueSortedDraw(5, NULL, p_weapon, sortKey);
}

// Slot +0x34, called back by the draw list: draws the sphere turned by its
// spin angles, on the owner's car while it rides there.
// Retail 0x0048fc80. Not annotated: the address is inside the inventory entry
// at 0x0048f850.
void __fastcall DrawWeaponThunderBall(GameObject* p_weapon, void*, LegoU32)
{
	Matrix3 rotation;
	rotation.FUN_004a4f60(&WeaponField<Vector3>(p_weapon, 0x224).m_x);
	Vector3 position;
	if (ThunderBallButton(p_weapon) != 1 && ThunderBallMode(p_weapon) < 3) {
		GameObjectModelBinding* binding = (GameObjectModelBinding*) GetWeaponOwner(p_weapon)->m_mobile->m_unk0x48;
		position.m_x = binding->m_position[0];
		position.m_y = binding->m_position[1];
		position.m_z = binding->m_position[2];
	}
	else {
		position = ThunderBallPosition(p_weapon);
	}
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_setWorldMatrix, g_displayRenderer, &rotation, &position);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(
		&renderer->m_drawRendererPacket,
		g_displayRenderer,
		WeaponField<RendererDrawPacketView*>(p_weapon, 0x1dc)
	);
}

// Physical-state slot +0x48: destroys the weapon through its physical state.
// Retail 0x0048fd20. Not annotated: the address is inside the inventory entry
// at 0x0048f850.
GameObject* __fastcall DestroyWeaponThunderBallLifecycle(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags)
{
	return DestroyWeaponThunderBall((GameObject*) ((LegoU8*) p_state - 0x58), NULL, p_flags);
}
