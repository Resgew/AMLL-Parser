# AMLL-Parser 输出格式说明

本文档整理自 `amll_parser.hpp` 的公共数据结构与转换实现，说明两层输出模型（`TtmlResult` 与 `AmllResult`）的全部字段含义、数据来源、边界规则及错误处理方式。

> **通用约定**：所有时间戳单位均为 **毫秒（`int`）**，所有字符串均为 UTF-8 编码。

---

## 1. 两层输出模型总览

| 层级 | 顶层结构 | 生成函数 | 定位与适用场景 |
| --- | --- | --- | --- |
| **文档层** | `TtmlResult` | `parse_ttml_document(xml, ParseOptions)` | 高保真保留原始 TTML 全部语义，适合动态切换译文/音译语言、按段落导航、展示演唱者信息或检查非致命诊断。 |
| **播放层** | `AmllResult` | `to_amll_lyrics(TtmlResult, ToAmllOptions)` 或 `parse_ttml(xml, ToAmllOptions, ParseOptions)` | 面向渲染组件拍平结构、裁定语言、拆出背景人声行、计算对唱左右位并对齐逐字音译，可直接用于播放渲染。 |

**选型建议**：只需直接渲染歌词时使用 `AmllResult`；需要保留全部原始信息或记录告警时先调用 `parse_ttml_document()` 持有 `TtmlResult`，再按需调用 `to_amll_lyrics()`。

---

## 2. 第一层：文档层 `TtmlResult`

### 2.1 顶层结构 `TtmlResult`

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `metadata` | `Metadata` | 歌曲级元数据（来自 `<tt>` 属性与 `<head>`）。 |
| `lines` | `std::vector<LyricLine>` | 按文档顺序排列的主歌词行。完全空白的行（`text`、`words`、`background_vocals` 均为空）会被跳过；当 `ParseOptions::require_line_key == true` 时，缺少 `itunes:key` 的 `<p>` 也会跳过。 |
| `diagnostics` | `std::vector<Diagnostic>` | 非致命诊断记录列表。 |

### 2.2 `Metadata`、`TimingMode`、`Agent` 与 `PlatformIds`

所有字符串列表字段在 `<head>` 解析结束后均会**保持首次出现顺序去重**。

| 字段 | 类型 | 数据来源与规则 |
| --- | --- | --- |
| `language` | `std::optional<std::string>` | 根节点 `<tt xml:lang="...">`。 |
| `timing_mode` | `TimingMode` | 枚举：`Unknown` / `Word` / `Line`。优先取根节点 `itunes:timing`（`"Word"` / `"Line"`）；若缺失或非法，则在正文解析结束后自动推断：任意主行或背景人声的 `words.size() > 1` 判为 `Word`，否则判为 `Line`（正常解析完成后不会停留为 `Unknown`）。 |
| `title` | `std::vector<std::string>` | 合并 `<ttm:title>` 与 `<amll:meta key="musicName"/>`。 |
| `artist` | `std::vector<std::string>` | 来自 `<amll:meta key="artists"/>`。 |
| `album` | `std::vector<std::string>` | 来自 `<amll:meta key="album"/>`。 |
| `isrc` | `std::vector<std::string>` | 来自 `<amll:meta key="isrc"/>`。 |
| `songwriters` | `std::vector<std::string>` | 来自 `<iTunesMetadata><songwriters><songwriter>`。 |
| `author_ids` | `std::vector<std::string>` | 来自 `<amll:meta key="ttmlAuthorGithub"/>`。 |
| `author_names` | `std::vector<std::string>` | 来自 `<amll:meta key="ttmlAuthorGithubLogin"/>`。 |
| `agents` | `std::map<std::string, Agent>` | 以 `xml:id` 为键映射 `<ttm:agent>`（缺少 `xml:id` 的条目会被跳过）。 |
| `platform_ids` | `PlatformIds` | 见下表。 |
| `raw_properties` | `std::vector<std::pair<std::string, std::vector<std::string>>>` | 未归入内置键名的所有 `<amll:meta>`，按 `key` 首次出现顺序保存，同名 `key` 的多个 `value` 聚合并去重。 |

**`Agent` 结构**：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `id` | `std::string` | 来自 `xml:id`。 |
| `name` | `std::optional<std::string>` | 首个非空 `<ttm:name>` 文本。 |
| `type` | `std::optional<std::string>` | 来自 `ttm:type`（如 `"person"`、`"group"`、`"other"`），供 `DuetTracker` 判定对唱使用。 |

**`PlatformIds` 结构**：

| 字段 | 类型 | 对应 `<amll:meta key="...">` |
| --- | --- | --- |
| `ncm_music_id` | `std::vector<std::string>` | `ncmMusicId`（网易云音乐） |
| `qq_music_id` | `std::vector<std::string>` | `qqMusicId`（QQ 音乐） |
| `spotify_id` | `std::vector<std::string>` | `spotifyId`（Spotify） |
| `apple_music_id` | `std::vector<std::string>` | `appleMusicId`（Apple Music） |

### 2.3 `LyricBase` 与 `LyricLine`

`LyricLine` 继承自 `LyricBase`。

**`LyricBase` 字段**：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `text` | `std::string` | 规范化后的行纯文本（两端去空白、连续空白折叠、`<br/>` 转为 `\n`；不包含 `x-bg`、`x-translation`、`x-roman` 内容）。 |
| `start_time` | `int` | 起始时间（ms）。优先取元素自身 `begin`；缺失时取子词与有效背景人声的最小起点；仍无则用父级继承时间（兜底 `0`）。 |
| `end_time` | `int` | 结束时间（ms）。优先取元素自身 `end`；缺失时取子词与有效背景人声的最大终点；仍无则用父级继承时间（兜底 `0`）。 |
| `words` | `std::vector<Syllable>` | 逐字/逐词列表（详见 2.4）。 |
| `is_fallback_word` | `bool` | 当没有逐字 `<span>`，但存在非空文本且具备行级或继承时间时，解析器会自动生成 1 个覆盖整行的兜底 `Syllable`，并将此字段置为 `true`。 |
| `translations` | `std::vector<SubLyricContent>` | 该行全部翻译：行内 `ttm:role="x-translation"` 在前，`<head>` `<iTunesMetadata>` 通过 `for` 匹配到的追加在后。 |
| `romanizations` | `std::vector<SubLyricContent>` | 该行全部音译：行内 `ttm:role="x-roman"` 在前，`<head>` `<transliterations>` 匹配到的追加在后。 |
| `background_vocals` | `std::vector<BackgroundVocal>` | 该行内全部背景人声列表（支持一行多条 `ttm:role="x-bg"`）。 |
| `background_vocal` | `std::optional<BackgroundVocal>` | **旧接口兼容字段**：`background_vocals` 非空时拷贝其首条元素，否则为 `std::nullopt`。 |

**`LyricLine` 独有字段**：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `id` | `std::string` | 来自 `<p itunes:key="...">`，是关联 `<head>` 翻译/音译的主键。当 `require_line_key == false` 且缺失时，自动分配 `"__auto_1"`、`"__auto_2"`…… |
| `agent_id` | `std::optional<std::string>` | 来自 `<p ttm:agent="...">`（如 `"v1"`、`"v2"`）。 |
| `song_part` | `std::optional<std::string>` | 来自所在 `<div>` 的 `itunes:song-part` 或 `itunes:songPart`（如 `"Verse"`、`"Chorus"`），嵌套 `<div>` 时支持向下继承。 |
| `block_index` | `std::optional<int>` | 段落编号（从 `1` 开始递增）。包含直接 `<p>` 或不含子 `<div>` 的 `<div>` 分配新编号；直接位于 `<body>` 下的独立 `<p>` 各自递增。 |

### 2.4 子结构：`Syllable`、`RubyTag`、`SubLyricContent`、`BackgroundVocal`

**`Syllable`（逐字/逐词单元）**：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `text` | `std::string` | 词条正文，已去除首尾空白（**不含词尾空格**）。 |
| `start_time` / `end_time` | `int` | 词条起止时间（ms）。 |
| `ends_with_space` | `bool` | 该词条与下一词条之间是否有空格分隔；行末最后一个词条会被强制置为 `false`。 |
| `ruby` | `std::vector<RubyTag>` | 注音/振假名列表。 |
| `obscene` | `bool` | 来自 `amll:obscene`（支持 `true`/`false`/`1`/`0`，大小写不敏感，可由外层 `<span>` 继承）。 |
| `empty_beat` | `std::optional<int>` | 来自 `amll:empty-beat`（非负整数，可由外层 `<span>` 继承）。 |

**`RubyTag`（注音单元）**：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `text` | `std::string` | 注音文本。 |
| `start_time` / `end_time` | `int` | 注音起止时间（ms）。无独立时间时逐级回退至容器时间（`textContainer` / `text`）或所属 `Syllable` 时间。 |

**`SubLyricContent`（单条翻译或音译）**：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `language` | `std::optional<std::string>` | 来自 `xml:lang`。 |
| `type` | `std::optional<std::string>` | 仅来自 `<head>` `<iTunesMetadata>` 中 `<translation type="...">`（如 `"subtitle"`、`"replacement"`）；音译及行内条目恒为 `std::nullopt`。 |
| `text` | `std::string` | 规范化后的整句文本。 |
| `words` | `std::vector<Syllable>` | 逐字时间轴。仅 `<head>` sidecar 中带真实时间戳的条目会保留（单条 `0..0` 兜底单词会被过滤）；**行内** `x-translation` / `x-roman` 不会保留逐字 `words`（恒为空）。 |

**`BackgroundVocal`（背景人声）**：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `text` | `std::string` | 规范化后的背景人声正文。若整句首尾被真正配对的一对半角 `(...)` 或全角 `（...）` 包裹（通过嵌套深度校验），会自动剥离最外层这一对括号。 |
| `start_time` / `end_time` | `int` | 背景人声起止时间（ms）。 |
| `words` | `std::vector<Syllable>` | 逐字列表（剥离外层括号时同步修正首尾词条文本）。 |
| `is_fallback_word` | `bool` | 是否由行级时间生成兜底单词。 |
| `translations` | `std::vector<SubLyricContent>` | 该背景人声对应的翻译列表（sidecar 中多条背景翻译按索引匹配，越界回退到第 0 条）。 |
| `romanizations` | `std::vector<SubLyricContent>` | 该背景人声对应的音译列表（匹配规则同上）。 |

> 背景人声结构不再递归嵌套 `background_vocals`。

### 2.5 `Diagnostic` 与 `DiagnosticCode`

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `code` | `DiagnosticCode` | `InvalidTime`（非法或溢出时间值回退为 `0`）或 `InvalidAttributeValue`（非法的 `amll:obscene` 或 `amll:empty-beat` 属性值被忽略）。 |
| `message` | `std::string` | 人类可读的错误说明（含原始值与属性名）。 |

---

## 3. 第二层：播放层 `AmllResult`

### 3.1 顶层结构 `AmllResult`

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `lines` | `std::vector<AmllLine>` | 扁平歌词行列表。对每条 `LyricLine`，先输出非空主行（`is_bg = false`），紧随其后将 `background_vocals` 逐条拆成独立 `AmllLine`（`is_bg = true`）。若 `background_vocals` 为空但兼容字段 `background_vocal` 有值且非空，也会按兼容路径输出。 |
| `metadata` | `std::vector<AmllMetadataEntry>` | 按固定顺序拍平的元数据键值对列表。 |

### 3.2 `AmllLine`

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `words` | `std::vector<AmllWord>` | 渲染词条列表。若源 `words` 非空则逐条转换；若源 `words` 为空但 `text` 非空（无时间属性的纯文本行），会自动补 1 条覆盖 `[start_time, end_time]` 的 `AmllWord`。 |
| `translated_lyric` | `std::string` | 按 `ToAmllOptions` 选中的单条译文。`translation_language` 采用**精确字符串相等匹配**；未命中时由 `fallback_to_first_translation` 决定是否回退首条；无可用译文时为空串 `""`。 |
| `roman_lyric` | `std::string` | 按 `ToAmllOptions` 选中的**整行音译**。**互斥规则**：若选中的音译没有逐字 `words`，整句文本填入 `roman_lyric`；若带有逐字 `words`，则执行 `align_romanization()` 将音译写入各词条的 `AmllWord::roman_word`，此时 **`roman_lyric` 保持空串 `""`**。 |
| `is_bg` | `bool` | 是否为背景人声/和声行。 |
| `is_duet` | `bool` | 是否靠右显示（对唱位）。由 `DuetTracker` 按主行顺序计算，同一主行拆分出的背景人声直接继承主行的 `is_duet`。 |
| `start_time` / `end_time` | `int` | 该行起止时间（ms），透传自对应主行或背景人声。 |

> **`DuetTracker` 判定规则**：
> 1. `type == "group"`（合唱）恒为左侧（`false`），且不改变状态机记忆。
> 2. 首个非 `group` 演唱者：若已在 `metadata.agents` 中声明，则 `type == "other"` 为右侧（`true`），否则左侧；若未声明，则 `agent_id != "v1"` 为右侧，否则左侧。
> 3. 后续非 `group` 演唱者：与上一个非 `group` 演唱者相同则保持同侧，不同则左右翻转。

### 3.3 `AmllWordBase` 与 `AmllWord`

`AmllWord` 继承自 `AmllWordBase`。

| 字段 | 所属结构 | 类型 | 说明 |
| --- | --- | --- | --- |
| `start_time` / `end_time` | `AmllWordBase` | `int` | 词条起止时间（ms）。 |
| `word` | `AmllWordBase` | `std::string` | 词条文本。**关键差异**：若原 `Syllable::ends_with_space == true`，此处已把 `" "` 拼入 `word` 末尾，渲染端顺次拼接所有 `word` 即可还原完整句子。 |
| `roman_word` | `AmllWord` | `std::string` | 逐字对齐后的音译文本；未对齐或无逐字音译时为空串 `""`。 |
| `obscene` | `AmllWord` | `bool` | 透传自 `Syllable::obscene`。 |
| `empty_beat` | `AmllWord` | `std::optional<int>` | 透传自 `Syllable::empty_beat`。 |
| `ruby` | `AmllWord` | `std::vector<AmllWordBase>` | 透传自 `Syllable::ruby`（`RubyTag` 转为 `{start_time, end_time, word}`）。 |

> **`align_romanization()` 对齐规则**：单调前向扫描音译词条；优先使用**起点差 ≤ 2 ms 的快速通道**直接匹配，未命中则计算时间区间交并比（IoU），选取最大且 **IoU ≥ 0.1** 的音译词条写入 `roman_word`。

### 3.4 `AmllMetadataEntry`（`{key, values}`）

`key` 为 `std::string`，`values` 为 `std::vector<std::string>`。转换时按以下固定顺序输出**非空**字段（空字段省略）：

| 顺序 | `key` | 来源 |
| --- | --- | --- |
| 1 | `musicName` | `Metadata::title` |
| 2 | `artists` | `Metadata::artist` |
| 3 | `album` | `Metadata::album` |
| 4 | `isrc` | `Metadata::isrc` |
| 5 | `ttmlAuthorGithub` | `Metadata::author_ids` |
| 6 | `ttmlAuthorGithubLogin` | `Metadata::author_names` |
| 7 | `language` | `{*Metadata::language}`（存在时输出） |
| 8 | `timingMode` | `{"Word"}` 或 `{"Line"}`（`Unknown` 时不输出） |
| 9 | `songwriters` | `Metadata::songwriters` |
| 10 | `ncmMusicId` | `Metadata::platform_ids.ncm_music_id` |
| 11 | `qqMusicId` | `Metadata::platform_ids.qq_music_id` |
| 12 | `spotifyId` | `Metadata::platform_ids.spotify_id` |
| 13 | `appleMusicId` | `Metadata::platform_ids.apple_music_id` |
| 14 | 其余自定义键 | `Metadata::raw_properties` 按原顺序追加 |

---

## 4. 两层转换差异与有损裁剪清单

| 维度 | 文档层 `TtmlResult` | 播放层 `AmllResult` |
| --- | --- | --- |
| 词间空格 | `Syllable::text` 不含尾空格，由 `ends_with_space` 标记 | 已直接拼回 `AmllWord::word` 末尾 |
| 背景人声 | 嵌套在主行 `background_vocals`（及兼容字段 `background_vocal`） | 拆为紧随主行的独立 `AmllLine`（`is_bg = true`） |
| 对唱左右位 | 保留原始 `agent_id` 与 `metadata.agents` | 经状态机计算为每行的 `is_duet`（背景行继承主行） |
| 翻译与音译 | 完整保留全部语种与 `type` | 按选项各选中 1 条；逐字音译写入 `roman_word` 且 `roman_lyric` 留空 |
| 元数据 | 结构化 `Metadata` 对象 | 拍平为 `AmllMetadataEntry` 列表（省略空字段） |

**从 `TtmlResult` 转换到 `AmllResult` 会丢弃以下信息**：
- `TtmlResult::diagnostics`（非致命告警）
- `Metadata::agents`（演唱者定义表：`id` / `name` / `type`）
- `LyricLine::id`、`agent_id`、`song_part`、`block_index`、`is_fallback_word`
- `BackgroundVocal::is_fallback_word`
- 未被 `ToAmllOptions` 选中的其他语种翻译与音译
- 翻译条目的 `SubLyricContent::type`（如 `"subtitle"` 与 `"replacement"`）
- 逐字音译对齐前原始的 `SubLyricContent::text` / `words` 与未匹配上的音译词条

---

## 5. 附：`Result<T>`、`Error` 与选项速查

### 5.1 返回值包装 `Result<T>` 与 `ErrorCode`

所有解析入口均不通过 C++ 异常报告解析失败，而是返回 `Result<T>`（底层为 `std::variant<T, Error>`）：
- `has_value()` / `operator bool()`：判断是否成功。
- `value()` / `operator*()` / `operator->()`：访问结果（失败状态下调用会抛出 `std::bad_variant_access`）。
- `error()`：访问 `Error`（含 `code` 与 `message`）。

| `ErrorCode` | 触发条件 |
| --- | --- |
| `Ok` | 无错误。 |
| `InvalidArgument` | 输入 XML 字符串为空。 |
| `XmlParseError` | XML 语法错误（无根节点、多根节点、标签不匹配、属性重复或展开名冲突、非法实体/越界码点、嵌套深度 ≥ 128、未闭合注释/CDATA/DOCTYPE 等）。 |
| `TimeParseError` | 仅当 `ParseOptions::strict_time_parsing == true` 且遇到非法或溢出时间值时触发。 |

> **注意**：一步入口 `parse_ttml()` 返回 `Result<AmllResult>`，不会返回 `TtmlResult::diagnostics`。

### 5.2 `ParseOptions`

| 字段 | 类型 | 默认值 | 说明 |
| --- | --- | --- | --- |
| `require_line_key` | `bool` | `true` | 为 `true` 时忽略缺少 `itunes:key` 的 `<p>`；为 `false` 时自动分配 `__auto_<n>`。 |
| `allow_ms_suffix` | `bool` | `false` | 是否允许 `500ms` 形式的毫秒时间后缀。 |
| `strict_time_parsing` | `bool` | `false` | 为 `false` 时非法/溢出时间回退为 `0` 并写入 `diagnostics`；为 `true` 时直接返回 `TimeParseError`。 |

### 5.3 `ToAmllOptions`

| 字段 | 类型 | 默认值 | 说明 |
| --- | --- | --- | --- |
| `translation_language` | `std::optional<std::string>` | `std::nullopt` | 目标译文语言（精确匹配）；未指定时取首条。 |
| `romanization_language` | `std::optional<std::string>` | `std::nullopt` | 目标音译语言（精确匹配）；未指定时取首条。 |
| `fallback_to_first_translation` | `bool` | `true` | 指定 `translation_language` 未命中时是否回退到首条译文。 |
| `fallback_to_first_romanization` | `bool` | `true` | 指定 `romanization_language` 未命中时是否回退到首条音译。 |
