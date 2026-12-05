#include "render/debug/visualisation.h"

#include "core/application/application.h"
#include "math/quaternion.h"
#include "memory/memoryblock.h"
#include "render/buffers/rendererbufferobjects.h"
#include "render/models/modelresource.h"

// Debug visualisation, per-frame part (PS2 vizAddMesh and its helpers).
// The file-scope state below is built by start-up routines, one per
// variable (markers in core/runtime/staticinitializers.h).

inline static void SetIdentityRotation(Matrix3* p_rotation)
{
	// Retail fills with a byte held in a temporary, not an immediate.
	LegoU8 zero = 0;
	FillMemoryBlock(p_rotation, zero, sizeof(Matrix3));
	p_rotation->m_values[2][2] = 1.0f;
	p_rotation->m_values[1][1] = 1.0f;
	p_rotation->m_values[0][0] = 1.0f;
}

// A transform that starts as the identity.
struct VizIdentityTransform : VizTransform {
	VizIdentityTransform()
	{
		Vector3 scale;
		scale.m_x = 1.0f;
		scale.m_y = 1.0f;
		scale.m_z = 1.0f;
		Matrix3 rotation;
		SetIdentityRotation(&rotation);
		Vector3 translation;
		translation.m_x = 0.0f;
		translation.m_y = 0.0f;
		translation.m_z = 0.0f;
		// The real constructor runs on this object directly (VC6 accepts the
		// explicit call), as retail's start-up code calls it on the global.
#if LR2_MSVC_X86_TRICKS
		this->VizTransform::VizTransform(&translation, &rotation, &scale);
#else
		// Standard C++ has no explicit constructor call; VizTransform has no
		// virtual functions, so assigning a constructed one is the same.
		*static_cast<VizTransform*>(this) = VizTransform(&translation, &rotation, &scale);
#endif
	}
	VizIdentityTransform& operator=(const VizTransform& p_transform)
	{
		VizTransform::operator=(p_transform);
		return *this;
	}
};

// A colour set at start-up (alpha first, as retail stores it).
struct VizColourValue : VizColour {
	VizColourValue(LegoU8 p_red, LegoU8 p_green, LegoU8 p_blue, LegoU8 p_alpha)
	{
		m_alpha = p_alpha;
		m_red = p_red;
		m_green = p_green;
		m_blue = p_blue;
	}
	VizColourValue& operator=(const VizColour& p_colour)
	{
		VizColour::operator=(p_colour);
		return *this;
	}
};

// Transform applied to everything added (VizResetState restores the default).
// GLOBAL: LEGORACERS2 0x00684400
VizIdentityTransform g_vizTransform;

// GLOBAL: LEGORACERS2 0x006844c4
VizColourValue g_vizColour(0x80, 0x80, 0x80, 0xff);

// Used by the "viewer inside the shape" tests.
// GLOBAL: LEGORACERS2 0x00684480
Vector3Value g_vizViewerPosition(0.0f, 0.0f, 0.0f);

// Two application values read at start-up and never used.
// GLOBAL: LEGORACERS2 0x006843e8
LegoU32 g_vizApplicationValue0x5c = GetApplication()->GetValue0x5c();

// GLOBAL: LEGORACERS2 0x006844a8
LegoU32 g_vizApplicationValue0x60 = GetApplication()->GetValue0x60();

// GLOBAL: LEGORACERS2 0x00684490
VizSource g_vizVertexSource;

// GLOBAL: LEGORACERS2 0x006844b0
VizSource g_vizTriangleSource;

// GLOBAL: LEGORACERS2 0x00684440
VizIdentityTransform g_vizDefaultTransform;

// GLOBAL: LEGORACERS2 0x006844a4
VizColourValue g_vizDefaultColour(0x80, 0x80, 0x80, 0xff);

// Viewer position copied in by VizResetState; never set to anything but zero.
// GLOBAL: LEGORACERS2 0x006843f0
Vector3Value g_vizDefaultViewerPosition(0.0f, 0.0f, 0.0f);

// Sets the shared mesh's flags 0x6 (drawn transparent) while adding.
// GLOBAL: LEGORACERS2 0x006844c8
LegoU32 g_vizTransparent;

// GLOBAL: LEGORACERS2 0x006844cc
LegoU32 g_vizViewerSet;

// The shared model: group 0's primitive 0 receives every shape. Never set
// in retail.
// GLOBAL: LEGORACERS2 0x006844d4
ModelResource* g_vizModel;

// GLOBAL: LEGORACERS2 0x006844d8
LegoU32 g_vizDefaultTransparent;

// GLOBAL: LEGORACERS2 0x006844dc
LegoU32 g_vizDefaultViewerSet;

// FUNCTION: LEGORACERS2 0x004e86b0
LegoBool32 IsVizActive()
{
	return g_vizModel != NULL;
}

// FUNCTION: LEGORACERS2 0x004e86c0
void SetVizVertices(const void* p_vertices, LegoS32 p_count, LegoS32 p_stride)
{
	if (IsVizActive()) {
		g_vizVertexSource.Set(p_count, p_vertices, p_stride);
	}
}

// FUNCTION: LEGORACERS2 0x004e86f0
void SetVizTriangles(const void* p_indices, LegoS32 p_count, LegoS32 p_stride)
{
	if (IsVizActive()) {
		g_vizTriangleSource.Set(p_count, p_indices, p_stride);
	}
}

// Appends the current sources (SetVizVertices/SetVizTriangles) to the shared
// mesh, placed by the local transform and then by g_vizTransform, in
// g_vizColour. The PC ignores p_viewerInside (always unflipped triangles).
// STUB: LEGORACERS2 0x004e8720
void VizAddMesh(const Vector3* p_position, const Matrix3* p_rotation, const Vector3* p_scale, LegoU32 p_viewerInside)
{
	if (!IsVizActive()) {
		return;
	}

	VizTransform local(p_position, p_rotation, p_scale);
	ModelPrimitiveTextureRecord* mesh = g_vizModel->m_groups->m_primitives;
	RendererVertexBuffer* vertices = mesh->m_vertexBuffer;
	RendererIndexBuffer* indices = mesh->m_indexBuffer;
	if (g_vizTransparent != 0) {
		mesh->m_flags |= 6;
	}
	else {
		mesh->m_flags &= ~6;
	}
	g_vizVertexSource.SetBuffer(vertices);
	g_vizTriangleSource.SetBuffer(indices);

	LegoS32 vertexCount = mesh->m_vertexCount;
	LegoS32 triangleCount = mesh->m_primitiveCount;
	if (g_vizVertexSource.WouldOverflowVertices(vertexCount)) {
		Application* application = GetApplication();
		DecompThiscallVoid(&application->m_vtable->m_diagnostic, application, "visualisation vertex buffer full");
		return;
	}
	if (g_vizTriangleSource.WouldOverflowTriangles(triangleCount)) {
		Application* application = GetApplication();
		DecompThiscallVoid(&application->m_vtable->m_diagnostic, application, "visualisation triangle buffer full");
		return;
	}

	g_vizVertexSource.WriteVertices(vertexCount, (const VizColour&) g_vizColour, &g_vizTransform, &local);
	g_vizTriangleSource.WriteTriangles(vertexCount, triangleCount, 0);
	mesh->m_vertexCount = (LegoU16) (vertexCount + g_vizVertexSource.m_count);
	mesh->m_primitiveCount = (LegoU16) (triangleCount + g_vizTriangleSource.m_count);
}

// Retail 0x004e8830 (VizFinishFrame) is in game/runtime/gamerenderaudio.cpp.

// One of the unit shapes (positions and index triples).
// FUNCTION: LEGORACERS2 0x004e8890
void VizAddShape(
	const Vector3* p_position,
	const Matrix3* p_rotation,
	const Vector3* p_scale,
	const Vector3* p_vertices,
	LegoS32 p_vertexCount,
	const LegoU16* p_indices,
	LegoS32 p_indexCount,
	LegoU32 p_viewerInside
)
{
	if (IsVizActive()) {
		SetVizVertices(p_vertices, p_vertexCount, sizeof(Vector3));
		SetVizTriangles(p_indices, p_indexCount / 3, 3 * sizeof(LegoU16));
		VizAddMesh(p_position, p_rotation, p_scale, p_viewerInside);
		SetVizVertices(NULL, 0, 0);
		SetVizTriangles(NULL, 0, 0);
	}
}

// A mesh whose positions are already in world space (the kill boxes).
// FUNCTION: LEGORACERS2 0x004e8900
void VizAddWorldMesh(
	const Vector3* p_vertices,
	const LegoU16* p_indices,
	LegoS32 p_vertexCount,
	LegoS32 p_triangleCount
)
{
	SetVizVertices(p_vertices, p_vertexCount, sizeof(Vector3));
	SetVizTriangles(p_indices, p_triangleCount, 3 * sizeof(LegoU16));
	Vector3 scale;
	scale.m_x = 1.0f;
	scale.m_y = 1.0f;
	scale.m_z = 1.0f;
	Matrix3 rotation;
	SetIdentityRotation(&rotation);
	Vector3 position;
	position.m_x = 0.0f;
	position.m_y = 0.0f;
	position.m_z = 0.0f;
	VizAddMesh(&position, &rotation, &scale, 0);
	SetVizVertices(NULL, 0, 0);
	SetVizTriangles(NULL, 0, 0);
}

// A cylinder (rod) from p_base along the unit vector p_direction.
// FUNCTION: LEGORACERS2 0x004e89e0
void VizDrawCylinder(const Vector3* p_base, const Vector3* p_direction, LegoFloat p_radius, LegoFloat p_length)
{
	if (IsVizActive()) {
		Vector3 up;
		Vector3 scale;
		scale.m_x = p_radius;
		scale.m_y = p_length;
		scale.m_z = p_radius;
		up.m_x = 0.0f;
		up.m_y = 1.0f;
		up.m_z = 0.0f;
		Matrix3 rotation;
		rotation.SetMatrixFromTwoVectors(&up, p_direction);
		VizAddShape(
			p_base,
			&rotation,
			&scale,
			g_vizCylinderVertices,
			g_vizCylinderVertexCount,
			g_vizCylinderIndices,
			g_vizCylinderIndexCount,
			VizIsViewerInsideCylinder(p_base, p_direction, p_radius, p_length)
		);
	}
}

// FUNCTION: LEGORACERS2 0x004e8a80
void VizDrawSphere(const Vector3* p_position, LegoFloat p_radius)
{
	if (IsVizActive()) {
		Matrix3 rotation;
		SetIdentityRotation(&rotation);
		Vector3 scale;
		scale.m_x = p_radius;
		scale.m_y = p_radius;
		scale.m_z = p_radius;
		VizAddShape(
			p_position,
			&rotation,
			&scale,
			g_vizSphereVertices,
			g_vizSphereVertexCount,
			g_vizSphereIndices,
			g_vizSphereIndexCount,
			VizIsViewerInsideSphere(p_position, p_radius)
		);
	}
}

// FUNCTION: LEGORACERS2 0x004e8b40
void VizSetColour(const VizColour* p_colour)
{
	if (IsVizActive()) {
		g_vizColour = *p_colour;
	}
}

// FUNCTION: LEGORACERS2 0x004e8b60
void VizSetTransparent(LegoU32 p_transparent)
{
	if (IsVizActive()) {
		g_vizTransparent = p_transparent;
	}
}

// STUB: LEGORACERS2 0x004e8b80
void VizResetState(LegoU32 p_resetViewer)
{
	if (IsVizActive()) {
		g_vizTransparent = g_vizDefaultTransparent;
		g_vizViewerSet = g_vizDefaultViewerSet;
		g_vizTransform = g_vizDefaultTransform;
		g_vizColour = g_vizDefaultColour;
		if (p_resetViewer != 0) {
			g_vizViewerPosition = g_vizDefaultViewerPosition;
			g_vizViewerSet = 1;
		}
	}
}

// STUB: LEGORACERS2 0x004e8c00
LegoU32 VizIsViewerInsideCylinder(
	const Vector3* p_base,
	const Vector3* p_direction,
	LegoFloat p_radius,
	LegoFloat p_length
)
{
	if (p_radius < 0.0001f || p_length < 0.0001f) {
		return 0;
	}

	Vector3 position = *p_base;
	Quaternion orientation;
	orientation.m_x = p_direction->m_x;
	orientation.m_y = p_direction->m_y;
	orientation.m_z = p_direction->m_z;
	orientation.m_w = 1.0f;
	orientation.Normalize();
	Matrix3 rotation;
	rotation.FUN_004a4d30(&orientation.m_x);
	g_vizTransform.ApplyToFrame(&position, &rotation);

	Vector3 viewer = g_vizViewerPosition;
	Vector3 scale;
	scale.m_z = p_radius;
	scale.m_x = p_radius;
	scale.m_y = p_length;
	VizTransform local(&position, &rotation, &scale);
	local.ApplyInverse(&viewer);
	if (viewer.m_y >= 0.0f && viewer.m_y <= 1.0f && viewer.m_x * viewer.m_x + viewer.m_z * viewer.m_z <= 1.0f) {
		return 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x004e8d60
LegoU32 VizIsViewerInsideSphere(const Vector3* p_position, LegoFloat p_radius)
{
	if (p_radius < 0.0001f) {
		return 0;
	}

	Vector3 position = *p_position;
	g_vizTransform.Apply(&position);
	Vector3 viewer = g_vizViewerPosition;
	Vector3 scale;
	scale.m_x = p_radius;
	scale.m_y = p_radius;
	scale.m_z = p_radius;
	Matrix3 rotation;
	SetIdentityRotation(&rotation);
	VizTransform local(&position, &rotation, &scale);
	local.ApplyInverse(&viewer);
	if (viewer.m_x * viewer.m_x + (viewer.m_y * viewer.m_y + viewer.m_z * viewer.m_z) <= 1.0f) {
		return 1;
	}
	return 0;
}
