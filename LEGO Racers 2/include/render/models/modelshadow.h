#ifndef LR2_MODELSHADOW_H
#define LR2_MODELSHADOW_H

#include "decomp.h"
#include "math/vector3.h"
#include "types.h"

#include <stddef.h>

class WinFile;
struct ModelResource;

// One silhouette-candidate edge of a shadow volume (SHA0 chunk or generated
// by GenerateModelShadowData). RenderInitializedResource (0x004c6980) emits
// the edge as a volume side when exactly one of its faces points along the
// light direction; m_directions picks the vertex order for that face.
struct ModelShadowEdge {
	Vector3 m_vertices[2];  // 0x00
	LegoU16 m_directions[2]; // 0x18, 1: the face lists the edge reversed
	LegoS16 m_faces[2];      // 0x1c, indices into the face normals
	LegoU32 m_faceCount;     // 0x20, 1 or 2
};
DECOMP_SIZE_ASSERT(ModelShadowEdge, 0x24);
DECOMP_STATIC_ASSERT(offsetof(ModelShadowEdge, m_directions) == 0x18);
DECOMP_STATIC_ASSERT(offsetof(ModelShadowEdge, m_faces) == 0x1c);
DECOMP_STATIC_ASSERT(offsetof(ModelShadowEdge, m_faceCount) == 0x20);

// A model's shadow: stencil-volume edges and face normals when present
// (m_faceRecords != NULL), otherwise the projected texture rectangle
// m_center +/- (m_scaleX, m_scaleY) in the model's x/z plane.
struct ModelShadowData {
	// No shadow geometry yet, unit scale, the shared texture.
	ModelShadowData()
	{
		m_edgeRecords = NULL;
		m_faceRecords = NULL;
		m_edgeRecordCount = 0;
		m_faceRecordCount = 0;
		m_enabled = 1;
		m_scaleX = 1.0f;
		m_scaleY = 1.0f;
		m_center.m_x = 0.0f;
		m_center.m_y = 0.0f;
		m_center.m_z = 0.0f;
		m_textureId = -1;
		m_textureReferenceMask = 0;
		m_geometryReferenceMask = 0;
		m_referenceCount = 0;
	}
	ModelShadowData* CopySecondaryModelShadow(const ModelShadowData* p_source);
	ModelShadowEdge* m_edgeRecords;  // 0x00
	Vector3* m_faceRecords;          // 0x04, face normals
	LegoU32 m_edgeRecordCount;       // 0x08
	LegoU32 m_faceRecordCount;       // 0x0c
	LegoU32 m_enabled;               // 0x10
	LegoFloat m_scaleX;              // 0x14, half width of the projected rectangle
	LegoFloat m_scaleY;              // 0x18, half depth of the projected rectangle
	Vector3 m_center;                // 0x1c, projected rectangle centre (y unused)
	LegoS32 m_textureId;             // 0x28, -1: the shared shadow.tga
	LegoU32 m_textureReferenceMask;  // 0x2c
	LegoU32 m_geometryReferenceMask; // 0x30
	LegoU32 m_referenceCount;        // 0x34
};
DECOMP_SIZE_ASSERT(ModelShadowData, 0x38);
DECOMP_STATIC_ASSERT(offsetof(ModelShadowData, m_edgeRecords) == 0x00);
DECOMP_STATIC_ASSERT(offsetof(ModelShadowData, m_faceRecords) == 0x04);
DECOMP_STATIC_ASSERT(offsetof(ModelShadowData, m_edgeRecordCount) == 0x08);
DECOMP_STATIC_ASSERT(offsetof(ModelShadowData, m_faceRecordCount) == 0x0c);
DECOMP_STATIC_ASSERT(offsetof(ModelShadowData, m_enabled) == 0x10);
DECOMP_STATIC_ASSERT(offsetof(ModelShadowData, m_center) == 0x1c);
DECOMP_STATIC_ASSERT(offsetof(ModelShadowData, m_textureId) == 0x28);
DECOMP_STATIC_ASSERT(offsetof(ModelShadowData, m_textureReferenceMask) == 0x2c);
DECOMP_STATIC_ASSERT(offsetof(ModelShadowData, m_geometryReferenceMask) == 0x30);
DECOMP_STATIC_ASSERT(offsetof(ModelShadowData, m_referenceCount) == 0x34);


#endif // LR2_MODELSHADOW_H
