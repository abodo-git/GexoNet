#include "win/text_shaping.h"

#include <dwrite_3.h>

#include <cstdio>
#include <vector>

namespace gx {
namespace text {
namespace {

IDWriteFactory5* g_factory = nullptr;
IDWriteFontCollection* g_latin = nullptr;
IDWriteFontCollection* g_arabic = nullptr;
bool g_tried = false;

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

IDWriteFontCollection* CollectionFor(bool arabic) {
  return arabic ? g_arabic : g_latin;
}

/* The layout for a line, in the box's own pixels. */
IDWriteTextLayout* BuildLayout(const std::wstring& text, int width, int height, int pixels,
                               bool arabic, bool right_to_left, Align align) {
  if (!Ensure()) return nullptr;
  IDWriteFontCollection* collection = CollectionFor(arabic);
  const wchar_t* family = arabic ? L"IBM Plex Sans Arabic" : L"IBM Plex Sans";
  IDWriteTextFormat* format = nullptr;
  if (FAILED(g_factory->CreateTextFormat(family, collection, DWRITE_FONT_WEIGHT_NORMAL,
                                         DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                         static_cast<FLOAT>(pixels), L"ar", &format)) ||
      format == nullptr) {
    return nullptr;
  }
  format->SetReadingDirection(right_to_left ? DWRITE_READING_DIRECTION_RIGHT_TO_LEFT
                                            : DWRITE_READING_DIRECTION_LEFT_TO_RIGHT);
  const bool start = align == Align::Start;
  const bool at_right = right_to_left ? start : !start;
  format->SetTextAlignment(at_right ? DWRITE_TEXT_ALIGNMENT_TRAILING
                                    : DWRITE_TEXT_ALIGNMENT_LEADING);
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

}  // namespace

void Configure(const std::wstring& latin_font, const std::wstring& arabic_font) {
  if (g_tried) return;
  if (!Ensure()) return;
  g_latin = LoadCollection(latin_font.c_str());
  g_arabic = LoadCollection(arabic_font.c_str());
}

bool Ready() {
  return Ensure() && g_latin != nullptr && g_arabic != nullptr;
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
  Measurement out;
  if (!Ready()) {
    out.error = "the bundled faces are not loaded";
    return out;
  }
  IDWriteTextLayout* layout = BuildLayout(text, 600, 80, 16, true, right_to_left, Align::Start);
  if (layout == nullptr) {
    out.error = "the layout could not be built";
    return out;
  }
  Renderer* renderer = new Renderer(nullptr, nullptr, RGB(255, 255, 255));
  const HRESULT drawn = layout->Draw(nullptr, renderer, 0.0f, 0.0f);
  out.shaped_glyphs = renderer->glyphs;
  renderer->Release();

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

}  // namespace text
}  // namespace gx
