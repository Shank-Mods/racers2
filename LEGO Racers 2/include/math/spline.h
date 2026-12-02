#ifndef LEGORACERS2_SPLINE_H
#define LEGORACERS2_SPLINE_H

#include "decomp.h"
#include "math/mathhelpers.h"
#include "math/vector3.h"
#include "types.h"

struct SplineSegment {
	Vector3 m_vector0x00; // 0x00
	Vector3 m_vector0x0c; // 0x0c
	LegoFloat m_length;   // 0x18
	LegoU32 m_flags;      // 0x1c
};

DECOMP_SIZE_ASSERT(SplineSegment, 0x20);

// Where new control points (splines, AI quad corners) start before their
// template's values are copied in: (0, 0, 7), tangent (0, 1, 0). Retail
// builds them at start-up in the unit that also holds the multimedia timer;
// defined in math/spline.cpp.
extern Vector3Value g_splineDefaultPoint;
extern Vector3Value g_splineDefaultTangent;

struct ModelResource;

class SplinePath {
public:
	LegoU8 m_unk0x00[0x58];
	SplineSegment* m_segments; // 0x58
	LegoS32 m_closed;          // 0x5c
	LegoS32 m_segmentCount;    // 0x60
	LegoU8 m_unk0x64[4];
	LegoFloat m_totalLength;       // 0x68
	LegoS32 m_cachedSegmentIndex;  // 0x6c
	LegoS32 m_cachedSampleIndex;   // 0x70
	Vector3 m_cachedPositions[16]; // 0x74-0x133
	LegoFloat m_cachedLengths[16]; // 0x134-0x173
	SplineBasis* m_basis;          // 0x174
	ModelResource* m_editorModel;  // 0x178, development mode only (SplineObject)

	// Editor model (development mode): arrows along the curve and a line
	// along each control point's tangent. See game/world/editormodels.h.
	void AddSegmentArrows(LegoS32* p_vertex, LegoS32 p_segmentIndex);
	void AddStartArrow(LegoS32* p_vertex);
	void AddArrow(LegoS32* p_vertex, const Vector3* p_position, const Vector3* p_direction, const Vector3* p_up);
	void MakeModel(ModelResource* p_model);

	LegoFloat FUN_004d1a20();
	LegoFloat FUN_004d1a70();
	LegoFloat FUN_004d1aa0(LegoS32 p_segmentIndex, LegoFloat p_t, LegoFloat p_startT, LegoS32 p_storeLength);
	LegoFloat FUN_004d1d90(Vector3* p_result, LegoFloat p_distance, LegoS32* p_segmentIndex);
	Vector3* FUN_004d0f60(Vector3* p_result, LegoS32 p_segmentIndex, LegoFloat p_t);
	Vector3* FUN_004d11c0(Vector3* p_result, LegoS32 p_segmentIndex, LegoFloat p_t);
	Vector3* FUN_004d1390(Vector3* p_result, LegoS32 p_segmentIndex, LegoFloat p_t);
};

void FUN_004d1800(const Vector3* p_reference, Vector3* p_adjustable);
void LoadSplineArrowMaterial(LegoS16* p_material, LegoS16* p_texture);

// The spline editor model's material and texture (shared by every spline).
extern LegoS16 g_splineArrowMaterial;
extern LegoS16 g_splineArrowTexture;

#endif // LEGORACERS2_SPLINE_H
