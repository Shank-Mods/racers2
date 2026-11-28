#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "game/weapons/weaponcommon.h"
#include "memory/memoryheap.h"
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

// Retail 0x00576f20 and 0x00576a48, set by start-up initialisers at 0x0048e4a0
// and 0x0048e4d0: a sixteenth of a full turn and of a half turn.
static LegoFloat g_thunderBallSliceStep = (3.14159274f + 3.14159274f) * 0.0625f;
static LegoFloat g_thunderBallStackStep = 3.14159274f * 0.0625f;

void __fastcall FillThunderBallVertices(GameObject*, void*, LegoFloat, LegoU32);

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
		FillThunderBallVertices(p_weapon, NULL, p_weapon->m_unk0x50, 0);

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
			memcpy(indices->m_writtenEnd, scratch, 0xc00);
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
				DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) names[index]->m_data);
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
	InitializeWeapon(p_weapon, NULL);
	p_weapon->m_flags &= 0xffe01fff;
}

// Scales the two material colours by the fade factor and writes the sphere's
// 17 x 17 vertices for the given radius. Only the path for p_mode 0 is
// recovered; the other path (retail 0x0048fa92 onward) stops the game.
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
		ReportUnfinishedFunction(0x0048fa92);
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
