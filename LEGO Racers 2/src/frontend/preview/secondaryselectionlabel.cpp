#include "frontend/preview/secondaryselectionlabel.h"

#include "frontend/overlay/globaloverlaymanager.h"
#include "io/localization/localizedstringtable.h"

// FUNCTION: LEGORACERS2 0x00463870
void* __fastcall ConstructSecondarySelectionLabel(void* p_object, void*)
{
	SecondarySelectionLabel* label = (SecondarySelectionLabel*) p_object;
	label->m_record = NULL;
	label->m_scale = 1.0f;
	return p_object;
}

// STUB: LEGORACERS2 0x00463880
void __fastcall LoadSecondarySelectionLabel(void* p_object, void*)
{
	SecondarySelectionLabel* label = (SecondarySelectionLabel*) p_object;
	LegoU32 parameters[13];
	parameters[0] = 0;
	parameters[1] = 0xffffffff;
	// Position is filled when the label receives its text; retail leaves these
	// two initial parameter words untouched.
	parameters[4] = 0;
	parameters[5] = 0;
	parameters[6] = 0x3f800000;
	parameters[7] = 0x3f800000;
	parameters[8] = 0;
	parameters[9] = 0;
	parameters[10] = 0x3f800000;
	parameters[11] = 0;
	parameters[12] = 0;
	label->m_record = g_globalOverlayManager.AllocateRecord(parameters, -1);
	label->m_width = 0.0f;
}

// FUNCTION: LEGORACERS2 0x00463900
void __fastcall ReleaseSecondarySelectionLabel(void* p_object, void*)
{
	SecondarySelectionLabel* label = (SecondarySelectionLabel*) p_object;
	if (label->m_record != NULL) {
		label->m_record->Release();
		label->m_record = NULL;
	}
}

// Moves the label by p_offset. The label holds its text repeated to fill the
// row, so once it has scrolled a whole copy to either side it jumps back to 0.
// STUB: LEGORACERS2 0x00463920
void __fastcall ScrollSecondarySelectionLabel(void* p_object, void*, const LegoFloat* p_offset)
{
	SecondarySelectionLabel* label = (SecondarySelectionLabel*) p_object;
	LegoFloat position[2];
	position[0] = label->m_record->m_positionX + p_offset[0];
	position[1] = label->m_record->m_positionY + p_offset[1];
	if (position[0] <= -label->m_width) {
		position[0] = 0.0f;
	}
	if (position[0] >= label->m_width) {
		position[0] = 0.0f;
	}
	label->m_record->SetPosition(position, 0xffffffff);
}

// FUNCTION: LEGORACERS2 0x004639a0
void __fastcall SetSecondarySelectionLabelFont(void* p_object, void*, BitmapFont* p_font, LegoFloat p_scale)
{
	SecondarySelectionLabel* label = (SecondarySelectionLabel*) p_object;
	label->m_record->SetFont(p_font);
	label->m_record->SetScale(p_scale);
	label->m_scale = p_scale;
}

// Shows a localized string (-1 clears the label) from the row's left edge.
// STUB: LEGORACERS2 0x004639d0
void __fastcall SetSecondarySelectionLabelText(void* p_object, void*, LegoS32 p_stringIndex, LegoU32 p_flags, LegoFloat p_time)
{
	SecondarySelectionLabel* label = (SecondarySelectionLabel*) p_object;
	if (p_stringIndex == -1) {
		label->m_record->InitializeTextByIndex(-1, 0, 0.0f);
	}
	else {
		const LegoU16* text;
		if (!GetLocalizedStringTable()->GetString(p_stringIndex, &text)) {
			return;
		}
		SetSecondarySelectionLabelString(label, NULL, text, p_flags, p_time);
	}
	LegoFloat position[2];
	position[0] = 0.0f;
	position[1] = label->m_record->m_positionY;
	label->m_record->SetPosition(position, 0xffffffff);
	label->m_record->SetScale(label->m_scale);
}

// Sets the text and repeats it until it covers the screen width once, so the
// scrolling label never shows a gap.
// STUB: LEGORACERS2 0x00463a60
void __fastcall SetSecondarySelectionLabelString(void* p_object, void*, const LegoU16* p_text, LegoU32 p_flags, LegoFloat p_time)
{
	SecondarySelectionLabel* label = (SecondarySelectionLabel*) p_object;
	label->m_record->InitializeText(p_text, p_flags, p_time);
	label->m_record->SetScale(label->m_scale);
	LegoFloat width = label->m_record->m_measuredWidth;
	label->m_width = width;
	LegoS32 copies = 0;
	if (width > 0.0001f) {
		// Retail: fistp (round to nearest) of 1/width + 0.49999, about ceil(1/width).
		copies = (LegoS32) (1.0f / width + 0.49999f + 0.5f);
	}
	for (; copies > 0; --copies) {
		label->m_record->AppendText(p_text, 0);
		label->m_record->SetScale(label->m_scale);
	}
}

// STUB: LEGORACERS2 0x00463af0
void __fastcall UpdateSecondarySelectionLabel(void* p_object, void*, LegoFloat p_elapsed)
{
	LegoFloat offset[2];
	offset[0] = -0.125f * p_elapsed;
	offset[1] = 0.0f;
	ScrollSecondarySelectionLabel(p_object, NULL, offset);
}
