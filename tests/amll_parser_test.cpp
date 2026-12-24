#define AMLL_PARSER_IMPLEMENTATION
#include "amll_parser.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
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
        text = amll_parser::detail::trim_both(text);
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

} // namespace

int main(int argc, char** argv) {
    test_synthetic_full();
    test_synthetic_ruby();
    test_edge_cases();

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
