#include "frontend/resources/controllereventrecords.h"
#include "frontend/resources/controllerloadingprogress.h"
#include "game/controller/gamecontrollerinitialization.h"

// FUNCTION: LEGORACERS2 0x004338c0
void* ControllerLoadingProgress::ConstructControllerSelectionState()
{
	m_active = 0;
	m_mode = -1;
	m_progress = 0.0f;
	m_elapsed = 0.0f;
	for (LegoU32 i = 0; i < 18; ++i) {
		m_sprites[i] = NULL;
	}
	return this;
}

// STUB: LEGORACERS2 0x00434240
void* ControllerEventRecordTable::ConstructControllerEventRecords()
{
	m_flags = 0;
	LegoU32 i;
	for (i = 0; i < 280; ++i) {
		m_records[i].m_index = 0;
		// Retail calls its vector-construction helper twice per record with
		// the verified no-write initializer409190. The item bytes stay untouched.
	}
	for (i = 0; i < 280; ++i) {
		m_records[i].m_index = -1;
	}
	m_firstIndex = -1;
	m_secondIndex = -1;
	return this;
}
