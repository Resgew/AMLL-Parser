#define AMLL_PARSER_IMPLEMENTATION
#include "amll_parser.hpp"

#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void fail_msg(const char* expr, int line, const std::string& detail = {}) {
    std::fprintf(stderr, "[FAIL] line %d: %s%s%s\n",
                 line,
                 expr,
                 detail.empty() ? "" : " | ",
                 detail.c_str());
    ++g_failures;
}

#define CHECK(cond)                                  \
    do {                                             \
        if (!(cond)) {                               \
            fail_msg(#cond, __LINE__);               \
        }                                            \
    } while (false)

#define CHECK_EQ(actual, expected)                                           \
    do {                                                                     \
        const auto _a = (actual);                                            \
        const auto _e = (expected);                                          \
        if (!(_a == _e)) {                                                   \
            fail_msg(#actual " == " #expected, __LINE__);                    \
        }                                                                    \
    } while (false)

#define CHECK_STR_EQ(actual, expected)                                       \
    do {                                                                     \
        const std::string _a = (actual);                                     \
        const std::string _e = (expected);                                   \
        if (_a != _e) {                                                      \
            fail_msg(#actual " == " #expected,                               \
                     __LINE__,                                               \
                     "actual=\"" + _a + "\" expected=\"" + _e + "\"");       \
        }                                                                    \
    } while (false)

std::string read_file(const std::filesystem::path& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        return {};
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

const amll_parser::LyricLine* find_line(const amll_parser::TtmlResult& doc, const std::string& id) {
    for (const auto& line : doc.lines) {
        if (line.id == id) {
            return &line;
        }
    }
    return nullptr;
}

const amll_parser::SubLyricContent* find_sub(const std::vector<amll_parser::SubLyricContent>& list,
                                             const std::string& lang) {
    for (const auto& item : list) {
        if (item.language == lang) {
            return &item;
        }
    }
    return nullptr;
}

std::string trim_whitespace(std::string_view input) {
    auto is_ascii_space = [](unsigned char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
    };
    std::size_t start = 0;
    while (start < input.size() && is_ascii_space(static_cast<unsigned char>(input[start]))) {
        ++start;
    }
    std::size_t end = input.size();
    while (end > start && is_ascii_space(static_cast<unsigned char>(input[end - 1]))) {
        --end;
    }
    return std::string(input.substr(start, end - start));
}

std::vector<std::string> format_duet_snapshot(const std::vector<amll_parser::AmllLine>& lines) {
    std::vector<std::string> out;
    out.reserve(lines.size());
    for (const auto& line : lines) {
        char time_buf[32]{};
        std::snprintf(time_buf, sizeof(time_buf), "%6.2f", static_cast<double>(line.start_time) / 1000.0);
        const char* pos = line.is_duet ? "\xE5\x8F\xB3" : "\xE5\xB7\xA6";
        const char* mark = line.is_bg ? "[bg]" : "[main]";
        std::string text;
        for (const auto& w : line.words) {
            text += w.word;
        }
        text = trim_whitespace(text);
        out.push_back(std::string("[") + time_buf + "s] " + pos + " " + mark + " : " + text);
    }
    return out;
}

void test_synthetic_full() {
    const std::string xml = read_file(std::filesystem::path(AMLL_TEST_FIXTURES_DIR) / "synthetic-full.ttml");
    CHECK(!xml.empty());

    auto res = amll_parser::parse_ttml_document(xml);
    CHECK(res.has_value());
    if (!res) {
        return;
    }
    const auto& doc = *res;

    CHECK(doc.metadata.language == "ja");
    CHECK(doc.metadata.timing_mode == amll_parser::TimingMode::Word);
    CHECK_EQ(doc.metadata.title.size(), std::size_t{2});
    CHECK_STR_EQ(doc.metadata.title[0], "Synthetic Suite Song");
    CHECK_STR_EQ(doc.metadata.title[1], "\xE5\x90\x88\xE6\x88\x90\xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88\xE6\x9B\xB2");
    CHECK_EQ(doc.metadata.artist.size(), std::size_t{2});
    CHECK_EQ(doc.metadata.songwriters.size(), std::size_t{2});
    CHECK_STR_EQ(doc.metadata.platform_ids.ncm_music_id[0], "111");
    CHECK_STR_EQ(doc.metadata.platform_ids.qq_music_id[0], "222");
    CHECK_STR_EQ(doc.metadata.platform_ids.spotify_id[0], "333");
    CHECK_STR_EQ(doc.metadata.platform_ids.apple_music_id[0], "444");
    CHECK_EQ(doc.metadata.raw_properties.size(), std::size_t{1});
    CHECK_STR_EQ(doc.metadata.raw_properties[0].first, "customKey");
    CHECK_EQ(doc.metadata.raw_properties[0].second.size(), std::size_t{2});

    const auto* l1 = find_line(doc, "L1");
    CHECK(l1 != nullptr);
    if (l1 != nullptr) {
        CHECK(l1->song_part == "Verse");
        CHECK(l1->block_index == 1);
        CHECK_EQ(l1->words.size(), std::size_t{3});
        CHECK(l1->words[0].obscene);
        CHECK(l1->words[1].ends_with_space);
        CHECK(!l1->words[2].ends_with_space);
        CHECK(l1->words[2].empty_beat == 3);
        CHECK_EQ(l1->translations.size(), std::size_t{3});
        CHECK(l1->translations[0].type == "replacement");
        CHECK(l1->translations[1].type == "subtitle");
        CHECK(l1->translations[2].type == "subtitle");
        const auto* r = find_sub(l1->romanizations, "ja-Latn");
        CHECK(r != nullptr && r->words.size() == 3);
    }

    const auto* l2 = find_line(doc, "L2");
    CHECK(l2 != nullptr);
    if (l2 != nullptr) {
        CHECK_STR_EQ(l2->text, "Hello world & sky");
        CHECK_EQ(l2->words.size(), std::size_t{2});
        CHECK(l2->words[0].ends_with_space);
        CHECK_STR_EQ(l2->words[1].text, "world & sky");
    }

    const auto* l3 = find_line(doc, "L3");
    CHECK(l3 != nullptr);
    if (l3 != nullptr) {
        CHECK(l3->song_part == "Chorus");
        CHECK(l3->block_index == 2);
        CHECK(l3->background_vocal.has_value());
        CHECK_STR_EQ(l3->background_vocal->text, "\xE3\x82\x84\xE3\x81\x82");
        CHECK_EQ(l3->background_vocal->translations.size(), std::size_t{3});
        const auto* bg_zh = find_sub(l3->background_vocal->translations, "zh-Hans-CN");
        CHECK(bg_zh != nullptr);
        if (bg_zh != nullptr) {
            CHECK_STR_EQ(bg_zh->text, "\xE5\x92\x8C\xE5\xA3\xB0\xE4\xB8\xAD\xE6\x96\x87");
        }
    }

    auto amll = amll_parser::to_amll_lyrics(doc);
    CHECK_EQ(amll.lines.size(), std::size_t{4});
    CHECK(!amll.lines[0].is_duet);
    CHECK(amll.lines[1].is_duet);
    CHECK(!amll.lines[2].is_duet);
    CHECK(amll.lines[3].is_bg);
    CHECK_STR_EQ(amll.lines[0].words[0].roman_word, "Hi");
    CHECK_STR_EQ(amll.lines[0].words[1].roman_word, "ka");
    CHECK_STR_EQ(amll.lines[0].words[2].roman_word, "ri");
    CHECK_EQ(amll.metadata.size(), std::size_t{14});
    CHECK_STR_EQ(amll.metadata[9].key, "ncmMusicId");
    CHECK_STR_EQ(amll.metadata[10].key, "qqMusicId");
    CHECK_STR_EQ(amll.metadata[11].key, "spotifyId");
    CHECK_STR_EQ(amll.metadata[12].key, "appleMusicId");
}

void test_synthetic_ruby() {
    const std::string xml = read_file(std::filesystem::path(AMLL_TEST_FIXTURES_DIR) / "synthetic-ruby.ttml");
    auto res = amll_parser::parse_ttml_document(xml);
    CHECK(res.has_value());
    if (!res) {
        return;
    }
    CHECK(res->metadata.timing_mode == amll_parser::TimingMode::Word);
    const auto* l1 = find_line(*res, "L1");
    CHECK(l1 != nullptr);
    if (l1 != nullptr) {
        CHECK_STR_EQ(l1->text, "\xE9\x9D\x92\xE3\x81\x84\xE7\xA9\xBA\xE3\x81\xB8");
        CHECK_EQ(l1->words.size(), std::size_t{3});
        CHECK_EQ(l1->words[1].start_time, 1600);
        CHECK_EQ(l1->words[1].end_time, 2200);
        CHECK_EQ(l1->words[1].ruby.size(), std::size_t{2});
        CHECK_EQ(l1->words[2].start_time, 2300);
        CHECK_EQ(l1->words[2].end_time, 2600);
    }
}

void test_edge_cases() {
    auto empty_res = amll_parser::parse_ttml_document("");
    CHECK(!empty_res && empty_res.error().code == amll_parser::ErrorCode::InvalidArgument);

    auto mismatch_res = amll_parser::parse_ttml_document("<tt><body></tt></body>");
    CHECK(!mismatch_res && mismatch_res.error().code == amll_parser::ErrorCode::XmlParseError);

    auto unclosed_res = amll_parser::parse_ttml_document("<tt><body><p>");
    CHECK(!unclosed_res && unclosed_res.error().code == amll_parser::ErrorCode::XmlParseError);

    auto bom_xml = std::string("\xEF\xBB\xBF") +
        R"(<?xml version="1.0"?><!DOCTYPE tt [<!ELEMENT tt ANY>]><tt xmlns="http://www.w3.org/ns/ttml" xmlns:itunes="http://music.apple.com/lyric-ttml-internal" itunes:timing="Line"><body><p begin="1.5s" end="00:04.250" itunes:key="L1">Line <![CDATA[Text]]></p></body></tt>)";
    auto bom_res = amll_parser::parse_ttml_document(bom_xml);
    CHECK(bom_res.has_value());
    if (bom_res) {
        CHECK(bom_res->metadata.timing_mode == amll_parser::TimingMode::Line);
        CHECK_EQ(bom_res->lines.size(), std::size_t{1});
        CHECK_STR_EQ(bom_res->lines[0].text, "Line Text");
        CHECK_EQ(bom_res->lines[0].start_time, 1500);
        CHECK_EQ(bom_res->lines[0].end_time, 4250);
        CHECK(bom_res->lines[0].is_fallback_word);
    }

    const std::string no_key_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml">
            <body>
                <div>
                    <p begin="1s" end="2s">No Key Line</p>
                </div>
            </body>
        </tt>
    )";
    auto strict_no_key = amll_parser::parse_ttml_document(no_key_xml, {.require_line_key = true});
    CHECK(strict_no_key.has_value() && strict_no_key->lines.empty());

    auto lenient_no_key = amll_parser::parse_ttml_document(no_key_xml, {.require_line_key = false});
    CHECK(lenient_no_key.has_value() && lenient_no_key->lines.size() == 1);
    if (lenient_no_key && lenient_no_key->lines.size() == 1) {
        CHECK_STR_EQ(lenient_no_key->lines[0].text, "No Key Line");
        CHECK(!lenient_no_key->lines[0].id.empty());
    }

    const std::string only_bg_trans_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <div>
                    <p begin="0s" end="1s" itunes:key="L1">
                        Main Lyric
                        <span ttm:role="x-bg">(Bg Lyric)</span>
                        <span ttm:role="x-translation" xml:lang="en">
                            <span ttm:role="x-bg">Only Bg Translation</span>
                        </span>
                    </p>
                </div>
            </body>
        </tt>
    )";
    auto only_bg_res = amll_parser::parse_ttml_document(only_bg_trans_xml);
    CHECK(only_bg_res.has_value() && only_bg_res->lines.size() == 1);
    if (only_bg_res && only_bg_res->lines.size() == 1) {
        CHECK(only_bg_res->lines[0].translations.empty());
        CHECK(only_bg_res->lines[0].background_vocal.has_value());
        CHECK_EQ(only_bg_res->lines[0].background_vocal->translations.size(), std::size_t{1});
        CHECK_STR_EQ(only_bg_res->lines[0].background_vocal->translations[0].text,
                     "Only Bg Translation");
    }

    const std::string punct_roman_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata">
            <head>
                <iTunesMetadata xmlns="http://music.apple.com/lyric-ttml-internal">
                    <transliterations>
                        <transliteration xml:lang="ja-Latn">
                            <text for="L26">
                                <span begin="2:00.250" end="2:00.690" xmlns="http://www.w3.org/ns/ttml">ko</span>
                                <span begin="2:00.695" end="2:00.870" xmlns="http://www.w3.org/ns/ttml">u</span>
                                <span begin="2:01.070" end="2:01.470" xmlns="http://www.w3.org/ns/ttml">ki</span>
                            </text>
                        </transliteration>
                    </transliterations>
                </iTunesMetadata>
            </head>
            <body>
                <div>
                    <p begin="1:57.890" end="2:03.860" itunes:key="L26" ttm:agent="v1">
                        <span begin="2:00.250" end="2:00.690">A</span>
                        <span begin="2:00.690" end="2:00.695">,</span>
                        <span begin="2:00.695" end="2:00.870">B</span>
                        <span begin="2:01.070" end="2:01.470">C</span>
                    </p>
                </div>
            </body>
        </tt>
    )";
    auto punct_res = amll_parser::parse_ttml(punct_roman_xml);
    CHECK(punct_res.has_value() && punct_res->lines.size() == 1);
    if (punct_res && punct_res->lines.size() == 1) {
        CHECK_EQ(punct_res->lines[0].words.size(), std::size_t{4});
        CHECK_STR_EQ(punct_res->lines[0].words[0].roman_word, "ko");
        CHECK_STR_EQ(punct_res->lines[0].words[1].roman_word, "");
        CHECK_STR_EQ(punct_res->lines[0].words[2].roman_word, "u");
        CHECK_STR_EQ(punct_res->lines[0].words[3].roman_word, "ki");
    }

    auto ms_res = amll_parser::parse_ttml_document(
        R"(<tt xmlns="http://www.w3.org/ns/ttml"><body><p begin="500ms" end="1500ms">Hi</p></body></tt>)",
        {.require_line_key = false, .allow_ms_suffix = true});
    CHECK(ms_res.has_value() && ms_res->lines.size() == 1);
    if (ms_res && ms_res->lines.size() == 1) {
        CHECK_EQ(ms_res->lines[0].start_time, 500);
        CHECK_EQ(ms_res->lines[0].end_time, 1500);
    }

    const std::string other_duet_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <head>
                <metadata>
                    <ttm:agent type="person" xml:id="v1" />
                    <ttm:agent type="other" xml:id="v2000" />
                </metadata>
            </head>
            <body>
                <div>
                    <p begin="1s" end="2s" itunes:key="L1" ttm:agent="v2000">Other first</p>
                    <p begin="2s" end="3s" itunes:key="L2" ttm:agent="v1">Person flips</p>
                    <p begin="3s" end="4s" itunes:key="L3" ttm:agent="v2000">Other flips back</p>
                </div>
            </body>
        </tt>
    )";
    auto other_res = amll_parser::parse_ttml(other_duet_xml);
    CHECK(other_res.has_value() && other_res->lines.size() == 3);
    if (other_res && other_res->lines.size() == 3) {
        CHECK(other_res->lines[0].is_duet);
        CHECK(!other_res->lines[1].is_duet);
        CHECK(other_res->lines[2].is_duet);
    }
}

void test_upstream_fixtures(const std::filesystem::path& dir) {
    {
        const std::string xml = read_file(dir / "complex-test-song.ttml");
        CHECK(!xml.empty());
        auto res = amll_parser::parse_ttml_document(xml);
        CHECK(res.has_value());
        if (res) {
            const auto& r = *res;
            CHECK(r.metadata.language == "ja");
            CHECK(r.metadata.timing_mode == amll_parser::TimingMode::Word);
            CHECK_EQ(r.metadata.title.size(), std::size_t{2});
            CHECK_STR_EQ(r.metadata.title[0], "Complex Test Song");
            CHECK_STR_EQ(r.metadata.title[1], "\xE8\xA4\x87\xE9\x9B\x91\xE3\x81\xAA\xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88\xE3\x82\xBD\xE3\x83\xB3\xE3\x82\xB0");
            CHECK_EQ(r.metadata.artist.size(), std::size_t{2});
            CHECK_EQ(r.metadata.songwriters.size(), std::size_t{2});
            CHECK_EQ(r.metadata.isrc.size(), std::size_t{1});
            CHECK_STR_EQ(r.metadata.isrc[0], "JPXX02500001");
            CHECK_EQ(r.metadata.author_ids.size(), std::size_t{1});
            CHECK_STR_EQ(r.metadata.author_ids[0], "10001");
            CHECK_EQ(r.metadata.author_names.size(), std::size_t{1});
            CHECK_STR_EQ(r.metadata.author_names[0], "TestUser");
            CHECK_EQ(r.metadata.agents.size(), std::size_t{3});
            CHECK(r.metadata.agents.at("v1").name == "Vocalist A (Taro)");
            CHECK(r.metadata.agents.at("v2").name == "Vocalist B (Hanako)");
            CHECK(r.metadata.agents.at("v1000").name == "Chorus Group");
            CHECK_EQ(r.lines.size(), std::size_t{3});

            const auto* l1 = find_line(r, "L1");
            const auto* l2 = find_line(r, "L2");
            const auto* l3 = find_line(r, "L3");
            CHECK(l1 && l2 && l3);
            if (l1 && l2 && l3) {
                CHECK(l1->start_time == 10000 && l1->end_time == 12000);
                CHECK(l2->start_time == 15000 && l2->end_time == 17000);
                CHECK(l3->start_time == 20000 && l3->end_time == 25000);
                CHECK_STR_EQ(l1->text, "\xE3\x81\x93\xE3\x82\x8C\xE3\x81\xAF \xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88");
                CHECK_STR_EQ(l2->text, "\xE4\xBA\x8C\xE3\x81\xA4\xE7\x9B\xAE \xE3\x81\xAE \xE3\x83\xA9\xE3\x82\xA4\xE3\x83\xB3");
                CHECK_STR_EQ(l3->text, "\xE3\x82\xB3\xE3\x83\xBC\xE3\x83\xA9\xE3\x82\xB9 \xE3\x81\xA7\xE3\x81\x99");
                CHECK(l1->words[0].obscene && !l1->words[1].obscene);
                CHECK(l1->words[2].empty_beat == 5 && !l1->words[1].empty_beat.has_value());
                CHECK(l1->words[1].ends_with_space);
                CHECK(l3->background_vocal.has_value());
                CHECK_STR_EQ(l3->background_vocal->text, "\xE8\x83\x8C\xE6\x99\xAF");
                CHECK(l3->background_vocal->start_time == 22500 && l3->background_vocal->end_time == 23800);
                const auto* bg_en = find_sub(l3->background_vocal->translations, "en");
                const auto* bg_enus = find_sub(l3->background_vocal->translations, "en-US");
                CHECK(bg_en && bg_en->text == "Background");
                CHECK(bg_enus && bg_enus->text == "With background");

                int ja_roman_count = 0;
                bool saw_inline = false;
                bool saw_sidecar = false;
                for (const auto& rm : l3->background_vocal->romanizations) {
                    if (rm.language == "ja-Latn") {
                        ++ja_roman_count;
                        if (rm.words.empty() && rm.text == "haikei") {
                            saw_inline = true;
                        }
                        if (rm.words.size() == 1 && rm.words[0].text == "haikei" &&
                            rm.words[0].start_time == 22500 && rm.words[0].end_time == 23800) {
                            saw_sidecar = true;
                        }
                    }
                }
                CHECK(ja_roman_count >= 2 && saw_inline && saw_sidecar);

                auto amll = amll_parser::to_amll_lyrics(r);
                CHECK_EQ(amll.lines.size(), std::size_t{4});
                CHECK(!amll.lines[0].is_duet);
                CHECK(amll.lines[1].is_duet);
                CHECK(!amll.lines[2].is_duet);
                CHECK(amll.lines[3].is_bg);
                CHECK_STR_EQ(amll.lines[0].words[0].roman_word, "Ko");
                CHECK_STR_EQ(amll.lines[0].words[1].roman_word, "re");
                CHECK_STR_EQ(amll.lines[0].words[2].roman_word, "tesuto");
                CHECK_STR_EQ(amll.lines[3].translated_lyric, "Background");
                CHECK_STR_EQ(amll.lines[3].roman_lyric, "haikei");
            }
        }
    }

    {
        const std::string xml = read_file(dir / "ruby-test-song.ttml");
        CHECK(!xml.empty());
        auto res = amll_parser::parse_ttml_document(xml);
        CHECK(res.has_value());
        if (res) {
            const auto* l1 = find_line(*res, "L1");
            CHECK(l1 != nullptr);
            if (l1 != nullptr) {
                CHECK_STR_EQ(l1->text, "\xE3\x81\x93\xE3\x82\x8C\xE3\x81\xAF\xE6\x89\x80\xE8\xA9\xAE");
                CHECK_EQ(l1->words.size(), std::size_t{3});
                CHECK_EQ(l1->words[0].start_time, 27000);
                CHECK(l1->words[0].ruby.empty());
                CHECK_EQ(l1->words[1].start_time, 27690);
                CHECK_EQ(l1->words[1].end_time, 27820);
                CHECK_EQ(l1->words[1].ruby.size(), std::size_t{1});
                CHECK_EQ(l1->words[2].start_time, 27820);
                CHECK_EQ(l1->words[2].end_time, 27950);
                CHECK_EQ(l1->words[2].ruby.size(), std::size_t{2});
            }
        }
    }

    {
        const std::string xml = read_file(dir / "apple-music-duet.ttml");
        CHECK(!xml.empty());
        auto res = amll_parser::parse_ttml_document(xml);
        CHECK(res.has_value());
        if (res) {
            auto check_block = [&](const char* id, const char* part, int idx) {
                const auto* l = find_line(*res, id);
                CHECK(l != nullptr && l->song_part == part && l->block_index == idx);
            };
            check_block("L18", "Verse", 4);
            check_block("L19", "Verse", 5);
            check_block("L27", "Verse", 7);
            check_block("L28", "Verse", 8);
            check_block("L31", "Verse", 8);
            check_block("L32", "Verse", 9);
            check_block("L38", "Verse", 9);
            check_block("L39", "Verse", 10);
            check_block("L43", "Verse", 10);
            check_block("L44", "Verse", 11);
            check_block("L48", "Verse", 11);
            check_block("L49", "Verse", 12);
            const auto* l10 = find_line(*res, "L10");
            const auto* l6 = find_line(*res, "L6");
            const auto* l28 = find_line(*res, "L28");
            const auto* l31 = find_line(*res, "L31");
            CHECK(l10 != nullptr && l10->start_time == 43125);
            CHECK(l6 != nullptr && l6->background_vocal.has_value() && l6->background_vocal->start_time == 26615);
            CHECK(l28 != nullptr && l28->start_time == 112505);
            CHECK(l31 != nullptr && l31->background_vocal.has_value() && l31->background_vocal->start_time == 129045);

            auto snap = format_duet_snapshot(amll_parser::to_amll_lyrics(*res).lines);
            const std::vector<std::string> expected = {
                "[  1.15s] 左 [main] : We don't talk about Bruno, no, no, no",
                "[  5.84s] 左 [main] : We don't talk about Bruno, but",
                "[ 10.52s] 左 [main] : It was my wedding day",
                "[ 11.72s] 左 [bg] : It was our wedding day",
                "[ 12.79s] 左 [main] : We were getting ready and there wasn't a cloud in the sky",
                "[ 16.94s] 左 [bg] : No clouds allowed in the sky",
                "[ 19.26s] 左 [main] : Bruno walks in with a mischievous grin",
                "[ 23.12s] 左 [bg] : Thunder",
                "[ 24.26s] 左 [main] : You telling this story or am I?",
                "[ 26.61s] 左 [bg] : I'm sorry, mi vida, go on",
                "[ 28.49s] 左 [main] : Bruno says, \"It looks like rain\"",
                "[ 31.39s] 左 [bg] : Why did he tell us?",
                "[ 32.98s] 左 [main] : In doing so, he floods my brain",
                "[ 35.71s] 左 [bg] : Abuela, get the umbrellas",
                "[ 37.89s] 左 [main] : Married in a hurricane",
                "[ 40.66s] 左 [bg] : What a joyous day, but anyway",
                "[ 43.12s] 左 [main] : We don't talk about Bruno, no, no, no",
                "[ 47.80s] 左 [main] : We don't talk about Bruno",
                "[ 51.33s] 右 [main] : Hey, grew to live in fear of Bruno stuttering or stumbling",
                "[ 54.20s] 右 [main] : I can always hear him sort of muttering and mumbling",
                "[ 56.53s] 右 [main] : I associate him with the sound of falling sand",
                "[ 59.42s] 右 [bg] : Ch-ch-ch",
                "[ 61.23s] 右 [main] : It's a heavy lift with a gift so humbling",
                "[ 63.53s] 右 [main] : Always left Abuela and the family fumbling",
                "[ 65.85s] 右 [main] : Grappling with prophecies they couldn't understand",
                "[ 69.04s] 右 [main] : Do you understand?",
                "[ 70.41s] 左 [main] : Seven-foot frame, rats along his back",
                "[ 74.60s] 左 [main] : When he calls your name, it all fades to black",
                "[ 79.25s] 左 [main] : Yeah, he sees your dreams and feasts on your screams",
                "[ 83.34s] 左 [bg] : Hey",
                "[ 85.06s] 左 [main] : We don't talk about Bruno, no, no, no",
                "[ 89.71s] 左 [main] : We don't talk about Bruno",
                "[ 94.08s] 右 [main] : He told me my fish would die, the next day, dead",
                "[ 97.64s] 右 [bg] : No, no",
                "[ 98.79s] 左 [main] : He told me I'd grow a gut and just like he said",
                "[102.27s] 左 [bg] : No, no",
                "[102.38s] 右 [main] : He said that all my hair would disappear, now look at my head",
                "[106.99s] 右 [bg] : No, no",
                "[108.15s] 左 [main] : Your fate is sealed when your prophecy is read",
                "[112.50s] 左 [main] : He told me that the life of my dreams",
                "[116.33s] 左 [main] : Would be promised, and someday be mine",
                "[121.78s] 左 [main] : He told me that my power would grow",
                "[125.54s] 左 [main] : Like the grapes that thrive on the vine",
                "[129.04s] 左 [bg] : Óye, Mariano's on his way",
                "[131.05s] 右 [main] : He told me that the man of my dreams",
                "[134.85s] 右 [main] : Would be just out of reach",
                "[137.81s] 右 [main] : Betrothed to another",
                "[140.72s] 右 [main] : It's like I hear him now",
                "[142.15s] 左 [main] : Hey sis, I want not a sound out of you",
                "[145.38s] 右 [main] : It's like I can hear him now",
                "[148.30s] 右 [main] : I can hear him now",
                "[149.75s] 左 [main] : Um, Bruno",
                "[152.32s] 左 [main] : Yeah, about that Bruno",
                "[154.23s] 左 [main] : I really need to know about Bruno",
                "[156.36s] 左 [main] : Gimme the truth and the whole truth, Bruno",
                "[158.42s] 左 [bg] : Isabela, your boyfriend's here",
                "[161.75s] 左 [main] : Time for dinner",
                "[163.73s] 右 [main] : Seven-foot frame, rats along his back",
                "[164.33s] 右 [bg] : It was my wedding day, it was our wedding day",
                "[166.63s] 右 [main] : When he calls your name, it all fades to black",
                "[166.63s] 右 [bg] : We were getting ready and there wasn't a cloud in the sky",
                "[170.70s] 右 [main] : No clouds allowed in the sky",
                "[172.48s] 右 [main] : Yeah, he sees your dreams and feasts on your screams",
                "[173.07s] 右 [bg] : Bruno walks in with a mischievous grin",
                "[176.81s] 右 [main] : You telling this story or am I?",
                "[176.81s] 右 [bg] : Thunder",
                "[180.35s] 左 [main] : Óye, Mariano's on his way",
                "[182.37s] 右 [main] : Bruno says, \"It looks like rain\"",
                "[182.46s] 右 [bg] : He told me that the man of my dreams would be just out of reach",
                "[185.21s] 左 [main] : Why did he tell us?",
                "[186.74s] 右 [main] : In doing so, he floods my brain",
                "[188.57s] 右 [bg] : Betrothed to another, another",
                "[191.10s] 右 [main] : Married in a hurricane",
                "[191.10s] 右 [bg] : And I'm fine, and I'm fine, and I'm fine, I'm fine",
                "[196.05s] 左 [main] : He's here",
                "[196.94s] 左 [main] : Don't talk about Bruno",
                "[198.97s] 左 [main] : Why did I talk about Bruno?",
                "[201.60s] 左 [main] : Not a word about Bruno",
                "[203.22s] 左 [main] : I never shoulda brought up Bruno",
            };
            CHECK_EQ(snap.size(), expected.size());
            const std::size_t n = std::min(snap.size(), expected.size());
            for (std::size_t i = 0; i < n; ++i) {
                CHECK_STR_EQ(snap[i], expected[i]);
            }
        }
    }

    {
        const std::string xml = read_file(dir / "apple-music-other-duet.ttml");
        CHECK(!xml.empty());
        auto res = amll_parser::parse_ttml(xml);
        CHECK(res.has_value());
        if (res) {
            auto snap = format_duet_snapshot(res->lines);
            const std::vector<std::string> expected = {
                "[  0.36s] 右 [main] : Baby, you've gone far away",
                "[  5.83s] 右 [main] : You've gone far away",
                "[ 10.35s] 右 [main] : Baby, you've gone far away",
                "[ 15.81s] 右 [main] : You've gone far away",
                "[ 20.40s] 左 [main] : 於是茶就這樣冷了",
                "[ 25.36s] 左 [main] : 於是天就這樣亮了",
                "[ 30.36s] 左 [main] : 於是你就這樣離開了",
                "[ 35.38s] 左 [main] : 於是我終於醒了",
                "[ 40.35s] 左 [main] : 於是你我從此遠了",
                "[ 45.36s] 左 [main] : 於是路從此分岔了",
                "[ 50.38s] 左 [main] : 你的臉從此就陌生了",
                "[ 54.11s] 左 [main] : Whoa, whoa",
                "[ 55.18s] 左 [main] : 雖然我有一點不捨",
                "[ 60.37s] 左 [main] : 可是時間不可能停下",
                "[ 63.21s] 左 [main] : 不能停下 不會停下",
                "[ 65.68s] 左 [main] : 世界一直在變幻著",
                "[ 68.20s] 左 [main] : 你也變了 我也變了",
                "[ 70.70s] 左 [main] : 過去都已經過去了",
                "[ 73.80s] 左 [main] : 既然回不去了 我還在煩惱什麼",
                "[ 79.14s] 左 [main] : Oh, whoa",
                "[ 80.37s] 左 [main] : 於是告訴自己 不要哭",
                "[ 83.20s] 左 [main] : 我不要哭 我不能哭",
                "[ 85.69s] 左 [main] : 往前方的路 走一步",
                "[ 88.17s] 左 [main] : 再走一步 就會幸福",
                "[ 90.69s] 左 [main] : 成長要學會獨處",
                "[ 93.81s] 左 [main] : Oh, whoa",
                "[ 95.28s] 左 [main] : 雖然有一點孤獨",
                "[100.40s] 右 [main] : Baby, you've gone far away",
                "[102.52s] 左 [main] : Therefore, I think I should follow, boy",
                "[105.72s] 右 [main] : When you've gone far away",
                "[107.50s] 左 [main] : Therefore, maybe I'm about to go, yeah, because",
                "[110.37s] 右 [main] : Baby, you've gone far away",
                "[112.57s] 左 [main] : I don't know, boy, I don't really know why, why",
                "[115.68s] 右 [main] : That you've gone far away",
                "[117.49s] 左 [main] : Therefore, therefore, I'm now so alone",
                "[120.38s] 左 [main] : 於是花一個人種了",
                "[125.38s] 左 [main] : 於是夢一個人做了",
                "[130.36s] 左 [main] : 於是痛一個人扛下了",
                "[133.82s] 左 [main] : Oh, whoa",
                "[135.37s] 左 [main] : 快樂一個人笑著",
                "[140.35s] 左 [main] : 可是時間不可能停下",
                "[143.22s] 左 [main] : 不能停下 不會停下",
                "[145.67s] 左 [main] : 世界一直在變幻著",
                "[148.21s] 左 [main] : 你也變了 我也變了",
                "[150.69s] 左 [main] : 過去都已經過去了",
                "[153.76s] 左 [main] : 既然回不去了 我還在煩惱什麼",
                "[159.14s] 左 [main] : Oh, whoa",
                "[160.39s] 左 [main] : 於是告訴自己 不要哭",
                "[163.21s] 左 [main] : 我不要哭 我不能哭",
                "[165.70s] 左 [main] : 往前方的路 走一步",
                "[168.18s] 左 [main] : 再走一步 就會幸福",
                "[170.69s] 左 [main] : 成長要學會獨處",
                "[173.82s] 左 [main] : Oh, whoa",
                "[175.26s] 左 [main] : 雖然有一點孤獨",
                "[180.38s] 右 [main] : Baby, you've gone far away",
                "[183.17s] 左 [main] : Ooh, ooh-ooh",
                "[185.38s] 右 [main] : Oh, when you've gone far away",
                "[187.57s] 左 [main] : Baby, you've gone",
                "[189.43s] 左 [main] : Oh, you've gone far away",
                "[190.40s] 右 [main] : Baby, you've gone far away",
                "[192.57s] 左 [main] : Oh-oh, oh-whoa",
                "[195.38s] 右 [main] : Oh, when you've gone far away",
                "[196.96s] 左 [main] : Baby, you've gone far away",
                "[199.64s] 左 [main] : You've gone far away",
                "[200.41s] 右 [main] : Baby, you've gone far away",
                "[204.15s] 左 [main] : Oh-ooh",
                "[205.38s] 右 [main] : Oh, that you've gone far away",
                "[206.32s] 左 [main] : Oh-oh-oh-ooh, oh-oh-oh-ooh",
                "[210.39s] 左 [main] : Baby, you've gone far away",
                "[213.84s] 左 [main] : Oh, oh",
                "[215.58s] 左 [main] : When you've gone far away",
            };
            CHECK_EQ(snap.size(), expected.size());
            const std::size_t n = std::min(snap.size(), expected.size());
            for (std::size_t i = 0; i < n; ++i) {
                CHECK_STR_EQ(snap[i], expected[i]);
            }
        }
    }
}

void test_locale_independence() {
    struct LocaleGuard {
        std::string saved;
        explicit LocaleGuard() {
            const char* cur = std::setlocale(LC_NUMERIC, nullptr);
            if (cur != nullptr) {
                saved = cur;
            }
        }
        ~LocaleGuard() {
            if (!saved.empty()) {
                std::setlocale(LC_NUMERIC, saved.c_str());
            }
        }
    } guard;

    const char* candidates[] = {
        "German_Germany.1252",
        "de_DE.UTF-8",
        "de_DE",
        "fr_FR.UTF-8",
        "French_France.1252",
    };
    const char* activated = nullptr;
    for (const char* name : candidates) {
        if (std::setlocale(LC_NUMERIC, name) != nullptr) {
            activated = name;
            break;
        }
    }
    if (activated == nullptr) {
        std::printf("[SKIP] No comma-decimal locale available on this system.\n");
        return;
    }

    const std::string xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml" xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1.5s" end="2.5s" itunes:key="L1">Sec</p>
                <p begin="00:01.500" end="00:02.500" itunes:key="L2">Clock</p>
                <p begin="1500.4ms" end="1500.6ms" itunes:key="L3">Ms</p>
            </body>
        </tt>
    )";
    auto res = amll_parser::parse_ttml_document(xml, {.allow_ms_suffix = true});
    CHECK(res.has_value());
    if (res) {
        CHECK(res->diagnostics.empty());
        CHECK_EQ(res->lines.size(), std::size_t{3});
        CHECK_EQ(res->lines[0].start_time, 1500);
        CHECK_EQ(res->lines[0].end_time, 2500);
        CHECK_EQ(res->lines[1].start_time, 1500);
        CHECK_EQ(res->lines[1].end_time, 2500);
        CHECK_EQ(res->lines[2].start_time, 1500);
        CHECK_EQ(res->lines[2].end_time, 1501);
    }
}

void test_time_bounds_and_diagnostics() {
    const auto make_xml = [](const std::string& begin, const std::string& end) {
        return std::string(R"(<tt xmlns="http://www.w3.org/ns/ttml"><body><p begin=")") + begin +
               R"(" end=")" + end + R"(">Word</p></body></tt>)";
    };

    const amll_parser::ParseOptions lenient{.require_line_key = false,
                                            .allow_ms_suffix = true,
                                            .strict_time_parsing = false};
    const amll_parser::ParseOptions strict{.require_line_key = false,
                                           .allow_ms_suffix = true,
                                           .strict_time_parsing = true};

    {
        auto res = amll_parser::parse_ttml_document(make_xml("2147483.647s", "2147483647ms"), strict);
        CHECK(res.has_value());
        if (res) {
            CHECK(res->diagnostics.empty());
            CHECK_EQ(res->lines[0].start_time, std::numeric_limits<int>::max());
            CHECK_EQ(res->lines[0].end_time, std::numeric_limits<int>::max());
        }
    }

    {
        auto res = amll_parser::parse_ttml_document(make_xml("0000001.5s", "1.00000000000000s"), strict);
        CHECK(res.has_value());
        if (res) {
            CHECK_EQ(res->lines[0].start_time, 1500);
            CHECK_EQ(res->lines[0].end_time, 1000);
        }
    }

    const char* bad_times[] = {
        "1000000000s",
        "2147483.648s",
        "2147483648ms",
        "-1s",
        "-500ms",
        "999999:99:99",
        "1.",
        "1.2.3s",
    };
    for (const char* bad : bad_times) {
        auto l_res = amll_parser::parse_ttml_document(make_xml(bad, "2s"), lenient);
        CHECK(l_res.has_value());
        if (l_res) {
            CHECK_EQ(l_res->lines[0].start_time, 0);
            CHECK_EQ(l_res->lines[0].end_time, 2000);
            CHECK(!l_res->diagnostics.empty());
            CHECK(l_res->diagnostics[0].code == amll_parser::DiagnosticCode::InvalidTime);
        }

        auto s_res = amll_parser::parse_ttml_document(make_xml(bad, "2s"), strict);
        CHECK(!s_res && s_res.error().code == amll_parser::ErrorCode::TimeParseError);
    }

    {
        auto l_res = amll_parser::parse_ttml_document(
            make_xml("500ms", "1500ms"),
            {.require_line_key = false, .allow_ms_suffix = false, .strict_time_parsing = false});
        CHECK(l_res.has_value());
        if (l_res) {
            CHECK_EQ(l_res->lines[0].start_time, 0);
            CHECK_EQ(l_res->lines[0].end_time, 0);
            CHECK_EQ(l_res->diagnostics.size(), std::size_t{2});
            CHECK(l_res->diagnostics[0].code == amll_parser::DiagnosticCode::InvalidTime);
        }

        auto s_res = amll_parser::parse_ttml_document(
            make_xml("500ms", "1500ms"),
            {.require_line_key = false, .allow_ms_suffix = false, .strict_time_parsing = true});
        CHECK(!s_res && s_res.error().code == amll_parser::ErrorCode::TimeParseError);
    }
}

void test_nested_spans() {
    const std::string xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1s" end="4s" itunes:key="L1">
                    <span begin="1s" end="4s">A<span begin="2s" end="3s">B</span>C</span>
                </p>
                <p begin="1s" end="4s" itunes:key="L2">
                    <span begin="1s" end="4s">Hello<span ttm:role="x-translation" xml:lang="en">Hi</span><span ttm:role="x-roman" xml:lang="en-Latn">helo</span></span>
                </p>
                <p begin="1s" end="4s" itunes:key="L3">
                    <span begin="1s" end="4s"><span begin="1s" end="2s">One</span> <span begin="2s" end="3s">Two</span></span>
                </p>
                <p begin="1s" end="4s" itunes:key="L4">
                    <span begin="1s" end="4s"><span>Styled</span></span>
                </p>
                <p begin="1s" end="4s" itunes:key="L5">
                    <span><span begin="1.5s" end="2.5s">Inner</span></span>
                </p>
            </body>
        </tt>
    )";
    auto res = amll_parser::parse_ttml_document(xml);
    CHECK(res.has_value());
    if (!res) {
        return;
    }

    const auto* l1 = find_line(*res, "L1");
    CHECK(l1 != nullptr);
    if (l1 != nullptr) {
        CHECK_EQ(l1->words.size(), std::size_t{3});
        CHECK_STR_EQ(l1->words[0].text, "A");
        CHECK_EQ(l1->words[0].start_time, 1000);
        CHECK_EQ(l1->words[0].end_time, 4000);
        CHECK_STR_EQ(l1->words[1].text, "B");
        CHECK_EQ(l1->words[1].start_time, 2000);
        CHECK_EQ(l1->words[1].end_time, 3000);
        CHECK_STR_EQ(l1->words[2].text, "C");
        CHECK_EQ(l1->words[2].start_time, 1000);
        CHECK_EQ(l1->words[2].end_time, 4000);
    }

    const auto* l2 = find_line(*res, "L2");
    CHECK(l2 != nullptr);
    if (l2 != nullptr) {
        CHECK_STR_EQ(l2->text, "Hello");
        CHECK_EQ(l2->words.size(), std::size_t{1});
        CHECK_STR_EQ(l2->words[0].text, "Hello");
        CHECK_EQ(l2->translations.size(), std::size_t{1});
        CHECK_STR_EQ(l2->translations[0].text, "Hi");
        CHECK_EQ(l2->romanizations.size(), std::size_t{1});
        CHECK_STR_EQ(l2->romanizations[0].text, "helo");
    }

    const auto* l3 = find_line(*res, "L3");
    CHECK(l3 != nullptr);
    if (l3 != nullptr) {
        CHECK_EQ(l3->words.size(), std::size_t{2});
        CHECK_STR_EQ(l3->words[0].text, "One");
        CHECK(l3->words[0].ends_with_space);
        CHECK_STR_EQ(l3->words[1].text, "Two");
    }

    const auto* l4 = find_line(*res, "L4");
    CHECK(l4 != nullptr);
    if (l4 != nullptr) {
        CHECK_EQ(l4->words.size(), std::size_t{1});
        CHECK_STR_EQ(l4->words[0].text, "Styled");
        CHECK_EQ(l4->words[0].start_time, 1000);
        CHECK_EQ(l4->words[0].end_time, 4000);
    }

    const auto* l5 = find_line(*res, "L5");
    CHECK(l5 != nullptr);
    if (l5 != nullptr) {
        CHECK_EQ(l5->words.size(), std::size_t{1});
        CHECK_STR_EQ(l5->words[0].text, "Inner");
        CHECK_EQ(l5->words[0].start_time, 1500);
        CHECK_EQ(l5->words[0].end_time, 2500);
    }
}

void test_multiple_bg_and_empty_p() {
    const std::string xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1s" end="2s" itunes:key="EMPTY">   </p>
                <p begin="2s" end="5s" itunes:key="MULTI">
                    <span begin="2s" end="3s">Main</span>
                    <span ttm:role="x-bg" begin="3s" end="4s">(one)</span>
                    <span ttm:role="x-bg" begin="4s" end="6s">(two)</span>
                </p>
                <p begin="6s" end="7s" itunes:key="ONLY_BG">
                    <span ttm:role="x-bg" begin="6s" end="7s">(echo)</span>
                </p>
            </body>
        </tt>
    )";
    auto res = amll_parser::parse_ttml_document(xml);
    CHECK(res.has_value());
    if (!res) {
        return;
    }

    CHECK_EQ(res->lines.size(), std::size_t{2});
    CHECK(find_line(*res, "EMPTY") == nullptr);

    const auto* multi = find_line(*res, "MULTI");
    CHECK(multi != nullptr);
    if (multi != nullptr) {
        CHECK_EQ(multi->background_vocals.size(), std::size_t{2});
        CHECK_STR_EQ(multi->background_vocals[0].text, "one");
        CHECK_STR_EQ(multi->background_vocals[1].text, "two");
        CHECK(multi->background_vocal.has_value());
        CHECK_STR_EQ(multi->background_vocal->text, "one");
        CHECK_EQ(multi->start_time, 2000);
        CHECK_EQ(multi->end_time, 5000);
    }

    const std::string open_end_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="2s" itunes:key="OPEN">
                    <span begin="2s" end="3s">Main</span>
                    <span ttm:role="x-bg" begin="4s" end="6s">(two)</span>
                </p>
            </body>
        </tt>
    )";
    auto open_res = amll_parser::parse_ttml_document(open_end_xml);
    CHECK(open_res.has_value() && open_res->lines.size() == 1);
    if (open_res && open_res->lines.size() == 1) {
        CHECK_EQ(open_res->lines[0].start_time, 2000);
        CHECK_EQ(open_res->lines[0].end_time, 6000);
    }

    auto amll = amll_parser::to_amll_lyrics(*res);
    CHECK_EQ(amll.lines.size(), std::size_t{4});
    CHECK(!amll.lines[0].is_bg && amll.lines[0].words[0].word == "Main");
    CHECK(amll.lines[1].is_bg && amll.lines[1].words[0].word == "one");
    CHECK(amll.lines[2].is_bg && amll.lines[2].words[0].word == "two");
    CHECK(amll.lines[3].is_bg && amll.lines[3].words[0].word == "echo");
}

void test_namespaces_multi_containers_nested_divs() {
    const std::string xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal"
            xmlns:other="http://example.com/other">
            <head>
                <metadata>
                    <ttm:title>Title One</ttm:title>
                    <ttm:title>Title Two</ttm:title>
                    <iTunesMetadata xmlns="http://music.apple.com/lyric-ttml-internal">
                        <songwriters><songwriter>W1</songwriter></songwriters>
                        <songwriters><songwriter>W2</songwriter></songwriters>
                        <translations>
                            <translation xml:lang="en"><text for="L1">En 1</text></translation>
                        </translations>
                        <translations>
                            <translation xml:lang="ja"><text for="L1">Ja 1</text></translation>
                        </translations>
                    </iTunesMetadata>
                </metadata>
                <other:body><other:p other:key="FAKE" itunes:key="FAKE">Ignore</other:p></other:body>
            </head>
            <head>
                <metadata>
                    <ttm:title>Title Three</ttm:title>
                    <ttm:title>Title One</ttm:title>
                </metadata>
            </head>
            <body>
                <div itunes:song-part="Verse">
                    <div>
                        <p begin="1s" end="2s" itunes:key="L1" other:begin="99s">One</p>
                    </div>
                    <div itunes:song-part="PreChorus">
                        <p begin="2s" end="3s" itunes:key="L2">Two</p>
                    </div>
                </div>
            </body>
            <body>
                <div>
                    <p begin="3s" end="4s" itunes:key="L3">Three</p>
                </div>
            </body>
        </tt>
    )";
    auto res = amll_parser::parse_ttml_document(xml);
    CHECK(res.has_value());
    if (!res) {
        return;
    }

    CHECK_EQ(res->metadata.title.size(), std::size_t{3});
    CHECK_STR_EQ(res->metadata.title[0], "Title One");
    CHECK_STR_EQ(res->metadata.title[1], "Title Two");
    CHECK_STR_EQ(res->metadata.title[2], "Title Three");
    CHECK_EQ(res->metadata.songwriters.size(), std::size_t{2});
    CHECK_EQ(res->lines.size(), std::size_t{3});
    CHECK(find_line(*res, "FAKE") == nullptr);

    const auto* l1 = find_line(*res, "L1");
    const auto* l2 = find_line(*res, "L2");
    const auto* l3 = find_line(*res, "L3");
    CHECK(l1 != nullptr && l2 != nullptr && l3 != nullptr);
    if (l1 != nullptr && l2 != nullptr && l3 != nullptr) {
        CHECK(l1->start_time == 1000 && l1->end_time == 2000);
        CHECK(l1->song_part == "Verse" && l1->block_index == 1);
        CHECK_EQ(l1->translations.size(), std::size_t{2});
        CHECK(l2->song_part == "PreChorus" && l2->block_index == 2);
        CHECK(!l3->song_part.has_value() && l3->block_index == 3);
    }

    const std::string legacy_itunes_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:itunes="http://itunes.apple.com/lyric-ttml-extensions"
            xmlns:other="http://example.com/other"
            itunes:timing="Word">
            <body>
                <div itunes:song-part="Chorus">
                    <p begin="1s" end="2s" itunes:key="LEG1" other:key="BAD">Legacy</p>
                </div>
            </body>
        </tt>
    )";
    auto legacy_res = amll_parser::parse_ttml_document(legacy_itunes_xml);
    CHECK(legacy_res.has_value());
    if (legacy_res) {
        CHECK(legacy_res->metadata.timing_mode == amll_parser::TimingMode::Word);
        CHECK_EQ(legacy_res->lines.size(), std::size_t{1});
        CHECK_STR_EQ(legacy_res->lines[0].id, "LEG1");
        CHECK(legacy_res->lines[0].song_part == "Chorus");
    }
}

void test_ruby_tolerance_and_attr_validation() {
    const std::string xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:tts="http://www.w3.org/ns/ttml#styling"
            xmlns:amll="http://www.example.com/ns/amll"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1s" end="3s" itunes:key="L1">
                    <span tts:ruby="container" begin="1s" end="2s">
                        <span tts:ruby="base">漢</span>
                        <span tts:ruby="base">字</span>
                        <span tts:ruby="textContainer">
                            <span tts:ruby="text">かんじ</span>
                        </span>
                    </span>
                    <span tts:ruby="container">
                        <span tts:ruby="base">空</span>
                        <span tts:ruby="text">そら</span>
                    </span>
                </p>
                <p begin="3s" end="4s" itunes:key="L2">
                    <span begin="3.0s" end="3.2s" amll:obscene="1">A</span>
                    <span begin="3.2s" end="3.4s" amll:obscene="false">B</span>
                    <span begin="3.4s" end="3.6s" amll:obscene="0">C</span>
                    <span begin="3.6s" end="3.8s" amll:obscene="maybe" amll:empty-beat="-2">D</span>
                    <span begin="3.8s" end="4.0s" amll:empty-beat="abc">E</span>
                </p>
            </body>
        </tt>
    )";
    auto res = amll_parser::parse_ttml_document(xml);
    CHECK(res.has_value());
    if (!res) {
        return;
    }

    const auto* l1 = find_line(*res, "L1");
    CHECK(l1 != nullptr);
    if (l1 != nullptr) {
        CHECK_EQ(l1->words.size(), std::size_t{2});
        CHECK_STR_EQ(l1->words[0].text, "漢字");
        CHECK_EQ(l1->words[0].start_time, 1000);
        CHECK_EQ(l1->words[0].end_time, 2000);
        CHECK_EQ(l1->words[0].ruby.size(), std::size_t{1});
        CHECK_STR_EQ(l1->words[0].ruby[0].text, "かんじ");
        CHECK_EQ(l1->words[0].ruby[0].start_time, 1000);
        CHECK_EQ(l1->words[0].ruby[0].end_time, 2000);

        CHECK_STR_EQ(l1->words[1].text, "空");
        CHECK_EQ(l1->words[1].start_time, 1000);
        CHECK_EQ(l1->words[1].end_time, 3000);
        CHECK_EQ(l1->words[1].ruby.size(), std::size_t{1});
        CHECK_STR_EQ(l1->words[1].ruby[0].text, "そら");
        CHECK_EQ(l1->words[1].ruby[0].start_time, 1000);
        CHECK_EQ(l1->words[1].ruby[0].end_time, 3000);
    }

    const std::string untimed_ruby_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:tts="http://www.w3.org/ns/ttml#styling"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p itunes:key="UR">
                    <span tts:ruby="container">
                        <span tts:ruby="base">空</span>
                        <span tts:ruby="text">そら</span>
                    </span>
                </p>
            </body>
        </tt>
    )";
    auto untimed_ruby = amll_parser::parse_ttml_document(untimed_ruby_xml);
    CHECK(untimed_ruby.has_value() && untimed_ruby->lines.size() == 1);
    if (untimed_ruby && untimed_ruby->lines.size() == 1) {
        CHECK_EQ(untimed_ruby->lines[0].words.size(), std::size_t{1});
        CHECK_EQ(untimed_ruby->lines[0].words[0].start_time, 0);
        CHECK_EQ(untimed_ruby->lines[0].words[0].end_time, 0);
        CHECK_EQ(untimed_ruby->lines[0].words[0].ruby.size(), std::size_t{1});
        CHECK_EQ(untimed_ruby->lines[0].words[0].ruby[0].start_time, 0);
        CHECK_EQ(untimed_ruby->lines[0].words[0].ruby[0].end_time, 0);
    }

    const auto* l2 = find_line(*res, "L2");
    CHECK(l2 != nullptr);
    if (l2 != nullptr) {
        CHECK_EQ(l2->words.size(), std::size_t{5});
        CHECK(l2->words[0].obscene);
        CHECK(!l2->words[1].obscene);
        CHECK(!l2->words[2].obscene);
        CHECK(!l2->words[3].obscene);
        CHECK(!l2->words[3].empty_beat.has_value());
        CHECK(!l2->words[4].empty_beat.has_value());
    }
    CHECK_EQ(res->diagnostics.size(), std::size_t{3});
    for (const auto& d : res->diagnostics) {
        CHECK(d.code == amll_parser::DiagnosticCode::InvalidAttributeValue);
    }
}

void test_xml_boundaries_and_language_fallback() {
    auto dup_attr = amll_parser::parse_ttml_document(R"(<tt a="1" a="2"><body/></tt>)");
    CHECK(!dup_attr && dup_attr.error().code == amll_parser::ErrorCode::XmlParseError);

    auto dup_ns_attr = amll_parser::parse_ttml_document(
        R"(<tt xmlns:a="urn:x" xmlns:b="urn:x" a:id="1" b:id="2"><body/></tt>)");
    CHECK(!dup_ns_attr && dup_ns_attr.error().code == amll_parser::ErrorCode::XmlParseError);

    auto late_doctype =
        amll_parser::parse_ttml_document(R"(<tt><body/></tt><!DOCTYPE tt [<!ELEMENT tt ANY>]>)");
    CHECK(!late_doctype && late_doctype.error().code == amll_parser::ErrorCode::XmlParseError);

    auto invalid_tag = amll_parser::parse_ttml_document(R"(<1bad><body/></1bad>)");
    CHECK(!invalid_tag && invalid_tag.error().code == amll_parser::ErrorCode::XmlParseError);

    const std::string cr_xml =
        "<tt xmlns=\"http://www.w3.org/ns/ttml\" xmlns:itunes=\"http://music.apple.com/lyric-ttml-internal\">"
        "<body><p begin=\"1s\" end=\"2s\" itunes:key=\"L1\">\r"
        "<span begin=\"1s\" end=\"1.5s\">Hi</span>\r\n"
        "<span begin=\"1.5s\" end=\"2s\">There</span>\r</p></body></tt>";
    auto cr_res = amll_parser::parse_ttml_document(cr_xml);
    CHECK(cr_res.has_value() && cr_res->lines.size() == 1);
    if (cr_res && cr_res->lines.size() == 1) {
        CHECK_EQ(cr_res->lines[0].words.size(), std::size_t{2});
        CHECK(!cr_res->lines[0].words[0].ends_with_space);
        CHECK_STR_EQ(cr_res->lines[0].text, "HiThere");
    }

    const std::string lang_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1s" end="2s" itunes:key="L1">
                    Hello
                    <span ttm:role="x-translation" xml:lang="en">En</span>
                    <span ttm:role="x-roman" xml:lang="ja-Latn">Rom</span>
                </p>
            </body>
        </tt>
    )";
    auto doc = amll_parser::parse_ttml_document(lang_xml);
    CHECK(doc.has_value());
    if (doc) {
        auto hit = amll_parser::to_amll_lyrics(*doc, {.translation_language = "en",
                                                      .romanization_language = "ja-Latn",
                                                      .fallback_to_first_translation = false,
                                                      .fallback_to_first_romanization = false});
        CHECK_STR_EQ(hit.lines[0].translated_lyric, "En");
        CHECK_STR_EQ(hit.lines[0].roman_lyric, "Rom");

        auto miss_fb = amll_parser::to_amll_lyrics(*doc, {.translation_language = "fr",
                                                          .romanization_language = "ko-Latn"});
        CHECK_STR_EQ(miss_fb.lines[0].translated_lyric, "En");
        CHECK_STR_EQ(miss_fb.lines[0].roman_lyric, "Rom");

        auto miss_strict = amll_parser::to_amll_lyrics(*doc, {.translation_language = "fr",
                                                              .romanization_language = "ko-Latn",
                                                              .fallback_to_first_translation = false,
                                                              .fallback_to_first_romanization = false});
        CHECK_STR_EQ(miss_strict.lines[0].translated_lyric, "");
        CHECK_STR_EQ(miss_strict.lines[0].roman_lyric, "");
    }
}

void test_untimed_spill_and_line_breaks() {
    const std::string xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:tts="http://www.w3.org/ns/ttml#styling"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <head>
                <metadata>
                    <iTunesMetadata xmlns="http://music.apple.com/lyric-ttml-internal">
                        <translations>
                            <translation xml:lang="zh-Hans">
                                <text for="K1">第一行<br/>第二行</text>
                                <text for="K2" xml:space="preserve">Line1
Line2</text>
                                <text for="K3">Wrapped
        line</text>
                            </translation>
                        </translations>
                    </iTunesMetadata>
                </metadata>
            </head>
            <body>
                <p begin="1s" end="2s" itunes:key="K1"><span begin="1s" end="1.5s">A</span>BC<span begin="1.6s" end="2s">D</span></p>
                <p begin="1s" end="2s" itunes:key="K2"><span begin="1s" end="1.5s">A</span>, <span begin="1.6s" end="2s">B</span></p>
                <p begin="1s" end="2s" itunes:key="K3">Pre <span begin="1.2s" end="1.8s">Post</span></p>
                <p begin="1s" end="3s" itunes:key="K4"><span begin="1s" end="1.5s">Hello</span><br/><span begin="1.6s" end="2s">World</span><span ttm:role="x-translation" xml:lang="zh-Hans">你好<br/>世界</span><span ttm:role="x-roman" xml:lang="ja-Latn">ni hao<br/>shi jie</span></p>
                <p begin="1s" end="3s" itunes:key="K5"><span tts:ruby="container" begin="1s" end="2s"><span tts:ruby="base">空</span><span tts:ruby="text">そら</span></span>yo</p>
                <p begin="1s" end="3s" itunes:key="K6">Lead <span tts:ruby="container" begin="1.5s" end="2.5s"><span tts:ruby="base">空</span><span tts:ruby="text">そら</span></span></p>
            </body>
        </tt>
    )";
    auto res = amll_parser::parse_ttml_document(xml);
    CHECK(res.has_value());
    if (!res) {
        return;
    }

    auto join_words = [](const std::vector<amll_parser::Syllable>& words) {
        std::string out;
        for (const auto& w : words) {
            out += w.text;
            if (w.ends_with_space) {
                out.push_back(' ');
            }
        }
        return out;
    };

    const auto* k1 = find_line(*res, "K1");
    CHECK(k1 != nullptr);
    if (k1 != nullptr) {
        CHECK_STR_EQ(k1->text, "ABCD");
        CHECK_EQ(k1->words.size(), std::size_t{2});
        CHECK_STR_EQ(k1->words[0].text, "ABC");
        CHECK_STR_EQ(k1->words[1].text, "D");
        CHECK_STR_EQ(join_words(k1->words), k1->text);
        CHECK_EQ(k1->translations.size(), std::size_t{1});
        CHECK_STR_EQ(k1->translations[0].text, "第一行\n第二行");
    }

    const auto* k2 = find_line(*res, "K2");
    CHECK(k2 != nullptr);
    if (k2 != nullptr) {
        CHECK_STR_EQ(k2->text, "A, B");
        CHECK_STR_EQ(join_words(k2->words), "A, B");
        CHECK_EQ(k2->translations.size(), std::size_t{1});
        CHECK_STR_EQ(k2->translations[0].text, "Line1\nLine2");
    }

    const auto* k3 = find_line(*res, "K3");
    CHECK(k3 != nullptr);
    if (k3 != nullptr) {
        CHECK_STR_EQ(k3->text, "Pre Post");
        CHECK_EQ(k3->words.size(), std::size_t{1});
        CHECK_STR_EQ(k3->words[0].text, "Pre Post");
        CHECK_EQ(k3->translations.size(), std::size_t{1});
        CHECK_STR_EQ(k3->translations[0].text, "Wrapped line");
    }

    const auto* k4 = find_line(*res, "K4");
    CHECK(k4 != nullptr);
    if (k4 != nullptr) {
        CHECK_STR_EQ(k4->text, "Hello\nWorld");
        CHECK_STR_EQ(join_words(k4->words), "Hello\nWorld");
        CHECK_EQ(k4->translations.size(), std::size_t{1});
        CHECK_STR_EQ(k4->translations[0].text, "你好\n世界");
        CHECK_EQ(k4->romanizations.size(), std::size_t{1});
        CHECK_STR_EQ(k4->romanizations[0].text, "ni hao\nshi jie");
    }

    const auto* k5 = find_line(*res, "K5");
    CHECK(k5 != nullptr);
    if (k5 != nullptr) {
        CHECK_STR_EQ(k5->text, "空yo");
        CHECK_EQ(k5->words.size(), std::size_t{2});
        CHECK_STR_EQ(k5->words[0].text, "空");
        CHECK_EQ(k5->words[0].ruby.size(), std::size_t{1});
        CHECK_STR_EQ(k5->words[1].text, "yo");
        CHECK_EQ(k5->words[1].start_time, 2000);
        CHECK_EQ(k5->words[1].end_time, 2000);
    }

    const auto* k6 = find_line(*res, "K6");
    CHECK(k6 != nullptr);
    if (k6 != nullptr) {
        CHECK_STR_EQ(k6->text, "Lead 空");
        CHECK_EQ(k6->words.size(), std::size_t{2});
        CHECK_STR_EQ(k6->words[0].text, "Lead");
        CHECK(k6->words[0].ends_with_space);
        CHECK_STR_EQ(k6->words[1].text, "空");
        CHECK_EQ(k6->words[1].ruby.size(), std::size_t{1});
    }
}

void test_background_parens_unwrap() {
    const std::string xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1s" end="2s" itunes:key="BG1"><span ttm:role="x-bg">Hello (world)</span></p>
                <p begin="1s" end="2s" itunes:key="BG2"><span ttm:role="x-bg">(hello)</span></p>
                <p begin="1s" end="2s" itunes:key="BG3"><span ttm:role="x-bg">（和声）</span></p>
                <p begin="1s" end="2s" itunes:key="BG4"><span ttm:role="x-bg">((nested))</span></p>
                <p begin="1s" end="2s" itunes:key="BG5"><span ttm:role="x-bg">(a) (b)</span></p>
                <p begin="1s" end="2s" itunes:key="BG6"><span ttm:role="x-bg">(<span begin="1s" end="1.5s">It</span> <span begin="1.5s" end="2s">was</span>)</span></p>
                <p begin="1s" end="2s" itunes:key="BG7"><span ttm:role="x-bg"><span begin="1s" end="1.5s">Hello</span> <span begin="1.5s" end="2s">(world)</span></span></p>
            </body>
        </tt>
    )";
    auto res = amll_parser::parse_ttml_document(xml);
    CHECK(res.has_value());
    if (!res) {
        return;
    }

    CHECK_STR_EQ(find_line(*res, "BG1")->background_vocal->text, "Hello (world)");
    CHECK_STR_EQ(find_line(*res, "BG2")->background_vocal->text, "hello");
    CHECK_STR_EQ(find_line(*res, "BG3")->background_vocal->text, "和声");
    CHECK_STR_EQ(find_line(*res, "BG4")->background_vocal->text, "(nested)");
    CHECK_STR_EQ(find_line(*res, "BG5")->background_vocal->text, "(a) (b)");

    const auto* bg6 = find_line(*res, "BG6");
    CHECK(bg6 != nullptr && bg6->background_vocal.has_value());
    if (bg6 != nullptr && bg6->background_vocal.has_value()) {
        CHECK_STR_EQ(bg6->background_vocal->text, "It was");
        CHECK_EQ(bg6->background_vocal->words.size(), std::size_t{2});
        CHECK_STR_EQ(bg6->background_vocal->words[0].text, "It");
        CHECK_STR_EQ(bg6->background_vocal->words[1].text, "was");
    }

    const auto* bg7 = find_line(*res, "BG7");
    CHECK(bg7 != nullptr && bg7->background_vocal.has_value());
    if (bg7 != nullptr && bg7->background_vocal.has_value()) {
        CHECK_STR_EQ(bg7->background_vocal->text, "Hello (world)");
        CHECK_EQ(bg7->background_vocal->words.size(), std::size_t{2});
        CHECK_STR_EQ(bg7->background_vocal->words[0].text, "Hello");
        CHECK_STR_EQ(bg7->background_vocal->words[1].text, "(world)");
    }
}

void test_xml_entities_compatibility() {
    const std::string xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1s" end="2s" itunes:key="E1">A&nbsp;B</p>
                <p begin="1s" end="2s" itunes:key="E2">&copy; &mdash; &hellip;</p>
                <p begin="1s" end="2s" itunes:key="E3">A &custom_ent; B</p>
            </body>
        </tt>
    )";
    auto res = amll_parser::parse_ttml_document(xml);
    CHECK(res.has_value());
    if (res) {
        CHECK_STR_EQ(find_line(*res, "E1")->text, "A B");
        CHECK_STR_EQ(find_line(*res, "E2")->text, "\xC2\xA9 \xE2\x80\x94 \xE2\x80\xA6");
        CHECK_STR_EQ(find_line(*res, "E3")->text, "A &custom_ent; B");
    }

    auto bad_num = amll_parser::parse_ttml_document(R"(<tt><body><p>&#xZZ;</p></body></tt>)");
    CHECK(!bad_num && bad_num.error().code == amll_parser::ErrorCode::XmlParseError);

    auto empty_ent = amll_parser::parse_ttml_document(R"(<tt><body><p>&;</p></body></tt>)");
    CHECK(!empty_ent && empty_ent.error().code == amll_parser::ErrorCode::XmlParseError);
}

void test_duet_undeclared_agents() {
    const std::string v2_first_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1s" end="2s" itunes:key="L1" ttm:agent="v2">Second first</p>
                <p begin="2s" end="3s" itunes:key="L2" ttm:agent="v1">First flips</p>
                <p begin="3s" end="4s" itunes:key="L3" ttm:agent="v2">Second back</p>
            </body>
        </tt>
    )";
    auto v2_res = amll_parser::parse_ttml(v2_first_xml);
    CHECK(v2_res.has_value() && v2_res->lines.size() == 3);
    if (v2_res && v2_res->lines.size() == 3) {
        CHECK(v2_res->lines[0].is_duet);
        CHECK(!v2_res->lines[1].is_duet);
        CHECK(v2_res->lines[2].is_duet);
    }

    const std::string v1_first_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1s" end="2s" itunes:key="L1" ttm:agent="v1">First</p>
                <p begin="2s" end="3s" itunes:key="L2" ttm:agent="v2">Second</p>
            </body>
        </tt>
    )";
    auto v1_res = amll_parser::parse_ttml(v1_first_xml);
    CHECK(v1_res.has_value() && v1_res->lines.size() == 2);
    if (v1_res && v1_res->lines.size() == 2) {
        CHECK(!v1_res->lines[0].is_duet);
        CHECK(v1_res->lines[1].is_duet);
    }
}

void test_timing_inheritance_and_explicit_bounds() {
    const std::string xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:tts="http://www.w3.org/ns/ttml#styling"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="0s" end="10s" itunes:key="T1"><span begin="5s" end="8s">Hi</span></p>
                <p begin="10s" end="20s" itunes:key="T2"><span begin="5s" end="8s">Hi</span></p>
                <p end="10s" itunes:key="T3"><span begin="5s" end="8s">Hi</span></p>
                <p begin="2s" itunes:key="T4"><span begin="5s" end="8s">Hi</span></p>
                <p begin="10s" end="20s" itunes:key="T5"><span ttm:role="x-bg">(oh)</span></p>
                <p begin="10s" end="20s" itunes:key="T6">
                    <span tts:ruby="container">
                        <span tts:ruby="base">漢字</span>
                        <span tts:ruby="textContainer"><span tts:ruby="text">かんじ</span></span>
                    </span>
                </p>
                <p begin="1s" end="10s" itunes:key="T7">
                    <span tts:ruby="container" begin="1s" end="5s">
                        <span tts:ruby="base" begin="2s" end="3s">空</span>
                        <span tts:ruby="textContainer"><span tts:ruby="text">そら</span></span>
                    </span>
                </p>
            </body>
        </tt>
    )";
    auto res = amll_parser::parse_ttml_document(xml);
    CHECK(res.has_value());
    if (!res) {
        return;
    }

    const auto* t1 = find_line(*res, "T1");
    CHECK(t1 != nullptr && t1->start_time == 0 && t1->end_time == 10000);

    const auto* t2 = find_line(*res, "T2");
    CHECK(t2 != nullptr && t2->start_time == 10000 && t2->end_time == 20000);

    const auto* t3 = find_line(*res, "T3");
    CHECK(t3 != nullptr && t3->start_time == 5000 && t3->end_time == 10000);

    const auto* t4 = find_line(*res, "T4");
    CHECK(t4 != nullptr && t4->start_time == 2000 && t4->end_time == 8000);

    const auto* t5 = find_line(*res, "T5");
    CHECK(t5 != nullptr && t5->background_vocal.has_value());
    if (t5 != nullptr && t5->background_vocal.has_value()) {
        CHECK_EQ(t5->background_vocal->start_time, 10000);
        CHECK_EQ(t5->background_vocal->end_time, 20000);
        CHECK_STR_EQ(t5->background_vocal->text, "oh");
    }

    const auto* t6 = find_line(*res, "T6");
    CHECK(t6 != nullptr && t6->words.size() == 1);
    if (t6 != nullptr && t6->words.size() == 1) {
        CHECK_EQ(t6->words[0].start_time, 10000);
        CHECK_EQ(t6->words[0].end_time, 20000);
        CHECK_EQ(t6->words[0].ruby.size(), std::size_t{1});
        CHECK_EQ(t6->words[0].ruby[0].start_time, 10000);
        CHECK_EQ(t6->words[0].ruby[0].end_time, 20000);
    }

    const auto* t7 = find_line(*res, "T7");
    CHECK(t7 != nullptr && t7->words.size() == 1);
    if (t7 != nullptr && t7->words.size() == 1) {
        CHECK_EQ(t7->words[0].start_time, 2000);
        CHECK_EQ(t7->words[0].end_time, 3000);
        CHECK_EQ(t7->words[0].ruby.size(), std::size_t{1});
        CHECK_EQ(t7->words[0].ruby[0].start_time, 2000);
        CHECK_EQ(t7->words[0].ruby[0].end_time, 3000);
    }
}

void test_ruby_base_container_nested_timing_and_bg() {
    const std::string xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:tts="http://www.w3.org/ns/ttml#styling"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1s" end="5s" itunes:key="R1">
                    <span tts:ruby="container">
                        <span tts:ruby="baseContainer">
                            <span tts:ruby="base"><span begin="1.1s" end="1.4s">漢</span></span>
                            <span tts:ruby="base"><span begin="1.4s" end="1.8s">字</span></span>
                        </span>
                        <span tts:ruby="textContainer">
                            <span tts:ruby="text">
                                <span begin="1.1s" end="1.3s">か</span>
                                <span begin="1.3s" end="1.5s">ん</span>
                                <span begin="1.5s" end="1.8s">じ</span>
                            </span>
                        </span>
                    </span>
                    <span tts:ruby="container">
                        <span tts:ruby="base">空</span>
                        <span tts:ruby="text">
                            <span begin="2.0s" end="2.4s">そ</span>
                            <span begin="2.4s" end="2.8s">ら</span>
                        </span>
                    </span>
                    <span ttm:role="x-bg" begin="3.0s" end="4.2s">
                        <span tts:ruby="container">
                            <span tts:ruby="base">夢</span>
                            <span tts:ruby="textContainer">
                                <span tts:ruby="text" begin="3.1s" end="3.5s">ゆ</span>
                                <span tts:ruby="text" begin="3.5s" end="3.9s">め</span>
                            </span>
                        </span>
                    </span>
                </p>
            </body>
        </tt>
    )";
    auto res = amll_parser::parse_ttml_document(xml);
    CHECK(res.has_value());
    if (!res) {
        return;
    }
    const auto* r1 = find_line(*res, "R1");
    CHECK(r1 != nullptr);
    if (r1 == nullptr) {
        return;
    }
    CHECK_EQ(r1->words.size(), std::size_t{2});
    if (r1->words.size() == 2) {
        CHECK_STR_EQ(r1->words[0].text, "漢字");
        CHECK_EQ(r1->words[0].start_time, 1100);
        CHECK_EQ(r1->words[0].end_time, 1800);
        CHECK_EQ(r1->words[0].ruby.size(), std::size_t{3});
        if (r1->words[0].ruby.size() == 3) {
            CHECK_STR_EQ(r1->words[0].ruby[0].text, "か");
            CHECK_EQ(r1->words[0].ruby[0].start_time, 1100);
            CHECK_EQ(r1->words[0].ruby[0].end_time, 1300);
            CHECK_STR_EQ(r1->words[0].ruby[1].text, "ん");
            CHECK_EQ(r1->words[0].ruby[1].start_time, 1300);
            CHECK_EQ(r1->words[0].ruby[1].end_time, 1500);
            CHECK_STR_EQ(r1->words[0].ruby[2].text, "じ");
            CHECK_EQ(r1->words[0].ruby[2].start_time, 1500);
            CHECK_EQ(r1->words[0].ruby[2].end_time, 1800);
        }

        CHECK_STR_EQ(r1->words[1].text, "空");
        CHECK_EQ(r1->words[1].start_time, 2000);
        CHECK_EQ(r1->words[1].end_time, 2800);
        CHECK_EQ(r1->words[1].ruby.size(), std::size_t{2});
        if (r1->words[1].ruby.size() == 2) {
            CHECK_STR_EQ(r1->words[1].ruby[0].text, "そ");
            CHECK_EQ(r1->words[1].ruby[0].start_time, 2000);
            CHECK_EQ(r1->words[1].ruby[0].end_time, 2400);
            CHECK_STR_EQ(r1->words[1].ruby[1].text, "ら");
            CHECK_EQ(r1->words[1].ruby[1].start_time, 2400);
            CHECK_EQ(r1->words[1].ruby[1].end_time, 2800);
        }
    }
    CHECK_EQ(r1->background_vocals.size(), std::size_t{1});
    if (r1->background_vocals.size() == 1) {
        const auto& bg = r1->background_vocals[0];
        CHECK_EQ(bg.words.size(), std::size_t{1});
        if (bg.words.size() == 1) {
            CHECK_STR_EQ(bg.words[0].text, "夢");
            CHECK_EQ(bg.words[0].start_time, 3100);
            CHECK_EQ(bg.words[0].end_time, 3900);
            CHECK_EQ(bg.words[0].ruby.size(), std::size_t{2});
            if (bg.words[0].ruby.size() == 2) {
                CHECK_STR_EQ(bg.words[0].ruby[0].text, "ゆ");
                CHECK_EQ(bg.words[0].ruby[0].start_time, 3100);
                CHECK_EQ(bg.words[0].ruby[0].end_time, 3500);
                CHECK_STR_EQ(bg.words[0].ruby[1].text, "め");
                CHECK_EQ(bg.words[0].ruby[1].start_time, 3500);
                CHECK_EQ(bg.words[0].ruby[1].end_time, 3900);
            }
        }
    }
}

void test_ruby_edge_cases_multiline_nested_and_errors() {
    const std::string xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata"
            xmlns:tts="http://www.w3.org/ns/ttml#styling"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1s" end="10s" itunes:key="M1">
                    <span tts:ruby="container">
                        <span tts:ruby="baseContainer">
                            <span tts:ruby="base">
                                <span begin="1.1s" end="1.4s">漢</span>
                            </span>
                            <span tts:ruby="base">
                                <span begin="1.4s" end="1.8s">字</span>
                            </span>
                        </span>
                        <span tts:ruby="textContainer">
                            <span tts:ruby="text" begin="1.1s" end="1.8s">
                                <span begin="1.1s" end="1.3s">か</span>
                                <span begin="1.3s" end="1.5s">ん</span>
                                <span begin="1.5s" end="1.8s">じ</span>
                            </span>
                        </span>
                    </span>
                </p>
                <p begin="1s" end="10s" itunes:key="M2">
                    <span tts:ruby="container">
                        <span tts:ruby="base"><span><span begin="2.0s" end="2.5s">空</span></span></span>
                        <span tts:ruby="text">
                            <span>
                                <span begin="2.0s" end="2.2s">そ</span>
                                <span begin="2.2s" end="2.5s">ら</span>
                            </span>
                        </span>
                    </span>
                </p>
                <p begin="1s" end="10s" itunes:key="M3">
                    <span tts:ruby="container">
                        <span tts:ruby="base">風</span>
                        <span tts:ruby="text"><span begin="3.0s" end="3.4s">か</span>ぜ</span>
                    </span>
                    <span tts:ruby="container">
                        <span tts:ruby="base">海</span>
                        <span tts:ruby="text" begin="4.0s" end="4.8s"><span begin="4.0s" end="4.4s">う</span>み</span>
                    </span>
                </p>
                <p begin="1s" end="10s" itunes:key="M4">
                    <span tts:ruby="container">
                        <span tts:ruby="baseContainer" begin="5.0s" end="5.6s">
                            <span tts:ruby="base">星</span>
                        </span>
                        <span tts:ruby="textContainer" begin="5.1s" end="5.5s">
                            <span tts:ruby="text">ほし</span>
                        </span>
                    </span>
                </p>
                <p begin="1s" end="10s" itunes:key="M5">
                    <span ttm:role="x-bg" begin="6.0s" end="7.0s">(<span tts:ruby="container">
                        <span tts:ruby="base" begin="6.1s" end="6.8s">夢</span>
                        <span tts:ruby="text"><span begin="6.1s" end="6.4s">ゆ</span><span begin="6.4s" end="6.8s">め</span></span>
                    </span>)</span>
                </p>
            </body>
        </tt>
    )";
    auto res = amll_parser::parse_ttml_document(xml);
    CHECK(res.has_value());
    if (!res) {
        return;
    }

    const auto* m1 = find_line(*res, "M1");
    CHECK(m1 != nullptr && m1->words.size() == 1);
    if (m1 != nullptr && m1->words.size() == 1) {
        CHECK_STR_EQ(m1->text, "漢字");
        CHECK_STR_EQ(m1->words[0].text, "漢字");
        CHECK_EQ(m1->words[0].start_time, 1100);
        CHECK_EQ(m1->words[0].end_time, 1800);
        CHECK_EQ(m1->words[0].ruby.size(), std::size_t{3});
        if (m1->words[0].ruby.size() == 3) {
            CHECK_STR_EQ(m1->words[0].ruby[0].text, "か");
            CHECK_EQ(m1->words[0].ruby[0].start_time, 1100);
            CHECK_EQ(m1->words[0].ruby[0].end_time, 1300);
            CHECK_STR_EQ(m1->words[0].ruby[1].text, "ん");
            CHECK_EQ(m1->words[0].ruby[1].start_time, 1300);
            CHECK_EQ(m1->words[0].ruby[1].end_time, 1500);
            CHECK_STR_EQ(m1->words[0].ruby[2].text, "じ");
            CHECK_EQ(m1->words[0].ruby[2].start_time, 1500);
            CHECK_EQ(m1->words[0].ruby[2].end_time, 1800);
        }
    }

    const auto* m2 = find_line(*res, "M2");
    CHECK(m2 != nullptr && m2->words.size() == 1);
    if (m2 != nullptr && m2->words.size() == 1) {
        CHECK_STR_EQ(m2->words[0].text, "空");
        CHECK_EQ(m2->words[0].start_time, 2000);
        CHECK_EQ(m2->words[0].end_time, 2500);
        CHECK_EQ(m2->words[0].ruby.size(), std::size_t{2});
        if (m2->words[0].ruby.size() == 2) {
            CHECK_STR_EQ(m2->words[0].ruby[0].text, "そ");
            CHECK_EQ(m2->words[0].ruby[0].start_time, 2000);
            CHECK_EQ(m2->words[0].ruby[0].end_time, 2200);
            CHECK_STR_EQ(m2->words[0].ruby[1].text, "ら");
            CHECK_EQ(m2->words[0].ruby[1].start_time, 2200);
            CHECK_EQ(m2->words[0].ruby[1].end_time, 2500);
        }
    }

    const auto* m3 = find_line(*res, "M3");
    CHECK(m3 != nullptr && m3->words.size() == 2);
    if (m3 != nullptr && m3->words.size() == 2) {
        CHECK_EQ(m3->words[0].start_time, 3000);
        CHECK_EQ(m3->words[0].end_time, 3400);
        CHECK_EQ(m3->words[0].ruby.size(), std::size_t{2});
        if (m3->words[0].ruby.size() == 2) {
            CHECK_STR_EQ(m3->words[0].ruby[0].text, "か");
            CHECK_EQ(m3->words[0].ruby[0].start_time, 3000);
            CHECK_EQ(m3->words[0].ruby[0].end_time, 3400);
            CHECK_STR_EQ(m3->words[0].ruby[1].text, "ぜ");
            CHECK_EQ(m3->words[0].ruby[1].start_time, 3000);
            CHECK_EQ(m3->words[0].ruby[1].end_time, 3400);
        }
        CHECK_EQ(m3->words[1].start_time, 4000);
        CHECK_EQ(m3->words[1].end_time, 4800);
        CHECK_EQ(m3->words[1].ruby.size(), std::size_t{2});
        if (m3->words[1].ruby.size() == 2) {
            CHECK_STR_EQ(m3->words[1].ruby[0].text, "う");
            CHECK_EQ(m3->words[1].ruby[0].start_time, 4000);
            CHECK_EQ(m3->words[1].ruby[0].end_time, 4400);
            CHECK_STR_EQ(m3->words[1].ruby[1].text, "み");
            CHECK_EQ(m3->words[1].ruby[1].start_time, 4000);
            CHECK_EQ(m3->words[1].ruby[1].end_time, 4800);
        }
    }

    const auto* m4 = find_line(*res, "M4");
    CHECK(m4 != nullptr && m4->words.size() == 1);
    if (m4 != nullptr && m4->words.size() == 1) {
        CHECK_STR_EQ(m4->words[0].text, "星");
        CHECK_EQ(m4->words[0].start_time, 5000);
        CHECK_EQ(m4->words[0].end_time, 5600);
        CHECK_EQ(m4->words[0].ruby.size(), std::size_t{1});
        if (m4->words[0].ruby.size() == 1) {
            CHECK_STR_EQ(m4->words[0].ruby[0].text, "ほし");
            CHECK_EQ(m4->words[0].ruby[0].start_time, 5100);
            CHECK_EQ(m4->words[0].ruby[0].end_time, 5500);
        }
    }

    const auto* m5 = find_line(*res, "M5");
    CHECK(m5 != nullptr && m5->background_vocals.size() == 1);
    if (m5 != nullptr && m5->background_vocals.size() == 1) {
        const auto& bg = m5->background_vocals[0];
        CHECK_STR_EQ(bg.text, "夢");
        CHECK_EQ(bg.words.size(), std::size_t{1});
        if (bg.words.size() == 1) {
            CHECK_STR_EQ(bg.words[0].text, "夢");
            CHECK_EQ(bg.words[0].ruby.size(), std::size_t{2});
            if (bg.words[0].ruby.size() == 2) {
                CHECK_STR_EQ(bg.words[0].ruby[0].text, "ゆ");
                CHECK_EQ(bg.words[0].ruby[0].start_time, 6100);
                CHECK_EQ(bg.words[0].ruby[0].end_time, 6400);
                CHECK_STR_EQ(bg.words[0].ruby[1].text, "め");
                CHECK_EQ(bg.words[0].ruby[1].start_time, 6400);
                CHECK_EQ(bg.words[0].ruby[1].end_time, 6800);
            }
        }
    }

    const std::string bad_time_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:tts="http://www.w3.org/ns/ttml#styling"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1s" end="5s" itunes:key="BT">
                    <span tts:ruby="container">
                        <span tts:ruby="baseContainer">
                            <span tts:ruby="base"><span begin="bad" end="worse">漢</span></span>
                            <span tts:ruby="base"><span begin="1.4s" end="1.8s">字</span></span>
                        </span>
                        <span tts:ruby="text">
                            <span begin="1.4s" end="1.6s">かん</span>
                            <span begin="nope" end="1.8s">じ</span>
                        </span>
                    </span>
                </p>
            </body>
        </tt>
    )";
    auto lenient = amll_parser::parse_ttml_document(bad_time_xml);
    CHECK(lenient.has_value());
    if (lenient) {
        CHECK_EQ(lenient->diagnostics.size(), std::size_t{3});
        for (const auto& d : lenient->diagnostics) {
            CHECK(d.code == amll_parser::DiagnosticCode::InvalidTime);
        }
        const auto* bt = find_line(*lenient, "BT");
        CHECK(bt != nullptr && bt->words.size() == 1);
        if (bt != nullptr && bt->words.size() == 1) {
            CHECK_EQ(bt->words[0].start_time, 1400);
            CHECK_EQ(bt->words[0].end_time, 1800);
            CHECK_EQ(bt->words[0].ruby.size(), std::size_t{2});
            if (bt->words[0].ruby.size() == 2) {
                CHECK_EQ(bt->words[0].ruby[0].start_time, 1400);
                CHECK_EQ(bt->words[0].ruby[0].end_time, 1600);
                CHECK_EQ(bt->words[0].ruby[1].start_time, 1400);
                CHECK_EQ(bt->words[0].ruby[1].end_time, 1800);
            }
        }
    }

    auto strict = amll_parser::parse_ttml_document(bad_time_xml, {.strict_time_parsing = true});
    CHECK(!strict && strict.error().code == amll_parser::ErrorCode::TimeParseError);

    const std::string nested_bad_base_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:tts="http://www.w3.org/ns/ttml#styling"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1s" end="5s" itunes:key="NB">
                    <span tts:ruby="container">
                        <span tts:ruby="base"><span begin="bad" end="worse"><span begin="1.2s" end="1.6s">漢</span></span></span>
                        <span tts:ruby="text">かん</span>
                    </span>
                </p>
            </body>
        </tt>
    )";
    auto nb_lenient = amll_parser::parse_ttml_document(nested_bad_base_xml);
    CHECK(nb_lenient.has_value());
    if (nb_lenient) {
        CHECK_EQ(nb_lenient->diagnostics.size(), std::size_t{2});
        for (const auto& d : nb_lenient->diagnostics) {
            CHECK(d.code == amll_parser::DiagnosticCode::InvalidTime);
        }
        const auto* nb = find_line(*nb_lenient, "NB");
        CHECK(nb != nullptr && nb->words.size() == 1);
        if (nb != nullptr && nb->words.size() == 1) {
            CHECK_EQ(nb->words[0].start_time, 1200);
            CHECK_EQ(nb->words[0].end_time, 1600);
            CHECK_EQ(nb->words[0].ruby.size(), std::size_t{1});
            if (nb->words[0].ruby.size() == 1) {
                CHECK_STR_EQ(nb->words[0].ruby[0].text, "かん");
                CHECK_EQ(nb->words[0].ruby[0].start_time, 1200);
                CHECK_EQ(nb->words[0].ruby[0].end_time, 1600);
            }
        }
    }
    auto nb_strict =
        amll_parser::parse_ttml_document(nested_bad_base_xml, {.strict_time_parsing = true});
    CHECK(!nb_strict && nb_strict.error().code == amll_parser::ErrorCode::TimeParseError);

    const std::string invalid_only_ruby_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:tts="http://www.w3.org/ns/ttml#styling"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <body>
                <p begin="1s" end="5s" itunes:key="IR">
                    <span tts:ruby="container" begin="2.0s" end="2.8s">
                        <span tts:ruby="base">字</span>
                        <span tts:ruby="text">前<span begin="nope" end="1.8s">中</span>後</span>
                    </span>
                </p>
            </body>
        </tt>
    )";
    auto ir_lenient = amll_parser::parse_ttml_document(invalid_only_ruby_xml);
    CHECK(ir_lenient.has_value());
    if (ir_lenient) {
        CHECK_EQ(ir_lenient->diagnostics.size(), std::size_t{1});
        for (const auto& d : ir_lenient->diagnostics) {
            CHECK(d.code == amll_parser::DiagnosticCode::InvalidTime);
        }
        const auto* ir = find_line(*ir_lenient, "IR");
        CHECK(ir != nullptr && ir->words.size() == 1);
        if (ir != nullptr && ir->words.size() == 1) {
            CHECK_EQ(ir->words[0].start_time, 2000);
            CHECK_EQ(ir->words[0].end_time, 2800);
            CHECK_EQ(ir->words[0].ruby.size(), std::size_t{1});
            if (ir->words[0].ruby.size() == 1) {
                CHECK_STR_EQ(ir->words[0].ruby[0].text, "前中後");
                CHECK_EQ(ir->words[0].ruby[0].start_time, 2000);
                CHECK_EQ(ir->words[0].ruby[0].end_time, 2800);
            }
        }
    }
    auto ir_strict =
        amll_parser::parse_ttml_document(invalid_only_ruby_xml, {.strict_time_parsing = true});
    CHECK(!ir_strict && ir_strict.error().code == amll_parser::ErrorCode::TimeParseError);
}

void test_amll_meta_undeclared_prefix_compat() {
    const std::string undeclared_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal"
            xmlns:ttm="http://www.w3.org/ns/ttml#metadata">
            <head>
                <metadata>
                    <amll:meta key="musicName" value="Deep in the Veins"/>
                    <amll:meta key="artists" value="Hebe Tien"/>
                    <amll:meta key="album" value="The Land of Maybe"/>
                    <amll:meta key="isrc" value="TWEW72601009"/>
                    <amll:meta key="ncmMusicId" value="3439441352"/>
                    <amll:meta key="qqMusicId" value="727857081"/>
                    <amll:meta key="spotifyId" value="5U7jVCXTYXlZOeFQCqfJ04"/>
                    <amll:meta key="appleMusicId" value="6812635415"/>
                    <amll:meta key="ttmlAuthorGithub" value="250306205"/>
                    <amll:meta key="ttmlAuthorGithubLogin" value="kid141252010"/>
                    <amll:meta amll:key="Composer" amll:value="Test Composer"/>
                    <meta key="musicName" value="Should Ignore Unprefixed"/>
                    <other:meta key="musicName" value="Should Ignore Other"/>
                </metadata>
            </head>
            <body>
                <div>
                    <p begin="1s" end="2s" itunes:key="L1">Line</p>
                </div>
            </body>
        </tt>
    )";
    auto res = amll_parser::parse_ttml_document(undeclared_xml);
    CHECK(res.has_value());
    if (res) {
        CHECK_EQ(res->metadata.title.size(), std::size_t{1});
        if (!res->metadata.title.empty()) {
            CHECK_STR_EQ(res->metadata.title[0], "Deep in the Veins");
        }
        CHECK_EQ(res->metadata.artist.size(), std::size_t{1});
        if (!res->metadata.artist.empty()) {
            CHECK_STR_EQ(res->metadata.artist[0], "Hebe Tien");
        }
        CHECK_EQ(res->metadata.album.size(), std::size_t{1});
        if (!res->metadata.album.empty()) {
            CHECK_STR_EQ(res->metadata.album[0], "The Land of Maybe");
        }
        CHECK_EQ(res->metadata.isrc.size(), std::size_t{1});
        CHECK_EQ(res->metadata.platform_ids.ncm_music_id.size(), std::size_t{1});
        CHECK_EQ(res->metadata.platform_ids.qq_music_id.size(), std::size_t{1});
        CHECK_EQ(res->metadata.platform_ids.spotify_id.size(), std::size_t{1});
        CHECK_EQ(res->metadata.platform_ids.apple_music_id.size(), std::size_t{1});
        CHECK_EQ(res->metadata.author_ids.size(), std::size_t{1});
        CHECK_EQ(res->metadata.author_names.size(), std::size_t{1});
        CHECK_EQ(res->metadata.raw_properties.size(), std::size_t{1});
        if (!res->metadata.raw_properties.empty()) {
            CHECK_STR_EQ(res->metadata.raw_properties[0].first, "Composer");
            CHECK_EQ(res->metadata.raw_properties[0].second.size(), std::size_t{1});
            if (!res->metadata.raw_properties[0].second.empty()) {
                CHECK_STR_EQ(res->metadata.raw_properties[0].second[0], "Test Composer");
            }
        }
        auto amll = amll_parser::to_amll_lyrics(*res);
        bool found_title = false;
        bool found_ncm = false;
        for (const auto& entry : amll.metadata) {
            if (entry.key == "musicName" && entry.values.size() == 1 &&
                entry.values[0] == "Deep in the Veins") {
                found_title = true;
            }
            if (entry.key == "ncmMusicId" && entry.values.size() == 1 &&
                entry.values[0] == "3439441352") {
                found_ncm = true;
            }
        }
        CHECK(found_title && found_ncm);
    }

    const std::string custom_prefix_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal"
            xmlns:custom="http://www.example.com/ns/amll">
            <head>
                <metadata>
                    <custom:meta key="musicName" value="Custom Prefix Title"/>
                </metadata>
            </head>
            <body>
                <div>
                    <p begin="1s" end="2s" itunes:key="L1">Line</p>
                </div>
            </body>
        </tt>
    )";
    auto custom_res = amll_parser::parse_ttml_document(custom_prefix_xml);
    CHECK(custom_res.has_value());
    if (custom_res) {
        CHECK_EQ(custom_res->metadata.title.size(), std::size_t{1});
        if (!custom_res->metadata.title.empty()) {
            CHECK_STR_EQ(custom_res->metadata.title[0], "Custom Prefix Title");
        }
    }

    const std::string rebound_prefix_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal"
            xmlns:amll="http://example.com/other">
            <head>
                <metadata>
                    <amll:meta key="musicName" value="Wrong Namespace"/>
                </metadata>
            </head>
            <body>
                <div>
                    <p begin="1s" end="2s" itunes:key="L1">Line</p>
                </div>
            </body>
        </tt>
    )";
    auto rebound_res = amll_parser::parse_ttml_document(rebound_prefix_xml);
    CHECK(rebound_res.has_value());
    if (rebound_res) {
        CHECK(rebound_res->metadata.title.empty());
    }

    const std::string attr_conflict_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal"
            xmlns:custom="http://www.example.com/ns/amll"
            xmlns:amll="http://example.com/other">
            <head>
                <metadata>
                    <custom:meta amll:key="wrong" key="musicName" amll:value="wrong" value="Right Title"/>
                </metadata>
            </head>
            <body>
                <div>
                    <p begin="1s" end="2s" itunes:key="L1">Line</p>
                </div>
            </body>
        </tt>
    )";
    auto conflict_res = amll_parser::parse_ttml_document(attr_conflict_xml);
    CHECK(conflict_res.has_value());
    if (conflict_res) {
        CHECK_EQ(conflict_res->metadata.title.size(), std::size_t{1});
        if (!conflict_res->metadata.title.empty()) {
            CHECK_STR_EQ(conflict_res->metadata.title[0], "Right Title");
        }
        CHECK(conflict_res->metadata.raw_properties.empty());
    }

    const std::string other_attr_prefix_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <head>
                <metadata>
                    <amll:meta other:key="wrong" key="musicName" other:value="wrong" value="Clean Title"/>
                </metadata>
            </head>
            <body>
                <div>
                    <p begin="1s" end="2s" other:key="BAD" itunes:key="L1">Line</p>
                </div>
            </body>
        </tt>
    )";
    auto other_attr_res = amll_parser::parse_ttml_document(other_attr_prefix_xml);
    CHECK(other_attr_res.has_value());
    if (other_attr_res) {
        CHECK_EQ(other_attr_res->metadata.title.size(), std::size_t{1});
        if (!other_attr_res->metadata.title.empty()) {
            CHECK_STR_EQ(other_attr_res->metadata.title[0], "Clean Title");
        }
        CHECK_EQ(other_attr_res->lines.size(), std::size_t{1});
        if (!other_attr_res->lines.empty()) {
            CHECK_STR_EQ(other_attr_res->lines[0].id, "L1");
        }
    }

    const std::string undeclared_ttm_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal">
            <head>
                <metadata>
                    <ttm:title>Undeclared TTM Title</ttm:title>
                    <ttm:agent xml:id="v1" ttm:type="person">
                        <ttm:name>Singer</ttm:name>
                    </ttm:agent>
                </metadata>
            </head>
            <body>
                <div>
                    <p begin="1s" end="2s" itunes:key="L1" ttm:agent="v1">
                        Main
                        <span ttm:role="x-bg">(Bg)</span>
                    </p>
                </div>
            </body>
        </tt>
    )";
    auto ttm_res = amll_parser::parse_ttml_document(undeclared_ttm_xml);
    CHECK(ttm_res.has_value());
    if (ttm_res) {
        CHECK_EQ(ttm_res->metadata.title.size(), std::size_t{1});
        if (!ttm_res->metadata.title.empty()) {
            CHECK_STR_EQ(ttm_res->metadata.title[0], "Undeclared TTM Title");
        }
        CHECK_EQ(ttm_res->metadata.agents.size(), std::size_t{1});
        if (auto it = ttm_res->metadata.agents.find("v1"); it != ttm_res->metadata.agents.end()) {
            CHECK(it->second.type == "person");
            CHECK(it->second.name == "Singer");
        }
        CHECK_EQ(ttm_res->lines.size(), std::size_t{1});
        if (!ttm_res->lines.empty()) {
            CHECK(ttm_res->lines[0].agent_id == "v1");
            CHECK_EQ(ttm_res->lines[0].background_vocals.size(), std::size_t{1});
            if (!ttm_res->lines[0].background_vocals.empty()) {
                CHECK_STR_EQ(ttm_res->lines[0].background_vocals[0].text, "Bg");
            }
        }
    }

    const std::string rebound_ttm_xml = R"(
        <tt xmlns="http://www.w3.org/ns/ttml"
            xmlns:itunes="http://music.apple.com/lyric-ttml-internal"
            xmlns:ttm="http://example.com/other">
            <head>
                <metadata>
                    <ttm:title>Wrong TTM Title</ttm:title>
                    <ttm:agent xml:id="v1" ttm:type="person">
                        <ttm:name>Wrong Agent</ttm:name>
                    </ttm:agent>
                </metadata>
            </head>
            <body>
                <div>
                    <p begin="1s" end="2s" itunes:key="L1" ttm:agent="v1">
                        Main
                        <span ttm:role="x-bg">(Not Bg)</span>
                    </p>
                </div>
            </body>
        </tt>
    )";
    auto rebound_ttm_res = amll_parser::parse_ttml_document(rebound_ttm_xml);
    CHECK(rebound_ttm_res.has_value());
    if (rebound_ttm_res) {
        CHECK(rebound_ttm_res->metadata.title.empty());
        CHECK(rebound_ttm_res->metadata.agents.empty());
        CHECK_EQ(rebound_ttm_res->lines.size(), std::size_t{1});
        if (!rebound_ttm_res->lines.empty()) {
            CHECK(!rebound_ttm_res->lines[0].agent_id.has_value());
            CHECK(rebound_ttm_res->lines[0].background_vocals.empty());
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    test_synthetic_full();
    test_synthetic_ruby();
    test_edge_cases();
    test_locale_independence();
    test_time_bounds_and_diagnostics();
    test_nested_spans();
    test_multiple_bg_and_empty_p();
    test_namespaces_multi_containers_nested_divs();
    test_ruby_tolerance_and_attr_validation();
    test_xml_boundaries_and_language_fallback();
    test_untimed_spill_and_line_breaks();
    test_background_parens_unwrap();
    test_xml_entities_compatibility();
    test_duet_undeclared_agents();
    test_timing_inheritance_and_explicit_bounds();
    test_ruby_base_container_nested_timing_and_bg();
    test_ruby_edge_cases_multiline_nested_and_errors();
    test_amll_meta_undeclared_prefix_compat();

    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string_view(argv[i]) == "--upstream-fixtures") {
            test_upstream_fixtures(argv[i + 1]);
            ++i;
        }
    }

    if (g_failures > 0) {
        std::fprintf(stderr, "Total failures: %d\n", g_failures);
        return 1;
    }
    std::printf("All amll_parser tests passed.\n");
    return 0;
}
