// Host layer: the settings store as a file (docs/platform-layer.md, stage 2;
// interface in platform/host/hostsettings.h). "settings.ini" in the user
// folder, next to the saves, one [section] per registry key and one
// name=value line per value. Used where there is no registry, and on
// Windows with LR2_HOST_SETTINGS_FILE=1. Goes through the host file layer,
// so it works with every file backend.
#include "platform/host/hostsettings.h"

#if LR2_PLATFORM_LAYER && LR2_HOST_SETTINGS_FILE

#include "platform/host/hostfile.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The settings file is small; anything beyond this is ignored.
#define HOST_SETTINGS_MAX_BYTES 0x10000

struct HostSettings {
	LegoChar m_section[HOST_MAX_PATH]; // "HKCU\\..." or "HKLM\\..."
	LegoChar m_file[HOST_MAX_PATH];    // the settings file's path
};

static LegoBool32 HostSettingsSameName(const LegoChar* p_first, size_t p_firstLength, const LegoChar* p_second)
{
	size_t secondLength = strlen(p_second);
	if (p_firstLength != secondLength) {
		return FALSE;
	}
	for (size_t i = 0; i < p_firstLength; ++i) {
		LegoChar a = p_first[i];
		LegoChar b = p_second[i];
		if (a >= 'A' && a <= 'Z') {
			a = (LegoChar) (a - 'A' + 'a');
		}
		if (b >= 'A' && b <= 'Z') {
			b = (LegoChar) (b - 'A' + 'a');
		}
		// The game writes keys with backslashes; accept slashes as well.
		if (a == '/') {
			a = '\\';
		}
		if (b == '/') {
			b = '\\';
		}
		if (a != b) {
			return FALSE;
		}
	}
	return TRUE;
}

// The user folder ("...\\Games\\LEGO Racers 2", as BuildUserDataPath makes
// it) and the file in it.
static void HostSettingsFolder(LegoChar* p_folder)
{
	HostGetUserDocumentsPath(p_folder);
	strcat(p_folder, "\\Games");
}

// Reads the whole file into a new buffer (free it); NULL when there is none.
static LegoChar* HostSettingsLoad(const LegoChar* p_file, LegoU32* p_length)
{
	*p_length = 0;
	HostFile* file = HostOpenFile(p_file, e_hostFileRead, NULL);
	if (file == NULL) {
		return NULL;
	}
	LegoU32 size = HostGetFileSize(file);
	if (size == 0xffffffff || size > HOST_SETTINGS_MAX_BYTES) {
		size = size == 0xffffffff ? 0 : HOST_SETTINGS_MAX_BYTES;
	}
	LegoChar* text = (LegoChar*) malloc(size + 1);
	if (text == NULL) {
		HostCloseFile(file);
		return NULL;
	}
	LegoU32 done = 0;
	if (size != 0 && !HostReadFile(file, text, size, &done)) {
		done = 0;
	}
	HostCloseFile(file);
	text[done] = '\0';
	*p_length = done;
	return text;
}

// One line of the file: [p_start, p_end) without the line break.
struct HostSettingsLine {
	const LegoChar* m_start;
	const LegoChar* m_end;
	const LegoChar* m_next;
};

static LegoBool32 HostSettingsNextLine(const LegoChar* p_cursor, HostSettingsLine* p_line)
{
	if (*p_cursor == '\0') {
		return FALSE;
	}
	const LegoChar* end = p_cursor;
	while (*end != '\0' && *end != '\n') {
		++end;
	}
	p_line->m_start = p_cursor;
	p_line->m_next = *end == '\n' ? end + 1 : end;
	while (end > p_cursor && (end[-1] == '\r' || end[-1] == ' ' || end[-1] == '\t')) {
		--end;
	}
	while (p_line->m_start < end && (*p_line->m_start == ' ' || *p_line->m_start == '\t')) {
		++p_line->m_start;
	}
	p_line->m_end = end;
	return TRUE;
}

// A "[section]" line: its name in [*p_name, *p_name + *p_length).
static LegoBool32 HostSettingsIsSection(const HostSettingsLine* p_line, const LegoChar** p_name, size_t* p_length)
{
	if (p_line->m_end - p_line->m_start < 2 || *p_line->m_start != '[' || p_line->m_end[-1] != ']') {
		return FALSE;
	}
	*p_name = p_line->m_start + 1;
	*p_length = (size_t) (p_line->m_end - p_line->m_start) - 2;
	return TRUE;
}

// A "name=value" line of p_name: the value in [*p_value, line end).
static LegoBool32 HostSettingsIsValue(const HostSettingsLine* p_line, const LegoChar* p_name, const LegoChar** p_value)
{
	const LegoChar* equals = p_line->m_start;
	while (equals < p_line->m_end && *equals != '=') {
		++equals;
	}
	if (equals == p_line->m_end) {
		return FALSE;
	}
	const LegoChar* nameEnd = equals;
	while (nameEnd > p_line->m_start && (nameEnd[-1] == ' ' || nameEnd[-1] == '\t')) {
		--nameEnd;
	}
	if (!HostSettingsSameName(p_line->m_start, (size_t) (nameEnd - p_line->m_start), p_name)) {
		return FALSE;
	}
	const LegoChar* value = equals + 1;
	while (value < p_line->m_end && (*value == ' ' || *value == '\t')) {
		++value;
	}
	*p_value = value;
	return TRUE;
}

// Finds a value of the group: TRUE with its text in [*p_value, *p_valueEnd).
// p_sectionFound (optional) tells whether the section is there at all.
static LegoBool32 HostSettingsFind(
	const LegoChar* p_text,
	const LegoChar* p_section,
	const LegoChar* p_name,
	const LegoChar** p_value,
	const LegoChar** p_valueEnd,
	LegoBool32* p_sectionFound
)
{
	LegoBool32 inSection = FALSE;
	if (p_sectionFound != NULL) {
		*p_sectionFound = FALSE;
	}
	HostSettingsLine line;
	const LegoChar* cursor = p_text;
	while (HostSettingsNextLine(cursor, &line)) {
		cursor = line.m_next;
		const LegoChar* name;
		size_t length;
		if (HostSettingsIsSection(&line, &name, &length)) {
			inSection = HostSettingsSameName(name, length, p_section);
			if (inSection && p_sectionFound != NULL) {
				*p_sectionFound = TRUE;
			}
			continue;
		}
		if (inSection && p_name != NULL && HostSettingsIsValue(&line, p_name, p_value)) {
			*p_valueEnd = line.m_end;
			return TRUE;
		}
	}
	return FALSE;
}

HostSettings* HostOpenSettings(LegoS32 p_scope, const LegoChar* p_path, LegoBool32* p_existed)
{
	HostSettings* settings = (HostSettings*) malloc(sizeof(HostSettings));
	if (settings == NULL) {
		return NULL;
	}
	const LegoChar* root = p_scope == e_hostSettingsMachine ? "HKLM\\" : "HKCU\\";
	if (strlen(root) + strlen(p_path) >= sizeof(settings->m_section)) {
		free(settings);
		return NULL;
	}
	strcpy(settings->m_section, root);
	strcat(settings->m_section, p_path);
	// $LR2_SETTINGS_FILE names another file (tests, portable installs).
	const LegoChar* file = getenv("LR2_SETTINGS_FILE");
	if (file != NULL && file[0] != '\0' && strlen(file) < sizeof(settings->m_file)) {
		strcpy(settings->m_file, file);
	}
	else {
		HostSettingsFolder(settings->m_file);
		strcat(settings->m_file, "\\LEGO Racers 2\\settings.ini");
	}

	if (p_existed != NULL) {
		LegoU32 length;
		LegoChar* text = HostSettingsLoad(settings->m_file, &length);
		*p_existed = FALSE;
		if (text != NULL) {
			const LegoChar* value;
			const LegoChar* valueEnd;
			HostSettingsFind(text, settings->m_section, NULL, &value, &valueEnd, p_existed);
			free(text);
		}
	}
	return settings;
}

void HostCloseSettings(HostSettings* p_settings)
{
	free(p_settings);
}

// The value's text, terminated, in p_buffer (p_size bytes); FALSE when
// missing or too long.
static LegoBool32 HostSettingsReadText(
	HostSettings* p_settings,
	const LegoChar* p_name,
	LegoChar* p_buffer,
	LegoU32 p_size
)
{
	if (p_settings == NULL) {
		return FALSE;
	}
	LegoU32 length;
	LegoChar* text = HostSettingsLoad(p_settings->m_file, &length);
	if (text == NULL) {
		return FALSE;
	}
	const LegoChar* value;
	const LegoChar* valueEnd;
	LegoBool32 found = HostSettingsFind(text, p_settings->m_section, p_name, &value, &valueEnd, NULL);
	if (found) {
		LegoU32 valueLength = (LegoU32) (valueEnd - value);
		if (valueLength + 1 > p_size) {
			found = FALSE;
		}
		else {
			memcpy(p_buffer, value, valueLength);
			p_buffer[valueLength] = '\0';
		}
	}
	free(text);
	return found;
}

LegoBool32 HostReadSettingNumber(HostSettings* p_settings, const LegoChar* p_name, LegoU32* p_value)
{
	LegoChar text[32];
	if (!HostSettingsReadText(p_settings, p_name, text, sizeof(text))) {
		return FALSE;
	}
	char* end;
	unsigned long value = strtoul(text, &end, 0);
	if (end == text) {
		// Not a number: the registry would hold another type; the game asks
		// for 4 bytes and gets an error.
		return FALSE;
	}
	*p_value = (LegoU32) value;
	return TRUE;
}

LegoBool32 HostReadSettingString(HostSettings* p_settings, const LegoChar* p_name, LegoChar* p_buffer, LegoU32* p_bytes)
{
	if (!HostSettingsReadText(p_settings, p_name, p_buffer, *p_bytes)) {
		return FALSE;
	}
	*p_bytes = (LegoU32) strlen(p_buffer) + 1;
	return TRUE;
}

void HostWriteSettingNumber(HostSettings* p_settings, const LegoChar* p_name, LegoU32 p_value)
{
	if (p_settings == NULL) {
		return;
	}
	LegoU32 length;
	LegoChar* text = HostSettingsLoad(p_settings->m_file, &length);
	if (text == NULL) {
		text = (LegoChar*) malloc(1);
		if (text == NULL) {
			return;
		}
		text[0] = '\0';
		length = 0;
	}

	LegoChar line[HOST_MAX_PATH + 32];
	sprintf(line, "%s=%lu", p_name, (unsigned long) p_value);

	// The new file: the old one with the value's line replaced, or the line
	// added at the end of its section, or a new section at the end.
	LegoU32 capacity = length + (LegoU32) strlen(p_settings->m_section) + (LegoU32) strlen(line) + 8;
	LegoChar* out = (LegoChar*) malloc(capacity);
	if (out == NULL) {
		free(text);
		return;
	}
	LegoU32 used = 0;
	LegoBool32 inSection = FALSE;
	LegoBool32 written = FALSE;
	HostSettingsLine current;
	const LegoChar* cursor = text;
	while (HostSettingsNextLine(cursor, &current)) {
		const LegoChar* name;
		size_t nameLength;
		const LegoChar* value;
		if (HostSettingsIsSection(&current, &name, &nameLength)) {
			if (inSection && !written) {
				break; // add the line before the next section
			}
			inSection = HostSettingsSameName(name, nameLength, p_settings->m_section);
		}
		else if (inSection && !written && HostSettingsIsValue(&current, p_name, &value)) {
			memcpy(out + used, cursor, (size_t) (current.m_start - cursor));
			used += (LegoU32) (current.m_start - cursor);
			memcpy(out + used, line, strlen(line));
			used += (LegoU32) strlen(line);
			// Keep the rest of the old line's ending (its break).
			memcpy(out + used, current.m_end, (size_t) (current.m_next - current.m_end));
			used += (LegoU32) (current.m_next - current.m_end);
			written = TRUE;
			cursor = current.m_next;
			continue;
		}
		memcpy(out + used, cursor, (size_t) (current.m_next - cursor));
		used += (LegoU32) (current.m_next - cursor);
		cursor = current.m_next;
	}
	if (!written) {
		if (used != 0 && out[used - 1] != '\n') {
			out[used++] = '\n';
		}
		if (!inSection) {
			used += (LegoU32) sprintf(out + used, "[%s]\n", p_settings->m_section);
		}
		used += (LegoU32) sprintf(out + used, "%s\n", line);
		// Whatever followed the section (the loop stopped there).
		size_t rest = strlen(cursor);
		if (rest != 0) {
			LegoChar* grown = (LegoChar*) realloc(out, used + rest + 1);
			if (grown == NULL) {
				free(out);
				free(text);
				return;
			}
			out = grown;
			memcpy(out + used, cursor, rest);
			used += (LegoU32) rest;
		}
	}
	free(text);

	// The user folders may not be there yet on a first run.
	const LegoChar* override = getenv("LR2_SETTINGS_FILE");
	if (override == NULL || override[0] == '\0') {
		LegoChar folder[HOST_MAX_PATH];
		HostSettingsFolder(folder);
		HostCreateDirectory(folder);
		strcat(folder, "\\LEGO Racers 2");
		HostCreateDirectory(folder);
	}

	HostFile* file = HostOpenFile(p_settings->m_file, e_hostFileCreateAlways, NULL);
	if (file != NULL) {
		LegoU32 done;
		HostWriteFile(file, out, used, &done);
		HostCloseFile(file);
	}
	free(out);
}

#endif // LR2_PLATFORM_LAYER && LR2_HOST_SETTINGS_FILE
