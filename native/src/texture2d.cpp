#include "texture2d.h"
#include "world_material.h"

#include <algorithm>
#include <cstring>
#include <emmintrin.h>
#include <limits>
#include <thread>

namespace tf2::native {

namespace {

void downsampleRgba2x2(const std::uint8_t* src, UINT srcW, UINT srcH,
    std::uint8_t* dst, UINT dstW, UINT dstH) {
  const std::size_t srcStride = static_cast<std::size_t>(srcW) * 4u;
  const bool fastEven = (srcW >= 4u && (srcW & 1u) == 0u && (srcH & 1u) == 0u);
  for (UINT y = 0; y < dstH; ++y) {
    const UINT sy0 = y * 2u;
    const UINT sy1 = (sy0 + 1u < srcH) ? (sy0 + 1u) : (srcH - 1u);
    const std::uint8_t* row0 = src + static_cast<std::size_t>(sy0) * srcStride;
    const std::uint8_t* row1 = src + static_cast<std::size_t>(sy1) * srcStride;
    std::uint8_t* outRow = dst + static_cast<std::size_t>(y) * static_cast<std::size_t>(dstW) * 4u;
    UINT x = 0;
    if (fastEven) {
      const __m128i zero = _mm_setzero_si128();
      const __m128i two = _mm_set1_epi16(2);
      // Process 2 output pixels (4 source pixels per row = 16 bytes) per iteration
      for (; x + 2u <= dstW; x += 2u) {
        const std::size_t off = static_cast<std::size_t>(x) * 8u;
        const __m128i r0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(row0 + off));
        const __m128i r1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(row1 + off));
        const __m128i r0Lo = _mm_unpacklo_epi8(r0, zero); // p00, p10
        const __m128i r0Hi = _mm_unpackhi_epi8(r0, zero); // p20, p30
        const __m128i r1Lo = _mm_unpacklo_epi8(r1, zero); // p01, p11
        const __m128i r1Hi = _mm_unpackhi_epi8(r1, zero); // p21, p31
        const __m128i vLo = _mm_add_epi16(r0Lo, r1Lo);
        const __m128i vHi = _mm_add_epi16(r0Hi, r1Hi);
        // Sum adjacent pixels within vLo (first 4 lanes + upper 4 lanes) and vHi
        const __m128i p0 = _mm_add_epi16(vLo, _mm_srli_si128(vLo, 8));
        const __m128i p1 = _mm_add_epi16(vHi, _mm_srli_si128(vHi, 8));
        const __m128i combined = _mm_unpacklo_epi64(p0, p1);
        const __m128i avg = _mm_srli_epi16(_mm_add_epi16(combined, two), 2);
        const __m128i packed = _mm_packus_epi16(avg, zero);
        _mm_storel_epi64(reinterpret_cast<__m128i*>(outRow + static_cast<std::size_t>(x) * 4u), packed);
      }
    }
    for (; x < dstW; ++x) {
      const UINT sx0 = x * 2u;
      const UINT sx1 = (sx0 + 1u < srcW) ? (sx0 + 1u) : (srcW - 1u);
      const std::uint8_t* p00 = row0 + static_cast<std::size_t>(sx0) * 4u;
      const std::uint8_t* p10 = row0 + static_cast<std::size_t>(sx1) * 4u;
      const std::uint8_t* p01 = row1 + static_cast<std::size_t>(sx0) * 4u;
      const std::uint8_t* p11 = row1 + static_cast<std::size_t>(sx1) * 4u;
      std::uint8_t* o = outRow + static_cast<std::size_t>(x) * 4u;
      o[0] = static_cast<std::uint8_t>((static_cast<unsigned>(p00[0]) + p10[0] + p01[0] + p11[0] + 2u) >> 2);
      o[1] = static_cast<std::uint8_t>((static_cast<unsigned>(p00[1]) + p10[1] + p01[1] + p11[1] + 2u) >> 2);
      o[2] = static_cast<std::uint8_t>((static_cast<unsigned>(p00[2]) + p10[2] + p01[2] + p11[2] + 2u) >> 2);
      o[3] = static_cast<std::uint8_t>((static_cast<unsigned>(p00[3]) + p10[3] + p01[3] + p11[3] + 2u) >> 2);
    }
  }
}

inline std::uint16_t packRgb565(int r, int g, int b) {
  return static_cast<std::uint16_t>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

inline void unpackRgb565(std::uint16_t c, int& r, int& g, int& b) {
  const int r5 = (c >> 11) & 31;
  const int g6 = (c >> 5) & 63;
  const int b5 = c & 31;
  r = (r5 << 3) | (r5 >> 2);
  g = (g6 << 2) | (g6 >> 4);
  b = (b5 << 3) | (b5 >> 2);
}

void encodeBc1ColorBlock(const std::uint8_t block[64], std::uint8_t out[8]) {
  int minR = 255, minG = 255, minB = 255;
  int maxR = 0, maxG = 0, maxB = 0;
  for (int i = 0; i < 16; ++i) {
    const int r = block[i * 4 + 0];
    const int g = block[i * 4 + 1];
    const int b = block[i * 4 + 2];
    if (r < minR) minR = r;
    if (g < minG) minG = g;
    if (b < minB) minB = b;
    if (r > maxR) maxR = r;
    if (g > maxG) maxG = g;
    if (b > maxB) maxB = b;
  }
  const int insetR = (maxR - minR) >> 4;
  const int insetG = (maxG - minG) >> 4;
  const int insetB = (maxB - minB) >> 4;
  minR = (std::min)(255, minR + insetR);
  minG = (std::min)(255, minG + insetG);
  minB = (std::min)(255, minB + insetB);
  maxR = (std::max)(0, maxR - insetR);
  maxG = (std::max)(0, maxG - insetG);
  maxB = (std::max)(0, maxB - insetB);

  std::uint16_t c0 = packRgb565(maxR, maxG, maxB);
  std::uint16_t c1 = packRgb565(minR, minG, minB);
  if (c0 < c1) {
    std::swap(c0, c1);
  }
  out[0] = static_cast<std::uint8_t>(c0 & 0xFFu);
  out[1] = static_cast<std::uint8_t>((c0 >> 8) & 0xFFu);
  out[2] = static_cast<std::uint8_t>(c1 & 0xFFu);
  out[3] = static_cast<std::uint8_t>((c1 >> 8) & 0xFFu);
  if (c0 == c1) {
    out[4] = out[5] = out[6] = out[7] = 0;
    return;
  }
  int pal[4][3];
  unpackRgb565(c0, pal[0][0], pal[0][1], pal[0][2]);
  unpackRgb565(c1, pal[1][0], pal[1][1], pal[1][2]);
  pal[2][0] = (2 * pal[0][0] + pal[1][0] + 1) / 3;
  pal[2][1] = (2 * pal[0][1] + pal[1][1] + 1) / 3;
  pal[2][2] = (2 * pal[0][2] + pal[1][2] + 1) / 3;
  pal[3][0] = (pal[0][0] + 2 * pal[1][0] + 1) / 3;
  pal[3][1] = (pal[0][1] + 2 * pal[1][1] + 1) / 3;
  pal[3][2] = (pal[0][2] + 2 * pal[1][2] + 1) / 3;

  std::uint32_t indices = 0;
  for (int i = 0; i < 16; ++i) {
    const int r = block[i * 4 + 0];
    const int g = block[i * 4 + 1];
    const int b = block[i * 4 + 2];
    int bestIdx = 0;
    int bestDist = 0x7FFFFFFF;
    for (int k = 0; k < 4; ++k) {
      const int dr = r - pal[k][0];
      const int dg = g - pal[k][1];
      const int db = b - pal[k][2];
      const int dist = dr * dr + dg * dg + db * db;
      if (dist < bestDist) {
        bestDist = dist;
        bestIdx = k;
      }
    }
    indices |= (static_cast<std::uint32_t>(bestIdx) << (i * 2));
  }
  out[4] = static_cast<std::uint8_t>(indices & 0xFFu);
  out[5] = static_cast<std::uint8_t>((indices >> 8) & 0xFFu);
  out[6] = static_cast<std::uint8_t>((indices >> 16) & 0xFFu);
  out[7] = static_cast<std::uint8_t>((indices >> 24) & 0xFFu);
}

void encodeBc3AlphaBlock(const std::uint8_t block[64], std::uint8_t out[8]) {
  int minA = 255, maxA = 0;
  for (int i = 0; i < 16; ++i) {
    const int a = block[i * 4 + 3];
    if (a < minA) minA = a;
    if (a > maxA) maxA = a;
  }
  out[0] = static_cast<std::uint8_t>(maxA);
  out[1] = static_cast<std::uint8_t>(minA);
  if (maxA == minA) {
    std::memset(out + 2, 0, 6);
    return;
  }
  int pal[8];
  pal[0] = maxA;
  pal[1] = minA;
  for (int k = 1; k <= 6; ++k) {
    pal[1 + k] = ((7 - k) * maxA + k * minA + 3) / 7;
  }
  std::uint64_t bits = 0;
  for (int i = 0; i < 16; ++i) {
    const int a = block[i * 4 + 3];
    int bestIdx = 0;
    int bestDist = 0x7FFFFFFF;
    for (int k = 0; k < 8; ++k) {
      const int d = a > pal[k] ? (a - pal[k]) : (pal[k] - a);
      if (d < bestDist) {
        bestDist = d;
        bestIdx = k;
      }
    }
    bits |= (static_cast<std::uint64_t>(bestIdx) << (i * 3));
  }
  for (int b = 0; b < 6; ++b) {
    out[2 + b] = static_cast<std::uint8_t>((bits >> (b * 8)) & 0xFFu);
  }
}

void encodeBcMipRows(const std::uint8_t* rgba, UINT w, UINT h, bool useBc3,
    std::uint8_t* dst, UINT blockRowStart, UINT blockRowEnd) {
  const UINT blocksX = (w + 3u) / 4u;
  const std::size_t blockBytes = useBc3 ? 16u : 8u;
  const std::size_t rowPitch = static_cast<std::size_t>(blocksX) * blockBytes;
  std::uint8_t block[64];
  for (UINT by = blockRowStart; by < blockRowEnd; ++by) {
    std::uint8_t* outRow = dst + static_cast<std::size_t>(by) * rowPitch;
    for (UINT bx = 0; bx < blocksX; ++bx) {
      for (UINT py = 0; py < 4u; ++py) {
        const UINT sy = (std::min)(by * 4u + py, h - 1u);
        const std::uint8_t* srcRow = rgba + static_cast<std::size_t>(sy) * static_cast<std::size_t>(w) * 4u;
        for (UINT px = 0; px < 4u; ++px) {
          const UINT sx = (std::min)(bx * 4u + px, w - 1u);
          std::memcpy(block + (py * 4u + px) * 4u, srcRow + static_cast<std::size_t>(sx) * 4u, 4u);
        }
      }
      std::uint8_t* outBlock = outRow + static_cast<std::size_t>(bx) * blockBytes;
      if (useBc3) {
        encodeBc3AlphaBlock(block, outBlock);
        encodeBc1ColorBlock(block, outBlock + 8);
      } else {
        encodeBc1ColorBlock(block, outBlock);
      }
    }
  }
}

} // namespace

bool Texture2D::create(ID3D11Device* device, const std::vector<std::uint8_t>& rgba,
    UINT width, UINT height, std::string* error, std::uint64_t maxBytes, DXGI_FORMAT format) {
  reset();
  const auto fail = [&](const char* message) {
    if (error) *error = message;
    reset();
    return false;
  };
  if (!device || width == 0 || height == 0) return fail("invalid D3D11 texture dimensions");
  if (format != DXGI_FORMAT_R8G8B8A8_UNORM && format != DXGI_FORMAT_R16G16B16A16_FLOAT) {
    return fail("unsupported RGBA texture format");
  }
  const auto rowBytes = static_cast<std::uint64_t>(width)
    * (format == DXGI_FORMAT_R16G16B16A16_FLOAT ? 8u : 4u);
  const auto expected = rowBytes * height;
  if (rowBytes > std::numeric_limits<UINT>::max() || expected != rgba.size()) {
    return fail("RGBA texture buffer size does not match dimensions");
  }
  if (expected > maxBytes) return fail("RGBA texture exceeds the caller's byte budget");
  D3D11_TEXTURE2D_DESC description{};
  description.Width = width;
  description.Height = height;
  description.MipLevels = 1;
  description.ArraySize = 1;
  description.Format = format;
  description.SampleDesc.Count = 1;
  description.Usage = D3D11_USAGE_IMMUTABLE;
  description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
  D3D11_SUBRESOURCE_DATA initial{};
  initial.pSysMem = rgba.data();
  initial.SysMemPitch = static_cast<UINT>(rowBytes);
  if (FAILED(device->CreateTexture2D(&description, &initial, texture_.GetAddressOf()))) {
    return fail("D3D11 texture creation failed");
  }
  D3D11_SHADER_RESOURCE_VIEW_DESC viewDescription{};
  viewDescription.Format = description.Format;
  viewDescription.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
  viewDescription.Texture2D.MipLevels = 1;
  if (FAILED(device->CreateShaderResourceView(texture_.Get(), &viewDescription, view_.GetAddressOf()))) {
    return fail("D3D11 shader resource view creation failed");
  }
  width_ = width;
  height_ = height;
  return true;
}

bool Texture2D::createMipped(ID3D11Device* device, ID3D11DeviceContext* context,
    const std::vector<std::uint8_t>& rgba, UINT width, UINT height,
    std::string* error, std::uint64_t maxBytes, UINT maxExtent) {
  reset();
  failureHresult_ = S_OK;
  const UINT longest = (std::max)(width, height);
  if (maxExtent && longest > maxExtent) {
    const auto fit = [maxExtent, longest](UINT extent) {
      return (std::max)(1u, static_cast<UINT>(static_cast<std::uint64_t>(extent) * maxExtent / longest));
    };
    const UINT scaledWidth = fit(width), scaledHeight = fit(height);
    std::vector<std::uint8_t> scaled;
    if (!resampleRgba(rgba, width, height, scaledWidth, scaledHeight, scaled)) {
      failureHresult_ = E_INVALIDARG;
      if (error) *error = "material texture resize failed";
      return false;
    }
    return createMipped(device, context, scaled, scaledWidth, scaledHeight, error, maxBytes);
  }
  const auto fail = [&](const char* message) {
    if (error) *error = message;
    // Owner 2026-11-26 20:15 (lead): a refusal always leaves a real HRESULT behind.
    // The only caller that reads it asks "is this E_OUTOFMEMORY, i.e. can a smaller
    // tile work", and S_OK would answer both "no error" and "retry is pointless".
    // A refusal with no device call to quote -- bad arguments, a buffer that does not
    // match its dimensions, a byte budget -- is E_FAIL, which is what a blanket
    // failure has always meant here.
    if (failureHresult_ == S_OK) failureHresult_ = E_FAIL;
    reset();
    return false;
  };
  if (!device || !context || width == 0 || height == 0) {
    return fail("invalid D3D11 mipped texture arguments");
  }
  const auto rowBytes = static_cast<std::uint64_t>(width) * 4;
  const auto expected = rowBytes * height;
  if (rowBytes > std::numeric_limits<UINT>::max() || expected != rgba.size()) {
    return fail("RGBA texture buffer size does not match dimensions");
  }
  // The guard keeps the meaning it has in create(): it bounds the DATA the caller
  // supplies. The generated chain is a fixed 4/3 of that (a geometric series), so
  // counting it here would refuse the very atlases whose budget is stated as
  // "exactly this atlas" (T12 passes albedoBytes, and a 4112-square atlas is
  // 67.6 MiB by construction) -- measured: every atlas was refused and the world
  // silently fell back to one material texture, which reads as a washed-out grey
  // frame rather than as a failure.
  if (expected > maxBytes) {
    return fail("RGBA texture exceeds the caller's byte budget");
  }
  // Build the full 2x2 box-filtered mip chain on CPU and create an IMMUTABLE SRV-only
  // texture so WDDM never reserves RENDER_TARGET alignment bloat or UpdateSubresource staging
  // pages in process Private Commit (especially on 4112x4112 world atlases).
  (void)context;
  struct MipLevelMeta {
    UINT w = 0;
    UINT h = 0;
    std::size_t offset = 0;
  };
  std::vector<MipLevelMeta> extraLevels;
  std::size_t extraBytes = 0;
  {
    UINT cw = width, ch = height;
    while (cw > 1u || ch > 1u) {
      cw = (std::max)(1u, cw >> 1);
      ch = (std::max)(1u, ch >> 1);
      const std::size_t levelBytes = static_cast<std::size_t>(cw) * static_cast<std::size_t>(ch) * 4u;
      extraLevels.push_back({cw, ch, extraBytes});
      extraBytes += levelBytes;
    }
  }
  std::vector<std::uint8_t> mipStorage;
  try {
    mipStorage.resize(extraBytes);
  } catch (const std::bad_alloc&) {
    failureHresult_ = E_OUTOFMEMORY;
    return fail("CPU mipmap storage allocation failed");
  }
  const std::uint8_t* srcPtr = rgba.data();
  UINT srcW = width;
  UINT srcH = height;
  for (const auto& lv : extraLevels) {
    std::uint8_t* dstPtr = mipStorage.data() + lv.offset;
    downsampleRgba2x2(srcPtr, srcW, srcH, dstPtr, lv.w, lv.h);
    srcPtr = dstPtr;
    srcW = lv.w;
    srcH = lv.h;
  }
  std::vector<D3D11_SUBRESOURCE_DATA> subresources;
  subresources.reserve(1u + extraLevels.size());
  D3D11_SUBRESOURCE_DATA level0{};
  level0.pSysMem = rgba.data();
  level0.SysMemPitch = static_cast<UINT>(rowBytes);
  subresources.push_back(level0);
  for (const auto& lv : extraLevels) {
    D3D11_SUBRESOURCE_DATA sub{};
    sub.pSysMem = mipStorage.data() + lv.offset;
    sub.SysMemPitch = lv.w * 4u;
    subresources.push_back(sub);
  }
  D3D11_TEXTURE2D_DESC description{};
  description.Width = width;
  description.Height = height;
  description.MipLevels = static_cast<UINT>(subresources.size());
  description.ArraySize = 1;
  description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  description.SampleDesc.Count = 1;
  description.Usage = D3D11_USAGE_IMMUTABLE;
  description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
  description.MiscFlags = 0;
  const HRESULT created = device->CreateTexture2D(&description, subresources.data(), texture_.GetAddressOf());
  if (FAILED(created)) {
    // Owner 2026-11-26 19:45: the device's own answer, not a blanket E_FAIL --
    // this is the line that lets the world atlas tell "out of memory" (retry
    // smaller) from "that size is not a texture" (not retryable).
    failureHresult_ = created;
    return fail("D3D11 mipped texture creation failed");
  }
  D3D11_SHADER_RESOURCE_VIEW_DESC viewDescription{};
  viewDescription.Format = description.Format;
  viewDescription.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
  viewDescription.Texture2D.MostDetailedMip = 0;
  viewDescription.Texture2D.MipLevels = description.MipLevels;
  const HRESULT viewCreated = device->CreateShaderResourceView(
    texture_.Get(), &viewDescription, view_.GetAddressOf());
  if (FAILED(viewCreated)) {
    // The view is a second device allocation: it can be the call that runs out of
    // memory while the texture succeeded, and then the smaller tile is still the
    // right answer. Report it, do not blanket it.
    failureHresult_ = viewCreated;
    return fail("D3D11 mipped shader resource view creation failed");
  }
  width_ = width;
  height_ = height;
  return true;
}

bool Texture2D::createMippedBcCompressed(ID3D11Device* device, ID3D11DeviceContext* context,
    const std::vector<std::uint8_t>& rgba, UINT width, UINT height,
    std::string* error, std::uint64_t maxBytes) {
  if (!device || width < 4u || height < 4u || (width & 3u) != 0u || (height & 3u) != 0u) {
    return createMipped(device, context, rgba, width, height, error, maxBytes);
  }
  const std::uint64_t expected = static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) * 4ull;
  if (rgba.size() != expected) {
    return createMipped(device, context, rgba, width, height, error, maxBytes);
  }
  bool hasAlpha = false;
  const std::uint8_t* p = rgba.data();
  const std::size_t pixelCount = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
  for (std::size_t i = 0; i < pixelCount; ++i) {
    if (p[i * 4u + 3u] != 255u) {
      hasAlpha = true;
      break;
    }
  }
  const DXGI_FORMAT format = hasAlpha ? DXGI_FORMAT_BC3_UNORM : DXGI_FORMAT_BC1_UNORM;
  const std::size_t blockBytes = hasAlpha ? 16u : 8u;

  std::vector<VtfCompressedMip> mips;
  std::size_t totalCompressed = 0;
  {
    UINT mw = width;
    UINT mh = height;
    while (mips.size() < 16u) {
      const UINT bx = (mw + 3u) / 4u;
      const UINT by = (mh + 3u) / 4u;
      VtfCompressedMip m{};
      m.width = mw;
      m.height = mh;
      m.rowPitch = static_cast<std::uint32_t>(static_cast<std::size_t>(bx) * blockBytes);
      m.byteSize = static_cast<std::uint32_t>(static_cast<std::size_t>(m.rowPitch) * by);
      m.offset = totalCompressed;
      totalCompressed += m.byteSize;
      mips.push_back(m);
      if (mw == 1u && mh == 1u) break;
      mw = (std::max)(1u, mw >> 1);
      mh = (std::max)(1u, mh >> 1);
    }
  }
  std::vector<std::uint8_t> compressedData(totalCompressed);
  std::vector<std::uint8_t> mipBufA;
  std::vector<std::uint8_t> mipBufB;
  const std::uint8_t* curPtr = rgba.data();
  UINT curW = width;
  UINT curH = height;
  const unsigned hwThreads = (std::min)(8u, (std::max)(1u, std::thread::hardware_concurrency()));

  for (std::size_t level = 0; level < mips.size(); ++level) {
    if (level > 0u) {
      const UINT nextW = mips[level].width;
      const UINT nextH = mips[level].height;
      std::vector<std::uint8_t>& dstBuf = (level & 1u) ? mipBufA : mipBufB;
      dstBuf.resize(static_cast<std::size_t>(nextW) * static_cast<std::size_t>(nextH) * 4u);
      downsampleRgba2x2(curPtr, curW, curH, dstBuf.data(), nextW, nextH);
      curPtr = dstBuf.data();
      curW = nextW;
      curH = nextH;
    }
    const UINT blocksX = (curW + 3u) / 4u;
    const UINT blocksY = (curH + 3u) / 4u;
    std::uint8_t* dstMip = compressedData.data() + mips[level].offset;
    if (hwThreads > 1u && static_cast<std::uint64_t>(blocksX) * blocksY >= 4096ull && blocksY >= hwThreads) {
      std::vector<std::thread> workers;
      workers.reserve(hwThreads - 1u);
      for (unsigned t = 0; t < hwThreads; ++t) {
        const UINT r0 = static_cast<UINT>((static_cast<std::uint64_t>(blocksY) * t) / hwThreads);
        const UINT r1 = static_cast<UINT>((static_cast<std::uint64_t>(blocksY) * (t + 1u)) / hwThreads);
        if (t + 1u < hwThreads) {
          workers.emplace_back(encodeBcMipRows, curPtr, curW, curH, hasAlpha, dstMip, r0, r1);
        } else {
          encodeBcMipRows(curPtr, curW, curH, hasAlpha, dstMip, r0, r1);
        }
      }
      for (auto& w : workers) w.join();
    } else {
      encodeBcMipRows(curPtr, curW, curH, hasAlpha, dstMip, 0u, blocksY);
    }
  }
  std::vector<std::uint8_t>{}.swap(mipBufA);
  std::vector<std::uint8_t>{}.swap(mipBufB);
  return createCompressedMipped(device, compressedData, mips, width, height, format, error, maxBytes);
}

bool Texture2D::encodeRgbaToBc1(const std::vector<std::uint8_t>& rgba,
    UINT width, UINT height, std::vector<std::uint8_t>& outBc1, UINT& outRowPitch) {
  if (width < 4u || height < 4u || (width & 3u) != 0u || (height & 3u) != 0u) return false;
  const std::uint64_t expected = static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) * 4ull;
  if (rgba.size() != expected) return false;
  const UINT blocksX = (width + 3u) / 4u;
  const UINT blocksY = (height + 3u) / 4u;
  outRowPitch = blocksX * 8u;
  outBc1.resize(static_cast<std::size_t>(outRowPitch) * static_cast<std::size_t>(blocksY));
  const unsigned hwThreads = (std::min)(8u, (std::max)(1u, std::thread::hardware_concurrency()));
  if (hwThreads > 1u && static_cast<std::uint64_t>(blocksX) * blocksY >= 4096ull && blocksY >= hwThreads) {
    std::vector<std::thread> workers;
    workers.reserve(hwThreads - 1u);
    for (unsigned t = 0; t < hwThreads; ++t) {
      const UINT r0 = static_cast<UINT>((static_cast<std::uint64_t>(blocksY) * t) / hwThreads);
      const UINT r1 = static_cast<UINT>((static_cast<std::uint64_t>(blocksY) * (t + 1u)) / hwThreads);
      if (t + 1u < hwThreads) {
        workers.emplace_back(encodeBcMipRows, rgba.data(), width, height, false, outBc1.data(), r0, r1);
      } else {
        encodeBcMipRows(rgba.data(), width, height, false, outBc1.data(), r0, r1);
      }
    }
    for (auto& w : workers) w.join();
  } else {
    encodeBcMipRows(rgba.data(), width, height, false, outBc1.data(), 0u, blocksY);
  }
  return true;
}

bool Texture2D::createCompressedMipped(ID3D11Device* device,
    const std::vector<std::uint8_t>& data,
    const std::vector<VtfCompressedMip>& mips,
    UINT width, UINT height, DXGI_FORMAT format,
    std::string* error, std::uint64_t maxBytes) {
  reset();
  failureHresult_ = S_OK;
  const auto fail = [&](const char* message) {
    if (error) *error = message;
    if (failureHresult_ == S_OK) failureHresult_ = E_FAIL;
    reset();
    return false;
  };
  const bool validFormat = format == DXGI_FORMAT_BC1_UNORM
    || format == DXGI_FORMAT_BC2_UNORM
    || format == DXGI_FORMAT_BC3_UNORM;
  if (!device || !validFormat || width < 4 || height < 4 || (width & 3u) != 0
      || (height & 3u) != 0 || mips.empty() || mips.size() > 16 || data.empty()) {
    return fail("invalid D3D11 compressed texture arguments");
  }
  if (data.size() > maxBytes) {
    return fail("compressed texture exceeds the caller's byte budget");
  }
  std::vector<D3D11_SUBRESOURCE_DATA> subresources(mips.size());
  for (std::size_t i = 0; i < mips.size(); ++i) {
    const auto& mip = mips[i];
    if (mip.rowPitch == 0 || mip.byteSize == 0
        || mip.offset > data.size() || mip.byteSize > data.size() - mip.offset) {
      return fail("compressed texture mip data out of bounds");
    }
    subresources[i].pSysMem = data.data() + mip.offset;
    subresources[i].SysMemPitch = mip.rowPitch;
    subresources[i].SysMemSlicePitch = 0;
  }
  D3D11_TEXTURE2D_DESC description{};
  description.Width = width;
  description.Height = height;
  description.MipLevels = static_cast<UINT>(mips.size());
  description.ArraySize = 1;
  description.Format = format;
  description.SampleDesc.Count = 1;
  description.Usage = D3D11_USAGE_IMMUTABLE;
  description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
  const HRESULT created = device->CreateTexture2D(
    &description, subresources.data(), texture_.GetAddressOf());
  if (FAILED(created)) {
    failureHresult_ = created;
    return fail("D3D11 compressed texture creation failed");
  }
  D3D11_SHADER_RESOURCE_VIEW_DESC viewDescription{};
  viewDescription.Format = format;
  viewDescription.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
  viewDescription.Texture2D.MostDetailedMip = 0;
  viewDescription.Texture2D.MipLevels = static_cast<UINT>(mips.size());
  const HRESULT viewCreated = device->CreateShaderResourceView(
    texture_.Get(), &viewDescription, view_.GetAddressOf());
  if (FAILED(viewCreated)) {
    failureHresult_ = viewCreated;
    return fail("D3D11 compressed shader resource view creation failed");
  }
  width_ = width;
  height_ = height;
  return true;
}

void Texture2D::reset() {
  view_.Reset();
  texture_.Reset();
  width_ = 0;
  height_ = 0;
}

} // namespace tf2::native
