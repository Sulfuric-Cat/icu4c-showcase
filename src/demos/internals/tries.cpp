#include "demos/internals/tries.hpp"

#include <memory>

#include <unicode/bytestrie.h>
#include <unicode/bytestriebuilder.h>
#include <unicode/coll.h>
#include <unicode/locid.h>
#include <unicode/putil.h>
#include <unicode/timezone.h>
#include <unicode/uchar.h>
#include <unicode/ucharstrie.h>
#include <unicode/ucharstriebuilder.h>
#include <unicode/ucnv.h>
#include <unicode/ucptrie.h>
#include <unicode/ulocdata.h>
#include <unicode/umutablecptrie.h>
#include <unicode/unistr.h>
#include <unicode/uversion.h>

#include "common/icu_text.hpp"

namespace demo {

static std::string describe(UStringTrieResult result, int32_t value) {
    switch (result) {
        case USTRINGTRIE_NO_MATCH: return "no match";
        case USTRINGTRIE_NO_VALUE: return "no value (prefix of a longer key)";
        case USTRINGTRIE_FINAL_VALUE: return "final value " + std::to_string(value);
        case USTRINGTRIE_INTERMEDIATE_VALUE: return "value " + std::to_string(value) + ", longer keys follow";
    }
    return "";
}

TrieLookup bytes_trie_lookup(const std::vector<TrieEntry>& entries, const std::string& input) {
    TrieLookup lookup;
    UErrorCode status = U_ZERO_ERROR;
    icu::BytesTrieBuilder builder(status);
    for (const TrieEntry& entry : entries) {
        builder.add(entry.key, entry.value, status);    // duplicate keys are an error
    }
    // buildStringPiece gives the serialized form: a plain byte array that
    // could be stored in a file or a resource bundle.
    const icu::StringPiece serialized = builder.buildStringPiece(USTRINGTRIE_BUILD_SMALL, status);
    if (U_FAILURE(status)) {
        lookup.error = showcase::error_name(status);
        return lookup;
    }
    lookup.serialized_size = serialized.length();
    icu::BytesTrie trie(serialized.data());

    // Walk the input one byte at a time. After each step the trie says
    // whether the bytes so far are a key, a prefix of one, or neither.
    for (size_t i = 0; i < input.size(); ++i) {
        const UStringTrieResult result = trie.next(static_cast<uint8_t>(input[i]));
        const bool has_value = USTRINGTRIE_HAS_VALUE(result);
        const int32_t value = has_value ? trie.getValue() : 0;
        lookup.steps.push_back({input.substr(0, i + 1), describe(result, value)});
        if (has_value) {
            lookup.prefix_matches.push_back({input.substr(0, i + 1), value});
        }
        if (result == USTRINGTRIE_NO_MATCH) {
            break;
        }
    }

    icu::BytesTrie::Iterator iterator(serialized.data(), 0, status);
    while (iterator.next(status) && U_SUCCESS(status)) {
        const icu::StringPiece key = iterator.getString();
        lookup.all_entries.push_back({std::string(key.data(), static_cast<size_t>(key.length())), iterator.getValue()});
    }
    return lookup;
}

TrieLookup uchars_trie_lookup(const std::vector<TrieEntry>& entries, const std::string& input) {
    TrieLookup lookup;
    UErrorCode status = U_ZERO_ERROR;
    icu::UCharsTrieBuilder builder(status);
    for (const TrieEntry& entry : entries) {
        builder.add(showcase::from_utf8(entry.key), entry.value, status);
    }
    icu::UnicodeString serialized;
    builder.buildUnicodeString(USTRINGTRIE_BUILD_SMALL, serialized, status);
    if (U_FAILURE(status)) {
        lookup.error = showcase::error_name(status);
        return lookup;
    }
    lookup.serialized_size = serialized.length();
    icu::UCharsTrie trie(serialized.getBuffer());

    const icu::UnicodeString text = showcase::from_utf8(input);
    for (int32_t i = 0; i < text.length(); ++i) {
        const UStringTrieResult result = trie.next(text[i]);
        const bool has_value = USTRINGTRIE_HAS_VALUE(result);
        const int32_t value = has_value ? trie.getValue() : 0;
        const std::string consumed = showcase::to_utf8(text.tempSubString(0, i + 1));
        lookup.steps.push_back({consumed, describe(result, value)});
        if (has_value) {
            lookup.prefix_matches.push_back({consumed, value});
        }
        if (result == USTRINGTRIE_NO_MATCH) {
            break;
        }
    }

    icu::UCharsTrie::Iterator iterator(serialized.getBuffer(), 0, status);
    while (iterator.next(status) && U_SUCCESS(status)) {
        lookup.all_entries.push_back({showcase::to_utf8(iterator.getString()), iterator.getValue()});
    }
    return lookup;
}

CodePointTrieResult code_point_trie(const std::vector<CodePointRange>& ranges, uint32_t initial_value,
                                    UChar32 lookup) {
    CodePointTrieResult result;
    UErrorCode status = U_ZERO_ERROR;
    // Mutable trie: initial value for all code points, plus an error value
    // returned for out-of-range input.
    UMutableCPTrie* mutable_trie = umutablecptrie_open(initial_value, 0xFFFFFFFFu, &status);
    for (const CodePointRange& range : ranges) {
        umutablecptrie_setRange(mutable_trie, range.start, range.end, range.value, &status);
    }
    // Freeze into the compact, immutable form. FAST favours lookup speed
    // for BMP characters, SMALL favours size.
    UCPTrie* trie =
        umutablecptrie_buildImmutable(mutable_trie, UCPTRIE_TYPE_FAST, UCPTRIE_VALUE_BITS_32, &status);
    umutablecptrie_close(mutable_trie);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }

    result.lookup_value = ucptrie_get(trie, lookup);

    // Enumerate maximal ranges with the same value.
    UChar32 start = 0;
    uint32_t value = 0;
    for (UChar32 end = ucptrie_getRange(trie, start, UCPMAP_RANGE_NORMAL, 0, nullptr, nullptr, &value);
         end >= 0 && result.ranges.size() < 64;
         end = ucptrie_getRange(trie, start, UCPMAP_RANGE_NORMAL, 0, nullptr, nullptr, &value)) {
        result.ranges.push_back({start, end, value});
        start = end + 1;
    }

    // Preflight the serialized size (the buffer-overflow status is expected).
    status = U_ZERO_ERROR;
    result.serialized_size = ucptrie_toBinary(trie, nullptr, 0, &status);
    ucptrie_close(trie);
    return result;
}

static std::string version_string(const UVersionInfo version) {
    char buffer[U_MAX_VERSION_STRING_LENGTH];
    u_versionToString(version, buffer);
    return buffer;
}

std::vector<std::pair<std::string, std::string>> version_info() {
    std::vector<std::pair<std::string, std::string>> info;
    UErrorCode status = U_ZERO_ERROR;
    UVersionInfo version;

    u_getVersion(version);
    info.emplace_back("ICU library (u_getVersion)", version_string(version));

    u_getUnicodeVersion(version);
    info.emplace_back("Unicode (u_getUnicodeVersion)", version_string(version));

    ulocdata_getCLDRVersion(version, &status);
    info.emplace_back("CLDR (ulocdata_getCLDRVersion)", U_SUCCESS(status) ? version_string(version) : "?");

    status = U_ZERO_ERROR;
    const char* tzdata = icu::TimeZone::getTZDataVersion(status);
    info.emplace_back("tz database (TimeZone::getTZDataVersion)", U_SUCCESS(status) ? tzdata : "?");

    status = U_ZERO_ERROR;
    const std::unique_ptr<icu::Collator> collator(icu::Collator::createInstance(icu::Locale::getRoot(), status));
    if (U_SUCCESS(status) && collator != nullptr) {
        collator->getVersion(version);
        info.emplace_back("root collator (Collator::getVersion)", version_string(version));
    }

    info.emplace_back("compile-time U_ICU_VERSION", U_ICU_VERSION);
    // Symbol renaming: every C function and the C++ namespace carry the
    // major version, so two ICU versions can live in one process.
    info.emplace_back("symbol renaming", "namespace icu_" + std::to_string(U_ICU_VERSION_MAJOR_NUM) +
                                             ", C suffix _" + std::to_string(U_ICU_VERSION_MAJOR_NUM));
    info.emplace_back("converters available (ucnv_countAvailable)", std::to_string(ucnv_countAvailable()));
    info.emplace_back("locales available (Locale::getAvailableLocales)", [] {
        int32_t count = 0;
        icu::Locale::getAvailableLocales(count);
        return std::to_string(count);
    }());
    const char* directory = u_getDataDirectory();
    info.emplace_back("data directory (u_getDataDirectory)",
                      (directory != nullptr && directory[0] != '\0') ? directory : "(none: data is linked in)");
    return info;
}

}  // namespace demo
