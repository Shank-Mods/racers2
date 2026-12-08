#include "math/spline.h"

#include "core/strings/charbuffer128.h"
#include "floatorder.h"
#include "game/world/editormodels.h"
#include "memory/memoryblock.h"
#include "memory/memoryheap.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/buffers/rendererbufferobjects.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/debug/editorview.h"
#include "render/resources/renderermaterialloading.h"

#include <math.h>
#include <new.h>

// Start-up routines 0x004f4940 and 0x004f4970 (markers in
// core/runtime/staticinitializers.h).
// GLOBAL: LEGORACERS2 0x006e4e20
Vector3Value g_splineDefaultPoint(0.0f, 0.0f, 7.0f);
// GLOBAL: LEGORACERS2 0x006e4e58
Vector3Value g_splineDefaultTangent(0.0f, 1.0f, 0.0f);

// GLOBAL: LEGORACERS2 0x0067b6f8
LegoU8 g_splineCacheInitialized = 0;

// GLOBAL: LEGORACERS2 0x0067b798
LegoS16 g_splineArrowMaterial;

// GLOBAL: LEGORACERS2 0x0067b79c
LegoFloat g_splineSampleInterval = 0.0f;

// GLOBAL: LEGORACERS2 0x0067b7c4
LegoS16 g_splineArrowTexture;

// FUNCTION length: 0x25f bytes (0x004d0f60-0x004d11be).
// STUB: LEGORACERS2 0x004d0f60
Vector3* SplinePath::FUN_004d0f60(Vector3* p_result, LegoS32 p_segmentIndex, LegoFloat p_t)
{
	LegoS32 nextIndex = p_segmentIndex + 1;
	if (nextIndex >= m_segmentCount) {
		nextIndex = m_closed != FALSE ? 0 : m_segmentCount - 1;
	}

	SplineSegment* segment = m_segments + p_segmentIndex;
	if ((segment->m_flags & 1) != 0) {
		const Vector3& start = segment->m_vector0x00;
		const Vector3& end = m_segments[nextIndex].m_vector0x00;
		p_result->m_x = end.m_x;
		p_result->m_y = end.m_y;
		p_result->m_z = end.m_z;
		p_result->m_x -= start.m_x;
		p_result->m_y -= start.m_y;
		p_result->m_z -= start.m_z;
		p_result->m_x *= p_t;
		p_result->m_y *= p_t;
		p_result->m_z *= p_t;
		p_result->m_x += start.m_x;
		p_result->m_y += start.m_y;
		p_result->m_z += start.m_z;
		return p_result;
	}

	LegoS32 previousIndex;
	if (p_segmentIndex < 1) {
		previousIndex = m_closed != FALSE ? m_segmentCount - 1 : 0;
	}
	else {
		previousIndex = p_segmentIndex - 1;
	}

	LegoS32 nextNextIndex = nextIndex + 1;
	if (nextNextIndex >= m_segmentCount) {
		nextNextIndex = m_closed != FALSE ? 0 : m_segmentCount - 1;
	}

	const LegoFloat(*basis)[4] = m_basis->m_basis;
	LegoFloat a = basis[0][0];
	LegoFloat b = basis[1][0];
	LegoFloat c = basis[2][0];
	LegoFloat d = basis[3][0];
	if (p_t != 0.0f) {
		LegoFloat t2 = p_t * p_t;
		LegoFloat t3 = t2 * p_t;
		a = t3 * basis[0][3] + t2 * basis[0][2] + p_t * basis[0][1] + a;
		b = t3 * basis[1][3] + t2 * basis[1][2] + p_t * basis[1][1] + b;
		c = t3 * basis[2][3] + t2 * basis[2][2] + p_t * basis[2][1] + c;
		d = t3 * basis[3][3] + t2 * basis[3][2] + p_t * basis[3][1] + d;
	}

	const Vector3& p0 = m_segments[previousIndex].m_vector0x00;
	const Vector3& p1 = segment->m_vector0x00;
	const Vector3& p2 = m_segments[nextIndex].m_vector0x00;
	const Vector3& p3 = m_segments[nextNextIndex].m_vector0x00;
	*p_result = p0;
	p_result->m_x = a * p_result->m_x;
	p_result->m_y = a * p_result->m_y;
	p_result->m_z = a * p_result->m_z;
	p_result->m_x += b * p1.m_x;
	p_result->m_y += b * p1.m_y;
	p_result->m_z += b * p1.m_z;
	p_result->m_x += c * p2.m_x;
	p_result->m_y += c * p2.m_y;
	p_result->m_z += c * p2.m_z;
	p_result->m_x += d * p3.m_x;
	p_result->m_y += d * p3.m_y;
	p_result->m_z += d * p3.m_z;
	return p_result;
}

// FUNCTION length: 0x1cd bytes (0x004d11c0-0x004d138c).
// STUB: LEGORACERS2 0x004d11c0
Vector3* SplinePath::FUN_004d11c0(Vector3* p_result, LegoS32 p_segmentIndex, LegoFloat p_t)
{
	LegoS32 nextIndex = p_segmentIndex + 1;
	if (nextIndex >= m_segmentCount) {
		nextIndex = m_closed != FALSE ? 0 : m_segmentCount - 1;
	}

	SplineSegment* segment = m_segments + p_segmentIndex;
	if ((segment->m_flags & 1) != 0) {
		const Vector3& start = segment->m_vector0x00;
		const Vector3& end = m_segments[nextIndex].m_vector0x00;
		p_result->m_x = end.m_x;
		p_result->m_y = end.m_y;
		p_result->m_z = end.m_z;
		p_result->m_x -= start.m_x;
		p_result->m_y -= start.m_y;
		p_result->m_z -= start.m_z;
		return p_result;
	}

	LegoS32 previousIndex;
	if (p_segmentIndex < 1) {
		previousIndex = m_closed != FALSE ? m_segmentCount - 1 : 0;
	}
	else {
		previousIndex = p_segmentIndex - 1;
	}

	LegoS32 nextNextIndex = nextIndex + 1;
	if (nextNextIndex >= m_segmentCount) {
		nextNextIndex = m_closed != FALSE ? 0 : m_segmentCount - 1;
	}

	const LegoFloat(*derivative)[4] = m_basis->m_derivative;
	LegoFloat t2 = p_t * p_t;
	LegoFloat a = t2 * derivative[0][3] + p_t * derivative[0][2] + derivative[0][1];
	LegoFloat b = t2 * derivative[1][3] + p_t * derivative[1][2] + derivative[1][1];
	LegoFloat c = t2 * derivative[2][3] + p_t * derivative[2][2] + derivative[2][1];
	LegoFloat d = t2 * derivative[3][3] + p_t * derivative[3][2] + derivative[3][1];

	const Vector3& p0 = m_segments[previousIndex].m_vector0x00;
	const Vector3& p1 = segment->m_vector0x00;
	const Vector3& p2 = m_segments[nextIndex].m_vector0x00;
	const Vector3& p3 = m_segments[nextNextIndex].m_vector0x00;
	*p_result = p0;
	p_result->m_x = a * p_result->m_x;
	p_result->m_y = a * p_result->m_y;
	p_result->m_z = a * p_result->m_z;
	p_result->m_x += b * p1.m_x;
	p_result->m_y += b * p1.m_y;
	p_result->m_z += b * p1.m_z;
	p_result->m_x += c * p2.m_x;
	p_result->m_y += c * p2.m_y;
	p_result->m_z += c * p2.m_z;
	p_result->m_x += d * p3.m_x;
	p_result->m_y += d * p3.m_y;
	p_result->m_z += d * p3.m_z;
	return p_result;
}

// FUNCTION length: 0x24c bytes (0x004d1390-0x004d15db).
// STUB: LEGORACERS2 0x004d1390
Vector3* SplinePath::FUN_004d1390(Vector3* p_result, LegoS32 p_segmentIndex, LegoFloat p_t)
{
	LegoS32 nextIndex = p_segmentIndex + 1;
	if (nextIndex >= m_segmentCount) {
		nextIndex = m_closed != FALSE ? 0 : m_segmentCount - 1;
	}

	SplineSegment* segment = m_segments + p_segmentIndex;
	if ((segment->m_flags & 1) != 0) {
		const Vector3& start = segment->m_vector0x0c;
		const Vector3& end = m_segments[nextIndex].m_vector0x0c;
		p_result->m_x = end.m_x;
		p_result->m_y = end.m_y;
		p_result->m_z = end.m_z;
		p_result->m_x -= start.m_x;
		p_result->m_y -= start.m_y;
		p_result->m_z -= start.m_z;
		p_result->m_x *= p_t;
		p_result->m_y *= p_t;
		p_result->m_z *= p_t;
		p_result->m_x += start.m_x;
		p_result->m_y += start.m_y;
		p_result->m_z += start.m_z;
		return p_result;
	}

	LegoS32 previousIndex;
	if (p_segmentIndex < 1) {
		previousIndex = m_closed != FALSE ? m_segmentCount - 1 : 0;
	}
	else {
		previousIndex = p_segmentIndex - 1;
	}

	LegoS32 nextNextIndex = nextIndex + 1;
	if (nextNextIndex >= m_segmentCount) {
		nextNextIndex = m_closed != FALSE ? 0 : m_segmentCount - 1;
	}

	const LegoFloat(*basis)[4] = m_basis->m_basis;
	LegoFloat t2 = p_t * p_t;
	LegoFloat t3 = t2 * p_t;
	LegoFloat a = t3 * basis[0][3] + t2 * basis[0][2] + p_t * basis[0][1] + basis[0][0];
	LegoFloat b = t3 * basis[1][3] + t2 * basis[1][2] + p_t * basis[1][1] + basis[1][0];
	LegoFloat c = t3 * basis[2][3] + t2 * basis[2][2] + p_t * basis[2][1] + basis[2][0];
	LegoFloat d = t3 * basis[3][3] + t2 * basis[3][2] + p_t * basis[3][1] + basis[3][0];

	const Vector3& p0 = m_segments[previousIndex].m_vector0x0c;
	const Vector3& p1 = segment->m_vector0x0c;
	const Vector3& p2 = m_segments[nextIndex].m_vector0x0c;
	const Vector3& p3 = m_segments[nextNextIndex].m_vector0x0c;
	*p_result = p0;
	p_result->m_x = a * p_result->m_x;
	p_result->m_y = a * p_result->m_y;
	p_result->m_z = a * p_result->m_z;
	p_result->m_x += b * p1.m_x;
	p_result->m_y += b * p1.m_y;
	p_result->m_z += b * p1.m_z;
	p_result->m_x += c * p2.m_x;
	p_result->m_y += c * p2.m_y;
	p_result->m_z += c * p2.m_z;
	p_result->m_x += d * p3.m_x;
	p_result->m_y += d * p3.m_y;
	p_result->m_z += d * p3.m_z;
	return p_result;
}

// FUNCTION length: 0xbc bytes (0x004d1800-0x004d18bb).
// STUB: LEGORACERS2 0x004d1800
void FUN_004d1800(const Vector3* p_reference, Vector3* p_adjustable)
{
	Vector3 original = *p_adjustable;

	LegoFloat xy = p_adjustable->m_y * p_reference->m_x - p_reference->m_y * p_adjustable->m_x;
	LegoFloat yz = p_adjustable->m_z * p_reference->m_y - p_adjustable->m_y * p_reference->m_z;
	LegoFloat zx = p_adjustable->m_x * p_reference->m_z - p_adjustable->m_z * p_reference->m_x;

	LegoFloat x = zx * p_reference->m_z - xy * p_reference->m_y;
	LegoFloat y = xy * p_reference->m_x - yz * p_reference->m_z;
	LegoFloat z = yz * p_reference->m_y - zx * p_reference->m_x;

	p_adjustable->m_z = z;
	p_adjustable->m_x = x;
	p_adjustable->m_y = y;

	if (x * x + y * y + p_adjustable->m_z * p_adjustable->m_z != 0.0f) {
		p_adjustable->Normalize();
	}
	else {
		*p_adjustable = original;
	}
}

// The spline editor model's material (grey ambient, white diffuse and
// specular) and texture "Arrow.tga". The PS2 symbols name this address
// Spline::MakeModel; the model itself is built by SplinePath::MakeModel.
// PS2 cSpline::MakeModel.
// STUB: LEGORACERS2 0x004d18c0
void SplineMakeModel(LegoS16* p_material, LegoS16* p_texture)
{
	RendererMaterialProperties material;
	material.m_color0 = MakeEditorModelColor(0x2e, 0x2e, 0x2e, 0x2e);
	material.m_color1Scale = 1.0f;
	material.m_color1 = MakeEditorModelColor(0xff, 0xff, 0xff, 0xff);
	material.m_color2 = MakeEditorModelColor(0xff, 0xff, 0xff, 0xff);
	material.m_powerScale = 0.2f;
	material.m_modeFactor = 0.0f;
	material.m_mode = 0;
	*p_material = (LegoS16) g_displayRenderer->LoadRendererMaterial(&material, 1);
	CharBuffer128 unusedPath; // retail builds an empty path buffer it never uses
	// Fork change: retail calls CreateTextureResource directly; the fork's
	// helper answers -1 (untextured arrows) when Arrow.tga is missing, as in
	// the retail install.
	*p_texture = (LegoS16) CreateEditorModelTexture("Game Data\\Editor Only\\Common\\Textures\\Arrow.tga");
}

// Eight arrows along one segment, at t = 1/8 .. 8/8, each pointing along the
// curve with its flat side facing the curve's (straightened) up vector.
// FUNCTION: LEGORACERS2 0x004d1980
void SplinePath::AddSegmentArrows(LegoS32* p_vertex, LegoS32 p_segmentIndex)
{
	for (LegoS32 step = 1; step <= 8; step++) {
		LegoFloat t = (LegoFloat) step * 0.125f;
		Vector3 position;
		Vector3 up;
		Vector3 direction;
		FUN_004d0f60(&position, p_segmentIndex, t);
		FUN_004d1390(&up, p_segmentIndex, t);
		FUN_004d11c0(&direction, p_segmentIndex, t);
		FUN_004d1800(&direction, &up);
		AddArrow(p_vertex, &position, &direction, &up);
	}
}

// FUNCTION length: 0x4d bytes (0x004d1a20-0x004d1a6c).
// FUNCTION: LEGORACERS2 0x004d1a20
LegoFloat SplinePath::FUN_004d1a20()
{
	LegoFloat totalLength = 0.0f;
	LegoS32 segmentCount = m_segmentCount;
	if (m_closed == FALSE) {
		--segmentCount;
	}

	LegoS32 segmentIndex = 0;
	while (segmentIndex < segmentCount) {
		totalLength += FUN_004d1aa0(segmentIndex, 1.0f, 0.0f, 1);
		++segmentIndex;
	}

	m_totalLength = totalLength;
	return totalLength;
}

// FUNCTION length: 0x27 bytes (0x004d1a70-0x004d1a96).
// FUNCTION: LEGORACERS2 0x004d1a70
LegoFloat SplinePath::FUN_004d1a70()
{
	LegoFloat totalLength = 0.0f;
	LegoS32 segmentCount = m_segmentCount;
	if (m_closed == FALSE) {
		--segmentCount;
	}

	if (segmentCount > 0) {
		SplineSegment* segment = m_segments;
		do {
			totalLength += segment->m_length;
			++segment;
			--segmentCount;
		} while (segmentCount != 0);
	}

	m_totalLength = totalLength;
	return totalLength;
}

// FUNCTION length: 0x2eb bytes (0x004d1aa0-0x004d1d8a).
// STUB: LEGORACERS2 0x004d1aa0
LegoFloat SplinePath::FUN_004d1aa0(LegoS32 p_segmentIndex, LegoFloat p_t, LegoFloat p_startT, LegoS32 p_storeLength)
{
	LegoFloat totalLength = 0.0f;
	if (p_t == 0.0f) {
		if (p_storeLength != 0) {
			m_segments[p_segmentIndex].m_length = 0.0f;
			return totalLength;
		}
	}
	else {
		if (p_segmentIndex != m_cachedSegmentIndex) {
			m_cachedSampleIndex = -1;
		}
		m_cachedSegmentIndex = p_segmentIndex;
		SplineSegment* segment = m_segments + p_segmentIndex;
		Vector3 previousPosition = segment->m_vector0x00;

		LegoS32 nextIndex = p_segmentIndex + 1;
		if (nextIndex >= m_segmentCount) {
			nextIndex = m_closed != FALSE ? 0 : m_segmentCount - 1;
		}
		if (nextIndex == p_segmentIndex) {
			if (p_storeLength != 0) {
				segment->m_length = 0.0f;
				return totalLength;
			}
		}
		else {
			const Vector3& nextPosition = m_segments[nextIndex].m_vector0x00;
			if ((segment->m_flags & 1) != 0) {
				LegoFloat dx = (nextPosition.m_x - previousPosition.m_x) * p_t;
				LegoFloat dy = (nextPosition.m_y - previousPosition.m_y) * p_t;
				LegoFloat dz = (nextPosition.m_z - previousPosition.m_z) * p_t;
				// Retail sums (x * x + z * z) + y * y here and for every sample below.
				totalLength = (LegoFloat) sqrt(KeepFloatOrder(dx * dx + dz * dz) + dy * dy);
				if (p_storeLength != 0) {
					segment->m_length = totalLength;
					return totalLength;
				}
			}
			else {
				if ((g_splineCacheInitialized & 1) == 0) {
					g_splineCacheInitialized |= 1;
					g_splineSampleInterval = 0.0625f;
				}

				LegoS32 sampleIndex = 0;
				LegoBool32 cacheSample = TRUE;
				if (p_startT < p_t) {
					do {
						p_startT += g_splineSampleInterval;
						if (p_t < p_startT) {
							cacheSample = FALSE;
							p_startT = p_t;
						}

						LegoFloat sampleLength;
						if (m_cachedSampleIndex < sampleIndex || cacheSample == FALSE) {
							Vector3 position;
							FUN_004d0f60(&position, p_segmentIndex, p_startT);
							LegoFloat dx = position.m_x - previousPosition.m_x;
							LegoFloat dy = position.m_y - previousPosition.m_y;
							LegoFloat dz = position.m_z - previousPosition.m_z;
							previousPosition = position;
							sampleLength = (LegoFloat) sqrt(KeepFloatOrder(dx * dx + dz * dz) + dy * dy);
							if (cacheSample != FALSE) {
								m_cachedPositions[sampleIndex] = position;
								m_cachedLengths[sampleIndex] = sampleLength;
								m_cachedSampleIndex = sampleIndex;
							}
						}
						else {
							previousPosition = m_cachedPositions[sampleIndex];
							sampleLength = m_cachedLengths[sampleIndex];
						}

						totalLength += sampleLength;
						++sampleIndex;
					} while (p_startT < p_t);
				}

				if (p_storeLength != 0) {
					segment->m_length = totalLength;
				}
			}
		}
	}

	return totalLength;
}

// FUNCTION length: 0x1da bytes (0x004d1d90-0x004d1f69).
// STUB: LEGORACERS2 0x004d1d90
LegoFloat SplinePath::FUN_004d1d90(Vector3* p_result, LegoFloat p_distance, LegoS32* p_segmentIndex)
{
	LegoFloat distance;
	if (p_distance <= m_totalLength) {
		distance = p_distance;
		if (p_distance < 0.0f && m_closed != FALSE) {
			distance = p_distance + m_totalLength;
		}
	}
	else if (m_closed == FALSE) {
		distance = m_totalLength;
	}
	else {
		distance = p_distance - m_totalLength;
	}

	LegoS32 segmentLimit = m_segmentCount;
	if (m_closed == FALSE) {
		--segmentLimit;
	}

	LegoS32 segmentIndex = 0;
	LegoFloat segmentStart = 0.0f;
	if (0.0f <= distance) {
		LegoFloat nextSegmentStart = 0.0f;
		do {
			segmentStart = nextSegmentStart;
			LegoFloat segmentLength = m_segments[segmentIndex].m_length;
			++segmentIndex;
			if (segmentIndex == segmentLimit) {
				break;
			}
			nextSegmentStart = segmentStart + segmentLength;
		} while (nextSegmentStart <= distance);
	}

	distance -= segmentStart;
	--segmentIndex;
	LegoFloat inverseSegmentLength = 1.0f / m_segments[segmentIndex].m_length;
	LegoFloat t = inverseSegmentLength * distance;
	LegoFloat previousT;
	LegoFloat previousError = 0.0f;
	LegoFloat lowerBound = distance - 0.01f;
	LegoFloat upperBound = distance + 0.01f;
	LegoFloat evaluatedLength = distance;
	LegoS32 iteration = 0;
	for (;;) {
		LegoFloat error = distance - evaluatedLength;
		LegoFloat nextT;
		if (iteration < 2) {
			nextT = error * inverseSegmentLength + t;
		}
		else if (error == previousError) {
			nextT = (previousT + t) * 0.5f;
		}
		else {
			LegoFloat ratio = error / previousError;
			nextT = (t - ratio * previousT) / (1.0f - ratio);
		}

		previousT = t;
		if (0.0f <= nextT) {
			t = nextT;
			if (1.0f < nextT) {
				t = 1.0f;
			}
		}
		else {
			t = 0.0f;
		}

		evaluatedLength = FUN_004d1aa0(segmentIndex, t, 0.0f, 0);
		if (!(upperBound < evaluatedLength || evaluatedLength < lowerBound)) {
			break;
		}

		++iteration;
		previousError = error;
		if (iteration >= 6) {
			break;
		}
	}

	FUN_004d0f60(p_result, segmentIndex, t);
	*p_segmentIndex = segmentIndex;
	return t;
}

// The arrow at the start of an open spline (segment 0, t = 0), facing the
// first control point's tangent.
// FUNCTION: LEGORACERS2 0x004d1f70
void SplinePath::AddStartArrow(LegoS32* p_vertex)
{
	Vector3 position;
	Vector3 direction;
	FUN_004d0f60(&position, 0, 0.0f);
	FUN_004d11c0(&direction, 0, 0.0f);
	AddArrow(p_vertex, &position, &direction, &m_segments[0].m_vector0x0c);
}

// Value helpers for AddArrow (retail builds each value in one stack
// temporary and copies it into the vertex).
inline Vector3 MakeArrowVector(LegoFloat p_x, LegoFloat p_y, LegoFloat p_z)
{
	Vector3 result;
	result.m_x = p_x;
	result.m_y = p_y;
	result.m_z = p_z;
	return result;
}

inline Vector3 AddArrowVectors(const Vector3* p_first, const Vector3* p_second)
{
	Vector3 result;
	result.m_x = p_first->m_x + p_second->m_x;
	result.m_y = p_first->m_y + p_second->m_y;
	result.m_z = p_first->m_z + p_second->m_z;
	return result;
}

inline Vector3 SubtractArrowVectors(const Vector3* p_first, const Vector3* p_second)
{
	Vector3 result;
	result.m_x = p_first->m_x - p_second->m_x;
	result.m_y = p_first->m_y - p_second->m_y;
	result.m_z = p_first->m_z - p_second->m_z;
	return result;
}

inline Vector3 NegateArrowVector(const Vector3* p_vector)
{
	Vector3 result;
	result.m_x = -p_vector->m_x;
	result.m_y = -p_vector->m_y;
	result.m_z = -p_vector->m_z;
	return result;
}

inline RendererTextureCoordinate MakeArrowCoordinate(LegoFloat p_u, LegoFloat p_v)
{
	RendererTextureCoordinate result;
	result.m_u = p_u;
	result.m_v = p_v;
	return result;
}

// One arrow: eight vertices at p_position, half a unit to each side across
// p_direction (the cross product with p_up; straight up when they are
// parallel). Vertices 0-3 are on the +side, 4-7 on the -side; even ones face
// p_up, odd ones face away (two sheets). The texture coordinates pick the
// arrow shape out of "Arrow.tga" (corners 0/1 for the top sheet, about 0.88
// for the bottom). Written at *p_vertex into the first draw packet's vertex
// buffer, which then advances by 8.
// STUB: LEGORACERS2 0x004d1fc0
void SplinePath::AddArrow(LegoS32* p_vertex, const Vector3* p_position, const Vector3* p_direction, const Vector3* p_up)
{
	Vector3 side;
	side.m_z = p_direction->m_x * p_up->m_y - p_direction->m_y * p_up->m_x;
	side.m_x = p_direction->m_y * p_up->m_z - p_direction->m_z * p_up->m_y;
	side.m_y = p_direction->m_z * p_up->m_x - p_direction->m_x * p_up->m_z;
	if (side.Dot(&side) == 0.0f) {
		side = MakeArrowVector(0.0f, 1.0f, 0.0f);
	}
	else {
		side.Normalize();
	}
	side.m_x *= 0.5f;
	side.m_y *= 0.5f;
	side.m_z *= 0.5f;

	// Position, normal and two sets of texture coordinates (the second unused).
	SourceVertexBuffer vertices;
	vertices.Initialize(0xb, 8, 2, 4);
	MemoryHeap* vertexHeap = GetMemoryHeap();
	vertices.m_data = (LegoU8*) vertexHeap->Allocate(vertices.m_unk0x1a * vertices.m_stride, "cSourceVertexBuffer");
	vertices.m_ownsData = 1;

	*vertices.Position(0) = AddArrowVectors(&side, p_position);
	*vertices.Normal(0) = *p_up;
	*vertices.TexCoord(0) = MakeArrowCoordinate(0.0f, 1.0f);
	*vertices.Position(1) = AddArrowVectors(&side, p_position);
	*vertices.Normal(1) = NegateArrowVector(p_up);
	*vertices.TexCoord(1) = MakeArrowCoordinate(0.89f, 0.88f);
	*vertices.Position(2) = AddArrowVectors(&side, p_position);
	*vertices.Normal(2) = *p_up;
	*vertices.TexCoord(2) = MakeArrowCoordinate(0.0f, 0.0f);
	*vertices.Position(3) = AddArrowVectors(&side, p_position);
	*vertices.Normal(3) = NegateArrowVector(p_up);
	*vertices.TexCoord(3) = MakeArrowCoordinate(0.88f, 0.88f);
	*vertices.Position(4) = SubtractArrowVectors(p_position, &side);
	*vertices.Normal(4) = *p_up;
	*vertices.TexCoord(4) = MakeArrowCoordinate(1.0f, 1.0f);
	*vertices.Position(5) = SubtractArrowVectors(p_position, &side);
	*vertices.Normal(5) = NegateArrowVector(p_up);
	*vertices.TexCoord(5) = MakeArrowCoordinate(0.89f, 0.89f);
	*vertices.Position(6) = SubtractArrowVectors(p_position, &side);
	*vertices.Normal(6) = *p_up;
	*vertices.TexCoord(6) = MakeArrowCoordinate(1.0f, 0.0f);
	*vertices.Position(7) = SubtractArrowVectors(p_position, &side);
	*vertices.Normal(7) = NegateArrowVector(p_up);
	*vertices.TexCoord(7) = MakeArrowCoordinate(0.88f, 0.89f);

	RendererVertexBuffer* buffer = m_editorModel->m_groups->m_primitives->m_vertexBuffer;
	DecompThiscallVoid(
		&((const RendererVertexBufferDispatch*) buffer->m_vtable)->m_copyFromVertexData,
		buffer,
		(RendererVertexDataView*) &vertices,
		*p_vertex
	);
	*p_vertex += 8;
	if (vertices.m_ownsData != 0 && vertices.m_data != NULL) {
		MemoryHeap* heap = GetMemoryHeap();
		heap->Free(vertices.m_data);
	}
}

inline void AppendSplineModelIndices(RendererIndexBuffer* p_indices, const LegoU16* p_values, LegoS32 p_bytes)
{
	CopyMemoryBlock(p_indices->m_writtenEnd, p_values, p_bytes);
	p_indices->m_writtenEnd += p_bytes;
}

// Builds the spline's editor model into p_model (an empty MDL2 header): an
// MDL1 model with one group of two draw packets.
// - Packet 0: the arrows (AddStartArrow for an open spline, then eight per
//   segment), joined by a ribbon of four triangles from each arrow to the
//   next (back to the first on a closed spline).
// - Packet 1: a line list, from each control point along its tangent.
// Both use SplineMakeModel's material; only packet 0 is textured.
// Called by the SplineObject constructor in development mode.
// STUB: LEGORACERS2 0x004d2670
void SplinePath::MakeModel(ModelResource* p_model)
{
	if (m_segmentCount < 2) {
		return;
	}
	SplineMakeModel(&g_splineArrowMaterial, &g_splineArrowTexture);
	p_model->m_signature = 0x314c444d;
	p_model->m_groupCount = 1;
	p_model->m_groups =
		new (e_editorModelHeap) ModelTextureGroup[1];
	p_model->m_groups->m_type = 1;
	p_model->m_groups->m_primitiveCount = 2;
	LegoU32* block = (LegoU32*) AllocateHeapMemory(sizeof(LegoU32) + 2 * sizeof(ModelPrimitiveTextureRecord));
	ModelPrimitiveTextureRecord* records;
	if (block != NULL) {
		*block = 2; // the array cookie ModelTextureGroup::ReleaseStorage reads
		records = (ModelPrimitiveTextureRecord*) (block + 1);
		ModelPrimitiveTextureRecord* record = records;
		for (LegoS32 count = 2; count != 0; count--) {
			new (record, e_editorModelPlacement) ModelPrimitiveTextureRecord();
			record++;
		}
	}
	else {
		records = NULL;
	}
	p_model->m_groups->m_primitives = records;

	// Packet 0: the arrows.
	p_model->m_groups->m_primitives->m_material = g_splineArrowMaterial;
	ModelPrimitiveTextureRecord* packet = p_model->m_groups->m_primitives;
	packet->m_unk0x14 = 0;
	packet->m_slotCount = 0;
	packet->m_coordinateSetCount = 1;
	packet = p_model->m_groups->m_primitives;
	LegoS16 slot = packet->m_slotCount;
	if (slot < 4) {
		packet->m_slotCount = slot + 1;
		((EditorModelTextureSlot*) &packet->m_slots[slot])->Set(0, g_splineArrowTexture, 0, 3);
		packet->m_unk0x14 |= 1;
	}
	LegoS32 arrowSegments = m_closed != FALSE ? m_segmentCount : m_segmentCount - 1;
	p_model->m_groups->m_primitives->m_primitiveCount = (LegoU16) (arrowSegments * 32);
	p_model->m_groups->m_primitives->m_vertexCount = (LegoU16) (arrowSegments * 64);
	if (m_closed == FALSE) {
		p_model->m_groups->m_primitives->m_vertexCount += 8;
	}
	packet = p_model->m_groups->m_primitives;
	packet->m_vertexBuffer = DecompThiscall(
		&((const RendererMainDispatch*) g_displayRenderer->m_vtable)->m_createVertexBuffer,
		g_displayRenderer,
		0xb,
		packet->m_vertexCount,
		1,
		1
	);
	LegoS32 vertex = 0;
	if (m_closed == FALSE) {
		AddStartArrow(&vertex);
	}
	LegoS32 segment;
	for (segment = 0; segment < m_segmentCount - 1; segment++) {
		AddSegmentArrows(&vertex, segment);
	}
	if (m_closed != FALSE) {
		AddSegmentArrows(&vertex, m_segmentCount - 1);
	}

	packet = p_model->m_groups->m_primitives;
	packet->m_indexBuffer = DecompThiscall(
		&((const RendererMainDispatch*) g_displayRenderer->m_vtable)->m_createIndexBuffer,
		g_displayRenderer,
		0,
		packet->m_primitiveCount * 3
	);
	packet = p_model->m_groups->m_primitives;
	RendererIndexBuffer* indices = packet->m_indexBuffer;
	if (DecompThiscall(
			&((const RendererIndexBufferDispatch*) indices->m_vtable)->m_lock,
			indices,
			0,
			packet->m_primitiveCount * 3,
			1
		) == 1) {
		LegoS32 ribbons = arrowSegments * 8;
		if (m_closed != FALSE) {
			ribbons--;
		}
		LegoU16 triangles[12];
		LegoU16 arrow = 0;
		for (; arrow < ribbons; arrow++) {
			LegoU16 first = arrow * 8;
			triangles[0] = first + 2;
			triangles[1] = first + 8;
			triangles[2] = first + 6;
			triangles[3] = first + 6;
			triangles[4] = first + 8;
			triangles[5] = first + 12;
			triangles[6] = first + 3;
			triangles[7] = first + 7;
			triangles[8] = first + 9;
			triangles[9] = first + 9;
			triangles[10] = first + 7;
			triangles[11] = first + 13;
			AppendSplineModelIndices(p_model->m_groups->m_primitives->m_indexBuffer, triangles, sizeof(triangles));
		}
		if (m_closed != FALSE) {
			LegoU16 last = arrow * 8;
			triangles[0] = last + 2;
			triangles[1] = 0;
			triangles[2] = last + 6;
			triangles[3] = last + 6;
			triangles[4] = 0;
			triangles[5] = 4;
			triangles[6] = last + 3;
			triangles[7] = last + 7;
			triangles[8] = 1;
			triangles[9] = 1;
			triangles[10] = last + 7;
			triangles[11] = 5;
			AppendSplineModelIndices(p_model->m_groups->m_primitives->m_indexBuffer, triangles, sizeof(triangles));
		}
		indices = p_model->m_groups->m_primitives->m_indexBuffer;
		DecompThiscallVoid(&((const RendererIndexBufferDispatch*) indices->m_vtable)->m_unlock, indices, 1, 1);
	}

	// Packet 1: the control point tangents. The slot has no texture (-1).
	packet = &p_model->m_groups->m_primitives[1];
	packet->m_material = g_splineArrowMaterial;
	packet->m_unk0x14 = 0;
	packet->m_slotCount = 0;
	packet->m_coordinateSetCount = 1;
	slot = packet->m_slotCount;
	if (slot < 4) {
		packet->m_slotCount = slot + 1;
		ModelPrimitiveTextureSlot* stage = &packet->m_slots[slot];
		stage->m_unk0x00 = 0;
		stage->m_texture = -1;
		stage->m_coordinateSet = 0;
		stage->m_flags = 3;
		packet->m_unk0x14 |= 1;
	}
	packet->m_primitiveCount = (LegoU16) m_segmentCount;
	packet->m_vertexCount = (LegoU16) (m_segmentCount * 2);
	RendererVertexBuffer* vertices = DecompThiscall(
		&((const RendererMainDispatch*) g_displayRenderer->m_vtable)->m_createVertexBuffer,
		g_displayRenderer,
		0xb,
		packet->m_vertexCount,
		1,
		0
	);
	packet->m_vertexBuffer = vertices;
	const RendererVertexBufferDispatch* vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	if (DecompThiscall(&vertexDispatch->m_lock, vertices, 0, 0, 1, 0) == 1) {
		vertices = packet->m_vertexBuffer;
		DecompThiscallVoid(&((const RendererVertexBufferDispatch*) vertices->m_vtable)->m_setCursor, vertices, 0);
		for (LegoU16 point = 0; point < m_segmentCount; point++) {
			const SplineSegment* controlPoint = &m_segments[point];
			vertices = packet->m_vertexBuffer;
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentPosition, vertices, &controlPoint->m_vector0x00);
			Vector3 normal;
			normal.m_x = 0.0f;
			normal.m_y = 0.0f;
			normal.m_z = 1.0f;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentNormal, vertices, &normal);
			RendererTextureCoordinate coordinate;
			coordinate.m_u = 0.0f;
			coordinate.m_v = 0.0f;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentTextureCoordinate, vertices, 0, &coordinate);
			DecompThiscallVoid(&vertexDispatch->m_advanceCursor, vertices);

			controlPoint = &m_segments[point];
			Vector3 tip;
			tip.m_x = controlPoint->m_vector0x0c.m_x + controlPoint->m_vector0x00.m_x;
			tip.m_y = controlPoint->m_vector0x0c.m_y + controlPoint->m_vector0x00.m_y;
			tip.m_z = controlPoint->m_vector0x0c.m_z + controlPoint->m_vector0x00.m_z;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentPosition, vertices, &tip);
			Vector3 tipNormal;
			tipNormal.m_x = 0.0f;
			tipNormal.m_y = 0.0f;
			tipNormal.m_z = 1.0f;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentNormal, vertices, &tipNormal);
			RendererTextureCoordinate tipCoordinate;
			tipCoordinate.m_u = 0.0f;
			tipCoordinate.m_v = 0.0f;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentTextureCoordinate, vertices, 0, &tipCoordinate);
			DecompThiscallVoid(&vertexDispatch->m_advanceCursor, vertices);
		}
		vertices = packet->m_vertexBuffer;
		DecompThiscallVoid(&((const RendererVertexBufferDispatch*) vertices->m_vtable)->m_unlock, vertices, 1);
	}
	indices = DecompThiscall(
		&((const RendererMainDispatch*) g_displayRenderer->m_vtable)->m_createIndexBuffer,
		g_displayRenderer,
		3,
		packet->m_primitiveCount * 2
	);
	packet->m_indexBuffer = indices;
	if (DecompThiscall(&((const RendererIndexBufferDispatch*) indices->m_vtable)->m_lock, indices, 0, 0, 1) == 1) {
		LegoU16 line[2];
		LegoU16 first = 0;
		for (LegoU16 point = 0; point < m_segmentCount; point++) {
			line[0] = first;
			line[1] = first + 1;
			AppendSplineModelIndices(packet->m_indexBuffer, line, sizeof(line));
			first += 2;
		}
		indices = packet->m_indexBuffer;
		DecompThiscallVoid(&((const RendererIndexBufferDispatch*) indices->m_vtable)->m_unlock, indices, 1, 1);
	}
	*(LegoFloat*) &p_model->m_unk0x08 = 10000.0f;
}
