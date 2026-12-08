#include "math/floatround.h"
#include "math/vector3.h"
#include "physics/collision/collisiongeometry.h"
#include "physics/collision/collisionresource.h"
#include "physics/dynamics/physicallifecycle.h"
#include "scene/terrain/terrain.h"

#include <math.h>

namespace
{

static inline LegoS32 RoundTerrainGridCoordinate(LegoFloat p_value)
{
	volatile LegoFloat value = p_value;
	LegoS32 result;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld value
		fistp result
	}
#else
	result = RoundToNearestEvenInt(value);
#endif
	return result;
}

struct TerrainLifecycleOwner {
	LegoU8 m_unk0x00[0x54];
	PhysicalLifecycleState* m_lifecycle;
};

static inline PhysicalLifecycleState* GetTerrainLifecycle(const Terrain* p_terrain)
{
	return ((const TerrainLifecycleOwner*) p_terrain)->m_lifecycle;
}

static inline const LifecycleTransformDispatch* GetTerrainDispatch(const Terrain* p_terrain)
{
	return GetTerrainLifecycle(p_terrain)->GetTransformDispatch();
}

static inline Vector3 GetTerrainWorldPosition(const Terrain* p_terrain)
{
	const LifecycleTransformDispatch* dispatch = GetTerrainDispatch(p_terrain);
	return *dispatch->m_position(GetTerrainLifecycle(p_terrain), NULL);
}

static inline const Matrix3* GetTerrainWorldRotation(const Terrain* p_terrain)
{
	const LifecycleTransformDispatch* dispatch = GetTerrainDispatch(p_terrain);
	return dispatch->m_rotation(GetTerrainLifecycle(p_terrain), NULL);
}

static inline Vector3 MakeTerrainVertex(const Terrain* p_terrain, LegoS32 p_column, LegoS32 p_row)
{
	TerrainVertex* vertex = p_terrain->GetVertex(p_column, p_row);
	Vector3 result;
	result.m_x = ((LegoFloat) p_column - p_terrain->m_columnOrigin) * p_terrain->m_scale.m_x;
	result.m_y = (LegoFloat) vertex->m_height * p_terrain->m_scale.m_y;
	result.m_z = ((LegoFloat) p_row - p_terrain->m_rowOrigin) * p_terrain->m_scale.m_z;
	return result;
}

inline static void CopyTerrainFallback(
	const Terrain* p_terrain,
	const Vector3& p_localPosition,
	Vector3* p_worldPosition,
	Vector3* p_worldNormal
)
{
	*p_worldPosition = p_localPosition;
	p_worldNormal->SetValues(0.0f, 1.0f, 0.0f);
	const Matrix3* rotation = GetTerrainWorldRotation(p_terrain);
	p_worldPosition->FUN_004a4e00(rotation);
	p_worldNormal->FUN_004a4e00(rotation);
	Vector3 origin = GetTerrainWorldPosition(p_terrain);
	p_worldPosition->Add(&origin);
}

} // namespace

// STUB: LEGORACERS2 0x004c4200
LegoBool32 Terrain::ProjectToSurface(
	const Vector3* p_worldPosition,
	Vector3* p_surfacePosition,
	Vector3* p_worldNormal
) const
{
	Vector3 terrainOrigin = GetTerrainWorldPosition(this);
	Vector3 localPosition = *p_worldPosition;
	localPosition.Subtract(&terrainOrigin);
	localPosition.FUN_004a4e50(GetTerrainWorldRotation(this));

	LegoS32 minColumn;
	LegoS32 minRow;
	LegoS32 maxColumn;
	LegoS32 maxRow;
	if (!GetCellRange(&localPosition, 0.0f, &minColumn, &minRow, &maxColumn, &maxRow)) {
		CopyTerrainFallback(this, localPosition, p_surfacePosition, p_worldNormal);
		return FALSE;
	}

	// A set low bit marks a tile cell whose surface is treated as flat by this
	// projection routine. The unset case is the height-field triangle path.
	if ((GetVertex(minColumn + 1, minRow + 1)->m_flags & 1) != 0) {
		CopyTerrainFallback(this, localPosition, p_surfacePosition, p_worldNormal);
		return FALSE;
	}

	Vector3 corners[4];
	corners[0] = MakeTerrainVertex(this, minColumn, minRow);
	corners[1] = MakeTerrainVertex(this, minColumn, minRow + 1);
	corners[2] = MakeTerrainVertex(this, minColumn + 1, minRow);
	corners[3] = MakeTerrainVertex(this, minColumn + 1, minRow + 1);
	LegoFloat dx = localPosition.m_x - corners[0].m_x;
	LegoFloat dz = localPosition.m_z - corners[0].m_z;
	LegoFloat splitLeft = corners[3].m_z - corners[0].m_z;
	LegoFloat splitRight = corners[3].m_x - corners[0].m_x;
	LegoBool32 firstTriangle = dx <= 0.0001f || dz / dx <= splitLeft / splitRight;
	const Vector3* origin;
	const Vector3* edgeA;
	const Vector3* edgeB;
	if (firstTriangle) {
		origin = &corners[0];
		edgeA = &corners[3];
		edgeB = &corners[2];
	}
	else {
		origin = &corners[0];
		edgeA = &corners[1];
		edgeB = &corners[3];
	}
	Vector3 firstEdge = *edgeA;
	firstEdge.Subtract(origin);
	Vector3 secondEdge = *edgeB;
	secondEdge.Subtract(origin);
	Vector3 localNormal;
	localNormal.Cross(&firstEdge, &secondEdge);
	LegoFloat verticalNormal = localNormal.m_y;
	if (verticalNormal < 0.0f) {
		verticalNormal = -verticalNormal;
	}
	if (verticalNormal < 0.00001f) {
		return FALSE;
	}

	*p_surfacePosition = localPosition;
	p_surfacePosition->m_y +=
		(localNormal.m_x * origin->m_x + localNormal.m_y * origin->m_y + localNormal.m_z * origin->m_z -
		 (localNormal.m_x * localPosition.m_x + localNormal.m_z * localPosition.m_z +
		  localNormal.m_y * localPosition.m_y)) /
		localNormal.m_y;
	p_surfacePosition->FUN_004a4e00(GetTerrainWorldRotation(this));
	*p_worldNormal = localNormal;
	p_worldNormal->Normalize();
	p_worldNormal->FUN_004a4e00(GetTerrainWorldRotation(this));
	Vector3 currentOrigin = GetTerrainWorldPosition(this);
	p_surfacePosition->Add(&currentOrigin);
	return TRUE;
}

// The ground under a collision query is copied into the terrain shape's
// scratch mesh (at most 10 x 9 vertices, two triangles per cell). Per vertex,
// whether its cell is a hole (vertex flag bit 0, read at the cell's far
// corner as in ProjectToSurface). Retail 0x0067a51c.
static LegoU32 g_terrainCollisionHoles[90];
// The edge selection the copied tiles are given. Retail 0x0067a68c.
static TerrainEdgeSelection g_terrainCollisionEdges = {0};

// Copies the vertices of columns p_minColumn..p_maxColumn and rows
// p_minRow..p_maxRow (inclusive, column by column) into the mesh: position
// in the ground's frame and the packed normal. True when at least three of
// them are solid and the highest reaches p_bottom.
// STUB: LEGORACERS2 0x004c46e0
LegoBool32 Terrain::FillCollisionVertices(
	CollisionSimpleTriangles* p_shape,
	LegoS32 p_minColumn,
	LegoS32 p_minRow,
	LegoS32 p_maxColumn,
	LegoS32 p_maxRow,
	LegoFloat p_bottom
)
{
	LegoFloat highest = -2147483648.0f;
	LegoU32* hole = g_terrainCollisionHoles;
	p_shape->m_mesh.m_vertexCount = (p_maxColumn - p_minColumn + 1) * (p_maxRow - p_minRow + 1);
	CollisionVertex* vertex = (CollisionVertex*) p_shape->m_mesh.m_vertices;
	LegoFloat scaleX = m_scale.m_x;
	LegoFloat scaleY = m_scale.m_y;
	LegoFloat scaleZ = m_scale.m_z;
	// The last two tiles used, so that a cell next to the previous one is
	// usually found without a lookup.
	TerrainTile* tile = NULL;
	TerrainTile* otherTile = NULL;
	TerrainVertexGrid* grid = NULL;
	TerrainVertexGrid* otherGrid = NULL;
	LegoS32 solid = 0;
	for (LegoS32 column = p_minColumn; column <= p_maxColumn; column++) {
		LegoFloat columnPosition = (LegoFloat) column;
		for (LegoS32 row = p_minRow; row <= p_maxRow; row++) {
			if (tile != NULL) {
				if (column >= tile->m_column && column < tile->m_column + m_tileColumnSpan && row >= tile->m_row &&
					row < tile->m_row + m_tileRowSpan) {
					// Still in the same tile.
				}
				else if (otherTile != NULL && column >= otherTile->m_column &&
						 column < otherTile->m_column + m_tileColumnSpan && row >= otherTile->m_row &&
						 row < otherTile->m_row + m_tileColumnSpan) {
					// Retail tests the other tile's rows against the column
					// span as well.
					TerrainTile* swapTile = otherTile;
					otherTile = tile;
					tile = swapTile;
					TerrainVertexGrid* swapGrid = otherGrid;
					otherGrid = grid;
					grid = swapGrid;
				}
				else {
					otherTile = tile;
					otherGrid = grid;
					tile = NULL;
				}
			}
			if (tile == NULL) {
				tile = GetTile(column, row);
				grid = &tile->m_vertexGrids[0];
				grid->SelectEdges(&g_terrainCollisionEdges);
			}
			const TerrainVertex* source =
				grid->m_vertices + ((row - tile->m_row) * grid->m_columns - tile->m_column + column);
			*hole = source->m_flags & 1;
			if (*hole == 0) {
				solid++;
			}
			vertex->m_position.m_x = (columnPosition - m_columnOrigin) * scaleX;
			vertex->m_position.m_y = (LegoFloat) source->m_height * scaleY;
			vertex->m_position.m_z = ((LegoFloat) row - m_rowOrigin) * scaleZ;
			const LegoS8* normal = (const LegoS8*) source + 2;
			vertex->m_normal.m_x = (LegoFloat) normal[0] * 0.007874016f;
			vertex->m_normal.m_y = (LegoFloat) normal[1] * 0.007874016f;
			vertex->m_normal.m_z = (LegoFloat) normal[2] * 0.007874016f;
			if (vertex->m_position.m_y > highest) {
				highest = vertex->m_position.m_y;
			}
			vertex++;
			hole++;
		}
	}
	if (p_bottom > highest) {
		return FALSE;
	}
	return solid >= 3;
}

// Builds two triangles for each cell of the copied vertices that is not a
// hole: (corner, next row, far corner) and (corner, far corner, next
// column), each with its unit normal and plane distance.
// STUB: LEGORACERS2 0x004c4970
void Terrain::FillCollisionTriangles(CollisionSimpleTriangles* p_shape, LegoS32 p_columns, LegoS32 p_rows, LegoFloat)
{
	const LegoU32* hole = &g_terrainCollisionHoles[p_rows + 2];
	CollisionTriangleRecord* triangle = p_shape->m_mesh.m_triangles;
	const CollisionVertex* vertices = (const CollisionVertex*) p_shape->m_mesh.m_vertices;
	p_shape->m_mesh.m_triangleCount = p_columns * p_rows * 2;
	const CollisionVertex* corner = vertices;
	const CollisionVertex* nextRow = vertices + 1;
	const CollisionVertex* farCorner = vertices + p_rows + 2;
	const CollisionVertex* nextColumn = vertices + p_rows + 1;
	for (LegoS32 column = p_columns; column > 0; column--) {
		for (LegoS32 row = p_rows; row > 0; row--) {
			if (*hole != 0) {
				p_shape->m_mesh.m_triangleCount -= 2;
			}
			else {
				const Vector3* origin = &corner->m_position;
				LegoFloat originY = origin->m_y;
				LegoFloat originZ = origin->m_z;
				LegoFloat ax = nextColumn->m_position.m_x - origin->m_x;
				LegoFloat ay = nextColumn->m_position.m_y - originY;
				LegoFloat az = nextColumn->m_position.m_z - originZ;
				LegoFloat bx = nextRow->m_position.m_x - origin->m_x;
				LegoFloat by = nextRow->m_position.m_y - originY;
				LegoFloat bz = nextRow->m_position.m_z - originZ;
				LegoFloat cx = farCorner->m_position.m_x - origin->m_x;
				LegoFloat cy = farCorner->m_position.m_y - originY;
				LegoFloat cz = farCorner->m_position.m_z - originZ;

				triangle->m_vertices[0] = &corner->m_position;
				triangle->m_vertices[1] = &nextRow->m_position;
				triangle->m_vertices[2] = &farCorner->m_position;
				LegoFloat nx = cz * by - cy * bz;
				LegoFloat ny = cx * bz - cz * bx;
				LegoFloat nz = cy * bx - cx * by;
				// Retail adds (z, y) first, then x; VC6 reorders a single sum of
				// three terms (no /Op), so the order is kept by two statements.
				LegoFloat lengthSquared = nz * nz + ny * ny;
				lengthSquared += nx * nx;
				LegoFloat inverse = 1.0f / (LegoFloat) sqrt(lengthSquared);
				nx = inverse * nx;
				ny = inverse * ny;
				nz = inverse * nz;
				triangle->m_normal.m_y = ny;
				triangle->m_normal.m_z = nz;
				LegoFloat plane = nz * originZ + ny * originY;
				plane += nx * origin->m_x;
				triangle->m_planeDistance = plane;
				triangle->m_normal.m_x = nx;
				triangle++;

				triangle->m_vertices[0] = &corner->m_position;
				triangle->m_vertices[1] = &farCorner->m_position;
				triangle->m_vertices[2] = &nextColumn->m_position;
				nx = cy * az - cz * ay;
				ny = cz * ax - cx * az;
				nz = cx * ay - cy * ax;
				lengthSquared = nz * nz + ny * ny;
				lengthSquared += nx * nx;
				inverse = 1.0f / (LegoFloat) sqrt(lengthSquared);
				nx = inverse * nx;
				ny = inverse * ny;
				nz = inverse * nz;
				triangle->m_normal.m_y = ny;
				triangle->m_normal.m_z = nz;
				plane = nz * originZ + ny * originY;
				plane += nx * origin->m_x;
				triangle->m_planeDistance = plane;
				triangle->m_normal.m_x = nx;
				triangle++;
			}
			corner++;
			nextRow++;
			farCorner++;
			nextColumn++;
			hole++;
		}
		corner++;
		nextRow++;
		farCorner++;
		nextColumn++;
		hole++;
	}
}

// Fills the mesh with the cells p_minColumn..p_maxColumn x p_minRow..
// p_maxRow, at most 9 x 8 of them about the middle of the range; empty
// when nothing there reaches p_bottom.
// FUNCTION: LEGORACERS2 0x004c4bf0
void Terrain::FillCollisionCells(
	CollisionSimpleTriangles* p_shape,
	LegoS32 p_minColumn,
	LegoS32 p_minRow,
	LegoS32 p_maxColumn,
	LegoS32 p_maxRow,
	LegoFloat p_bottom
)
{
	p_shape->m_mesh.m_triangleCount = 0;
	p_shape->m_mesh.m_vertexCount = 0;
	LegoS32 rows;
	LegoS32 columns = p_maxColumn - p_minColumn;
	rows = p_maxRow - p_minRow;
	if (rows * columns > 0x48) {
		if (columns > 9) {
			p_minColumn = (p_maxColumn + p_minColumn - 9) / 2;
			columns = 9;
			p_maxColumn = p_minColumn + 9;
		}
		if (rows > 8) {
			p_minRow = (p_maxRow + p_minRow - 8) / 2;
			rows = 8;
			p_maxRow = p_minRow + 8;
		}
	}
	if (FillCollisionVertices(p_shape, p_minColumn, p_minRow, p_maxColumn, p_maxRow, p_bottom) == 0) {
		p_shape->m_mesh.m_vertexCount = 0;
		p_shape->m_mesh.m_triangleCount = 0;
		return;
	}
	FillCollisionTriangles(p_shape, columns, rows, p_bottom);
}

// Fills the terrain shape's scratch mesh with the ground within p_radius
// of p_center (in the ground's frame).
// FUNCTION: LEGORACERS2 0x004c4cb0
void Terrain::FillCollisionMesh(CollisionSimpleTriangles* p_shape, const Vector3* p_center, LegoFloat p_radius)
{
	LegoS32 minColumn;
	LegoS32 maxRow;
	LegoS32 minRow;
	LegoS32 maxColumn;
	GetCellRange(p_center, p_radius, &minColumn, &minRow, &maxColumn, &maxRow);
	if (maxColumn <= minColumn || maxRow <= minRow) {
		p_shape->m_mesh.m_vertexCount = 0;
		p_shape->m_mesh.m_triangleCount = 0;
		return;
	}
	FillCollisionCells(p_shape, minColumn, minRow, maxColumn, maxRow, p_center->m_y - p_radius);
}

// STUB: LEGORACERS2 0x004c4d30
LegoBool32 Terrain::GetCellRange(
	const Vector3* p_position,
	LegoFloat p_radius,
	LegoS32* p_minColumn,
	LegoS32* p_minRow,
	LegoS32* p_maxColumn,
	LegoS32* p_maxRow
) const
{
	LegoFloat centerColumn = p_position->m_x * m_inverseScaleX + m_columnOrigin;
	LegoFloat centerRow = p_position->m_z * m_inverseScaleZ + m_rowOrigin;
	LegoFloat halfColumn = p_radius * m_inverseScaleX;
	LegoFloat halfRow = p_radius * m_inverseScaleZ;
	*p_minColumn = RoundTerrainGridCoordinate((centerColumn - halfColumn) - 0.5f);
	*p_minRow = RoundTerrainGridCoordinate((centerRow - halfRow) - 0.5f);
	*p_maxColumn = RoundTerrainGridCoordinate((centerColumn + halfColumn) + 0.5f);
	*p_maxRow = RoundTerrainGridCoordinate((centerRow + halfRow) + 0.5f);
	LegoBool32 wasEmpty = *p_maxColumn < 1 || *p_maxRow < 1;
	if (*p_minColumn < 0) {
		*p_minColumn = 0;
	}
	if (*p_minRow < 0) {
		*p_minRow = 0;
	}
	if (m_columns <= *p_maxColumn) {
		*p_maxColumn = m_columns - 1;
	}
	if (m_rows <= *p_maxRow) {
		*p_maxRow = m_rows - 1;
	}
	return !wasEmpty && *p_minColumn < m_columns - 1 && *p_minRow < m_rows - 1;
}
