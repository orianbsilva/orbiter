// ==============================================================
// VkTextMgr.cpp
// GDI-rasterized glyph atlas (VkTextAtlas) and process-wide font cache
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

#define STRICT 1
#include "VkTextMgr.h"
#include "VkSurface.h"
#include "VkLog.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#ifndef _WIN32
#include <map>
#include <fontconfig/fontconfig.h>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include <stb_truetype.h>
#endif

// Build with VKCLIENT_FONT_DEBUG defined (e.g. environment CL=/DVKCLIENT_FONT_DEBUG) to dump every
// atlas to VkFont_<face>_<height>_w<weight>_q<quality>.bmp and verify the GPU upload by readback.

namespace {

constexpr uint32_t kAtlasWidth = 2048;
constexpr uint32_t kAtlasWidthMax = 4096; // Guaranteed minimum of maxImageDimension2D

// Glyph layout identical to D3D9Text::Init so text rasterizes pixel-identically.
// Returns the required atlas height for the given width.
uint32_t LayoutGlyphs(const SIZE (&ext)[256], int maxCharW, int a, int d, uint32_t texW, POINT (&pos)[256])
{
	const int h = a + d;
	int x = 5;
	int y = 5 + h; // baseline
	for (int c = 0; c < 256; ++c) {
		pos[c].x = x;
		pos[c].y = y;
		x += ext[c].cx + 4;
		if (x + maxCharW >= (int)texW) {
			x = 5;
			y += h + 5;
		}
	}
	return (uint32_t)(y + h + 1);
}

#ifdef VKCLIENT_FONT_DEBUG
void DumpCoverageBmp(const char *fname, const std::vector<uint8_t> &cov, uint32_t w, uint32_t h)
{
	FILE *f = std::fopen(fname, "wb");
	if (!f)
		return;
	const uint32_t rowBytes = (w * 3u + 3u) & ~3u;
	BITMAPFILEHEADER bfh{};
	BITMAPINFOHEADER bih{};
	bfh.bfType    = 0x4D42;
	bfh.bfOffBits = sizeof(bfh) + sizeof(bih);
	bfh.bfSize    = bfh.bfOffBits + rowBytes * h;
	bih.biSize     = sizeof(bih);
	bih.biWidth    = (LONG)w;
	bih.biHeight   = -(LONG)h;
	bih.biPlanes   = 1;
	bih.biBitCount = 24;
	std::fwrite(&bfh, sizeof(bfh), 1, f);
	std::fwrite(&bih, sizeof(bih), 1, f);
	std::vector<uint8_t> row(rowBytes, 0);
	for (uint32_t y = 0; y < h; ++y) {
		for (uint32_t x = 0; x < w; ++x)
			row[x * 3 + 0] = row[x * 3 + 1] = row[x * 3 + 2] = cov[(size_t)y * w + x];
		std::fwrite(row.data(), 1, rowBytes, f);
	}
	std::fclose(f);
}
#endif

#ifndef _WIN32
// Unicode code points of Windows-1252 0x80..0x9F (0 = undefined)
const uint16_t kCp1252High[32] = {
	0x20AC, 0,      0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0,      0x017D, 0,
	0,      0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0,      0x017E, 0x0178
};
inline int Cp1252ToUnicode(int c)
{
	return (c >= 0x80 && c <= 0x9F) ? kCp1252High[c - 0x80] : c;
}
#endif

std::mutex g_cacheMutex;
std::vector<std::pair<VkFontCache::Key, VkTextAtlasPtr>> g_cache;

} // namespace

// ==============================================================
// VkTextAtlas
// ==============================================================

VkTextAtlas::~VkTextAtlas()
{
	// gpuSurf is intentionally not touched here: atlases may outlive the device.
	// VkFontCache::ReleaseGpuResources() frees GPU textures while the device is alive.
}

#ifdef _WIN32
bool VkTextAtlas::Init(HFONT hFont, float space)
{
	if (!hFont) {
		VkLogErr("VkTextAtlas::Init: NULL font");
		return false;
	}

	spacing = space;
	GetObjectA(hFont, sizeof(LOGFONTA), &lf);

	HDC hDC = CreateCompatibleDC(nullptr);
	if (!hDC) {
		VkLogErr("VkTextAtlas::Init: CreateCompatibleDC failed");
		return false;
	}
	HGDIOBJ hOldFont = SelectObject(hDC, hFont);

	if (!GetTextMetricsA(hDC, &tm)) {
		VkLogErr("VkTextAtlas::Init: GetTextMetrics failed (%s)", lf.lfFaceName);
		SelectObject(hDC, hOldFont);
		DeleteDC(hDC);
		return false;
	}

	SIZE ext[256]{};
	for (int c = 0; c < 256; ++c) {
		const char ch = (char)c;
		GetTextExtentPoint32A(hDC, &ch, 1, &ext[c]);
	}

	const int a = tm.tmAscent + 1;
	const int d = tm.tmDescent + 1;
	const int h = a + d;
	POINT pos[256]{};

	texW = kAtlasWidth;
	texH = LayoutGlyphs(ext, tm.tmMaxCharWidth, a, d, texW, pos);
	if (texH > kAtlasWidth) {
		texW = kAtlasWidthMax;
		texH = LayoutGlyphs(ext, tm.tmMaxCharWidth, a, d, texW, pos);
	}

	for (int c = 0; c < 256; ++c) {
		VkGlyph &g = glyphs[c];
		g.sp = (float)ext[c].cx;
		g.w  = (float)(ext[c].cx + 3);
		g.h  = (float)h;
	}

	if (texH > kAtlasWidthMax || tm.tmMaxCharWidth + 5 >= (int)texW) {
		VkLogWarn("Font '%s' height %d is too large for a glyph atlas (metrics only)", lf.lfFaceName, (int)lf.lfHeight);
		texW = texH = 0;
		SelectObject(hDC, hOldFont);
		DeleteDC(hDC);
		return true;
	}

	BITMAPINFO bmi{};
	bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth       = (LONG)texW;
	bmi.bmiHeader.biHeight      = -(LONG)texH;
	bmi.bmiHeader.biPlanes      = 1;
	bmi.bmiHeader.biBitCount    = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	void *bits = nullptr;
	HBITMAP hDib = CreateDIBSection(hDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
	if (!hDib || !bits) {
		VkLogErr("VkTextAtlas::Init: CreateDIBSection %ux%u failed", texW, texH);
		if (hDib) DeleteObject(hDib);
		SelectObject(hDC, hOldFont);
		DeleteDC(hDC);
		texW = texH = 0;
		return false;
	}
	std::memset(bits, 0, (size_t)texW * texH * 4u);
	HGDIOBJ hOldBmp = SelectObject(hDC, hDib);

	SetTextAlign(hDC, TA_BASELINE | TA_LEFT);
	SetTextColor(hDC, RGB(255, 255, 255));
	SetBkColor(hDC, RGB(0, 0, 0));
	SetBkMode(hDC, TRANSPARENT);

	const float tw = 1.0f / (float)texW;
	const float th = 1.0f / (float)texH;
	for (int c = 0; c < 256; ++c) {
		const char ch = (char)c;
		TextOutA(hDC, pos[c].x, pos[c].y, &ch, 1);

		VkGlyph &g = glyphs[c];
		g.tx0 = (float)(pos[c].x - 1) * tw;
		g.tx1 = (float)(pos[c].x - 1 + ext[c].cx + 3) * tw;
		g.ty0 = (float)(pos[c].y - a) * th;
		g.ty1 = (float)(pos[c].y + d) * th;
	}
	GdiFlush();

	// Coverage = max(0.7 R, G): the D3D9 Sketchpad.fx font term, which also tames ClearType fringes.
	const size_t numPx = (size_t)texW * texH;
	coverage.resize(numPx);
	const uint8_t *src = static_cast<const uint8_t *>(bits);
	for (size_t i = 0; i < numPx; ++i) {
		const float r = (float)src[i * 4 + 2];
		const float g = (float)src[i * 4 + 1];
		coverage[i] = (uint8_t)std::min(255.0f, std::max(r * 0.7f, g) + 0.5f);
	}

	SelectObject(hDC, hOldBmp);
	SelectObject(hDC, hOldFont);
	DeleteObject(hDib);
	DeleteDC(hDC);

#ifdef VKCLIENT_FONT_DEBUG
	char dumpName[128];
	std::snprintf(dumpName, sizeof(dumpName), "VkFont_%s_%d_w%d_q%d.bmp",
		lf.lfFaceName, (int)lf.lfHeight, (int)lf.lfWeight, (int)lf.lfQuality);
	DumpCoverageBmp(dumpName, coverage, texW, texH);
#endif
	return true;
}
#else
bool VkTextAtlas::Init(HFONT, float) { return false; } // GDI fonts do not exist here; see Init(const Key &)
#endif // _WIN32

#ifndef _WIN32
// ==============================================================
// Non-Windows rasterizer: the font file is located with fontconfig and
// rasterized with stb_truetype. Layout, metrics and atlas format are the
// same as in the GDI path, so everything downstream is shared.
// ==============================================================
namespace {
struct FontFile {
	std::vector<uint8_t> data;
	stbtt_fontinfo info{};
	bool ok = false;
};
std::map<std::string, std::unique_ptr<FontFile>> g_fontFiles; // guarded by g_cacheMutex

// Returns the font file best matching the requested face and style.
FontFile *FindFontFile(const VkFontCache::Key &key)
{
	std::string path;
	int index = 0;
	if (FcPattern *pat = FcPatternCreate()) {
		FcPatternAddString(pat, FC_FAMILY, reinterpret_cast<const FcChar8 *>(key.face.c_str()));
		FcPatternAddInteger(pat, FC_WEIGHT, key.weight >= 600 ? FC_WEIGHT_BOLD : FC_WEIGHT_REGULAR);
		FcPatternAddInteger(pat, FC_SLANT, key.italic ? FC_SLANT_ITALIC : FC_SLANT_ROMAN);
		FcPatternAddBool(pat, FC_SCALABLE, FcTrue);
		FcConfigSubstitute(nullptr, pat, FcMatchPattern);
		FcDefaultSubstitute(pat);
		FcResult res = FcResultNoMatch;
		if (FcPattern *match = FcFontMatch(nullptr, pat, &res)) {
			FcChar8 *file = nullptr;
			if (FcPatternGetString(match, FC_FILE, 0, &file) == FcResultMatch && file)
				path = reinterpret_cast<const char *>(file);
			FcPatternGetInteger(match, FC_INDEX, 0, &index);
			FcPatternDestroy(match);
		}
		FcPatternDestroy(pat);
	}
	if (path.empty())
		return nullptr;

	const std::string id = path + "#" + std::to_string(index);
	auto it = g_fontFiles.find(id);
	if (it != g_fontFiles.end())
		return it->second->ok ? it->second.get() : nullptr;

	auto ff = std::make_unique<FontFile>();
	if (FILE *f = std::fopen(path.c_str(), "rb")) {
		std::fseek(f, 0, SEEK_END);
		const long len = std::ftell(f);
		std::fseek(f, 0, SEEK_SET);
		if (len > 0) {
			ff->data.resize((size_t)len);
			if (std::fread(ff->data.data(), 1, (size_t)len, f) != (size_t)len)
				ff->data.clear();
		}
		std::fclose(f);
	}
	if (!ff->data.empty()) {
		const int offset = stbtt_GetFontOffsetForIndex(ff->data.data(), index & 0xFFFF);
		ff->ok = offset >= 0 && stbtt_InitFont(&ff->info, ff->data.data(), offset) != 0;
	}
	if (!ff->ok)
		VkLogWarn("Font file '%s' could not be used for face '%s'", path.c_str(), key.face.c_str());
	FontFile *out = ff->ok ? ff.get() : nullptr;
	g_fontFiles.emplace(id, std::move(ff));
	return out;
}
} // namespace

bool VkTextAtlas::Init(const VkFontCache::Key &key)
{
	spacing = key.spacing;
	FontFile *ff = FindFontFile(key);
	if (!ff) {
		VkLogErr("VkTextAtlas::Init: no font file found for '%s'", key.face.c_str());
		return false;
	}
	const stbtt_fontinfo *font = &ff->info;

	// GDI semantics: positive height = cell height (ascent + descent), negative = em height
	const int reqH = key.height != 0 ? key.height : 12;
	const float scale = reqH > 0 ? stbtt_ScaleForPixelHeight(font, (float)reqH)
	                             : stbtt_ScaleForMappingEmToPixels(font, (float)-reqH);
	const float emPx = scale / stbtt_ScaleForMappingEmToPixels(font, 1.0f);
	// A requested average character width stretches the glyphs horizontally
	int xAdv = 0, lsb = 0;
	stbtt_GetCodepointHMetrics(font, 'x', &xAdv, &lsb);
	const float natAve = std::max(1.0f, (float)xAdv * scale);
	const float scaleX = key.width > 0 ? scale * ((float)key.width / natAve) : scale;

	int asc = 0, desc = 0, gap = 0;
	stbtt_GetFontVMetrics(font, &asc, &desc, &gap);

	tm = TEXTMETRICA{};
	tm.tmAscent          = (LONG)std::ceil((float)asc * scale);
	tm.tmDescent         = (LONG)std::ceil((float)-desc * scale);
	tm.tmHeight          = tm.tmAscent + tm.tmDescent;
	tm.tmInternalLeading = std::max<LONG>(0, tm.tmHeight - (LONG)std::lround(emPx));
	tm.tmExternalLeading = (LONG)std::lround((float)gap * scale);
	tm.tmWeight          = key.weight;
	tm.tmItalic          = key.italic ? 1 : 0;
	tm.tmUnderlined      = key.underline ? 1 : 0;
	tm.tmStruckOut       = key.strikeout ? 1 : 0;
	tm.tmFirstChar       = 32;
	tm.tmLastChar        = (BYTE)255;
	tm.tmDefaultChar     = '?';
	tm.tmBreakChar       = ' ';

	lf = LOGFONTA{};
	lf.lfHeight    = key.height;
	lf.lfWidth     = key.width;
	lf.lfWeight    = key.weight;
	lf.lfItalic    = key.italic ? 1 : 0;
	lf.lfUnderline = key.underline ? 1 : 0;
	lf.lfStrikeOut = key.strikeout ? 1 : 0;
	lf.lfQuality   = (BYTE)key.quality;
	std::snprintf(lf.lfFaceName, sizeof(lf.lfFaceName), "%s", key.face.c_str());

	int glyphIdx[256]{};
	SIZE ext[256]{};
	LONG maxW = 1;
	long sumW = 0;
	for (int c = 0; c < 256; ++c) {
		const int cp = Cp1252ToUnicode(c);
		glyphIdx[c] = (c >= 32 && c != 127 && cp) ? stbtt_FindGlyphIndex(font, cp) : 0;
		int adv = 0;
		stbtt_GetGlyphHMetrics(font, glyphIdx[c], &adv, &lsb);
		ext[c].cx = (LONG)std::lround((float)adv * scaleX);
		ext[c].cy = tm.tmHeight;
		maxW = std::max(maxW, ext[c].cx);
		if (c >= 'a' && c <= 'z')
			sumW += ext[c].cx;
	}
	tm.tmMaxCharWidth = maxW;
	tm.tmAveCharWidth = std::max<LONG>(1, (LONG)std::lround((double)sumW / 26.0));

	const int a = tm.tmAscent + 1;
	const int d = tm.tmDescent + 1;
	const int h = a + d;

	POINT pos[256]{};
	texW = kAtlasWidth;
	texH = LayoutGlyphs(ext, tm.tmMaxCharWidth, a, d, texW, pos);
	if (texH > kAtlasWidth) {
		texW = kAtlasWidthMax;
		texH = LayoutGlyphs(ext, tm.tmMaxCharWidth, a, d, texW, pos);
	}

	for (int c = 0; c < 256; ++c) {
		VkGlyph &g = glyphs[c];
		g.sp = (float)ext[c].cx;
		g.w  = (float)(ext[c].cx + 3);
		g.h  = (float)h;
	}

	if (texH > kAtlasWidthMax || tm.tmMaxCharWidth + 5 >= (int)texW) {
		VkLogWarn("Font '%s' height %d is too large for a glyph atlas (metrics only)", lf.lfFaceName, (int)lf.lfHeight);
		texW = texH = 0;
		return true;
	}

	coverage.assign((size_t)texW * texH, 0);
	const float tw = 1.0f / (float)texW;
	const float th = 1.0f / (float)texH;
	std::vector<uint8_t> cell;
	for (int c = 0; c < 256; ++c) {
		VkGlyph &g = glyphs[c];
		g.tx0 = (float)(pos[c].x - 1) * tw;
		g.tx1 = (float)(pos[c].x - 1 + ext[c].cx + 3) * tw;
		g.ty0 = (float)(pos[c].y - a) * th;
		g.ty1 = (float)(pos[c].y + d) * th;

		if (c < 32 || c == 127 || glyphIdx[c] == 0)
			continue;
		int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
		stbtt_GetGlyphBitmapBox(font, glyphIdx[c], scaleX, scale, &x0, &y0, &x1, &y1);
		const int gw = x1 - x0, gh = y1 - y0;

		// Clip to the glyph's atlas cell so neighbours never bleed into each other
		const int cellX0 = pos[c].x - 1, cellX1 = pos[c].x - 1 + ext[c].cx + 3;
		const int cellY0 = pos[c].y - a, cellY1 = pos[c].y + d;
		if (gw > 0 && gh > 0) {
			cell.assign((size_t)gw * gh, 0);
			stbtt_MakeGlyphBitmap(font, cell.data(), gw, gh, gw, scaleX, scale, glyphIdx[c]);
			for (int y = 0; y < gh; ++y) {
				const int ty = pos[c].y + y0 + y;
				if (ty < cellY0 || ty >= cellY1 || ty < 0 || ty >= (int)texH)
					continue;
				for (int x = 0; x < gw; ++x) {
					const int tx = pos[c].x + x0 + x;
					if (tx < cellX0 || tx >= cellX1 || tx < 0 || tx >= (int)texW)
						continue;
					uint8_t &dst = coverage[(size_t)ty * texW + tx];
					dst = std::max(dst, cell[(size_t)y * gw + x]);
				}
			}
		}
		// Underline and strike-out are part of the glyph cell, as with GDI
		auto hline = [&](int ly) {
			if (ly < cellY0 || ly >= cellY1 || ly < 0 || ly >= (int)texH)
				return;
			for (int tx = std::max(0, (int)pos[c].x); tx < pos[c].x + ext[c].cx && tx < (int)texW; ++tx)
				coverage[(size_t)ly * texW + tx] = 255;
		};
		if (key.underline) hline(pos[c].y + 1);
		if (key.strikeout) hline(pos[c].y - (int)tm.tmAscent / 3);
	}

#ifdef VKCLIENT_FONT_DEBUG
	char dumpName[128];
	std::snprintf(dumpName, sizeof(dumpName), "VkFont_%s_%d_w%d_q%d.bmp",
		lf.lfFaceName, (int)lf.lfHeight, (int)lf.lfWeight, (int)lf.lfQuality);
	DumpCoverageBmp(dumpName, coverage, texW, texH);
#endif
	return true;
}
#endif // !_WIN32

float VkTextAtlas::Length(const char *str, int len) const
{
	if (!str)
		return 0.0f;
	const auto *s = reinterpret_cast<const uint8_t *>(str);
	float l = 0.0f;
	for (int i = 0; (i < len || len <= 0) && s[i]; ++i)
		l += glyphs[s[i]].sp + spacing;
	l -= spacing;
	return std::max(0.0f, l);
}

int VkTextAtlas::GetIndex(const char *str, float pos, int len) const
{
	if (!str)
		return 0;
	const auto *s = reinterpret_cast<const uint8_t *>(str);
	float best = 1e6f;
	float l = 0.0f;
	int idx = 0;
	for (int i = 0; i < len || len < 0; ++i) {
		const float del = std::fabs(pos - l);
		if (del < best) {
			best = del;
			idx = i;
		} else {
			break;
		}
		if (s[i] == 0)
			break;
		l += glyphs[s[i]].sp + spacing;
	}
	return idx;
}

VkSurfNative *VkTextAtlas::GetSurface(VkContext &context, VkSwapchain &swap)
{
	if (gpuSurf || coverage.empty())
		return gpuSurf;

	gpuSurf = VkSurfNative::Create(context, swap, texW, texH, OAPISURFACE_TEXTURE | OAPISURFACE_ALPHA);
	if (!gpuSurf) {
		VkLogErr("Glyph atlas texture %ux%u creation failed (%s)", texW, texH, lf.lfFaceName);
		return nullptr;
	}

	std::vector<uint8_t> bgra(coverage.size() * 4u);
	for (size_t i = 0; i < coverage.size(); ++i) {
		bgra[i * 4 + 0] = 255;
		bgra[i * 4 + 1] = 255;
		bgra[i * 4 + 2] = 255;
		bgra[i * 4 + 3] = coverage[i];
	}
	if (!gpuSurf->UploadBgra(bgra.data(), bgra.size())) {
		VkLogErr("Glyph atlas upload failed (%s)", lf.lfFaceName);
		delete gpuSurf;
		gpuSurf = nullptr;
		return nullptr;
	}

	char surfName[96];
	std::snprintf(surfName, sizeof(surfName), "FontAtlas:%s:%d", lf.lfFaceName, (int)lf.lfHeight);
	gpuSurf->SetName(surfName);

#ifdef VKCLIENT_FONT_DEBUG
	std::vector<uint8_t> back;
	uint32_t bw = 0, bh = 0;
	size_t mismatches = 0;
	if (gpuSurf->ReadbackBgra(back, bw, bh) && bw == texW && bh == texH) {
		for (size_t i = 0; i < coverage.size(); ++i)
			if (back[i * 4 + 3] != coverage[i] || back[i * 4 + 2] != 255)
				++mismatches;
		VkLogAlw("[FONTDBG] atlas '%s' %d: GPU readback %ux%u, mismatches=%zu", lf.lfFaceName, (int)lf.lfHeight, bw, bh, mismatches);
	} else {
		VkLogErr("[FONTDBG] atlas '%s' %d: GPU readback failed", lf.lfFaceName, (int)lf.lfHeight);
	}
#endif
	return gpuSurf;
}

void VkTextAtlas::ReleaseGpu()
{
	delete gpuSurf;
	gpuSurf = nullptr;
}

// ==============================================================
// VkFontCache
// ==============================================================

bool VkFontCache::Key::operator==(const Key &o) const
{
	return height == o.height && width == o.width && weight == o.weight &&
		italic == o.italic && underline == o.underline && strikeout == o.strikeout &&
		quality == o.quality && spacing == o.spacing && _stricmp(face.c_str(), o.face.c_str()) == 0;
}

VkTextAtlasPtr VkFontCache::Acquire(const Key &key)
{
	std::lock_guard<std::mutex> lock(g_cacheMutex);
	for (const auto &entry : g_cache)
		if (entry.first == key)
			return entry.second;

#ifdef _WIN32
	HFONT hFont = VkCreateGdiFont(key, 0);
	if (!hFont) {
		VkLogErr("CreateFont failed (%s, %d)", key.face.c_str(), key.height);
		return nullptr;
	}
	auto atlas = std::make_shared<VkTextAtlas>();
	const bool ok = atlas->Init(hFont, key.spacing);
	DeleteObject(hFont);
#else
	auto atlas = std::make_shared<VkTextAtlas>();
	const bool ok = atlas->Init(key);
#endif
	if (!ok)
		return nullptr;

	VkLogInfo("New font atlas '%s' height=%d weight=%d quality=%u -> %ux%u (%u KB)",
		key.face.c_str(), key.height, key.weight, (unsigned)key.quality,
		atlas->TexWidth(), atlas->TexHeight(), atlas->TexWidth() * atlas->TexHeight() * 4u / 1024u);
	g_cache.emplace_back(key, atlas);
	return atlas;
}

void VkFontCache::ReleaseGpuResources()
{
	std::lock_guard<std::mutex> lock(g_cacheMutex);
	for (auto &entry : g_cache)
		entry.second->ReleaseGpu();
}

void VkFontCache::Clear()
{
	std::lock_guard<std::mutex> lock(g_cacheMutex);
	if (!g_cache.empty())
		VkLogInfo("Clearing font cache (%zu atlases)", g_cache.size());
	g_cache.clear();
}

// ==============================================================
// Helpers
// ==============================================================

std::string VkUtf8ToCp1252(const char *utf8, int len)
{
	if (!utf8)
		return {};
	const int n = (len > 0) ? len : (int)std::strlen(utf8);
	if (n <= 0)
		return {};

	bool ascii = true;
	for (int i = 0; i < n && ascii; ++i)
		ascii = (static_cast<uint8_t>(utf8[i]) < 0x80);
	if (ascii)
		return std::string(utf8, (size_t)n);

#ifndef _WIN32
	// Decode UTF-8 by hand; anything that is not valid UTF-8 is taken as a legacy CP-1252 string.
	std::string out;
	out.reserve((size_t)n);
	for (int i = 0; i < n;) {
		const uint8_t b = static_cast<uint8_t>(utf8[i]);
		uint32_t cp = 0;
		int extra = 0;
		if (b < 0x80) { cp = b; }
		else if ((b & 0xE0) == 0xC0) { cp = b & 0x1F; extra = 1; }
		else if ((b & 0xF0) == 0xE0) { cp = b & 0x0F; extra = 2; }
		else if ((b & 0xF8) == 0xF0) { cp = b & 0x07; extra = 3; }
		else return std::string(utf8, (size_t)n);
		if (i + extra >= n)
			return std::string(utf8, (size_t)n);
		for (int k = 1; k <= extra; ++k) {
			const uint8_t cb = static_cast<uint8_t>(utf8[i + k]);
			if ((cb & 0xC0) != 0x80)
				return std::string(utf8, (size_t)n);
			cp = (cp << 6) | (cb & 0x3F);
		}
		i += extra + 1;
		char ch = '?';
		if (cp < 0x80 || (cp >= 0xA0 && cp <= 0xFF)) {
			ch = (char)cp;
		} else {
			for (int k = 0; k < 32; ++k)
				if (kCp1252High[k] == cp) { ch = (char)(0x80 + k); break; }
		}
		out.push_back(ch);
	}
	return out;
#else
	// MB_ERR_INVALID_CHARS fails on non-UTF-8 input: assume a legacy CP-1252 string.
	const int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, n, nullptr, 0);
	if (wlen <= 0)
		return std::string(utf8, (size_t)n);
	std::wstring wide((size_t)wlen, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, utf8, n, wide.data(), wlen);

	const int clen = WideCharToMultiByte(1252, 0, wide.data(), wlen, nullptr, 0, nullptr, nullptr);
	if (clen <= 0)
		return std::string(utf8, (size_t)n);
	std::string out((size_t)clen, '\0');
	WideCharToMultiByte(1252, 0, wide.data(), wlen, out.data(), clen, nullptr, nullptr);
	return out;
#endif
}

HFONT VkCreateGdiFont(const VkFontCache::Key &key, int escapement)
{
#ifndef _WIN32
	(void)key; (void)escapement;
	return nullptr; // no GDI: text is always drawn from the glyph atlas
#else
	// Same parameters as D3D9PadFont: ANSI charset, CLIP_STROKE_PRECIS, pitch/family 49.
	return CreateFontA(key.height, key.width, escapement, escapement, key.weight,
		key.italic, key.underline, key.strikeout, ANSI_CHARSET, OUT_DEFAULT_PRECIS,
		CLIP_STROKE_PRECIS, key.quality, 49, key.face.c_str());
#endif
}
