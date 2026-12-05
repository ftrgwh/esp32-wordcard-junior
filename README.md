# ESP32 Word Card · Junior (ST7735 + 4 keys)

ESP32-C3 + 1.8 寸 ST7735 彩屏 + 三个按键的离线背单词机。

当前功能：

- **单词表**：一页 10 个单词，**左边 5 个、右边 5 个**（只显示英文，顶部标 `当前页范围/总词数`），
  **K1/K2 短按逐词移光标、长按整页翻**（10 词/页，按住连翻），**K4 一次跳 100 页**，K3 进入光标所在词详情
  （单词 + 音标 + 释义），详情里 K1/K2 逐词、长按跳 10 词，进度记忆
- **随机抽查**：二级菜单选 `英-汉` 或 `汉-英`，随机出题，K2 看答案 / 下一题，
  K1 回退上一张（队列 英1-汉1-英2-汉2…，最多保留 10 个词）

主页是菜单框架，以后加功能只需要往菜单表里添一项（见第 6 节）。

```
主页                 单词表（一页 10 词：左5右5）      单词详情
┌────────────┐   ┌──────────────────────────┐   ┌────────────────────┐
│ WORD CARD  │   │ 1-10/40                  │   │      abandon       │
│ ────────── │   │▌abandon    accelerate    │   │  əˈbændən          │
│ ▌单词表    │   │ ability    accompany      │   │ ────────────────── │
│   随机抽查 │   │ absorb     accomplish     │   │ v. 放弃；抛弃；遗弃 │
│            │   │ abstract   accurate       │   │                    │
│            │   │ academic   achieve        │   │                    │
└────────────┘   └──────────────────────────┘   └────────────────────┘
                 短按逐词 / 长按整页               K1/K2 逐词
                 K3 进详情，长按 K3 回主页         K3 回列表
```

## 版本说明

本工程有两个独立仓库，代码完全相同，只有 `data/` 词库和生成的字库不同：

| 版本 | 仓库 | 词条 | 固件大小 |
|---|---|---|---|
| 高中版 | [esp32-wordcard](https://github.com/ftrgwh/esp32-wordcard) | 3743 词 | 824 KB（62%） |
| 初中版 | [esp32-wordcard-junior](https://github.com/ftrgwh/esp32-wordcard-junior) | 1987 词 | 651 KB（49%） |

两版各自独立维护版本号与烧录文件（`v0.1` / `v0.1-junior`）；
想换词库请参考第 4 节，不要在同一份固件里做切换。

## 1. 接线

### 屏幕（ST7735 1.8″ 128×160，红板）

| 模块丝印 | 接到 ESP32-C3 Super Mini | 说明 |
|---|---|---|
| VCC | **3V3** | ⚠️ 只能 3.3V，5V 会烧屏 |
| GND | **G** | 全板只有一个 GND |
| SCL / SCK / CLK | **GPIO4** | SPI 时钟 |
| SDA / MOSI / DIN | **GPIO6** | SPI 数据 |
| CS / SS | **GPIO7** | 片选 |
| DC / A0 / RS | **GPIO5** | 数据/命令 |
| RES / RESET / RST | **GPIO10** | 复位 |
| LED / BL / BLK | **GPIO3**（或 3V3 常亮） | 背光 |

### 按键（模块自带 K1/K2，每个键一根针；K3 外接）

| 按键 | 接到 | 作用 |
|---|---|---|
| K1 | **GPIO20** | 上移 / 上一个词 |
| K2 | **GPIO21** | 下移 / 下一个词 |
| K3 | **GPIO1** | 短按进入，长按返回 |
| K4 | **GPIO2** | 短按后跳 100 页（1000 词），长按前跳 100 页 |
| 公共端 | 模块内部已接 GND（屏的 GND 已连） | — |

- 按键都是 `INPUT_PULLUP`，按下接地，**不需要外接电阻**。
- GPIO2 是启动 strapping 脚：**开机瞬间别按住 K4**，否则会进下载模式。
- **没有多余按键时**：K3 可以直接用板载 **BOOT 键**，把 `src/config.h` 里的
  `KEY_OK` 改成 `9` 即可（GPIO9 = BOOT）。注意开机瞬间别按住它，会进下载模式。
- **板子的 RST / EN 针脚空着**，不要接。
- GPIO2 / GPIO8 / GPIO9 是启动 strapping，别接东西；GPIO18/19 是 USB。
- 按键若是“按下接 VCC”（万用表量：按住时与 VCC 通），把 `KEY_ACTIVE_LOW` 改成 `0`。

## 2. 编译 / 烧录（arduino-cli，本机已装好）

```bash
cd esp32-wordcard
CLI="E:/Arduino/tools/arduino-cli/arduino-cli.exe"

# 1) 词库和字库（改过 data/ 里的东西才需要跑）
python tools/build_wordlist.py
python tools/build_font.py

# 2) 编译（固定 build-path，避免核心库缓存和 USB CDC 选项不匹配）
"$CLI" compile --fqbn "esp32:esp32:nologo_esp32c3_super_mini:CDCOnBoot=cdc" \
    --build-path build/c3cdc --output-dir build/arduino .

# 3) 烧录
"$CLI" upload -p COM3 --fqbn "esp32:esp32:nologo_esp32c3_super_mini:CDCOnBoot=cdc" \
    --input-dir build/arduino .
```

> `CDCOnBoot=cdc` 必带：它让 `Serial` 走芯片原生 USB，否则串口里什么都看不到。

Arduino IDE：打开 `esp32-wordcard-junior.ino`，开发板选 **Nologo ESP32C3 Super Mini**，
`USB CDC On Boot` 选 **Enabled**，端口选板子的 COM 口。
PlatformIO：`pio run -t upload`（`platformio.ini` 已配 `-Isrc`）。

串口 115200：

```
[wc] boot: serial up
[wc] boot: lcd ready
[wc] boot: 40 words, 320 glyphs, idx=0
[wc] boot: home ready (K1/K2 move, K3 enter, K3 long back)
[wc] alive 10.0s screen=0 idx=1/40 missing=0
```

## 3. 操作

| 界面 | K1 短按 | K2 短按 | K3 短按 | K3 长按（≥450ms） |
|---|---|---|---|---|
| 主页 | 光标上移 | 光标下移 | 进入选中项 | — |
| 单词表（10 词/页） | 上移一个词（长按：上一页，连翻） | 下移一个词（长按：下一页，连翻） | 打开光标词详情 | 返回主页 |
| 单词详情 | 上一个词（长按：-10） | 下一个词（长按：+10） | 返回列表 | 返回主页 |

K4（单词表/详情里都可用）：**短按 +100 页（1000 词）**，**长按 −100 页**，到末尾自动绕回。
| 随机抽查·选模式 | 上一项 | 下一项 | 开始抽查 | 返回主页 |
| 随机抽查·答题 | 回退上一张 | 显示答案 / 下一题 | 回到选模式 | 返回主页 |

随机抽查的队列是 `英1 → 汉1 → 英2 → 汉2 …`：题目页只显示单词（英-汉）或中文释义（汉-英），
答案页显示 单词 + 音标 + 释义；音标**只在答案页**出现。历史最多保留 10 个词，超出后丢最旧的。

串口操作（不接按键也能调）：

| 键 | 作用 |
|---|---|
| `u` / `d` | 主页光标上/下 |
| `e` / `b` | 进入 / 返回 |
| `h` | 回主页 |
| `w` | 进单词表 |
| `q` | 进随机抽查的模式选择 |
| `j` / `k` | 后跳 / 前跳 100 页（1000 词） |
| `n` / `p` | 下一页 / 上一页（单词表翻词、抽查下一题/回退） |
| `r` | 重绘 |
| `i` | 打印状态（词数、当前序号、缺字数、剩余内存） |

## 4. 词库

内置**初中 1987 词**（去重后的单字词条，含音标与中文释义）：

| 项目 | 数值 |
|---|---|
| 词条数 | **1987** |
| 词条数据 | 158 KB |
| 子集字库（3050 字形） | 176 KB |
| 固件总大小 | **约 651 KB / 1.31 MB（49%）** |

来源：[KyleBing/english-vocabulary](https://github.com/KyleBing/english-vocabulary)（高中词条 + 释义）、
[LinXueyuanStdio/DictionaryData](https://github.com/LinXueyuanStdio/DictionaryData)（英/美音标）。
原词库里的多词词组（如 `according to`）没有收录，只保留单词；6 个词没匹配到音标。

重新拉取/更新词库：

```bash
python tools/fetch_hs_vocab.py     # 下载两个数据源并生成 data/words.txt（缓存在 build/）
python tools/build_wordlist.py     # 生成 src/word_data.cpp
python tools/build_font.py         # 按新词库字符重新生成字库
```

词库**编进固件**（不用文件系统、不用 uploadfs），一行一个词：

```
word|phonetic|meaning
abandon|əˈbændən|v. 放弃；抛弃；遗弃
```

`#` / `;` 开头的行忽略；音标可留空（`word||释义`）。

### 导入自己的 CSV / 词表

```bash
python tools/import_words.py --input 我的词库.csv
python tools/build_wordlist.py     # 生成 src/word_data.cpp
python tools/build_font.py         # 按新词库的字符重新生成字库
```

`import_words.py` 自动识别表头（`word/单词`、`phonetic/音标`、`meaning/释义/translation`），
也能手动指定列：

```bash
python tools/import_words.py --input cet4.csv --word-col 0 --phon-col 1 --mean-col 3
python tools/import_words.py --input list.txt --no-header --limit 500
```

### ⚠️ 换词库必须重跑字库

汉字是**按词库字符生成的点阵子集**。不重跑 `build_font.py`，生字会显示成红色 `?`。
想一次覆盖所有常用汉字：

```bash
python tools/build_font.py --charset gb2312     # 6971 字形，字库约 485 KB Flash
```

Flash 够不够、能装多少词，见第 4.1 节。

界面文字（`单词机`、`单词表`、`K3 进入`…）在 `data/ui.txt` 里，同样参与字库生成；
加新界面文字时把它写进这个文件再重新生成。

### 4.1 4 MB Flash 能装多少词

词库是**编进固件**的（放 app 分区），所以能装多少取决于 app 分区大小和字库大小。

实测数据（本机）：

| 项目 | 实测 |
|---|---|
| 固件基线（核心 + 代码，不含词库字库） | 约 300 KB |
| 示例词库 40 词 | 2.2 KB（约 55 B/词，释义短） |
| 初中词库 1987 词（当前） | 158 KB（约 80 B/词） |
| 子集字库（3050 字形，当前） | 176 KB |
| GB2312 全字库（6971 字形） | 485 KB |
| 默认分区 app 上限 | 1,310,720 B（1.25 MB） |
| Huge APP 分区 app 上限 | 3 MB |

按**每条 90 B**（英文 + 音标 + 20~30 字中文释义）估算：

| 词库规模 | 词条 | 字库（子集） | 合计 | 默认 1.25 MB | Huge APP 3 MB |
|---|---|---|---|---|---|
| CET-4 4500 词 | ~400 KB | ~140 KB | ~540 KB | ✅ | ✅ |
| 考研 5500 词 | ~500 KB | ~160 KB | ~660 KB | ✅ | ✅ |
| 雅思/托福 8000 词 | ~720 KB | ~200 KB | ~920 KB | ✅（很紧） | ✅ |
| 1 万词 | ~900 KB | ~220 KB | ~1.1 MB | ❌ | ✅ |
| 2 万词 | ~1.8 MB | ~250 KB | ~2.1 MB | ❌ | ✅ |

结论：

- **默认分区（1.25 MB）：子集字库下大约 8000~9000 词**；若改用 GB2312 全字库（485 KB），
  只剩约 500 KB 给词条，**约 5000~5500 词**。
- **要装 1 万词以上**：编译时把分区换成 Huge APP（3 MB app，放弃 OTA）：
  `--fqbn "esp32:esp32:nologo_esp32c3_super_mini:CDCOnBoot=cdc,PartitionScheme=huge_app"`
- 只存英文 + 短释义（不带音标）时约 50 B/词，容量可再涨 60% 左右。
- **RAM 不是瓶颈**：词库索引 4 B/词，2 万词才 80 KB（共 400 KB RAM）。
- 还想更大就上 SPIFFS/SD 卡存词库（默认分区里还有 1.5 MB SPIFFS 没用），但要自己改
  `words.cpp` 的读取路径。

### 看排版（不烧板子）

```bash
python tools/preview_ui.py      # 用生成的字库渲染 build/ui_home.png / ui_card.png
```

## 5. 代码结构

```
esp32-wordcard-junior.ino      Arduino 草图入口（只为让 IDE 认这个文件夹）
src/main.cpp            setup/loop、三个按键的短按/长按、串口命令
src/screens.h/.cpp      屏幕路由 + 主页菜单 + “开发中”占位页
src/card.h/.cpp         单词表：10 行列表、单词详情、快速翻页、进度存 NVS
src/quiz.h/.cpp         随机抽查：英-汉/汉-英、题型队列（≤10 词）、答案页
src/lcd.h/.cpp          ST7735 驱动（自写 SPI，无第三方库）
src/gfx.h/.cpp          UTF-8 点阵排版（换行、居中、截断、缺字标红）
src/words.h/.cpp        词库索引与解析
src/font.h/.cpp         字体表结构与查找
src/font_data.cpp       字库（tools/build_font.py 生成，勿手改）
src/word_data.cpp       词库（tools/build_wordlist.py 生成，勿手改）
src/config.h            引脚、颜色、布局、行为参数
data/words.txt          词库源文件
data/ui.txt             界面文字（参与字库生成）
tools/                  词库导入、字库生成、UI 预览、arduino-cli 配置
```

## 6. 加一个新功能（预留接口）

菜单是一张表，加一项 + 写一个回调就完成入口：

```cpp
void openReview() { /* 画界面，或切到自己的 Screen */ }

const MenuItem kItems[] = {
    {"单词表", openWordList},
    {"复习",   openReview},      // ← 新功能：写好后加这一行
};
```

要独立页面：`screens.h` 的 `enum class Screen` 加一项，
`screens.cpp` 的 `render()` / `confirm()` / `back()` 里各加一个分支。
新界面的中文写进 `data/ui.txt` 并跑 `build_font.py`，否则显示红色 `?`。

## 7. 可调参数（`src/config.h`）

| 宏 | 作用 |
|---|---|
| `TFT_SCLK/MOSI/CS/DC/RST/BL` | 屏幕引脚 |
| `KEY_PREV/KEY_NEXT/KEY_OK` | 三个按键引脚 |
| `KEY_ACTIVE_LOW` | 1 = 按下接地（默认），0 = 按下接电源 |
| `TFT_ROTATION` | 0/1/2/3，横屏用 1 或 3 |
| `TFT_OFFSET_X/Y` | 画面偏移，图像错位/绕回时试 0/2/32 |
| `TFT_COLOR_BGR` | 红蓝反了设 1 |
| `TFT_INVERT` | 像负片设 1 |
| `SPI_FREQUENCY` | 默认 27 MHz，花屏降到 15 MHz |
| `LONG_PRESS_MS` | 长按判定（默认 450 ms） |
| `MEAN_MAX_LINES` | 释义最多几行 |
| `WRAP_AROUND` | 翻到末尾再按是否回到开头 |
| `SAVE_INDEX` | 是否记住当前词（NVS） |

## 8. 排查

| 现象 | 处理 |
|---|---|
| 全白 | 背光在亮但没数据：查 SCLK/MOSI/CS/DC/RST 是否按上表；SPI 频率降到 15 MHz |
| 全黑 | BL 没接或接反（BL 接 3V3 试常亮） |
| 颜色是负片 | `TFT_INVERT 1` |
| 红蓝反了 | `TFT_COLOR_BGR 1` |
| 画面偏一圈/黑边 | `TFT_OFFSET_X/Y`（试 2 或 32） |
| 串口没输出 | 编译没带 `CDCOnBoot=cdc`；或换了构建目录导致缓存不匹配（固定 `--build-path`） |
| 生字/界面字显示红 `?` | 跑 `tools/build_font.py` 后重新烧录 |
| 按键没反应 | 量按下时是否把 GPIO 拉到 GND；或把 `KEY_ACTIVE_LOW` 改 0 试 |

## 9. 后续可以加什么

- 抽查时记“会/不会”，做 SM-2 或 FSRS 间隔重复（复习页）
- 生词本（把抽查里答错的词存下来 → 新菜单项）
- 每日目标、到期提醒
- 多词库切换

## 10. 许可

- 代码：[MIT](LICENSE)
- 词库/音标/字体：见 [NOTICE.md](NOTICE.md)（词库 BSD-3-Clause、音标 Apache-2.0，字体为系统字体子集，公开发布前建议换开源字体重新生成）
