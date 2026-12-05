#include "memory/memoryblock.h"
#include "memory/memoryheap.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"

#include <math.h>
#include <new.h>
#include <string.h>

// Builds a textured sphere as one triangle strip and returns its draw packet
// through p_packet. The sphere has 2 * p_detail slices around and p_detail
// (rounded down to even) stacks from bottom to top; u runs 0..p_uScale around
// and v runs 0..1 upward. The strip covers two stacks per pass, one forward
// and one backward, each ending in a repeated index.
//
// If the index buffer cannot be locked the vertex buffer is left locked, as
// in retail; the packet is handed to the renderer either way. The routine is a DisplayRenderer method that reaches the
// renderer through the global, not through its receiver.
// STUB: LEGORACERS2 0x004be8d0
void DisplayRenderer::BuildRendererShellPacket(RendererDrawPacketView** p_packet, LegoS32 p_material, LegoS32 p_texture, LegoS32 p_detail, LegoFloat p_radius, LegoFloat p_uScale)
{
	LegoFloat ringRadius;
	LegoS32 slices = p_detail + p_detail;
	LegoS32 stacks = p_detail & ~1;
	LegoS32 indexCount = (slices + slices + 3) * stacks;
	LegoS32 ring = slices + 1;
	LegoS32 vertexCount = (stacks + 1) * ring;

	RendererDrawPacketView* packet = (RendererDrawPacketView*) AllocateHeapMemory(sizeof(RendererDrawPacketView));
	if (packet != NULL) {
		packet->m_auxiliaryRecord = 0;
		packet->m_primitiveCount = 0;
		packet->m_vertexCount = 0;
		packet->m_flags = 0;
		packet->m_payload = NULL;
		packet->m_vertices = NULL;
		packet->m_indices = NULL;
		new (&packet->m_defaults) RendererDefaultRecord;
	}
	*p_packet = packet;
	packet->m_auxiliaryRecord = (LegoS16) p_material;
	(*p_packet)->m_primitiveCount = (LegoU16) (indexCount - 3);
	(*p_packet)->m_vertexCount = (LegoU16) vertexCount;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	(*p_packet)->m_vertices = DecompThiscall(&renderer->m_createVertexBuffer, g_displayRenderer, 0xb, vertexCount, 1, 0);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	(*p_packet)->m_indices = DecompThiscall(&renderer->m_createIndexBuffer, g_displayRenderer, 1, indexCount);
	RendererDefaultRecord* defaults = &(*p_packet)->m_defaults;
	defaults->m_unk0x00 = 0;
	defaults->m_unk0x04 = 0;
	defaults->m_unk0x07 = 1;
	defaults = &(*p_packet)->m_defaults;
	if ((LegoS16) defaults->m_unk0x04 < 4) {
		RendererDefaultSlot* slot = &defaults->m_slots[(LegoS16) defaults->m_unk0x04];
		defaults->m_unk0x04 += 1;
		slot->m_value = 0;
		slot->m_mask = (LegoU16) p_texture;
		slot->m_kind = 0;
		slot->m_flags = 3;
		defaults->m_unk0x00 |= 1;
	}

	RendererVertexBuffer* vertices = (*p_packet)->m_vertices;
	const RendererVertexBufferDispatch* vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	if (DecompThiscall(&vertexDispatch->m_lock, vertices, 0, vertexCount, 1, 0) == 1) {
		LegoFloat sliceCount = (LegoFloat) slices;
		LegoFloat sliceStep = (3.14159274f + 3.14159274f) / sliceCount;
		vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		LegoFloat stackCount = (LegoFloat) stacks;
		LegoFloat stackStep = 3.14159274f / stackCount;
		DecompThiscallVoid(&vertexDispatch->m_setCursor, vertices, 0);
		for (LegoS32 stack = 0; stack <= stacks; stack++) {
			LegoFloat stackPosition = (LegoFloat) stack;
			LegoFloat elevation = stackPosition * stackStep;
			ringRadius = (LegoFloat) sin(elevation) * p_radius;
			LegoFloat height = -((LegoFloat) cos(elevation) * p_radius);
			LegoS32 slice = 0;
			LegoFloat v = stackPosition / stackCount;
			while (slice <= slices) {
				LegoFloat slicePosition = (LegoFloat) slice;
				LegoFloat angle = sliceStep * slicePosition;
				Vector3 point;
				point.m_y = height;
				point.m_x = (LegoFloat) sin(angle) * ringRadius;
				point.m_z = -((LegoFloat) cos(angle) * ringRadius);
				vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
				DecompThiscallVoid(&vertexDispatch->m_setCurrentPosition, vertices, &point);
				point.Normalize();
				vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
				DecompThiscallVoid(&vertexDispatch->m_setCurrentNormal, vertices, &point);
				RendererTextureCoordinate coordinate;
				coordinate.m_v = v;
				coordinate.m_u = slicePosition / sliceCount * p_uScale;
				vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
				DecompThiscallVoid(&vertexDispatch->m_setCurrentTextureCoordinate, vertices, 0, &coordinate);
				vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
				DecompThiscallVoid(&vertexDispatch->m_advanceCursor, vertices);
				slice++;
			}
		}

		RendererIndexBuffer* indices = (*p_packet)->m_indices;
		const RendererIndexBufferDispatch* indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
		if (DecompThiscall(&indexDispatch->m_lock, indices, 0, indexCount, 1) == 1) {
			LegoS32 count;
			LegoU16 lower;
			LegoU16* scratch;
			LegoU32 bytes = indexCount * 2;
			LegoU16 upper = (LegoU16) ring;
			scratch = (LegoU16*) GetMemoryHeap()->AllocateFromEnd(bytes, "Temp indices");
			LegoU16* output = scratch;
			lower = 0;
			for (LegoS32 pass = stacks >> 1; pass > 0; pass--) {
				count = ring;
				while (count > 0) {
					count--;
					*output++ = lower++;
					*output++ = upper++;
				}
				upper--;
				*output = output[-1];
				output++;
				count = ring;
				lower = (LegoU16) (ring + upper);
				while (count > 0) {
					*output++ = upper--;
					*output++ = lower--;
					count--;
				}
				++lower;
				*output = output[-1];
				upper = (LegoU16) (ring + lower);
				output += 1;
			}
			CopyMemoryBlock(indices->m_writtenEnd, scratch, bytes);
			indices->m_writtenEnd += bytes;
			GetMemoryHeap()->Free(scratch);
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_unlock, vertices, 1);
			indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
			DecompThiscallVoid(&indexDispatch->m_unlock, indices, 1, 1);
		}
	}

	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_prepareDrawPlan, g_displayRenderer, (RendererStagePlanRequest*) *p_packet);
}
