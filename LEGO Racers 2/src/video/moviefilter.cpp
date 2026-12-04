#include "portable.h"

#if LR2_PLATFORM_LAYER
#include "platform/host/hostconfig.h"
#endif

// Retail's DirectShow movie path: the matching build and portable builds
// with LR2_HOST_MOVIE_DSHOW (platform/host/hostconfig.h); other portable
// builds use the portable player (video/movieportable.cpp) instead.
#if !LR2_PLATFORM_LAYER || LR2_HOST_MOVIE_DSHOW
// clang-format off
#include "video/moviefilter.h"
// clang-format on

#include "decomp.h"
#include "memory/memoryblock.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// GLOBAL: LEGORACERS2 0x00549770
static const GUID kMovieRendererClass = {0x71771540, 0x2017, 0x11cf, {0xae, 0x26, 0x00, 0x20, 0xaf, 0xd7, 0x97, 0x67}};

static const GUID kVideoInfoFormat = {0x05589f80, 0xc356, 0x11ce, {0xbf, 0x01, 0x00, 0xaa, 0x00, 0x55, 0x59, 0x5a}};
static const GUID kVideoMediaType = {0x73646976, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
static const GUID kRgb24Subtype = {0xe436eb7d, 0x524f, 0x11ce, {0x9f, 0x53, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};

// FUNCTION: LEGORACERS2 0x00499920
MovieTextureRenderer::MovieTextureRenderer(LPUNKNOWN p_outer, HRESULT* p_result)
	: CBaseVideoRenderer(kMovieRendererClass, NULL, p_outer, p_result), m_textureCount(0)
{
	for (LegoU32 textureSlot = 0; textureSlot < 8; ++textureSlot) {
		m_systemTextures[textureSlot] = NULL;
		m_deviceTextures[textureSlot] = NULL;
	}
	// Retail stores the result without checking the pointer.
	*p_result = S_OK;
}

// FUNCTION: LEGORACERS2 0x00499a00
MovieTextureRenderer::~MovieTextureRenderer()
{
	LegoS32 count = (LegoS32) m_textureCount;
	for (LegoS32 i = count - 1; i >= 0; --i) {
		IUnknown* texture = (IUnknown*) m_deviceTextures[i];
		if (texture != NULL) {
			texture->Release();
		}
		texture = (IUnknown*) m_systemTextures[i];
		if (texture != NULL) {
			texture->Release();
		}
	}
}

// STUB: LEGORACERS2 0x00499a70
HRESULT MovieTextureRenderer::CheckMediaType(const CMediaType* p_mediaType)
{
	if (memcmp(p_mediaType->FormatType(), &kVideoInfoFormat, sizeof(GUID)) != 0) {
		return S_FALSE;
	}
	if (memcmp(&p_mediaType->majortype, &kVideoMediaType, sizeof(GUID)) != 0) {
		return S_FALSE;
	}
	if (memcmp(&p_mediaType->subtype, &kRgb24Subtype, sizeof(GUID)) != 0) {
		return S_FALSE;
	}
	return S_OK;
}

// FUNCTION: LEGORACERS2 0x00499ac0
HRESULT MovieTextureRenderer::SetMediaType(const CMediaType* p_mediaType)
{
	const VIDEOINFOHEADER* videoInfo = (const VIDEOINFOHEADER*) p_mediaType->Format();
	DisplayRenderer* renderer = GetStaticDisplayRenderer();
#if LR2_PLATFORM_LAYER
	// The movie player still draws with Direct3D 8 itself (stage 6 replaces it).
	IDirect3DDevice8* device = HostRenderD3D8Device(renderer->m_device);
#else
	IDirect3DDevice8* device = renderer->m_device;
#endif
	m_ready = 0;
	switch (videoInfo->bmiHeader.biBitCount) {
	case 24:
		m_sourceBytesPerPixel = 3;
		break;
	case 32:
		m_sourceBytesPerPixel = 4;
		break;
	default:
		return S_OK;
	}

	D3DFORMAT formats[7] = {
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
			m_textureFormat = formats[formatIndex];
			break;
		}
	}
	if (formatIndex == 7) {
		return S_OK;
	}

	m_textureFormatDescription.Initialize(m_textureFormat);
	m_sourceWidth = videoInfo->bmiHeader.biWidth;
	m_sourceHeight = abs(videoInfo->bmiHeader.biHeight);
	m_sourcePitch = (m_sourceBytesPerPixel * m_sourceWidth + 3) & 0xfffffffc;
	m_textureWidth = m_sourceWidth;
	m_textureHeight = m_sourceHeight;
	renderer->AdjustTextureDimensions(&m_textureWidth, &m_textureHeight, 0);

	m_tileRows = 0;
	m_tileColumns = 0;
	if ((LegoS32) m_sourceWidth > 0) {
		LegoS32 extent = 0;
		do {
			++m_tileColumns;
			extent += (LegoS32) m_textureWidth;
		} while (extent < (LegoS32) m_sourceWidth);
	}
	if ((LegoS32) m_sourceHeight > 0) {
		LegoS32 extent = 0;
		do {
			++m_tileRows;
			extent += (LegoS32) m_textureHeight;
		} while (extent < (LegoS32) m_sourceHeight);
	}
	m_textureCount = m_tileColumns * m_tileRows;
	for (LegoS32 i = 0; i < m_textureCount; ++i) {
		device->CreateTexture(
			m_textureWidth,
			m_textureHeight,
			1,
			0,
			m_textureFormat,
			D3DPOOL_SYSTEMMEM,
			&m_systemTextures[i]
		);
		device->CreateTexture(
			m_textureWidth,
			m_textureHeight,
			1,
			0,
			m_textureFormat,
			D3DPOOL_DEFAULT,
			&m_deviceTextures[i]
		);
	}

	IDirect3DSurface8* backBuffer = NULL;
	device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &backBuffer);
	backBuffer->GetDesc(&m_backBufferDescription);
	backBuffer->Release();

	MovieVertexColor black;

	for (LegoU32 vertexSlot = 0; vertexSlot < 4; ++vertexSlot) {
		m_vertices[vertexSlot].m_z = 0.5f;
		m_vertices[vertexSlot].m_rhw = 2.0f;
		m_vertices[vertexSlot].m_diffuse.SetValue(0xffffffff);
		m_vertices[vertexSlot].m_specular = black;
	}
	m_ready = 1;
	return S_OK;
}

// STUB: LEGORACERS2 0x00499d30
HRESULT MovieTextureRenderer::DoRenderSample(IMediaSample* p_sample)
{
	IDirect3DTexture8** systemTextures = m_systemTextures;
	if (systemTextures[0] == NULL) {
		return S_OK;
	}

	PixelFormatDescription format = m_textureFormatDescription;
	LegoU32 sourceBytesPerPixel = m_sourceBytesPerPixel;
	BYTE* sampleData = NULL;
	p_sample->GetPointer(&sampleData);

	LegoS32 sourceWidth = (LegoS32) m_sourceWidth;
	LegoS32 sourceHeight = (LegoS32) m_sourceHeight;
	LegoS32 textureWidth = (LegoS32) m_textureWidth;
	LegoS32 textureHeight = (LegoS32) m_textureHeight;
	LegoS32 sourcePitch = (LegoS32) m_sourcePitch;
	LegoS32 tileIndex = 0;
	for (LegoS32 tileY = 0; tileY < (LegoS32) m_tileRows; ++tileY) {
		for (LegoS32 tileX = 0; tileX < (LegoS32) m_tileColumns; ++tileX, ++tileIndex) {
			D3DLOCKED_RECT locked;
			HRESULT result = systemTextures[tileIndex]->LockRect(0, &locked, NULL, 0);
			if (result != D3D_OK) {
				return E_FAIL;
			}

			LegoS32 copyWidth = sourceWidth - textureWidth * tileX;
			if (copyWidth > textureWidth) {
				copyWidth = textureWidth;
			}
			LegoS32 copyHeight = sourceHeight - textureHeight * tileY;
			if (copyHeight > textureHeight) {
				copyHeight = textureHeight;
			}
			const LegoU8* source =
				sampleData + ((sourceWidth * textureHeight * tileY) + textureWidth * tileX) * sourceBytesPerPixel;
			LegoU8* destination = (LegoU8*) locked.pBits;
			LegoS32 sourceRowSkip = sourcePitch - sourceBytesPerPixel * copyWidth;
			LegoS32 destinationRowSkip = locked.Pitch - format.m_bytesPerPixel * copyWidth;

			if (sourceBytesPerPixel >= 3 && format.m_bytesPerPixel == 4) {
				LegoS32 pixelCount = copyWidth - 1;
				for (LegoS32 y = 0; y < copyHeight; ++y) {
					LegoU32 previousPixel = 0;
					for (LegoS32 x = 0; x < pixelCount; ++x) {
						previousPixel = *(const LegoU32*) source;
						*(LegoU32*) destination = previousPixel;
						destination += 4;
						source += sourceBytesPerPixel;
					}
					// Retail retains the preceding DWORD's second byte as tail alpha.
					LegoU32 tail = source[0] | ((LegoU32) source[1] << 8) | ((LegoU32) source[2] << 16) |
								   ((previousPixel & 0x0000ff00) << 16);
					*(LegoU32*) destination = tail;
					source += sourceRowSkip + sourceBytesPerPixel;
					destination += destinationRowSkip + 4;
				}
			}
			else if (sourceBytesPerPixel >= 3 && format.m_bytesPerPixel == 2) {
				for (LegoS32 y = 0; y < copyHeight; ++y) {
					for (LegoS32 x = 0; x < copyWidth; ++x) {
						LegoU32 pixel = ((source[0] >> format.m_blueLoss) << format.m_blueShift) |
										((source[1] >> format.m_greenLoss) << format.m_greenShift) |
										((source[2] >> format.m_redLoss) << format.m_redShift);
						*(LegoU16*) destination = (LegoU16) pixel;
						source += sourceBytesPerPixel;
						destination += 2;
					}
					source += sourceRowSkip;
					destination += destinationRowSkip;
				}
			}

			result = systemTextures[tileIndex]->UnlockRect(0);
			if (result != D3D_OK) {
				return E_FAIL;
			}
		}
	}

	DisplayRenderer* renderer = GetStaticDisplayRenderer();
#if LR2_PLATFORM_LAYER
	// The movie player still draws with Direct3D 8 itself (stage 6 replaces it).
	IDirect3DDevice8* device = HostRenderD3D8Device(renderer->m_device);
#else
	IDirect3DDevice8* device = renderer->m_device;
#endif
	if (device->BeginScene() == D3D_OK) {
		renderer->SetDepthState(0);
		renderer->SetAlphaBlendMode(0);
		if (renderer->m_cachedRenderStates[15] != 0) {
			renderer->m_cachedRenderStates[15] = 0;
			device->SetRenderState((D3DRENDERSTATETYPE) 15, 0);
		}
		renderer->m_cachedStreamBuffer = NULL;
		if (renderer->m_cachedVertexShader != 0x1c4) {
			renderer->m_cachedVertexShader = 0x1c4;
			device->SetVertexShader(0x1c4);
		}

		float pixelsPerX = (float) (LegoS32) m_backBufferDescription.Width / (float) sourceWidth;
		float pixelsPerY = (float) (LegoS32) m_backBufferDescription.Height / (float) sourceHeight;
		// The frame is stored bottom row first, so the screen's top row of
		// quads shows the last row of tiles.
		float yStart = 0.0f;
		for (LegoS32 tileY = 0; tileY < (LegoS32) m_tileRows; ++tileY) {
			LegoS32 tileRow = (LegoS32) m_tileRows - tileY - 1;
			LegoS32 remainingHeight = sourceHeight - tileRow * textureHeight;
			float vExtent = remainingHeight < textureHeight ? (float) remainingHeight / (float) textureHeight : 1.0f;
			float yExtent = textureHeight * vExtent * pixelsPerY;
			float xStart = 0.0f;
			for (LegoS32 tileX = 0; tileX < (LegoS32) m_tileColumns; ++tileX) {
				LegoS32 remainingWidth = sourceWidth - textureWidth * tileX;
				float uExtent = remainingWidth < textureWidth ? (float) remainingWidth / (float) textureWidth : 1.0f;
				float xExtent = textureWidth * uExtent * pixelsPerX;
				LegoU32 index = tileX + tileRow * m_tileColumns;
				m_vertices[0].m_x = xStart;
				m_vertices[0].m_y = yStart;
				m_vertices[1].m_x = xExtent + xStart;
				m_vertices[1].m_y = yStart;
				m_vertices[2].m_x = xStart;
				m_vertices[2].m_y = yStart + yExtent;
				m_vertices[3].m_x = xExtent + xStart;
				m_vertices[3].m_y = yStart + yExtent;
				m_vertices[0].m_u = 0.0f;
				m_vertices[1].m_u = uExtent;
				m_vertices[2].m_u = 0.0f;
				m_vertices[3].m_u = uExtent;
				m_vertices[0].m_v = vExtent;
				m_vertices[1].m_v = vExtent;
				m_vertices[2].m_v = 0.0f;
				m_vertices[3].m_v = 0.0f;
				device->SetTexture(0, m_deviceTextures[index]);
				device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, m_vertices, sizeof(MovieScreenVertex));
				xStart += xExtent;
			}
			yStart += yExtent;
		}
		device->SetTexture(0, NULL);
	}
	device->EndScene();
	DecompThiscall(&((const RendererMainDispatch*) g_displayRenderer->m_vtable)->m_present, g_displayRenderer);

	IDirect3DTexture8** defaultTextures = m_deviceTextures;
	for (LegoS32 i = 0; i < (LegoS32) m_textureCount; ++i) {
		device->UpdateTexture(systemTextures[i], defaultTextures[i]);
	}
	return S_OK;
}

// FUNCTION: LEGORACERS2 0x0049a210
void MovieTextureRenderer::ClearMovieTextures()
{
	// Each system texture is followed, eight slots on, by its device texture.
	IDirect3DTexture8** texture = m_systemTextures;
	if (*texture == NULL) {
		return;
	}
	LegoS32 bytesPerRow = m_textureFormatDescription.m_bytesPerPixel * (LegoS32) m_textureWidth;
	for (LegoS32 i = 0; i < m_textureCount; ++i, ++texture) {
		D3DLOCKED_RECT locked;
		if ((*texture)->LockRect(0, &locked, NULL, 0) != D3D_OK) {
			return;
		}
		LegoU8* destination = (LegoU8*) locked.pBits;
		for (LegoS32 row = 0; row < (LegoS32) m_textureHeight; ++row) {
			ZeroMemoryBlock(destination, bytesPerRow);
			destination += locked.Pitch;
		}
		if ((*texture)->UnlockRect(0) != D3D_OK) {
			return;
		}
#if LR2_PLATFORM_LAYER
		HostRenderD3D8Device(GetStaticDisplayRenderer()->m_device)->UpdateTexture(*texture, texture[8]);
#else
		GetStaticDisplayRenderer()->m_device->UpdateTexture(*texture, texture[8]);
#endif
	}
}

#endif // !LR2_PLATFORM_LAYER || LR2_HOST_MOVIE_DSHOW
