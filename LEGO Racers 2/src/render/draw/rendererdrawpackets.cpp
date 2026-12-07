#include "math/floatround.h"
#include "math/matrix3.h"
#include "math/vector3.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/draw/rendererdrawpacketview.h"
#include "render/pipeline/renderertexturemanager.h"

#include <math.h>
#include <stddef.h>

extern HRESULT g_clearBuffersResult;

// GLOBAL: LEGORACERS2 0x0067bd60
LegoFloat g_dotProductPacketAngle;

// GLOBAL: LEGORACERS2 0x0067bd64
LegoFloat g_textureAnimationPacketAngle;

namespace
{
typedef void(__fastcall* PacketSetValue)(DisplayRenderer*, void*, LegoU32);
typedef void(__fastcall* PacketAction)(DisplayRenderer*, void*);

struct RendererDrawPacketDispatch {
	undefined m_unk0x00[0xc0];
	PacketSetValue m_setColorOverride;
	PacketAction m_disableColorOverride;
	PacketSetValue m_setAlphaBlendMode;
	undefined m_unk0xcc[4];
	PacketAction m_clearBlendModeOverride;
};

DECOMP_STATIC_ASSERT(offsetof(RendererDrawPacketDispatch, m_setColorOverride) == 0xc0);
DECOMP_STATIC_ASSERT(offsetof(RendererDrawPacketDispatch, m_setAlphaBlendMode) == 0xc8);
DECOMP_STATIC_ASSERT(offsetof(RendererDrawPacketDispatch, m_clearBlendModeOverride) == 0xd0);

// GLOBAL: LEGORACERS2 0x00536bac
const D3DPRIMITIVETYPE k_drawPacketPrimitiveTypes[6] = {
	D3DPT_TRIANGLELIST,
	D3DPT_TRIANGLESTRIP,
	D3DPT_TRIANGLEFAN,
	D3DPT_LINELIST,
	D3DPT_LINESTRIP,
	D3DPT_POINTLIST,
};

inline LegoU8 ScaleMaterialChannel(LegoFloat p_value)
{
	volatile LegoFloat stored = p_value * 255.0f;
	LegoS32 rounded;
	// The retail conversion is FISTP and follows the active x87 rounding mode.
	// clang-format off
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld stored
		fistp rounded
	}
#else
	rounded = RoundToNearestEvenInt(stored);
#endif
	// clang-format on
	return (LegoU8) rounded;
}

inline LegoU8 PackSignedDirectionChannel(LegoFloat p_value)
{
	volatile LegoFloat stored = p_value * 127.0f + 128.0f;
	LegoS32 rounded;
	// The retail conversion is FISTP and follows the active x87 rounding mode.
	// clang-format off
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld stored
		fistp rounded
	}
#else
	rounded = RoundToNearestEvenInt(stored);
#endif
	// clang-format on
	return (LegoU8) rounded;
}

inline RendererDefaultSlot* FindPacketDefaultSlot(RendererDefaultRecord* p_defaults, LegoS32 p_value)
{
	for (LegoS16 index = 0; index < (LegoS16) p_defaults->m_unk0x04; index++) {
		if ((LegoS32) p_defaults->m_slots[index].m_value == p_value) {
			return &p_defaults->m_slots[index];
		}
	}
	return NULL;
}

} // namespace

// STUB: LEGORACERS2 0x004dcf30
void DisplayRenderer::PrepareDrawPacketState(RendererDrawPacketView* p_packet)
{
	RendererAuxiliaryResourceRecord* resource = &m_auxiliaryResources[(LegoS32) p_packet->m_auxiliaryRecord];
	D3DMATERIAL8* material = (D3DMATERIAL8*) ((BYTE*) this + 0x24528);
	const RendererDrawPacketDispatch* dispatch = (const RendererDrawPacketDispatch*) m_vtable;

	if (m_textureTransformsEnabled == 1) {
		for (LegoU32 i = 0; i < 9; i++) {
			m_textureTransforms[i].m_used = 0;
		}
		m_textureTransformsEnabled = 0;
	}

	if (resource->m_callback != NULL) {
		typedef void(__cdecl * ResourceCallback)(RendererAuxiliaryResourceRecord*, LegoU32);
		((ResourceCallback) resource->m_callback)(resource, 0);
	}

	resource->CopyToDeviceMaterial(material);
	if (m_colorOverrideEnabled == 1) {
		material->Power = 0.0f;
		material->Diffuse.r = m_colorOverride[0];
		material->Diffuse.g = m_colorOverride[1];
		material->Diffuse.b = m_colorOverride[2];
		material->Diffuse.a = m_colorOverride[3];
		material->Ambient.r = m_colorOverride[0];
		material->Ambient.g = m_colorOverride[1];
		material->Ambient.b = m_colorOverride[2];
		material->Ambient.a = m_colorOverride[3];
		material->Emissive.r = m_colorOverride[0];
		material->Emissive.g = m_colorOverride[1];
		material->Emissive.b = m_colorOverride[2];
		material->Emissive.a = m_colorOverride[3];

		if (m_cachedRenderStates[0x94] != 0) {
			m_cachedRenderStates[0x94] = 0;
			m_device->SetRenderState((D3DRENDERSTATETYPE) 0x94, 0);
		}
		if (m_cachedRenderStates[0x8d] != 0) {
			m_cachedRenderStates[0x8d] = 0;
			m_device->SetRenderState((D3DRENDERSTATETYPE) 0x8d, 0);
		}
	}

	m_device->SetMaterial(material);
	LegoU32 specularEnable = material->Power == 0.0f ? 0 : m_unk0xc6270;
	if (m_cachedRenderStates[0x1d] != specularEnable) {
		m_cachedRenderStates[0x1d] = specularEnable;
		m_device->SetRenderState(D3DRS_SPECULARENABLE, specularEnable);
	}
	dispatch->m_setAlphaBlendMode(this, NULL, resource->m_mode);
}

// STUB: LEGORACERS2 0x004dd460
void DisplayRenderer::DrawRendererPacket(RendererDrawPacketView* p_packet)
{
	RendererVertexBuffer* vertices = p_packet->m_vertices;
	RendererIndexBuffer* indices = p_packet->m_indices;
	const RendererDrawPacketDispatch* dispatch = (const RendererDrawPacketDispatch*) m_vtable;
	const LegoU16 flags = p_packet->m_flags;
	RenderIndexBufferHandle deviceIndices;

	m_currentDrawFlags = flags;
	if ((flags & 0x0100) != 0) {
		SetCachedRenderState((D3DRENDERSTATETYPE) 0x88, 0);
	}
	if ((flags & 0xfeff) != 0) {
		if ((flags & 0x0020) != 0) {
			SetCachedRenderState((D3DRENDERSTATETYPE) 0x16, 1);
		}
		if ((flags & 0x0040) != 0) {
			SetCachedRenderState((D3DRENDERSTATETYPE) 0x89, 0);
		}
		if ((flags & 0x0008) != 0) {
			SetCachedRenderState((D3DRENDERSTATETYPE) 0x17, 8);
		}
		if ((flags & 0x0010) != 0) {
			SetCachedRenderState((D3DRENDERSTATETYPE) 0x0e, 0);
		}
		if ((flags & 0x0001) != 0) {
			SetCachedRenderState((D3DRENDERSTATETYPE) 0x2f, 2);
		}
		if ((flags & 0x0200) != 0) {
			SetCachedRenderState((D3DRENDERSTATETYPE) 0x94, 1);
			SetCachedRenderState((D3DRENDERSTATETYPE) 0x8d, 1);
		}
	}

	PrepareDrawPacketState(p_packet);
	RendererVertexStorage* vertexStorage = vertices->m_storage;
	const RendererVertexBufferDispatch* vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	const RendererIndexBufferDispatch* indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
	const LegoS32 baseVertex = vertices->m_baseVertex;
	const LegoU32 vertexFormat = vertexStorage->m_format;
	const LegoU32 stride = DecompThiscall(&vertexDispatch->m_getStride, vertices);
	if (m_cachedStreamBuffer != vertexStorage->m_deviceBuffer) {
		m_cachedStreamBuffer = vertexStorage->m_deviceBuffer;
		m_device->SetStreamSource(0, vertexStorage->m_deviceBuffer, stride);
		if (m_cachedVertexShader != vertexFormat) {
			m_cachedVertexShader = vertexFormat;
			m_device->SetVertexShader(vertexFormat);
		}
	}
	deviceIndices = DecompThiscall(&indexDispatch->m_getDeviceBuffer, indices);
	m_device->SetIndices(deviceIndices, baseVertex);

	if ((p_packet->m_flags & 0x0004) == 0) {
		if ((p_packet->m_defaults.m_unk0x00 & 8) != 0) {
			this->ApplySpecialDrawPacketEffect(p_packet);
		}
		RendererSubrecordGroup* group = m_textureStageManager.FindSubrecordGroup(p_packet->m_defaults.m_unk0x00);
		if (group != NULL) {
			for (LegoS32 index = 0; index < (LegoS32) group->m_unk0xc0; index++) {
				if (m_textureStageManager.ApplyStagePlanSubrecord(&p_packet->m_defaults, index) == 1) {
					g_clearBuffersResult = m_device->DrawIndexedPrimitive(
						k_drawPacketPrimitiveTypes[indices->m_unk0x0c],
						0,
						p_packet->m_vertexCount,
						0,
						p_packet->m_primitiveCount
					);
				}
			}
		}
	}

	if ((p_packet->m_flags & 0x0002) != 0) {
		RendererAuxiliaryResourceRecord* resource = &m_auxiliaryResources[p_packet->m_auxiliaryRecord];
		const LegoU32 color = (LegoU32) ScaleMaterialChannel(resource->m_scaledColor1[0]) |
							  ((LegoU32) ScaleMaterialChannel(resource->m_scaledColor1[1]) << 8) |
							  ((LegoU32) ScaleMaterialChannel(resource->m_scaledColor1[2]) << 16) |
							  ((LegoU32) ScaleMaterialChannel(1.0f - resource->m_modeFactor) << 24);
		DecompThiscallVoid(&dispatch->m_setColorOverride, this, color);
		SetCachedRenderState((D3DRENDERSTATETYPE) 8, 2);
		PrepareDrawPacketState(p_packet);
		BindMappedTexture(-1);
		g_clearBuffersResult = m_device->DrawIndexedPrimitive(
			k_drawPacketPrimitiveTypes[indices->m_unk0x0c],
			0,
			p_packet->m_vertexCount,
			0,
			p_packet->m_primitiveCount
		);
		DecompThiscallVoid(&dispatch->m_disableColorOverride, this);
		DecompThiscallVoid(&dispatch->m_clearBlendModeOverride, this);
		SetCachedRenderState((D3DRENDERSTATETYPE) 8, m_fillMode);
	}

	if (m_currentDrawFlags != 0) {
		const LegoU16 currentFlags = m_currentDrawFlags;
		if ((currentFlags & 0x0020) != 0) {
			SetCachedRenderState((D3DRENDERSTATETYPE) 0x16, 3 - (m_clockwiseCulling != 0));
		}
		if ((currentFlags & 0x0040) != 0) {
			SetCachedRenderState((D3DRENDERSTATETYPE) 0x89, 1);
		}
		if ((currentFlags & 0x0008) != 0) {
			SetCachedRenderState((D3DRENDERSTATETYPE) 0x17, 4);
		}
		if ((currentFlags & 0x0010) != 0) {
			SetCachedRenderState((D3DRENDERSTATETYPE) 0x0e, 1);
		}
		if (((currentFlags & 0x0001) != 0) && m_cachedRenderStates[0x2f] != 0) {
			SetCachedRenderState((D3DRENDERSTATETYPE) 0x2f, 0);
		}
		if ((currentFlags & 0x0200) != 0) {
			if (m_cachedRenderStates[0x94] != 0) {
				SetCachedRenderState((D3DRENDERSTATETYPE) 0x94, 0);
			}
			SetCachedRenderState((D3DRENDERSTATETYPE) 0x8d, 0);
		}
	}
	SetCachedRenderState((D3DRENDERSTATETYPE) 0x88, 1);
}

// STUB: LEGORACERS2 0x004dd900
void DisplayRenderer::DrawIndexedPacket(RendererDrawPacketView* p_packet)
{
	RendererVertexBuffer* vertices = p_packet->m_vertices;
	RendererVertexStorage* storage = vertices->m_storage;
	RenderVertexBufferHandle deviceVertices = storage->m_deviceBuffer;
	LegoS32 baseVertex = vertices->m_baseVertex;
	const RendererVertexBufferDispatch* vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	LegoU32 stride = DecompThiscall(&vertexDispatch->m_getStride, vertices);
	RendererIndexBuffer* indexBuffer = p_packet->m_indices;
	const RendererIndexBufferDispatch* indexDispatch = (const RendererIndexBufferDispatch*) indexBuffer->m_vtable;
	LegoU32 vertexFormat = storage->m_format;

	if (m_cachedStreamBuffer != deviceVertices) {
		m_cachedStreamBuffer = deviceVertices;
		m_device->SetStreamSource(0, deviceVertices, stride);
		if (m_cachedVertexShader != vertexFormat) {
			m_cachedVertexShader = vertexFormat;
			m_device->SetVertexShader(vertexFormat);
		}
	}
	RenderIndexBufferHandle indices = DecompThiscall(&indexDispatch->m_getDeviceBuffer, indexBuffer);
	m_device->SetIndices(indices, baseVertex);

	g_clearBuffersResult = m_device->DrawIndexedPrimitive(
		k_drawPacketPrimitiveTypes[indexBuffer->m_unk0x0c],
		0,
		p_packet->m_vertexCount,
		0,
		p_packet->m_primitiveCount
	);
}

// STUB: LEGORACERS2 0x004de990
void DisplayRenderer::ApplySpecialDrawPacketEffect(RendererDrawPacketView* p_packet)
{
	RendererVertexBuffer* vertices = p_packet->m_vertices;
	const RendererVertexBufferDispatch* dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	Matrix3 world;

	if (SupportsDotProduct3() == 1) {
		// The dot3 path turns the normals by the transposed world rotation.
		world.m_values[0][0] = m_worldTransform.m[0][0];
		world.m_values[0][1] = m_worldTransform.m[1][0];
		world.m_values[0][2] = m_worldTransform.m[2][0];
		world.m_values[1][0] = m_worldTransform.m[0][1];
		world.m_values[1][1] = m_worldTransform.m[1][1];
		world.m_values[1][2] = m_worldTransform.m[2][1];
		world.m_values[2][0] = m_worldTransform.m[0][2];
		world.m_values[2][1] = m_worldTransform.m[1][2];
		world.m_values[2][2] = m_worldTransform.m[2][2];
		const LegoS32 vertexCount = DecompThiscall(&dispatch->m_getCount, vertices);
		Vector3 direction;
		direction.m_x = (LegoFloat) sin(g_dotProductPacketAngle);
		direction.m_y = 1.0f;
		direction.m_z = (LegoFloat) cos(g_dotProductPacketAngle);
		direction.Normalize();

		g_dotProductPacketAngle += 0.02f;

		// The light turns from straight up towards the animated direction.
		Vector3 up;
		up.m_x = 0.0f;
		up.m_y = 1.0f;
		up.m_z = 0.0f;
		Matrix3 rotation;
		rotation.SetMatrixFromTwoVectors(&up, &direction);
		Matrix3 combined;
		combined.FUN_004a4ea0(&rotation, &world);

		DecompThiscallVoid(&dispatch->m_setBufferPolicy, vertices, 1);
		if (DecompThiscall(&dispatch->m_lock, vertices, 0, vertexCount, 0, 0) == 1) {
			DecompThiscallVoid(&dispatch->m_setCursor, vertices, 0);
			for (LegoS32 index = 0; index < vertexCount; index++) {
				// Dot3 lighting: the vertex normal, turned into the light's frame, becomes the colour.
				Vector3* normal = DecompThiscall(&dispatch->m_getCurrentNormal, vertices);
				Vector3 transformed = *normal;
				transformed.FUN_004a4e00(&combined);

				LegoU32 color = (LegoU32) p_packet & 0xff000000;
				color |= (LegoU32) PackSignedDirectionChannel(transformed.m_y);
				color |= (LegoU32) PackSignedDirectionChannel(transformed.m_z) << 8;
				color |= (LegoU32) PackSignedDirectionChannel(transformed.m_x) << 16;
				DecompThiscallVoid(&dispatch->m_setCurrentColor, vertices, &color);
				DecompThiscallVoid(&dispatch->m_advanceCursor, vertices);
			}
			DecompThiscallVoid(&dispatch->m_unlock, vertices, 1);
		}
		DecompThiscallVoid(&dispatch->m_setBufferPolicy, vertices, 0);
		return;
	}

	RendererDefaultRecord* defaults = &p_packet->m_defaults;
	RendererDefaultSlot* coordinateSource = FindPacketDefaultSlot(defaults, 0);
	RendererDefaultSlot* textureSlot = FindPacketDefaultSlot(defaults, 3);
	// Stage 15 means "no stage" (also used when the slot is missing).
	const LegoU32 sourceStage = coordinateSource != NULL ? coordinateSource->m_kind & 0x0f : 0x0f;
	const LegoU32 targetStage = textureSlot != NULL ? textureSlot->m_kind & 0x0f : 0x0f;

	// The texture path turns the light direction by the world rotation as stored.
	world.m_values[0][0] = m_worldTransform.m[0][0];
	world.m_values[1][0] = m_worldTransform.m[1][0];
	world.m_values[2][0] = m_worldTransform.m[2][0];
	world.m_values[0][1] = m_worldTransform.m[0][1];
	world.m_values[1][1] = m_worldTransform.m[1][1];
	world.m_values[2][1] = m_worldTransform.m[2][1];
	world.m_values[0][2] = m_worldTransform.m[0][2];
	world.m_values[1][2] = m_worldTransform.m[1][2];
	world.m_values[2][2] = m_worldTransform.m[2][2];
	if (sourceStage == 0x0f || targetStage == 0x0f || p_packet->m_payload == NULL) {
		return;
	}

	const LegoS16 textureMapIndex = (LegoS16) textureSlot->m_mask;
	const LegoU32 textureRecordIndex = m_textureIndexMap[textureMapIndex];
	const RendererTextureRecord* texture = &m_textureRecords[textureRecordIndex];
	const LegoFloat inverseWidth = 1.0f / (LegoFloat) texture->m_width;
	const LegoFloat inverseHeight = 1.0f / (LegoFloat) texture->m_height;

	Vector3 direction;
	direction.m_x = (LegoFloat) sin(g_textureAnimationPacketAngle);
	direction.m_y = 1.0f;
	direction.m_z = (LegoFloat) cos(g_textureAnimationPacketAngle);
	direction.Normalize();
	direction.FUN_004a4e00(&world);
	g_textureAnimationPacketAngle += 0.002f;

	if (DecompThiscall(&dispatch->m_lock, vertices, 0, p_packet->m_vertexCount, 0, 0) == 1) {
		DecompThiscallVoid(&dispatch->m_setCursor, vertices, 0);
		const LegoFloat* input = (const LegoFloat*) p_packet->m_payload;
		for (LegoU32 index = 0; index < p_packet->m_vertexCount; index++) {
			const LegoFloat rotatedU = direction.m_z * input[2] + direction.m_y * input[1] + direction.m_x * input[0];
			const LegoFloat rotatedV = direction.m_z * input[5] + direction.m_y * input[4] + direction.m_x * input[3];
			RendererTextureCoordinate* base =
				DecompThiscall(&dispatch->m_getCurrentTextureCoordinate, vertices, sourceStage);
			RendererTextureCoordinate output;
			output.m_u = rotatedU * inverseWidth + base->m_u;
			output.m_v = rotatedV * inverseHeight + base->m_v;
			DecompThiscallVoid(&dispatch->m_setCurrentTextureCoordinate, vertices, targetStage, &output);
			DecompThiscallVoid(&dispatch->m_advanceCursor, vertices);
			input += 6;
		}
		DecompThiscallVoid(&dispatch->m_unlock, vertices, 1);
	}
}
