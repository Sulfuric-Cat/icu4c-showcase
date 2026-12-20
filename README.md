# icu4c-showcase

> **This is my personal self-study project.** It is not an actively developed or maintained project and is
> not meant for production use.

A desktop app that demonstrates [ICU4C](https://icu.unicode.org/) 79.1 in C++20, one tab per API area, with
editable input and live output. Text that needs shaping is rendered by a small
ICU + HarfBuzz + FreeType pipeline.

The repository is written to be copied from:

- **`cmake/*.cmake`**: one self-contained file per dependency, each building its library **from source** and
  exposing namespaced targets (`ICU::uc`, `Freetype::Freetype`, `harfbuzz::harfbuzz`, ...).
- **`src/demos/<area>/`**: one `.hpp`/`.cpp` pair per feature with the ICU calls as plain functions (no GUI
  code). Each header starts with the headers, libraries and APIs it shows and a link to the user guide.
- **`src/textrender/`**: a reusable text renderer (itemize, shape, line-break, rasterize into a glyph atlas).

![Text pipeline tab](docs/text-pipeline.png)

## Build

Requirements: CMake 4.2 or newer, a C++20 compiler, Git (to apply two patch files), and an internet connection
for the first configure (sources, fonts and a private Python are downloaded and hash-checked). On Linux also
the X11/Wayland development files for GLFW:
`sudo apt install ninja-build xorg-dev libwayland-dev libxkbcommon-dev wayland-protocols`.

Each preset has a configure preset, `-debug` and `-release` build presets and (where the result can run on the
build machine) a `-test` preset that tests the Release build.

| Preset | Generator and toolchain |
|---|---|
| `windows-vs2026-clangcl` (primary) | Visual Studio 18 2026, x64, ClangCL toolset |
| `windows-vs2026-msvc` | Visual Studio 18 2026, x64, MSVC v145 |
| `windows-vs2026-clangcl-arm64` | Visual Studio 18 2026, ARM64, ClangCL (cross build on x64 hosts; no test preset). Needs the Visual Studio component "MSVC ARM64/ARM64EC build tools"; without it configure stops with "No CMAKE_C_COMPILER could be found" |
| `windows-ninja-clangcl` | Ninja Multi-Config with `clang-cl` (run from a VS Developer Prompt, or VS Code). The first `clang-cl` on `PATH` is used; it must be the one bundled with Visual Studio, or at least as new as its standard library requires |
| `linux-gcc`, `linux-clang` | Ninja Multi-Config with GCC / Clang |
| `macos-clang` | Ninja Multi-Config with Apple Clang |

```sh
cmake --preset windows-vs2026-clangcl
cmake --build --preset windows-vs2026-clangcl-release
ctest --preset windows-vs2026-clangcl-test
build/windows-vs2026-clangcl/bin/Release/icu4c-showcase
```

The first build compiles ICU (several hundred files) and everything else from source. To limit memory use, cap the
parallelism, for example with Visual Studio generators:
`cmake --build --preset windows-vs2026-clangcl-release -- /m:1 /p:MultiProcMaxCount=3 /p:CL_MPCount=3`.

Options (`-D<name>=<value>` at configure time):

| Option | Default | Effect |
|---|---|---|
| `ICU_SHOWCASE_WITH_LAYOUT` | `ON` | `OFF` drops zlib, libpng, FreeType + HarfBuzz, icu-le-hb, layoutex and the three layout tabs; ImGui then uses its built-in stb_truetype font loader (no color emoji) |
| `ICU_BUILD_SHARED` | `OFF` | Build ICU (and icu-le-hb, layoutex) as shared libraries |
| `HARFBUZZ_UNITY_BUILD` | `ON` | `OFF` compiles HarfBuzz file by file instead of as one translation unit: slower, far less memory |
| `ICU_SHOWCASE_BUILD_APP`, `ICU_SHOWCASE_BUILD_TESTS` | `ON` | Build the GUI / the tests |

App options: `--tab <name>`, `--font-dir <dir>`, and for automated runs `--frames <n> --screenshot <file> --hidden`.

## Dependency policy

**Every third-party library is built from source. No system-installed copy is ever used.**

- Nothing in this repository calls `find_package` for a third-party library. `FETCHCONTENT_TRY_FIND_PACKAGE_MODE`
  is `NEVER`, and `CMAKE_DISABLE_FIND_PACKAGE_<Pkg>` is set for ICU, ZLIB, PNG, Freetype, HarfBuzz and glfw3 as a
  safety net.
- Allowed exceptions, each commented where it is used: what the OS or SDK provides (Threads, X11/Wayland
  development files, Apple frameworks, the Windows SDK) and build tools (CMake, the compilers, and Git for
  `git apply`).
- **Python is not taken from the system either.** `cmake/Python.cmake` downloads a pinned, hash-checked CPython
  from [python-build-standalone](https://github.com/astral-sh/python-build-standalone) for the build host into
  the build tree, installs hash-pinned modules into it, always runs it in isolated mode (`-I`), and stops the
  configure step if any script resolved a different interpreter. It is only used to generate the OpenGL loader
  with glad2.
- Fetched sources are never edited. The two changes needed are small patch files in `cmake/patches/`.
- CI checks the result: on Linux `ldd` (and on macOS `otool -L`, on Windows `dumpbin /dependents`) must not show
  a system libicu, libz, libpng, libfreetype or libharfbuzz.

### Dependency graph

```
Python (private, build host only) ----------------------------> glad::gl (generated at build time)

ICU::data <-- ICU::uc <-- ICU::i18n <-- ICU::io
                 ^
ZLIB::ZLIB <-- PNG::PNG <--+
                           +-- Freetype::Freetype <==> harfbuzz::harfbuzz     one static cycle
ICU::uc <------------------------------------------- harfbuzz::icu
harfbuzz::harfbuzz + ICU::uc <-- icu-le-hb::icu-le-hb <-- ICU::lx (layoutex)

glfw + Freetype::Freetype <-- imgui::imgui
platform only: Threads, X11/Wayland, Apple frameworks, Windows SDK (OpenGL is loaded at run time)
```

### Pinned versions

| Dependency | Version | How it is built (`cmake/`) |
|---|---|---|
| ICU4C | 79.1 (Unicode 18.0, CLDR 49, tzdata 2026e) | `ICU.cmake`: native CMake targets from ICU's own `sources.txt` lists; prebuilt data embedded with genccode; host tools built in a nested configure when cross compiling |
| zlib | 1.4 | `ZLIB.cmake`: upstream CMake |
| libpng | 1.6.59 | `PNG.cmake`: source list (its `find_package(ZLIB)` cannot coexist with the safety net) |
| FreeType | 2.15.0 | `FreeTypeHarfBuzz.cmake`: source list; zlib, libpng and HarfBuzz enabled |
| HarfBuzz | 15.2.0 | `FreeTypeHarfBuzz.cmake`: `harfbuzz.cc`; FreeType and ICU enabled |
| icu-le-hb | 2.0.0 + 1 patch | `IcuLeHb.cmake`: source list |
| ICU layoutex | 79.1 | `ICULayoutEx.cmake`: source list, included last |
| GLFW | 3.5.1 | `GLFW.cmake`: upstream CMake |
| glad2 | 2.0.8 + 1 patch | `Glad.cmake`: upstream `glad_add_library`, run by the private Python |
| Dear ImGui | 1.93.1 | `ImGui.cmake`: source list, FreeType font loader, `IMGUI_USE_WCHAR32` |
| CPython | 3.14.11 (python-build-standalone 20261215) | `Python.cmake`: downloaded, build tool only |
| Noto fonts | pinned commits | `Fonts.cmake`: downloaded at configure time, not committed |

FreeType and HarfBuzz depend on each other. Both are built as static libraries in one pass, each with the other
enabled; `cmake/FreeTypeHarfBuzz.cmake` explains the cycle and why no bootstrap build is needed.

## Features

Status is blank for stable API. The logic files have no ImGui dependency; `*_panel.cpp` next to them only draws.

| Tab | Files (`src/demos/`) | Shows | Status |
|---|---|---|---|
| Strings & properties | [strings/unicode_string](src/demos/strings/unicode_string.hpp), [strings/utf_iteration](src/demos/strings/utf_iteration.hpp), [strings/char_properties](src/demos/strings/char_properties.hpp) | `UnicodeString`, UTF-8/16/32 iteration with macros and the header-only C++ iterators, `UText`, character properties, names, emoji, `UnicodeSet` | `utfiterator.h`: draft (ICU 78) |
| Case mapping | [casemap/case_mapping](src/demos/casemap/case_mapping.hpp) | `CaseMap`, `Edits`, locale tailoring (tr, lt, el, nl), titlecase options, `ucasemap` | |
| Normalization | [normalization/normalization](src/demos/normalization/normalization.hpp) | `Normalizer2` (NFC/NFD/NFKC/NFKD/NFKC_Casefold), quick check, `FilteredNormalizer2`, `CanonicalIterator`, `unorm_compare` | |
| BiDi & Arabic shaping | [bidi/bidi](src/demos/bidi/bidi.hpp) | `ubidi` levels, runs and reordering, `ubiditransform`, `u_shapeArabic` | |
| Boundaries | [breaks/breaks](src/demos/breaks/breaks.hpp) | character / word / line / sentence `BreakIterator`, dictionary breaks (Thai, Khmer, CJK), `lb`/`lw`/`ss` keywords, custom rules, `FilteredBreakIteratorBuilder` | |
| Conversion | [conversion/converters](src/demos/conversion/converters.hpp), [conversion/charset_detection](src/demos/conversion/charset_detection.hpp) | `ucnv` (codepages, SCSU, BOCU-1, callbacks, fallbacks), BOM detection, `ucnvsel`, `ucsdet` | |
| Locales | [locales/locale](src/demos/locales/locale.hpp), [locales/resource_bundle](src/demos/locales/resource_bundle.hpp) | `Locale`, `LocaleBuilder`, likely subtags, canonicalization, `LocaleMatcher`, `LocaleDisplayNames`, `Region`, `ulocdata`, `ucurr`, `NumberingSystem`; `ResourceBundle` incl. a bundle compiled by genrb at build time ([data/showcase_bundle](data/showcase_bundle)) | |
| Collation | [collation/collator](src/demos/collation/collator.hpp) | `Collator` strength and attributes, tailoring rules, sort keys, `CollationElementIterator`, `AlphabeticIndex`, `StringSearch` | |
| Numbers | [numbers/number_formatter](src/demos/numbers/number_formatter.hpp), [numbers/legacy_number_formats](src/demos/numbers/legacy_number_formats.hpp) | `NumberFormatter` skeletons and fluent API, compact / scientific / currency / percent / units, usage-based unit conversion, rounding modes, `NumberRangeFormatter`, `SimpleNumberFormatter`, field positions; `DecimalFormat`, parsing, `RuleBasedNumberFormat`, `ScientificNumberFormatter`, `MeasureFormat`, `PluralRules` | |
| Date & time | [datetime/calendars](src/demos/datetime/calendars.hpp), [datetime/date_format](src/demos/datetime/date_format.hpp) | calendar systems, `TimeZone`, `TimeZoneNames`, `BasicTimeZone` transitions, `TimeZoneFormat`, `VTimeZone`, Windows zone ids; `DateFormat`, `DateTimePatternGenerator`, `DateIntervalFormat`, `RelativeDateTimeFormatter`, Universal Time Scale | |
| Messages & lists | [messages/message_format](src/demos/messages/message_format.hpp) | `MessageFormat` (plural, select, selectordinal), MessageFormat 2.0, `ListFormatter` with `FormattedValue` spans, `SimpleFormatter` | **MessageFormat 2.0: technology preview** |
| Transliteration | [translit/transliteration](src/demos/translit/transliteration.hpp) | built-in ids, compound ids with filters, inverses, custom rules | |
| Regular expressions | [regex/regex](src/demos/regex/regex.hpp) | `RegexPattern` / `RegexMatcher`, Unicode properties and sets in patterns, flags, groups, replace, split | |
| Security & IDN | [security/security](src/demos/security/security.hpp) | `IDNA` (UTS #46), `usprep` profiles, `uspoof` (restriction level, confusables, skeleton) | |
| I/O | [io/ustdio_demo](src/demos/io/ustdio_demo.hpp) | `u_fprintf`, `u_sscanf`, `UFILE` with a charset, `ustream` | |
| Data internals | [internals/tries](src/demos/internals/tries.hpp) | `BytesTrie`, `UCharsTrie`, `UCPTrie` / `UMutableCPTrie`, ICU / Unicode / CLDR / tzdata versions | |
| Paragraph Layout | [layout/paragraph_layout](src/demos/layout/paragraph_layout.hpp) | `icu::ParagraphLayout` with a FreeType-backed `LEFontInstance`, lines at an adjustable width, per-run direction, font, glyphs and positions | legacy component, needs icu-le-hb |
| Text pipeline | [layout/text_pipeline](src/demos/layout/text_pipeline.hpp), [src/textrender](src/textrender/text_layout.hpp) | ICU itemizes (bidi, script, font runs) and finds line breaks, HarfBuzz shapes, FreeType rasterizes; runs, glyph ids, clusters and advances shown next to the rendered text and compared with ParagraphLayout | |
| hb-icu | [layout/hb_icu](src/demos/layout/hb_icu.hpp) | HarfBuzz's built-in Unicode functions against `hb_icu_get_unicode_funcs()`, both Unicode versions, `hb_icu_script_to_script()` | |

### Text rendering

Dear ImGui maps one code point to one glyph, left to right, so it cannot shape text. The UI itself uses ImGui
with its FreeType font loader and the Noto fonts (color emoji included). Shaped text goes through
`src/textrender`:

| File | Role |
|---|---|
| [font.hpp](src/textrender/font.hpp) | one FreeType face + HarfBuzz font per file, fallback list |
| [text_layout.hpp](src/textrender/text_layout.hpp) | itemize (ICU) -> shape (HarfBuzz) -> break lines (ICU) -> reorder (ICU) |
| [glyph_atlas.hpp](src/textrender/glyph_atlas.hpp) | FreeType rasterizes into an RGBA atlas keyed by glyph id; no GL or ImGui |
| [imgui_text.hpp](src/textrender/imgui_text.hpp) | the only ImGui / OpenGL part: uploads the atlas and draws quads with `ImDrawList` |

## Notes from building this

- **icu-le-hb 2.0.0 with a static ICU** needs the upstream fix that came after the release
  (`cmake/patches/icu-le-hb/`). Its script table predates Unicode 11, so newer scripts are shaped without a
  script tag.
- **Clang 22 with the MSVC ABI (clang-cl 22.1.3)** miscompiles `delete[]` on arrays of ICU objects.
  `cmake/ICU.cmake` adds `-fclang-abi-compat=21` for that compiler; the comment there has the details and
  `tests/icu_build_test.cpp` has the regression check.
- **`UIDNA_DEFAULT` already means nontransitional** since ICU 76; transitional processing has to be requested
  by leaving those flags out.
- **Noto Color Emoji is a bitmap font** with one 109 px strike. FreeType needs libpng for it, ImGui needs a
  rasterizer density to scale it, and `FT_Face::units_per_EM` is not usable for it (the `head` table is).
- HarfBuzz 15.2.0's built-in tables and ICU 79.1 are both Unicode 18.0, so the hb-icu tab reports identical
  results; that is the expected outcome.

## Tests

`ctest` runs seven executables without a window: two check that the dependency builds link and report the
pinned versions, four cover the plain demo functions, and `layout_test` covers the pipeline's run and glyph
output, line breaking, the glyph atlas, ParagraphLayout and hb-icu. They need no test framework
(`tests/check.hpp`).

CI (GitHub Actions) builds and tests `windows-vs2026-clangcl`, `windows-vs2026-msvc`, `linux-gcc`,
`linux-clang`, `macos-clang` and `windows-ninja-clangcl`, builds `windows-vs2026-clangcl-arm64`, and runs the
dependency checks above.

## Third-party licenses

Everything below is downloaded at configure time; none of it is committed to this repository.

| Component | License |
|---|---|
| ICU4C (incl. layoutex) | Unicode License v3 (`Unicode-3.0`) |
| zlib | zlib License |
| libpng | PNG Reference Library License version 2 |
| FreeType | dual-licensed FreeType License (FTL) or GPLv2; **this project uses it under the FTL**. Portions of this software are copyright © The FreeType Project (www.freetype.org). All rights reserved. |
| HarfBuzz | "Old MIT" license |
| icu-le-hb | ICU License (the MIT/X11-style license used by ICU 1.8.1 to 57) |
| GLFW | zlib/libpng License |
| Dear ImGui | MIT License |
| glad2 | generator: MIT License; the generated loader is derived from the Khronos API registry (Apache License 2.0) |
| Noto fonts | SIL Open Font License 1.1 |
| CPython (python-build-standalone) | PSF License 2.0 (bundled components under their own licenses); used only as a build tool |
| Jinja2, MarkupSafe | BSD 3-Clause; used only by the build tool |

## License

The code in this repository is under the [MIT License](LICENSE).
