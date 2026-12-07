#include "game/objects/gameobjectview.h"

#include "game/objects/gameobjectrenderprep.h"
#include "math/matrix3.h"
#include "math/vector3.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"

#include <math.h>
#include <stddef.h>

namespace
{

const LegoFloat kPi = 3.1415927410125732f;
const LegoFloat kDegreesToRadians = 0.0055555556900799274f;

} // namespace

// STUB: LEGORACERS2 0x004ba3b0
void GameObjectView::UpdateGameObjectRenderGeometry()
{
	DisplayRenderer* renderer = g_displayRenderer;
	const RendererMainDispatch* dispatch = (const RendererMainDispatch*) renderer->m_vtable;
	LegoFloat halfAngle;
	LegoFloat horizontalAspect;
	LegoFloat verticalAspect;
	Matrix3 orientation;

	m_geometryUsable = 1;
	if (m_projectionHeight < m_projectionWidth || m_alternateProjectionScale == 0.0f) {
		m_horizontalFov = kPi * m_viewScale * kDegreesToRadians;
		halfAngle = tan(m_horizontalFov * 0.5f);
		verticalAspect = (LegoFloat) m_projectionHeight / (LegoFloat) m_projectionWidth;
		m_verticalFov = (LegoFloat) (atan(verticalAspect * halfAngle) * 2.0);
	}
	else {
		m_verticalFov = kPi * m_viewScale * kDegreesToRadians;
		halfAngle = tan(m_verticalFov * 0.5f);
		horizontalAspect = (LegoFloat) m_projectionWidth / (LegoFloat) m_projectionHeight;
		m_horizontalFov = (LegoFloat) (atan(horizontalAspect * halfAngle) * 2.0);
	}

	DecompThiscallVoid(&dispatch->m_selectViewport, renderer, m_viewportIndex);
	orientation.FUN_004a4d30(m_orientation);

	m_frontPlaneNormal.m_x = 0.0f;
	m_frontPlaneNormal.m_y = 0.0f;
	m_frontPlaneNormal.m_z = 1.0f;
	m_backPlaneNormal.m_x = 0.0f;
	m_backPlaneNormal.m_y = 0.0f;
	m_backPlaneNormal.m_z = -1.0f;
	m_frontPlanePoint.m_x = 0.0f;
	m_frontPlanePoint.m_y = 0.0f;
	m_frontPlanePoint.m_z = m_nearPlane;
	m_backPlanePoint.m_x = 0.0f;
	m_backPlanePoint.m_y = 0.0f;
	m_backPlanePoint.m_z = m_farPlane;

	if (m_projectionMode != 0) {
		// Inward normals of the four side planes in view space: the left and
		// right planes lean by half the horizontal field of view, the top and
		// bottom planes by half the vertical one (retail 0x004ba457..0x004ba482
		// stores half of +0x1d0 for the X planes and half of +0x1d4 for Y).
		LegoFloat halfHorizontal = m_horizontalFov * 0.5f;
		LegoFloat halfVertical = m_verticalFov * 0.5f;
		LegoFloat cosH = (LegoFloat) cos(halfHorizontal);
		LegoFloat sinH = (LegoFloat) sin(halfHorizontal);
		LegoFloat cosV = (LegoFloat) cos(halfVertical);
		LegoFloat sinV = (LegoFloat) sin(halfVertical);

		m_frustumNormals[0].m_x = cosH;
		m_frustumNormals[0].m_y = 0.0f;
		m_frustumNormals[0].m_z = sinH;
		m_frustumNormals[1].m_x = -cosH;
		m_frustumNormals[1].m_y = 0.0f;
		m_frustumNormals[1].m_z = sinH;
		m_frustumNormals[2].m_x = 0.0f;
		m_frustumNormals[2].m_y = cosV;
		m_frustumNormals[2].m_z = sinV;
		m_frustumNormals[3].m_x = 0.0f;
		m_frustumNormals[3].m_y = -cosV;
		m_frustumNormals[3].m_z = sinV;
		for (LegoS32 i = 0; i < 4; ++i) {
			m_frustumPoints[i].m_x = 0.0f;
			m_frustumPoints[i].m_y = 0.0f;
			m_frustumPoints[i].m_z = 0.0f;
		}
	}
	else {
		for (LegoS32 i = 0; i < 4; ++i) {
			m_frustumNormals[i].m_x = 0.0f;
			m_frustumNormals[i].m_y = 0.0f;
			m_frustumNormals[i].m_z = 1.0f;
			m_frustumPoints[i].m_x = 0.0f;
			m_frustumPoints[i].m_y = 0.0f;
			m_frustumPoints[i].m_z = m_nearPlane;
		}
	}

	m_cullingPlanePointer = (LegoU32) ((LegoU8*) this + 0x2ac);
	m_cullingPlaneCount = 5;
	for (LegoS32 i = 0; i < 5; ++i) {
		Vector3 normal;
		Vector3 point;
		if (i == 0) {
			normal.m_x = m_frontPlaneNormal.m_x;
			normal.m_y = m_frontPlaneNormal.m_y;
			normal.m_z = m_frontPlaneNormal.m_z;
			point.m_x = m_frontPlanePoint.m_x;
			point.m_y = m_frontPlanePoint.m_y;
			point.m_z = m_frontPlanePoint.m_z;
		}
		else {
			normal.m_x = m_frustumNormals[i - 1].m_x;
			normal.m_y = m_frustumNormals[i - 1].m_y;
			normal.m_z = m_frustumNormals[i - 1].m_z;
			point.m_x = m_frustumPoints[i - 1].m_x;
			point.m_y = m_frustumPoints[i - 1].m_y;
			point.m_z = m_frustumPoints[i - 1].m_z;
		}
		normal.FUN_004a4e00(&orientation);
		point.FUN_004a4e00(&orientation);
		point.m_x += m_position.m_x;
		point.m_y += m_position.m_y;
		point.m_z += m_position.m_z;
		m_cullingNormals[i] = normal;
		m_cullingPoints[i] = point;
	}
}
