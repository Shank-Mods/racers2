#include "frontend/preview/secondaryselectionwidgets.h"

#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/preview/cardisplay.h"
#include "frontend/preview/secondaryselectionlabel.h"
#include "frontend/preview/secondaryselectionvisuals.h"
#include "frontend/preview/selectiongrid.h"
#include "frontend/secondary/secondarymanagerleases.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectflags.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/models/modelresourcecache.h"
#include "render/models/modelresourceloading.h"

#include <float.h>
#include <string.h>
void __stdcall MeasureSelectionGridModel(ModelResource*, SelectionGridEntry*);
// GLOBAL: LEGORACERS2 0x005447f8
static const SecondarySelectionSpriteDefinition g_selectionGridSpriteDefinitions[3] = {
	{"icon_background",
	 {0.0f, 0.129999995f, 1.0f, 0.379999995f},
	 {0.100000001f, 0.125f},
	 {0xff, 0xff, 0xff, 0xff},
	 "Game Data\\Frontend\\Ch Builder Bits\\red_peg_tile.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000002,
	 0x00000000},
	{"icon_background_trans0",
	 {0.0f, 0.129999995f, 1.0f, 0.25f},
	 {0.0f, 0.0f},
	 {0xff, 0xff, 0xff, 0xc0},
	 "Game Data\\Frontend\\Ch Builder Bits\\ch middle.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 0x00000001},
	{"string_background",
	 {0.0f, 0.25f, 1.0f, 0.300000012f},
	 {0.0f, 0.0f},
	 {0xff, 0xff, 0xff, 0xff},
	 "Game Data\\Common\\Textures\\bricktile_1_black.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000005},
};

// STUB: LEGORACERS2 0x00460690
void SecondarySpriteSet::InitializeSecondarySpriteSet(const SecondarySelectionSpriteDefinition* p_definitions, LegoS32 p_count)
{
	m_count = 0;
	LegoU32 parameters[21];
	memset(parameters, 0, sizeof(parameters));
	parameters[6] = parameters[7] = 0x3f800000;
	for (LegoS32 index = 0; index < p_count; ++index) {
		const SecondarySelectionSpriteDefinition& definition = p_definitions[index];
		memcpy(parameters, definition.m_rectangle, 4 * sizeof(LegoFloat));
		memcpy(parameters + 8, definition.m_tileSize, 2 * sizeof(LegoFloat));
		memcpy(parameters + 10, &definition.m_color, sizeof(definition.m_color));
		parameters[11] = g_displayRenderer->CreateTextureResource(definition.m_texturePath, 0, -1, 1, 1);
		memcpy(parameters + 12, definition.m_textureRegion, 4 * sizeof(LegoFloat));
		parameters[16] = definition.m_unk0x34;
		parameters[17] = definition.m_unk0x38;
		parameters[18] = definition.m_unk0x3c;
		GlobalOverlaySprite* sprite = g_globalOverlayManager.AllocateSprite(parameters);
		m_sprites[m_count] = sprite;
		sprite->SetList(definition.m_list);
		m_names[m_count] = definition.m_name;
		sprite->SetVisible(0);
		++m_count;
	}
}

// FUNCTION: LEGORACERS2 0x004608a0
void SecondarySpriteSet::ShowSecondarySpriteSet()
{
	for (LegoS32 index = 0; index < m_count; ++index) {
		m_sprites[index]->SetVisible(1);
	}
}

// FUNCTION: LEGORACERS2 0x004608d0
void SecondarySpriteSet::HideSecondarySpriteSet()
{
	for (LegoS32 index = 0; index < m_count; ++index) {
		m_sprites[index]->SetVisible(0);
	}
}

// STUB: LEGORACERS2 0x00460900
void SecondarySpriteSet::ReleaseSecondarySpriteSet()
{
	for (LegoS32 index = 0; index < m_count; ++index) {
		m_names[index] = NULL;
		GlobalOverlaySprite* sprite = m_sprites[index];
		sprite->SetVisible(0);
		g_displayRenderer->ReleaseTextureResourceReference(sprite->m_texture, 1);
		sprite->Release();
		m_sprites[index] = NULL;
	}
	m_count = 0;
}

// FUNCTION: LEGORACERS2 0x00460970
GlobalOverlaySprite* SecondarySpriteSet::FindSecondarySprite(const LegoChar* p_name)
{
	for (LegoS32 index = 0; index < m_count; ++index) {
		if (strcmp(p_name, m_names[index]) == 0) {
			return m_sprites[index];
		}
	}
	return NULL;
}

// PS2 cScrollingMenu::BeginBuild.
// STUB: LEGORACERS2 0x00460a60
void ScrollingMenu::BeginBuild()
{
	m_entries = (SelectionGridEntry*) GetMemoryHeap()->Allocate(
		m_capacity * sizeof(SelectionGridEntry),
		"Memory for cScrollingMenu"
	);
	m_entryCount = 0;
	m_hasModels = m_hasCarDisplays = 0;
	for (LegoS32 label = 0; label < 2; ++label) {
		void* storage = AllocateHeapMemory(sizeof(SecondarySelectionLabel));
		m_labels[label] =
			storage == NULL ? NULL : (SecondarySelectionLabel*) ConstructSecondarySelectionLabel(storage, NULL);
		((SecondarySelectionLabel*) m_labels[label])->LoadSecondarySelectionLabel();
	}
	for (LegoS32 category = 0; category < 64; ++category) {
		for (LegoS32 world = 0; world < 5; ++world) {
			m_categories[category].m_counts[world] = -1;
		}
	}
}

// STUB: LEGORACERS2 0x00460b10
void __fastcall DefineSecondarySelectionCategory(
	void* p_object,
	void*,
	const SecondarySelectionCategoryDefinition* p_definition
)
{
	LegoU32* words = (LegoU32*) ((LegoU8*) p_object + p_definition->m_values[0] * 0x74);
	for (LegoS32 index = 0; index < 5; ++index) {
		words[1 + index] = words[6 + index] = words[12 + index] = words[17 + index] = words[22 + index] = 0;
	}
	words[11] = 0;
	words[0] = p_definition->m_values[1];
	words[27] = p_definition->m_values[2];
	words[28] = p_definition->m_values[3];
}
// STUB: LEGORACERS2 0x00460b60
void ScrollingMenu::AddSecondarySelectionItem(const SecondarySelectionItemDefinition* p_definition, LegoU32 p_worldMask)
{
	const LegoU32* values = p_definition->m_values;
	SelectionGridEntry* entry = AllocateEntry();
	RegisterSelectionGridEntry(values[0], entry, p_worldMask);
	if (values[3]) {
		entry->m_texture = g_displayRenderer->CreateTextureResource((const LegoChar*) values[3], 0, -1, 1, 1);
	}
	else {
		entry->m_texture = -1;
	}
	const LegoFloat* floats = (const LegoFloat*) values;
	if (values[4] != 0) {
		LegoFloat multiplier;
		entry->m_model = ModelRead((const LegoChar*) values[4], 0, 0, 1);
		MeasureSelectionGridModel(entry->m_model, entry);
		multiplier = 0.0f != floats[9] ? 1.0f / floats[9] : 1.0f;
		entry->m_scale *= multiplier;
		entry->m_offset.m_y += floats[11];
		m_hasModels = 1;
	}
	else {
		entry->m_model = NULL;
	}
	if (values[5] != 0) {
		entry->m_visualData = (const void*) values[5];
		if (!(floats[9] <= 0.001f)) {
			entry->m_scale = 1.0f / floats[9];
		}
		else {
			entry->m_scale = 1.0f;
		}
		entry->m_offset.m_x = entry->m_offset.m_z = 0.0f;
		entry->m_offset.m_y = floats[11];
		m_hasCarDisplays = 1;
	}
	else {
		entry->m_visualData = NULL;
	}
	entry->m_wheelPreset = values[8];
	entry->m_angle = values[10];
	entry->m_displayKind = values[6];
	entry->m_labelString = values[7];
	entry->m_type = values[2];
	entry->m_nextCategory = values[1];
	entry->m_worldMask = p_worldMask;
	memcpy(entry->m_lockValues, values + 12, 5 * 4);
}

// PS2 cScrollingMenu::EndBuild.
// STUB: LEGORACERS2 0x00460cd0
void ScrollingMenu::EndBuild()
{
	for (LegoS32 category = 0; category < 64; ++category) {
		for (LegoS32 world = 0; world < 5; ++world) {
			m_categories[category].m_selected[world] = m_categories[category].m_first[world];
		}
	}
	m_texture =
		g_displayRenderer->CreateTextureResource("Game Data\\Frontend\\Ch Builder Bits\\cross2.tga", 0, -1, 1, 1);
	DecompThiscallFunctionVoid(&InitializeSelectionGridSprites, this);
	DecompThiscallFunctionVoid(&ScrollingMenuInitIconObjects, this);
	DecompThiscallFunctionVoid(&InitializeSelectionGridCarDisplays, this);
	DecompThiscallFunctionVoid(&InitializeSelectionGridNavigationArrows, this);
	m_spriteSet.InitializeSecondarySpriteSet(g_selectionGridSpriteDefinitions, 3);
	m_oldTexture = m_spriteSet.FindSecondarySprite("icon_background")->m_texture;
	LegoU32 white = -1;
	LegoFloat position[2] = {0.0f, 0.25200000405311584f};
	m_labels[0]->m_record->SetColor(&white);
	m_labels[1]->m_record->SetColor(&white);
	m_labels[0]->m_record->SetPosition(position, -1);
	m_labels[1]->m_record->SetPosition(position, -1);
	m_labels[0]->m_record->SetList(6);
	m_labels[1]->m_record->SetList(6);
	(m_labels[0]->m_record)->SetSelectionGridTextVisible(0);
	(m_labels[1]->m_record)->SetSelectionGridTextVisible(0);
}

// STUB: LEGORACERS2 0x00460f10
void ScrollingMenu::HideSecondarySelectionGrid()
{
	m_spriteSet.HideSecondarySpriteSet();
	for (LegoS32 label = 0; label < 2; ++label) {
		(m_labels[label]->m_record)->SetSelectionGridTextVisible(0);
	}
	for (LegoS32 sprite = 0; sprite < 32; ++sprite) {
		m_sprites[sprite]->SetVisible(0);
	}
	for (LegoS32 model = 0; model < 50; ++model) {
		GameObject* object = m_models[model];
		if (object != NULL && (object->m_flags & 8) != 8) {
			HideGameObject(object);
		}
	}
	for (LegoS32 display = 0; display < 8; ++display) {
		if (m_displays[display] != NULL) {
			((CarDisplay*) m_displays[display])->Reset();
		}
	}
	GlobalOverlaySprite** arrows = (GlobalOverlaySprite**) ((LegoU8*) this + 0x1eac);
	arrows[0]->SetVisible(0);
	arrows[1]->SetVisible(0);
	ReleaseCamera();
}

// FUNCTION: LEGORACERS2 0x00461110
void ScrollingMenu::ReleaseCamera()
{
	LegoS32& key = *(LegoS32*) ((LegoU8*) this + 0x1ec4);
	if (key != -1) {
		void** camera = (void**) ((LegoU8*) this + 0x1ec0);
		((SecondaryManager*) g_gameController.m_secondaryManager)->ReleasePreviewCamera(camera, key);
		*camera = NULL;
		key = -1;
	}
}

// The selection grid labels' text scale (a file-scope constant in retail).
// GLOBAL: LEGORACERS2 0x005326d0
static const LegoFloat c_selectionGridTextScale = 0.4f;

// FUNCTION: LEGORACERS2 0x00461260
void ScrollingMenu::SetSecondarySelectionGridFont(BitmapFont* p_font)
{
	((SecondarySelectionLabel*) m_labels[0])->SetSecondarySelectionLabelFont(p_font, c_selectionGridTextScale);
	((SecondarySelectionLabel*) m_labels[1])->SetSecondarySelectionLabelFont(p_font, c_selectionGridTextScale);
}

// STUB: LEGORACERS2 0x004612a0
void ScrollingMenu::ReleaseSecondarySelectionGrid()
{
	m_spriteSet.FindSecondarySprite("icon_background")->SetTexture(m_oldTexture);
	m_spriteSet.ReleaseSecondarySpriteSet();
	DecompThiscallFunctionVoid(&ReleaseSelectionGridNavigationArrows, this);
	for (LegoS32 display = 7; display >= 0; --display) {
		if (m_displays[display] != NULL) {
			((CarDisplay*) m_displays[display])->Release();
			FreeHeapMemory(m_displays[display]);
			m_displays[display] = NULL;
		}
	}
	for (LegoS32 model = 49; model >= 0; --model) {
		GameObject* object = m_models[model];
		if (object != NULL) {
			*(LegoU32*) ((LegoU8*) object->m_unk0x48 + 8) = *(LegoU32*) ((LegoU8*) this + 0x1ebc);
			object->m_vtable->m_remove(object, NULL);
			if (object != NULL) {
				object->m_vtable->m_destroy(object, NULL, 1);
			}
			m_models[model] = NULL;
		}
	}
	for (LegoS32 sprite = 0; sprite < 32; ++sprite) {
		m_sprites[sprite]->Release();
	}
	g_displayRenderer->ReleaseTextureResourceReference(m_texture, 1);
	for (LegoS32 index = m_entryCount - 1; index >= 0; --index) {
		SelectionGridEntry& entry = m_entries[index];
		if (entry.m_model != NULL && g_modelResourceCache.Release(entry.m_model)) {
			entry.m_model = NULL;
		}
		if (entry.m_texture >= 0) {
			g_displayRenderer->ReleaseTextureResourceReference(entry.m_texture, 1);
		}
	}
	for (LegoS32 label = 1; label >= 0; --label) {
		((SecondarySelectionLabel*) m_labels[label])->ReleaseSecondarySelectionLabel();
		if (m_labels[label] != NULL) {
			FreeHeapMemory(m_labels[label]);
		}
	}
	MemoryHeap* heap = GetMemoryHeap();
	heap->Free(m_entries);
}

// FUNCTION: LEGORACERS2 0x004621b0
SelectionGridEntry* ScrollingMenu::AllocateEntry()
{
	return &m_entries[m_entryCount++];
}

// STUB: LEGORACERS2 0x004621e0
void ScrollingMenu::RegisterSelectionGridEntry(LegoU32 p_category, SelectionGridEntry* p_entry, LegoU32 p_worldMask)
{
	SelectionGridCategory& category = m_categories[p_category];
	for (LegoS32 world = 0; world < 5; ++world) {
		if ((p_worldMask & (1 << world)) == 0) {
			continue;
		}
		if (category.m_counts[world] == 0) {
			category.m_first[world] = category.m_last[world] = p_entry;
			if (category.m_wrap != 0) {
				p_entry->m_next[world] = p_entry->m_previous[world] = p_entry;
			}
			else {
				p_entry->m_next[world] = p_entry->m_previous[world] = NULL;
			}
		}
		else {
			SelectionGridEntry* first = category.m_first[world];
			SelectionGridEntry* last = category.m_last[world];
			last->m_next[world] = p_entry;
			p_entry->m_previous[world] = last;
			if (category.m_wrap != 0) {
				first->m_previous[world] = p_entry;
				p_entry->m_next[world] = first;
			}
			else {
				p_entry->m_next[world] = NULL;
			}
			category.m_last[world] = p_entry;
		}
		++category.m_counts[world];
		++category.m_totalCounts[world];
	}
}

// STUB: LEGORACERS2 0x00463390
void __stdcall MeasureSelectionGridModel(ModelResource* p_model, SelectionGridEntry* p_entry)
{
	LegoS32 vertex;
	LegoS32 count;
	Vector3 minimum = {FLT_MAX, FLT_MAX, FLT_MAX};
	Vector3 maximum = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
	LegoS32 primitive = 0;
	ModelTextureGroup* group = p_model->m_groups;
	while (group->m_primitiveCount > primitive) {
		RendererVertexBuffer* buffer = group->m_primitives[primitive].m_vertexBuffer;
		const RendererVertexBufferDispatch* dispatch = (const RendererVertexBufferDispatch*) buffer->m_vtable;
		count = DecompThiscall(&dispatch->m_getCount, buffer);
		DecompThiscall(&dispatch->m_lock, buffer, 0, count, 0, 0);
		vertex = 0;
		while (vertex < count) {
			DecompThiscallVoid(&dispatch->m_setCursor, buffer, vertex);
			const Vector3* position = DecompThiscall(&dispatch->m_getCurrentPosition, buffer);
			if (position->m_x > maximum.m_x) {
				maximum.m_x = position->m_x;
			}
			if (minimum.m_x > position->m_x) {
				minimum.m_x = position->m_x;
			}
			if (position->m_y > maximum.m_y) {
				maximum.m_y = position->m_y;
			}
			if (position->m_y < minimum.m_y) {
				minimum.m_y = position->m_y;
			}
			if (position->m_z > maximum.m_z) {
				maximum.m_z = position->m_z;
			}
			if (position->m_z < minimum.m_z) {
				minimum.m_z = position->m_z;
			}
			vertex++;
		}
		DecompThiscallVoid(&dispatch->m_unlock, buffer, 0);
		primitive++;
	}
	LegoFloat height = maximum.m_y - minimum.m_y;
	if (height > 0.24f) {
		p_entry->m_scale = height * 4.1666669845581055f;
	}
	else {
		p_entry->m_scale = 1.0f;
	}
	p_entry->m_offset.m_x = (minimum.m_x + maximum.m_x) * -0.5f;
	p_entry->m_offset.m_y = (minimum.m_y + maximum.m_y) * -0.5f;
	p_entry->m_offset.m_z = (minimum.m_z + maximum.m_z) * -0.5f;
}
// FUNCTION: LEGORACERS2 0x004b3950
void GlobalOverlayRecord::SetSelectionGridTextVisible(LegoU32 p_visible)
{
	if (p_visible == 1) {
		m_flags |= 2;
	}
	else {
		m_flags &= ~2;
	}
}
