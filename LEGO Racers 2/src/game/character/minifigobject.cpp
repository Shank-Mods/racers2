#include "game/character/bodypartmanager.h"
#include "game/character/charactervisual.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "memory/memoryheap.h"

#include <new.h>

// A standing minifigure placed on a track ("cMiniFig"; PS2
// RegisterMiniFig::MakeGameObj). The record names one of 55 characters by
// index; the factory fills a shared character template with that
// character's head, torso and legs and builds a CharacterVisual at the
// record's position and orientation.

// GLOBAL: LEGORACERS2 0x00541f10
static const LegoChar* const g_miniFigCharacterNames[] = {
	"alexis sanister", "rocket racer",    "postman",       "fireman",       "policeman",       "doctor",
	"nurse",           "fisherman",       "workman1",      "workman2",      "workman3",        "lighthouse keeper",
	"Jan",             "Gillian",         "Suzie",         "Steve",         "generic male1",   "generic male2",
	"generic male3",   "generic female1", "generic female2", "generic female3", "coastguard",      "bb",
	"doc",             "foreman",         "eskimo1",       "eskimo2",       "ross",            "crystal",
	"arctic doc",      "cosmo",           "sparky",        "slyboots",      "achu",            "tribesman1",
	"tribesman2",      "alexis sanister", "mike",          "professor",     "johnny thunder",  "pippin",
	"altair",          "antares",         "cassiopeia",    "rigel",         "scientist",       "vega",
	"beige racer",     "green racer",     "halloween",     "lightor",       "warrior",         "xmas1",
	"xmas2"
};

struct MiniFigTemplate {
	GameObjectTemplate m_base; // 0x00
	LegoU32 m_character;       // 0x34, index into g_miniFigCharacterNames
	Vector3 m_position;        // 0x38
	Quaternion m_orientation;  // 0x44
};
DECOMP_SIZE_ASSERT(MiniFigTemplate, 0x54);

// Set up at start-up (mode 6, this file's "noname" body-part name). The
// factory changes its layer, name and parts per figure.
// GLOBAL: LEGORACERS2 0x0056cc30
static CharacterVisualTemplate g_miniFigTemplate;

// FUNCTION: LEGORACERS2 0x0043c450
static void InitializeMiniFigTemplate()
{
	g_miniFigTemplate.Initialize(0, 6, 0, 0, 0, &g_defaultBodypartName);
}

struct MiniFigTemplateInitializer {
	MiniFigTemplateInitializer() { InitializeMiniFigTemplate(); }
};
static MiniFigTemplateInitializer g_miniFigTemplateInitializer;

// STUB: LEGORACERS2 0x0043c470
static GameObject* __fastcall ConstructMiniFig(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	const MiniFigTemplate* source = (const MiniFigTemplate*) p_template;
	BodypartManager* manager = (BodypartManager*) g_gameController.m_bodypartManager;
	const LegoChar* name = g_miniFigCharacterNames[source->m_character];
	g_miniFigTemplate.m_flags = (g_miniFigTemplate.m_flags & 0xffffe01f) | (((source->m_base.m_flags >> 5) & 0xff) << 5);
	g_miniFigTemplate.m_bodypartName = source->m_base.m_first;

	LegoU32 species;
	g_miniFigTemplate.m_unk0x3c = manager->FindHeadModel(name, &species);
	g_miniFigTemplate.m_unk0x44 = manager->GetTorsoID(name, &species);
	if (species == 0) {
		g_miniFigTemplate.m_unk0x40 = g_miniFigTemplate.m_unk0x3c;
		g_miniFigTemplate.m_unk0x48 = manager->FindLegTexture(name);
	}
	else {
		g_miniFigTemplate.m_unk0x40 = species == 1 ? (LegoU32) -1 : (LegoU32) -2;
	}

	void* storage = AllocateHeapMemory(sizeof(CharacterVisual));
	CharacterVisual* visual = storage != NULL ? new (storage) CharacterVisual(&g_miniFigTemplate) : NULL;
	*(Vector3*) ((LegoU8*) visual + 0xbc) = source->m_position;
	visual->m_previewOrientation = source->m_orientation;
	return &visual->m_object;
}

static const LegoChar* __fastcall GetMiniFigFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail table 0x00531028.
// GLOBAL: LEGORACERS2 0x00531028
static const GameObjectFactoryDispatch g_miniFigFactoryDispatch = {
	&GetMiniFigFactoryClassName,
	&ConstructMiniFig,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct MiniFigFactoryRegistration : GameObjectFactoryEntry {
	MiniFigFactoryRegistration() : GameObjectFactoryEntry("cMiniFig") { m_vtable = &g_miniFigFactoryDispatch; }
};

// Registered by the static initializer at 0x0043c590.
// GLOBAL: LEGORACERS2 0x0056ccb0
static MiniFigFactoryRegistration g_miniFigFactoryRegistration;
