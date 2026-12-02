#ifndef LR2_VISUALISATION_H
#define LR2_VISUALISATION_H

#include "decomp.h"
#include "math/matrix3.h"
#include "math/vector3.h"
#include "types.h"

// Debug visualisation ("viz", PS2 vizAddMesh and friends): development-mode
// shapes (kill zones, checkpoint links) appended every frame to one shared
// model, g_vizModel. Every entry point does nothing while that model is NULL.
// Retail never sets it on the PC, so nothing is drawn there even in
// development mode; see docs/wip/dev-tools-viz.md.

struct ModelResource;
class RendererIndexBuffer;

// Colour as the PS2 code wrote it (red first). VizSource::WriteVertices swaps
// red and blue for Direct3D.
struct VizColour {
	LegoU8 m_red;   // 0x00
	LegoU8 m_green; // 0x01
	LegoU8 m_blue;  // 0x02
	LegoU8 m_alpha; // 0x03
};

DECOMP_SIZE_ASSERT(VizColour, 0x04);

// Scale, then rotate, then translate.
class VizTransform {
public:
	VizTransform() {}
	VizTransform(const Vector3* p_translation, const Matrix3* p_rotation, const Vector3* p_scale);

	void ApplyToFrame(Vector3* p_position, Matrix3* p_rotation) const;
	void ApplyInverse(Vector3* p_position) const;
	void Apply(Vector3* p_position) const;

	Vector3 m_translation; // 0x00
	Matrix3 m_rotation;    // 0x0c
	Vector3 m_scale;       // 0x30
};

DECOMP_SIZE_ASSERT(VizTransform, 0x3c);

// Source of one mesh being appended: an array of m_count positions (or of
// m_count triangles of three 16-bit indices) m_stride bytes apart, and the
// renderer buffer of the shared model it goes into.
class VizSource {
public:
	VizSource();

	void Set(LegoS32 p_count, const void* p_data, LegoS32 p_stride);
	void WriteVertices(LegoS32 p_start, VizColour p_colour, const VizTransform* p_world, const VizTransform* p_local);
	void WriteTriangles(LegoS32 p_vertexStart, LegoS32 p_triangleStart, LegoU32 p_flip);
	LegoBool32 WouldOverflowVertices(LegoS32 p_used);
	LegoBool32 WouldOverflowTriangles(LegoS32 p_used);

	// Retail calls the shared one-store setter at 0x00502a10 (annotated as
	// ControllerLoadingProgress::SetControllerSelectionProgressValue; the
	// linker folded the identical bodies). Out of line here, ours fold the
	// same way, but which copy survives decides whether that annotation still
	// resolves, so it stays inline.
	void SetBuffer(void* p_buffer) { m_buffer = p_buffer; }

	const void* m_data; // 0x00
	LegoS32 m_stride;   // 0x04
	void* m_buffer;     // 0x08, RendererVertexBuffer* or RendererIndexBuffer*
	LegoS32 m_count;    // 0x0c
};

DECOMP_SIZE_ASSERT(VizSource, 0x10);

extern ModelResource* g_vizModel;

LegoBool32 IsVizActive();
void SetVizVertices(const void* p_vertices, LegoS32 p_count, LegoS32 p_stride);
void SetVizTriangles(const void* p_indices, LegoS32 p_count, LegoS32 p_stride);
void VizAddMesh(const Vector3* p_position, const Matrix3* p_rotation, const Vector3* p_scale, LegoU32 p_viewerInside);
void VizFinishFrame();
void VizAddShape(
	const Vector3* p_position,
	const Matrix3* p_rotation,
	const Vector3* p_scale,
	const Vector3* p_vertices,
	LegoS32 p_vertexCount,
	const LegoU16* p_indices,
	LegoS32 p_indexCount,
	LegoU32 p_viewerInside
);
void VizAddWorldMesh(
	const Vector3* p_vertices,
	const LegoU16* p_indices,
	LegoS32 p_vertexCount,
	LegoS32 p_triangleCount
);
void VizDrawCylinder(const Vector3* p_base, const Vector3* p_direction, LegoFloat p_radius, LegoFloat p_length);
void VizDrawSphere(const Vector3* p_position, LegoFloat p_radius);
void VizSetColour(const VizColour* p_colour);
void VizSetTransparent(LegoU32 p_transparent);
void VizResetState(LegoU32 p_resetViewer);
LegoU32 VizIsViewerInsideCylinder(
	const Vector3* p_base,
	const Vector3* p_direction,
	LegoFloat p_radius,
	LegoFloat p_length
);
LegoU32 VizIsViewerInsideSphere(const Vector3* p_position, LegoFloat p_radius);

// Unit shapes built at start-up (visualisationshapes.cpp).
LegoS32 VizCubeGeneric(Vector3* p_vertices, LegoS32* p_vertexCount, LegoU16* p_indices, LegoS32* p_indexCount);
LegoS32 VizConeGeneric(Vector3* p_vertices, LegoS32* p_vertexCount, LegoU16* p_indices, LegoS32* p_indexCount);
LegoS32 VizSphereGeneric(Vector3* p_vertices, LegoS32* p_vertexCount, LegoU16* p_indices, LegoS32* p_indexCount);
LegoS32 VizArrowGeneric(Vector3* p_vertices, LegoS32* p_vertexCount, LegoU16* p_indices, LegoS32* p_indexCount);
LegoS32 VizCylinderGeneric(Vector3* p_vertices, LegoS32* p_vertexCount, LegoU16* p_indices, LegoS32* p_indexCount);

extern Vector3* g_vizCylinderVertices;
extern LegoU16* g_vizCylinderIndices;
extern LegoS32 g_vizCylinderVertexCount;
extern LegoS32 g_vizCylinderIndexCount;
extern Vector3* g_vizSphereVertices;
extern LegoU16* g_vizSphereIndices;
extern LegoS32 g_vizSphereVertexCount;
extern LegoS32 g_vizSphereIndexCount;

#endif // LR2_VISUALISATION_H
