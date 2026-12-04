#ifndef LR2_HOSTRENDERTYPES_H
#define LR2_HOSTRENDERTYPES_H

// Direct3D 8's vocabulary for the host render interface
// (platform/host/hostrender.h, docs/renderer-port.md).
//
// The renderer keeps Direct3D 8's records and numbers: D3DCAPS8 in its
// adapter records, D3DLIGHT8 / D3DMATERIAL8 / D3DMATRIX / D3DVIEWPORT8 in its
// state, D3DFORMAT in its texture-format table, render-state and
// texture-stage-state numbers in its caches and stage plans, FVF codes in
// its vertex records, D3DPRESENT_PARAMETERS for the display mode, HRESULTs.
// On Windows this header is the DirectX 8 SDK's <d3d8.h> (through
// util/directx8.h). Elsewhere it is to define those records with the same
// layout and the constants the game and the backends use, and no COM
// interfaces (a missed Direct3D call is then a compile error): that list is
// part 2 of the render stage (docs/renderer-port.md, "Types off Windows").

#include "platform/host/hostwintypes.h"

#if defined(_WIN32)
#include "directx8.h"
#else
#error "hostrendertypes.h: the Direct3D 8 records for non-Windows hosts are not written yet (docs/renderer-port.md)"
#endif

#endif // LR2_HOSTRENDERTYPES_H
