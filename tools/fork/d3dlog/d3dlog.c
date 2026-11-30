/*
 * d3dlog: a Direct3D 8 call logger, built as a proxy d3d8.dll.
 *
 * Put the built d3d8.dll next to a game executable (never in the game's
 * installation folder) together with a d3dlog.ini. Windows loads the proxy
 * from the executable's folder; it loads the real d3d8.dll from the system
 * folder by full path and forwards Direct3DCreate8 to it, then patches the
 * IDirect3D8 / IDirect3DDevice8 vtables so the calls below are recorded.
 *
 * Nothing is written until a capture is triggered. A capture records every
 * hooked call of one whole frame (Present to Present) as text, preceded by the
 * device state the logger has tracked since the device was created, and saves
 * the frame's back buffer as a BMP. See README.md for the ini keys and the
 * output format, and d3dlog_state.py for the per-draw state summary.
 */
#define WIN32_LEAN_AND_MEAN
#define CINTERFACE
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <d3d8.h>

typedef IDirect3D8 *(WINAPI *Direct3DCreate8Fn)(UINT);

/* ---- configuration ---------------------------------------------------- */
static char g_outDir[MAX_PATH];
static double g_atTimes[256];
static int g_atCount;
static int g_atNext;
static POINT g_probes[16];
static int g_probeCount;
static int g_maxCaptures = 16;
static DWORD g_dumpVs[8];
static int g_dumpVsCount;
static int g_dumpIb;
static int g_dumpNv;
static DWORD g_startTick;

/* Seconds since the process was created (the "at" times use this clock). */
static double ProcessSeconds(void)
{
	FILETIME c, e, k, u, now;
	ULARGE_INTEGER a, b;
	if (!GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) {
		return (GetTickCount() - g_startTick) / 1000.0;
	}
	GetSystemTimeAsFileTime(&now);
	a.LowPart = c.dwLowDateTime;
	a.HighPart = c.dwHighDateTime;
	b.LowPart = now.dwLowDateTime;
	b.HighPart = now.dwHighDateTime;
	return (double)(LONGLONG)(b.QuadPart - a.QuadPart) / 1e7;
}
static HMODULE g_self;

/* ---- tracked state ---------------------------------------------------- */
#define MAX_RS 256
#define MAX_STAGES 8
#define MAX_TSS 32
static DWORD g_rs[MAX_RS];
static unsigned char g_rsSet[MAX_RS];
static DWORD g_tss[MAX_STAGES][MAX_TSS];
static unsigned char g_tssSet[MAX_STAGES][MAX_TSS];
static IDirect3DBaseTexture8 *g_tex[MAX_STAGES];
static D3DMATRIX g_xf[260];
static unsigned char g_xfSet[260];
static D3DVIEWPORT8 g_vp;
static IDirect3DVertexBuffer8 *g_vb;
static UINT g_vbStride;
static IDirect3DIndexBuffer8 *g_ib;
static UINT g_ibBase;
static DWORD g_vs;
static D3DMATERIAL8 g_mat;

/* texture serial numbers (creation order) */
#define MAX_TEXREC 8192
typedef struct TexRec {
	void *ptr;
	int serial;
	UINT w, h, levels;
	D3DFORMAT fmt;
	DWORD usage;
	D3DPOOL pool;
} TexRec;
static TexRec g_texrec[MAX_TEXREC];
static int g_texrecCount;
static int g_texSerial;

/* ---- capture ---------------------------------------------------------- */
static FILE *g_log;		/* non-NULL while a frame is being captured */
static int g_pending;	/* start a capture at the next Present */
static int g_captureCount;
static int g_drawIndex;
static DWORD g_probeLast[16];
static IDirect3DSurface8 *g_probeSurf;

/* ---- originals -------------------------------------------------------- */
static HMODULE g_real;
static Direct3DCreate8Fn g_realCreate;
static HRESULT(STDMETHODCALLTYPE *o_CreateDevice)(IDirect3D8 *, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS *, IDirect3DDevice8 **);
static HRESULT(STDMETHODCALLTYPE *o_SetRenderState)(IDirect3DDevice8 *, D3DRENDERSTATETYPE, DWORD);
static HRESULT(STDMETHODCALLTYPE *o_SetTextureStageState)(IDirect3DDevice8 *, DWORD, D3DTEXTURESTAGESTATETYPE, DWORD);
static HRESULT(STDMETHODCALLTYPE *o_SetTexture)(IDirect3DDevice8 *, DWORD, IDirect3DBaseTexture8 *);
static HRESULT(STDMETHODCALLTYPE *o_SetTransform)(IDirect3DDevice8 *, D3DTRANSFORMSTATETYPE, CONST D3DMATRIX *);
static HRESULT(STDMETHODCALLTYPE *o_SetViewport)(IDirect3DDevice8 *, CONST D3DVIEWPORT8 *);
static HRESULT(STDMETHODCALLTYPE *o_SetStreamSource)(IDirect3DDevice8 *, UINT, IDirect3DVertexBuffer8 *, UINT);
static HRESULT(STDMETHODCALLTYPE *o_SetIndices)(IDirect3DDevice8 *, IDirect3DIndexBuffer8 *, UINT);
static HRESULT(STDMETHODCALLTYPE *o_SetVertexShader)(IDirect3DDevice8 *, DWORD);
static HRESULT(STDMETHODCALLTYPE *o_SetMaterial)(IDirect3DDevice8 *, CONST D3DMATERIAL8 *);
static HRESULT(STDMETHODCALLTYPE *o_SetLight)(IDirect3DDevice8 *, DWORD, CONST D3DLIGHT8 *);
static HRESULT(STDMETHODCALLTYPE *o_LightEnable)(IDirect3DDevice8 *, DWORD, BOOL);
static HRESULT(STDMETHODCALLTYPE *o_DrawPrimitive)(IDirect3DDevice8 *, D3DPRIMITIVETYPE, UINT, UINT);
static HRESULT(STDMETHODCALLTYPE *o_DrawIndexedPrimitive)(IDirect3DDevice8 *, D3DPRIMITIVETYPE, UINT, UINT, UINT, UINT);
static HRESULT(STDMETHODCALLTYPE *o_DrawPrimitiveUP)(IDirect3DDevice8 *, D3DPRIMITIVETYPE, UINT, CONST void *, UINT);
static HRESULT(STDMETHODCALLTYPE *o_DrawIndexedPrimitiveUP)(IDirect3DDevice8 *, D3DPRIMITIVETYPE, UINT, UINT, UINT, CONST void *, D3DFORMAT, CONST void *, UINT);
static HRESULT(STDMETHODCALLTYPE *o_Clear)(IDirect3DDevice8 *, DWORD, CONST D3DRECT *, DWORD, D3DCOLOR, float, DWORD);
static HRESULT(STDMETHODCALLTYPE *o_BeginScene)(IDirect3DDevice8 *);
static HRESULT(STDMETHODCALLTYPE *o_EndScene)(IDirect3DDevice8 *);
static HRESULT(STDMETHODCALLTYPE *o_Present)(IDirect3DDevice8 *, CONST RECT *, CONST RECT *, HWND, CONST RGNDATA *);
static HRESULT(STDMETHODCALLTYPE *o_CreateTexture)(IDirect3DDevice8 *, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture8 **);
static HRESULT(STDMETHODCALLTYPE *o_SetRenderTarget)(IDirect3DDevice8 *, IDirect3DSurface8 *, IDirect3DSurface8 *);

/* ---- helpers ---------------------------------------------------------- */
static void LoadConfig(void)
{
	char ini[MAX_PATH], buf[4096], *p, *slash;

	GetModuleFileNameA(g_self, ini, sizeof(ini));
	slash = strrchr(ini, '\\');
	if (slash) {
		slash[1] = 0;
	}
	strcpy(g_outDir, ini);
	strcat(ini, "d3dlog.ini");

	GetPrivateProfileStringA("d3dlog", "out", g_outDir, g_outDir, sizeof(g_outDir), ini);
	if (g_outDir[0] && g_outDir[strlen(g_outDir) - 1] != '\\') {
		strcat(g_outDir, "\\");
	}
	CreateDirectoryA(g_outDir, NULL);

	GetPrivateProfileStringA("d3dlog", "at", "", buf, sizeof(buf), ini);
	for (p = strtok(buf, ", "); p && g_atCount < 256; p = strtok(NULL, ", ")) {
		g_atTimes[g_atCount++] = atof(p);
	}
	GetPrivateProfileStringA("d3dlog", "probe", "", buf, sizeof(buf), ini);
	for (p = strtok(buf, "; "); p && g_probeCount < 16; p = strtok(NULL, "; ")) {
		int x, y;
		if (sscanf(p, "%d,%d", &x, &y) == 2) {
			g_probes[g_probeCount].x = x;
			g_probes[g_probeCount].y = y;
			g_probeCount++;
		}
	}
	g_maxCaptures = GetPrivateProfileIntA("d3dlog", "max", 16, ini);
	g_dumpIb = GetPrivateProfileIntA("d3dlog", "dumpib", 0, ini);
	g_dumpNv = GetPrivateProfileIntA("d3dlog", "dumpnv", 0, ini);
	GetPrivateProfileStringA("d3dlog", "dumpvs", "", buf, sizeof(buf), ini);
	for (p = strtok(buf, ", "); p && g_dumpVsCount < 8; p = strtok(NULL, ", ")) {
		g_dumpVs[g_dumpVsCount++] = strtoul(p, NULL, 0);
	}
}

static TexRec *FindTex(void *ptr)
{
	int i;
	for (i = g_texrecCount - 1; i >= 0; i--) {
		if (g_texrec[i].ptr == ptr) {
			return &g_texrec[i];
		}
	}
	return NULL;
}

static void DescribeTexture(char *out, IDirect3DBaseTexture8 *t)
{
	TexRec *r;
	if (!t) {
		strcpy(out, "null");
		return;
	}
	r = FindTex(t);
	if (r) {
		sprintf(out, "%p tex#%d %ux%u fmt=%d lv=%u pool=%d", t, r->serial, r->w, r->h, (int)r->fmt, r->levels, (int)r->pool);
	}
	else {
		D3DSURFACE_DESC d;
		if (IDirect3DBaseTexture8_GetType(t) == D3DRTYPE_TEXTURE &&
			SUCCEEDED(IDirect3DTexture8_GetLevelDesc((IDirect3DTexture8 *)t, 0, &d))) {
			sprintf(out, "%p tex#? %ux%u fmt=%d", t, d.Width, d.Height, (int)d.Format);
		}
		else {
			sprintf(out, "%p type=%d", t, (int)IDirect3DBaseTexture8_GetType(t));
		}
	}
}

static void LogMatrix(const char *tag, DWORD which, CONST D3DMATRIX *m)
{
	fprintf(g_log, "%s %lu [%g %g %g %g | %g %g %g %g | %g %g %g %g | %g %g %g %g]\n", tag, which,
			m->_11, m->_12, m->_13, m->_14, m->_21, m->_22, m->_23, m->_24,
			m->_31, m->_32, m->_33, m->_34, m->_41, m->_42, m->_43, m->_44);
}

static void DumpState(void)
{
	int i, j;
	char tb[160];
	fprintf(g_log, "# initial state (tracked since device creation; only values the game set)\n");
	for (i = 0; i < MAX_RS; i++) {
		if (g_rsSet[i]) {
			fprintf(g_log, "RS %d %lu 0x%08lx\n", i, g_rs[i], g_rs[i]);
		}
	}
	for (i = 0; i < MAX_STAGES; i++) {
		for (j = 0; j < MAX_TSS; j++) {
			if (g_tssSet[i][j]) {
				fprintf(g_log, "TSS %d %d %lu 0x%08lx\n", i, j, g_tss[i][j], g_tss[i][j]);
			}
		}
	}
	for (i = 0; i < MAX_STAGES; i++) {
		if (g_tex[i]) {
			DescribeTexture(tb, g_tex[i]);
			fprintf(g_log, "TEX %d %s\n", i, tb);
		}
	}
	for (i = 0; i < 260; i++) {
		if (g_xfSet[i]) {
			LogMatrix("XF", i, &g_xf[i]);
		}
	}
	fprintf(g_log, "VP %lu %lu %lu %lu %g %g\n", g_vp.X, g_vp.Y, g_vp.Width, g_vp.Height, g_vp.MinZ, g_vp.MaxZ);
	fprintf(g_log, "SS %p stride=%u\n", g_vb, g_vbStride);
	fprintf(g_log, "IB %p base=%u\n", g_ib, g_ibBase);
	fprintf(g_log, "VS 0x%lx\n", g_vs);
	fprintf(g_log, "MAT d(%g %g %g %g) a(%g %g %g %g) e(%g %g %g %g)\n", g_mat.Diffuse.r, g_mat.Diffuse.g,
			g_mat.Diffuse.b, g_mat.Diffuse.a, g_mat.Ambient.r, g_mat.Ambient.g, g_mat.Ambient.b, g_mat.Ambient.a,
			g_mat.Emissive.r, g_mat.Emissive.g, g_mat.Emissive.b, g_mat.Emissive.a);
	fprintf(g_log, "# frame\n");
}

static void WriteBmp(const char *path, IDirect3DDevice8 *dev)
{
	IDirect3DSurface8 *bb = NULL, *img = NULL;
	D3DSURFACE_DESC d;
	D3DLOCKED_RECT lr;
	FILE *f;
	UINT x, y;
	BITMAPFILEHEADER fh;
	BITMAPINFOHEADER ih;
	unsigned char *row;

	if (FAILED(IDirect3DDevice8_GetBackBuffer(dev, 0, D3DBACKBUFFER_TYPE_MONO, &bb))) {
		return;
	}
	IDirect3DSurface8_GetDesc(bb, &d);
	if (FAILED(IDirect3DDevice8_CreateImageSurface(dev, d.Width, d.Height, d.Format, &img)) ||
		FAILED(IDirect3DDevice8_CopyRects(dev, bb, NULL, 0, img, NULL)) ||
		FAILED(IDirect3DSurface8_LockRect(img, &lr, NULL, D3DLOCK_READONLY))) {
		if (img) {
			IDirect3DSurface8_Release(img);
		}
		IDirect3DSurface8_Release(bb);
		return;
	}
	f = fopen(path, "wb");
	if (f) {
		memset(&fh, 0, sizeof(fh));
		memset(&ih, 0, sizeof(ih));
		fh.bfType = 0x4d42;
		fh.bfOffBits = sizeof(fh) + sizeof(ih);
		fh.bfSize = fh.bfOffBits + d.Width * d.Height * 3;
		ih.biSize = sizeof(ih);
		ih.biWidth = d.Width;
		ih.biHeight = d.Height;
		ih.biPlanes = 1;
		ih.biBitCount = 24;
		fwrite(&fh, sizeof(fh), 1, f);
		fwrite(&ih, sizeof(ih), 1, f);
		row = (unsigned char *)malloc(d.Width * 3 + 4);
		for (y = d.Height; y-- > 0;) {
			unsigned char *src = (unsigned char *)lr.pBits + y * lr.Pitch;
			for (x = 0; x < d.Width; x++) {
				DWORD c;
				if (d.Format == D3DFMT_R5G6B5) {
					WORD w = ((WORD *)src)[x];
					c = ((w >> 11) & 31) * 255 / 31 << 16 | ((w >> 5) & 63) * 255 / 63 << 8 | (w & 31) * 255 / 31;
				}
				else if (d.Format == D3DFMT_X1R5G5B5 || d.Format == D3DFMT_A1R5G5B5) {
					WORD w = ((WORD *)src)[x];
					c = ((w >> 10) & 31) * 255 / 31 << 16 | ((w >> 5) & 31) * 255 / 31 << 8 | (w & 31) * 255 / 31;
				}
				else {
					c = ((DWORD *)src)[x];
				}
				row[x * 3 + 0] = (unsigned char)c;
				row[x * 3 + 1] = (unsigned char)(c >> 8);
				row[x * 3 + 2] = (unsigned char)(c >> 16);
			}
			fwrite(row, d.Width * 3, 1, f);
			/* width*3 is a multiple of 4 for the usual widths */
		}
		free(row);
		fclose(f);
	}
	IDirect3DSurface8_UnlockRect(img);
	IDirect3DSurface8_Release(img);
	IDirect3DSurface8_Release(bb);
}

/* Read the probe pixels from the current render target after a draw and log any that changed. */
static void Probe(IDirect3DDevice8 *dev)
{
	IDirect3DSurface8 *rt = NULL;
	D3DSURFACE_DESC d, pd;
	D3DLOCKED_RECT lr;
	int i;

	if (!g_probeCount || FAILED(IDirect3DDevice8_GetRenderTarget(dev, &rt))) {
		return;
	}
	IDirect3DSurface8_GetDesc(rt, &d);
	if (g_probeSurf) {
		IDirect3DSurface8_GetDesc(g_probeSurf, &pd);
		if (pd.Width != d.Width || pd.Height != d.Height || pd.Format != d.Format) {
			IDirect3DSurface8_Release(g_probeSurf);
			g_probeSurf = NULL;
		}
	}
	if (!g_probeSurf && FAILED(IDirect3DDevice8_CreateImageSurface(dev, d.Width, d.Height, d.Format, &g_probeSurf))) {
		g_probeSurf = NULL;
		IDirect3DSurface8_Release(rt);
		return;
	}
	if (SUCCEEDED(IDirect3DDevice8_CopyRects(dev, rt, NULL, 0, g_probeSurf, NULL)) &&
		SUCCEEDED(IDirect3DSurface8_LockRect(g_probeSurf, &lr, NULL, D3DLOCK_READONLY))) {
		for (i = 0; i < g_probeCount; i++) {
			DWORD c;
			unsigned char *src;
			if ((UINT)g_probes[i].x >= d.Width || (UINT)g_probes[i].y >= d.Height) {
				continue;
			}
			src = (unsigned char *)lr.pBits + g_probes[i].y * lr.Pitch;
			if (d.Format == D3DFMT_R5G6B5 || d.Format == D3DFMT_X1R5G5B5 || d.Format == D3DFMT_A1R5G5B5) {
				c = ((WORD *)src)[g_probes[i].x];
			}
			else {
				c = ((DWORD *)src)[g_probes[i].x] & 0xffffff;
			}
			if (c != g_probeLast[i]) {
				fprintf(g_log, "  PROBE %d (%ld,%ld) %06lx -> %06lx\n", i, g_probes[i].x, g_probes[i].y, g_probeLast[i], c);
				g_probeLast[i] = c;
			}
		}
		IDirect3DSurface8_UnlockRect(g_probeSurf);
	}
	IDirect3DSurface8_Release(rt);
}

static void AfterDraw(IDirect3DDevice8 *dev)
{
	g_drawIndex++;
	Probe(dev);
}

/* Print the positions and triangles of an indexed triangle-list draw whose vertex shader is in "dumpvs". */
static void DumpIndexed(D3DPRIMITIVETYPE t, UINT minIdx, UINT nv, UINT start, UINT count)
{
	int i, want = 0;
	D3DINDEXBUFFER_DESC id;
	BYTE *ib = NULL, *vb = NULL;
	UINT k;

	for (i = 0; i < g_dumpVsCount; i++) {
		if (g_dumpVs[i] == g_vs) {
			want = 1;
		}
	}
	if (g_dumpNv && nv != (UINT)g_dumpNv) {
		want = 0;
	}
	if (!want || t != D3DPT_TRIANGLELIST || !g_ib || !g_vb || g_vbStride < 12) {
		return;
	}
	IDirect3DIndexBuffer8_GetDesc(g_ib, &id);
	/* write-only (dynamic) buffers refuse READONLY; a plain lock still maps the current contents */
	if (FAILED(IDirect3DIndexBuffer8_Lock(g_ib, 0, 0, &ib, D3DLOCK_READONLY)) &&
		FAILED(IDirect3DIndexBuffer8_Lock(g_ib, 0, 0, &ib, D3DLOCK_NOOVERWRITE))) {
		fprintf(g_log, "  (index buffer lock failed)\n");
		return;
	}
	if (FAILED(IDirect3DVertexBuffer8_Lock(g_vb, 0, 0, &vb, D3DLOCK_READONLY)) &&
		FAILED(IDirect3DVertexBuffer8_Lock(g_vb, 0, 0, &vb, D3DLOCK_NOOVERWRITE))) {
		fprintf(g_log, "  (vertex buffer lock failed)\n");
		IDirect3DIndexBuffer8_Unlock(g_ib);
		return;
	}
	for (k = 0; k < nv; k++) {
		const float *v = (const float *)(vb + (g_ibBase + minIdx + k) * g_vbStride);
		UINT f;
		/* position first; then every further dword of the vertex as a float (normal, uv) */
		fprintf(g_log, "  V %u %.9g %.9g %.9g", minIdx + k, v[0], v[1], v[2]);
		for (f = 3; f < g_vbStride / 4; f++) {
			fprintf(g_log, " %.6g", v[f]);
		}
		fprintf(g_log, "\n");
	}
	for (k = 0; k < count; k++) {
		UINT a, b, c, n = start + k * 3;
		if (id.Format == D3DFMT_INDEX32) {
			a = ((DWORD *)ib)[n]; b = ((DWORD *)ib)[n + 1]; c = ((DWORD *)ib)[n + 2];
		}
		else {
			a = ((WORD *)ib)[n]; b = ((WORD *)ib)[n + 1]; c = ((WORD *)ib)[n + 2];
		}
		fprintf(g_log, "  I %u %u %u\n",a, b, c);
	}
	IDirect3DVertexBuffer8_Unlock(g_vb);
	IDirect3DIndexBuffer8_Unlock(g_ib);
}

/* ---- hooks ------------------------------------------------------------ */
static HRESULT STDMETHODCALLTYPE H_SetRenderState(IDirect3DDevice8 *d, D3DRENDERSTATETYPE s, DWORD v)
{
	if ((unsigned)s < MAX_RS) {
		g_rs[s] = v;
		g_rsSet[s] = 1;
	}
	if (g_log) {
		fprintf(g_log, "RS %d %lu 0x%08lx\n", (int)s, v, v);
	}
	return o_SetRenderState(d, s, v);
}

static HRESULT STDMETHODCALLTYPE H_SetTextureStageState(IDirect3DDevice8 *d, DWORD st, D3DTEXTURESTAGESTATETYPE t, DWORD v)
{
	if (st < MAX_STAGES && (unsigned)t < MAX_TSS) {
		g_tss[st][t] = v;
		g_tssSet[st][t] = 1;
	}
	if (g_log) {
		fprintf(g_log, "TSS %lu %d %lu 0x%08lx\n", st, (int)t, v, v);
	}
	return o_SetTextureStageState(d, st, t, v);
}

static HRESULT STDMETHODCALLTYPE H_SetTexture(IDirect3DDevice8 *d, DWORD st, IDirect3DBaseTexture8 *t)
{
	if (st < MAX_STAGES) {
		g_tex[st] = t;
	}
	if (g_log) {
		char tb[160];
		DescribeTexture(tb, t);
		fprintf(g_log, "TEX %lu %s\n", st, tb);
	}
	return o_SetTexture(d, st, t);
}

static HRESULT STDMETHODCALLTYPE H_SetTransform(IDirect3DDevice8 *d, D3DTRANSFORMSTATETYPE s, CONST D3DMATRIX *m)
{
	if ((unsigned)s < 260 && m) {
		g_xf[s] = *m;
		g_xfSet[s] = 1;
	}
	if (g_log && m) {
		LogMatrix("XF", s, m);
	}
	return o_SetTransform(d, s, m);
}

static HRESULT STDMETHODCALLTYPE H_SetViewport(IDirect3DDevice8 *d, CONST D3DVIEWPORT8 *v)
{
	if (v) {
		g_vp = *v;
		if (g_log) {
			fprintf(g_log, "VP %lu %lu %lu %lu %g %g\n", v->X, v->Y, v->Width, v->Height, v->MinZ, v->MaxZ);
		}
	}
	return o_SetViewport(d, v);
}

static HRESULT STDMETHODCALLTYPE H_SetStreamSource(IDirect3DDevice8 *d, UINT n, IDirect3DVertexBuffer8 *vb, UINT stride)
{
	if (n == 0) {
		g_vb = vb;
		g_vbStride = stride;
	}
	if (g_log) {
		fprintf(g_log, "SS %u %p stride=%u\n", n, vb, stride);
	}
	return o_SetStreamSource(d, n, vb, stride);
}

static HRESULT STDMETHODCALLTYPE H_SetIndices(IDirect3DDevice8 *d, IDirect3DIndexBuffer8 *ib, UINT base)
{
	g_ib = ib;
	g_ibBase = base;
	if (g_log) {
		fprintf(g_log, "IB %p base=%u\n", ib, base);
		if (g_dumpIb && ib) {
			D3DINDEXBUFFER_DESC id;
			BYTE *p = NULL;
			UINT k;
			IDirect3DIndexBuffer8_GetDesc(ib, &id);
			if (SUCCEEDED(IDirect3DIndexBuffer8_Lock(ib, 0, 0, &p, D3DLOCK_READONLY)) ||
				SUCCEEDED(IDirect3DIndexBuffer8_Lock(ib, 0, 0, &p, D3DLOCK_NOOVERWRITE))) {
				fprintf(g_log, "  IBDATA size=%u usage=0x%lx pool=%d:", id.Size, id.Usage, (int)id.Pool);
				for (k = 0; k < 24 && k * 2 < id.Size; k++) {
					fprintf(g_log, " %u", ((WORD *)p)[k]);
				}
				fprintf(g_log, "\n");
				IDirect3DIndexBuffer8_Unlock(ib);
			}
		}
	}
	return o_SetIndices(d, ib, base);
}

static HRESULT STDMETHODCALLTYPE H_SetVertexShader(IDirect3DDevice8 *d, DWORD h)
{
	g_vs = h;
	if (g_log) {
		fprintf(g_log, "VS 0x%lx\n", h);
	}
	return o_SetVertexShader(d, h);
}

static HRESULT STDMETHODCALLTYPE H_SetMaterial(IDirect3DDevice8 *d, CONST D3DMATERIAL8 *m)
{
	if (m) {
		g_mat = *m;
		if (g_log) {
			fprintf(g_log, "MAT d(%g %g %g %g) a(%g %g %g %g) e(%g %g %g %g)\n", m->Diffuse.r, m->Diffuse.g,
					m->Diffuse.b, m->Diffuse.a, m->Ambient.r, m->Ambient.g, m->Ambient.b, m->Ambient.a,
					m->Emissive.r, m->Emissive.g, m->Emissive.b, m->Emissive.a);
		}
	}
	return o_SetMaterial(d, m);
}

static HRESULT STDMETHODCALLTYPE H_SetLight(IDirect3DDevice8 *d, DWORD i, CONST D3DLIGHT8 *l)
{
	if (g_log && l) {
		fprintf(g_log, "LIGHT %lu type=%d d(%g %g %g) dir(%g %g %g) pos(%g %g %g)\n", i, (int)l->Type, l->Diffuse.r,
				l->Diffuse.g, l->Diffuse.b, l->Direction.x, l->Direction.y, l->Direction.z, l->Position.x,
				l->Position.y, l->Position.z);
	}
	return o_SetLight(d, i, l);
}

static HRESULT STDMETHODCALLTYPE H_LightEnable(IDirect3DDevice8 *d, DWORD i, BOOL on)
{
	if (g_log) {
		fprintf(g_log, "LIGHTON %lu %d\n", i, on);
	}
	return o_LightEnable(d, i, on);
}

static HRESULT STDMETHODCALLTYPE H_DrawPrimitive(IDirect3DDevice8 *d, D3DPRIMITIVETYPE t, UINT start, UINT count)
{
	HRESULT hr = o_DrawPrimitive(d, t, start, count);
	if (g_log) {
		fprintf(g_log, "DRAW %d DP type=%d start=%u prims=%u\n", g_drawIndex, (int)t, start, count);
		AfterDraw(d);
	}
	return hr;
}

static HRESULT STDMETHODCALLTYPE H_DrawIndexedPrimitive(IDirect3DDevice8 *d, D3DPRIMITIVETYPE t, UINT minIdx, UINT nv, UINT start, UINT count)
{
	HRESULT hr = o_DrawIndexedPrimitive(d, t, minIdx, nv, start, count);
	if (g_log) {
		fprintf(g_log, "DRAW %d DIP type=%d min=%u verts=%u start=%u prims=%u\n", g_drawIndex, (int)t, minIdx, nv, start, count);
		DumpIndexed(t, minIdx, nv, start, count);
		AfterDraw(d);
	}
	return hr;
}

static HRESULT STDMETHODCALLTYPE H_DrawPrimitiveUP(IDirect3DDevice8 *d, D3DPRIMITIVETYPE t, UINT count, CONST void *data, UINT stride)
{
	HRESULT hr = o_DrawPrimitiveUP(d, t, count, data, stride);
	if (g_log) {
		fprintf(g_log, "DRAW %d DPUP type=%d prims=%u stride=%u\n", g_drawIndex, (int)t, count, stride);
		if (data && stride >= 12) {
			const float *v = (const float *)data;
			fprintf(g_log, "  v0 (%g %g %g)\n", v[0], v[1], v[2]);
		}
		AfterDraw(d);
	}
	return hr;
}

static HRESULT STDMETHODCALLTYPE H_DrawIndexedPrimitiveUP(IDirect3DDevice8 *d, D3DPRIMITIVETYPE t, UINT minIdx, UINT nv, UINT count,
														  CONST void *idx, D3DFORMAT ifmt, CONST void *data, UINT stride)
{
	HRESULT hr = o_DrawIndexedPrimitiveUP(d, t, minIdx, nv, count, idx, ifmt, data, stride);
	if (g_log) {
		fprintf(g_log, "DRAW %d DIPUP type=%d min=%u verts=%u prims=%u stride=%u\n", g_drawIndex, (int)t, minIdx, nv, count, stride);
		AfterDraw(d);
	}
	return hr;
}

static HRESULT STDMETHODCALLTYPE H_Clear(IDirect3DDevice8 *d, DWORD n, CONST D3DRECT *r, DWORD flags, D3DCOLOR c, float z, DWORD s)
{
	if (g_log) {
		fprintf(g_log, "CLEAR rects=%lu flags=0x%lx color=%08lx z=%g stencil=%lu\n", n, flags, c, z, s);
	}
	return o_Clear(d, n, r, flags, c, z, s);
}

static HRESULT STDMETHODCALLTYPE H_BeginScene(IDirect3DDevice8 *d)
{
	if (g_log) {
		fprintf(g_log, "BEGINSCENE\n");
	}
	return o_BeginScene(d);
}

static HRESULT STDMETHODCALLTYPE H_EndScene(IDirect3DDevice8 *d)
{
	if (g_log) {
		fprintf(g_log, "ENDSCENE\n");
	}
	return o_EndScene(d);
}

static HRESULT STDMETHODCALLTYPE H_SetRenderTarget(IDirect3DDevice8 *d, IDirect3DSurface8 *rt, IDirect3DSurface8 *ds)
{
	if (g_log) {
		fprintf(g_log, "RT %p ds=%p\n", rt, ds);
	}
	return o_SetRenderTarget(d, rt, ds);
}

static HRESULT STDMETHODCALLTYPE H_CreateTexture(IDirect3DDevice8 *d, UINT w, UINT h, UINT lv, DWORD usage, D3DFORMAT fmt, D3DPOOL pool, IDirect3DTexture8 **out)
{
	HRESULT hr = o_CreateTexture(d, w, h, lv, usage, fmt, pool, out);
	int serial = ++g_texSerial;
	if (SUCCEEDED(hr) && out && *out) {
		TexRec *r = FindTex(*out);
		if (!r && g_texrecCount < MAX_TEXREC) {
			r = &g_texrec[g_texrecCount++];
		}
		if (r) {
			r->ptr = *out;
			r->serial = serial;
			r->w = w;
			r->h = h;
			r->levels = lv;
			r->fmt = fmt;
			r->usage = usage;
			r->pool = pool;
		}
	}
	if (g_log) {
		fprintf(g_log, "CREATETEX #%d %ux%u lv=%u fmt=%d -> %p\n", serial, w, h, lv, (int)fmt, out ? *out : NULL);
	}
	return hr;
}

static void StartCapture(IDirect3DDevice8 *d)
{
	char path[MAX_PATH];
	int i;
	sprintf(path, "%sframe-%lu-%02d.txt", g_outDir, GetCurrentProcessId(), g_captureCount);
	g_log = fopen(path, "w");
	if (!g_log) {
		return;
	}
	fprintf(g_log, "# d3dlog capture %d at %.2f s\n", g_captureCount, ProcessSeconds());
	g_drawIndex = 0;
	for (i = 0; i < 16; i++) {
		g_probeLast[i] = 0xffffffff;
	}
	DumpState();
	(void)d;
}

static HRESULT STDMETHODCALLTYPE H_Present(IDirect3DDevice8 *d, CONST RECT *a, CONST RECT *b, HWND w, CONST RGNDATA *r)
{
	HRESULT hr;
	char path[MAX_PATH];

	if (g_log) {
		sprintf(path, "%sframe-%lu-%02d.bmp", g_outDir, GetCurrentProcessId(), g_captureCount);
		WriteBmp(path, d);
		fprintf(g_log, "PRESENT draws=%d\n", g_drawIndex);
		fclose(g_log);
		g_log = NULL;
		g_captureCount++;
	}
	hr = o_Present(d, a, b, w, r);

	if (g_captureCount < g_maxCaptures) {
		double now = ProcessSeconds();
		sprintf(path, "%scapture.now", g_outDir);
		if (GetFileAttributesA(path) != (DWORD)-1) {
			DeleteFileA(path);
			g_pending = 1;
		}
		while (g_atNext < g_atCount && now >= g_atTimes[g_atNext]) {
			g_atNext++;
			g_pending = 1;
		}
		if (g_pending) {
			g_pending = 0;
			StartCapture(d);
		}
	}
	return hr;
}

static void Patch(void **slot, void *hook, void **orig)
{
	DWORD old;
	if (*slot == hook) {
		return;
	}
	VirtualProtect(slot, sizeof(void *), PAGE_EXECUTE_READWRITE, &old);
	*orig = *slot;
	*slot = hook;
	VirtualProtect(slot, sizeof(void *), old, &old);
}

#define HOOK(vt, name) Patch((void **)&(vt)->name, (void *)H_##name, (void **)&o_##name)

static HRESULT STDMETHODCALLTYPE H_CreateDevice(IDirect3D8 *self, UINT ad, D3DDEVTYPE type, HWND w, DWORD flags,
												D3DPRESENT_PARAMETERS *pp, IDirect3DDevice8 **out)
{
	HRESULT hr = o_CreateDevice(self, ad, type, w, flags, pp, out);
	char path[MAX_PATH];
	FILE *f;
	sprintf(path, "%sdevice-%lu.txt", g_outDir, GetCurrentProcessId());
	f = fopen(path, "a");
	if (f) {
		fprintf(f, "CreateDevice hr=%08lx type=%d flags=0x%lx bb=%ux%u fmt=%d count=%u swap=%d windowed=%d autodepth=%d dsfmt=%d\n",
				hr, (int)type, flags, pp->BackBufferWidth, pp->BackBufferHeight, (int)pp->BackBufferFormat,
				pp->BackBufferCount, (int)pp->SwapEffect, pp->Windowed, pp->EnableAutoDepthStencil,
				(int)pp->AutoDepthStencilFormat);
		fclose(f);
	}
	if (SUCCEEDED(hr) && out && *out) {
		IDirect3DDevice8Vtbl *vt = (IDirect3DDevice8Vtbl *)(*out)->lpVtbl;
		HOOK(vt, SetRenderState);
		HOOK(vt, SetTextureStageState);
		HOOK(vt, SetTexture);
		HOOK(vt, SetTransform);
		HOOK(vt, SetViewport);
		HOOK(vt, SetStreamSource);
		HOOK(vt, SetIndices);
		HOOK(vt, SetVertexShader);
		HOOK(vt, SetMaterial);
		HOOK(vt, SetLight);
		HOOK(vt, LightEnable);
		HOOK(vt, DrawPrimitive);
		HOOK(vt, DrawIndexedPrimitive);
		HOOK(vt, DrawPrimitiveUP);
		HOOK(vt, DrawIndexedPrimitiveUP);
		HOOK(vt, Clear);
		HOOK(vt, BeginScene);
		HOOK(vt, EndScene);
		HOOK(vt, Present);
		HOOK(vt, CreateTexture);
		HOOK(vt, SetRenderTarget);
	}
	return hr;
}

IDirect3D8 *WINAPI Direct3DCreate8(UINT sdk)
{
	IDirect3D8 *d3d;
	if (!g_real) {
		char path[MAX_PATH];
		GetSystemDirectoryA(path, sizeof(path));
		strcat(path, "\\d3d8.dll");
		g_real = LoadLibraryA(path);
		if (!g_real) {
			return NULL;
		}
		g_realCreate = (Direct3DCreate8Fn)GetProcAddress(g_real, "Direct3DCreate8");
		LoadConfig();
		g_startTick = GetTickCount();
	}
	if (!g_realCreate) {
		return NULL;
	}
	d3d = g_realCreate(sdk);
	if (d3d) {
		IDirect3D8Vtbl *vt = (IDirect3D8Vtbl *)d3d->lpVtbl;
		HOOK(vt, CreateDevice);
	}
	return d3d;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
	(void)r;
	if (reason == DLL_PROCESS_ATTACH) {
		g_self = (HMODULE)h;
	}
	if (reason == DLL_PROCESS_DETACH && g_log) {
		fclose(g_log);
		g_log = NULL;
	}
	return TRUE;
}
