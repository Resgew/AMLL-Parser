# AMLL-Parser

零外部依赖的 C++20 单头文件 AMLL-TTML 歌词解析库（MIT License）。

本仓库为 100% AI 生成。

## 集成方式

本库支持两种链接模式：

### 1. STB 风格单实现 TU（默认）

整个可执行文件或库中**只能在一个** `.cpp` 编译单元中定义 `AMLL_PARSER_IMPLEMENTATION`，其余 `.cpp` 直接 `#include "amll_parser.hpp"` 即可：

```cpp
// 在唯一一个实现 TU 中：
#define AMLL_PARSER_IMPLEMENTATION
#include "amll_parser.hpp"
```

在多个 TU 中同时定义 `AMLL_PARSER_IMPLEMENTATION` 会触发重复符号链接错误。

### 2. Header-only 模式

在包含 `amll_parser.hpp` 前定义 `AMLL_PARSER_HEADER_ONLY`，所有公共 API 会声明为 `inline`，可在任意数量的 TU 中安全包含：

```cpp
#define AMLL_PARSER_HEADER_ONLY
#include "amll_parser.hpp"
```

## 快速上手

```cpp
#define AMLL_PARSER_IMPLEMENTATION
#include "amll_parser.hpp"

auto doc = amll_parser::parse_ttml_document(xml_text);
if (!doc) {
    // doc.error().code / doc.error().message
}

// 检查非致命诊断（如时间解析回退 0、非法的 empty-beat / obscene 值）
for (const auto& diag : doc->diagnostics) {
    // diag.code / diag.message
}

auto amll = amll_parser::to_amll_lyrics(*doc, {
    .translation_language = "zh-Hans",
    .fallback_to_first_translation = true,
});
```

也可以直接调用组合入口 `amll_parser::parse_ttml(xml_text, amll_options, parse_options)`。

## 公共 API 与选项

### 核心函数

| 函数 / 类型 | 说明 |
| --- | --- |
| `parse_ttml_document(xml, ParseOptions)` | 解析 TTML 文档为 `Result<TtmlResult>` |
| `to_amll_lyrics(TtmlResult, ToAmllOptions)` | 将 `TtmlResult` 转换为 `AmllResult`（含对唱判定与逐字音译对齐） |
| `parse_ttml(xml, ToAmllOptions, ParseOptions)` | 前两步的组合入口，返回 `Result<AmllResult>` |
| `DuetTracker::next(Metadata, agent_id)` | Apple Music 对唱左右声道状态机（`group` 恒左不翻转，首个非 `group` 为 `other` 则右，后续异人翻转） |
| `align_romanization(amll_words, roman_words)` | 音译逐词对齐（2 ms 起点容差快速通道 + IoU ≥ 0.1） |

### 返回结构要点

- `ErrorCode`：`Ok`、`InvalidArgument`、`XmlParseError`、`TimeParseError`
- `Diagnostic`：`code`（`InvalidTime` / `InvalidAttributeValue`）与 `message`
- `TtmlResult`：`metadata`、`lines`、`diagnostics`
- `LyricBase` / `LyricLine`：包含起止毫秒时间、`text`、`words`、`is_fallback_word`、`translations`、`romanizations`、`background_vocals`（完整多条背景人声列表）以及 `background_vocal`（兼容旧接口，指向首条背景人声）
- `AmllResult`：`lines`（`AmllLine` 含 `words`、`translated_lyric`、`roman_lyric`、`is_bg`、`is_duet`、起止时间）与 `metadata`

### `ParseOptions`

| 字段 | 默认值 | 说明 |
| --- | --- | --- |
| `require_line_key` | `true` | 为 `true` 时忽略缺少 `itunes:key` 的 `<p>`；为 `false` 时自动分配 `__auto_<n>` |
| `allow_ms_suffix` | `false` | 是否允许 `500ms` 形式的毫秒时间后缀 |
| `strict_time_parsing` | `false` | 为 `false` 时非法/越界时间回退为 `0` 并写入 `TtmlResult::diagnostics`；为 `true` 时直接返回 `ErrorCode::TimeParseError` |

### `ToAmllOptions`

| 字段 | 默认值 | 说明 |
| --- | --- | --- |
| `translation_language` | `std::nullopt` | 指定目标译文语言（精确匹配）；未指定时取首条 |
| `romanization_language` | `std::nullopt` | 指定目标音译语言（精确匹配）；未指定时取首条 |
| `fallback_to_first_translation` | `true` | 指定 `translation_language` 未命中时是否回退到首条译文 |
| `fallback_to_first_romanization` | `true` | 指定 `romanization_language` 未命中时是否回退到首条音译 |

## 构建与测试

```bash
cmake -S . -B build -DAMLL_PARSER_WARNINGS_AS_ERRORS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

### Sanitizer 与模糊测试（GCC / Clang）

```bash
# ASan + UBSan
cmake -S . -B build-san -DCMAKE_BUILD_TYPE=Debug \
    -DAMLL_PARSER_ENABLE_SANITIZERS=ON \
    -DAMLL_PARSER_WARNINGS_AS_ERRORS=ON
cmake --build build-san -j
ctest --test-dir build-san --output-on-failure

# libFuzzer（需要 Clang）
CXX=clang++ cmake -S . -B build-fuzz -DCMAKE_BUILD_TYPE=Debug \
    -DAMLL_PARSER_BUILD_TESTS=OFF \
    -DAMLL_PARSER_BUILD_FUZZER=ON
cmake --build build-fuzz -j
./build-fuzz/amll_parser_fuzz -max_total_time=10
```

## 外部 Upstream Fixture 对拍

仓库内的默认测试仅包含自编合成样本（MIT 协议）。如需对照上游 `amll-dev/applemusic-like-lyrics` 的 4 份真实样本（`complex-test-song.ttml`、`ruby-test-song.ttml`、`apple-music-duet.ttml`、`apple-music-other-duet.ttml`，位于 `packages/ttml/tests/fixtures`，参考提交 `0349d693`）进行对拍，可使用辅助脚本：

```powershell
# 自动稀疏克隆到临时目录并运行后清理（Windows PowerShell）
./scripts/run_upstream_fixtures.ps1

# 或指定已有本地目录
./scripts/run_upstream_fixtures.ps1 -FixturesDir D:\path\to\packages\ttml\tests\fixtures
```

```bash
# Linux / macOS
./scripts/run_upstream_fixtures.sh
# 或指定已有本地目录
./scripts/run_upstream_fixtures.sh /path/to/packages/ttml/tests/fixtures
```

也可直接调用测试可执行文件：

```bash
./build/Release/amll_parser_test --upstream-fixtures /path/to/packages/ttml/tests/fixtures
```
