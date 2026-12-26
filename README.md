# AI Passport 掌机自研作品集

本仓库收录了基于 ESP32-C3 三键小屏掌机硬件（FoloToy AI Passport）独立设计与开发的两个原创固件作品，分别保存在两个分支中：

| 作品 | 所在分支 | 简介 |
| :--- | :--- | :--- |
| **作品一：联网版口袋游乐场（Pocket Suite）** | `fix/poetry-verse-layout`（默认分支） | 12 项内置应用的综合固件：像素公路、五子棋、2048、水果机、摇骰子、番茄时钟、随身闪卡，以及配网后的世界时钟、像素天气、古诗词/每日一言与联网词包 |
| **作品二：三车道像素躲避车（Car Dodge）** | `feature/car-dodge` | 纯离线三车道像素风障碍躲避游戏：双车型、三档速度、程序化像素绘图与 NVS 最高分存档 |

---

## 作品一：联网版口袋游乐场（`fix/poetry-verse-layout`）

从最初的单机「像素公路」起步，逐步扩展为覆盖**休闲游戏、效率工具与联网信息卡片**的完整掌机固件。在无 PSRAM、仅 32KiB LVGL 内存池的 ESP32-C3 上，集成了 12 项应用与 22,130 字思源黑体 + Noto Sans 中英字库。

### 核心功能
- **7 项离线应用**：像素公路躲避车、五子棋（15×15 AI 对弈）、2048、水果机、摇骰子、间隔重复随身闪卡、番茄时钟（带合成提示音）。
- **4 项联网能力**：BLUFI 蓝牙配网 + 局域网临时配对页，支持 SNTP 自动校时、多城世界时钟、原创像素天气图标（Open-Meteo）、每日一言与古诗词排版（五言/七言与词牌长短句智能断行）、HTTPS / 手机 JSON 导入联网闪卡。
- **4 套动态首屏主题**：火箭、星球、飞碟、小猫，三颗实体按键（上 / 下 / OK 单击、双击、长按）覆盖全部交互。

### 界面截图

**口袋游乐场综合界面**
![口袋游乐场界面总览](docs/showcase/pocket-suite-screens.png)

**联网版界面（世界时钟 / 像素天气 / 每日一言 / 联网闪卡）**
![联网版界面](docs/showcase/network-suite-screens.png)

**古诗词五言/七言与词牌长短句排版** & **像素公路界面**

| 古诗词与长短句排版 | 像素公路界面 |
| :---: | :---: |
| ![古诗词排版](docs/showcase/poetry-layout.png) | ![像素公路](docs/showcase/pixel-highway-screens.png) |

> 详细文档：[联网版说明](docs/network-suite.zh_CN.md) · [离线口袋游乐场说明](docs/pocket-suite.zh_CN.md) · [像素公路说明](docs/pixel-highway.zh_CN.md)

---

## 作品二：三车道像素躲避车（`feature/car-dodge`）

专为三键小屏设备设计的纯离线三车道像素风躲避游戏，已完成实机烧录验收。

### 核心特点
- **玩法与难度**：三车道左右变道躲避障碍，以行驶距离（米）计分并持久化保存最高分（NVS）；提供**跑车 / 越野车**两款车型与**慢 / 中 / 快**三档速度。
- **架构设计**：游戏模型（`main/race_model.{h,c}`）与界面渲染（`main/race_ui.{h,c}`）完全解耦，车身与障碍全部采用代码级程序化像素绘制，不依赖外部位图资源；支持完整桌面单元测试。

### 界面截图

| 选车与难度标题页 | 跑车行驶画面 | 越野车行驶画面 | 碰撞结算画面 |
| :---: | :---: | :---: | :---: |
| ![标题页](docs/showcase/car-dodge-title.png) | ![跑车模式](docs/showcase/car-dodge-sport.png) | ![越野车模式](docs/showcase/car-dodge-offroad.png) | ![结算页](docs/showcase/car-dodge-gameover.png) |

> 切换至 `feature/car-dodge` 分支可查看该作品完整源码及开发记录（`docs/development/projects/car-dodge.zh_CN.md`）。

---

## 说明

两个作品均基于 FoloToy AI Passport 开源硬件 BSP（ESP-IDF v5.5.3 / ESP32-C3）进行二次开发与原创功能实现，遵循原仓库开源许可。
