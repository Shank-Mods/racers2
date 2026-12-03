#include "game/character/characterpartpreset.h"

// The presets, constructed at start-up (initialiser 0x00466470, marker in
// core/runtime/staticinitializers.h). The last record has no initialiser
// and is cleared by the default constructor.
// clang-format off
// GLOBAL: LEGORACERS2 0x00570e08
CharacterPartPreset g_characterPartPresets[41] = {
	CharacterPartPreset(0, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(0.800000012f, 0.0f, 1.20000005f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, -0.0500000007f, 0.0f), Vector3Value(0.800000012f, 0.0f, 0.800000012f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, -0.0500000007f, 0.0f), Vector3Value(0.800000012f, 0.0f, 1.20000005f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, 0.200000003f, 0.0f), Vector3Value(0.800000012f, 0.0f, 1.20000005f), Vector3Value(0.0f, -0.100000001f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, -0.0500000007f, 0.0f), Vector3Value(0.800000012f, 0.0f, 0.800000012f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, 0.100000001f, 0.0f), Vector3Value(0.800000012f, 0.0f, 2.0f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, -0.0500000007f, 0.0f), Vector3Value(0.800000012f, 0.0f, 1.60000002f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(1.39999998f, 0.0f, 1.60000002f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(9, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(0.800000012f, 0.0f, 1.5f), Vector3Value(0.0f, -0.300000012f, 0.0f)),
	CharacterPartPreset(11, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(0.800000012f, 0.0f, 1.5f), Vector3Value(0.0f, -0.400000006f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(0.899999976f, 0.0f, 1.0f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(12, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(0.800000012f, 0.0f, 1.5f), Vector3Value(0.0f, -0.300000012f, 0.0f)),
	CharacterPartPreset(12, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(0.800000012f, 0.0f, 1.5f), Vector3Value(0.0f, -0.300000012f, 0.0f)),
	CharacterPartPreset(11, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(0.800000012f, 0.0f, 1.5f), Vector3Value(0.0f, -0.400000006f, 0.0f)),
	CharacterPartPreset(10, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(0.800000012f, 0.0f, 1.5f), Vector3Value(0.0f, -0.400000006f, 0.0f)),
	CharacterPartPreset(12, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(0.800000012f, 0.0f, 1.5f), Vector3Value(0.0f, -0.300000012f, 0.0f)),
	CharacterPartPreset(1, Vector3Value(0.0f, 0.200000003f, 0.0f), Vector3Value(1.0f, 0.0f, 1.60000002f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(1, Vector3Value(0.0f, 0.200000003f, 0.0f), Vector3Value(1.0f, 0.0f, 1.60000002f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(12, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(1.60000002f, 0.0f, 1.5f), Vector3Value(0.0f, -0.300000012f, 0.0f)),
	CharacterPartPreset(1, Vector3Value(0.0f, 0.200000003f, 0.5f), Vector3Value(1.0f, 0.0f, 1.60000002f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(1, Vector3Value(0.0f, 0.100000001f, 0.100000001f), Vector3Value(1.0f, 0.0f, 1.60000002f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(1, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(1.0f, 0.0f, 1.60000002f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(12, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(1.60000002f, 0.0f, 1.5f), Vector3Value(0.0f, -0.400000006f, 0.0f)),
	CharacterPartPreset(1, Vector3Value(0.0f, 0.100000001f, 0.0f), Vector3Value(1.0f, 0.0f, 2.20000005f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, -0.0500000007f, 0.200000003f), Vector3Value(0.800000012f, 0.0f, 1.20000005f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, 0.0f, 0.400000006f), Vector3Value(0.800000012f, 0.0f, 1.10000002f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(0.800000012f, 0.0f, 1.5f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(0.800000012f, 0.0f, 1.5f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(13, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(1.20000005f, 0.0f, 1.60000002f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(13, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(1.20000005f, 0.0f, 1.60000002f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(13, Vector3Value(0.0f, 0.0f, 0.0f), Vector3Value(1.20000005f, 0.0f, 1.60000002f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, 0.100000001f, 0.0f), Vector3Value(0.800000012f, 0.0f, 0.800000012f), Vector3Value(0.0f, 0.0f, 0.0f)),
	CharacterPartPreset(2, Vector3Value(0.0f, -0.100000001f, 0.0f), Vector3Value(0.699999988f, 0.0f, 0.800000012f), Vector3Value(0.0f, -0.100000001f, 0.0f)),
	CharacterPartPreset(6, Vector3Value(0.0f, -0.100000001f, 0.0f), Vector3Value(0.699999988f, 0.0f, 0.800000012f), Vector3Value(0.0f, -0.100000001f, 0.0f)),
	CharacterPartPreset(3, Vector3Value(0.0f, -0.100000001f, 0.0f), Vector3Value(0.699999988f, 0.0f, 0.800000012f), Vector3Value(0.0f, -0.100000001f, 0.0f)),
	CharacterPartPreset(7, Vector3Value(0.0f, -0.100000001f, 0.0f), Vector3Value(0.699999988f, 0.0f, 0.800000012f), Vector3Value(0.0f, -0.100000001f, 0.0f)),
	CharacterPartPreset(4, Vector3Value(0.0f, -0.100000001f, 0.0f), Vector3Value(0.699999988f, 0.0f, 0.800000012f), Vector3Value(0.0f, -0.100000001f, 0.0f)),
	CharacterPartPreset(8, Vector3Value(0.0f, -0.100000001f, 0.0f), Vector3Value(0.699999988f, 0.0f, 0.800000012f), Vector3Value(0.0f, -0.100000001f, 0.0f)),
	CharacterPartPreset(5, Vector3Value(0.0f, -0.100000001f, 0.0f), Vector3Value(0.699999988f, 0.0f, 0.800000012f), Vector3Value(0.0f, 0.100000001f, 0.0f)),
	CharacterPartPreset(0, Vector3Value(0.0f, 0.0f, -0.824999988f), Vector3Value(1.10000002f, 0.0f, 1.27499998f), Vector3Value(0.0f, 0.0f, 0.0f))
};
// clang-format on

// STUB: LEGORACERS2 0x004673e0
CharacterPartPreset::CharacterPartPreset()
{
	m_kind = 0;
	m_first.m_x = m_first.m_y = m_first.m_z = 0.0f;
	m_second.m_x = m_second.m_y = m_second.m_z = 0.0f;
	m_third.m_x = m_third.m_y = m_third.m_z = 0.0f;
}
