#include "win/text_shaping.h"

#include <dwrite_3.h>

#include <cstdio>
#include <vector>

namespace gx {
namespace text {
namespace {

IDWriteFactory5* g_factory = nullptr;
bool g_tried = false;

/* What a collection turned out to hold: the family name it resolved to, the file
 * it came from, and whether that face can draw the script it is meant for. The
 * card used to ask for a family by name and a collection that did not contain it
 * answered with a font that had no Arabic in it - which draws boxes, and looks
 * exactly like a font that was found. */
struct Face {
  IDWriteFontCollection* collection = nullptr;
  std::wstring family;
  std::wstring path;
  bool covers_latin = false;
  bool covers_arabic = false;
  bool resolved = false;
};

Face g_latin;
Face g_arabic;

/* A bundled face as a collection DirectWrite can use. The private font the card
 * adds for GDI is invisible to DirectWrite, so the file is handed over directly;
 * adding a file is on the second version of the builder. */
IDWriteFontCollection* LoadCollection(const wchar_t* path) {
  if (g_factory == nullptr) return nullptr;
  if (::GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) return nullptr;
  IDWriteFontSetBuilder* builder = nullptr;
  if (FAILED(g_factory->CreateFontSetBuilder(&builder)) || builder == nullptr) return nullptr;
  IDWriteFontFile* file = nullptr;
  if (FAILED(g_factory->CreateFontFileReference(path, nullptr, &file)) || file == nullptr) {
    builder->Release();
    return nullptr;
  }
  IDWriteFontSetBuilder1* builder1 = nullptr;
  HRESULT added = E_NOINTERFACE;
  if (SUCCEEDED(builder->QueryInterface(__uuidof(IDWriteFontSetBuilder1),
                                        reinterpret_cast<void**>(&builder1))) &&
      builder1 != nullptr) {
    added = builder1->AddFontFile(file);
    builder1->Release();
  }
  file->Release();
  IDWriteFontSet* set = nullptr;
  IDWriteFontCollection1* collection = nullptr;
  if (SUCCEEDED(added) && SUCCEEDED(builder->CreateFontSet(&set)) && set != nullptr) {
    g_factory->CreateFontCollectionFromFontSet(set, &collection);
    set->Release();
  }
  builder->Release();
  return collection;
}

/* One renderer for both jobs: it counts what it is handed, and it draws when it
 * has a target to draw into. The count is what the check reads, so the number
 * it reports is the number the card would put on screen. */
class Renderer : public IDWriteTextRenderer {
 public:
  Renderer(IDWriteBitmapRenderTarget* target, IDWriteRenderingParams* params, COLORREF colour)
      : target_(target), params_(params), colour_(colour) {}

  UINT32 glyphs = 0;
  UINT32 runs = 0;

  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override {
    if (object == nullptr) return E_POINTER;
    if (iid == __uuidof(IUnknown) || iid == __uuidof(IDWriteTextRenderer) ||
        iid == __uuidof(IDWritePixelSnapping)) {
      *object = this;
      AddRef();
      return S_OK;
    }
    *object = nullptr;
    return E_NOINTERFACE;
  }
  ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
  ULONG STDMETHODCALLTYPE Release() override {
    const ULONG left = --references_;
    if (left == 0) delete this;
    return left;
  }
  HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* disabled) override {
    if (disabled == nullptr) return E_POINTER;
    *disabled = TRUE;
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* transform) override {
    if (transform == nullptr) return E_POINTER;
    *transform = DWRITE_MATRIX{1, 0, 0, 1, 0, 0};
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, FLOAT* pixels_per_dip) override {
    if (pixels_per_dip == nullptr) return E_POINTER;
    *pixels_per_dip = 1.0f;
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*, FLOAT baseline_x, FLOAT baseline_y,
                                         DWRITE_MEASURING_MODE mode,
                                         const DWRITE_GLYPH_RUN* run,
                                         const DWRITE_GLYPH_RUN_DESCRIPTION*,
                                         IUnknown*) override {
    if (run == nullptr) return S_OK;
    glyphs += run->glyphCount;
    ++runs;
    if (target_ == nullptr) return S_OK;
    RECT black_box = {};
    return target_->DrawGlyphRun(baseline_x, baseline_y, mode, run, params_, colour_,
                                 &black_box);
  }
  HRESULT STDMETHODCALLTYPE DrawUnderline(void*, FLOAT, FLOAT, const DWRITE_UNDERLINE*,
                                          IUnknown*) override {
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, FLOAT, FLOAT,
                                              const DWRITE_STRIKETHROUGH*, IUnknown*) override {
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE DrawInlineObject(void*, FLOAT, FLOAT, IDWriteInlineObject*, BOOL,
                                             BOOL, IUnknown*) override {
    return S_OK;
  }

 private:
  IDWriteBitmapRenderTarget* target_ = nullptr;
  IDWriteRenderingParams* params_ = nullptr;
  COLORREF colour_ = RGB(255, 255, 255);
  ULONG references_ = 1;
};

bool Ensure() {
  if (g_tried) return g_factory != nullptr;
  g_tried = true;
  if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5),
                                 reinterpret_cast<IUnknown**>(&g_factory))) ||
      g_factory == nullptr) {
    g_factory = nullptr;
    return false;
  }
  return true;
}

const Face& FaceFor(bool arabic) {
  return arabic ? g_arabic : g_latin;
}

/* The layout for a line, in the box's own pixels. */
IDWriteTextLayout* BuildLayout(const std::wstring& text, int width, int height, int pixels,
                               bool arabic, bool right_to_left, Align align) {
  if (!Ensure()) return nullptr;
  /* The caller says which language, never which family: a family name passed in
   * from outside is a second place the two callers can disagree, and that is how
   * the card came to draw boxes while the check said the text was shaped. */
  const Face& face = FaceFor(arabic);
  if (!face.resolved || (arabic ? !face.covers_arabic : !face.covers_latin)) return nullptr;
  IDWriteTextFormat* format = nullptr;
  if (FAILED(g_factory->CreateTextFormat(face.family.c_str(), face.collection,
                                         DWRITE_FONT_WEIGHT_NORMAL,
                                         DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                         static_cast<FLOAT>(pixels), L"ar", &format)) ||
      format == nullptr) {
    return nullptr;
  }
  format->SetReadingDirection(right_to_left ? DWRITE_READING_DIRECTION_RIGHT_TO_LEFT
                                            : DWRITE_READING_DIRECTION_LEFT_TO_RIGHT);
  /* Leading and trailing follow the reading direction on their own: in a
   * right-to-left paragraph the leading edge is the right one. Flipping them
   * here as well flipped them twice, which is why the Arabic card's program line
   * sat at the left where the reference has it at the right. */
  format->SetTextAlignment(align == Align::Start ? DWRITE_TEXT_ALIGNMENT_LEADING
                                                 : DWRITE_TEXT_ALIGNMENT_TRAILING);
  format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
  format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

  IDWriteTextLayout* layout = nullptr;
  const HRESULT created = g_factory->CreateTextLayout(
      text.c_str(), static_cast<UINT32>(text.size()), format,
      static_cast<FLOAT>(width > 0 ? width : 1), static_cast<FLOAT>(height > 0 ? height : 1),
      &layout);
  format->Release();
  if (FAILED(created)) return nullptr;
  return layout;
}

/* Fills a face from a file: the collection, the family name the file itself
 * declares, and whether that family has the characters its language needs. */
void ResolveFace(Face* face, const std::wstring& path) {
  face->path = path;
  face->collection = LoadCollection(path.c_str());
  if (face->collection == nullptr) return;
  if (face->collection->GetFontFamilyCount() == 0) return;
  IDWriteFontFamily* family = nullptr;
  if (FAILED(face->collection->GetFontFamily(0, &family)) || family == nullptr) return;
  IDWriteLocalizedStrings* names = nullptr;
  if (SUCCEEDED(family->GetFamilyNames(&names)) && names != nullptr) {
    wchar_t buffer[128] = {0};
    if (SUCCEEDED(names->GetString(0, buffer, 128))) face->family = buffer;
    names->Release();
  }
  IDWriteFont* font = nullptr;
  if (SUCCEEDED(family->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL,
                                             DWRITE_FONT_STRETCH_NORMAL,
                                             DWRITE_FONT_STYLE_NORMAL, &font)) &&
      font != nullptr) {
    BOOL has_arabic = FALSE;
    BOOL has_latin = FALSE;
    font->HasCharacter(0x0627, &has_arabic); /* ARABIC LETTER ALEF */
    font->HasCharacter(L'A', &has_latin);
    face->covers_arabic = has_arabic != FALSE;
    face->covers_latin = has_latin != FALSE;
    font->Release();
  }
  family->Release();
  face->resolved = !face->family.empty();
}

}  // namespace

void Configure(const std::wstring& latin_font, const std::wstring& arabic_font) {
  if (g_tried) return;
  if (!Ensure()) return;
  ResolveFace(&g_latin, latin_font);
  ResolveFace(&g_arabic, arabic_font);
}

bool Ready() {
  return Ensure() && g_latin.resolved && g_arabic.resolved && g_latin.covers_latin &&
         g_arabic.covers_arabic;
}

std::wstring Describe() {
  if (!g_tried) return L"the shaper was never configured";
  std::wstring out;
  for (const Face* face : {&g_latin, &g_arabic}) {
    out += face->resolved ? face->family : std::wstring(L"<no family>");
    out += face->covers_latin ? L" [latin yes]" : L" [latin no]";
    out += face->covers_arabic ? L" [arabic yes]" : L" [arabic no]";
    out += L" from ";
    const size_t slash = face->path.find_last_of(L'\\');
    out += slash == std::wstring::npos ? face->path : face->path.substr(slash + 1);
    out += L"; ";
  }
  return out;
}

bool Draw(HDC dc, const std::wstring& text, const RECT& box, int pixels, bool arabic,
          bool right_to_left, COLORREF colour, Align align, COLORREF background) {
  if (!Ready() || dc == nullptr) return false;
  const int width = box.right - box.left;
  const int height = box.bottom - box.top;
  if (width <= 0 || height <= 0) return false;

  IDWriteTextLayout* layout =
      BuildLayout(text, width, height, pixels, arabic, right_to_left, align);
  if (layout == nullptr) return false;

  IDWriteGdiInterop* interop = nullptr;
  if (FAILED(g_factory->GetGdiInterop(&interop)) || interop == nullptr) {
    layout->Release();
    return false;
  }
  IDWriteBitmapRenderTarget* target = nullptr;
  const HRESULT created = interop->CreateBitmapRenderTarget(dc, static_cast<UINT32>(width),
                                                            static_cast<UINT32>(height), &target);
  interop->Release();
  if (FAILED(created) || target == nullptr) {
    layout->Release();
    return false;
  }

  /* The target starts as undefined pixels, and it is blitted over the card, so
   * it is filled with what the box already holds. */
  HDC memory = target->GetMemoryDC();
  HBRUSH brush = ::CreateSolidBrush(background);
  RECT whole = {0, 0, width, height};
  ::FillRect(memory, &whole, brush);
  ::DeleteObject(brush);

  IDWriteRenderingParams* params = nullptr;
  if (FAILED(g_factory->CreateRenderingParams(&params))) params = nullptr;
  Renderer* renderer = new Renderer(target, params, colour);
  const HRESULT drawn = layout->Draw(nullptr, renderer, 0.0f, 0.0f);
  renderer->Release();
  layout->Release();

  if (SUCCEEDED(drawn)) {
    ::BitBlt(dc, box.left, box.top, width, height, memory, 0, 0, SRCCOPY);
  }
  if (params != nullptr) params->Release();
  target->Release();
  return SUCCEEDED(drawn);
}

Measurement Measure(const std::wstring& text, unsigned first_index, unsigned second_index,
                    bool right_to_left) {
  return MeasureIn(text, first_index, second_index, right_to_left, Align::Start, 600, 80, 16);
}

int TextWidth(const std::wstring& text, int pixels, bool arabic, bool right_to_left) {
  if (text.empty() || pixels <= 0) return 0;
  IDWriteTextLayout* layout =
      BuildLayout(text, 4096, pixels * 3, pixels, arabic, right_to_left, Align::Start);
  if (layout == nullptr) return 0;
  DWRITE_TEXT_METRICS metrics = {};
  int width = 0;
  if (SUCCEEDED(layout->GetMetrics(&metrics))) {
    width = static_cast<int>(metrics.widthIncludingTrailingWhitespace + 0.5f);
  }
  layout->Release();
  return width;
}

Measurement MeasureIn(const std::wstring& text, unsigned first_index, unsigned second_index,
                      bool right_to_left, Align align, int width, int height, int pixels) {
  Measurement out;
  if (!Ready()) {
    out.error = "the bundled faces are not loaded";
    return out;
  }
  IDWriteTextLayout* layout =
      BuildLayout(text, width, height, pixels, true, right_to_left, align);
  if (layout == nullptr) {
    out.error = "the layout could not be built";
    return out;
  }
  Renderer* renderer = new Renderer(nullptr, nullptr, RGB(255, 255, 255));
  const HRESULT drawn = layout->Draw(nullptr, renderer, 0.0f, 0.0f);
  out.shaped_glyphs = renderer->glyphs;
  renderer->Release();

  DWRITE_TEXT_METRICS line = {};
  if (SUCCEEDED(layout->GetMetrics(&line))) {
    out.line_left = line.left;
    out.line_width = line.width;
  }

  FLOAT x = 0;
  FLOAT y = 0;
  DWRITE_HIT_TEST_METRICS metrics = {};
  layout->HitTestTextPosition(first_index, false, &x, &y, &metrics);
  out.first_x = x;
  layout->HitTestTextPosition(second_index, false, &x, &y, &metrics);
  out.second_x = x;
  layout->Release();
  out.ok = SUCCEEDED(drawn);
  if (!out.ok) out.error = "the layout could not be drawn";
  return out;
}

EndCharacter CharacterAtLeftEnd(const std::wstring& text, bool right_to_left, Align align,
                                int width, int height, int pixels) {
  EndCharacter out;
  if (!Ready()) {
    out.error = "the bundled faces are not loaded";
    return out;
  }
  IDWriteTextLayout* layout =
      BuildLayout(text, width, height, pixels, true, right_to_left, align);
  if (layout == nullptr) {
    out.error = "the layout could not be built";
    return out;
  }
  DWRITE_TEXT_METRICS line = {};
  if (FAILED(layout->GetMetrics(&line)) || line.width <= 0) {
    layout->Release();
    out.error = "the line has no width to hit test";
    return out;
  }
  out.line_left = line.left;
  out.line_width = line.width;
  BOOL trailing = FALSE;
  BOOL inside = FALSE;
  DWRITE_HIT_TEST_METRICS metrics = {};
  const float x = line.left + 1.0f;
  const float y = static_cast<float>(height) / 2.0f;
  if (FAILED(layout->HitTestPoint(x, y, &trailing, &inside, &metrics))) {
    layout->Release();
    out.error = "the line could not be hit tested";
    return out;
  }
  out.index = metrics.textPosition;
  layout->Release();
  out.ok = true;
  return out;
}

}  // namespace text
}  // namespace gx
