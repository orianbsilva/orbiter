// Copyright (c) Orbiter contributors
// Licensed under the MIT License
//
// Plain-data subset of the Direct3D 7 headers (d3d.h / d3dtypes.h / ddraw.h).
// The Orbiter core still stores vertices, matrices and materials in these
// layouts and passes them to graphics clients, so the binary layouts match
// the originals. No Direct3D interfaces are provided.
#ifndef ORBITER_COMPAT_D3D_H
#define ORBITER_COMPAT_D3D_H

#include "windows.h"

typedef float D3DVALUE, *LPD3DVALUE;
typedef DWORD D3DCOLOR, *LPD3DCOLOR;

#define D3DVAL(val) ((float)(val))
#define D3DRGB(r, g, b) \
	(0xff000000L | (((long)((r) * 255)) << 16) | (((long)((g) * 255)) << 8) | (long)((b) * 255))
#define D3DRGBA(r, g, b, a) \
	((((long)((a) * 255)) << 24) | (((long)((r) * 255)) << 16) | (((long)((g) * 255)) << 8) | (long)((b) * 255))
#define RGBA_MAKE(r, g, b, a) ((D3DCOLOR)(((a) << 24) | ((r) << 16) | ((g) << 8) | (b)))
#define RGB_MAKE(r, g, b)     ((D3DCOLOR)(((r) << 16) | ((g) << 8) | (b)))
#define RGBA_GETALPHA(rgb) ((rgb) >> 24)
#define RGBA_GETRED(rgb)   (((rgb) >> 16) & 0xff)
#define RGBA_GETGREEN(rgb) (((rgb) >> 8) & 0xff)
#define RGBA_GETBLUE(rgb)  ((rgb) & 0xff)

typedef struct _D3DVECTOR {
	union { D3DVALUE x; D3DVALUE dvX; };
	union { D3DVALUE y; D3DVALUE dvY; };
	union { D3DVALUE z; D3DVALUE dvZ; };
	_D3DVECTOR() = default;
	_D3DVECTOR(D3DVALUE _x, D3DVALUE _y, D3DVALUE _z) : x(_x), y(_y), z(_z) {}
} D3DVECTOR, *LPD3DVECTOR;

inline D3DVECTOR operator+(const D3DVECTOR &a, const D3DVECTOR &b) { return D3DVECTOR(a.x + b.x, a.y + b.y, a.z + b.z); }
inline D3DVECTOR operator-(const D3DVECTOR &a, const D3DVECTOR &b) { return D3DVECTOR(a.x - b.x, a.y - b.y, a.z - b.z); }
inline D3DVECTOR operator-(const D3DVECTOR &a) { return D3DVECTOR(-a.x, -a.y, -a.z); }
inline D3DVECTOR operator*(const D3DVECTOR &a, D3DVALUE s) { return D3DVECTOR(a.x * s, a.y * s, a.z * s); }
inline D3DVECTOR operator*(D3DVALUE s, const D3DVECTOR &a) { return D3DVECTOR(a.x * s, a.y * s, a.z * s); }
inline D3DVECTOR operator/(const D3DVECTOR &a, D3DVALUE s) { return D3DVECTOR(a.x / s, a.y / s, a.z / s); }
inline D3DVECTOR &operator+=(D3DVECTOR &a, const D3DVECTOR &b) { a.x += b.x; a.y += b.y; a.z += b.z; return a; }
inline D3DVECTOR &operator-=(D3DVECTOR &a, const D3DVECTOR &b) { a.x -= b.x; a.y -= b.y; a.z -= b.z; return a; }
inline D3DVECTOR &operator*=(D3DVECTOR &a, D3DVALUE s) { a.x *= s; a.y *= s; a.z *= s; return a; }
inline D3DVECTOR &operator/=(D3DVECTOR &a, D3DVALUE s) { a.x /= s; a.y /= s; a.z /= s; return a; }
inline D3DVALUE DotProduct(const D3DVECTOR &a, const D3DVECTOR &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline D3DVECTOR CrossProduct(const D3DVECTOR &a, const D3DVECTOR &b)
{ return D3DVECTOR(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
inline D3DVALUE SquareMagnitude(const D3DVECTOR &v) { return v.x * v.x + v.y * v.y + v.z * v.z; }
inline D3DVALUE Magnitude(const D3DVECTOR &v) { return (D3DVALUE)sqrt(SquareMagnitude(v)); }
inline D3DVECTOR Normalize(const D3DVECTOR &v) { return v / Magnitude(v); }

typedef struct _D3DMATRIX {
	union {
		struct {
			D3DVALUE _11, _12, _13, _14;
			D3DVALUE _21, _22, _23, _24;
			D3DVALUE _31, _32, _33, _34;
			D3DVALUE _41, _42, _43, _44;
		};
		D3DVALUE m[4][4];
	};
	_D3DMATRIX() = default;
	_D3DMATRIX(D3DVALUE m00, D3DVALUE m01, D3DVALUE m02, D3DVALUE m03,
	           D3DVALUE m10, D3DVALUE m11, D3DVALUE m12, D3DVALUE m13,
	           D3DVALUE m20, D3DVALUE m21, D3DVALUE m22, D3DVALUE m23,
	           D3DVALUE m30, D3DVALUE m31, D3DVALUE m32, D3DVALUE m33)
		: _11(m00), _12(m01), _13(m02), _14(m03), _21(m10), _22(m11), _23(m12), _24(m13),
		  _31(m20), _32(m21), _33(m22), _34(m23), _41(m30), _42(m31), _43(m32), _44(m33) {}
	D3DVALUE &operator()(int r, int c) { return m[r][c]; }
	const D3DVALUE &operator()(int r, int c) const { return m[r][c]; }
} D3DMATRIX, *LPD3DMATRIX;

typedef struct _D3DCOLORVALUE {
	union { D3DVALUE r; D3DVALUE dvR; };
	union { D3DVALUE g; D3DVALUE dvG; };
	union { D3DVALUE b; D3DVALUE dvB; };
	union { D3DVALUE a; D3DVALUE dvA; };
} D3DCOLORVALUE, *LPD3DCOLORVALUE;

typedef struct _D3DRECT {
	union { LONG x1; LONG lX1; };
	union { LONG y1; LONG lY1; };
	union { LONG x2; LONG lX2; };
	union { LONG y2; LONG lY2; };
} D3DRECT, *LPD3DRECT;

typedef struct _D3DMATERIAL7 {
	union { D3DCOLORVALUE diffuse;  D3DCOLORVALUE dcvDiffuse; };
	union { D3DCOLORVALUE ambient;  D3DCOLORVALUE dcvAmbient; };
	union { D3DCOLORVALUE specular; D3DCOLORVALUE dcvSpecular; };
	union { D3DCOLORVALUE emissive; D3DCOLORVALUE dcvEmissive; };
	union { D3DVALUE power; D3DVALUE dvPower; };
} D3DMATERIAL7, *LPD3DMATERIAL7;

typedef struct _D3DVERTEX {
	union { D3DVALUE x; D3DVALUE dvX; };
	union { D3DVALUE y; D3DVALUE dvY; };
	union { D3DVALUE z; D3DVALUE dvZ; };
	union { D3DVALUE nx; D3DVALUE dvNX; };
	union { D3DVALUE ny; D3DVALUE dvNY; };
	union { D3DVALUE nz; D3DVALUE dvNZ; };
	union { D3DVALUE tu; D3DVALUE dvTU; };
	union { D3DVALUE tv; D3DVALUE dvTV; };
	_D3DVERTEX() = default;
	_D3DVERTEX(const D3DVECTOR &v, const D3DVECTOR &n, D3DVALUE _tu, D3DVALUE _tv)
		: x(v.x), y(v.y), z(v.z), nx(n.x), ny(n.y), nz(n.z), tu(_tu), tv(_tv) {}
} D3DVERTEX, *LPD3DVERTEX;

typedef struct _D3DLVERTEX {
	union { D3DVALUE x; D3DVALUE dvX; };
	union { D3DVALUE y; D3DVALUE dvY; };
	union { D3DVALUE z; D3DVALUE dvZ; };
	DWORD dwReserved;
	union { D3DCOLOR color; D3DCOLOR dcColor; };
	union { D3DCOLOR specular; D3DCOLOR dcSpecular; };
	union { D3DVALUE tu; D3DVALUE dvTU; };
	union { D3DVALUE tv; D3DVALUE dvTV; };
} D3DLVERTEX, *LPD3DLVERTEX;

typedef struct _D3DTLVERTEX {
	union { D3DVALUE sx; D3DVALUE dvSX; };
	union { D3DVALUE sy; D3DVALUE dvSY; };
	union { D3DVALUE sz; D3DVALUE dvSZ; };
	union { D3DVALUE rhw; D3DVALUE dvRHW; };
	union { D3DCOLOR color; D3DCOLOR dcColor; };
	union { D3DCOLOR specular; D3DCOLOR dcSpecular; };
	union { D3DVALUE tu; D3DVALUE dvTU; };
	union { D3DVALUE tv; D3DVALUE dvTV; };
} D3DTLVERTEX, *LPD3DTLVERTEX;

typedef enum _D3DLIGHTTYPE {
	D3DLIGHT_POINT = 1, D3DLIGHT_SPOT = 2, D3DLIGHT_DIRECTIONAL = 3, D3DLIGHT_FORCE_DWORD = 0x7fffffff
} D3DLIGHTTYPE;

typedef struct _D3DLIGHT7 {
	D3DLIGHTTYPE  dltType;
	D3DCOLORVALUE dcvDiffuse, dcvSpecular, dcvAmbient;
	D3DVECTOR     dvPosition, dvDirection;
	D3DVALUE      dvRange, dvFalloff, dvAttenuation0, dvAttenuation1, dvAttenuation2, dvTheta, dvPhi;
} D3DLIGHT7, *LPD3DLIGHT7;

typedef struct _D3DVIEWPORT7 {
	DWORD dwX, dwY, dwWidth, dwHeight;
	D3DVALUE dvMinZ, dvMaxZ;
} D3DVIEWPORT7, *LPD3DVIEWPORT7;

// Flexible vertex format flags
#define D3DFVF_XYZ       0x002
#define D3DFVF_XYZRHW    0x004
#define D3DFVF_NORMAL    0x010
#define D3DFVF_DIFFUSE   0x040
#define D3DFVF_SPECULAR  0x080
#define D3DFVF_TEX0      0x000
#define D3DFVF_TEX1      0x100
#define D3DFVF_TEX2      0x200
#define D3DFVF_TEX3      0x300
#define D3DFVF_TEX4      0x400
#define D3DFVF_VERTEX    (D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1)
#define D3DFVF_LVERTEX   (D3DFVF_XYZ | 0x020 | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1)
#define D3DFVF_TLVERTEX  (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1)
#define D3DFVF_TEXCOORDSIZE1(i) (3 << ((i) * 2 + 16))
#define D3DFVF_TEXCOORDSIZE2(i) (0)
#define D3DFVF_TEXCOORDSIZE3(i) (1 << ((i) * 2 + 16))
#define D3DFVF_TEXCOORDSIZE4(i) (2 << ((i) * 2 + 16))

#define D3D_OK    S_OK
#define DD_OK     S_OK
#define D3DMAXNUMVERTICES ((1 << 16) - 1)

// --- DirectDraw plain data ---------------------------------------------
typedef struct _DDCOLORKEY { DWORD dwColorSpaceLowValue, dwColorSpaceHighValue; } DDCOLORKEY, *LPDDCOLORKEY;
typedef struct _DDSCAPS2 { DWORD dwCaps, dwCaps2, dwCaps3, dwCaps4; } DDSCAPS2, *LPDDSCAPS2;
typedef struct _DDPIXELFORMAT {
	DWORD dwSize, dwFlags, dwFourCC;
	union { DWORD dwRGBBitCount, dwYUVBitCount, dwZBufferBitDepth, dwAlphaBitDepth, dwLuminanceBitCount, dwBumpBitCount; };
	union { DWORD dwRBitMask, dwYBitMask, dwStencilBitDepth, dwLuminanceBitMask, dwBumpDuBitMask; };
	union { DWORD dwGBitMask, dwUBitMask, dwZBitMask, dwBumpDvBitMask; };
	union { DWORD dwBBitMask, dwVBitMask, dwStencilBitMask, dwBumpLuminanceBitMask; };
	union { DWORD dwRGBAlphaBitMask, dwYUVAlphaBitMask, dwLuminanceAlphaBitMask, dwRGBZBitMask, dwYUVZBitMask; };
} DDPIXELFORMAT, *LPDDPIXELFORMAT;
// Layout as stored in .dds files (124 bytes): pointers are 32 bit there.
typedef struct _DDSURFACEDESC2 {
	DWORD dwSize, dwFlags, dwHeight, dwWidth;
	union { LONG lPitch; DWORD dwLinearSize; };
	DWORD dwBackBufferCount;
	union { DWORD dwMipMapCount, dwRefreshRate; };
	DWORD dwAlphaBitDepth, dwReserved;
	DWORD lpSurface32;
	DDCOLORKEY ddckCKDestOverlay, ddckCKDestBlt, ddckCKSrcOverlay, ddckCKSrcBlt;
	DDPIXELFORMAT ddpfPixelFormat;
	DDSCAPS2 ddsCaps;
	DWORD dwTextureStage;
} DDSURFACEDESC2, *LPDDSURFACEDESC2;
typedef struct _DDBLTFX { DWORD dwSize, dwDDFX, dwROP, dwDDROP, dwRotationAngle; union { DWORD dwFillColor, dwFillDepth; }; DDCOLORKEY ddckDestColorkey, ddckSrcColorkey; } DDBLTFX, *LPDDBLTFX;
typedef struct _DDCAPS { DWORD dwSize, dwCaps, dwCaps2; } DDCAPS, *LPDDCAPS;
typedef struct _D3DDEVICEDESC7 { DWORD dwDevCaps; DWORD dwMaxTextureWidth, dwMaxTextureHeight; } D3DDEVICEDESC7, *LPD3DDEVICEDESC7;
#define DDCKEY_SRCBLT   0x00000008
#define DDBLT_COLORFILL 0x00000400
#define DDBLT_WAIT      0x01000000
#define DDSD_CAPS        0x00000001
#define DDSD_HEIGHT      0x00000002
#define DDSD_WIDTH       0x00000004
#define DDSD_PIXELFORMAT 0x00001000
#define DDSD_MIPMAPCOUNT 0x00020000
#define DDPF_ALPHAPIXELS 0x00000001
#define DDPF_FOURCC      0x00000004
#define DDPF_RGB         0x00000040

typedef enum _D3DPRIMITIVETYPE {
	D3DPT_POINTLIST = 1, D3DPT_LINELIST = 2, D3DPT_LINESTRIP = 3,
	D3DPT_TRIANGLELIST = 4, D3DPT_TRIANGLESTRIP = 5, D3DPT_TRIANGLEFAN = 6
} D3DPRIMITIVETYPE;
typedef enum _D3DRENDERSTATETYPE {
	D3DRENDERSTATE_ZENABLE = 7, D3DRENDERSTATE_ZWRITEENABLE = 14, D3DRENDERSTATE_ALPHATESTENABLE = 15,
	D3DRENDERSTATE_SRCBLEND = 19, D3DRENDERSTATE_DESTBLEND = 20, D3DRENDERSTATE_CULLMODE = 22,
	D3DRENDERSTATE_ZFUNC = 23, D3DRENDERSTATE_ALPHAREF = 24, D3DRENDERSTATE_ALPHAFUNC = 25,
	D3DRENDERSTATE_DITHERENABLE = 26, D3DRENDERSTATE_ALPHABLENDENABLE = 27, D3DRENDERSTATE_FOGENABLE = 28,
	D3DRENDERSTATE_SPECULARENABLE = 29, D3DRENDERSTATE_FOGCOLOR = 34, D3DRENDERSTATE_ZBIAS = 47,
	D3DRENDERSTATE_TEXTUREFACTOR = 60, D3DRENDERSTATE_LIGHTING = 137, D3DRENDERSTATE_AMBIENT = 139,
	D3DRENDERSTATE_COLORVERTEX = 141, D3DRENDERSTATE_NORMALIZENORMALS = 143
} D3DRENDERSTATETYPE;

// Interfaces. The core is built with NOGRAPHICS and holds null pointers of these
// types; a few legacy render paths still reference their methods, so the methods
// exist but do nothing.
#define ORBITER_D3D7_INERT(name) template <typename... A> HRESULT name(A &&...) { return E_NOTIMPL; }
struct IDirect3D7 { ORBITER_D3D7_INERT(Release) };
struct IDirect3DVertexBuffer7 { ORBITER_D3D7_INERT(Release) ORBITER_D3D7_INERT(Lock) ORBITER_D3D7_INERT(Unlock) ORBITER_D3D7_INERT(Optimize) };
struct IDirectDraw7 { ORBITER_D3D7_INERT(Release) ORBITER_D3D7_INERT(CreateSurface) ORBITER_D3D7_INERT(GetCaps) };
struct IDirectDrawSurface7 {
	ORBITER_D3D7_INERT(Release) ORBITER_D3D7_INERT(AddRef) ORBITER_D3D7_INERT(SetColorKey) ORBITER_D3D7_INERT(Blt)
	ORBITER_D3D7_INERT(BltFast) ORBITER_D3D7_INERT(GetSurfaceDesc) ORBITER_D3D7_INERT(Lock) ORBITER_D3D7_INERT(Unlock)
	ORBITER_D3D7_INERT(GetDC) ORBITER_D3D7_INERT(ReleaseDC) ORBITER_D3D7_INERT(GetPixelFormat)
};
struct IDirect3DDevice7 {
	ORBITER_D3D7_INERT(Release) ORBITER_D3D7_INERT(SetRenderState) ORBITER_D3D7_INERT(GetRenderState)
	ORBITER_D3D7_INERT(DrawPrimitive) ORBITER_D3D7_INERT(DrawIndexedPrimitive) ORBITER_D3D7_INERT(DrawPrimitiveVB)
	ORBITER_D3D7_INERT(DrawIndexedPrimitiveVB) ORBITER_D3D7_INERT(SetTexture) ORBITER_D3D7_INERT(SetMaterial)
	ORBITER_D3D7_INERT(GetMaterial) ORBITER_D3D7_INERT(SetTransform) ORBITER_D3D7_INERT(GetTransform)
	ORBITER_D3D7_INERT(SetTextureStageState) ORBITER_D3D7_INERT(GetTextureStageState) ORBITER_D3D7_INERT(SetLight)
	ORBITER_D3D7_INERT(LightEnable) ORBITER_D3D7_INERT(GetCaps) ORBITER_D3D7_INERT(SetViewport) ORBITER_D3D7_INERT(GetViewport)
	ORBITER_D3D7_INERT(Clear) ORBITER_D3D7_INERT(BeginScene) ORBITER_D3D7_INERT(EndScene)
	ORBITER_D3D7_INERT(ComputeSphereVisibility)
};
struct IDirectDrawClipper { ORBITER_D3D7_INERT(Release) };
struct IDirectDrawGammaControl { ORBITER_D3D7_INERT(Release) };
typedef IDirect3D7 *LPDIRECT3D7;
typedef IDirect3DDevice7 *LPDIRECT3DDEVICE7;
typedef IDirect3DVertexBuffer7 *LPDIRECT3DVERTEXBUFFER7;
typedef IDirectDraw7 *LPDIRECTDRAW7;
typedef IDirectDrawSurface7 *LPDIRECTDRAWSURFACE7;
typedef IDirectDrawClipper *LPDIRECTDRAWCLIPPER;
typedef IDirectDrawGammaControl *LPDIRECTDRAWGAMMACONTROL;


// Legacy D3D7 constants referenced by the mesh code
#ifndef D3DSTATUS_DEFAULT
#define D3DSTATUS_DEFAULT 0x00003FFFu
#define D3DWRAP_U 0x00000001u
#define D3DWRAP_V 0x00000002u
#define D3DRENDERSTATE_WRAP0 ((D3DRENDERSTATETYPE)128)
#endif

#endif // ORBITER_COMPAT_D3D_H
