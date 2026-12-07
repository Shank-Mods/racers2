#include "audio/service/audioservice.h"
#include "core/application/commandline.h"
#include "core/strings/charbuffer128.h"
#include "game/controller/gamecontroller.h"
#include "game/runtime/gameframe.h"
#include "game/state/gamepreferences.h"
#include "video/movieplayer.h"

#include <stdio.h>

// Fork test option, not in retail: "/nomovies" skips the three startup movies
// (about 110 s, the first one cannot be skipped with ESC), so that timed test
// scripts reach the menu at once. Audio and the scheduler are still reset as
// after the movies. The world-jump movies are not affected.
static LegoBool32 ForkSkipStartupMovies()
{
	return FUN_004b4a60((LegoChar*) "/nomovies");
}

// STUB: LEGORACERS2 0x0040a440
void GameController::PlayStartupMovies()
{
	m_unk0x68 = 1;
	const LegoChar* movies[3] = {
		"Game Data\\Movies\\LEGO splash.mpg",
		"Game Data\\Movies\\ATD splash.mpg",
		"Game Data\\Movies\\LR2 splash.mpg"
	};
	const LegoChar* prefix = "";
	GetRegistryMediaPath(&prefix, 0);
	AudioService* audio = GetAudioService(TRUE);
	if (audio->m_vtable->m_getStatus(audio, NULL) == 0) {
		audio->m_vtable->m_shutdown(audio, NULL);
	}
	MoviePlayer* player = GetMoviePlayer();
	CharBuffer128 path;
	for (LegoS32 i = 0; i < 3 && !ForkSkipStartupMovies(); ++i) { // fork option "/nomovies", see above
		sprintf(path.m_data, "%s%s", prefix, movies[i]);
		DecompThiscallVoid(&player->m_vtable->m_play, player, path.m_data, i != 0);
	}
	GetInitializedSimulationScheduler()->Reset(0);
	DecompThiscallVoid(&audio->m_vtable->m_restart, audio);
}
