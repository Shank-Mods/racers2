#ifndef LR2_GAMEOBJECTVIEW_H
#define LR2_GAMEOBJECTVIEW_H

#include "decomp.h"
#include "math/vector3.h"
#include "types.h"

#include <stddef.h>

// The view part of a camera game object (the controller, preview and menu
// cameras): its place, projection, viewport and the frustum planes the
// culling tests read. Only the members the recovered code uses are named.
struct GameObjectView {
	void UpdateGameObjectRenderGeometry();
	void SetGameObjectViewport(LegoS32 p_left, LegoS32 p_top, LegoS32 p_width, LegoS32 p_height);

	undefined m_opaque0x000[0x188];
	Vector3 m_position;         // 0x188
	LegoFloat m_orientation[4]; // 0x194
	LegoFloat m_viewScale;      // 0x1a4
	LegoFloat m_nearPlane;      // 0x1a8
	LegoFloat m_farPlane;       // 0x1ac
	LegoS32 m_viewportLeft;     // 0x1b0
	LegoS32 m_viewportTop;      // 0x1b4
	LegoS32 m_projectionWidth;       // 0x1b8, the viewport width
	LegoS32 m_projectionHeight;      // 0x1bc, the viewport height
	LegoU32 m_geometryUsable;        // 0x1c0
	LegoU32 m_viewportIndex;         // 0x1c4
	LegoS32 m_shadowState;           // 0x1c8
	LegoU32 m_updateProjectionRatio; // 0x1cc
	LegoFloat m_horizontalFov;       // 0x1d0
	LegoFloat m_verticalFov;         // 0x1d4
	Vector3 m_frontPlaneNormal;      // 0x1d8
	Vector3 m_frustumNormals[4];     // 0x1e4
	Vector3 m_backPlaneNormal;       // 0x214
	Vector3 m_frontPlanePoint;       // 0x220
	Vector3 m_frustumPoints[4];      // 0x22c
	Vector3 m_backPlanePoint;        // 0x25c
	undefined m_opaque0x268[0x08];
	Vector3 m_cullingNormals[5]; // 0x270
	undefined m_opaque0x2ac[0x0c];
	Vector3 m_cullingPoints[5]; // 0x2b8
	undefined m_opaque0x2f4[0x0c];
	LegoU32 m_cullingPlanePointer; // 0x300
	LegoU32 m_cullingPlaneCount;   // 0x304
	undefined m_opaque0x308[0x0c];
	LegoU32 m_projectionMode;             // 0x314
	LegoFloat m_alternateProjectionScale; // 0x318
	LegoFloat m_orthographicScale;        // 0x31c
};

DECOMP_STATIC_ASSERT(offsetof(GameObjectView, m_position) == 0x188);
DECOMP_STATIC_ASSERT(offsetof(GameObjectView, m_viewportLeft) == 0x1b0);
DECOMP_STATIC_ASSERT(offsetof(GameObjectView, m_projectionWidth) == 0x1b8);
DECOMP_STATIC_ASSERT(offsetof(GameObjectView, m_viewportIndex) == 0x1c4);
DECOMP_STATIC_ASSERT(offsetof(GameObjectView, m_frontPlaneNormal) == 0x1d8);
DECOMP_STATIC_ASSERT(offsetof(GameObjectView, m_frustumNormals) == 0x1e4);
DECOMP_STATIC_ASSERT(offsetof(GameObjectView, m_frontPlanePoint) == 0x220);
DECOMP_STATIC_ASSERT(offsetof(GameObjectView, m_cullingNormals) == 0x270);
DECOMP_STATIC_ASSERT(offsetof(GameObjectView, m_cullingPoints) == 0x2b8);
DECOMP_STATIC_ASSERT(offsetof(GameObjectView, m_projectionMode) == 0x314);

#endif // LR2_GAMEOBJECTVIEW_H
