#ifndef LR2_MOVIEFILTER_H
#define LR2_MOVIEFILTER_H

#include "decomp.h"
#include "render/device/pixelformat.h"
#include "types.h"

#include <streams.h>
#include <string.h>

// A vertex colour (D3DCOLOR byte order); black and transparent until set.
struct MovieVertexColor {
	MovieVertexColor() : m_blue(0), m_green(0), m_red(0), m_alpha(0) {}
	void SetValue(LegoU32 p_value) { memcpy(this, &p_value, sizeof(*this)); }

	LegoU8 m_blue;
	LegoU8 m_green;
	LegoU8 m_red;
	LegoU8 m_alpha;
};

// One corner of a screen-space quad (FVF 0x1c4: position with rhw, diffuse,
// specular, one texture coordinate pair).
struct MovieScreenVertex {
	MovieScreenVertex() : m_z(0.0f) {}

	LegoFloat m_x;               // 0x00
	LegoFloat m_y;               // 0x04
	LegoFloat m_z;               // 0x08
	LegoFloat m_rhw;             // 0x0c
	MovieVertexColor m_diffuse;  // 0x10
	MovieVertexColor m_specular; // 0x14
	LegoFloat m_u;               // 0x18
	LegoFloat m_v;               // 0x1c
};
DECOMP_SIZE_ASSERT(MovieScreenVertex, 0x20);

// VTABLE: LEGORACERS2 0x0053489c CUnknown
// VTABLE: LEGORACERS2 0x00534860 IBaseFilter
// VTABLE: LEGORACERS2 0x0053484c IAMovieSetup
// VTABLE: LEGORACERS2 0x00534828 IQualProp
// VTABLE: LEGORACERS2 0x00534814 IQualityControl
class MovieTextureRenderer : public CBaseVideoRenderer {
public:
	void ClearMovieTextures();
	MovieTextureRenderer(LPUNKNOWN p_outer, HRESULT* p_result);
	virtual ~MovieTextureRenderer();

	virtual HRESULT CheckMediaType(const CMediaType* p_mediaType);
	virtual HRESULT SetMediaType(const CMediaType* p_mediaType);
	virtual HRESULT DoRenderSample(IMediaSample* p_sample);

private:
	// The video frame is cut into tiles of the largest texture size the card
	// takes; each tile is copied into a system-memory texture, uploaded to
	// its device texture and drawn as one screen quad.
	LegoS32 m_sourceWidth;                             // 0x148
	LegoS32 m_sourceHeight;                            // 0x14c
	LegoS32 m_sourcePitch;                             // 0x150, bytes per source row, rounded up to 4
	IDirect3DTexture8* m_systemTextures[8];            // 0x154, written by the CPU
	IDirect3DTexture8* m_deviceTextures[8];            // 0x174, drawn
	LegoS32 m_textureCount;                            // 0x194
	LegoS32 m_tileColumns;                             // 0x198
	LegoS32 m_tileRows;                                // 0x19c
	LegoS32 m_sourceBytesPerPixel;                     // 0x1a0, 3 or 4
	D3DFORMAT m_textureFormat;                         // 0x1a4
	LegoU32 m_textureWidth;                            // 0x1a8
	LegoU32 m_textureHeight;                           // 0x1ac
	MovieScreenVertex m_vertices[4];                   // 0x1b0
	PixelFormatDescription m_textureFormatDescription; // 0x230
	LegoU32 m_ready;                                   // 0x250, set once the textures exist
	D3DSURFACE_DESC m_backBufferDescription;           // 0x254, the quads are scaled to its size
	undefined4 m_unk0x274;                             // 0x274
};

DECOMP_SIZE_ASSERT(MovieTextureRenderer, 0x278);

#endif // LR2_MOVIEFILTER_H
