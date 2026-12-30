#include "map_overview.h"

#include <Windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "asset_lookup.h"
#include "entity_dormant.h"
#include "hud_font.h"
#include "main_internal.h"
#include "map_basemap.h"
#include "vmt_material.h"
#include "vpk_archive.h"
#include "vtf_texture.h"

namespace tf2::native {
namespace {

// ---------------------------------------------------------------- the screen
// Every number here is a reading a human can check against the trace, not an
// aesthetic knob: the gate recomputes the map rect from these constants.
constexpr int kMargin = 12;          // window edge -> minimap / team panels
// Height of the live readout block in the top-left corner (three lines of 22px
// plus the 16px glyph cell, main_hud.cpp:494-498). The RED roster starts below it.
constexpr int kRosterTopBelowReadout = 84;
constexpr int kPanelSide = 250;      // USER DECISION m08430: 250x250, fixed size
constexpr int kMinPanel = 60;        // below this the panel is not drawn at all
constexpr int kBorder = 2;           // panel border thickness
constexpr int kMapInset = 2;         // border -> image/mapping area
constexpr int kTeamWidth = 220;      // one team panel, default width
constexpr int kTeamHeader = 26;
constexpr int kTeamRow = 30;
constexpr int kIcon = 16;            // class chip, pixels
constexpr int kIconGrid = 8;         // VTF downsample grid (2 px cells)
constexpr int kBadgeH = 9;           // LEGACY badge strip above the map rect

struct Rgb { float r, g, b; };
constexpr Rgb kTeamRed{0.72f, 0.23f, 0.25f};
constexpr Rgb kTeamBlu{0.33f, 0.52f, 0.66f};
constexpr Rgb kText{0.93f, 0.93f, 0.95f};
constexpr Rgb kMuted{0.55f, 0.55f, 0.58f};
constexpr Rgb kDead{0.42f, 0.42f, 0.45f};
constexpr Rgb kOverheal{0.36f, 0.86f, 0.44f};
constexpr Rgb kWarn{0.92f, 0.42f, 0.40f};
constexpr Rgb kScrim{0.02f, 0.02f, 0.03f};
constexpr Rgb kFrame{0.55f, 0.56f, 0.60f};
constexpr Rgb kPanelBg{0.09f, 0.09f, 0.11f};
constexpr Rgb kBarBg{0.18f, 0.18f, 0.20f};
constexpr Rgb kImageBg{0.13f, 0.13f, 0.15f};

// ------------------------------------------------------------- process state
bool g_open = false;
std::string g_tfRoot;
std::int32_t g_hiddenEntity = -1;

// Tactical drawing board state (world coordinates, Catmull-Rom rendered).
struct TacticalStroke {
  int colorIndex = 0;
  int sizeIndex = 1;  // 0=fine(S), 1=medium(M), 2=thick(L)
  std::vector<std::pair<float, float>> worldPts;
};
constexpr Rgb kTacticalColors[4] = {
  {0.937f, 0.545f, 0.235f},  // 1: orange (#EF8B3C)
  {0.902f, 0.306f, 0.267f},  // 2: red
  {0.349f, 0.651f, 0.941f},  // 3: blue
  {0.314f, 0.784f, 0.471f},  // 4: green
};
constexpr float kTacticalBrushScales[3] = {0.58f, 1.0f, 1.75f};
constexpr std::size_t kMaxTacticalStrokes = 1024;
constexpr std::size_t kMaxTacticalPointsPerStroke = 16384;
bool g_drawMode = false;
bool g_drawingStroke = false;
bool g_panning = false;
int g_panLastX = 0;
int g_panLastY = 0;
int g_brushColor = 0;
int g_brushSize = 1;
float g_zoom = 1.0f;
float g_panCenterU = 0.5f;
float g_panCenterV = 0.5f;
std::uint64_t g_revision = 1;
std::uint64_t g_strokeVersion = 1;
std::string g_lastStrokeMap;
std::vector<TacticalStroke> g_tacticalStrokes;
bool g_lastTransformValid = false;
float g_lastWorldMinX = 0.0f;
float g_lastWorldMaxX = 1.0f;
float g_lastWorldMinY = 0.0f;
float g_lastWorldMaxY = 1.0f;
float g_lastU0 = 0.0f, g_lastV0 = 0.0f, g_lastU1 = 1.0f, g_lastV1 = 1.0f;
int g_lastTexX = 0, g_lastTexY = 0, g_lastTexW = 0, g_lastTexH = 0;

void clampPan() {
  const float z = std::clamp(g_zoom, 1.0f, 5.0f);
  g_zoom = z;
  const float halfSpan = 0.5f / z;
  g_panCenterU = std::clamp(g_panCenterU, halfSpan, 1.0f - halfSpan);
  g_panCenterV = std::clamp(g_panCenterV, halfSpan, 1.0f - halfSpan);
}

void currentUvWindow(float& u0, float& v0, float& u1, float& v1) {
  clampPan();
  const float halfSpan = 0.5f / g_zoom;
  u0 = g_panCenterU - halfSpan;
  u1 = g_panCenterU + halfSpan;
  v0 = g_panCenterV - halfSpan;
  v1 = g_panCenterV + halfSpan;
}

bool worldToScreen(float wx, float wy, float& sx, float& sy) {
  const float ww = g_lastWorldMaxX - g_lastWorldMinX;
  const float wh = g_lastWorldMaxY - g_lastWorldMinY;
  if (!g_lastTransformValid || ww <= 1.0e-5f || wh <= 1.0e-5f
      || g_lastTexW <= 0 || g_lastTexH <= 0) return false;
  const float u = (wx - g_lastWorldMinX) / ww;
  const float v = (g_lastWorldMaxY - wy) / wh;
  const float du = g_lastU1 - g_lastU0;
  const float dv = g_lastV1 - g_lastV0;
  if (du <= 1.0e-6f || dv <= 1.0e-6f) return false;
  sx = static_cast<float>(g_lastTexX) + ((u - g_lastU0) / du) * static_cast<float>(g_lastTexW);
  sy = static_cast<float>(g_lastTexY) + ((v - g_lastV0) / dv) * static_cast<float>(g_lastTexH);
  return std::isfinite(sx) && std::isfinite(sy);
}

bool clientToWorld(int clientX, int clientY, float& worldX, float& worldY) {
  if (!g_lastTransformValid || g_lastTexW <= 0 || g_lastTexH <= 0) return false;
  if (clientX < g_lastTexX || clientX > g_lastTexX + g_lastTexW
      || clientY < g_lastTexY || clientY > g_lastTexY + g_lastTexH) {
    return false;
  }
  const float nx = static_cast<float>(clientX - g_lastTexX) / static_cast<float>(g_lastTexW);
  const float ny = static_cast<float>(clientY - g_lastTexY) / static_cast<float>(g_lastTexH);
  const float u = g_lastU0 + nx * (g_lastU1 - g_lastU0);
  const float v = g_lastV0 + ny * (g_lastV1 - g_lastV0);
  worldX = g_lastWorldMinX + u * (g_lastWorldMaxX - g_lastWorldMinX);
  worldY = g_lastWorldMaxY - v * (g_lastWorldMaxY - g_lastWorldMinY);
  return std::isfinite(worldX) && std::isfinite(worldY);
}

bool pointInRectF(float x, float y, int rx, int ry, int rw, int rh) {
  return x >= static_cast<float>(rx) && x <= static_cast<float>(rx + rw)
      && y >= static_cast<float>(ry) && y <= static_cast<float>(ry + rh);
}

void appendCircleDot(std::vector<Renderer::HudPrimitive>& out, float cx, float cy,
    float radius, const Rgb& colour, float alpha = 0.96f) {
  if (radius <= 0.1f) return;
  Renderer::HudPrimitive p;
  p.kind = Renderer::HudPrimitiveKind::Circle;
  p.x = cx - radius;
  p.y = cy - radius;
  p.w = radius * 2.0f;
  p.h = radius * 2.0f;
  p.colour[0] = colour.r;
  p.colour[1] = colour.g;
  p.colour[2] = colour.b;
  p.colour[3] = alpha;
  p.filled = true;
  p.scale = 1.0f;
  out.push_back(std::move(p));
}

std::pair<float, float> catmullRom(
    const std::pair<float, float>& p0, const std::pair<float, float>& p1,
    const std::pair<float, float>& p2, const std::pair<float, float>& p3, float t) {
  const float t2 = t * t;
  const float t3 = t2 * t;
  const float x = 0.5f * ((2.0f * p1.first)
      + (-p0.first + p2.first) * t
      + (2.0f * p0.first - 5.0f * p1.first + 4.0f * p2.first - p3.first) * t2
      + (-p0.first + 3.0f * p1.first - 3.0f * p2.first + p3.first) * t3);
  const float y = 0.5f * ((2.0f * p1.second)
      + (-p0.second + p2.second) * t
      + (2.0f * p0.second - 5.0f * p1.second + 4.0f * p2.second - p3.second) * t2
      + (-p0.second + 3.0f * p1.second - 3.0f * p2.second + p3.second) * t3);
  return {x, y};
}

void appendRect(std::vector<Renderer::HudPrimitive>& out, float x, float y,
    float w, float h, const Rgb& colour, float alpha = 1.0f);
void appendText(std::vector<Renderer::HudPrimitive>& out, float x, float y,
    const std::string& text, const Rgb& colour, float alpha = 1.0f);

void drawTacticalOverlay(std::vector<Renderer::HudPrimitive>& out,
    const OverviewDraw& draw, int clientW, int clientH, const RECT& sceneViewport) {
  // Cached stroke dots mapped through the active zoom/pan viewport and clipped
  // strictly to the basemap rectangle so zoomed strokes never bleed outside.
  if (draw.mappingValid && draw.textureW > 0 && draw.textureH > 0 && !g_tacticalStrokes.empty()) {
    struct StrokeCacheKey {
      std::uint64_t version = 0;
      int x = 0, y = 0, w = 0, h = 0;
      int zoomMilli = 1000;
      int uMilli = 500, vMilli = 500;
      bool operator==(const StrokeCacheKey& o) const {
        return version == o.version && x == o.x && y == o.y && w == o.w && h == o.h
          && zoomMilli == o.zoomMilli && uMilli == o.uMilli && vMilli == o.vMilli;
      }
    };
    static StrokeCacheKey s_key{};
    static std::vector<Renderer::HudPrimitive> s_cachedDots;
    const StrokeCacheKey curKey{
      g_strokeVersion, draw.textureX, draw.textureY, draw.textureW, draw.textureH,
      static_cast<int>(std::lround(g_zoom * 1000.0f)),
      static_cast<int>(std::lround(g_panCenterU * 1000.0f)),
      static_cast<int>(std::lround(g_panCenterV * 1000.0f))
    };
    if (!(curKey == s_key)) {
      s_key = curKey;
      s_cachedDots.clear();
      const float baseBrushR = std::clamp(std::min(draw.textureW, draw.textureH) * 0.0046f, 2.0f, 3.8f);
      // High safety ceiling (32768 dots) so tactical drawings never cut off mid-line,
      // while avoiding duplicate seam stamps between consecutive Catmull-Rom segments.
      std::size_t budget = 32768u;
      auto stampLine = [&](float ax, float ay, float bx, float by,
          float brushR, float /*stepPx*/, const Rgb& col, bool includeStart) {
        if (!pointInRectF(ax, ay, draw.textureX, draw.textureY, draw.textureW, draw.textureH)
            && !pointInRectF(bx, by, draw.textureX, draw.textureY, draw.textureW, draw.textureH)) {
          return;
        }
        const float minX = static_cast<float>(draw.textureX);
        const float minY = static_cast<float>(draw.textureY);
        const float maxX = static_cast<float>(draw.textureX + draw.textureW);
        const float maxY = static_cast<float>(draw.textureY + draw.textureH);
        const float cax = std::clamp(ax, minX, maxX);
        const float cay = std::clamp(ay, minY, maxY);
        const float cbx = std::clamp(bx, minX, maxX);
        const float cby = std::clamp(by, minY, maxY);
        if (includeStart && budget > 0u && pointInRectF(ax, ay, draw.textureX, draw.textureY, draw.textureW, draw.textureH)) {
          appendCircleDot(s_cachedDots, ax, ay, brushR, col, 0.94f);
          --budget;
        }
        if (budget > 0u) {
          Renderer::HudPrimitive seg;
          seg.kind = Renderer::HudPrimitiveKind::LineSegment;
          seg.x = cax;
          seg.y = cay;
          seg.w = cbx;
          seg.h = cby;
          seg.scale = brushR;
          seg.colour[0] = col.r;
          seg.colour[1] = col.g;
          seg.colour[2] = col.b;
          seg.colour[3] = 0.94f;
          s_cachedDots.push_back(seg);
          --budget;
        }
        if (budget > 0u && pointInRectF(bx, by, draw.textureX, draw.textureY, draw.textureW, draw.textureH)) {
          appendCircleDot(s_cachedDots, bx, by, brushR, col, 0.94f);
          --budget;
        }
      };
      for (const TacticalStroke& stroke : g_tacticalStrokes) {
        if (stroke.worldPts.empty() || budget == 0u) continue;
        const Rgb& col = kTacticalColors[std::clamp(stroke.colorIndex, 0, 3)];
        const float brushR = std::clamp(
          baseBrushR * kTacticalBrushScales[std::clamp(stroke.sizeIndex, 0, 2)], 1.2f, 6.8f);
        const float stepPx = std::max(1.5f, brushR * 0.85f);
        if (stroke.worldPts.size() == 1u) {
          float sx = 0.0f, sy = 0.0f;
          if (worldToScreen(stroke.worldPts[0].first, stroke.worldPts[0].second, sx, sy)
              && pointInRectF(sx, sy, draw.textureX, draw.textureY, draw.textureW, draw.textureH)) {
            appendCircleDot(s_cachedDots, sx, sy, brushR, col, 0.96f);
            --budget;
          }
          continue;
        }
        const std::size_t n = stroke.worldPts.size();
        bool firstSegment = true;
        for (std::size_t i = 0; i + 1u < n && budget > 0u; ++i) {
          const auto& p0 = stroke.worldPts[i == 0u ? 0u : i - 1u];
          const auto& p1 = stroke.worldPts[i];
          const auto& p2 = stroke.worldPts[i + 1u];
          const auto& p3 = stroke.worldPts[(i + 2u < n) ? i + 2u : n - 1u];
          constexpr int kSub = 3;
          float prevX = 0.0f, prevY = 0.0f;
          if (!worldToScreen(p1.first, p1.second, prevX, prevY)) continue;
          for (int k = 1; k <= kSub && budget > 0u; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(kSub);
            const auto wp = catmullRom(p0, p1, p2, p3, t);
            float curX = 0.0f, curY = 0.0f;
            if (!worldToScreen(wp.first, wp.second, curX, curY)) continue;
            stampLine(prevX, prevY, curX, curY, brushR, stepPx, col, firstSegment);
            firstSegment = false;
            prevX = curX;
            prevY = curY;
          }
        }
      }
    }
    out.insert(out.end(), s_cachedDots.begin(), s_cachedDots.end());
  }
  // Compact corner hotkey legend card; shifts left of legacy small minimap,
  // never overlaps bottom timeline strip.
  const float cardW = 196.0f;
  const float cardH = 174.0f;
  const int vpRight = (sceneViewport.right > sceneViewport.left) ? sceneViewport.right : clientW;
  const int vpBottom = (sceneViewport.bottom > sceneViewport.top) ? sceneViewport.bottom : (clientH - 68);
  const int vpLeft = (sceneViewport.right > sceneViewport.left) ? sceneViewport.left : 0;
  float cardX = static_cast<float>(vpRight) - cardW - 12.0f;
  float cardY = static_cast<float>(vpBottom) - cardH - 12.0f;
  const int mapR = draw.textureW > 0 ? draw.textureX : draw.mapX;
  const int mapT = draw.textureH > 0 ? draw.textureY : draw.mapY;
  const int mapW = draw.textureW > 0 ? draw.textureW : draw.mapSide;
  const int mapH = draw.textureH > 0 ? draw.textureH : draw.mapSide;
  if (mapW > 0 && mapW < 400
      && !(cardX + cardW <= static_cast<float>(mapR - 4)
           || cardX >= static_cast<float>(mapR + mapW + 4)
           || cardY + cardH <= static_cast<float>(mapT - 4)
           || cardY >= static_cast<float>(mapT + mapH + 4))) {
    if (mapR - vpLeft >= static_cast<int>(cardW) + 20) {
      cardX = static_cast<float>(mapR) - cardW - 12.0f;
    }
  }
  cardX = std::max(static_cast<float>(vpLeft) + 8.0f, cardX);
  cardY = std::clamp(cardY, 8.0f, std::max(8.0f, static_cast<float>(vpBottom) - cardH - 10.0f));
  if (cardW + 16.0f <= static_cast<float>(clientW) && cardH + 16.0f <= static_cast<float>(clientH)) {
    appendRect(out, cardX, cardY, cardW, cardH, Rgb{0.102f, 0.086f, 0.078f}, 0.86f);
    appendRect(out, cardX, cardY, cardW, 1.0f, g_drawMode ? kTacticalColors[0] : kFrame, 0.72f);
    appendRect(out, cardX, cardY + cardH - 1.0f, cardW, 1.0f, kFrame, 0.45f);
    appendRect(out, cardX, cardY, 1.0f, cardH, kFrame, 0.45f);
    appendRect(out, cardX + cardW - 1.0f, cardY, 1.0f, cardH, kFrame, 0.45f);
    const float lx = cardX + 10.0f;
    float ly = cardY + 10.0f;
    constexpr float kRowStep = 16.0f;
    appendText(out, lx, ly, "[M]    Map", kText, 0.92f); ly += kRowStep;
    if (g_drawMode) {
      appendRect(out, lx - 2.0f, ly - 2.0f, cardW - 16.0f, 12.0f, kTacticalColors[0], 0.28f);
    }
    appendText(out, lx, ly, g_drawMode ? "[Ctrl] Draw ON" : "[Ctrl] Draw",
      g_drawMode ? kTacticalColors[0] : kText, 0.98f); ly += kRowStep;
    appendText(out, lx, ly, "[LMB]  Line/Pan", kMuted, 0.92f); ly += kRowStep;
    appendText(out, lx, ly, "[RMB]  Erase", kMuted, 0.92f); ly += kRowStep;
    appendText(out, lx, ly, "[1-4]  Color", kMuted, 0.92f);
    for (int ci = 0; ci < 4; ++ci) {
      const float sx = cardX + 114.0f + ci * 16.0f;
      const float sy = ly - 1.0f;
      if (ci == g_brushColor) {
        appendRect(out, sx - 1.5f, sy - 1.5f, 13.0f, 13.0f, kText, 0.95f);
      }
      appendRect(out, sx, sy, 10.0f, 10.0f, kTacticalColors[ci], 0.98f);
    }
    ly += kRowStep;
    appendText(out, lx, ly, "[B]    Size", kMuted, 0.92f);
    {
      constexpr float kDotX[3] = {119.0f, 137.0f, 157.0f};
      constexpr float kDotR[3] = {2.0f, 3.4f, 5.0f};
      constexpr const char* kSizeLabels[3] = {"S", "M", "L"};
      const Rgb& activeCol = kTacticalColors[std::clamp(g_brushColor, 0, 3)];
      const float dotCy = ly + 4.0f;
      for (int si = 0; si < 3; ++si) {
        const float cx = cardX + kDotX[si];
        if (si == g_brushSize) {
          appendCircleDot(out, cx, dotCy, kDotR[si] + 1.8f, kText, 0.95f);
          appendCircleDot(out, cx, dotCy, kDotR[si], activeCol, 0.98f);
        } else {
          appendCircleDot(out, cx, dotCy, kDotR[si], kMuted, 0.78f);
        }
      }
      appendText(out, cardX + 174.0f, ly, kSizeLabels[std::clamp(g_brushSize, 0, 2)], kText, 0.96f);
    }
    ly += kRowStep;
    appendText(out, lx, ly, "[Z]    Undo", kMuted, 0.92f); ly += kRowStep;
    appendText(out, lx, ly, "[C]    Clear", kMuted, 0.92f); ly += kRowStep;
    char zbuf[32]{};
    std::snprintf(zbuf, sizeof(zbuf), "[Whl]  Zoom %.1fx", static_cast<double>(g_zoom));
    appendText(out, lx, ly, zbuf, g_zoom > 1.01f ? kTacticalColors[0] : kMuted, 0.95f); ly += kRowStep;
    appendText(out, lx, ly, "[0]    Reset", kMuted, 0.90f);
  }
}

// ------------------------------------------------------------- class table
// The class name/letter and the class's BASE max health. Max health is a class
// property, not a demo reading: TF2 does not replicate it, and deriving it from
// observed health would make overheal invisible on every frame below max.
struct ClassRow {
  std::int32_t id;
  const char* name;
  const char* letter;
  std::int32_t maxHealth;
};
constexpr ClassRow kClasses[] = {
  // [S] tf_shareddefs.h:203-213 (TFClassType)
  {1, "scout", "sc", 125},
  {2, "sniper", "sn", 125},
  {3, "soldier", "so", 200},
  {4, "demoman", "de", 175},
  {5, "medic", "me", 150},
  {6, "heavy", "he", 300},
  {7, "pyro", "py", 175},
  {8, "spy", "sp", 125},
  {9, "engineer", "en", 125},
};

const ClassRow* classRow(std::int32_t id) {
  for (const ClassRow& row : kClasses) if (row.id == id) return &row;
  return nullptr;
}

// ------------------------------------------------------------- primitive aid
void appendRect(std::vector<Renderer::HudPrimitive>& out, float x, float y,
    float w, float h, const Rgb& colour, float alpha) {
  if (w <= 0.0f || h <= 0.0f) return;
  Renderer::HudPrimitive primitive;
  primitive.kind = Renderer::HudPrimitiveKind::Rect;
  primitive.x = x;
  primitive.y = y;
  primitive.w = w;
  primitive.h = h;
  primitive.colour[0] = colour.r;
  primitive.colour[1] = colour.g;
  primitive.colour[2] = colour.b;
  primitive.colour[3] = alpha;
  primitive.filled = true;
  primitive.scale = 1.0f;
  out.push_back(std::move(primitive));
}

// Text is ALWAYS ASCII here and always scale 1 (the 8x8 font cell), because the
// panel is a fixed-width table: a proportional path would make the HP column
// move with the name, and the gate reads the column, not the name.
void appendText(std::vector<Renderer::HudPrimitive>& out, float x, float y,
    const std::string& text, const Rgb& colour, float alpha) {
  if (text.empty()) return;
  Renderer::HudPrimitive primitive;
  primitive.kind = Renderer::HudPrimitiveKind::Text;
  primitive.x = x;
  primitive.y = y;
  primitive.w = static_cast<float>(text.size()) * 8.0f;
  primitive.h = 8.0f;
  primitive.colour[0] = colour.r;
  primitive.colour[1] = colour.g;
  primitive.colour[2] = colour.b;
  primitive.colour[3] = alpha;
  primitive.filled = false;
  primitive.text = text;
  primitive.scale = 1.0f;
  out.push_back(std::move(primitive));
}

std::string asciiProject(const std::string& text, std::size_t maxChars) {
  std::string out;
  for (unsigned char c : text) {
    if (c < 0x20 || c > 0x7E) {
      out.push_back('?');
    } else {
      out.push_back(static_cast<char>(c));
    }
    if (out.size() >= maxChars) break;
  }
  return out;
}

// ---------------------------------------------------- class-icon mosaic cells
// The class portraits are a VTF decode into an 8x8 grid of cells, so this type
// survives the basemap move: the MAP is a texture now (map_basemap.h), the tiny
// class chips are still box runs (the HUD has no per-primitive texture atlas).
struct MosaicCell {
  int x = 0;
  int y = 0;
  int w = 1;
  int h = 1;
  std::uint32_t rgb = 0;
};

// ------------------------------------------------------------ class icons
// The chain is the product's own AssetStoreChain over the same *_dir.vpk files,
// not a second lookup: material_slot_resolution.h:119-151 is the pattern (VMT ->
// baseTexture -> VTF -> decode). The candidate stems are the VGUI class-icon
// families Source HUDs use; whichever instance this install has wins, and the
// trace names the one that resolved so a reader can tell 'no icon' from
// 'looked in the wrong place'.
struct ClassIcon {
  bool tried = false;
  bool resolved = false;
  std::string reason = "not-tried";
  std::string stem;
  std::string vtfPath;
  std::vector<MosaicCell> cells;
};
std::array<ClassIcon, 10> g_classIcons;
std::unique_ptr<AssetStoreChain> g_chain;
std::string g_chainReason = "not-built";

bool ensureChain() {
  if (g_chain) return true;
  if (g_tfRoot.empty()) { g_chainReason = "no-tf-root"; return false; }
  std::error_code error;
  const std::filesystem::path root = std::filesystem::u8path(g_tfRoot);
  if (!std::filesystem::is_directory(root, error)) { g_chainReason = "tf-root-missing"; return false; }
  auto chain = std::make_unique<AssetStoreChain>(root);
  std::vector<std::filesystem::path> archives;
  for (std::filesystem::directory_iterator it(root, error), end; !error && it != end; it.increment(error)) {
    if (!it->is_regular_file(error)) continue;
    const std::string name = it->path().filename().string();
    if (name.size() < 8 || name.compare(name.size() - 8, 8, "_dir.vpk") != 0) continue;
    archives.push_back(it->path());
  }
  std::sort(archives.begin(), archives.end());
  for (const std::filesystem::path& archivePath : archives) {
    auto archive = std::make_shared<VpkArchive>();
    std::string openError;
    if (!archive->open(archivePath, &openError)) continue;
    chain->addArchive(archive, archivePath);
  }
  if (chain->archiveCount() == 0) { g_chainReason = "no-archives"; return false; }
  g_chain = std::move(chain);
  g_chainReason = "ok";
  return true;
}

const char* classStem(std::int32_t cls) {
  const ClassRow* row = classRow(cls);
  return row ? row->name : "";
}

// [S] tf_shareddefs.cpp:1861-1905: scoreboard / class_icons stems use "demo"
// for TF_CLASS_DEMOMAN, whereas g_pszItemClassImagesRed (:1907-1928) uses "demoman".
const char* classIconShortStem(std::int32_t cls) {
  if (cls == 4) return "demo";
  return classStem(cls);
}

void resolveClassIcon(std::int32_t cls) {
  if (cls < 1 || cls > 9) return;
  ClassIcon& icon = g_classIcons[static_cast<std::size_t>(cls)];
  if (icon.tried) return;
  icon.tried = true;
  if (!ensureChain()) { icon.reason = g_chainReason; return; }
  const std::string name = classStem(cls);
  const std::string shortName = classIconShortStem(cls);
  if (name.empty()) { icon.reason = "no-class-name"; return; }
  // [S] tf_shareddefs.cpp:1907-1928 (class_portraits/<name>, also overridden by
  // community HUDs), tf_teamstatus.cpp:194 (<name>_alpha), tf_shareddefs.cpp:1861-1882
  // (../hud/leaderboard_class_<short>), tf_shareddefs.cpp:1884-1905 (class_icons/
  // class_icon_orange_<short>). VGUI resolves relative paths under materials/vgui/.
  const std::array<std::string, 4> stems = {
    "materials/vgui/class_portraits/" + name,
    "materials/vgui/class_portraits/" + name + "_alpha",
    "materials/hud/leaderboard_class_" + shortName,
    "materials/vgui/class_icons/class_icon_orange_" + shortName,
  };
  for (const std::string& stem : stems) {
    const std::string vmtPath = VmtParser::resourcePath(stem, ".vmt");
    const AssetLookup vmt = g_chain->lookup(vmtPath);
    if (!vmt.found() || vmt.bytes.empty()) continue;
    VmtMaterial material;
    if (!VmtParser::parse(std::string(vmt.bytes.begin(), vmt.bytes.end()), material,
          [&](const std::string& resource) { return g_chain->lookup(resource).bytes; })) continue;
    const std::string& base = material.baseTexture.empty() ? material.fallbackBaseTexture
        : material.baseTexture;
    if (base.empty()) continue;
    const std::string vtfPath = VmtParser::resourcePath(base, ".vtf");
    const AssetLookup vtf = g_chain->lookup(vtfPath);
    if (!vtf.found() || vtf.bytes.empty()) continue;
    VtfTexture texture;
    if (!texture.parse(vtf.bytes)) continue;
    std::string decodeError;
    const std::vector<std::uint8_t> rgba = texture.decodeRgba(vtf.bytes, &decodeError);
    const int width = static_cast<int>(texture.header().width);
    const int height = static_cast<int>(texture.header().height);
    if (rgba.size() < static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4
        || width <= 0 || height <= 0) continue;
    // Downsample to an 8x8 alpha-weighted average: the chip is 16 px, so this is
    // 2 px per cell and the icon reads as the same silhouette at panel scale.
    std::vector<std::uint32_t> grid(static_cast<std::size_t>(kIconGrid) * kIconGrid, 0);
    std::vector<std::uint8_t> alpha(static_cast<std::size_t>(kIconGrid) * kIconGrid, 0);
    for (int gy = 0; gy < kIconGrid; ++gy) {
      for (int gx = 0; gx < kIconGrid; ++gx) {
        const int x0 = gx * width / kIconGrid;
        const int x1 = std::max(x0 + 1, (gx + 1) * width / kIconGrid);
        const int y0 = gy * height / kIconGrid;
        const int y1 = std::max(y0 + 1, (gy + 1) * height / kIconGrid);
        double r = 0.0, g = 0.0, b = 0.0, a = 0.0;
        int count = 0;
        for (int y = y0; y < y1; ++y) {
          for (int x = x0; x < x1; ++x) {
            const std::size_t at = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width)
                + static_cast<std::size_t>(x)) * 4;
            const double pxAlpha = rgba[at + 3] / 255.0;
            r += rgba[at + 0] * pxAlpha;
            g += rgba[at + 1] * pxAlpha;
            b += rgba[at + 2] * pxAlpha;
            a += pxAlpha;
            ++count;
          }
        }
        if (count == 0 || a <= 0.0) continue;
        const int gr = static_cast<int>(r / a + 0.5);
        const int gg = static_cast<int>(g / a + 0.5);
        const int gb = static_cast<int>(b / a + 0.5);
        const std::size_t at = static_cast<std::size_t>(gy) * kIconGrid + static_cast<std::size_t>(gx);
        grid[at] = (static_cast<std::uint32_t>(std::min(gr, 255)) << 16)
            | (static_cast<std::uint32_t>(std::min(gg, 255)) << 8)
            | static_cast<std::uint32_t>(std::min(gb, 255));
        alpha[at] = static_cast<std::uint8_t>(std::min(255.0, a / count * 255.0));
      }
    }
    std::vector<MosaicCell> cells;
    for (int gy = 0; gy < kIconGrid; ++gy) {
      for (int gx = 0; gx < kIconGrid; ++gx) {
        const std::size_t at = static_cast<std::size_t>(gy) * kIconGrid + static_cast<std::size_t>(gx);
        if (alpha[at] < 128) continue;
        MosaicCell cell;
        cell.x = gx;
        cell.y = gy;
        cell.w = 1;
        cell.h = 1;
        cell.rgb = grid[at];
        cells.push_back(cell);
      }
    }
    if (cells.empty()) continue;
    icon.resolved = true;
    icon.reason = "ok";
    icon.stem = stem;
    icon.vtfPath = vtfPath;
    icon.cells = std::move(cells);
    return;
  }
  icon.reason = "no-candidate-vmt";
}

// --------------------------------------------------------------- death table
// player_death carries userid; the userinfo table carries userid -> entity. The
// countdown therefore starts from the demo's own event, never from 'the health
// went to zero at some tick', and a player with no event gets no countdown
// (deadSince=-1) instead of a made-up one.
struct DeathTable {
  const DemoNetworkSummary* summary = nullptr;
  std::size_t scanned = 0;
  std::int32_t serverNow = std::numeric_limits<std::int32_t>::min();
  std::unordered_map<std::uint32_t, std::int32_t> deathTick;
  std::unordered_map<std::uint32_t, std::int32_t> spawnTick;
};
DeathTable g_deaths;

std::string eventField(const DemoGameEvent& event, const char* name) {
  for (const auto& field : event.fields) if (field.first == name) return field.second;
  return std::string();
}

std::int32_t eventIntField(const DemoGameEvent& event, const char* name) {
  const std::string text = eventField(event, name);
  if (text.empty()) return -1;
  char* end = nullptr;
  const long long value = std::strtoll(text.c_str(), &end, 10);
  if (!end || *end != '\0' || value < 0 || value > 0x7FFFFFFF) return -1;
  return static_cast<std::int32_t>(value);
}

void updateDeathTable(const DemoNetworkSummary& summary, std::int32_t serverNow) {
  if (g_deaths.summary != &summary || serverNow < g_deaths.serverNow) {
    g_deaths = DeathTable{};
    g_deaths.summary = &summary;
  }
  if (serverNow <= g_deaths.serverNow) {
    g_deaths.serverNow = serverNow;
    return;
  }
  while (g_deaths.scanned < summary.gameEvents.size()) {
    const DemoGameEvent& event = summary.gameEvents[g_deaths.scanned];
    if (event.tick > serverNow) break;
    if (event.name == "player_death") {
      const std::int32_t victim = eventIntField(event, "userid");
      const std::int32_t userid = victim >= 0 ? victim : eventIntField(event, "victim");
      if (userid >= 0) g_deaths.deathTick[static_cast<std::uint32_t>(userid)] = event.tick;
    } else if (event.name == "player_spawn") {
      const std::int32_t userid = eventIntField(event, "userid");
      if (userid >= 0) g_deaths.spawnTick[static_cast<std::uint32_t>(userid)] = event.tick;
    }
    ++g_deaths.scanned;
  }
  g_deaths.serverNow = serverNow;
}

// ------------------------------------------------------------- entity reads
const EntityPropertyValue* findNamed(const EntityState& state, std::string_view token) {
  const EntityPropertyValue* exact = nullptr;
  const EntityPropertyValue* dotted = nullptr;
  for (const auto& entry : state.properties) {
    const std::string& key = entry.first;
    if (key == token) {
      exact = &entry.second;
    } else if (key.size() > token.size()
        && key[key.size() - token.size() - 1] == '.'
        && key.compare(key.size() - token.size(), token.size(), token.data(), token.size()) == 0) {
      dotted = &entry.second;
    }
  }
  return exact ? exact : dotted;
}

bool readInt(const EntityState& state, std::string_view key, std::int32_t& out) {
  const EntityPropertyValue* value = findNamed(state, key);
  if (!value || value->type != SendPropType::Int) return false;
  if (value->intValue < std::numeric_limits<std::int32_t>::min()
      || value->intValue > std::numeric_limits<std::int32_t>::max()) return false;
  out = static_cast<std::int32_t>(value->intValue);
  return true;
}

// A player carries m_vecOrigin in more than one slot and the slots are not
// equally fresh (demo_header.h:92-108 explains the stamp). The freshest slot
// wins, which is the same ranking entity_model.cpp's preferCandidate applies.
bool readPosition(const EntityState& state, float& x, float& y) {
  static constexpr std::string_view kSuffix = ".m_vecOrigin";
  const EntityPropertyValue* best = nullptr;
  for (const auto& entry : state.properties) {
    const std::string& key = entry.first;
    const bool matches = key == "m_vecOrigin"
        || (key.size() > kSuffix.size()
            && key.compare(key.size() - kSuffix.size(), kSuffix.size(),
                           kSuffix.data(), kSuffix.size()) == 0);
    if (!matches) continue;
    const EntityPropertyValue& value = entry.second;
    if (value.type != SendPropType::Vector && value.type != SendPropType::VectorXY) continue;
    if (!std::isfinite(value.x) || !std::isfinite(value.y)) continue;
    if (!best || value.lastWriteTick > best->lastWriteTick) best = &value;
  }
  if (!best) return false;
  x = best->x;
  y = best->y;
  return true;
}

bool readYaw(const EntityState& state, float& yawDegrees) {
  const EntityPropertyValue* angles = findNamed(state, "m_angEyeAngles");
  if (angles && (angles->type == SendPropType::Vector || angles->type == SendPropType::VectorXY)
      && std::isfinite(angles->y)) {
    yawDegrees = angles->y;
    return true;
  }
  const EntityPropertyValue* yaw = findNamed(state, "m_angEyeAngles[1]");
  if (yaw && (yaw->type == SendPropType::Float || yaw->type == SendPropType::Int)) {
    yawDegrees = yaw->type == SendPropType::Int ? static_cast<float>(yaw->intValue) : yaw->x;
    return std::isfinite(yawDegrees);
  }
  const EntityPropertyValue* rotation = findNamed(state, "m_angRotation");
  if (rotation && (rotation->type == SendPropType::Vector || rotation->type == SendPropType::VectorXY)
      && std::isfinite(rotation->y)) {
    yawDegrees = rotation->y;
    return true;
  }
  const EntityPropertyValue* rotYaw = findNamed(state, "m_angRotation[1]");
  if (rotYaw && (rotYaw->type == SendPropType::Float || rotYaw->type == SendPropType::Int)) {
    yawDegrees = rotYaw->type == SendPropType::Int ? static_cast<float>(rotYaw->intValue) : rotYaw->x;
    return std::isfinite(yawDegrees);
  }
  return false;
}

}  // namespace

namespace {

// ------------------------------------------------------------------ layout
// The panel is 250 x 250 pinned to the top-right corner with a CONSTANT pixel
// margin (user decision m08430: on resize the margin is kept and the size stays
// 250). The margin is the one the old 160px panel used (12 px, main_hud.cpp:978
// kHudPanelSafeInset), so replacing it does not move the panel.
struct LayoutPanel {
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;
  int side = 0;
  int mapX = 0;
  int mapY = 0;
  int mapW = 0;
  int mapH = 0;
  int mapSide = 0;
  bool valid = false;
  std::string reason = "not-placed";
};

LayoutPanel placeMinimap(int clientW, int clientH, const RECT& sceneViewport) {
  LayoutPanel panel;
  if (clientW <= 0 || clientH <= 0) { panel.reason = "no-client"; return panel; }
  const LONG sceneWidth = sceneViewport.right - sceneViewport.left;
  const LONG sceneHeight = sceneViewport.bottom - sceneViewport.top;
  const bool centered = sceneWidth > 0 && sceneHeight > 0;
  if (centered) {
    // Fill 94% width x 92% height of the workspace viewport (rectangular, not square).
    const int pw = static_cast<int>(sceneWidth * 0.94);
    const int ph = static_cast<int>(sceneHeight * 0.92);
    if (pw < kMinPanel || ph < kMinPanel) { panel.reason = "panel-too-small"; return panel; }
    panel.w = pw;
    panel.h = ph;
    panel.side = std::min(pw, ph);
    panel.x = sceneViewport.left + (sceneWidth - pw) / 2;
    panel.y = sceneViewport.top + (sceneHeight - ph) / 2;
    panel.mapX = panel.x + kBorder + kMapInset;
    panel.mapY = panel.y + kBorder + kMapInset;
    panel.mapW = pw - 2 * (kBorder + kMapInset);
    panel.mapH = ph - 2 * (kBorder + kMapInset);
    panel.mapSide = std::min(panel.mapW, panel.mapH);
    panel.valid = panel.mapW > 0 && panel.mapH > 0;
    panel.reason = panel.valid ? "ok" : "map-area-empty";
    return panel;
  }
  int side = kPanelSide;
  if (clientW - 2 * kMargin < side) side = clientW - 2 * kMargin;
  if (clientH - 2 * kMargin < side) side = clientH - 2 * kMargin;
  if (side < kMinPanel) { panel.reason = "panel-too-small"; return panel; }
  panel.w = side;
  panel.h = side;
  panel.side = side;
  panel.x = clientW - kMargin - side;
  panel.y = clientH - kMargin - side;
  panel.mapX = panel.x + kBorder + kMapInset;
  panel.mapY = panel.y + kBorder + kMapInset;
  panel.mapW = side - 2 * (kBorder + kMapInset);
  panel.mapH = side - 2 * (kBorder + kMapInset);
  panel.mapSide = panel.mapW;
  panel.valid = panel.mapSide > 0;
  panel.reason = panel.valid ? "ok" : "map-area-empty";
  return panel;
}

struct TeamRect {
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;
  int rows = 0;
};

// THE ALIGNMENT RULE (user decision 2026-11-17: the red and blue sides must
// line up, with time and score at the top centre). OLD LAYOUT: RED at y=96
// under the live readout, BLU at y=274 under the top-right 250px minimap -- a
// 178px difference the user read as the two sides not being aligned. NEW
// LAYOUT: both rosters share y, width and height and are mirrored about the
// client centre: RED.x = kMargin, BLU.x = clientW - kMargin - width, and both
// start at y = kMargin + kRosterTopBelowReadout (96, the readout's bottom edge
// 84 plus kMargin; the readout still owns the band above them). The caller
// passes a COMMON row count (the larger team) so the panels are identical even
// when one team has more players; each panel draws only its own rows and the
// difference is background. Height still clamps to the window, and compose
// drops the map when it would intersect either panel -- never an overlap.
TeamRect placeTeam(bool blu, int clientW, int clientH, int rowCount) {
  TeamRect rect;
  if (clientW <= 0 || clientH <= 0) return rect;
  int width = kTeamWidth;
  const int maxWidth = (clientW - 3 * kMargin) / 2;
  if (maxWidth < width) width = maxWidth;
  if (width < 80) return rect;
  rect.w = width;
  rect.x = blu ? (clientW - kMargin - width) : kMargin;
  rect.y = kMargin + kRosterTopBelowReadout;
  const int available = clientH - rect.y - kMargin;
  int rows = rowCount;
  const int maxRows = (available - kTeamHeader) / kTeamRow;
  if (rows > maxRows) rows = maxRows;
  if (rows < 0) rows = 0;
  rect.rows = rows;
  rect.h = kTeamHeader + rows * kTeamRow;
  if (rect.h > available) rect.h = available < 0 ? 0 : available;
  return rect;
}

// Strict overlap: touching edges do NOT count, matching the gate's overlaps
// helper. A panel that ends exactly where another rectangle begins is legal.
bool rectsOverlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
  if (aw <= 0 || ah <= 0 || bw <= 0 || bh <= 0) return false;
  return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

struct RowView {
  std::int32_t entity = -1;
  std::int32_t cls = 0;
  std::int32_t team = 0;
  std::string name;
  bool nameKnown = false;
  std::int32_t health = 0;
  std::int32_t maxHealth = 0;
  std::int32_t overheal = 0;
  bool alive = true;
  int deadSeconds = -1;
  int slot = 0;
};

std::string numberText(std::int32_t value) {
  char buffer[24]{};
  std::snprintf(buffer, sizeof(buffer), "%d", value);
  return std::string(buffer);
}

}  // namespace

// ------------------------------------------------------------ build input
OverviewInput mapOverviewBuildInput(const std::vector<EntityState>& states,
    const DemoNetworkSummary& summary, const std::string& mapName,
    int clientWidth, int clientHeight, std::int32_t tick, double tickRate,
    const DemoRecordingClassification* recordingOverride) {
  OverviewInput input;
  input.mapName = mapName;
  input.clientWidth = clientWidth;
  input.clientHeight = clientHeight;
  input.tick = tick;
  input.tickRate = tickRate > 0.0 ? tickRate : 66.6666667;
  input.snapshotEntities = states.size();
  input.serverTick = summary.firstDataEntryTick >= 0
      ? summary.firstDataEntryTick + tick : tick;
  // The userinfo string table is the only place a demo carries a name
  // (demo_header.h:587-611). One entry per client slot; entity == slot + 1.
  static thread_local const DemoNetworkSummary* s_moSummaryPtr = nullptr;
  static thread_local std::size_t s_moSchemaCount = static_cast<std::size_t>(-1);
  static thread_local std::size_t s_moUserInfoCount = static_cast<std::size_t>(-1);
  static thread_local const DemoUserInfoEntry* s_moUserInfoData = nullptr;
  static thread_local std::unordered_map<std::uint32_t, const DemoUserInfoEntry*> s_moByEntity;
  static thread_local DemoRecordingClassification s_moRecording{};
  static thread_local std::vector<std::uint8_t> s_moPlayerClassMask;
  const DemoUserInfoEntry* curUiData = summary.userInfos.empty() ? nullptr : summary.userInfos.data();
  if (s_moSummaryPtr != &summary || s_moSchemaCount != summary.serverClassSchemas.size()
      || s_moUserInfoCount != summary.userInfos.size() || s_moUserInfoData != curUiData) {
    s_moSummaryPtr = &summary;
    s_moSchemaCount = summary.serverClassSchemas.size();
    s_moUserInfoCount = summary.userInfos.size();
    s_moUserInfoData = curUiData;
    s_moByEntity.clear();
    for (const DemoUserInfoEntry& entry : summary.userInfos) {
      s_moByEntity[entry.entityIndex] = &entry;
    }
    s_moRecording = classifyDemoRecording({}, summary);
    std::size_t maxCid = 0;
    for (const ServerClassSchema& schema : summary.serverClassSchemas) {
      if (static_cast<std::size_t>(schema.id) + 1u > maxCid) maxCid = static_cast<std::size_t>(schema.id) + 1u;
    }
    s_moPlayerClassMask.assign(maxCid, 0u);
    for (const ServerClassSchema& schema : summary.serverClassSchemas) {
      if (schema.name.empty() || schema.name.find("Player") != std::string::npos) {
        s_moPlayerClassMask[schema.id] = 1u;
      }
    }
  }
  const auto& byEntity = s_moByEntity;
  const DemoRecordingClassification& recording =
      recordingOverride != nullptr ? *recordingOverride : s_moRecording;
  const auto& playerClassMask = s_moPlayerClassMask;
  const std::size_t maxClassId = playerClassMask.size();
  updateDeathTable(summary, input.serverTick);
  for (std::size_t index = 1; index < states.size(); ++index) {
    const EntityState& state = states[index];
    if (state.properties.empty()) continue;
    if (maxClassId > 0 && state.classId >= 0
        && static_cast<std::size_t>(state.classId) < maxClassId
        && playerClassMask[static_cast<std::size_t>(state.classId)] == 0u) continue;
    std::int32_t team = 0;
    if (!readInt(state, "m_iTeamNum", team)) continue;
    if (team != 2 && team != 3) continue;
    std::int32_t cls = 0;
    if (!readInt(state, "m_iClass", cls)) continue;
    if (cls < 1 || cls > 9) continue;
    OverviewPlayer player;
    player.entity = static_cast<std::int32_t>(index);
    player.team = team;
    player.cls = cls;
    const ClassRow* row = classRow(cls);
    player.maxHealth = row ? row->maxHealth : 125;
    std::int32_t health = 0;
    player.healthKnown = readInt(state, "m_iHealth", health);
    if (player.healthKnown) player.health = health;
    std::int32_t lifeState = 0;
    const bool lifeKnown = readInt(state, "m_lifeState", lifeState);
    player.alive = (!player.healthKnown || player.health > 0) && (!lifeKnown || lifeState != 2);
    player.positionKnown = readPosition(state, player.x, player.y);
    player.yawKnown = readYaw(state, player.yawDegrees);
    player.inPvs = !isEntityCulledOutOfPvs(recording, summary, index, input.serverTick, nullptr, &states);
    const auto nameFound = byEntity.find(static_cast<std::uint32_t>(index));
    if (nameFound != byEntity.end() && nameFound->second && !nameFound->second->name.empty()) {
      player.name = asciiProject(nameFound->second->name, 18);
      player.nameKnown = true;
      const auto death = g_deaths.deathTick.find(nameFound->second->userId);
      if (death != g_deaths.deathTick.end()) {
        const auto spawn = g_deaths.spawnTick.find(nameFound->second->userId);
        if (spawn == g_deaths.spawnTick.end() || spawn->second <= death->second) {
          player.deathKnown = true;
          player.deathServerTick = death->second;
        }
      }
    }
    input.players.push_back(std::move(player));
  }
  return input;
}

// --------------------------------------------------------------- compose
OverviewDraw mapOverviewCompose(HWND window, const OverviewInput& input,
    Renderer* renderer) {
  OverviewDraw draw;
  draw.open = g_open;
  draw.mapName = input.mapName;
  if (!g_open) {
    draw.reason = "closed";
    // Non-empty on purpose: hudApplyLive folds this signature into the publish
    // key, and an empty one on the closing frame would leave the last painted
    // panel on screen with nothing scheduled to remove it.
    draw.signature = "overview-closed";
    return draw;
  }
  int clientW = input.clientWidth;
  int clientH = input.clientHeight;
  if ((clientW <= 0 || clientH <= 0) && window) {
    RECT client{};
    if (GetClientRect(window, &client)) {
      clientW = static_cast<int>(client.right - client.left);
      clientH = static_cast<int>(client.bottom - client.top);
    }
  }
  draw.screenX = 0;
  draw.screenY = 0;
  draw.screenSide = 0;
  draw.reason = "no-client";
  if (clientW <= 0 || clientH <= 0) return draw;
  const LayoutPanel panel = placeMinimap(clientW, clientH, input.sceneViewport);
  draw.screenX = panel.x;
  draw.screenY = panel.y;
  draw.screenSide = panel.side;
  draw.border = kBorder;
  draw.mapX = panel.mapX;
  draw.mapY = panel.mapY;
  draw.mapSide = panel.mapSide;
  draw.panelW = kTeamWidth;
  draw.panelHeader = kTeamHeader;
  draw.panelRow = kTeamRow;
  // The readout block, straight from the caller: this is the rectangle the
  // collision rule above tests, and publishing it lets the gate assert the
  // pairwise non-intersection without re-deriving main_hud's constants.
  draw.readoutX = input.readoutX;
  draw.readoutY = input.readoutY;
  draw.readoutW = input.readoutW;
  draw.readoutH = input.readoutH;
  // 'no-client' is the placeholder set above; past the client check the compose
  // either placed the panel (ok) or has a reason of its own. Leaving the label at
  // no-client would make every trace claim the window had no client area.
  draw.reason = panel.valid ? "ok" : panel.reason;
  // Counts that a gate compares instead of recounting: a hidden player is not
  // part of any panel or map, and saying so once is cheaper than making a reader
  // wonder why the row count changed.
  std::vector<const OverviewPlayer*> visible;
  draw.playersTotal = static_cast<int>(input.players.size());
  for (const OverviewPlayer& player : input.players) {
    if (player.entity == g_hiddenEntity) { ++draw.playersHidden; continue; }
    visible.push_back(&player);
  }
  draw.playersShown = static_cast<int>(visible.size());
  // Rows: RED left, BLU right, each sorted class-then-name so the same roster
  // draws the same order on every frame (a stable sort on the pair, not the tick).
  std::vector<const OverviewPlayer*> red;
  std::vector<const OverviewPlayer*> blu;
  for (const OverviewPlayer* player : visible) {
    if (player->team == 2) red.push_back(player);
    else if (player->team == 3) blu.push_back(player);
    else ++draw.rowsSkipped;
  }
  const auto rowOrder = [](const OverviewPlayer* left, const OverviewPlayer* right) {
    if (left->cls != right->cls) return left->cls < right->cls;
    return left->name < right->name;
  };
  std::stable_sort(red.begin(), red.end(), rowOrder);
  std::stable_sort(blu.begin(), blu.end(), rowOrder);
  // A COMMON row count keeps the two panels exactly the same height even when
  // one team has fewer players (the user asked for the two sides to line up).
  // Each panel still draws only its own rows; the extra slots are background.
  const int commonRows = static_cast<int>(std::max(red.size(), blu.size()));
  const bool centered = input.sceneViewport.right > input.sceneViewport.left
    && input.sceneViewport.bottom > input.sceneViewport.top;
  const TeamRect redRect = centered ? TeamRect{} : placeTeam(false, clientW, clientH, commonRows);
  const TeamRect bluRect = centered ? TeamRect{} : placeTeam(true, clientW, clientH, commonRows);
  draw.redX = redRect.x;
  draw.redY = redRect.y;
  draw.redW = redRect.w;
  draw.redH = redRect.h;
  draw.bluX = bluRect.x;
  draw.bluY = bluRect.y;
  draw.bluW = bluRect.w;
  draw.bluH = bluRect.h;
  draw.rowsRed = redRect.rows;
  draw.rowsBlu = bluRect.rows;
  std::vector<Renderer::HudPrimitive>& out = draw.primitives;
  // ------------------------------------------------ map: overlap rule (general)
  // The map is drawn only when its square does not intersect the live readout
  // block or either roster. This is not a 320x240 special case: the same test
  // runs at every size, and a small window fails it because a 177px square at
  // the bottom-right corner cannot clear rosters that start at y=96. When it
  // fails the map is not drawn AT ALL (no half state): panelPrimitives stays 0
  // and the reason is 'no-room'. The readout rect is the caller's (0,0,0,0
  // means it did not say, and then the header takes no part in the test).
  const int headerX = input.readoutX;
  const int headerY = input.readoutY;
  const int headerW = input.readoutW;
  const int headerH = input.readoutH;
  const bool mapVisible = panel.valid
      && !rectsOverlap(panel.x, panel.y, panel.w, panel.h, headerX, headerY, headerW, headerH)
      && !rectsOverlap(panel.x, panel.y, panel.w, panel.h, redRect.x, redRect.y, redRect.w, redRect.h)
      && !rectsOverlap(panel.x, panel.y, panel.w, panel.h, bluRect.x, bluRect.y, bluRect.w, bluRect.h);
  const std::string dropReason = panel.valid ? std::string("no-room") : panel.reason;
  draw.panelPrimitives = 0;
  // ------------------------------------------------------------- map area
  if (mapVisible) {
    draw.panelPrimitives = 2;
    const std::size_t frameIndex = out.size();
    appendRect(out, static_cast<float>(panel.x), static_cast<float>(panel.y),
      static_cast<float>(panel.w), static_cast<float>(panel.h), kFrame);
    appendRect(out, static_cast<float>(panel.x + kBorder), static_cast<float>(panel.y + kBorder),
      static_cast<float>(panel.w - 2 * kBorder),
      static_cast<float>(panel.h - 2 * kBorder), kImageBg);
    // The basemap view is the only source of the image AND of the mapping, so
    // 'the picture' and 'where the players are' can never disagree: both come
    // out of the same boundary extents (map_basemap.h:12-22, mapview.js).
    const BasemapView view = basemapLoad(input.mapName, renderer);
    draw.basemapReady = view.ready;
    draw.basemapReason = view.reason;
    draw.basemapSource = view.sourceKey;
    draw.basemapPath = view.imagePath;
    draw.basemapFormat = view.format;
    draw.basemapRule = view.resolveRule;
    draw.basemapExact = view.exact;
    draw.basemapW = view.imageWidth;
    draw.basemapH = view.imageHeight;
    draw.basemapAspectDeviation = view.aspectDeviationPercent;
    draw.basemapSampler = view.sampler;
    draw.basemapMips = view.mipLevels;
    draw.basemapDecodeMs = view.decodeMs;
    draw.basemapUploadMs = view.uploadMs;
    if (view.bounds.valid) {
      const double worldW = view.bounds.maxX - view.bounds.minX;
      const double worldH = view.bounds.maxY - view.bounds.minY;
      draw.boundsMinX = static_cast<float>(view.bounds.minX);
      draw.boundsMinY = static_cast<float>(view.bounds.minY);
      draw.boundsMaxX = static_cast<float>(view.bounds.maxX);
      draw.boundsMaxY = static_cast<float>(view.bounds.maxY);
      if (worldW > 0.0 && worldH > 0.0 && panel.mapW > 0 && panel.mapH > 0) {
        const double fit = std::min(static_cast<double>(panel.mapW) / worldW,
                                    static_cast<double>(panel.mapH) / worldH);
        draw.mappingValid = true;
        draw.mappingReason = "ok";
        draw.scale = static_cast<float>(fit);
        draw.imageW = static_cast<int>(std::lround(worldW * fit));
        draw.imageH = static_cast<int>(std::lround(worldH * fit));
        draw.imageX = panel.mapX + (panel.mapW - draw.imageW) / 2;
        draw.imageY = panel.mapY + (panel.mapH - draw.imageH) / 2;
        draw.offsetX = static_cast<float>(draw.imageX - view.bounds.minX * fit);
        draw.offsetY = static_cast<float>(draw.imageY + view.bounds.maxY * fit);
        draw.textureX = draw.imageX;
        draw.textureY = draw.imageY;
        draw.textureW = draw.imageW;
        draw.textureH = draw.imageH;
        if (view.imageWidth > 0 && view.imageHeight > 0 && draw.imageW > 0 && draw.imageH > 0) {
          const double imageAspect = static_cast<double>(view.imageWidth)
              / static_cast<double>(view.imageHeight);
          const double rectAspect = static_cast<double>(draw.imageW)
              / static_cast<double>(draw.imageH);
          if (imageAspect > rectAspect) {
            draw.textureH = static_cast<int>(std::lround(draw.imageW / imageAspect));
          } else if (imageAspect < rectAspect) {
            draw.textureW = static_cast<int>(std::lround(draw.imageH * imageAspect));
          }
          draw.textureX = draw.imageX + (draw.imageW - draw.textureW) / 2;
          draw.textureY = draw.imageY + (draw.imageH - draw.textureH) / 2;
        }
        if (g_lastStrokeMap != input.mapName) {
          g_lastStrokeMap = input.mapName;
          g_tacticalStrokes.clear();
          g_drawingStroke = false;
          g_zoom = 1.0f;
          g_panCenterU = 0.5f;
          g_panCenterV = 0.5f;
          ++g_strokeVersion;
          ++g_revision;
        }
        float uvU0 = 0.0f, uvV0 = 0.0f, uvU1 = 1.0f, uvV1 = 1.0f;
        currentUvWindow(uvU0, uvV0, uvU1, uvV1);
        g_lastTransformValid = true;
        g_lastWorldMinX = static_cast<float>(view.bounds.minX);
        g_lastWorldMaxX = static_cast<float>(view.bounds.maxX);
        g_lastWorldMinY = static_cast<float>(view.bounds.minY);
        g_lastWorldMaxY = static_cast<float>(view.bounds.maxY);
        g_lastU0 = uvU0; g_lastV0 = uvV0; g_lastU1 = uvU1; g_lastV1 = uvV1;
        g_lastTexX = (view.ready && draw.textureW > 0) ? draw.textureX : draw.imageX;
        g_lastTexY = (view.ready && draw.textureH > 0) ? draw.textureY : draw.imageY;
        g_lastTexW = (view.ready && draw.textureW > 0) ? draw.textureW : draw.imageW;
        g_lastTexH = (view.ready && draw.textureH > 0) ? draw.textureH : draw.imageH;
        if (view.ready && renderer && draw.textureW > 0 && draw.textureH > 0) {
          auto& border = out[frameIndex];
          border.x = static_cast<float>(draw.textureX - kBorder);
          border.y = static_cast<float>(draw.textureY - kBorder);
          border.w = static_cast<float>(draw.textureW + 2 * kBorder);
          border.h = static_cast<float>(draw.textureH + 2 * kBorder);
          auto& background = out[frameIndex + 1];
          background.x = static_cast<float>(draw.textureX);
          background.y = static_cast<float>(draw.textureY);
          background.w = static_cast<float>(draw.textureW);
          background.h = static_cast<float>(draw.textureH);
          Renderer::HudPrimitive image;
          image.kind = Renderer::HudPrimitiveKind::Image;
          image.x = static_cast<float>(draw.textureX);
          image.y = static_cast<float>(draw.textureY);
          image.w = static_cast<float>(draw.textureW);
          image.h = static_cast<float>(draw.textureH);
          image.colour[0] = 1.0f;
          image.colour[1] = 1.0f;
          image.colour[2] = 1.0f;
          image.colour[3] = 1.0f;
          image.uv[0] = uvU0;
          image.uv[1] = uvV0;
          image.uv[2] = uvU1;
          image.uv[3] = uvV1;
          image.filled = true;
          image.scale = 1.0f;
          out.push_back(std::move(image));
          ++draw.imagePrimitives;
        } else if (!view.ready) {
          // No art is not the same answer as no map: say which one happened.
          appendText(out, static_cast<float>(panel.mapX + 8),
            static_cast<float>(panel.mapY + 8), "NO BASEMAP", kWarn);
          appendText(out, static_cast<float>(panel.mapX + 8),
            static_cast<float>(panel.mapY + 20), view.reason, kMuted);
        }
        if (view.ready && !view.exact) {
          // A family basemap on a versioned map: a human must be able to see
          // that the rectangle is a best fit, not a surveyed layout. The corner
          // text is "LEGACY MAP" (the gate greps for it in the pixel probe and
          // in this trace flag), drawn on a scrim so it survives a light map.
          draw.basemapLegacyBadge = true;
          const int badgeX = (view.ready && draw.textureW > 0) ? draw.textureX : draw.imageX;
          const int badgeY = (view.ready && draw.textureH > 0) ? draw.textureY : draw.imageY;
          appendRect(out, static_cast<float>(badgeX), static_cast<float>(badgeY),
            static_cast<float>(10 * 8 + 8), static_cast<float>(kBadgeH), kScrim, 0.85f);
          appendText(out, static_cast<float>(badgeX + 4),
            static_cast<float>(badgeY + 1), "LEGACY MAP", kWarn);
        }
        // ------------------------------------------------------- player icons
        const bool useTextureRect = view.ready && draw.textureW > 0 && draw.textureH > 0;
        const int clipX = useTextureRect ? draw.textureX : draw.imageX;
        const int clipY = useTextureRect ? draw.textureY : draw.imageY;
        const int clipW = useTextureRect ? draw.textureW : draw.imageW;
        const int clipH = useTextureRect ? draw.textureH : draw.imageH;
        for (const OverviewPlayer* player : visible) {
          if (!player->inPvs) { ++draw.iconsSkipped; continue; }
          if (!player->alive) { ++draw.iconsSkipped; ++draw.iconsDead; continue; }
          if (!player->positionKnown) { ++draw.iconsSkipped; ++draw.iconsNoPosition; continue; }
          double px = 0.0;
          double py = 0.0;
          float fx = 0.0f, fy = 0.0f;
          if (!worldToScreen(player->x, player->y, fx, fy)) {
            ++draw.iconsSkipped;
            ++draw.iconsOffMap;
            continue;
          }
          px = fx;
          py = fy;
          if (px < static_cast<double>(clipX) || py < static_cast<double>(clipY)
              || px > static_cast<double>(clipX + clipW)
              || py > static_cast<double>(clipY + clipH)) {
            ++draw.iconsSkipped;
            ++draw.iconsOffMap;
            continue;
          }
          const int centreX = static_cast<int>(std::lround(px));
          const int centreY = static_cast<int>(std::lround(py));
          const Rgb& team = player->team == 2 ? kTeamRed : kTeamBlu;
          appendRect(out, static_cast<float>(centreX - kIcon / 2),
            static_cast<float>(centreY - kIcon / 2),
            static_cast<float>(kIcon), static_cast<float>(kIcon), team);
          resolveClassIcon(player->cls);
          const ClassIcon& icon = g_classIcons[static_cast<std::size_t>(player->cls)];
          if (icon.resolved) {
            ++draw.classIconsResolved;
            for (const MosaicCell& cell : icon.cells) {
              const int cellSize = kIcon / kIconGrid;
              Rgb colour;
              colour.r = static_cast<float>((cell.rgb >> 16) & 0xFFu) / 255.0f;
              colour.g = static_cast<float>((cell.rgb >> 8) & 0xFFu) / 255.0f;
              colour.b = static_cast<float>(cell.rgb & 0xFFu) / 255.0f;
              appendRect(out, static_cast<float>(centreX - kIcon / 2 + cell.x * cellSize),
                static_cast<float>(centreY - kIcon / 2 + cell.y * cellSize),
                static_cast<float>(cellSize * cell.w), static_cast<float>(cellSize * cell.h),
                colour);
            }
          } else {
            // Documented fallback: a team-coloured chip carrying the class's two
            // letter code, so the marker is still a class marker without art.
            ++draw.chipsUsed;
            const ClassRow* row = classRow(player->cls);
            if (row) {
              appendText(out, static_cast<float>(centreX - kIcon / 2),
                static_cast<float>(centreY - 4), row->letter, kText);
            }
          }
          if (player->yawKnown) {
            const double radians = static_cast<double>(player->yawDegrees) * 3.14159265358979 / 180.0;
            const float dx = static_cast<float>(std::cos(radians) * 12.0);
            const float dy = static_cast<float>(-std::sin(radians) * 12.0);
            appendRect(out, static_cast<float>(centreX) + dx - 2.0f,
              static_cast<float>(centreY) + dy - 2.0f, 4.0f, 4.0f, kText);
            ++draw.arrowsDrawn;
          }
          ++draw.iconsDrawn;
        }
      } else {
        draw.mappingReason = "degenerate-bounds";
      }
    } else {
      draw.mappingReason = view.reason;
    }
    if (!view.ready) {
      appendText(out, static_cast<float>(panel.x + 8), static_cast<float>(panel.y + panel.side - 18),
        asciiProject(view.reason, 28), kMuted);
    }
  } else {
    draw.mappingReason = dropReason;
    draw.basemapReason = dropReason;
  }
  // ---------------------------------------------------------- team panels
  const auto drawTeam = [&](const TeamRect& rect, std::int32_t team,
                            const std::vector<const OverviewPlayer*>& rows) {
    if (rect.w <= 0 || rect.h <= 0) return;
    const Rgb& teamColour = team == 2 ? kTeamRed : kTeamBlu;
    appendRect(out, static_cast<float>(rect.x), static_cast<float>(rect.y),
      static_cast<float>(rect.w), static_cast<float>(rect.h), kPanelBg);
    appendRect(out, static_cast<float>(rect.x), static_cast<float>(rect.y),
      static_cast<float>(rect.w), static_cast<float>(kTeamHeader), teamColour, 0.55f);
    appendText(out, static_cast<float>(rect.x + 6),
      static_cast<float>(rect.y + (kTeamHeader - 8) / 2),
      team == 2 ? "RED" : "BLU", kText);
    appendText(out, static_cast<float>(rect.x + rect.w - 6 - 8 * 6),
      static_cast<float>(rect.y + (kTeamHeader - 8) / 2),
      "PLAYER", kMuted);
    const int drawn = std::min(rect.rows, static_cast<int>(rows.size()));
    for (int slot = 0; slot < drawn; ++slot) {
      const OverviewPlayer& player = *rows[static_cast<std::size_t>(slot)];
      const int rowY = rect.y + kTeamHeader + slot * kTeamRow;
      RowView view;
      view.entity = player.entity;
      view.cls = player.cls;
      view.team = player.team;
      view.name = player.name;
      view.nameKnown = player.nameKnown;
      view.health = player.health;
      view.maxHealth = player.maxHealth;
      view.overheal = std::max(0, player.health - player.maxHealth);
      view.alive = player.alive;
      view.slot = slot;
      if (!player.alive && player.deathKnown) {
        const double seconds = static_cast<double>(input.serverTick - player.deathServerTick) / input.tickRate;
        view.deadSeconds = seconds >= 0.0 ? static_cast<int>(seconds + 0.5) : 0;
      }
      const Rgb& chip = view.alive ? teamColour : kDead;
      appendRect(out, static_cast<float>(rect.x + 6), static_cast<float>(rowY + 7),
        static_cast<float>(kIcon), static_cast<float>(kIcon), chip);
      const ClassRow* classInfo = classRow(player.cls);
      const std::string label = view.nameKnown ? view.name
          : (classInfo ? std::string(classInfo->name) : std::string("?"));
      appendText(out, static_cast<float>(rect.x + 28), static_cast<float>(rowY + 3),
        label, view.alive ? kText : kMuted);
      const std::string classText = classInfo ? classInfo->name : "?";
      appendText(out, static_cast<float>(rect.x + 28), static_cast<float>(rowY + 13),
        classText, kMuted);
      if (!view.alive) {
        ++draw.deadRows;
        std::string countdown = "DEAD";
        if (view.deadSeconds >= 0) countdown += " " + numberText(view.deadSeconds) + "s";
        appendText(out, static_cast<float>(rect.x + rect.w - 8
            - static_cast<int>(countdown.size()) * 8),
          static_cast<float>(rowY + 4), countdown, kWarn);
        if (classInfo) {
          appendText(out, static_cast<float>(rect.x + 8), static_cast<float>(rowY + 18),
            classInfo->letter, kDead);
        }
      } else {
        const std::string hp = numberText(view.health);
        appendText(out, static_cast<float>(rect.x + rect.w - 8 - static_cast<int>(hp.size()) * 8),
          static_cast<float>(rowY + 4), hp, kText);
        if (view.overheal > 0) {
          const std::string over = "+" + numberText(view.overheal);
          appendText(out, static_cast<float>(rect.x + rect.w - 12
              - static_cast<int>(hp.size()) * 8 - static_cast<int>(over.size()) * 8),
            static_cast<float>(rowY + 4), over, kOverheal);
        }
      }
      // The bar: full width under the two text lines. Overheal keeps the bar at
      // full and only the green number says by how much -- a bar longer than its
      // own background would read as a second, wrong denominator.
      const int barW = rect.w - 36;
      const int barY = rowY + 23;
      appendRect(out, static_cast<float>(rect.x + 28), static_cast<float>(barY),
        static_cast<float>(barW), 4.0f, kBarBg);
      if (view.alive && view.maxHealth > 0) {
        double fraction = static_cast<double>(view.health) / static_cast<double>(view.maxHealth);
        if (fraction < 0.0) fraction = 0.0;
        if (fraction > 1.0) fraction = 1.0;
        appendRect(out, static_cast<float>(rect.x + 28), static_cast<float>(barY),
          static_cast<float>(static_cast<int>(barW * fraction)), 4.0f, teamColour);
      }
    }
    for (int slot = drawn; slot < static_cast<int>(rows.size()); ++slot) ++draw.rowsSkipped;
  };
  drawTeam(redRect, 2, red);
  drawTeam(bluRect, 3, blu);
  if (mapVisible) {
    drawTacticalOverlay(out, draw, clientW, clientH, input.sceneViewport);
  }
  // --------------------------------------------------------------- counts
  draw.rectPrimitives = 0;
  draw.textPrimitives = 0;
  draw.circlePrimitives = 0;
  for (const Renderer::HudPrimitive& primitive : out) {
    switch (primitive.kind) {
      case Renderer::HudPrimitiveKind::Rect: ++draw.rectPrimitives; break;
      case Renderer::HudPrimitiveKind::Text: ++draw.textPrimitives; break;
      case Renderer::HudPrimitiveKind::Circle: ++draw.circlePrimitives; break;
      // Image is counted separately (draw.imagePrimitives) because the gate
      // checks 'the basemap is exactly one texture quad', not a rect tally.
      case Renderer::HudPrimitiveKind::Image: break;
    }
  }
  draw.ready = draw.primitives.size() > 0;
  if (draw.reason == "no-client") {
  } else if (!panel.valid) {
  } else if (!mapVisible) {
    draw.reason = "no-room";
  } else {
    draw.reason = "ok";
  }
  // Region: what this compose actually painted on screen. With the map drawn it
  // is the panel square; with the map dropped it is the union of the two roster
  // panels, so a capture can still be cropped to the HUD without knowing this
  // file's constants. (The map gate reads its own rectangles from the trace.)
  if (mapVisible) {
    const bool hasImage = draw.imagePrimitives > 0;
    draw.regionX = hasImage ? draw.textureX - kBorder : panel.x;
    draw.regionY = hasImage ? draw.textureY - kBorder : panel.y;
    draw.regionW = hasImage ? draw.textureW + 2 * kBorder : panel.side;
    draw.regionH = hasImage ? draw.textureH + 2 * kBorder : panel.side;
  } else {
    const int left = std::min(redRect.x, bluRect.x);
    const int right = std::max(redRect.x + redRect.w, bluRect.x + bluRect.w);
    draw.regionX = left;
    draw.regionY = redRect.y;
    draw.regionW = right - left;
    draw.regionH = std::max(redRect.h, bluRect.h);
  }
  // ------------------------------------------------------------- signature
  draw.signature = "overview";
  for (int value : {panel.x, panel.y, panel.side, redRect.x, redRect.y, redRect.w,
        redRect.rows, bluRect.x, bluRect.y, bluRect.w, bluRect.rows,
        draw.panelPrimitives, input.readoutX, input.readoutY, input.readoutW,
        draw.imageX, draw.imageY, draw.imageW,
        draw.imageH, draw.imagePrimitives, static_cast<int>(out.size())}) {
    draw.signature += "," + std::to_string(value);
  }
  draw.signature += "," + input.mapName;
  for (const OverviewPlayer& player : input.players) {
    draw.signature += ";" + std::to_string(player.entity) + ":" + std::to_string(player.team)
        + ":" + std::to_string(player.cls) + ":" + std::to_string(player.health)
        + ":" + (player.alive ? "1" : "0") + ":"
        + std::to_string(static_cast<int>(player.x)) + ":"
        + std::to_string(static_cast<int>(player.y));
  }
  return draw;
}

// ---------------------------------------------------------------- trace
void mapOverviewTrace(const OverviewDraw& draw) {
  if (!draw.open) {
    tf2::native::main_internal::traceFmt("overview: frame open=0 reason=%s", draw.reason.c_str());
    return;
  }
  // 'minimap:' lines are the basemap contract (map_basemap.h): source key, whether
  // it is the same layout as the demo's map name (exact=0 -> LEGACY badge), and
  // the rectangle + published affine. A gate recomputes the affine, it does not
  // trust these numbers.
  tf2::native::main_internal::traceFmt(
    "minimap: source=%s exact=%d rule=%s path=%s loaded=%d reason=%s w=%d h=%d"
    " format=%s sampler=%s mip=%u aspectDev=%.3f decodeMs=%.3f uploadMs=%.3f",
    draw.basemapSource.empty() ? "-" : draw.basemapSource.c_str(),
    draw.basemapExact ? 1 : 0,
    draw.basemapRule.c_str(),
    draw.basemapPath.empty() ? "-" : draw.basemapPath.c_str(),
    draw.basemapReady ? 1 : 0,
    draw.basemapReason.c_str(),
    draw.basemapW, draw.basemapH, draw.basemapFormat.c_str(),
    draw.basemapSampler.c_str(), draw.basemapMips,
    draw.basemapAspectDeviation, draw.basemapDecodeMs, draw.basemapUploadMs);
  tf2::native::main_internal::traceFmt(
    "minimap: rect=%d,%d,%d,%d texture=%d,%d,%d,%d bounds=%.1f,%.1f,%.1f,%.1f scale=%.6f"
    " offsetX=%.6f offsetY=%.6f legacy=%d",
    draw.imageX, draw.imageY, draw.imageW, draw.imageH,
    draw.textureX, draw.textureY, draw.textureW, draw.textureH,
    draw.boundsMinX, draw.boundsMinY, draw.boundsMaxX, draw.boundsMaxY,
    draw.scale, draw.offsetX, draw.offsetY, draw.basemapLegacyBadge ? 1 : 0);
  tf2::native::main_internal::traceFmt(
    "overview: frame open=1 ready=%d reason=%s map=%s panel=%d,%d,%d border=%d area=%d,%d,%d"
    " red=%d,%d,%d,%d blu=%d,%d,%d,%d rowsRed=%d rowsBlu=%d"
    " panelPrimitives=%d header=%d,%d,%d,%d",
    draw.ready ? 1 : 0, draw.reason.c_str(),
    draw.mapName.empty() ? "-" : draw.mapName.c_str(),
    draw.screenX, draw.screenY, draw.screenSide, draw.border,
    draw.mapX, draw.mapY, draw.mapSide,
    draw.redX, draw.redY, draw.redW, draw.redH,
    draw.bluX, draw.bluY, draw.bluW, draw.bluH,
    draw.rowsRed, draw.rowsBlu, draw.panelPrimitives,
    draw.readoutX, draw.readoutY, draw.readoutW, draw.readoutH);
  tf2::native::main_internal::traceFmt(
    "overview: mapping ok=%d reason=%s bounds=%.1f,%.1f,%.1f,%.1f scale=%.6f"
    " offsetX=%.6f offsetY=%.6f area=%d,%d,%d",
    draw.mappingValid ? 1 : 0, draw.mappingReason.c_str(),
    draw.boundsMinX, draw.boundsMinY, draw.boundsMaxX, draw.boundsMaxY,
    draw.scale, draw.offsetX, draw.offsetY, draw.mapX, draw.mapY, draw.mapSide);
  tf2::native::main_internal::traceFmt(
    "overview: summary players=%d shown=%d hidden=%d rowsRed=%d rowsBlu=%d skipped=%d"
    " icons=%d iconsSkipped=%d iconsDead=%d iconsNoPos=%d iconsOffMap=%d arrows=%d classIcons=%d chips=%d deadRows=%d"
    " images=%d rects=%zu text=%zu circles=%zu hiddenEntity=%d",
    draw.playersTotal, draw.playersShown, draw.playersHidden, draw.rowsRed, draw.rowsBlu,
    draw.rowsSkipped, draw.iconsDrawn, draw.iconsSkipped, draw.iconsDead,
    draw.iconsNoPosition, draw.iconsOffMap, draw.arrowsDrawn,
    draw.classIconsResolved, draw.chipsUsed, draw.deadRows,
    draw.imagePrimitives, draw.rectPrimitives, draw.textPrimitives,
    draw.circlePrimitives, g_hiddenEntity);
}

// ---------------------------------------------------------------- class chip
// The decode itself is resolveClassIcon's (:211-305); this only copies its cells
// out in a type a header can name. No chain is built here that the overview would
// not have built anyway: the same g_classIcons cache answers both screens.
bool mapOverviewClassChip(std::int32_t cls, std::vector<OverviewClassChip>& out) {
  out.clear();
  if (cls < 1 || cls > 9) return false;
  resolveClassIcon(cls);
  const ClassIcon& icon = g_classIcons[static_cast<std::size_t>(cls)];
  if (!icon.resolved) return false;
  out.reserve(icon.cells.size());
  for (const MosaicCell& cell : icon.cells) {
    OverviewClassChip chip;
    chip.x = cell.x;
    chip.y = cell.y;
    chip.w = cell.w;
    chip.h = cell.h;
    chip.rgb = cell.rgb;
    out.push_back(chip);
  }
  return !out.empty();
}

const char* mapOverviewClassChipReason(std::int32_t cls) {
  if (cls < 1 || cls > 9) return "no-such-class";
  return g_classIcons[static_cast<std::size_t>(cls)].reason.c_str();
}

// ---------------------------------------------------------------- state
bool mapOverviewOpen() { return g_open; }
void mapOverviewSetOpen(bool open) {
  g_open = open;
  ++g_revision;
  if (!open) {
    g_drawMode = false;
    g_drawingStroke = false;
    g_panning = false;
  }
}
void mapOverviewToggle() { mapOverviewSetOpen(!g_open); }
void mapOverviewSetDrawMode(bool active) {
  const bool next = active && g_open;
  if (g_drawMode != next) {
    g_drawMode = next;
    ++g_revision;
  }
  if (!g_drawMode) g_drawingStroke = false;
}
bool mapOverviewDrawMode() { return g_drawMode && g_open; }
void mapOverviewSetBrushColor(int index) {
  const int next = std::clamp(index, 0, 3);
  if (g_brushColor != next) {
    g_brushColor = next;
    ++g_revision;
  }
}
int mapOverviewBrushColor() { return g_brushColor; }
void mapOverviewSetBrushSize(int index) {
  const int next = std::clamp(index, 0, 2);
  if (g_brushSize != next) {
    g_brushSize = next;
    ++g_revision;
  }
}
int mapOverviewBrushSize() { return g_brushSize; }
int mapOverviewCycleBrushSize() {
  g_brushSize = (g_brushSize + 1) % 3;
  ++g_revision;
  return g_brushSize;
}
bool mapOverviewBeginStroke(int clientX, int clientY) {
  if (!g_open || !g_drawMode) return false;
  float wx = 0.0f, wy = 0.0f;
  if (!clientToWorld(clientX, clientY, wx, wy)) return false;
  if (g_tacticalStrokes.size() >= kMaxTacticalStrokes) {
    g_tacticalStrokes.erase(g_tacticalStrokes.begin());
  }
  TacticalStroke s;
  s.colorIndex = g_brushColor;
  s.sizeIndex = g_brushSize;
  s.worldPts.push_back({wx, wy});
  g_tacticalStrokes.push_back(std::move(s));
  g_drawingStroke = true;
  ++g_strokeVersion;
  ++g_revision;
  return true;
}
bool mapOverviewExtendStroke(int clientX, int clientY) {
  if (!g_open || !g_drawMode || !g_drawingStroke || g_tacticalStrokes.empty()) return false;
  float wx = 0.0f, wy = 0.0f;
  if (!clientToWorld(clientX, clientY, wx, wy)) return false;
  auto& pts = g_tacticalStrokes.back().worldPts;
  if (pts.size() >= kMaxTacticalPointsPerStroke) return false;
  if (!pts.empty()) {
    float sx0 = 0.0f, sy0 = 0.0f, sx1 = 0.0f, sy1 = 0.0f;
    if (worldToScreen(pts.back().first, pts.back().second, sx0, sy0)
        && worldToScreen(wx, wy, sx1, sy1)) {
      const float dx = sx1 - sx0;
      const float dy = sy1 - sy0;
      if (dx * dx + dy * dy < 16.0f) return false;
    }
  }
  pts.push_back({wx, wy});
  ++g_strokeVersion;
  ++g_revision;
  return true;
}
void mapOverviewEndStroke() { g_drawingStroke = false; }
bool mapOverviewEraseAt(int clientX, int clientY) {
  if (!g_open || !g_lastTransformValid || g_tacticalStrokes.empty()) return false;
  if (!mapOverviewContainsPoint(clientX, clientY)) return false;
  const std::size_t before = g_tacticalStrokes.size();
  g_tacticalStrokes.erase(
    std::remove_if(g_tacticalStrokes.begin(), g_tacticalStrokes.end(),
      [&](const TacticalStroke& s) {
        const float hitR = 14.0f + static_cast<float>(std::clamp(s.sizeIndex, 0, 2)) * 2.0f;
        const float hitSq = hitR * hitR;
        for (const auto& pt : s.worldPts) {
          float sx = 0.0f, sy = 0.0f;
          if (!worldToScreen(pt.first, pt.second, sx, sy)) continue;
          const float dx = sx - static_cast<float>(clientX);
          const float dy = sy - static_cast<float>(clientY);
          if (dx * dx + dy * dy <= hitSq) return true;
        }
        return false;
      }),
    g_tacticalStrokes.end());
  if (g_tacticalStrokes.size() != before) {
    ++g_strokeVersion;
    ++g_revision;
    return true;
  }
  return false;
}
bool mapOverviewUndoStroke() {
  if (g_tacticalStrokes.empty()) return false;
  g_tacticalStrokes.pop_back();
  g_drawingStroke = false;
  ++g_strokeVersion;
  ++g_revision;
  return true;
}
std::size_t mapOverviewClearStrokes() {
  const std::size_t removed = g_tacticalStrokes.size();
  g_tacticalStrokes.clear();
  g_drawingStroke = false;
  if (removed > 0u) {
    ++g_strokeVersion;
    ++g_revision;
  }
  return removed;
}
std::size_t mapOverviewStrokeCount() { return g_tacticalStrokes.size(); }
bool mapOverviewContainsPoint(int clientX, int clientY) {
  return g_open && g_lastTransformValid && g_lastTexW > 0 && g_lastTexH > 0
    && clientX >= g_lastTexX && clientX <= g_lastTexX + g_lastTexW
    && clientY >= g_lastTexY && clientY <= g_lastTexY + g_lastTexH;
}
bool mapOverviewZoomAt(int clientX, int clientY, int wheelDelta) {
  if (!mapOverviewContainsPoint(clientX, clientY) || wheelDelta == 0) return false;
  const float oldZoom = g_zoom;
  const float factor = wheelDelta > 0 ? 1.18f : (1.0f / 1.18f);
  const float newZoom = std::clamp(oldZoom * factor, 1.0f, 5.0f);
  if (std::fabs(newZoom - oldZoom) < 1.0e-4f) return true;
  const float nx = static_cast<float>(clientX - g_lastTexX) / static_cast<float>(g_lastTexW);
  const float ny = static_cast<float>(clientY - g_lastTexY) / static_cast<float>(g_lastTexH);
  const float anchorU = g_lastU0 + nx * (g_lastU1 - g_lastU0);
  const float anchorV = g_lastV0 + ny * (g_lastV1 - g_lastV0);
  const float newSpan = 1.0f / newZoom;
  g_zoom = newZoom;
  g_panCenterU = anchorU + (0.5f - nx) * newSpan;
  g_panCenterV = anchorV + (0.5f - ny) * newSpan;
  clampPan();
  ++g_revision;
  return true;
}
float mapOverviewZoom() { return g_zoom; }
void mapOverviewResetZoom() {
  if (std::fabs(g_zoom - 1.0f) > 1.0e-4f || std::fabs(g_panCenterU - 0.5f) > 1.0e-4f
      || std::fabs(g_panCenterV - 0.5f) > 1.0e-4f) {
    g_zoom = 1.0f;
    g_panCenterU = 0.5f;
    g_panCenterV = 0.5f;
    ++g_revision;
  }
}
bool mapOverviewBeginPan(int clientX, int clientY) {
  if (!mapOverviewContainsPoint(clientX, clientY) || g_zoom <= 1.01f) return false;
  g_panning = true;
  g_panLastX = clientX;
  g_panLastY = clientY;
  return true;
}
bool mapOverviewExtendPan(int clientX, int clientY) {
  if (!g_panning || !g_lastTransformValid || g_lastTexW <= 0 || g_lastTexH <= 0) return false;
  const float dx = static_cast<float>(clientX - g_panLastX);
  const float dy = static_cast<float>(clientY - g_panLastY);
  g_panLastX = clientX;
  g_panLastY = clientY;
  if (std::fabs(dx) < 0.5f && std::fabs(dy) < 0.5f) return false;
  g_panCenterU -= (dx / static_cast<float>(g_lastTexW)) * (g_lastU1 - g_lastU0);
  g_panCenterV -= (dy / static_cast<float>(g_lastTexH)) * (g_lastV1 - g_lastV0);
  clampPan();
  ++g_revision;
  return true;
}
void mapOverviewEndPan() { g_panning = false; }
bool mapOverviewIsPanning() { return g_panning; }
bool mapOverviewIsDrawingStroke() { return g_drawingStroke; }
std::uint64_t mapOverviewRevision() { return g_revision; }
void mapOverviewSetImageOverride(const std::string& path) { basemapSetImageOverride(path); }
const std::string& mapOverviewImageOverride() { return basemapImageOverride(); }
void mapOverviewSetTfRoot(const std::string& root) {
  if (g_tfRoot == root) return;
  g_tfRoot = root;
  // A different install is a different archive set, must be re-resolved rather
  // than silently served from the previous install's decoded icons.
  g_chain.reset();
  g_chainReason = "not-built";
  for (ClassIcon& icon : g_classIcons) icon = ClassIcon{};
}
const std::string& mapOverviewTfRoot() { return g_tfRoot; }
void mapOverviewSetHiddenEntity(std::int32_t entity) { g_hiddenEntity = entity; }
std::int32_t mapOverviewHiddenEntity() { return g_hiddenEntity; }

}  // namespace tf2::native
