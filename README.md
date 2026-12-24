# amll-parser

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
|---|---|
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
|---|---|---|
| `require_line_key` | `true` | 为 `true` 时忽略缺少 `itunes:key` 的 `<p>`；为 `false` 时自动分配 `__auto_<n>` |
| `allow_ms_suffix` | `false` | 是否允许 `500ms` 形式的毫秒时间后缀 |
| `strict_time_parsing` | `false` | 为 `false` 时非法/越界时间回退为 `0` 并写入 `TtmlResult::diagnostics`；为 `true` 时直接返回 `ErrorCode::TimeParseError` |

### `ToAmllOptions`

| 字段 | 默认值 | 说明 |
|---|---|---|
| `translation_language` | `std::nullopt` | 指定目标译文语言（精确匹配）；未指定时取首条 |
| `romanization_language` | `std::nullopt` | 指定目标音译语言（精确匹配）；未指定时取首条 |
| `fallback_to_first_translation` | `true` | 指定 `translation_language` 未命中时是否回退到首条译文 |
| `fallback_to_first_romanization` | `true` | 指定 `romanization_language` 未命中时是否回退到首条音译 |

## 解析行为与支持边界

- **时间解析**：纯 ASCII 十进制整数缩放解析，完全不受 `LC_NUMERIC` 影响。支持秒（`1.5s`）、可选毫秒（`500ms`，需 `allow_ms_suffix = true`）以及时钟格式（`HH:MM:SS.fff` / `MM:SS.fff` / `SS.fff`）。结果严格校验在 `[0, INT_MAX]`，拒绝负数、尾随小数点、溢出及默认模式下的 `ms` 后缀；第 4 位小数起按 `>= 5` 四舍五入。
- **命名空间与属性匹配**：
  - 结构标签 `head`、`body`、`div`、`p` 优先匹配 TTML 命名空间（`http://www.w3.org/ns/ttml`），兼容无命名空间文档，拒绝其他无关命名空间的同名元素。
  - iTunes 扩展（`iTunesMetadata`、`songwriters`、`songwriter`、`translations`、`translation`、`transliterations`、`transliteration`、`text` 以及 `timing`、`key`、`song-part`、`songPart` 属性）优先匹配 `http://music.apple.com/lyric-ttml-internal` 与历史命名空间 `http://itunes.apple.com/lyric-ttml-extensions`，元素回退兼容 TTML 与空命名空间，属性回退仅兼容空命名空间，拒绝其他无关命名空间。
  - `get_attr_compat` 按“目标命名空间 → `fallback_name` → 无命名空间 `local_name`”三级匹配，不会误取已绑定到其他无关命名空间的同名属性。
- **多容器与嵌套 `<div>`**：合并多个 `<head>`、`<body>`、`<ttm:title>` 及多个 `<iTunesMetadata>` 下的 `songwriters` / `translations` / `transliterations` 并保序去重；`<ttm:agent>` 取首个非空 `<ttm:name>`。嵌套 `<div>` 递归处理，`song-part` / `songPart` 向下继承且可被内层覆盖；仅包含直接子 `<p>` 或不含子 `<div>` 的叶子 `<div>` 递增 `block_index`。
- **嵌套 `<span>`**：带 `begin`/`end` 的 `<span>` 若包含内嵌带时间 `<span>`、`ttm:role`（`x-bg` / `x-translation` / `x-roman`）或 `tts:ruby="container"`，会递归解析而不是压平为单个词，确保内嵌译文/音译不会混入主词文本。
- **多背景人声与空 `<p>`**：同一 `<p>` 内支持多个 `ttm:role="x-bg"`，全部保存在 `background_vocals` 并在 `to_amll_lyrics` 中全部输出（`background_vocal` 保持指向首条）。`text`、`words` 与 `background_vocals` 均为空的 `<p>` 会被跳过；仅含背景人声的 `<p>` 在 AMLL 输出中只产生背景行。
- **`tts:ruby` 容错**：支持多个 `tts:ruby="base"` 拼接与直接子元素 `tts:ruby="text"`；缺失时间的 `tts:ruby="text"` 不会丢弃，优先回退到容器或父词/base 时间，否则保留为 `0..0`。
- **属性校验**：`amll:obscene` 接受 `"true"`/`"1"`/`"false"`/`"0"`（ASCII 大小写不敏感）；`amll:empty-beat` 仅接受 `[0, INT_MAX]` 非负整数。非法值回退默认值并记录 `DiagnosticCode::InvalidAttributeValue`。
- **XML 1.0 支持子集**：支持 UTF-8 BOM、XML 声明/PI、注释、根元素前的 DOCTYPE（跳过）、CDATA、5 个预定义实体及数字字符引用、命名空间继承、嵌套深度上限 128、基础 QName 校验、重复属性拒绝（含展开后命名空间重复）与字面 `\r\n`/`\r` 换行规范化为 `\n`。不展开自定义实体（无 XXE / 实体爆炸风险）；根元素后出现 `DOCTYPE` 会报错。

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
