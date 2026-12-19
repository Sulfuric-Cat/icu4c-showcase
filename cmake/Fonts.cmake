# =============================================================================
# cmake/Fonts.cmake - Noto fonts, downloaded at configure time (not committed)
# =============================================================================
#
# PROVIDES
#   ICU_SHOWCASE_FONT_DIR   directory containing the font files below
#   ICU_SHOWCASE_FONT_FILES list of their file names
#
# Every file is pinned to a commit of its upstream repository and verified
# with SHA-256 (computed from the downloaded file; the repositories publish
# no checksums). file(DOWNLOAD ... EXPECTED_HASH) skips the download when a
# file with the right hash is already there, so re-configuring is offline.
#
# All fonts are licensed under the SIL Open Font License 1.1.
#
#   Font                          Used for
#   NotoSans-Regular.ttf          Latin, Greek, Cyrillic (UI font)
#   NotoSansMono-Regular.ttf      fixed-width output (hex dumps, tables)
#   NotoSansArabic-Regular.ttf    Arabic
#   NotoSansHebrew-Regular.ttf    Hebrew
#   NotoSansDevanagari-Regular.ttf  Devanagari (Hindi)
#   NotoSansThai-Regular.ttf      Thai
#   NotoSansKhmer-Regular.ttf     Khmer (dictionary-based line breaking demo)
#   NotoSansCJKkr-Regular.otf     Han, Kana, Hangul. All "CJK xx" files cover
#                                 the same characters and differ in which
#                                 regional glyph shapes are the default; swap
#                                 in Sans/OTF/Japanese/NotoSansCJKjp-Regular.otf
#                                 (and its hash) for Japanese shapes.
#   NotoColorEmoji.ttf            color emoji as PNG bitmaps (CBDT/CBLC). The
#                                 COLRv1 variant in the same repository needs
#                                 a vector renderer that ImGui does not have.
# =============================================================================

include_guard(GLOBAL)

set(ICU_SHOWCASE_FONT_DIR "${CMAKE_BINARY_DIR}/fonts" CACHE PATH "Directory of the downloaded Noto fonts")

set(_noto_base  "https://raw.githubusercontent.com/notofonts/notofonts.github.io/1b7533d520de10deaac4179bd5c4735410868e2f/fonts")
set(_cjk_base   "https://raw.githubusercontent.com/notofonts/noto-cjk/523d033d6cb47f4a80c58a35753646f5c3608a78")       # tag Sans2.004
set(_emoji_base "https://raw.githubusercontent.com/googlefonts/noto-emoji/e20cbc2bbec1926686be9f9bee7d1d2cfa1fea0e")   # tag v2026-09-24-unicode18_0

# "<url>|<sha256>" per font.
set(_fonts
    "${_noto_base}/NotoSans/hinted/ttf/NotoSans-Regular.ttf|478c558ea716033cd60c03438f628dfa75694dcf6b5f6d505a2f05fd2b4f3823"
    "${_noto_base}/NotoSansMono/hinted/ttf/NotoSansMono-Regular.ttf|db4d43374dcaf3d613296f6305c98b6c6a6a479fafa0c59fc4b5f3d3fafbf7d0"
    "${_noto_base}/NotoSansArabic/hinted/ttf/NotoSansArabic-Regular.ttf|bdff3e5659d67e67def05b33f749683b9376ae819d65d3dd62ac4640b3aaef48"
    "${_noto_base}/NotoSansHebrew/hinted/ttf/NotoSansHebrew-Regular.ttf|cdefaf8efd47045f6820928eba84db5bed7557539328952b5f828315485e02ee"
    "${_noto_base}/NotoSansDevanagari/hinted/ttf/NotoSansDevanagari-Regular.ttf|4e3c66638958c3e2ab5d37f47a8deb89fffeb7be9985c665a519bbc7ba762313"
    "${_noto_base}/NotoSansThai/hinted/ttf/NotoSansThai-Regular.ttf|61cf814eec46b294d6ea4401ac295d0cecd5207bd2331dcc5a15e7301d30ee44"
    "${_noto_base}/NotoSansKhmer/hinted/ttf/NotoSansKhmer-Regular.ttf|e66675f2082788f0511a714bef5a1748928294b38c8e286a96ea73a864b5e605"
    "${_cjk_base}/Sans/OTF/Korean/NotoSansCJKkr-Regular.otf|6bcb2a0703aa137e874fc2dffa85f6c21ba9a67fa329e81b8c801663af7e992a"
    "${_emoji_base}/2D/fonts/NotoColorEmoji.ttf|15671215ab769fdc7162a045d56fd7d7e477c51b04e6b3c761d914d8fdd6cc44"
)

set(ICU_SHOWCASE_FONT_FILES "")
foreach(_font IN LISTS _fonts)
    string(REPLACE "|" ";" _font "${_font}")
    list(GET _font 0 _url)
    list(GET _font 1 _sha256)
    get_filename_component(_name "${_url}" NAME)
    file(DOWNLOAD "${_url}" "${ICU_SHOWCASE_FONT_DIR}/${_name}"
         EXPECTED_HASH "SHA256=${_sha256}"
         TLS_VERIFY ON
         STATUS _status)
    list(GET _status 0 _code)
    if(NOT _code EQUAL 0)
        message(FATAL_ERROR "cmake/Fonts.cmake: downloading ${_url} failed: ${_status}")
    endif()
    list(APPEND ICU_SHOWCASE_FONT_FILES "${_name}")
endforeach()

list(LENGTH ICU_SHOWCASE_FONT_FILES _count)
message(STATUS "Fonts: ${_count} Noto fonts in ${ICU_SHOWCASE_FONT_DIR}")
