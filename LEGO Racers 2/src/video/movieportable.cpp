// The portable movie player (docs/platform-layer.md stage 6,
// docs/movie-port.md): PlayMpegMovie for builds without DirectShow
// (LR2_HOST_MOVIE_DSHOW = 0). Fork code, no retail address: retail's
// PlayMpegMovie (video/moviedirectshow.cpp) builds a DirectShow graph whose
// video renderer (video/moviefilter.cpp) cuts each picture into textures and
// draws them as screen quads, and whose DirectSound renderer plays the
// sound. This does the same with the host layer:
//
// - pictures and sound come from the movie decoder (platform/host/hostmovie.h);
// - each picture is copied into system-memory textures of the largest size
//   the device takes, uploaded to their device textures and drawn over the
//   whole back buffer as one quad per tile, with retail's states (no depth,
//   no blending, no alpha test, FVF 0x1c4), then presented through the
//   renderer's own present slot, as retail's DoRenderSample does;
// - the sound streams through a looping host audio buffer on a sound device
//   of its own (the game shuts its audio service down around every movie,
//   as retail's DirectShow renderer had its own DirectSound object too);
// - the clock is the sound's play position while there is sound, the host
//   clock otherwise; late pictures are dropped;
// - Escape ends the movie when p_allowSkip is TRUE (or with the "fol"
//   command-line option), checked as retail does (GetAsyncKeyState's
//   "pressed since the last call" bit, cleared once at the start).
//
// Like retail, a movie that cannot be opened is skipped, and a movie
// without usable sound plays its pictures alone.
// The retail-matching build compiles this file to an empty object.
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostconfig.h"

#if !LR2_HOST_MOVIE_DSHOW

#include "core/application/commandline.h"
#include "core/debug/forktesthooks.h"
#include "platform/host/hostapp.h"
#include "platform/host/hostaudio.h"
#include "platform/host/hostclock.h"
#include "platform/host/hostmovie.h"
#include "platform/window/nativewindow.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "video/moviedirectshow.h"

#include <stdlib.h>
#include <string.h>

#ifndef VK_ESCAPE
#define VK_ESCAPE 0x1b
#endif

#define MOVIE_MAX_TILES 8
// The vertex format retail's movie quads use: position with rhw, diffuse,
// specular, one texture coordinate pair.
#define MOVIE_SCREEN_FVF 0x1c4
// D3DRS_ALPHATESTENABLE.
#define MOVIE_ALPHA_TEST_STATE 15

struct PortableMovieVertex {
	LegoFloat m_x;
	LegoFloat m_y;
	LegoFloat m_z;
	LegoFloat m_rhw;
	LegoU32 m_diffuse;
	LegoU32 m_specular;
	LegoFloat m_u;
	LegoFloat m_v;
};

// ---------------------------------------------------------------------------
// The picture: tiles of textures, as MovieTextureRenderer::SetMediaType sets
// them up.

struct PortableMovieScreen {
	LegoS32 m_width; // the movie's pictures
	LegoS32 m_height;
	RenderTextureHandle m_systemTextures[MOVIE_MAX_TILES];
	RenderTextureHandle m_deviceTextures[MOVIE_MAX_TILES];
	LegoS32 m_count;
	LegoS32 m_columns;
	LegoS32 m_rows;
	LegoU32 m_textureWidth;
	LegoU32 m_textureHeight;
	PixelFormatDescription m_format;
	LegoU32 m_backBufferWidth;
	LegoU32 m_backBufferHeight;
};

static void ReleasePortableMovieScreen(PortableMovieScreen* p_screen)
{
	for (LegoS32 i = 0; i < MOVIE_MAX_TILES; ++i) {
		if (p_screen->m_deviceTextures[i] != NULL) {
			p_screen->m_deviceTextures[i]->Release();
			p_screen->m_deviceTextures[i] = NULL;
		}
		if (p_screen->m_systemTextures[i] != NULL) {
			p_screen->m_systemTextures[i]->Release();
			p_screen->m_systemTextures[i] = NULL;
		}
	}
	p_screen->m_count = 0;
}

static LegoBool32 CreatePortableMovieScreen(PortableMovieScreen* p_screen, LegoS32 p_width, LegoS32 p_height)
{
	memset(p_screen, 0, sizeof(*p_screen));
	DisplayRenderer* renderer = GetStaticDisplayRenderer();
	RenderDeviceHandle device = renderer->m_device;
	if (device == NULL || p_width <= 0 || p_height <= 0) {
		return FALSE;
	}

	// Retail's order of preference: X8R8G8B8, A8R8G8B8, R5G6B5, X1R5G5B5,
	// A1R5G5B5, A4R4G4B4, X4R4G4B4.
	static const D3DFORMAT formats[7] = {
		(D3DFORMAT) 0x16,
		(D3DFORMAT) 0x15,
		(D3DFORMAT) 0x17,
		(D3DFORMAT) 0x18,
		(D3DFORMAT) 0x19,
		(D3DFORMAT) 0x1a,
		(D3DFORMAT) 0x1e
	};
	LegoS32 formatIndex;
	for (formatIndex = 0; formatIndex < 7; ++formatIndex) {
		if (renderer->IsTextureFormatSupported(formats[formatIndex]) == TRUE) {
			break;
		}
	}
	if (formatIndex == 7) {
		return FALSE;
	}
	D3DFORMAT format = formats[formatIndex];
	p_screen->m_format.Initialize(format);
	if (p_screen->m_format.m_bytesPerPixel != 2 && p_screen->m_format.m_bytesPerPixel != 4) {
		return FALSE;
	}

	p_screen->m_width = p_width;
	p_screen->m_height = p_height;
	p_screen->m_textureWidth = (LegoU32) p_width;
	p_screen->m_textureHeight = (LegoU32) p_height;
	renderer->AdjustTextureDimensions(&p_screen->m_textureWidth, &p_screen->m_textureHeight, 0);
	if (p_screen->m_textureWidth == 0 || p_screen->m_textureHeight == 0) {
		return FALSE;
	}
	p_screen->m_columns = (p_width + (LegoS32) p_screen->m_textureWidth - 1) / (LegoS32) p_screen->m_textureWidth;
	p_screen->m_rows = (p_height + (LegoS32) p_screen->m_textureHeight - 1) / (LegoS32) p_screen->m_textureHeight;
	if (p_screen->m_columns * p_screen->m_rows > MOVIE_MAX_TILES) {
		return FALSE;
	}
	p_screen->m_count = p_screen->m_columns * p_screen->m_rows;
	for (LegoS32 i = 0; i < p_screen->m_count; ++i) {
		if (FAILED(device->CreateTexture(
				p_screen->m_textureWidth,
				p_screen->m_textureHeight,
				1,
				0,
				format,
				D3DPOOL_SYSTEMMEM,
				&p_screen->m_systemTextures[i]
			)) ||
			FAILED(device->CreateTexture(
				p_screen->m_textureWidth,
				p_screen->m_textureHeight,
				1,
				0,
				format,
				D3DPOOL_DEFAULT,
				&p_screen->m_deviceTextures[i]
			))) {
			ReleasePortableMovieScreen(p_screen);
			return FALSE;
		}
	}

	RenderSurfaceHandle backBuffer = NULL;
	D3DSURFACE_DESC description;
	if (FAILED(device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)) || backBuffer == NULL) {
		ReleasePortableMovieScreen(p_screen);
		return FALSE;
	}
	backBuffer->GetDesc(&description);
	backBuffer->Release();
	p_screen->m_backBufferWidth = description.Width;
	p_screen->m_backBufferHeight = description.Height;
	return TRUE;
}

// Copies one picture (0xffRRGGBB values, top row first) into the system
// textures, tile by tile, in the texture format, and uploads them.
static void LoadPortableMovieScreen(PortableMovieScreen* p_screen, const LegoU32* p_pixels)
{
	RenderDeviceHandle device = GetStaticDisplayRenderer()->m_device;
	const PixelFormatDescription& format = p_screen->m_format;
	LegoS32 textureWidth = (LegoS32) p_screen->m_textureWidth;
	LegoS32 textureHeight = (LegoS32) p_screen->m_textureHeight;
	for (LegoS32 tileY = 0; tileY < p_screen->m_rows; ++tileY) {
		for (LegoS32 tileX = 0; tileX < p_screen->m_columns; ++tileX) {
			LegoS32 index = tileY * p_screen->m_columns + tileX;
			RenderSurfaceHandle surface = NULL;
			if (FAILED(p_screen->m_systemTextures[index]->GetSurfaceLevel(0, &surface)) || surface == NULL) {
				continue;
			}
			D3DLOCKED_RECT locked;
			if (FAILED(surface->LockRect(&locked, NULL, 0))) {
				surface->Release();
				continue;
			}
			LegoS32 copyWidth = p_screen->m_width - textureWidth * tileX;
			if (copyWidth > textureWidth) {
				copyWidth = textureWidth;
			}
			LegoS32 copyHeight = p_screen->m_height - textureHeight * tileY;
			if (copyHeight > textureHeight) {
				copyHeight = textureHeight;
			}
			const LegoU32* sourceRow = p_pixels + tileY * textureHeight * p_screen->m_width + tileX * textureWidth;
			LegoU8* destinationRow = (LegoU8*) locked.pBits;
			for (LegoS32 y = 0; y < copyHeight; ++y) {
				if (format.m_bytesPerPixel == 4) {
					// X8R8G8B8 / A8R8G8B8: the value as it is (opaque).
					memcpy(destinationRow, sourceRow, copyWidth * 4);
				}
				else {
					LegoU16* destination = (LegoU16*) destinationRow;
					for (LegoS32 x = 0; x < copyWidth; ++x) {
						LegoU32 pixel = sourceRow[x];
						LegoU32 red = (pixel >> 16) & 0xff;
						LegoU32 green = (pixel >> 8) & 0xff;
						LegoU32 blue = pixel & 0xff;
						destination[x] =
							(LegoU16) (((red >> format.m_redLoss) << format.m_redShift) |
									   ((green >> format.m_greenLoss) << format.m_greenShift) |
									   ((blue >> format.m_blueLoss) << format.m_blueShift) | format.m_alphaMask);
					}
				}
				sourceRow += p_screen->m_width;
				destinationRow += locked.Pitch;
			}
			surface->UnlockRect();
			surface->Release();
			device->UpdateTexture(p_screen->m_systemTextures[index], p_screen->m_deviceTextures[index]);
		}
	}
}

// Draws the device textures over the whole back buffer and presents it
// (retail's DoRenderSample, with the picture the right way up: the tiles
// here hold the picture top row first).
static void DrawPortableMovieScreen(PortableMovieScreen* p_screen)
{
	DisplayRenderer* renderer = GetStaticDisplayRenderer();
	RenderDeviceHandle device = renderer->m_device;
	LegoBool32 began = device->BeginScene() == D3D_OK ? TRUE : FALSE;
	if (began) {
		renderer->SetDepthState(0);
		renderer->SetAlphaBlendMode(0);
		if (renderer->m_cachedRenderStates[MOVIE_ALPHA_TEST_STATE] != 0) {
			renderer->m_cachedRenderStates[MOVIE_ALPHA_TEST_STATE] = 0;
			device->SetRenderState((D3DRENDERSTATETYPE) MOVIE_ALPHA_TEST_STATE, 0);
		}
		renderer->m_cachedStreamBuffer = NULL;
		if (renderer->m_cachedVertexShader != MOVIE_SCREEN_FVF) {
			renderer->m_cachedVertexShader = MOVIE_SCREEN_FVF;
			device->SetVertexShader(MOVIE_SCREEN_FVF);
		}

		PortableMovieVertex vertices[4];
		for (LegoS32 corner = 0; corner < 4; ++corner) {
			vertices[corner].m_z = 0.5f;
			vertices[corner].m_rhw = 2.0f;
			vertices[corner].m_diffuse = 0xffffffff;
			vertices[corner].m_specular = 0;
		}
		LegoFloat pixelsPerX = (LegoFloat) p_screen->m_backBufferWidth / (LegoFloat) p_screen->m_width;
		LegoFloat pixelsPerY = (LegoFloat) p_screen->m_backBufferHeight / (LegoFloat) p_screen->m_height;
		LegoS32 textureWidth = (LegoS32) p_screen->m_textureWidth;
		LegoS32 textureHeight = (LegoS32) p_screen->m_textureHeight;
		LegoFloat yStart = 0.0f;
		for (LegoS32 tileY = 0; tileY < p_screen->m_rows; ++tileY) {
			LegoS32 remainingHeight = p_screen->m_height - tileY * textureHeight;
			LegoFloat vExtent =
				remainingHeight < textureHeight ? (LegoFloat) remainingHeight / (LegoFloat) textureHeight : 1.0f;
			LegoFloat yExtent = textureHeight * vExtent * pixelsPerY;
			LegoFloat xStart = 0.0f;
			for (LegoS32 tileX = 0; tileX < p_screen->m_columns; ++tileX) {
				LegoS32 remainingWidth = p_screen->m_width - tileX * textureWidth;
				LegoFloat uExtent =
					remainingWidth < textureWidth ? (LegoFloat) remainingWidth / (LegoFloat) textureWidth : 1.0f;
				LegoFloat xExtent = textureWidth * uExtent * pixelsPerX;
				vertices[0].m_x = xStart;
				vertices[0].m_y = yStart;
				vertices[1].m_x = xStart + xExtent;
				vertices[1].m_y = yStart;
				vertices[2].m_x = xStart;
				vertices[2].m_y = yStart + yExtent;
				vertices[3].m_x = xStart + xExtent;
				vertices[3].m_y = yStart + yExtent;
				vertices[0].m_u = 0.0f;
				vertices[0].m_v = 0.0f;
				vertices[1].m_u = uExtent;
				vertices[1].m_v = 0.0f;
				vertices[2].m_u = 0.0f;
				vertices[2].m_v = vExtent;
				vertices[3].m_u = uExtent;
				vertices[3].m_v = vExtent;
				device->SetTexture(0, p_screen->m_deviceTextures[tileY * p_screen->m_columns + tileX]);
				device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(PortableMovieVertex));
				xStart += xExtent;
			}
			yStart += yExtent;
		}
		device->SetTexture(0, NULL);
	}
	device->EndScene();
	// The test hooks run in the present slot below; tell them a picture was
	// drawn, as the renderer's BeginScene slot does for game frames, so that
	// /capture saves movie pictures and /exitafter ends at once with the last
	// one instead of waiting two seconds for a game frame.
	ForkTestHooksSceneBegun(began);
	DecompThiscall(&((const RendererMainDispatch*) g_displayRenderer->m_vtable)->m_present, g_displayRenderer);
}

// ---------------------------------------------------------------------------
// The sound: a looping buffer of about one second, refilled behind the play
// cursor; the bytes played so far are the movie's clock.

#define MOVIE_SOUND_CHUNK_FRAMES 1024

struct PortableMovieSound {
	HostAudio* m_audio;
	HostAudioBuffer* m_primary;
	HostAudioBuffer* m_buffer;
	LegoU32 m_rate;
	LegoU32 m_frameBytes;
	LegoU32 m_bufferBytes;
	LegoU32 m_lastPlay;   // play cursor at the last update
	HostU64 m_written;    // bytes written since the start (sound and closing silence)
	HostU64 m_played;     // bytes played since the start
	HostU64 m_soundBytes; // bytes of decoded sound, once the decoder has run out
	LegoBool32 m_decoderDone;
	LegoBool32 m_playing;
	LegoS16 m_chunk[MOVIE_SOUND_CHUNK_FRAMES * 2];
};

static void ReleasePortableMovieSound(PortableMovieSound* p_sound)
{
	if (p_sound->m_buffer != NULL) {
		HostAudioBufferStop(p_sound->m_buffer);
		HostAudioBufferRelease(p_sound->m_buffer);
		p_sound->m_buffer = NULL;
	}
	if (p_sound->m_primary != NULL) {
		HostAudioBufferRelease(p_sound->m_primary);
		p_sound->m_primary = NULL;
	}
	if (p_sound->m_audio != NULL) {
		HostAudioRelease(p_sound->m_audio);
		p_sound->m_audio = NULL;
	}
}

static LegoBool32 CreatePortableMovieSound(PortableMovieSound* p_sound, const HostMovieInfo* p_info)
{
	memset(p_sound, 0, sizeof(*p_sound));
	if (p_info->m_audioRate == 0 || (p_info->m_audioChannels != 1 && p_info->m_audioChannels != 2)) {
		return FALSE;
	}
	if (FAILED(HostAudioCreate(&p_sound->m_audio)) || p_sound->m_audio == NULL) {
		p_sound->m_audio = NULL;
		return FALSE;
	}
	HostAudioSetCooperativeLevel(p_sound->m_audio, g_mainWindow, DSSCL_PRIORITY);

	WAVEFORMATEX format;
	memset(&format, 0, sizeof(format));
	format.wFormatTag = WAVE_FORMAT_PCM;
	format.nChannels = (WORD) p_info->m_audioChannels;
	format.nSamplesPerSec = p_info->m_audioRate;
	format.wBitsPerSample = 16;
	format.nBlockAlign = (WORD) (format.nChannels * 2);
	format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;

	// The primary buffer in the movie's format, as DirectShow's sound
	// renderer asks for it (the mixer keeps its own and converts).
	DSBUFFERDESC description;
	memset(&description, 0, sizeof(description));
	description.dwSize = sizeof(description);
	description.dwFlags = DSBCAPS_PRIMARYBUFFER;
	if (SUCCEEDED(HostAudioCreateBuffer(p_sound->m_audio, &description, &p_sound->m_primary)) &&
		p_sound->m_primary != NULL) {
		HostAudioBufferSetFormat(p_sound->m_primary, &format);
	}

	p_sound->m_rate = p_info->m_audioRate;
	p_sound->m_frameBytes = format.nBlockAlign;
	p_sound->m_bufferBytes = p_sound->m_rate * p_sound->m_frameBytes;
	memset(&description, 0, sizeof(description));
	description.dwSize = sizeof(description);
	// Heard also while the window is in the background, as DirectShow's
	// sound renderer is.
	description.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_GLOBALFOCUS;
	description.dwBufferBytes = p_sound->m_bufferBytes;
	description.lpwfxFormat = &format;
	if (FAILED(HostAudioCreateBuffer(p_sound->m_audio, &description, &p_sound->m_buffer)) ||
		p_sound->m_buffer == NULL) {
		p_sound->m_buffer = NULL;
		ReleasePortableMovieSound(p_sound);
		return FALSE;
	}
	return TRUE;
}

// Writes p_bytes of sound (or silence once the decoder has run out) at the
// write position.
static void WritePortableMovieSound(PortableMovieSound* p_sound, HostMovie* p_movie, LegoU32 p_bytes)
{
	while (p_bytes >= p_sound->m_frameBytes) {
		LegoU32 frames = p_bytes / p_sound->m_frameBytes;
		if (frames > MOVIE_SOUND_CHUNK_FRAMES) {
			frames = MOVIE_SOUND_CHUNK_FRAMES;
		}
		LegoU32 decoded = 0;
		if (!p_sound->m_decoderDone) {
			decoded = HostMovieDecodeAudio(p_movie, p_sound->m_chunk, frames);
			if (decoded < frames) {
				p_sound->m_decoderDone = TRUE;
				p_sound->m_soundBytes = p_sound->m_written + (HostU64) decoded * p_sound->m_frameBytes;
			}
		}
		LegoU32 bytes = frames * p_sound->m_frameBytes;
		memset(
			(LegoU8*) p_sound->m_chunk + decoded * p_sound->m_frameBytes,
			0,
			bytes - decoded * p_sound->m_frameBytes
		);

		LPVOID first = NULL;
		LPVOID second = NULL;
		DWORD firstBytes = 0;
		DWORD secondBytes = 0;
		LegoU32 offset = (LegoU32) (p_sound->m_written % p_sound->m_bufferBytes);
		if (FAILED(HostAudioBufferLock(p_sound->m_buffer, offset, bytes, &first, &firstBytes, &second, &secondBytes, 0)
			)) {
			return;
		}
		memcpy(first, p_sound->m_chunk, firstBytes);
		if (second != NULL) {
			memcpy(second, (LegoU8*) p_sound->m_chunk + firstBytes, secondBytes);
		}
		HostAudioBufferUnlock(p_sound->m_buffer, first, firstBytes, second, secondBytes);
		p_sound->m_written += bytes;
		p_bytes -= bytes;
	}
}

// Starts the sound with half a second written ahead.
static void StartPortableMovieSound(PortableMovieSound* p_sound, HostMovie* p_movie)
{
	WritePortableMovieSound(
		p_sound,
		p_movie,
		(p_sound->m_bufferBytes / 2) / p_sound->m_frameBytes * p_sound->m_frameBytes
	);
	p_sound->m_lastPlay = 0;
	if (SUCCEEDED(HostAudioBufferPlay(p_sound->m_buffer, 0, 0, DSBPLAY_LOOPING))) {
		p_sound->m_playing = TRUE;
	}
}

// Advances the played count from the play cursor and keeps the buffer
// filled up to an eighth of a second short of the play cursor. Called
// often (every few milliseconds): one buffer length between two calls
// would be lost from the count.
static void UpdatePortableMovieSound(PortableMovieSound* p_sound, HostMovie* p_movie)
{
	if (!p_sound->m_playing) {
		return;
	}
	DWORD play = 0;
	if (FAILED(HostAudioBufferGetCurrentPosition(p_sound->m_buffer, &play, NULL))) {
		return;
	}
	LegoU32 advance = (play + p_sound->m_bufferBytes - p_sound->m_lastPlay) % p_sound->m_bufferBytes;
	p_sound->m_lastPlay = play;
	p_sound->m_played += advance;
	if (p_sound->m_played > p_sound->m_written) {
		// The main loop stalled for longer than the buffer: what was heard
		// was stale; start again from the cursor.
		p_sound->m_written = p_sound->m_played;
		p_sound->m_written +=
			(p_sound->m_frameBytes - (LegoU32) (p_sound->m_written % p_sound->m_frameBytes)) % p_sound->m_frameBytes;
	}
	LegoU32 margin = (p_sound->m_bufferBytes / 8) / p_sound->m_frameBytes * p_sound->m_frameBytes;
	LegoU32 queued = (LegoU32) (p_sound->m_written - p_sound->m_played);
	if (queued + margin < p_sound->m_bufferBytes) {
		LegoU32 space = p_sound->m_bufferBytes - margin - queued;
		WritePortableMovieSound(p_sound, p_movie, space / p_sound->m_frameBytes * p_sound->m_frameBytes);
	}
}

// TRUE once everything decoded has been heard.
static LegoBool32 IsPortableMovieSoundDone(const PortableMovieSound* p_sound)
{
	return !p_sound->m_playing || (p_sound->m_decoderDone && p_sound->m_played >= p_sound->m_soundBytes);
}

static LegoU32 GetPortableMovieSoundMilliseconds(const PortableMovieSound* p_sound)
{
	return (LegoU32) (p_sound->m_played / p_sound->m_frameBytes * 1000 / p_sound->m_rate);
}

// ---------------------------------------------------------------------------

// Hands the window's messages to the game's window procedure, so the
// window stays responsive (retail's main thread only sleeps while
// DirectShow plays: Windows shows the window as not responding after five
// seconds, and an SDL2 window would not be drawn at all). FALSE when the
// game is to close or quit: the movie ends and the message stays in the
// queue for the main loop, which shuts the game down once the movie is over
// (a later movie sees it too and ends at once). WM_CLOSE must not reach the
// window procedure here: it shuts the game's services down and destroys
// the window under the playing movie, which corrupted the heap
// (0xc0000374) when the window was closed during a splash (stage 7b).
// Retail never gets there: its main thread pumps nothing while a movie
// plays.
static LegoBool32 PumpPortableMovieMessages()
{
	MSG message;
	while (HostPeekMessage(&message, FALSE)) {
		if (message.message == WM_QUIT || message.message == WM_CLOSE) {
			return FALSE;
		}
		if (!HostPeekMessage(&message, TRUE)) {
			break;
		}
		HostDispatchMessage(&message);
	}
	return TRUE;
}

static LegoBool32 IsPortableMovieSkipped(LegoBool32 p_allowSkip)
{
	return p_allowSkip == TRUE && (HostGetAsyncKeyState(VK_ESCAPE) & 1) != 0;
}

// Fork code, no retail address: the portable PlayMpegMovie (see the top of
// the file). Returns 1, as retail's does in every case.
LegoU32 __cdecl PlayMpegMovie(const LegoChar* p_path, LegoBool32 p_allowSkip)
{
	if (FUN_004b4a60((LegoChar*) "fol") != FALSE) {
		p_allowSkip = TRUE;
	}
	HostMovie* movie = HostMovieOpen(p_path);
	if (movie == NULL) {
		return 1;
	}
	HostMovieInfo info;
	HostMovieGetInfo(movie, &info);

	PortableMovieScreen screen;
	LegoU32* pixels = NULL;
	LegoBool32 videoActive = FALSE;
	if (CreatePortableMovieScreen(&screen, info.m_width, info.m_height)) {
		pixels = (LegoU32*) malloc((size_t) info.m_width * info.m_height * sizeof(LegoU32));
		videoActive = pixels != NULL;
	}
	PortableMovieSound sound;
	LegoBool32 soundActive = CreatePortableMovieSound(&sound, &info);
	if (!videoActive && !soundActive) {
		ReleasePortableMovieScreen(&screen);
		HostMovieClose(movie);
		return 1;
	}

	// One picture's duration: pictures later than this are dropped.
	LegoU32 frameMs = info.m_framesPerKilosecond != 0 ? 1000000 / info.m_framesPerKilosecond : 40;
	LegoU32 frameTime = 0;
	LegoBool32 haveFrame = FALSE;
	if (videoActive) {
		haveFrame = HostMovieDecodeVideo(movie, pixels, info.m_width * (LegoS32) sizeof(LegoU32), &frameTime);
		videoActive = haveFrame;
	}

	HostGetAsyncKeyState(VK_ESCAPE);
	if (soundActive) {
		StartPortableMovieSound(&sound, movie);
	}
	LegoU32 start = HostReadMilliseconds();
	// The host clock takes over from the sound's position when the sound
	// ends before the pictures.
	LegoU32 clockOffset = 0;
	for (;;) {
		LegoU32 now;
		if (soundActive && !IsPortableMovieSoundDone(&sound)) {
			UpdatePortableMovieSound(&sound, movie);
			now = GetPortableMovieSoundMilliseconds(&sound);
			clockOffset = now - (HostReadMilliseconds() - start);
		}
		else {
			now = HostReadMilliseconds() - start + clockOffset;
		}

		if (haveFrame && frameTime <= now) {
			while (haveFrame && frameTime + frameMs <= now) {
				haveFrame = HostMovieDecodeVideo(movie, pixels, info.m_width * (LegoS32) sizeof(LegoU32), &frameTime);
			}
			if (haveFrame) {
				LoadPortableMovieScreen(&screen, pixels);
				DrawPortableMovieScreen(&screen);
				haveFrame = HostMovieDecodeVideo(movie, pixels, info.m_width * (LegoS32) sizeof(LegoU32), &frameTime);
			}
		}
		if (!haveFrame && (!soundActive || IsPortableMovieSoundDone(&sound))) {
			break;
		}
		if (!PumpPortableMovieMessages() || IsPortableMovieSkipped(p_allowSkip)) {
			break;
		}
		HostSleep(2);
	}

	if (soundActive) {
		ReleasePortableMovieSound(&sound);
	}
	ReleasePortableMovieScreen(&screen);
	free(pixels);
	HostMovieClose(movie);
	return 1;
}

#endif // !LR2_HOST_MOVIE_DSHOW

#endif // LR2_PLATFORM_LAYER
