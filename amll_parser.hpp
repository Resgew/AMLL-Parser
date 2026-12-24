#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#ifdef AMLL_PARSER_HEADER_ONLY
#ifndef AMLL_PARSER_IMPLEMENTATION
#define AMLL_PARSER_IMPLEMENTATION
#endif
#define AMLL_PARSER_API inline
#else
#define AMLL_PARSER_API
#endif

namespace amll_parser {

enum class ErrorCode : std::uint32_t {
    Ok = 0,
    InvalidArgument,
    XmlParseError,
};

struct Error {
    ErrorCode code = ErrorCode::Ok;
    std::string message;

    constexpr explicit operator bool() const noexcept {
        return code != ErrorCode::Ok;
    }
};

template <typename T>
class Result {
public:
    using value_type = T;

    Result(const T& value) : storage_(std::in_place_index<0>, value) {}
    Result(T&& value) noexcept(std::is_nothrow_move_constructible_v<T>)
        : storage_(std::in_place_index<0>, std::move(value)) {}
    Result(const Error& error) : storage_(std::in_place_index<1>, error) {}
    Result(Error&& error) noexcept : storage_(std::in_place_index<1>, std::move(error)) {}

    [[nodiscard]] constexpr bool has_value() const noexcept {
        return storage_.index() == 0;
    }

    constexpr explicit operator bool() const noexcept {
        return has_value();
    }

    [[nodiscard]] T& value() & {
        return std::get<0>(storage_);
    }

    [[nodiscard]] const T& value() const& {
        return std::get<0>(storage_);
    }

    [[nodiscard]] T&& value() && {
        return std::get<0>(std::move(storage_));
    }

    T& operator*() & {
        return value();
    }

    const T& operator*() const& {
        return value();
    }

    T&& operator*() && {
        return std::move(*this).value();
    }

    T* operator->() {
        return &value();
    }

    const T* operator->() const {
        return &value();
    }

    [[nodiscard]] Error& error() & {
        return std::get<1>(storage_);
    }

    [[nodiscard]] const Error& error() const& {
        return std::get<1>(storage_);
    }

    [[nodiscard]] Error&& error() && {
        return std::get<1>(std::move(storage_));
    }

private:
    std::variant<T, Error> storage_;
};

enum class TimingMode {
    Unknown,
    Word,
    Line,
};

struct RubyTag {
    std::string text;
    int start_time = 0;
    int end_time = 0;
};

struct Syllable {
    std::string text;
    int start_time = 0;
    int end_time = 0;
    bool ends_with_space = false;
    std::vector<RubyTag> ruby;
    bool obscene = false;
    std::optional<int> empty_beat;
};

struct SubLyricContent {
    std::optional<std::string> language;
    std::optional<std::string> type;
    std::string text;
    std::vector<Syllable> words;
};

struct BackgroundVocal {
    std::string text;
    int start_time = 0;
    int end_time = 0;
    std::vector<Syllable> words;
    bool is_fallback_word = false;
    std::vector<SubLyricContent> translations;
    std::vector<SubLyricContent> romanizations;
};

struct LyricBase {
    std::string text;
    int start_time = 0;
    int end_time = 0;
    std::vector<Syllable> words;
    bool is_fallback_word = false;
    std::vector<SubLyricContent> translations;
    std::vector<SubLyricContent> romanizations;
    std::optional<BackgroundVocal> background_vocal;
};

struct LyricLine : LyricBase {
    std::string id;
    std::optional<std::string> agent_id;
    std::optional<std::string> song_part;
    std::optional<int> block_index;
};

struct Agent {
    std::string id;
    std::optional<std::string> name;
    std::optional<std::string> type;
};

struct PlatformIds {
    std::vector<std::string> ncm_music_id;
    std::vector<std::string> qq_music_id;
    std::vector<std::string> spotify_id;
    std::vector<std::string> apple_music_id;
};

struct Metadata {
    std::optional<std::string> language;
    TimingMode timing_mode = TimingMode::Unknown;
    std::vector<std::string> songwriters;
    std::vector<std::string> title;
    std::vector<std::string> artist;
    std::vector<std::string> album;
    std::vector<std::string> isrc;
    std::vector<std::string> author_ids;
    std::vector<std::string> author_names;
    std::map<std::string, Agent> agents;
    PlatformIds platform_ids;
    std::vector<std::pair<std::string, std::vector<std::string>>> raw_properties;
};

struct TtmlResult {
    Metadata metadata;
    std::vector<LyricLine> lines;
};

struct ParseOptions {
    bool require_line_key = true;
    bool allow_ms_suffix = false;
};

struct AmllWordBase {
    int start_time = 0;
    int end_time = 0;
    std::string word;
};

struct AmllWord : AmllWordBase {
    std::string roman_word;
    bool obscene = false;
    std::optional<int> empty_beat;
    std::vector<AmllWordBase> ruby;
};

struct AmllLine {
    std::vector<AmllWord> words;
    std::string translated_lyric;
    std::string roman_lyric;
    bool is_bg = false;
    bool is_duet = false;
    int start_time = 0;
    int end_time = 0;
};

struct AmllMetadataEntry {
    std::string key;
    std::vector<std::string> values;
};

struct AmllResult {
    std::vector<AmllLine> lines;
    std::vector<AmllMetadataEntry> metadata;
};

struct ToAmllOptions {
    std::optional<std::string> translation_language;
    std::optional<std::string> romanization_language;
};

class DuetTracker {
public:
    AMLL_PARSER_API bool next(const Metadata& meta, const std::optional<std::string>& agent_id);

private:
    std::optional<std::string> last_person_agent_id_;
    bool last_person_is_duet_ = false;
};

AMLL_PARSER_API void align_romanization(std::vector<AmllWord>& amll_words,
                                        const std::vector<Syllable>& roman_words);

AMLL_PARSER_API Result<TtmlResult> parse_ttml_document(std::string_view xml,
                                                       const ParseOptions& options = {});

AMLL_PARSER_API AmllResult to_amll_lyrics(const TtmlResult& result,
                                          const ToAmllOptions& options = {});

AMLL_PARSER_API Result<AmllResult> parse_ttml(std::string_view xml,
                                              const ToAmllOptions& amll_options = {},
                                              const ParseOptions& parse_options = {});

} // namespace amll_parser

#ifdef AMLL_PARSER_IMPLEMENTATION

namespace amll_parser {

namespace detail {

inline constexpr std::string_view NS_TT = "http://www.w3.org/ns/ttml";
inline constexpr std::string_view NS_TTM = "http://www.w3.org/ns/ttml#metadata";
inline constexpr std::string_view NS_ITUNES = "http://music.apple.com/lyric-ttml-internal";
inline constexpr std::string_view NS_AMLL = "http://www.example.com/ns/amll";
inline constexpr std::string_view NS_XML = "http://www.w3.org/XML/1998/namespace";
inline constexpr std::string_view NS_XMLNS = "http://www.w3.org/2000/xmlns/";
inline constexpr std::string_view NS_TTS = "http://www.w3.org/ns/ttml#styling";

inline constexpr std::string_view VAL_AGENT_DEFAULT = "v1";
inline constexpr std::string_view VAL_GROUP = "group";
inline constexpr std::string_view VAL_OTHER = "other";

inline void append_utf8(std::string& out, std::uint32_t cp) {
    if (cp < 0x80U) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800U) {
        out.push_back(static_cast<char>(0xC0U | (cp >> 6U)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    } else if (cp < 0x10000U) {
        out.push_back(static_cast<char>(0xE0U | (cp >> 12U)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 6U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    } else {
        out.push_back(static_cast<char>(0xF0U | (cp >> 18U)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 12U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 6U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    }
}

inline std::size_t decode_utf8_at(std::string_view s, std::size_t pos, std::uint32_t& cp) {
    const auto b0 = static_cast<unsigned char>(s[pos]);
    if (b0 < 0x80U) {
        cp = b0;
        return 1;
    }
    if ((b0 & 0xE0U) == 0xC0U && pos + 1 < s.size()) {
        const auto b1 = static_cast<unsigned char>(s[pos + 1]);
        if ((b1 & 0xC0U) == 0x80U) {
            cp = ((static_cast<std::uint32_t>(b0 & 0x1FU)) << 6U) | (b1 & 0x3FU);
            return 2;
        }
    } else if ((b0 & 0xF0U) == 0xE0U && pos + 2 < s.size()) {
        const auto b1 = static_cast<unsigned char>(s[pos + 1]);
        const auto b2 = static_cast<unsigned char>(s[pos + 2]);
        if ((b1 & 0xC0U) == 0x80U && (b2 & 0xC0U) == 0x80U) {
            cp = ((static_cast<std::uint32_t>(b0 & 0x0FU)) << 12U) |
                 ((static_cast<std::uint32_t>(b1 & 0x3FU)) << 6U) | (b2 & 0x3FU);
            return 3;
        }
    } else if ((b0 & 0xF8U) == 0xF0U && pos + 3 < s.size()) {
        const auto b1 = static_cast<unsigned char>(s[pos + 1]);
        const auto b2 = static_cast<unsigned char>(s[pos + 2]);
        const auto b3 = static_cast<unsigned char>(s[pos + 3]);
        if ((b1 & 0xC0U) == 0x80U && (b2 & 0xC0U) == 0x80U && (b3 & 0xC0U) == 0x80U) {
            cp = ((static_cast<std::uint32_t>(b0 & 0x07U)) << 18U) |
                 ((static_cast<std::uint32_t>(b1 & 0x3FU)) << 12U) |
                 ((static_cast<std::uint32_t>(b2 & 0x3FU)) << 6U) | (b3 & 0x3FU);
            return 4;
        }
    }
    cp = b0;
    return 1;
}

inline bool is_unicode_whitespace(std::uint32_t cp) noexcept {
    if (cp < 0x80U) {
        return cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == '\f' || cp == '\v';
    }
    return cp == 0x00A0U || cp == 0x1680U || (cp >= 0x2000U && cp <= 0x200AU) || cp == 0x2028U ||
           cp == 0x2029U || cp == 0x202FU || cp == 0x205FU || cp == 0x3000U || cp == 0xFEFFU;
}

inline std::string normalize_text(std::string_view input, bool trim_edges) {
    std::string out;
    out.reserve(input.size());
    bool in_ws = false;
    std::size_t pos = 0;
    while (pos < input.size()) {
        std::uint32_t cp = 0;
        const std::size_t len = decode_utf8_at(input, pos, cp);
        if (is_unicode_whitespace(cp)) {
            if (!in_ws) {
                out.push_back(' ');
                in_ws = true;
            }
        } else {
            out.append(input.substr(pos, len));
            in_ws = false;
        }
        pos += len;
    }
    if (trim_edges) {
        std::size_t start = 0;
        while (start < out.size() && out[start] == ' ') {
            ++start;
        }
        std::size_t end = out.size();
        while (end > start && out[end - 1] == ' ') {
            --end;
        }
        if (start > 0 || end < out.size()) {
            return out.substr(start, end - start);
        }
    }
    return out;
}

inline std::string trim_start(std::string_view input) {
    std::size_t pos = 0;
    while (pos < input.size()) {
        std::uint32_t cp = 0;
        const std::size_t len = decode_utf8_at(input, pos, cp);
        if (!is_unicode_whitespace(cp)) {
            break;
        }
        pos += len;
    }
    return std::string(input.substr(pos));
}

inline std::string trim_end(std::string_view input) {
    std::size_t last_non_ws_end = 0;
    std::size_t pos = 0;
    while (pos < input.size()) {
        std::uint32_t cp = 0;
        const std::size_t len = decode_utf8_at(input, pos, cp);
        if (!is_unicode_whitespace(cp)) {
            last_non_ws_end = pos + len;
        }
        pos += len;
    }
    return std::string(input.substr(0, last_non_ws_end));
}

inline std::string trim_both(std::string_view input) {
    std::size_t start = 0;
    std::size_t pos = 0;
    while (pos < input.size()) {
        std::uint32_t cp = 0;
        const std::size_t len = decode_utf8_at(input, pos, cp);
        if (!is_unicode_whitespace(cp)) {
            start = pos;
            break;
        }
        pos += len;
        start = pos;
    }
    if (start >= input.size()) {
        return {};
    }
    std::size_t end = start;
    pos = start;
    while (pos < input.size()) {
        std::uint32_t cp = 0;
        const std::size_t len = decode_utf8_at(input, pos, cp);
        if (!is_unicode_whitespace(cp)) {
            end = pos + len;
        }
        pos += len;
    }
    return std::string(input.substr(start, end - start));
}

inline bool starts_with_whitespace(std::string_view input) noexcept {
    if (input.empty()) {
        return false;
    }
    std::uint32_t cp = 0;
    decode_utf8_at(input, 0, cp);
    return is_unicode_whitespace(cp);
}

inline bool ends_with_whitespace(std::string_view input) noexcept {
    if (input.empty()) {
        return false;
    }
    std::size_t pos = 0;
    std::uint32_t last_cp = 0;
    while (pos < input.size()) {
        pos += decode_utf8_at(input, pos, last_cp);
    }
    return is_unicode_whitespace(last_cp);
}

inline std::string strip_leading_parens(std::string_view input) {
    std::size_t pos = 0;
    while (pos < input.size()) {
        if (input[pos] == '(') {
            ++pos;
        } else if (pos + 3 <= input.size() && input.substr(pos, 3) == "\xEF\xBC\x88") {
            pos += 3;
        } else {
            break;
        }
    }
    return std::string(input.substr(pos));
}

inline std::string strip_trailing_parens(std::string_view input) {
    std::size_t end = input.size();
    while (end > 0) {
        if (input[end - 1] == ')') {
            --end;
        } else if (end >= 3 && input.substr(end - 3, 3) == "\xEF\xBC\x89") {
            end -= 3;
        } else {
            break;
        }
    }
    return std::string(input.substr(0, end));
}

inline void dedupe_in_place(std::vector<std::string>& items) {
    std::set<std::string> seen;
    std::vector<std::string> out;
    out.reserve(items.size());
    for (auto& item : items) {
        if (seen.insert(item).second) {
            out.push_back(std::move(item));
        }
    }
    items = std::move(out);
}

inline void append_raw_property(
    std::vector<std::pair<std::string, std::vector<std::string>>>& props,
    const std::string& key,
    const std::string& value) {
    for (auto& entry : props) {
        if (entry.first == key) {
            entry.second.push_back(value);
            return;
        }
    }
    props.emplace_back(key, std::vector<std::string>{value});
}

inline bool parse_int_strict(std::string_view s, int& out) noexcept {
    if (s.empty()) {
        return false;
    }
    std::size_t i = 0;
    bool neg = false;
    if (s[i] == '-') {
        neg = true;
        ++i;
    } else if (s[i] == '+') {
        ++i;
    }
    if (i >= s.size() || !std::isdigit(static_cast<unsigned char>(s[i]))) {
        return false;
    }
    std::int64_t val = 0;
    while (i < s.size()) {
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) {
            return false;
        }
        val = val * 10 + (s[i] - '0');
        if (val > static_cast<std::int64_t>(std::numeric_limits<int>::max()) + (neg ? 1 : 0)) {
            return false;
        }
        ++i;
    }
    out = neg ? static_cast<int>(-val) : static_cast<int>(val);
    return true;
}

inline bool parse_nonneg_double(std::string_view s, double& out) noexcept {
    if (s.empty()) {
        return false;
    }
    bool saw_digit = false;
    bool saw_dot = false;
    for (char c : s) {
        if (c >= '0' && c <= '9') {
            saw_digit = true;
        } else if (c == '.' && !saw_dot) {
            saw_dot = true;
        } else {
            return false;
        }
    }
    if (!saw_digit || s.back() == '.') {
        return false;
    }
    std::string buf(s);
    char* end_ptr = nullptr;
    const double val = std::strtod(buf.c_str(), &end_ptr);
    if (end_ptr != buf.c_str() + buf.size() || !std::isfinite(val) || val < 0.0) {
        return false;
    }
    out = val;
    return true;
}

inline bool parse_all_digits(std::string_view s, std::int64_t& out) noexcept {
    if (s.empty()) {
        return false;
    }
    std::int64_t val = 0;
    for (char c : s) {
        if (c < '0' || c > '9') {
            return false;
        }
        if (val > (std::numeric_limits<std::int64_t>::max() - 9) / 10) {
            return false;
        }
        val = val * 10 + (c - '0');
    }
    out = val;
    return true;
}

inline int parse_time_ms(std::string_view raw, bool allow_ms_suffix) noexcept {
    const std::string clean = trim_both(raw);
    if (clean.empty()) {
        return 0;
    }
    if (allow_ms_suffix && clean.size() > 2 && clean.compare(clean.size() - 2, 2, "ms") == 0) {
        const std::string_view num_sv(clean.data(), clean.size() - 2);
        std::string buf(num_sv);
        char* end_ptr = nullptr;
        const double ms = std::strtod(buf.c_str(), &end_ptr);
        if (buf.empty() || end_ptr != buf.c_str() + buf.size() || !std::isfinite(ms)) {
            return 0;
        }
        return static_cast<int>(std::llround(ms));
    }
    if (clean.back() == 's') {
        const std::string_view num_sv(clean.data(), clean.size() - 1);
        std::string buf(num_sv);
        char* end_ptr = nullptr;
        const double sec = std::strtod(buf.c_str(), &end_ptr);
        if (buf.empty() || end_ptr != buf.c_str() + buf.size() || !std::isfinite(sec)) {
            return 0;
        }
        return static_cast<int>(std::llround(sec * 1000.0));
    }

    std::vector<std::string_view> parts;
    std::size_t start = 0;
    while (true) {
        const std::size_t colon = clean.find(':', start);
        if (colon == std::string::npos) {
            parts.push_back(std::string_view(clean).substr(start));
            break;
        }
        parts.push_back(std::string_view(clean).substr(start, colon - start));
        start = colon + 1;
    }
    if (parts.empty() || parts.size() > 3) {
        return 0;
    }

    std::int64_t hours = 0;
    std::int64_t minutes = 0;
    double seconds = 0.0;
    if (parts.size() == 3) {
        if (!parse_all_digits(parts[0], hours) || !parse_all_digits(parts[1], minutes) ||
            !parse_nonneg_double(parts[2], seconds)) {
            return 0;
        }
    } else if (parts.size() == 2) {
        if (!parse_all_digits(parts[0], minutes) || !parse_nonneg_double(parts[1], seconds)) {
            return 0;
        }
    } else {
        if (!parse_nonneg_double(parts[0], seconds)) {
            return 0;
        }
    }

    const double total_seconds =
        static_cast<double>(hours) * 3600.0 + static_cast<double>(minutes) * 60.0 + seconds;
    return static_cast<int>(std::llround(total_seconds * 1000.0));
}

namespace xml {

enum class NodeKind {
    Document,
    Element,
    Text,
};

struct Attribute {
    std::string qualified_name;
    std::string prefix;
    std::string local_name;
    std::string ns_uri;
    std::string value;
};

struct Node {
    NodeKind kind = NodeKind::Text;
    std::string qualified_name;
    std::string prefix;
    std::string local_name;
    std::string ns_uri;
    std::vector<Attribute> attrs;
    std::vector<Node> children;
    std::string text;
};

inline void split_qname(std::string_view qname, std::string& prefix, std::string& local) {
    const std::size_t colon = qname.find(':');
    if (colon == std::string_view::npos) {
        prefix.clear();
        local.assign(qname);
    } else {
        prefix.assign(qname.substr(0, colon));
        local.assign(qname.substr(colon + 1));
    }
}

inline bool is_xml_space(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

inline bool is_name_stop(char c) noexcept {
    return is_xml_space(c) || c == '>' || c == '/' || c == '=' || c == '<' || c == '"' || c == '\'';
}

inline bool decode_entities(std::string_view raw, std::string& out, Error& err) {
    out.clear();
    out.reserve(raw.size());
    std::size_t i = 0;
    while (i < raw.size()) {
        if (raw[i] != '&') {
            out.push_back(raw[i++]);
            continue;
        }
        const std::size_t semi = raw.find(';', i + 1);
        if (semi == std::string_view::npos || semi - i > 16) {
            err = Error{ErrorCode::XmlParseError, "Invalid or unterminated XML entity reference."};
            return false;
        }
        const std::string_view entity = raw.substr(i + 1, semi - i - 1);
        if (entity == "amp") {
            out.push_back('&');
        } else if (entity == "lt") {
            out.push_back('<');
        } else if (entity == "gt") {
            out.push_back('>');
        } else if (entity == "quot") {
            out.push_back('"');
        } else if (entity == "apos") {
            out.push_back('\'');
        } else if (entity.size() >= 2 && entity[0] == '#') {
            bool hex = false;
            std::size_t start = 1;
            if (entity[1] == 'x' || entity[1] == 'X') {
                hex = true;
                start = 2;
            }
            if (start >= entity.size()) {
                err = Error{ErrorCode::XmlParseError, "Empty numeric XML character reference."};
                return false;
            }
            std::uint32_t cp = 0;
            for (std::size_t k = start; k < entity.size(); ++k) {
                const char c = entity[k];
                std::uint32_t digit = 0;
                if (c >= '0' && c <= '9') {
                    digit = static_cast<std::uint32_t>(c - '0');
                } else if (hex && c >= 'a' && c <= 'f') {
                    digit = static_cast<std::uint32_t>(10 + (c - 'a'));
                } else if (hex && c >= 'A' && c <= 'F') {
                    digit = static_cast<std::uint32_t>(10 + (c - 'A'));
                } else {
                    err = Error{ErrorCode::XmlParseError,
                                "Invalid digit in numeric XML character reference."};
                    return false;
                }
                cp = cp * (hex ? 16U : 10U) + digit;
                if (cp > 0x10FFFFU) {
                    err = Error{ErrorCode::XmlParseError,
                                "XML character reference out of Unicode range."};
                    return false;
                }
            }
            if (cp == 0 || (cp >= 0xD800U && cp <= 0xDFFFU)) {
                err = Error{ErrorCode::XmlParseError, "Invalid Unicode scalar value in XML."};
                return false;
            }
            append_utf8(out, cp);
        } else {
            err = Error{ErrorCode::XmlParseError, "Unknown XML entity reference."};
            return false;
        }
        i = semi + 1;
    }
    return true;
}

class Parser {
public:
    explicit Parser(std::string_view src) : src_(src) {
        if (src_.size() >= 3 && static_cast<unsigned char>(src_[0]) == 0xEFU &&
            static_cast<unsigned char>(src_[1]) == 0xBBU &&
            static_cast<unsigned char>(src_[2]) == 0xBFU) {
            pos_ = 3;
        }
    }

    Result<Node> parse() {
        Node doc;
        doc.kind = NodeKind::Document;

        std::unordered_map<std::string, std::string> root_ns;
        root_ns.emplace("xml", std::string(NS_XML));
        root_ns.emplace("xmlns", std::string(NS_XMLNS));

        bool saw_root = false;
        while (pos_ < src_.size()) {
            if (src_[pos_] == '<') {
                if (starts_with("<?")) {
                    if (!skip_pi()) {
                        return err_;
                    }
                } else if (starts_with("<!--")) {
                    if (!skip_comment()) {
                        return err_;
                    }
                } else if (starts_with("<!DOCTYPE")) {
                    if (!skip_doctype()) {
                        return err_;
                    }
                } else if (starts_with("</") || starts_with("<![CDATA[")) {
                    return Error{ErrorCode::XmlParseError,
                                 "Unexpected markup outside root element."};
                } else {
                    if (saw_root) {
                        return Error{ErrorCode::XmlParseError,
                                     "Multiple root elements in XML document."};
                    }
                    Node root_el;
                    if (!parse_element(root_ns, std::string_view{}, 0, root_el)) {
                        return err_;
                    }
                    doc.children.push_back(std::move(root_el));
                    saw_root = true;
                }
            } else {
                const char c = src_[pos_];
                if (!is_xml_space(c)) {
                    return Error{ErrorCode::XmlParseError,
                                 "Unexpected character data outside root element."};
                }
                ++pos_;
            }
        }

        if (!saw_root) {
            return Error{ErrorCode::XmlParseError, "XML document has no root element."};
        }
        return doc;
    }

private:
    static constexpr int kMaxDepth = 128;

    std::string_view src_;
    std::size_t pos_ = 0;
    Error err_;

    bool starts_with(std::string_view prefix) const noexcept {
        return src_.substr(pos_, prefix.size()) == prefix;
    }

    void skip_ws() noexcept {
        while (pos_ < src_.size() && is_xml_space(src_[pos_])) {
            ++pos_;
        }
    }

    bool skip_pi() {
        pos_ += 2;
        const std::size_t end = src_.find("?>", pos_);
        if (end == std::string_view::npos) {
            err_ = Error{ErrorCode::XmlParseError, "Unterminated processing instruction."};
            return false;
        }
        pos_ = end + 2;
        return true;
    }

    bool skip_comment() {
        pos_ += 4;
        const std::size_t end = src_.find("-->", pos_);
        if (end == std::string_view::npos) {
            err_ = Error{ErrorCode::XmlParseError, "Unterminated XML comment."};
            return false;
        }
        pos_ = end + 3;
        return true;
    }

    bool skip_doctype() {
        pos_ += 9;
        int bracket_depth = 0;
        while (pos_ < src_.size()) {
            const char c = src_[pos_];
            if (c == '"' || c == '\'') {
                const char quote = c;
                ++pos_;
                const std::size_t end_q = src_.find(quote, pos_);
                if (end_q == std::string_view::npos) {
                    err_ = Error{ErrorCode::XmlParseError, "Unterminated string in DOCTYPE."};
                    return false;
                }
                pos_ = end_q + 1;
            } else if (c == '[') {
                ++bracket_depth;
                ++pos_;
            } else if (c == ']') {
                if (bracket_depth > 0) {
                    --bracket_depth;
                }
                ++pos_;
            } else if (c == '>' && bracket_depth == 0) {
                ++pos_;
                return true;
            } else {
                ++pos_;
            }
        }
        err_ = Error{ErrorCode::XmlParseError, "Unterminated DOCTYPE declaration."};
        return false;
    }

    std::string_view read_name() noexcept {
        const std::size_t start = pos_;
        while (pos_ < src_.size() && !is_name_stop(src_[pos_])) {
            ++pos_;
        }
        return src_.substr(start, pos_ - start);
    }

    bool parse_element(const std::unordered_map<std::string, std::string>& parent_ns,
                       std::string_view parent_default_ns,
                       int depth,
                       Node& out) {
        if (depth >= kMaxDepth) {
            err_ = Error{ErrorCode::XmlParseError, "XML nesting depth limit exceeded."};
            return false;
        }
        ++pos_;
        const std::string_view qname = read_name();
        if (qname.empty()) {
            err_ = Error{ErrorCode::XmlParseError, "Empty XML element tag name."};
            return false;
        }

        out.kind = NodeKind::Element;
        out.qualified_name.assign(qname);
        split_qname(qname, out.prefix, out.local_name);

        std::vector<Attribute> raw_attrs;
        bool self_closing = false;

        while (true) {
            skip_ws();
            if (pos_ >= src_.size()) {
                err_ = Error{ErrorCode::XmlParseError, "Unexpected end of XML inside start tag."};
                return false;
            }
            if (src_[pos_] == '/') {
                if (pos_ + 1 >= src_.size() || src_[pos_ + 1] != '>') {
                    err_ = Error{ErrorCode::XmlParseError, "Malformed self-closing XML tag."};
                    return false;
                }
                pos_ += 2;
                self_closing = true;
                break;
            }
            if (src_[pos_] == '>') {
                ++pos_;
                break;
            }

            const std::string_view attr_name = read_name();
            if (attr_name.empty()) {
                err_ = Error{ErrorCode::XmlParseError, "Malformed XML attribute name."};
                return false;
            }
            skip_ws();
            if (pos_ >= src_.size() || src_[pos_] != '=') {
                err_ = Error{ErrorCode::XmlParseError, "Expected '=' after XML attribute name."};
                return false;
            }
            ++pos_;
            skip_ws();
            if (pos_ >= src_.size() || (src_[pos_] != '"' && src_[pos_] != '\'')) {
                err_ = Error{ErrorCode::XmlParseError, "Expected quoted XML attribute value."};
                return false;
            }
            const char quote = src_[pos_++];
            const std::size_t val_end = src_.find(quote, pos_);
            if (val_end == std::string_view::npos) {
                err_ = Error{ErrorCode::XmlParseError, "Unterminated XML attribute value."};
                return false;
            }
            const std::string_view raw_val = src_.substr(pos_, val_end - pos_);
            pos_ = val_end + 1;

            Attribute attr;
            attr.qualified_name.assign(attr_name);
            split_qname(attr_name, attr.prefix, attr.local_name);
            if (!decode_entities(raw_val, attr.value, err_)) {
                return false;
            }
            raw_attrs.push_back(std::move(attr));
        }

        const std::unordered_map<std::string, std::string>* active_ns = &parent_ns;
        std::unordered_map<std::string, std::string> local_ns;
        std::string_view default_ns = parent_default_ns;
        std::string local_default_ns;

        for (const auto& attr : raw_attrs) {
            if (attr.qualified_name == "xmlns") {
                local_default_ns = attr.value;
                default_ns = local_default_ns;
            } else if (attr.prefix == "xmlns" && !attr.local_name.empty()) {
                if (active_ns == &parent_ns) {
                    local_ns = parent_ns;
                    active_ns = &local_ns;
                }
                local_ns[attr.local_name] = attr.value;
            }
        }

        if (out.prefix.empty()) {
            out.ns_uri.assign(default_ns);
        } else {
            const auto found = active_ns->find(out.prefix);
            if (found != active_ns->end()) {
                out.ns_uri = found->second;
            }
        }

        out.attrs.reserve(raw_attrs.size());
        for (auto& attr : raw_attrs) {
            if (attr.qualified_name == "xmlns" || attr.prefix == "xmlns") {
                attr.ns_uri.assign(NS_XMLNS);
            } else if (!attr.prefix.empty()) {
                const auto found = active_ns->find(attr.prefix);
                if (found != active_ns->end()) {
                    attr.ns_uri = found->second;
                }
            }
            out.attrs.push_back(std::move(attr));
        }

        if (self_closing) {
            return true;
        }

        while (pos_ < src_.size()) {
            if (src_[pos_] != '<') {
                const std::size_t next_lt = src_.find('<', pos_);
                const std::size_t end = next_lt == std::string_view::npos ? src_.size() : next_lt;
                std::string decoded;
                if (!decode_entities(src_.substr(pos_, end - pos_), decoded, err_)) {
                    return false;
                }
                Node text_node;
                text_node.kind = NodeKind::Text;
                text_node.text = std::move(decoded);
                out.children.push_back(std::move(text_node));
                pos_ = end;
            } else if (starts_with("<!--")) {
                if (!skip_comment()) {
                    return false;
                }
            } else if (starts_with("<![CDATA[")) {
                pos_ += 9;
                const std::size_t end = src_.find("]]>", pos_);
                if (end == std::string_view::npos) {
                    err_ = Error{ErrorCode::XmlParseError, "Unterminated CDATA section."};
                    return false;
                }
                Node text_node;
                text_node.kind = NodeKind::Text;
                text_node.text.assign(src_.substr(pos_, end - pos_));
                out.children.push_back(std::move(text_node));
                pos_ = end + 3;
            } else if (starts_with("<?")) {
                if (!skip_pi()) {
                    return false;
                }
            } else if (starts_with("</")) {
                pos_ += 2;
                const std::string_view close_name = read_name();
                skip_ws();
                if (pos_ >= src_.size() || src_[pos_] != '>') {
                    err_ = Error{ErrorCode::XmlParseError, "Malformed XML closing tag."};
                    return false;
                }
                ++pos_;
                if (close_name != out.qualified_name) {
                    err_ = Error{ErrorCode::XmlParseError,
                                 "Mismatched XML closing tag </" + std::string(close_name) +
                                     "> for <" + out.qualified_name + ">."};
                    return false;
                }
                return true;
            } else {
                Node child;
                if (!parse_element(*active_ns, default_ns, depth + 1, child)) {
                    return false;
                }
                out.children.push_back(std::move(child));
            }
        }

        err_ = Error{ErrorCode::XmlParseError,
                     "Unclosed XML element <" + out.qualified_name + ">."};
        return false;
    }
};

inline Result<Node> parse(std::string_view xml) {
    Parser parser(xml);
    return parser.parse();
}

inline const Node* document_element(const Node& doc) noexcept {
    for (const auto& child : doc.children) {
        if (child.kind == NodeKind::Element) {
            return &child;
        }
    }
    return nullptr;
}

inline void collect_by_tag_name(const Node& node,
                                std::string_view name,
                                std::vector<const Node*>& out) {
    for (const auto& child : node.children) {
        if (child.kind != NodeKind::Element) {
            continue;
        }
        if (child.local_name == name || child.qualified_name == name) {
            out.push_back(&child);
        }
        collect_by_tag_name(child, name, out);
    }
}

inline void collect_by_tag_name_ns(const Node& node,
                                   std::string_view ns_uri,
                                   std::string_view local_name,
                                   std::vector<const Node*>& out) {
    for (const auto& child : node.children) {
        if (child.kind != NodeKind::Element) {
            continue;
        }
        if (child.ns_uri == ns_uri && child.local_name == local_name) {
            out.push_back(&child);
        }
        collect_by_tag_name_ns(child, ns_uri, local_name, out);
    }
}

inline std::vector<const Node*> get_elements_by_tag_name(const Node& node, std::string_view name) {
    std::vector<const Node*> out;
    collect_by_tag_name(node, name, out);
    return out;
}

inline std::vector<const Node*> get_elements_by_tag_name_ns(const Node& node,
                                                            std::string_view ns_uri,
                                                            std::string_view local_name) {
    std::vector<const Node*> out;
    collect_by_tag_name_ns(node, ns_uri, local_name, out);
    return out;
}

inline std::optional<std::string> get_attribute(const Node& el, std::string_view qname) {
    for (const auto& attr : el.attrs) {
        if (attr.qualified_name == qname) {
            return attr.value;
        }
    }
    return std::nullopt;
}

inline std::optional<std::string> get_attribute_ns(const Node& el,
                                                   std::string_view ns_uri,
                                                   std::string_view local_name) {
    for (const auto& attr : el.attrs) {
        if (attr.ns_uri == ns_uri && attr.local_name == local_name) {
            return attr.value;
        }
    }
    return std::nullopt;
}

inline std::optional<std::string> get_attr_compat(const Node& el,
                                                  std::string_view ns_uri,
                                                  std::string_view local_name,
                                                  std::string_view fallback_name = {}) {
    if (auto ns_val = get_attribute_ns(el, ns_uri, local_name);
        ns_val.has_value() && !ns_val->empty()) {
        return ns_val;
    }
    if (!fallback_name.empty()) {
        if (auto fb_val = get_attribute(el, fallback_name);
            fb_val.has_value() && !fb_val->empty()) {
            return fb_val;
        }
    }
    for (const auto& attr : el.attrs) {
        if (attr.local_name == local_name) {
            return attr.value;
        }
    }
    return std::nullopt;
}

inline void append_text_content(const Node& node, std::string& out) {
    if (node.kind == NodeKind::Text) {
        out += node.text;
        return;
    }
    for (const auto& child : node.children) {
        append_text_content(child, out);
    }
}

inline std::string text_content(const Node& node) {
    std::string out;
    append_text_content(node, out);
    return out;
}

} // namespace xml

struct SidecarEntry {
    std::vector<SubLyricContent> translations;
    std::vector<SubLyricContent> romanizations;
    std::vector<SubLyricContent> bg_translations;
    std::vector<SubLyricContent> bg_romanizations;
};

struct ParsedState {
    std::string full_text;
    std::vector<Syllable> words;
    std::vector<SubLyricContent> translations;
    std::vector<SubLyricContent> romanizations;
    std::vector<SubLyricContent> bg_translations;
    std::vector<SubLyricContent> bg_romanizations;
    std::optional<BackgroundVocal> background_vocal;
};

struct ExtractedSubPair {
    std::optional<SubLyricContent> main;
    std::optional<SubLyricContent> bg;
};

class TtmlDocParser {
public:
    explicit TtmlDocParser(const ParseOptions& options) : options_(options) {}

    Result<TtmlResult> parse(std::string_view xml_str) {
        if (xml_str.empty()) {
            return Error{ErrorCode::InvalidArgument, "Input must be a non-empty XML string."};
        }

        auto doc_res = xml::parse(xml_str);
        if (!doc_res) {
            return doc_res.error();
        }
        const xml::Node& doc = doc_res.value();

        TtmlResult result;
        std::unordered_map<std::string, SidecarEntry> sidecar;
        parse_head(doc, result.metadata, sidecar);

        if (const xml::Node* root = xml::document_element(doc)) {
            if (auto lang = xml::get_attr_compat(*root, NS_XML, "lang");
                lang.has_value() && !lang->empty()) {
                result.metadata.language = *lang;
            }
            if (auto timing = xml::get_attr_compat(*root, NS_ITUNES, "timing");
                timing.has_value()) {
                if (*timing == "Word") {
                    result.metadata.timing_mode = TimingMode::Word;
                } else if (*timing == "Line") {
                    result.metadata.timing_mode = TimingMode::Line;
                }
            }
        }

        parse_body(doc, result, sidecar);

        if (result.metadata.timing_mode == TimingMode::Unknown) {
            result.metadata.timing_mode = infer_timing_mode(result.lines);
        }

        return result;
    }

private:
    ParseOptions options_;
    int auto_line_id_ = 0;

    static TimingMode infer_timing_mode(const std::vector<LyricLine>& lines) noexcept {
        for (const auto& line : lines) {
            if (line.words.size() > 1) {
                return TimingMode::Word;
            }
            if (line.background_vocal.has_value() && line.background_vocal->words.size() > 1) {
                return TimingMode::Word;
            }
        }
        return TimingMode::Line;
    }

    static bool is_zero_fallback_word(const std::vector<Syllable>& words) noexcept {
        return words.size() == 1 && words[0].start_time == 0 && words[0].end_time == 0;
    }

    static void deduplicate_metadata(Metadata& meta) {
        dedupe_in_place(meta.title);
        dedupe_in_place(meta.artist);
        dedupe_in_place(meta.album);
        dedupe_in_place(meta.isrc);
        dedupe_in_place(meta.author_ids);
        dedupe_in_place(meta.author_names);
        dedupe_in_place(meta.songwriters);
        dedupe_in_place(meta.platform_ids.ncm_music_id);
        dedupe_in_place(meta.platform_ids.qq_music_id);
        dedupe_in_place(meta.platform_ids.spotify_id);
        dedupe_in_place(meta.platform_ids.apple_music_id);
        for (auto& [key, values] : meta.raw_properties) {
            (void)key;
            dedupe_in_place(values);
        }
    }

    void parse_head(const xml::Node& doc,
                    Metadata& meta,
                    std::unordered_map<std::string, SidecarEntry>& sidecar) {
        const auto heads = xml::get_elements_by_tag_name(doc, "head");
        if (heads.empty()) {
            return;
        }
        const xml::Node& head = *heads.front();
        parse_ttm_elements(head, meta);
        parse_amll_meta(head, meta);
        parse_itunes_extensions(head, meta, sidecar);
        deduplicate_metadata(meta);
    }

    static void parse_ttm_elements(const xml::Node& head, Metadata& meta) {
        const auto titles = xml::get_elements_by_tag_name_ns(head, NS_TTM, "title");
        if (!titles.empty()) {
            const std::string title_text = trim_both(xml::text_content(*titles.front()));
            if (!title_text.empty()) {
                meta.title.push_back(title_text);
            }
        }

        const auto agents = xml::get_elements_by_tag_name_ns(head, NS_TTM, "agent");
        for (const xml::Node* agent_el : agents) {
            const auto id = xml::get_attr_compat(*agent_el, NS_XML, "id");
            if (!id.has_value() || id->empty()) {
                continue;
            }
            Agent agent;
            agent.id = *id;
            if (auto type = xml::get_attr_compat(*agent_el, NS_TTM, "type", "type");
                type.has_value() && !type->empty()) {
                agent.type = *type;
            }
            const auto names = xml::get_elements_by_tag_name_ns(*agent_el, NS_TTM, "name");
            if (!names.empty()) {
                const std::string raw_name = trim_both(xml::text_content(*names.front()));
                if (!raw_name.empty()) {
                    agent.name = raw_name;
                }
            }
            meta.agents[*id] = std::move(agent);
        }
    }

    static void parse_amll_meta(const xml::Node& head, Metadata& meta) {
        const auto metas = xml::get_elements_by_tag_name_ns(head, NS_AMLL, "meta");
        for (const xml::Node* el : metas) {
            const auto key = xml::get_attr_compat(*el, NS_AMLL, "key");
            const auto raw_value = xml::get_attr_compat(*el, NS_AMLL, "value");
            if (!key.has_value() || key->empty() || !raw_value.has_value() || raw_value->empty()) {
                continue;
            }
            const std::string value = trim_both(*raw_value);
            if (value.empty()) {
                continue;
            }
            if (*key == "musicName") {
                meta.title.push_back(value);
            } else if (*key == "artists") {
                meta.artist.push_back(value);
            } else if (*key == "album") {
                meta.album.push_back(value);
            } else if (*key == "isrc") {
                meta.isrc.push_back(value);
            } else if (*key == "ttmlAuthorGithub") {
                meta.author_ids.push_back(value);
            } else if (*key == "ttmlAuthorGithubLogin") {
                meta.author_names.push_back(value);
            } else if (*key == "ncmMusicId") {
                meta.platform_ids.ncm_music_id.push_back(value);
            } else if (*key == "qqMusicId") {
                meta.platform_ids.qq_music_id.push_back(value);
            } else if (*key == "spotifyId") {
                meta.platform_ids.spotify_id.push_back(value);
            } else if (*key == "appleMusicId") {
                meta.platform_ids.apple_music_id.push_back(value);
            } else {
                append_raw_property(meta.raw_properties, *key, value);
            }
        }
    }

    ExtractedSubPair extract_sub_content(const LyricBase& base,
                                         const std::optional<std::string>& lang,
                                         const std::optional<std::string>& type,
                                         bool ignore_words) const {
        ExtractedSubPair out;
        const std::string main_text = normalize_text(base.text, true);
        const bool has_main_words = !ignore_words && !base.words.empty();
        if (!main_text.empty() || has_main_words) {
            SubLyricContent main;
            main.text = main_text;
            if (lang.has_value() && !lang->empty()) {
                main.language = *lang;
            }
            if (type.has_value() && !type->empty()) {
                main.type = *type;
            }
            if (has_main_words && !is_zero_fallback_word(base.words)) {
                main.words = base.words;
            }
            out.main = std::move(main);
        }

        if (base.background_vocal.has_value()) {
            const BackgroundVocal& bg_vocal = *base.background_vocal;
            const std::string bg_text = normalize_text(bg_vocal.text, true);
            const bool has_bg_words = !ignore_words && !bg_vocal.words.empty();
            if (!bg_text.empty() || has_bg_words) {
                SubLyricContent bg;
                bg.text = bg_text;
                if (lang.has_value() && !lang->empty()) {
                    bg.language = *lang;
                }
                if (type.has_value() && !type->empty()) {
                    bg.type = *type;
                }
                if (has_bg_words && !is_zero_fallback_word(bg_vocal.words)) {
                    bg.words = bg_vocal.words;
                }
                out.bg = std::move(bg);
            }
        }

        return out;
    }

    void parse_itunes_extensions(const xml::Node& head,
                                 Metadata& meta,
                                 std::unordered_map<std::string, SidecarEntry>& sidecar) {
        const auto itunes_metas = xml::get_elements_by_tag_name(head, "iTunesMetadata");
        for (const xml::Node* itunes_meta : itunes_metas) {
            const auto writers_containers =
                xml::get_elements_by_tag_name(*itunes_meta, "songwriters");
            if (!writers_containers.empty()) {
                const auto writers =
                    xml::get_elements_by_tag_name(*writers_containers.front(), "songwriter");
                for (const xml::Node* writer : writers) {
                    const std::string name = trim_both(xml::text_content(*writer));
                    if (!name.empty()) {
                        meta.songwriters.push_back(name);
                    }
                }
            }

            auto process_entries = [&](std::string_view container_tag,
                                       std::string_view item_tag,
                                       bool is_translation) {
                const auto containers =
                    xml::get_elements_by_tag_name(*itunes_meta, container_tag);
                if (containers.empty()) {
                    return;
                }
                const auto items = xml::get_elements_by_tag_name(*containers.front(), item_tag);
                for (const xml::Node* item : items) {
                    const auto lang = xml::get_attr_compat(*item, NS_XML, "lang");
                    const auto type = is_translation
                                          ? xml::get_attribute(*item, "type")
                                          : std::optional<std::string>{};
                    const auto text_nodes = xml::get_elements_by_tag_name(*item, "text");
                    for (const xml::Node* text_node : text_nodes) {
                        const auto for_id = xml::get_attribute(*text_node, "for");
                        if (!for_id.has_value() || for_id->empty()) {
                            continue;
                        }
                        const LyricBase parsed = parse_common_content(*text_node);
                        ExtractedSubPair pair = extract_sub_content(parsed, lang, type, false);
                        SidecarEntry& entry = sidecar[*for_id];
                        if (pair.main.has_value()) {
                            if (is_translation) {
                                entry.translations.push_back(std::move(*pair.main));
                            } else {
                                entry.romanizations.push_back(std::move(*pair.main));
                            }
                        }
                        if (pair.bg.has_value()) {
                            if (is_translation) {
                                entry.bg_translations.push_back(std::move(*pair.bg));
                            } else {
                                entry.bg_romanizations.push_back(std::move(*pair.bg));
                            }
                        }
                    }
                }
            };

            process_entries("translations", "translation", true);
            process_entries("transliterations", "transliteration", false);
        }
    }

    void parse_body(const xml::Node& doc,
                    TtmlResult& result,
                    const std::unordered_map<std::string, SidecarEntry>& sidecar) {
        const auto bodies = xml::get_elements_by_tag_name(doc, "body");
        if (bodies.empty()) {
            return;
        }
        const xml::Node& body = *bodies.front();
        int current_block_index = 0;

        for (const auto& child : body.children) {
            if (child.kind != xml::NodeKind::Element) {
                continue;
            }
            if (child.local_name == "div") {
                ++current_block_index;
                std::optional<std::string> song_part =
                    xml::get_attr_compat(child, NS_ITUNES, "song-part");
                if (!song_part.has_value() || song_part->empty()) {
                    song_part = xml::get_attr_compat(child, NS_ITUNES, "songPart");
                }

                auto p_list = xml::get_elements_by_tag_name_ns(child, NS_TT, "p");
                if (p_list.empty()) {
                    p_list = xml::get_elements_by_tag_name(child, "p");
                }
                for (const xml::Node* p : p_list) {
                    process_line_element(*p, result.lines, sidecar, song_part, current_block_index);
                }
            } else if (child.local_name == "p") {
                ++current_block_index;
                process_line_element(child,
                                     result.lines,
                                     sidecar,
                                     std::nullopt,
                                     current_block_index);
            }
        }
    }

    void process_line_element(const xml::Node& p,
                              std::vector<LyricLine>& lines,
                              const std::unordered_map<std::string, SidecarEntry>& sidecar,
                              const std::optional<std::string>& song_part,
                              int block_index) {
        auto id = xml::get_attr_compat(p, NS_ITUNES, "key");
        if (!id.has_value() || id->empty()) {
            if (options_.require_line_key) {
                return;
            }
            id = "__auto_" + std::to_string(++auto_line_id_);
        }

        LyricBase base = parse_common_content(p);
        LyricLine line;
        static_cast<LyricBase&>(line) = std::move(base);
        line.id = *id;
        if (song_part.has_value() && !song_part->empty()) {
            line.song_part = *song_part;
        }
        line.block_index = block_index;
        if (auto agent_id = xml::get_attr_compat(p, NS_TTM, "agent");
            agent_id.has_value() && !agent_id->empty()) {
            line.agent_id = *agent_id;
        }

        const auto found = sidecar.find(line.id);
        if (found != sidecar.end()) {
            const SidecarEntry& ext = found->second;
            line.translations.insert(line.translations.end(),
                                     ext.translations.begin(),
                                     ext.translations.end());
            line.romanizations.insert(line.romanizations.end(),
                                      ext.romanizations.begin(),
                                      ext.romanizations.end());
            if (line.background_vocal.has_value()) {
                line.background_vocal->translations.insert(
                    line.background_vocal->translations.end(),
                    ext.bg_translations.begin(),
                    ext.bg_translations.end());
                line.background_vocal->romanizations.insert(
                    line.background_vocal->romanizations.end(),
                    ext.bg_romanizations.begin(),
                    ext.bg_romanizations.end());
            }
        }

        lines.push_back(std::move(line));
    }

    LyricBase parse_common_content(const xml::Node& el) {
        const auto begin_attr = xml::get_attr_compat(el, NS_XML, "begin", "begin");
        const auto end_attr = xml::get_attr_compat(el, NS_XML, "end", "end");
        const int orig_start =
            begin_attr.has_value() ? parse_time_ms(*begin_attr, options_.allow_ms_suffix) : 0;
        const int orig_end =
            end_attr.has_value() ? parse_time_ms(*end_attr, options_.allow_ms_suffix) : 0;

        ParsedState state;
        for (const auto& child : el.children) {
            if (child.kind == xml::NodeKind::Text) {
                process_text_node(state, child.text);
            } else if (child.kind == xml::NodeKind::Element) {
                process_element_node(state, child);
            }
        }

        if (state.background_vocal.has_value()) {
            if (!state.bg_translations.empty()) {
                state.background_vocal->translations.insert(
                    state.background_vocal->translations.end(),
                    state.bg_translations.begin(),
                    state.bg_translations.end());
            }
            if (!state.bg_romanizations.empty()) {
                state.background_vocal->romanizations.insert(
                    state.background_vocal->romanizations.end(),
                    state.bg_romanizations.begin(),
                    state.bg_romanizations.end());
            }
        }

        finalize_words(state.words);

        int start_time = orig_start;
        int end_time = orig_end;
        calculate_time_range(start_time, end_time, state.words, state.background_vocal);

        const std::string clean_text = normalize_text(state.full_text, true);
        const bool has_time_attrs = begin_attr.has_value() || end_attr.has_value();
        bool is_fallback = false;
        if (state.words.empty() && !clean_text.empty() && has_time_attrs) {
            Syllable fallback;
            fallback.text = clean_text;
            fallback.start_time = orig_start > 0 ? orig_start : start_time;
            fallback.end_time = orig_end > 0 ? orig_end : end_time;
            fallback.ends_with_space = false;
            state.words.push_back(std::move(fallback));
            is_fallback = true;
        }

        LyricBase out;
        out.text = clean_text;
        out.start_time = start_time;
        out.end_time = end_time;
        out.words = std::move(state.words);
        out.is_fallback_word = is_fallback;
        out.translations = std::move(state.translations);
        out.romanizations = std::move(state.romanizations);
        out.background_vocal = std::move(state.background_vocal);
        return out;
    }

    static void calculate_time_range(int& start_time,
                                     int& end_time,
                                     const std::vector<Syllable>& words,
                                     const std::optional<BackgroundVocal>& bg_vocal) noexcept {
        bool has_child = false;
        int min_child_start = std::numeric_limits<int>::max();
        int max_child_end = 0;

        for (const auto& w : words) {
            has_child = true;
            if (w.start_time < min_child_start) {
                min_child_start = w.start_time;
            }
            if (w.end_time > max_child_end) {
                max_child_end = w.end_time;
            }
        }
        if (bg_vocal.has_value()) {
            has_child = true;
            if (bg_vocal->start_time < min_child_start) {
                min_child_start = bg_vocal->start_time;
            }
            if (bg_vocal->end_time > max_child_end) {
                max_child_end = bg_vocal->end_time;
            }
        }
        if (!has_child) {
            return;
        }
        if (start_time == 0 || (min_child_start > 0 && min_child_start < start_time)) {
            start_time = min_child_start == std::numeric_limits<int>::max() ? 0 : min_child_start;
        }
        if (end_time == 0 || max_child_end > end_time) {
            end_time = max_child_end;
        }
    }

    static void finalize_words(std::vector<Syllable>& words) {
        if (words.empty()) {
            return;
        }
        words.front().text = trim_start(words.front().text);
        words.back().text = trim_end(words.back().text);
        words.back().ends_with_space = false;
    }

    static void process_text_node(ParsedState& state, std::string_view raw_text) {
        const bool is_formatting = raw_text.find('\n') != std::string_view::npos;
        if (is_formatting && trim_both(raw_text).empty()) {
            return;
        }
        const std::string normalized = normalize_text(raw_text, false);
        state.full_text += normalized;
        if (!is_formatting && !normalized.empty() && trim_both(normalized).empty()) {
            if (!state.words.empty()) {
                state.words.back().ends_with_space = true;
            }
        }
    }

    void process_element_node(ParsedState& state, const xml::Node& el) {
        const auto ruby_attr = xml::get_attr_compat(el, NS_TTS, "ruby", "tts:ruby");
        if (ruby_attr.has_value() && *ruby_attr == "container") {
            process_ruby_element(state, el);
            return;
        }

        const auto role = xml::get_attr_compat(el, NS_TTM, "role");
        if (role.has_value() && *role == "x-bg") {
            state.background_vocal = parse_background_vocal(el);
        } else if (role.has_value() && *role == "x-translation") {
            auto sub = parse_inline_sub_content(el);
            if (sub.main.has_value()) {
                state.translations.push_back(std::move(*sub.main));
            }
            if (sub.bg.has_value()) {
                state.bg_translations.push_back(std::move(*sub.bg));
            }
        } else if (role.has_value() && *role == "x-roman") {
            auto sub = parse_inline_sub_content(el);
            if (sub.main.has_value()) {
                state.romanizations.push_back(std::move(*sub.main));
            }
            if (sub.bg.has_value()) {
                state.bg_romanizations.push_back(std::move(*sub.bg));
            }
        } else {
            process_word_element(state, el);
        }
    }

    void process_ruby_element(ParsedState& state, const xml::Node& container) {
        const auto obscene_attr = xml::get_attr_compat(container, NS_AMLL, "obscene", "amll:obscene");
        const bool is_obscene = obscene_attr.has_value() && *obscene_attr == "true";

        std::optional<int> empty_beat;
        if (const auto beat_attr =
                xml::get_attr_compat(container, NS_AMLL, "empty-beat", "amll:empty-beat");
            beat_attr.has_value()) {
            int parsed = 0;
            if (parse_int_strict(trim_both(*beat_attr), parsed)) {
                empty_beat = parsed;
            }
        }

        std::string base_text;
        std::vector<RubyTag> ruby_tags;

        for (const auto& child : container.children) {
            if (child.kind != xml::NodeKind::Element) {
                continue;
            }
            const auto child_ruby = xml::get_attr_compat(child, NS_TTS, "ruby", "tts:ruby");
            if (!child_ruby.has_value()) {
                continue;
            }
            if (*child_ruby == "base") {
                base_text = normalize_text(xml::text_content(child), false);
            } else if (*child_ruby == "textContainer") {
                for (const auto& t_node : child.children) {
                    if (t_node.kind != xml::NodeKind::Element) {
                        continue;
                    }
                    const auto t_attr = xml::get_attr_compat(t_node, NS_TTS, "ruby", "tts:ruby");
                    if (!t_attr.has_value() || *t_attr != "text") {
                        continue;
                    }
                    const auto begin = xml::get_attr_compat(t_node, NS_XML, "begin", "begin");
                    const auto end = xml::get_attr_compat(t_node, NS_XML, "end", "end");
                    const std::string text = trim_both(normalize_text(xml::text_content(t_node), false));
                    if (!text.empty() && begin.has_value() && !begin->empty() && end.has_value() &&
                        !end->empty()) {
                        RubyTag tag;
                        tag.text = text;
                        tag.start_time = parse_time_ms(*begin, options_.allow_ms_suffix);
                        tag.end_time = parse_time_ms(*end, options_.allow_ms_suffix);
                        ruby_tags.push_back(std::move(tag));
                    }
                }
            }
        }

        if (base_text.empty()) {
            return;
        }
        state.full_text += base_text;

        int start_time = 0;
        int end_time = 0;
        if (!ruby_tags.empty()) {
            start_time = ruby_tags.front().start_time;
            end_time = ruby_tags.front().end_time;
            for (const auto& tag : ruby_tags) {
                if (tag.start_time < start_time) {
                    start_time = tag.start_time;
                }
                if (tag.end_time > end_time) {
                    end_time = tag.end_time;
                }
            }
        }

        const std::string clean_base = trim_both(base_text);
        if (!clean_base.empty()) {
            const bool starts_ws = starts_with_whitespace(base_text);
            const bool ends_ws = ends_with_whitespace(base_text);
            if (starts_ws && !state.words.empty()) {
                state.words.back().ends_with_space = true;
            }
            Syllable syl;
            syl.text = clean_base;
            syl.start_time = start_time;
            syl.end_time = end_time;
            syl.ends_with_space = ends_ws;
            syl.ruby = std::move(ruby_tags);
            syl.obscene = is_obscene;
            syl.empty_beat = empty_beat;
            state.words.push_back(std::move(syl));
        }
    }

    void process_word_element(ParsedState& state, const xml::Node& el) {
        const auto w_begin = xml::get_attr_compat(el, NS_XML, "begin", "begin");
        const auto w_end = xml::get_attr_compat(el, NS_XML, "end", "end");

        const auto obscene_attr = xml::get_attr_compat(el, NS_AMLL, "obscene", "amll:obscene");
        const bool is_obscene = obscene_attr.has_value() && *obscene_attr == "true";

        std::optional<int> empty_beat;
        if (const auto beat_attr =
                xml::get_attr_compat(el, NS_AMLL, "empty-beat", "amll:empty-beat");
            beat_attr.has_value()) {
            int parsed = 0;
            if (parse_int_strict(trim_both(*beat_attr), parsed)) {
                empty_beat = parsed;
            }
        }

        const std::string raw_text = xml::text_content(el);
        const std::string normalized = normalize_text(raw_text, false);
        state.full_text += normalized;

        if (w_begin.has_value() && !w_begin->empty() && w_end.has_value() && !w_end->empty()) {
            const bool is_formatting = raw_text.find('\n') != std::string::npos;
            const bool starts_ws = !is_formatting && starts_with_whitespace(normalized);
            const bool ends_ws = !is_formatting && ends_with_whitespace(normalized);
            const std::string clean_text = trim_both(normalized);

            if (starts_ws && !state.words.empty()) {
                state.words.back().ends_with_space = true;
            }
            if (!clean_text.empty()) {
                Syllable syl;
                syl.text = clean_text;
                syl.start_time = parse_time_ms(*w_begin, options_.allow_ms_suffix);
                syl.end_time = parse_time_ms(*w_end, options_.allow_ms_suffix);
                syl.ends_with_space = ends_ws;
                syl.obscene = is_obscene;
                syl.empty_beat = empty_beat;
                state.words.push_back(std::move(syl));
            }
        }
    }

    BackgroundVocal parse_background_vocal(const xml::Node& el) {
        LyricBase parsed = parse_common_content(el);
        BackgroundVocal bg;
        bg.text = strip_trailing_parens(strip_leading_parens(parsed.text));
        bg.start_time = parsed.start_time;
        bg.end_time = parsed.end_time;
        bg.words = std::move(parsed.words);
        bg.is_fallback_word = parsed.is_fallback_word;
        bg.translations = std::move(parsed.translations);
        bg.romanizations = std::move(parsed.romanizations);

        if (!bg.words.empty()) {
            bg.words.front().text = trim_start(strip_leading_parens(bg.words.front().text));
            bg.words.back().text = trim_end(strip_trailing_parens(bg.words.back().text));
        }
        return bg;
    }

    ExtractedSubPair parse_inline_sub_content(const xml::Node& el) {
        const auto lang = xml::get_attr_compat(el, NS_XML, "lang");
        const LyricBase parsed = parse_common_content(el);
        return extract_sub_content(parsed, lang, std::nullopt, true);
    }
};

inline AmllLine convert_base_to_amll_line(const LyricBase& source,
                                          bool is_bg,
                                          bool is_duet,
                                          const ToAmllOptions& options) {
    AmllLine out;
    out.is_bg = is_bg;
    out.is_duet = is_duet;
    out.start_time = source.start_time;
    out.end_time = source.end_time;

    if (!source.words.empty()) {
        out.words.reserve(source.words.size());
        for (const auto& w : source.words) {
            AmllWord aw;
            aw.start_time = w.start_time;
            aw.end_time = w.end_time;
            aw.word = w.ends_with_space ? (w.text + " ") : w.text;
            aw.obscene = w.obscene;
            aw.empty_beat = w.empty_beat;
            if (!w.ruby.empty()) {
                aw.ruby.reserve(w.ruby.size());
                for (const auto& r : w.ruby) {
                    aw.ruby.push_back(AmllWordBase{r.start_time, r.end_time, r.text});
                }
            }
            out.words.push_back(std::move(aw));
        }
    } else {
        AmllWord fallback;
        fallback.start_time = source.start_time;
        fallback.end_time = source.end_time;
        fallback.word = source.text;
        out.words.push_back(std::move(fallback));
    }

    if (!source.translations.empty()) {
        const SubLyricContent* chosen = &source.translations.front();
        if (options.translation_language.has_value()) {
            for (const auto& t : source.translations) {
                if (t.language == options.translation_language) {
                    chosen = &t;
                    break;
                }
            }
        }
        out.translated_lyric = chosen->text;
    }

    if (!source.romanizations.empty()) {
        const SubLyricContent* chosen = &source.romanizations.front();
        if (options.romanization_language.has_value()) {
            for (const auto& r : source.romanizations) {
                if (r.language == options.romanization_language) {
                    chosen = &r;
                    break;
                }
            }
        }
        if (chosen->words.empty()) {
            out.roman_lyric = chosen->text;
        } else if (!out.words.empty()) {
            align_romanization(out.words, chosen->words);
        }
    }

    return out;
}

inline AmllLine convert_bg_to_amll_line(const BackgroundVocal& bg,
                                        bool is_duet,
                                        const ToAmllOptions& options) {
    LyricBase proxy;
    proxy.text = bg.text;
    proxy.start_time = bg.start_time;
    proxy.end_time = bg.end_time;
    proxy.words = bg.words;
    proxy.is_fallback_word = bg.is_fallback_word;
    proxy.translations = bg.translations;
    proxy.romanizations = bg.romanizations;
    return convert_base_to_amll_line(proxy, true, is_duet, options);
}

} // namespace detail

AMLL_PARSER_API bool DuetTracker::next(const Metadata& meta,
                                       const std::optional<std::string>& agent_id_opt) {
    const std::string agent_id = (agent_id_opt.has_value() && !agent_id_opt->empty())
                                     ? *agent_id_opt
                                     : std::string(detail::VAL_AGENT_DEFAULT);
    std::optional<std::string> agent_type;
    const auto found = meta.agents.find(agent_id);
    if (found != meta.agents.end()) {
        agent_type = found->second.type;
    }

    if (agent_type.has_value() && *agent_type == detail::VAL_GROUP) {
        return false;
    }
    if (!last_person_agent_id_.has_value()) {
        const bool is_duet = agent_type.has_value() && *agent_type == detail::VAL_OTHER;
        last_person_agent_id_ = agent_id;
        last_person_is_duet_ = is_duet;
        return is_duet;
    }
    if (*last_person_agent_id_ == agent_id) {
        return last_person_is_duet_;
    }
    last_person_agent_id_ = agent_id;
    last_person_is_duet_ = !last_person_is_duet_;
    return last_person_is_duet_;
}

AMLL_PARSER_API void align_romanization(std::vector<AmllWord>& amll_words,
                                        const std::vector<Syllable>& roman_words) {
    constexpr double kMinIouThreshold = 0.1;
    constexpr int kFastTrackToleranceMs = 2;

    std::size_t roman_search_start = 0;
    for (auto& main : amll_words) {
        const int main_end = main.end_time;
        double max_iou = 0.0;
        std::size_t best_index = std::numeric_limits<std::size_t>::max();
        bool fast_matched = false;

        std::size_t j = roman_search_start;
        while (j < roman_words.size()) {
            const Syllable& sub = roman_words[j];
            if (std::abs(main.start_time - sub.start_time) <= kFastTrackToleranceMs) {
                main.roman_word = sub.text;
                roman_search_start = j + 1;
                fast_matched = true;
                break;
            }

            const int overlap_start = std::max(main.start_time, sub.start_time);
            const int overlap_end = std::min(main_end, sub.end_time);
            const int intersection = std::max(0, overlap_end - overlap_start);
            if (intersection > 0) {
                const int union_start = std::min(main.start_time, sub.start_time);
                const int union_end = std::max(main_end, sub.end_time);
                const int union_duration = std::max(1, union_end - union_start);
                const double iou =
                    static_cast<double>(intersection) / static_cast<double>(union_duration);
                if (iou > max_iou) {
                    max_iou = iou;
                    best_index = j;
                }
            }

            if (sub.start_time >= main_end) {
                break;
            }
            ++j;
        }

        if (!fast_matched && best_index != std::numeric_limits<std::size_t>::max() &&
            max_iou >= kMinIouThreshold) {
            main.roman_word = roman_words[best_index].text;
            roman_search_start = best_index + 1;
        }
    }
}

AMLL_PARSER_API Result<TtmlResult> parse_ttml_document(std::string_view xml,
                                                       const ParseOptions& options) {
    detail::TtmlDocParser parser(options);
    return parser.parse(xml);
}

AMLL_PARSER_API AmllResult to_amll_lyrics(const TtmlResult& result, const ToAmllOptions& options) {
    AmllResult out;
    DuetTracker tracker;

    for (const auto& line : result.lines) {
        const bool is_duet = tracker.next(result.metadata, line.agent_id);
        out.lines.push_back(detail::convert_base_to_amll_line(line, false, is_duet, options));
        if (line.background_vocal.has_value()) {
            out.lines.push_back(
                detail::convert_bg_to_amll_line(*line.background_vocal, is_duet, options));
        }
    }

    const Metadata& meta = result.metadata;
    auto push_meta = [&](const char* key, const std::vector<std::string>& vals) {
        if (!vals.empty()) {
            out.metadata.push_back(AmllMetadataEntry{key, vals});
        }
    };

    push_meta("musicName", meta.title);
    push_meta("artists", meta.artist);
    push_meta("album", meta.album);
    push_meta("isrc", meta.isrc);
    push_meta("ttmlAuthorGithub", meta.author_ids);
    push_meta("ttmlAuthorGithubLogin", meta.author_names);
    if (meta.language.has_value()) {
        out.metadata.push_back(AmllMetadataEntry{"language", {*meta.language}});
    }
    if (meta.timing_mode == TimingMode::Word) {
        out.metadata.push_back(AmllMetadataEntry{"timingMode", {"Word"}});
    } else if (meta.timing_mode == TimingMode::Line) {
        out.metadata.push_back(AmllMetadataEntry{"timingMode", {"Line"}});
    }
    push_meta("songwriters", meta.songwriters);
    push_meta("ncmMusicId", meta.platform_ids.ncm_music_id);
    push_meta("qqMusicId", meta.platform_ids.qq_music_id);
    push_meta("spotifyId", meta.platform_ids.spotify_id);
    push_meta("appleMusicId", meta.platform_ids.apple_music_id);
    for (const auto& [key, vals] : meta.raw_properties) {
        out.metadata.push_back(AmllMetadataEntry{key, vals});
    }

    return out;
}

AMLL_PARSER_API Result<AmllResult> parse_ttml(std::string_view xml,
                                              const ToAmllOptions& amll_options,
                                              const ParseOptions& parse_options) {
    auto doc_res = parse_ttml_document(xml, parse_options);
    if (!doc_res) {
        return doc_res.error();
    }
    return to_amll_lyrics(doc_res.value(), amll_options);
}

} // namespace amll_parser

#endif // AMLL_PARSER_IMPLEMENTATION
