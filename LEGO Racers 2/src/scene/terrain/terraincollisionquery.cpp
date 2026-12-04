#include "physics/collision/collisionqueries.h"
#include "math/floatabs.h"
#include "scene/terrain/terrain.h"

#include <math.h>

extern Terrain* g_activeTerrainObject;

// GLOBAL: LEGORACERS2 0x0067b848
static Vector3* g_terrainSegmentNormal;
// GLOBAL: LEGORACERS2 0x0067b84c
static Vector3* g_terrainSegmentPoint;
// GLOBAL: LEGORACERS2 0x0067b864
static LegoFloat* g_terrainSegmentFraction;
// GLOBAL: LEGORACERS2 0x0067ba68
static LegoBool32 g_terrainSegmentHit;
// GLOBAL: LEGORACERS2 0x0067bae0
static const Vector3* g_terrainSegmentStart;
// GLOBAL: LEGORACERS2 0x0067baf0
static Vector3 g_terrainSegmentDelta;

static LegoBool32 __cdecl IntersectTerrainTriangle(
	const Vector3*,
	const Vector3*,
	const Vector3*,
	const Vector3*,
	const Vector3*,
	LegoFloat*,
	Vector3*,
	Vector3*
);
LegoU32 __cdecl TraverseTerrainGridRay(
	LegoFloat,
	LegoFloat,
	LegoFloat,
	LegoFloat,
	LegoS32,
	LegoS32,
	LegoBool32(__cdecl*)(LegoS32, LegoS32)
);

// FUNCTION: LEGORACERS2 0x004d6050
static LegoBool32 __cdecl IntersectTerrainQuad(
	const Vector3* p_vertices,
	const Vector3* p_start,
	const Vector3* p_delta,
	LegoFloat* p_fraction,
	Vector3* p_point,
	Vector3* p_normal
)
{
	if (IntersectTerrainTriangle(
			p_start,
			p_delta,
			&p_vertices[0],
			&p_vertices[1],
			&p_vertices[2],
			p_fraction,
			p_normal,
			p_point
		)) {
		return TRUE;
	}
	return IntersectTerrainTriangle(
			   p_start,
			   p_delta,
			   &p_vertices[2],
			   &p_vertices[1],
			   &p_vertices[3],
			   p_fraction,
			   p_normal,
			   p_point
		   ) != FALSE;
}

// Retail: bare RET, not referenced anywhere in the retail executable.
// FUNCTION: LEGORACERS2 0x004d60d0 FOLDED
void FUN_004d60d0()
{
}

// FUNCTION: LEGORACERS2 0x004d60e0
static LegoBool32 __cdecl VisitTerrainSegmentCell(LegoS32 p_column, LegoS32 p_row)
{
	Vector3 vertices[4];
	if (g_activeTerrainObject->GetCellVertices(p_column, p_row, vertices) && IntersectTerrainQuad(
																				 vertices,
																				 g_terrainSegmentStart,
																				 &g_terrainSegmentDelta,
																				 g_terrainSegmentFraction,
																				 g_terrainSegmentPoint,
																				 g_terrainSegmentNormal
																			 )) {
		g_terrainSegmentHit = TRUE;
		g_terrainSegmentNormal->Normalize();
		return FALSE;
	}
	return TRUE;
}

// Also used by occlusion generation (terrainocclusion.cpp).
// STUB: LEGORACERS2 0x004d6160
LegoBool32 Terrain::IntersectSurfaceSegment(
	const Vector3* p_start,
	const Vector3* p_end,
	LegoFloat* p_fraction,
	Vector3* p_point,
	Vector3* p_normal
)
{
	g_terrainSegmentHit = FALSE;
	g_terrainSegmentStart = p_start;
	g_terrainSegmentDelta = *p_end;
	g_terrainSegmentDelta.m_x -= p_start->m_x;
	g_terrainSegmentDelta.m_y -= p_start->m_y;
	g_terrainSegmentDelta.m_z -= p_start->m_z;
	g_terrainSegmentFraction = p_fraction;
	g_terrainSegmentNormal = p_normal;
	g_terrainSegmentPoint = p_point;
	g_activeTerrainObject = this;
	LegoFloat lengthSquared = g_terrainSegmentDelta.m_y * g_terrainSegmentDelta.m_y +
							  g_terrainSegmentDelta.m_z * g_terrainSegmentDelta.m_z +
							  g_terrainSegmentDelta.m_x * g_terrainSegmentDelta.m_x;
	if (lengthSquared < 0.00001f) {
		return FALSE;
	}
	LegoFloat inverseX = 1.0f / m_scale.m_x;
	LegoFloat inverseZ = 1.0f / m_scale.m_z;
	TraverseTerrainGridRay(
		p_start->m_x * inverseX + m_columnOrigin,
		p_start->m_z * inverseZ + m_rowOrigin,
		g_terrainSegmentDelta.m_x * inverseX,
		g_terrainSegmentDelta.m_z * inverseZ,
		m_columns,
		m_rows,
		VisitTerrainSegmentCell
	);
	return g_terrainSegmentHit;
}

// Swaps two floats. Retail exchanges their bits with three XORs.
static inline void SwapFloats(LegoFloat& p_first, LegoFloat& p_second)
{
#if LR2_MSVC_X86_TRICKS
	LegoU32& first = *(LegoU32*) &p_first;
	LegoU32& second = *(LegoU32*) &p_second;
	first ^= second;
	second ^= first;
	first ^= second;
#else
	LegoFloat first = p_first;
	p_first = p_second;
	p_second = first;
#endif
}

// Whether the segment from p_start along p_delta passes the triangle edge
// p_edge on the triangle's side: the axis across the edge and the segment
// must put the start between the edge's start p_inside and the opposite
// corner p_opposite.
static inline LegoBool32 SegmentWithinTriangleEdge(
	const Vector3* p_start,
	const Vector3* p_delta,
	const Vector3* p_edge,
	const Vector3* p_inside,
	const Vector3* p_opposite
)
{
	Vector3 axis;
	axis.m_z = p_edge->m_y * p_delta->m_x - p_edge->m_x * p_delta->m_y;
	axis.m_x = p_edge->m_z * p_delta->m_y - p_edge->m_y * p_delta->m_z;
	axis.m_y = p_edge->m_x * p_delta->m_z - p_edge->m_z * p_delta->m_x;
	LegoFloat origin = axis.m_y * p_start->m_y + axis.m_z * p_start->m_z + axis.m_x * p_start->m_x;
	LegoFloat minimum = axis.m_x * p_inside->m_x + axis.m_y * p_inside->m_y + axis.m_z * p_inside->m_z;
	LegoFloat maximum = axis.m_y * p_opposite->m_y + axis.m_x * p_opposite->m_x + axis.m_z * p_opposite->m_z;
	if (minimum > maximum) {
		SwapFloats(minimum, maximum);
	}
	return !(origin < minimum) && !(origin > maximum);
}

// Where the segment from p_start along p_delta * *p_fraction crosses the
// triangle: the crossing point, the triangle's (unnormalised) normal and
// the fraction of the segment, which replaces *p_fraction.
// STUB: LEGORACERS2 0x004f8470
static LegoBool32 __cdecl IntersectTerrainTriangle(
	const Vector3* p_start,
	const Vector3* p_delta,
	const Vector3* p_first,
	const Vector3* p_second,
	const Vector3* p_third,
	LegoFloat* p_fraction,
	Vector3* p_normal,
	Vector3* p_point
)
{
	Vector3 firstEdge = *p_second;
	firstEdge.m_x = firstEdge.m_x - p_first->m_x;
	firstEdge.m_y = firstEdge.m_y - p_first->m_y;
	firstEdge.m_z = firstEdge.m_z - p_first->m_z;
	Vector3 secondEdge = *p_third;
	secondEdge.m_x = secondEdge.m_x - p_second->m_x;
	secondEdge.m_y = secondEdge.m_y - p_second->m_y;
	secondEdge.m_z = secondEdge.m_z - p_second->m_z;
	p_normal->m_z = secondEdge.m_y * firstEdge.m_x - firstEdge.m_y * secondEdge.m_x;
	p_normal->m_x = secondEdge.m_z * firstEdge.m_y - firstEdge.m_z * secondEdge.m_y;
	p_normal->m_y = secondEdge.m_x * firstEdge.m_z - firstEdge.m_x * secondEdge.m_z;

	// The segment's ends must lie on either side of the triangle's plane.
	LegoFloat startPlane = p_normal->m_x * p_start->m_x + p_start->m_y * p_normal->m_y + p_normal->m_z * p_start->m_z;
	LegoFloat endPlane = startPlane;
	endPlane +=
		(((p_normal->m_z * p_delta->m_z + p_delta->m_x * p_normal->m_x) + p_normal->m_y * p_delta->m_y) * *p_fraction);
	LegoFloat plane = p_normal->m_z * p_first->m_z + (p_first->m_y * p_normal->m_y + p_first->m_x * p_normal->m_x);
	if (startPlane > endPlane) {
		SwapFloats(startPlane, endPlane);
	}
	if (plane < startPlane || plane > endPlane) {
		return FALSE;
	}

	// And it must pass inside all three edges. Retail writes the third test
	// with Vector3::Dot calls (VC6's inline budget had run out).
	if (!SegmentWithinTriangleEdge(p_start, p_delta, &firstEdge, p_first, p_third)) {
		return FALSE;
	}
	if (!SegmentWithinTriangleEdge(p_start, p_delta, &secondEdge, p_second, p_first)) {
		return FALSE;
	}
	Vector3 thirdEdge = *p_first;
	thirdEdge.m_x = thirdEdge.m_x - p_third->m_x;
	thirdEdge.m_y = thirdEdge.m_y - p_third->m_y;
	thirdEdge.m_z = thirdEdge.m_z - p_third->m_z;
	Vector3 axis;
	axis.m_z = thirdEdge.m_y * p_delta->m_x - thirdEdge.m_x * p_delta->m_y;
	axis.m_x = thirdEdge.m_z * p_delta->m_y - thirdEdge.m_y * p_delta->m_z;
	axis.m_y = thirdEdge.m_x * p_delta->m_z - thirdEdge.m_z * p_delta->m_x;
	LegoFloat origin = axis.m_x * p_start->m_x + (p_start->m_y * axis.m_y + axis.m_z * p_start->m_z);
	LegoFloat minimum = p_third->Dot(&axis);
	LegoFloat maximum = p_second->Dot(&axis);
	if (minimum > maximum) {
		SwapFloats(minimum, maximum);
	}
	if (origin < minimum || origin > maximum) {
		return FALSE;
	}

	LegoFloat distance = plane - p_start->Dot(p_normal);
	LegoFloat along = p_delta->Dot(p_normal);
	if (AbsoluteFloat(along) < 0.00001f) {
		return FALSE;
	}
	distance = distance / along;
	*p_point = *p_start;
	p_point->AddScaled(distance, p_delta);
	*p_fraction = distance / *p_fraction;
	return TRUE;
}

// STUB: LEGORACERS2 0x004faf60
LegoBool32 __fastcall IntersectTerrainCollisionSegment(
	void* p_owner,
	void*,
	const Vector3* p_start,
	const Vector3* p_delta,
	CollisionQueryResult* p_result
)
{
	Terrain* terrain = *(Terrain**) p_owner;
	LegoFloat fraction = 1.0f;
	Vector3 end;
	end.m_x = p_result->m_penetration * p_delta->m_x + p_start->m_x;
	end.m_y = p_result->m_penetration * p_delta->m_y + p_start->m_y;
	end.m_z = p_result->m_penetration * p_delta->m_z + p_start->m_z;
	Vector3 point;
	Vector3 normal;
	if (!terrain->IntersectSurfaceSegment(p_start, &end, &fraction, &point, &normal)) {
		return FALSE;
	}
	p_result->m_point = point;
	p_result->m_normal.m_x = normal.m_x;
	p_result->m_penetration = fraction * p_result->m_penetration;
	p_result->m_normal.m_y = normal.m_y;
	p_result->m_normal.m_z = normal.m_z;
	return TRUE;
}
