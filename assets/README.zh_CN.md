<p align="right">
  <strong>简体中文</strong> · <a href="README.md">English</a>
</p>

# 资源目录（Assets）

本目录集中存放可复用的资源（字库、图片、音乐等），按资源类型分子目录管理。每个资源放在其类型对应的子目录，并记录放置路径、命名方式、集成方式与来源/许可。二进制资源（字体、图片、音频）不属于纯 markdown 文档，请勿与文档混放。涉及版权/授权的资源需注明来源与许可。

## 字库（fonts）

可复用的字库文件与生成的字库源码放在 `fonts/`。

- 命名要能反映字族、字重、字级与格式。
- 记录来源、许可、字符范围、转换命令与目标放置路径。
- 添加字库前评估 Flash 与内部 RAM 影响；ESP32-C3 无 PSRAM。
- 不提交许可不允许分发的字库。

### 赛车躲避游戏字库

| 文件 | 尺寸 / 格式 | 用途与来源 |
| --- | --- | --- |
| [`fonts/app_font_16.c`](fonts/app_font_16.c) | 16 px，4 bpp，未压缩 | 赛车躲避游戏（`feature/car-dodge`）的中文正文。覆盖可打印 ASCII 及 `main/race_ui.c` 用到的 38 个汉字。 |
| [`fonts/app_font_28.c`](fonts/app_font_28.c) | 28 px，4 bpp，未压缩 | 中文大标题与大号里程数字。覆盖可打印 ASCII 及标题、结算标题、`米` 单位用到的 9 个汉字。 |
| [`fonts/generate_fonts.mjs`](fonts/generate_fonts.mjs) | Node 脚本 | 可复现生成脚本；运行 `node assets/fonts/generate_fonts.mjs <noto-sans-sc.ttf>`。 |

- **源字库：** Noto Sans SC（Google Fonts，OFL 1.1），可变 TTF，来自
  `https://github.com/google/fonts/tree/main/ofl/notosanssc`。
- **转换器：** `lv_font_conv@1.5.3`，参数 `--bpp 4 --format lvgl --no-compress`，
  加上 `--range 0x20-0x7E` 与游戏中文 `--symbols` 字符清单。
- **集成方式：** 两个 `.c` 文件经 `main/CMakeLists.txt` 编译进 `main`，并在
  `main/race_ui.h` 中用 `LV_FONT_DECLARE` 选择；`sdkconfig.defaults` 已启用
  `CONFIG_LV_TXT_ENC_UTF8=y`。
- **覆盖契约：** 受支持的字符集即固定 UI 文案；动态文本（里程/最佳纪录数字）
  仅含 ASCII。本离线游戏不接受外部字符输入，因此固定清单之外无需替换策略。

## 图片（images）

可复用的源图与生成的显示资产放在 `images/`。

| 文件 | 尺寸与格式 | 用途与来源 |
| --- | --- | --- |
| [`images/home.jpg`](images/home.jpg) | 3840 × 2160，JPEG | 嵌入中英文项目 README 的产品主图，突出 AI Passport 产品形象与开放、人人可创作的理念。 |
| [`images/readme-hardware-specs.png`](images/readme-hardware-specs.png) | 2172 × 724，PNG RGBA | 保留为可选技术参考图，不再用于首页主视觉。于 2026-09-17 使用内置图像生成工具为本仓库生成；已根据文档中的硬件能力契约核对图中的六项标签与参数。 |
| [`images/logo-wordmark.png`](images/logo-wordmark.png) | 1648 × 336，PNG RGBA | 从仓库原始 `images/logo.png` 中精确裁切并去除背景的黑色字标；用于中英文项目 README 的浅色主题。 |
| [`images/logo-wordmark-dark.png`](images/logo-wordmark-dark.png) | 1648 × 336，PNG RGBA | 提取字标的白色版本；README 使用 `<picture>` 在 GitHub 深色主题下显示。 |

- 使用描述性命名，并记录尺寸、像素格式、转换步骤与目标路径。
- 优先采用适合 240 × 320 RGB565 显示的格式，并纳入 Flash 与内部 RAM 考量。
- 许可允许时保留可编辑源文件，并记录来源与许可。
- 图片中不得包含设备二维码秘密、凭证或个人数据。

## 音乐与音效（music）

可复用的音乐与音效源码放在 `music/`。

- 记录来源、许可、采样率、位深、声道、转换命令与目标路径。
- 与当前 BSP 音频路径匹配时优先采用 16 kHz、16 位单声道 PCM。
- 嵌入音频前评估 Flash 与内部 RAM 成本；长录音应流式或分块。
- 无再分发许可不提交媒体文件。
