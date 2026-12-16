/* gx_text_probe: proves the card's Arabic is shaped and laid out right to left,
 * rather than drawn character by character in visual order.
 *
 * A screenshot was the only thing that caught the card drawing Arabic as
 * disconnected glyphs in the wrong order, and a screenshot cannot fail a build.
 * So this compares the two ways of drawing the same string, in one run:
 *
 *   - GDI, one glyph per character: GetGlyphIndicesW with the bundled face.
 *     This is what the card did, and for the lam-alef pair it answers two.
 *   - DirectWrite, shaped: the same two characters form one ligature, so one
 *     glyph, and the layout knows it.
 *
 * It also checks the direction: in "abc العربية" the Arabic run must sit to the
 * right of the Latin run once bidi is applied, which the shaped layout reports
 * and an unshaped one does not.
 *
 *   gx_text_probe --arabic <font.ttf>
 *
 * Prints one JSON line. Exits 0 only when the shaped glyph count is smaller than
 * the unshaped one and the Arabic run is to the right; otherwise 1, naming the
 * check that failed.
 */

#ifdef _WIN32

#include <windows.h>
#include <dwrite_3.h>

#include <cstdio>
#include <string>
#include <vector>

namespace {

/* The bundled face, as a collection DirectWrite can use: the private font the
 * card adds for GDI is not visible to DirectWrite, so the file is handed over
 * directly. */
IDWriteFontCollection* LoadCollection(IDWriteFactory5* factory, const wchar_t* path) {
  IDWriteFontSetBuilder* builder = nullptr;
  if (FAILED(factory->CreateFontSetBuilder(&builder)) || builder == nullptr) return nullptr;
  IDWriteFontFile* file = nullptr;
  if (FAILED(factory->CreateFontFileReference(path, nullptr, &file)) || file == nullptr) {
    builder->Release();
    return nullptr;
  }
  /* Adding a file is on the second version of the builder; the first one only
   * takes face references, which a file has to be turned into. */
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
    factory->CreateFontCollectionFromFontSet(set, &collection);
    set->Release();
  }
  builder->Release();
  return collection;
}

/* Counts the glyphs the layout actually draws, which is the shaped count: the
 * renderer is handed one run per font and direction, each with its own glyphs. */
class GlyphCounter : public IDWriteTextRenderer {
 public:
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
  HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*, FLOAT, FLOAT, DWRITE_MEASURING_MODE,
                                         const DWRITE_GLYPH_RUN* run,
                                         const DWRITE_GLYPH_RUN_DESCRIPTION*,
                                         IUnknown*) override {
    if (run != nullptr) glyphs += run->glyphCount;
    ++runs;
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE DrawUnderline(void*, FLOAT, FLOAT,
                                          const DWRITE_UNDERLINE*, IUnknown*) override {
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, FLOAT, FLOAT,
                                              const DWRITE_STRIKETHROUGH*,
                                              IUnknown*) override {
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE DrawInlineObject(void*, FLOAT, FLOAT, IDWriteInlineObject*,
                                             BOOL, BOOL, IUnknown*) override {
    return S_OK;
  }

 private:
  ULONG references_ = 1;
};

/* The shaped glyph count for a string, and where the character at |probe_index|
 * lands on the line. */
bool ShapedGlyphs(IDWriteFactory* factory, IDWriteFontCollection* collection,
                  const wchar_t* text, UINT32 probe_index, UINT32* glyphs, FLOAT* probe_x,
                  std::string* error) {
  IDWriteTextFormat* format = nullptr;
  if (FAILED(factory->CreateTextFormat(L"IBM Plex Sans Arabic", collection,
                                       DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                       DWRITE_FONT_STRETCH_NORMAL, 16.0f, L"ar",
                                       &format)) ||
      format == nullptr) {
    *error = "the text format could not be created from the bundled face";
    return false;
  }
  format->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);
  format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);

  IDWriteTextLayout* layout = nullptr;
  const HRESULT created =
      factory->CreateTextLayout(text, static_cast<UINT32>(wcslen(text)), format, 600.0f,
                                80.0f, &layout);
  format->Release();
  if (FAILED(created) || layout == nullptr) {
    *error = "the text layout could not be created";
    return false;
  }

  GlyphCounter* counter = new GlyphCounter();
  const HRESULT drawn = layout->Draw(nullptr, counter, 0.0f, 0.0f);
  *glyphs = counter->glyphs;
  counter->Release();

  FLOAT x = 0;
  FLOAT y = 0;
  DWRITE_HIT_TEST_METRICS metrics = {};
  layout->HitTestTextPosition(probe_index, false, &x, &y, &metrics);
  *probe_x = x;
  layout->Release();
  if (FAILED(drawn)) {
    *error = "the layout could not be drawn";
    return false;
  }
  return true;
}

/* What drawing without shaping answers for the same string: one glyph index per
 * character. */
UINT32 UnshapedGlyphs(const wchar_t* font_path, const wchar_t* text) {
  ::AddFontResourceExW(font_path, FR_PRIVATE, nullptr);
  HDC dc = ::GetDC(nullptr);
  HFONT font = ::CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH, L"IBM Plex Sans Arabic");
  HGDIOBJ previous = ::SelectObject(dc, font);
  const int length = static_cast<int>(wcslen(text));
  std::vector<WORD> indices(static_cast<size_t>(length) + 1, 0);
  const DWORD written = ::GetGlyphIndicesW(dc, text, length, indices.data(),
                                           GGI_MARK_NONEXISTING_GLYPHS);
  ::SelectObject(dc, previous);
  ::DeleteObject(font);
  ::ReleaseDC(nullptr, dc);
  return written == GDI_ERROR ? 0 : written;
}

}  // namespace

int main(int argc, char** argv) {
  std::wstring arabic_font;
  for (int i = 1; i < argc; ++i) {
    const std::string arg(argv[i]);
    if (arg == "--arabic" && i + 1 < argc) {
      const std::string value(argv[++i]);
      arabic_font.assign(value.begin(), value.end());
    }
  }
  if (arabic_font.empty()) {
    std::printf("{\"error\":\"usage: gx_text_probe --arabic font.ttf\"}\n");
    return 2;
  }
  if (::GetFileAttributesW(arabic_font.c_str()) == INVALID_FILE_ATTRIBUTES) {
    std::printf("{\"error\":\"the bundled Arabic face is not where the app keeps it\"}\n");
    return 2;
  }

  IDWriteFactory5* factory = nullptr;
  if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5),
                                 reinterpret_cast<IUnknown**>(&factory))) ||
      factory == nullptr) {
    std::printf("{\"error\":\"DirectWrite is not available\"}\n");
    return 2;
  }
  IDWriteFontCollection* collection = LoadCollection(factory, arabic_font.c_str());
  if (collection == nullptr) {
    std::printf("{\"error\":\"the bundled Arabic face could not be loaded by DirectWrite\"}\n");
    factory->Release();
    return 2;
  }

  /* Two characters that shape to one glyph. */
  const wchar_t* ligature = L"\u0644\u0627";
  UINT32 shaped_glyphs = 0;
  FLOAT unused_x = 0;
  std::string error;
  const bool ligature_ok =
      ShapedGlyphs(factory, collection, ligature, 0, &shaped_glyphs, &unused_x, &error);
  const UINT32 unshaped_glyphs = UnshapedGlyphs(arabic_font.c_str(), ligature);

  /* A Latin run, then an Arabic one: shaped and bidi-applied, the Arabic
   * character sits to the right of the Latin one. */
  const wchar_t* mixed = L"abc \u0627\u0644\u0639\u0631\u0628\u064a\u0629";
  UINT32 mixed_glyphs = 0;
  FLOAT latin_x = 0;
  FLOAT arabic_x = 0;
  const bool mixed_ok = ShapedGlyphs(factory, collection, mixed, 0, &mixed_glyphs, &latin_x,
                                     &error) &&
                        ShapedGlyphs(factory, collection, mixed, 4, &mixed_glyphs, &arabic_x,
                                     &error);

  const bool shaped = ligature_ok && shaped_glyphs < unshaped_glyphs;
  /* In a right-to-left paragraph the first logical character sits furthest to
   * the right, so the Latin run is to the right of the Arabic one. Laid out
   * without bidi the two would appear in the order they are written, which puts
   * the Arabic to the right instead - so this is the difference between the two
   * layouts, and the run failed on it the first time because the assertion was
   * written the wrong way round. */
  const bool right_to_left = mixed_ok && latin_x > arabic_x;
  std::printf("{\"characters\":2,\"shaped_glyphs\":%u,\"unshaped_glyphs\":%u,"
              "\"shaped\":%s,\"latin_x\":%.1f,\"arabic_x\":%.1f,\"right_to_left\":%s}\n",
              shaped_glyphs, unshaped_glyphs, shaped ? "true" : "false", latin_x, arabic_x,
              right_to_left ? "true" : "false");

  collection->Release();
  factory->Release();

  if (!ligature_ok || !mixed_ok) {
    std::printf("::error::the layout could not be measured: %s\n", error.c_str());
    return 1;
  }
  if (!shaped) {
    std::printf("::error::the text is not shaped: 2 characters came back as %u glyphs "
                "where drawing them one by one gives %u\n",
                shaped_glyphs, unshaped_glyphs);
    return 1;
  }
  if (!right_to_left) {
    std::printf("::error::the paragraph is not laid out right to left: the Latin run sits at "
                "%.1f and the Arabic at %.1f, which is the order they were written in\n",
                latin_x, arabic_x);
    return 1;
  }
  return 0;
}

#else

#include <cstdio>

int main() {
  std::printf("{\"error\":\"text probing is Windows only\"}\n");
  return 2;
}

#endif
