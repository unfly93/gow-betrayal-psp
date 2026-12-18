#include "locale_psp.h"

#include <algorithm>
#include <array>
#include <map>
#include <utility>

namespace gow {
namespace {
#include "locale_strings.inc"
#include "/home/gow-betrayal-jar/zh_glyphs_16.inc"

char16_t upper(char16_t c) {
  if (c >= u'а' && c <= u'я') return c - 32;
  switch (c) {
    case u'ё': return u'Ё';
    case u'ґ': return u'Ґ';
    case u'є': return u'Є';
    case u'і': return u'І';
    case u'ї': return u'Ї';
    default: return c;
  }
}

struct Shape {
  char16_t letter;
  int width;
  std::array<uint8_t, 7> rows;
  uint8_t accent = 0; // 1 dots, 2 breve
  uint8_t feet = 0;
};

// Pixel silhouettes. The stored width is the bit width, with MSB at left.
// Serif terminals, bowls and diagonals follow the original small-cap face.
constexpr Shape shapes[] = {
  {u'Б',7,{127,49,48,62,51,51,126}},
  {u'Г',7,{127,49,48,48,48,48,120}},
  {u'Ґ',7,{127,48,48,48,48,48,120},3},
  {u'Д',7,{62,26,26,26,50,50,127},0,65},
  {u'Ё',7,{127,49,52,60,52,49,127},1},
  {u'Є',7,{31,51,96,124,96,51,31}},
  {u'Ж',9,{0,0,0,0,0,0,0}}, // wide glyph has a separate 9-bit silhouette below
  {u'З',7,{62,97,3,30,3,99,62}},
  {u'И',7,{119,51,55,59,51,51,119}},
  {u'Й',7,{119,51,55,59,51,51,119},2},
  {u'Ї',5,{31,14,14,14,14,14,31},1},
  {u'Л',7,{63,27,27,27,51,51,103}},
  {u'П',7,{127,51,51,51,51,51,119}},
  {u'У',7,{119,51,54,30,12,56,112}},
  {u'Ф',9,{0,0,0,0,0,0,0}},
  {u'Ц',7,{119,51,51,51,51,51,127},0,3},
  {u'Ч',7,{119,51,51,31,3,3,7}},
  {u'Ш',9,{0,0,0,0,0,0,0}},
  {u'Щ',9,{0,0,0,0,0,0,0},0,3},
  {u'Ъ',7,{120,24,24,30,27,27,62}},
  {u'Ы',9,{0,0,0,0,0,0,0}},
  {u'Ь',7,{120,48,48,62,51,51,126}},
  {u'Э',7,{124,102,3,31,3,102,124}},
  {u'Ю',9,{0,0,0,0,0,0,0}},
  {u'Я',7,{63,99,99,63,27,51,119}},
  {u'«',6,{0,9,18,36,18,9,0}},
  {u'»',6,{0,36,18,9,18,36,0}},
  {u'—',7,{0,0,0,127,0,0,0}},
  {u'×',7,{0,65,34,28,34,65,0}},
  {u'□',7,{127,65,65,65,65,65,127}},
  {u'○',7,{28,34,65,65,65,34,28}},
  {u'△',7,{8,20,20,34,34,65,127}},
};

constexpr std::array<uint16_t, 7> wideRows(char16_t c) {
  switch (c) {
    case u'Ж': return {0x1bb,0x0ba,0x07c,0x038,0x07c,0x0ba,0x1bb};
    case u'Ф': return {0x038,0x0fe,0x1bb,0x1bb,0x1bb,0x0fe,0x038};
    case u'Ш':
    case u'Щ': return {0x1bb,0x092,0x092,0x092,0x092,0x092,0x1ff};
    case u'Ы': return {0x1db,0x0c6,0x0c6,0x0f6,0x0de,0x0de,0x1f7};
    case u'Ю': return {0x1de,0x0f3,0x0f3,0x0ff,0x0f3,0x0f3,0x1de};
    default: return {};
  }
}

struct Glyph {
  Image image;
  Sprite sprite{&image};
};
// Map nodes never move: every Sprite's Image pointer stays valid.
std::map<std::pair<const Image*, uint32_t>, Glyph> glyphs;

uint32_t rowInk(const Sprite& source, int y) {
  int best = -1;
  uint32_t color = nativeColor(0xffed6800u);
  const auto& im = *source.sheet;
  if (source.srcY + y < 0 || source.srcY + y >= im.h) return color;
  for (int x = std::max<int>(0, source.srcX); x < std::min<int>(im.w, source.srcX + source.width); ++x) {
    uint32_t c = im.px[(source.srcY + y) * im.pitch() + x];
    const int strength = int(c >> 24) * 1024 + (c & 255) + ((c >> 8) & 255) + ((c >> 16) & 255);
    if ((c >> 24) > 96 && strength > best) { best = strength; color = c | 0xff000000u; }
  }
  return color;
}
}  // namespace

const char16_t* pspLocalized(int bank, int index) {
  if (index == kRussianName) return u"Русский";
  if (index == kUkrainianName) return u"Українська";
  if (index == kSimpChineseName) return u"简体中文";
  if (index < 0 || index >= 293) return nullptr;
  if (bank == kRussianBank) return kRussian[index];
  if (bank == kUkrainianBank) return kUkrainian[index];
  if (bank == kSimpChineseBank) return kSimpChinese[index];
  const int* entry = std::lower_bound(std::begin(kControlIds), std::end(kControlIds), index);
  if (entry == std::end(kControlIds) || *entry != index) return nullptr;
  const auto n = entry - kControlIds;
  switch (bank) {
    case 10240: return kEnglishControls[n];     // RP10
    case 12288: return kFrenchControls[n];      // RP12
    case 33792: return kSpanishControls[n];     // RP33
    case 29696: return kGermanControls[n];      // RP29
    case 30720: return kItalianControls[n];     // RP30
    case 32768: return kPortugueseControls[n];  // RP32
    default: return nullptr;
  }
}

bool pspSmallCap(char16_t c) { return c != upper(c); }

char16_t pspLatinTwin(char16_t c) {
  if (c == u'’') return u'\'';
  constexpr char16_t cyr[] = u"АВЕКМНОРСТХІ";
  constexpr char16_t lat[] = u"ABEKMHOPCTXI";
  char16_t cap = upper(c);
  for (unsigned i = 0; cyr[i]; ++i)
    if (cyr[i] == cap) return lat[i] + (pspSmallCap(c) ? 32 : 0);
  return 0;
}


bool pspHasChineseGlyph(char16_t c) {
  if (c == u'\u3000') return true;
  if (c == u'□' || c == u'×' || c == u'○' || c == u'△') return false;
  auto it = std::lower_bound(
      std::begin(kZhGlyphs16), std::end(kZhGlyphs16), c,
      [](const ZhGlyph16& a, char16_t v) { return a.code < v; });
  return it != std::end(kZhGlyphs16) && it->code == c;
}


Sprite* drawPsButton(char16_t c, const Sprite* exemplar) {
  static constexpr const char* kCap[15] = {
    ".....OOOOO.....",
    "...OOHHHHHOO...",
    "..OHHBBBBBHHO..",
    ".OHBBBBBBBBBHO.",
    ".OBBBBBBBBBBBO.",
    "OOBBBBBBBBBBBOO",
    "OBBBBBBBBBBBBBO",
    "OBBBBBBBBBBBBBO",
    "OBBBBBBBBBBBBBO",
    "OOBBBBBBBBBBBOO",
    ".OSSSSSSSSSSSO.",
    ".OSSSSSSSSSSSO.",
    "..OSSSSSSSSSO..",
    "...OOSSSSSOO...",
    ".....OOOOO.....",
  };
  static constexpr const char* kCross[15] = {
    "...............",
    "...............",
    "...............",
    "...............",
    "....CD...DC....",
    "....DCD.DCD....",
    ".....DCDCD.....",
    "......DCD......",
    ".....DCDCD.....",
    "....DCD.DCD....",
    "....CD...DC....",
    "...............",
    "...............",
    "...............",
    "...............",
  };
  static constexpr const char* kCircle[15] = {
    "...............",
    "...............",
    "...............",
    "...............",
    ".....DCCCD.....",
    "....DC...CD....",
    "....C.....C....",
    "....C.....C....",
    "....C.....C....",
    "....DC...CD....",
    ".....DCCCD.....",
    "...............",
    "...............",
    "...............",
    "...............",
  };
  static constexpr const char* kSquare[15] = {
    "...............",
    "...............",
    "...............",
    "...............",
    "....CCCCCCC....",
    "....C.....C....",
    "....C.....C....",
    "....C.....C....",
    "....C.....C....",
    "....C.....C....",
    "....CCCCCCC....",
    "...............",
    "...............",
    "...............",
    "...............",
  };
  static constexpr const char* kTriangle[15] = {
    "...............",
    "...............",
    "...............",
    ".......C.......",
    "......DCD......",
    "......C.C......",
    ".....DC.CD.....",
    ".....C...C.....",
    "....DC...CD....",
    "....C.....C....",
    "....CCCCCCC....",
    "...............",
    "...............",
    "...............",
    "...............",
  };


  // PSP 肩键 L / R (19x15) 与 START / SELECT 胶囊键
  if (c >= 0xE001 && c <= 0xE004) {
    auto [it, fresh] = glyphs.try_emplace({exemplar->sheet, (32u << 16) | uint32_t(c)});
    auto& g = it->second;
    if (!fresh) return &g.sprite;

    const char* label = (c == 0xE001) ? "L" : (c == 0xE002) ? "R" : (c == 0xE003) ? "START" : "SELECT";
    const int nch = (int)std::char_traits<char>::length(label);
    const bool shoulder = (c == 0xE001 || c == 0xE002);
    const int w = shoulder ? 19 : (nch * 4 + 9);
    const int h = 15;
    g.image.w = w;
    g.image.h = h;
    g.image.px.assign((size_t)(w * h), 0);

    const uint32_t colO = nativeColor(0xff101014u);
    const uint32_t colH = nativeColor(0xff787886u);
    const uint32_t colB = nativeColor(0xff2e2e38u);
    const uint32_t colS = nativeColor(0xff1e1e26u);
    const uint32_t colT = nativeColor(0xfff0f0f5u);

    auto inside = [&](int x, int y) -> bool {
      if (y < 2 || y > 12 || x < 0 || x >= w) return false;
      if (shoulder) {
        if (c == 0xE001 && y <= 4 && x < (5 - y)) return false;           // L 左上圆角
        if (c == 0xE002 && y <= 4 && x >= w - (5 - y)) return false;      // R 右上圆角
        if (y == 2 && (x == 0 || x == w - 1)) return false;
        if (y == 12 && (x == 0 || x == w - 1)) return false;
        return true;
      } else {
        // START / SELECT 胶囊形
        int r = (y == 2 || y == 12) ? 3 : (y == 3 || y == 11) ? 1 : 0;
        return x >= r && x < w - r;
      }
    };

    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        if (inside(x, y)) {
          bool border = !inside(x - 1, y) || !inside(x + 1, y) || !inside(x, y - 1) || !inside(x, y + 1);
          uint32_t px = border ? colO : (y <= 4 ? colH : (y >= 10 ? colS : colB));
          g.image.px[(size_t)(y * w + x)] = px;
        }
      }
    }

    // 3x5 像素字母表：L R S T A E C
    auto glyph3x5 = [](char ch) -> std::array<uint8_t, 5> {
      switch (ch) {
        case 'L': return {4, 4, 4, 4, 7};
        case 'R': return {6, 5, 6, 5, 5};
        case 'S': return {3, 4, 2, 1, 6};
        case 'T': return {7, 2, 2, 2, 2};
        case 'A': return {2, 5, 7, 5, 5};
        case 'E': return {7, 4, 6, 4, 7};
        case 'C': return {3, 4, 4, 4, 3};
        default:  return {0, 0, 0, 0, 0};
      }
    };

    const int textW = nch * 4 - 1;
    const int sx = (w - textW) / 2;
    const int sy = 5;
    for (int i = 0; i < nch; ++i) {
      auto rows = glyph3x5(label[i]);
      for (int ry = 0; ry < 5; ++ry) {
        for (int rx = 0; rx < 3; ++rx) {
          if (rows[ry] & (1 << (2 - rx))) {
            g.image.px[(size_t)((sy + ry) * w + (sx + i * 4 + rx))] = colT;
          }
        }
      }
    }

    g.sprite.width = w;
    g.sprite.height = h;
    g.sprite.offsetY = 1;
    g.sprite.advance = w + 2;
    return &g.sprite;
  }


  // PSP 十字方向键: { 上, } 下, [ 左, ] 右 (15x15)
  if (c == u'{' || c == u'}' || c == u'[' || c == u']') {
    auto [it, fresh] = glyphs.try_emplace({exemplar->sheet, (32u << 16) | uint32_t(c)});
    auto& g = it->second;
    if (!fresh) return &g.sprite;

    g.image.w = 15;
    g.image.h = 15;
    g.image.px.assign(15 * 15, 0);

    const uint32_t colO = nativeColor(0xff101014u);  // 描边
    const uint32_t colB = nativeColor(0xff2c2c36u);  // 十字键底色
    const uint32_t colS = nativeColor(0xff1e1e26u);  // 中心凹槽
    const uint32_t colHi = nativeColor(0xffff9628u); // 高亮方向主色（战神橙）
    const uint32_t colHd = nativeColor(0xffcc5810u); // 高亮方向暗边

    auto inArm = [](int x, int y) -> bool {
      bool v = (x >= 5 && x <= 9 && y >= 1 && y <= 13);
      bool h = (y >= 5 && y <= 9 && x >= 1 && x <= 13);
      return v || h;
    };

    for (int y = 0; y < 15; ++y) {
      for (int x = 0; x < 15; ++x) {
        if (!inArm(x, y)) continue;
        bool border = !inArm(x - 1, y) || !inArm(x + 1, y) || !inArm(x, y - 1) || !inArm(x, y + 1);
        uint32_t px = border ? colO : colB;
        if (!border && x >= 6 && x <= 8 && y >= 6 && y <= 8) px = colS;

        bool active = false;
        if (c == u'{' && y >= 2 && y <= 5 && x >= 6 && x <= 8) active = true;
        if (c == u'}' && y >= 9 && y <= 12 && x >= 6 && x <= 8) active = true;
        if (c == u'[' && x >= 2 && x <= 5 && y >= 6 && y <= 8) active = true;
        if (c == u']' && x >= 9 && x <= 12 && y >= 6 && y <= 8) active = true;
        if (active) {
          px = ((c == u'{' && y == 5) || (c == u'}' && y == 12) || (c == u'[' && x == 5) || (c == u']' && x == 12)) ? colHd : colHi;
        }
        g.image.px[(size_t)(y * 15 + x)] = px;
      }
    }
    g.sprite.width = 15;
    g.sprite.height = 15;
    g.sprite.offsetY = 1;
    g.sprite.advance = 17;
    return &g.sprite;
  }

  const char* const* sym = nullptr;
  uint32_t colC = 0, colD = 0;
  if (c == u'×') { sym = kCross;    colC = nativeColor(0xff68bcffu); colD = nativeColor(0xff386894u); }
  else if (c == u'○') { sym = kCircle;   colC = nativeColor(0xffff5e5eu); colD = nativeColor(0xff8e3438u); }
  else if (c == u'□') { sym = kSquare;   colC = nativeColor(0xfff48cc8u); colD = nativeColor(0xff8a4c72u); }
  else if (c == u'△') { sym = kTriangle; colC = nativeColor(0xff48e29au); colD = nativeColor(0xff287c58u); }
  else return nullptr;

  auto [it, fresh] = glyphs.try_emplace({exemplar->sheet, (32u << 16) | uint32_t(c)});
  auto& g = it->second;
  if (!fresh) return &g.sprite;

  g.image.w = 15;
  g.image.h = 15;
  g.image.px.assign(15 * 15, 0);
  const uint32_t colO = nativeColor(0xff101014u);
  const uint32_t colH = nativeColor(0xff6c6c78u);
  const uint32_t colB = nativeColor(0xff2a2a33u);
  const uint32_t colS = nativeColor(0xff1d1d24u);

  for (int y = 0; y < 15; ++y) {
    for (int x = 0; x < 15; ++x) {
      uint32_t px = 0;
      switch (kCap[y][x]) {
        case 'O': px = colO; break;
        case 'H': px = colH; break;
        case 'B': px = colB; break;
        case 'S': px = colS; break;
        default: break;
      }
      if (sym[y][x] == 'C') px = colC;
      else if (sym[y][x] == 'D') px = colD;
      g.image.px[(size_t)(y * 15 + x)] = px;
    }
  }
  g.sprite.width = 15;
  g.sprite.height = 15;
  g.sprite.offsetY = 1;
  g.sprite.advance = 17;
  return &g.sprite;
}

Sprite* pspDrawnGlyph(char16_t c, int fontHeight, const Sprite* exemplar) {
  const char16_t cap = upper(c);
  if (!exemplar || !exemplar->sheet) return nullptr;

  if (c == u'\u3000') {
    auto [it, fresh] = glyphs.try_emplace({exemplar->sheet, (16u << 16) | uint32_t(c)});
    auto& g = it->second;
    if (!fresh) return &g.sprite;
    g.image.w = 16;
    g.image.h = 16;
    g.image.px.assign(16 * 16, 0);
    g.sprite.width = 16;
    g.sprite.height = 16;
    g.sprite.offsetY = 0;
    g.sprite.advance = 17;
    return &g.sprite;
  }

  if (c == u'□' || c == u'×' || c == u'○' || c == u'△' || c == u'{' || c == u'}' || c == u'[' || c == u']' || (c >= 0xE001 && c <= 0xE004)) {
    return drawPsButton(c, exemplar);
  }
  const bool usePortShape = false;
  if (!usePortShape) {
    auto zh16It = std::lower_bound(
        std::begin(kZhGlyphs16), std::end(kZhGlyphs16), c,
        [](const ZhGlyph16& g, char16_t v) { return g.code < v; });
    if (zh16It != std::end(kZhGlyphs16) && zh16It->code == c) {
      auto [it, fresh] = glyphs.try_emplace({exemplar->sheet, (16u << 16) | uint32_t(c)});
      auto& g = it->second;
      if (!fresh) return &g.sprite;
      const int w = zh16It->advance;
      const int h = 16;
      g.image.w = w;
      g.image.h = h;
      g.image.px.assign((size_t)(w * h), 0);
      const int exH = std::max(1, (int)exemplar->height);
      for (int y = 0; y < h; ++y) {
        const int sampleY = std::clamp(y * exH / h, 0, exH - 1);
        const uint32_t ink = rowInk(*exemplar, sampleY);
        const uint16_t mask = zh16It->rows[y];
        for (int x = 0; x < w && x < 16; ++x) {
          if (mask & (1u << (15 - x))) g.image.px[(size_t)(y * w + x)] = ink;
        }
      }
      const bool fullPunct =
          (c == u'，' || c == u'。' || c == u'、' || c == u'！' || c == u'？' ||
           c == u'：' || c == u'；' || c == u'（' || c == u'）' || c == u'“' ||
           c == u'”' || c == u'‘' || c == u'’' || c == u'《' || c == u'》');
      g.sprite.width = w;
      g.sprite.height = h;
      g.sprite.offsetY = 0;
      g.sprite.advance = fullPunct ? 17 : (w + 1);
      return &g.sprite;
    }
  }

  auto shape = std::find_if(std::begin(shapes), std::end(shapes), [cap](const Shape& g) { return g.letter == cap; });
  if (shape == std::end(shapes)) return nullptr;
  auto [it, fresh] = glyphs.try_emplace({exemplar->sheet, uint32_t(c)});
  auto& g = it->second;
  if (!fresh) return &g.sprite;

  const int width = shape->width + (fontHeight != 15 ? 2 : 1);
  const int body = exemplar->height;
  const int top = shape->accent ? 2 : 0;
  const int height = top + body + (shape->feet ? 1 : 0);
  const auto wide = wideRows(cap);
  g.image.w = width;
  g.image.h = height;
  g.image.px.assign((size_t)(width * height), 0);
  for (int y = 0; y < body; ++y) {
    const int r = (2*y + 1) * 7 / (2*body);
    const uint16_t mask = shape->width == 9 ? wide[r] : shape->rows[r];
    const uint32_t ink = rowInk(*exemplar, y);
    for (int x = 0; x < width; ++x) {
      const int bit = shape->width - 1 - (2*x + 1) * shape->width / (2*width);
      if (mask & (1u << bit)) g.image.px[(top + y) * width + x] = ink;
    }
  }
  const uint32_t accent = rowInk(*exemplar, 0);
  if (shape->accent == 1) {
    g.image.px[width / 3] = g.image.px[width - 1 - width / 3] = accent;
  } else if (shape->accent == 2) {
    int m = width / 2;
    g.image.px[m - 1] = g.image.px[m + 1] = g.image.px[width + m] = accent;
  } else if (shape->accent == 3) {
    g.image.px[width - 2] = g.image.px[width * 2 - 2] = accent;
  }
  if (shape->feet) {
    const int base = (height - 1) * width;
    const uint32_t ink = rowInk(*exemplar, body - 1);
    if (shape->feet == 65) g.image.px[base] = ink;
    g.image.px[base + width - 1] = ink;
  }
  g.sprite.width = width;
  g.sprite.height = height;
  g.sprite.offsetY = usePortShape ? std::max(0, (16 - height) / 2) : (exemplar->offsetY - top);
  g.sprite.advance = width + 2;
  return &g.sprite;
}
}  // namespace gow
