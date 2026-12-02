#include "core/debug/diagnostics.h"
#include "math/vector3.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/buffers/rendererbufferobjects.h"
#include "render/debug/visualisation.h"
#include "render/models/modelresource.h"

#include <math.h>

// Debug visualisation, shape part: the unit shapes the per-frame code
// (visualisation.cpp) adds, built once at start-up, and the source and
// transform helpers. Retail 0x00502d00 (2*pi static initialiser, stored at
// 0x006fc188 and never read) is left out.

// GLOBAL: LEGORACERS2 0x00537508
static const LegoFloat c_vizPi = 3.14159274f;

// Direct3D colour byte order.
struct VizDeviceColour {
	LegoU8 m_blue;
	LegoU8 m_green;
	LegoU8 m_red;
	LegoU8 m_alpha;
};

// Two triangles per face of the cube below.
// GLOBAL: LEGORACERS2 0x0054bacc
LegoU16 g_vizCubeIndexTable[36] = {0, 1, 2, 2, 3, 0, 6, 5, 4, 7, 6, 4, 2, 6, 7, 2, 7, 3,
								   4, 5, 1, 0, 4, 1, 5, 6, 2, 5, 2, 1, 4, 3, 7, 0, 3, 4};

// GLOBAL: LEGORACERS2 0x006f9be8
Vector3 g_vizArrowVertexStorage[18];

// GLOBAL: LEGORACERS2 0x006f9cc0
Vector3 g_vizConeVertexStorage[10];

// GLOBAL: LEGORACERS2 0x006f9d38
LegoU16 g_vizConeIndexStorage[48];

// GLOBAL: LEGORACERS2 0x006f9da0
LegoU16 g_vizSphereIndexStorage[3072];

// GLOBAL: LEGORACERS2 0x006fb5a4
LegoU16 g_vizCubeIndexStorage[36];

// GLOBAL: LEGORACERS2 0x006fb5f0
Vector3 g_vizCylinderVertexStorage[34];

// GLOBAL: LEGORACERS2 0x006fb78c
LegoU16 g_vizArrowIndexStorage[84];

// GLOBAL: LEGORACERS2 0x006fb8a0
Vector3 g_vizSphereVertexStorage[144];

// GLOBAL: LEGORACERS2 0x006fbf78
LegoU16 g_vizCylinderIndexStorage[192];

// GLOBAL: LEGORACERS2 0x006fc100
Vector3 g_vizCubeVertexStorage[8];

// GLOBAL: LEGORACERS2 0x0054baa4
Vector3* g_vizCylinderVertices = g_vizCylinderVertexStorage;

// GLOBAL: LEGORACERS2 0x0054baa8
LegoU16* g_vizCylinderIndices = g_vizCylinderIndexStorage;

// GLOBAL: LEGORACERS2 0x0054baac
Vector3* g_vizArrowVertices = g_vizArrowVertexStorage;

// GLOBAL: LEGORACERS2 0x0054bab0
LegoU16* g_vizArrowIndices = g_vizArrowIndexStorage;

// GLOBAL: LEGORACERS2 0x0054bab4
Vector3* g_vizCubeVertices = g_vizCubeVertexStorage;

// GLOBAL: LEGORACERS2 0x0054bab8
LegoU16* g_vizCubeIndices = g_vizCubeIndexStorage;

// GLOBAL: LEGORACERS2 0x0054babc
Vector3* g_vizSphereVertices = g_vizSphereVertexStorage;

// GLOBAL: LEGORACERS2 0x0054bac0
LegoU16* g_vizSphereIndices = g_vizSphereIndexStorage;

// GLOBAL: LEGORACERS2 0x0054bac4
Vector3* g_vizConeVertices = g_vizConeVertexStorage;

// GLOBAL: LEGORACERS2 0x0054bac8
LegoU16* g_vizConeIndices = g_vizConeIndexStorage;

// GLOBAL: LEGORACERS2 0x006fc160
LegoS32 g_vizCylinderVertexCount;

// GLOBAL: LEGORACERS2 0x006fc164
LegoS32 g_vizCylinderIndexCount;

// GLOBAL: LEGORACERS2 0x006fc168
LegoS32 g_vizArrowVertexCount;

// GLOBAL: LEGORACERS2 0x006fc16c
LegoS32 g_vizArrowIndexCount;

// GLOBAL: LEGORACERS2 0x006fc170
LegoS32 g_vizCubeVertexCount;

// GLOBAL: LEGORACERS2 0x006fc174
LegoS32 g_vizCubeIndexCount;

// GLOBAL: LEGORACERS2 0x006fc178
LegoS32 g_vizSphereVertexCount;

// GLOBAL: LEGORACERS2 0x006fc17c
LegoS32 g_vizSphereIndexCount;

// GLOBAL: LEGORACERS2 0x006fc180
LegoS32 g_vizConeVertexCount;

// GLOBAL: LEGORACERS2 0x006fc184
LegoS32 g_vizConeIndexCount;

// A corner of the unit cube. Retail builds the table as a function-local
// static array of a class with a constructor and an empty destructor
// (registered with atexit as 0x00501ff0).
struct VizCubeCorner {
	VizCubeCorner(LegoFloat p_x, LegoFloat p_y, LegoFloat p_z)
	{
		m_position.m_x = p_x;
		m_position.m_y = p_y;
		m_position.m_z = p_z;
	}
	~VizCubeCorner() {}

	Vector3 m_position;
};

// Cube from -1 to 1: 8 corners, 12 triangles.
// STUB: LEGORACERS2 0x00501e70
LegoS32 VizCubeGeneric(Vector3* p_vertices, LegoS32* p_vertexCount, LegoU16* p_indices, LegoS32* p_indexCount)
{
	static VizCubeCorner s_corners[8] = {
		VizCubeCorner(-1.0f, -1.0f, -1.0f),
		VizCubeCorner(1.0f, -1.0f, -1.0f),
		VizCubeCorner(1.0f, -1.0f, 1.0f),
		VizCubeCorner(-1.0f, -1.0f, 1.0f),
		VizCubeCorner(-1.0f, 1.0f, -1.0f),
		VizCubeCorner(1.0f, 1.0f, -1.0f),
		VizCubeCorner(1.0f, 1.0f, 1.0f),
		VizCubeCorner(-1.0f, 1.0f, 1.0f),
	};

	*p_indexCount = 36;
	*p_vertexCount = 8;
	LegoS32 vertex = 0;
	do {
		p_vertices[vertex] = s_corners[vertex].m_position;
		vertex++;
	} while (vertex < *p_vertexCount);

	LegoS32 pairCount = *p_indexCount / 2;
	LegoU32* target = (LegoU32*) p_indices;
	const LegoU32* source = (const LegoU32*) g_vizCubeIndexTable;
	while (pairCount-- != 0) {
		*target++ = *source++;
	}
	return 1;
}

// Cone of radius 1 from y = 0 to its apex at y = 1: a ring of 8, the apex
// (vertex 8) and the base centre (vertex 9).
// STUB: LEGORACERS2 0x00502000
LegoS32 VizConeGeneric(Vector3* p_vertices, LegoS32* p_vertexCount, LegoU16* p_indices, LegoS32* p_indexCount)
{
	LegoFloat angle = 0.0f;
	*p_indexCount = 0;
	Vector3 point;
	point.m_y = 0.0f;
	*p_vertexCount = 0;
	do {
		point.m_x = (LegoFloat) cos(angle);
		point.m_z = (LegoFloat) sin(angle);
		p_vertices[*p_vertexCount] = point;
		(*p_vertexCount)++;
		angle += c_vizPi * 0.25f;
	} while (*p_vertexCount < 8);

	if (*p_vertexCount + 2 > 10) {
		ReportFatalError("Wrong Number Of Vertices.");
	}
	point.m_x = 0.0f;
	point.m_y = 1.0f;
	point.m_z = 0.0f;
	Vector3 apex = point;
	point.m_x = 0.0f;
	point.m_y = 0.0f;
	point.m_z = 0.0f;
	p_vertices[*p_vertexCount] = apex;
	(*p_vertexCount)++;
	p_vertices[*p_vertexCount] = point;
	(*p_vertexCount)++;

	for (LegoS32 corner = 0; corner < 8;) {
		if (*p_indexCount + 6 > 48) {
			ReportFatalError("Wrong Number Of Indices.");
		}
		LegoS32 next = (corner + 1) % 8;
		p_indices[(*p_indexCount)++] = (LegoU16) corner;
		p_indices[(*p_indexCount)++] = (LegoU16) next;
		p_indices[(*p_indexCount)++] = 8;
		p_indices[(*p_indexCount)++] = (LegoU16) next;
		p_indices[(*p_indexCount)++] = (LegoU16) corner;
		p_indices[(*p_indexCount)++] = 9;
		corner++;
	}
	return 1;
}

// Sphere of radius 1: 9 rings (pole to pole) of 16 vertices.
// STUB: LEGORACERS2 0x00502180
LegoS32 VizSphereGeneric(Vector3* p_vertices, LegoS32* p_vertexCount, LegoU16* p_indices, LegoS32* p_indexCount)
{
	LegoFloat longitudeStep = (c_vizPi + c_vizPi) * 0.0625f;
	LegoFloat latitudeStep = c_vizPi * 0.125f;
	LegoS32 ring;
	*p_vertexCount = 0;
	*p_indexCount = 0;
	for (ring = 0; ring <= 8; ring++) {
		LegoFloat latitude = ring * latitudeStep;
		LegoFloat ringRadius = (LegoFloat) sin(latitude);
		LegoFloat height = -(LegoFloat) cos(latitude);
		for (LegoS32 segment = 0; segment < 16; segment++) {
			LegoFloat longitude = segment * longitudeStep;
			Vector3* vertex = &p_vertices[*p_vertexCount];
			vertex->m_x = (LegoFloat) sin(longitude) * ringRadius;
			vertex->m_y = height;
			vertex->m_z = -(LegoFloat) cos(longitude) * ringRadius;
			(*p_vertexCount)++;
			if (*p_vertexCount > 144) {
				ReportFatalError("Wrong Number Of Vertices.");
			}
		}
	}

	for (ring = 0; ring < 8; ring++) {
		LegoS32 row = ring * 16;
		LegoS32 nextRow = (ring + 1) * 16;
		for (LegoS32 segment = 0; segment < 16;) {
			LegoS32 next = (segment + 1) % 16;
			if (*p_indexCount + 6 > 3072) {
				ReportFatalError("Too Many Indices in VizSphere.");
			}
			p_indices[(*p_indexCount)++] = (LegoU16) (row + segment);
			p_indices[(*p_indexCount)++] = (LegoU16) (nextRow + next);
			p_indices[(*p_indexCount)++] = (LegoU16) (row + next);
			p_indices[(*p_indexCount)++] = (LegoU16) (row + segment);
			p_indices[(*p_indexCount)++] = (LegoU16) (nextRow + segment);
			p_indices[(*p_indexCount)++] = (LegoU16) (nextRow + next);
			segment++;
		}
	}
	return 1;
}

// Arrow along +y from 0 to 1: a thin box shaft (0 to 0.8) and a cone head.
// STUB: LEGORACERS2 0x00502340
LegoS32 VizArrowGeneric(Vector3* p_vertices, LegoS32* p_vertexCount, LegoU16* p_indices, LegoS32* p_indexCount)
{
	LegoS32 coneIndexCount = 0;
	LegoS32 coneVertexCount = 0;
	LegoS32 cubeVertexCount = 0;
	LegoS32 cubeIndexCount = 0;
	Vector3 coneVertices[10];
	LegoU16 coneIndices[48];
	Vector3 cubeVertices[8];
	LegoU16 cubeIndices[36];
	VizConeGeneric(coneVertices, &coneVertexCount, coneIndices, &coneIndexCount);
	VizCubeGeneric(cubeVertices, &cubeVertexCount, cubeIndices, &cubeIndexCount);

	LegoS32 index;
	*p_vertexCount = 0;
	for (index = 0; index < coneVertexCount; index++) {
		Vector3* vertex = &coneVertices[index];
		vertex->m_x *= 0.05f;
		vertex->m_y *= 0.2f;
		vertex->m_z *= 0.05f;
		vertex->m_y += 0.8f;
		p_vertices[*p_vertexCount] = *vertex;
		(*p_vertexCount)++;
	}

	LegoS32 shaftStart = *p_vertexCount;
	for (index = 0; index < cubeVertexCount; index++) {
		Vector3* vertex = &cubeVertices[index];
		vertex->m_x *= 0.01f;
		vertex->m_y *= 0.4f;
		vertex->m_z *= 0.01f;
		vertex->m_y += 0.4f;
		p_vertices[*p_vertexCount] = *vertex;
		(*p_vertexCount)++;
	}

	*p_indexCount = 0;
	for (index = 0; index < coneIndexCount; index++) {
		p_indices[*p_indexCount] = coneIndices[index];
		(*p_indexCount)++;
	}
	for (index = 0; index < cubeIndexCount; index++) {
		p_indices[*p_indexCount] = (LegoU16) (cubeIndices[index] + shaftStart);
		// Retail checks the output's element at the loop index (a cone
		// index), not the one just written.
		if (p_indices[index] > *p_vertexCount) {
			ReportFatalError("Wrong Index.");
		}
		(*p_indexCount)++;
	}
	return 1;
}

// Cylinder of radius 1 from y = 0 to y = 1: a bottom ring of 16 (0-15), a
// top ring (16-31), the bottom centre (32) and the top centre (33).
// STUB: LEGORACERS2 0x00502550
LegoS32 VizCylinderGeneric(Vector3* p_vertices, LegoS32* p_vertexCount, LegoU16* p_indices, LegoS32* p_indexCount)
{
	LegoFloat angle = 0.0f;
	LegoFloat height = 0.0f;
	*p_indexCount = 0;
	*p_vertexCount = 0;
	do {
		Vector3* vertex = &p_vertices[*p_vertexCount];
		vertex->m_x = (LegoFloat) cos(angle);
		vertex->m_y = height;
		vertex->m_z = (LegoFloat) sin(angle);
		p_vertices[*p_vertexCount + 16] = p_vertices[*p_vertexCount];
		p_vertices[*p_vertexCount + 16].m_y += 1.0f;
		(*p_vertexCount)++;
		angle += c_vizPi * 0.125f;
	} while (*p_vertexCount < 16);

	*p_vertexCount += 16;
	Vector3 centre;
	centre.m_x = 0.0f;
	centre.m_y = 0.0f;
	centre.m_z = 0.0f;
	p_vertices[*p_vertexCount] = centre;
	(*p_vertexCount)++;
	centre.m_x = 0.0f;
	centre.m_y = 1.0f;
	centre.m_z = 0.0f;
	p_vertices[*p_vertexCount] = centre;
	(*p_vertexCount)++;

	LegoS32 segment;
	for (segment = 0; segment < 16;) {
		if (*p_indexCount + 6 > 192) {
			ReportFatalError("Too Many Indices in VizCylinder.");
		}
		LegoS32 next = (segment + 1) % 16;
		p_indices[(*p_indexCount)++] = (LegoU16) next;
		p_indices[(*p_indexCount)++] = (LegoU16) segment;
		p_indices[(*p_indexCount)++] = (LegoU16) (segment + 16);
		p_indices[(*p_indexCount)++] = (LegoU16) (segment + 16);
		p_indices[(*p_indexCount)++] = (LegoU16) (next + 16);
		p_indices[(*p_indexCount)++] = (LegoU16) next;
		segment++;
	}
	for (segment = 0; segment < 16;) {
		if (*p_indexCount + 6 > 192) {
			ReportFatalError("Too Many Indices in VizCylinder.");
		}
		LegoS32 next = (segment + 1) % 16;
		p_indices[(*p_indexCount)++] = (LegoU16) segment;
		p_indices[(*p_indexCount)++] = (LegoU16) next;
		p_indices[(*p_indexCount)++] = 32;
		p_indices[(*p_indexCount)++] = (LegoU16) (next + 16);
		p_indices[(*p_indexCount)++] = (LegoU16) (segment + 16);
		p_indices[(*p_indexCount)++] = 33;
		segment++;
	}
	return 1;
}

// Retail 0x005027a0, 0x005027e0, 0x00502820, 0x00502860 and 0x005028a0
// (static initialisers, one per shape).
// GLOBAL: LEGORACERS2 0x006fb5a0
LegoS32 g_vizCubeBuilt =
	VizCubeGeneric(g_vizCubeVertices, &g_vizCubeVertexCount, g_vizCubeIndices, &g_vizCubeIndexCount);

// GLOBAL: LEGORACERS2 0x006fbf60
LegoS32 g_vizCylinderBuilt = VizCylinderGeneric(
	g_vizCylinderVertices,
	&g_vizCylinderVertexCount,
	g_vizCylinderIndices,
	&g_vizCylinderIndexCount
);

// GLOBAL: LEGORACERS2 0x006fc0f8
LegoS32 g_vizSphereBuilt =
	VizSphereGeneric(g_vizSphereVertices, &g_vizSphereVertexCount, g_vizSphereIndices, &g_vizSphereIndexCount);

// GLOBAL: LEGORACERS2 0x006f9d98
LegoS32 g_vizConeBuilt =
	VizConeGeneric(g_vizConeVertices, &g_vizConeVertexCount, g_vizConeIndices, &g_vizConeIndexCount);

// GLOBAL: LEGORACERS2 0x006fb788
LegoS32 g_vizArrowBuilt =
	VizArrowGeneric(g_vizArrowVertices, &g_vizArrowVertexCount, g_vizArrowIndices, &g_vizArrowIndexCount);

// FUNCTION: LEGORACERS2 0x005028d0
void VizSource::Set(LegoS32 p_count, const void* p_data, LegoS32 p_stride)
{
	m_count = p_count;
	m_data = p_data;
	m_stride = p_stride;
}

// Writes m_count positions, each through p_local (if any) and p_world, into
// the vertex buffer from vertex p_start on, with p_colour and texture
// coordinates (0, 0).
// FUNCTION: LEGORACERS2 0x005028f0
void VizSource::WriteVertices(
	LegoS32 p_start,
	VizColour p_colour,
	const VizTransform* p_world,
	const VizTransform* p_local
)
{
	RendererVertexBuffer* buffer = (RendererVertexBuffer*) m_buffer;
	const RendererVertexBufferDispatch* dispatch = (const RendererVertexBufferDispatch*) buffer->m_vtable;
	if (DecompThiscall(&dispatch->m_lock, buffer, p_start, m_count, 1, 0) != 1) {
		return;
	}

	VizDeviceColour colour;
	colour.m_red = p_colour.m_red;
	colour.m_green = p_colour.m_green;
	colour.m_blue = p_colour.m_blue;
	colour.m_alpha = p_colour.m_alpha;
	const LegoU8* source = (const LegoU8*) m_data;
	buffer = (RendererVertexBuffer*) m_buffer;
	DecompThiscallVoid(&((const RendererVertexBufferDispatch*) buffer->m_vtable)->m_setCursor, buffer, p_start);
	for (LegoS32 vertex = 0; vertex < m_count; vertex++) {
		Vector3 position = *(const Vector3*) source;
		if (p_local != NULL) {
			p_local->Apply(&position);
		}
		p_world->Apply(&position);
		buffer = (RendererVertexBuffer*) m_buffer;
		DecompThiscallVoid(
			&((const RendererVertexBufferDispatch*) buffer->m_vtable)->m_setCurrentPosition,
			buffer,
			&position
		);
		buffer = (RendererVertexBuffer*) m_buffer;
		DecompThiscallVoid(
			&((const RendererVertexBufferDispatch*) buffer->m_vtable)->m_setCurrentColor,
			buffer,
			(const LegoU32*) &colour
		);
		RendererTextureCoordinate coordinate;
		coordinate.m_u = 0.0f;
		coordinate.m_v = 0.0f;
		buffer = (RendererVertexBuffer*) m_buffer;
		DecompThiscallVoid(
			&((const RendererVertexBufferDispatch*) buffer->m_vtable)->m_setCurrentTextureCoordinate,
			buffer,
			0,
			&coordinate
		);
		buffer = (RendererVertexBuffer*) m_buffer;
		DecompThiscallVoid(&((const RendererVertexBufferDispatch*) buffer->m_vtable)->m_advanceCursor, buffer);
		source += m_stride;
	}
	buffer = (RendererVertexBuffer*) m_buffer;
	DecompThiscallVoid(&((const RendererVertexBufferDispatch*) buffer->m_vtable)->m_unlock, buffer, 1);
}

// FUNCTION: LEGORACERS2 0x005029f0
VizSource::VizSource()
{
	Set(0, NULL, 0);
}

// Retail 0x00502a10, folded with (and annotated as)
// ControllerLoadingProgress::SetControllerSelectionProgressValue.
void VizSource::SetBuffer(void* p_buffer)
{
	m_buffer = p_buffer;
}

// Writes m_count triangles after the first p_triangleStart ones, their
// indices offset by p_vertexStart.
// STUB: LEGORACERS2 0x00502a20
void VizSource::WriteTriangles(LegoS32 p_vertexStart, LegoS32 p_triangleStart, LegoU32 p_flip)
{
	LegoS32 total = m_count + p_triangleStart;
	RendererIndexBuffer* buffer = (RendererIndexBuffer*) m_buffer;
	if (total <= buffer->m_count / 3) {
		const RendererIndexBufferDispatch* dispatch = (const RendererIndexBufferDispatch*) buffer->m_vtable;
		if (DecompThiscall(&dispatch->m_lock, buffer, 0, total * 3, 1) == 1) {
			((RendererIndexBuffer*) m_buffer)
				->AppendTriangles((const LegoU16*) m_data, m_count, p_vertexStart, m_stride, p_flip);
			buffer = (RendererIndexBuffer*) m_buffer;
			DecompThiscallVoid(&((const RendererIndexBufferDispatch*) buffer->m_vtable)->m_unlock, buffer, 1, 1);
		}
	}
}

// Appends p_count index triples (p_stride bytes apart) at m_writtenEnd, each
// offset by p_baseVertex; p_flip reverses their winding.
// STUB: LEGORACERS2 0x00502a90
void RendererIndexBuffer::AppendTriangles(
	const LegoU16* p_triangles,
	LegoS32 p_count,
	LegoS32 p_baseVertex,
	LegoS32 p_stride,
	LegoU32 p_flip
)
{
	if (p_count > 0) {
		const LegoU8* triangle = (const LegoU8*) p_triangles;
		for (LegoS32 remaining = p_count; remaining != 0; remaining--) {
			const LegoU16* indices = (const LegoU16*) triangle;
			if (p_flip == 0) {
				*(LegoU16*) m_writtenEnd = (LegoU16) (indices[0] + p_baseVertex);
				m_writtenEnd += sizeof(LegoU16);
				*(LegoU16*) m_writtenEnd = (LegoU16) (indices[1] + p_baseVertex);
				m_writtenEnd += sizeof(LegoU16);
				*(LegoU16*) m_writtenEnd = (LegoU16) (indices[2] + p_baseVertex);
			}
			else {
				*(LegoU16*) m_writtenEnd = (LegoU16) (indices[0] + p_baseVertex);
				m_writtenEnd += sizeof(LegoU16);
				*(LegoU16*) m_writtenEnd = (LegoU16) (indices[2] + p_baseVertex);
				m_writtenEnd += sizeof(LegoU16);
				*(LegoU16*) m_writtenEnd = (LegoU16) (indices[1] + p_baseVertex);
			}
			m_writtenEnd += sizeof(LegoU16);
			triangle += p_stride;
		}
	}
}

// FUNCTION: LEGORACERS2 0x00502b30
VizTransform::VizTransform(const Vector3* p_translation, const Matrix3* p_rotation, const Vector3* p_scale)
{
	m_translation = *p_translation;
	m_rotation = *p_rotation;
	m_scale = *p_scale;
}

// Moves a frame (position and orientation) by the transform.
// FUNCTION: LEGORACERS2 0x00502b80
void VizTransform::ApplyToFrame(Vector3* p_position, Matrix3* p_rotation) const
{
	p_position->m_x = m_scale.m_x * p_position->m_x;
	p_position->m_y = m_scale.m_y * p_position->m_y;
	p_position->m_z = m_scale.m_z * p_position->m_z;
	p_position->FUN_004a4e00(&m_rotation);
	p_position->m_x = p_position->m_x + m_translation.m_x;
	p_position->m_y = m_translation.m_y + p_position->m_y;
	p_position->m_z = m_translation.m_z + p_position->m_z;
	Matrix3 rotation = *p_rotation;
	p_rotation->FUN_004a4ea0(&m_rotation, &rotation);
}

// FUNCTION: LEGORACERS2 0x00502bf0
void VizTransform::ApplyInverse(Vector3* p_position) const
{
	p_position->m_x = p_position->m_x - m_translation.m_x;
	p_position->m_y = p_position->m_y - m_translation.m_y;
	p_position->m_z = p_position->m_z - m_translation.m_z;
	p_position->FUN_004a4e50(&m_rotation);
	p_position->m_x = p_position->m_x / m_scale.m_x;
	p_position->m_y = p_position->m_y / m_scale.m_y;
	p_position->m_z = p_position->m_z / m_scale.m_z;
}

// FUNCTION: LEGORACERS2 0x00502c40
void VizTransform::Apply(Vector3* p_position) const
{
	p_position->m_x = m_scale.m_x * p_position->m_x;
	p_position->m_y = m_scale.m_y * p_position->m_y;
	p_position->m_z = m_scale.m_z * p_position->m_z;
	p_position->FUN_004a4e00(&m_rotation);
	p_position->m_x = p_position->m_x + m_translation.m_x;
	p_position->m_y = m_translation.m_y + p_position->m_y;
	p_position->m_z = m_translation.m_z + p_position->m_z;
}

// FUNCTION: LEGORACERS2 0x00502c90
LegoBool32 VizSource::WouldOverflowVertices(LegoS32 p_used)
{
	RendererVertexBuffer* buffer = (RendererVertexBuffer*) m_buffer;
	const RendererVertexBufferDispatch* table = (const RendererVertexBufferDispatch*) buffer->m_vtable;
	LegoS32 capacity = DecompThiscall(&table->m_getCount, buffer);
	return m_count + p_used > capacity;
}

// FUNCTION: LEGORACERS2 0x00502cc0
LegoBool32 VizSource::WouldOverflowTriangles(LegoS32 p_used)
{
	return m_count + p_used > ((RendererIndexBuffer*) m_buffer)->m_count / 3;
}
