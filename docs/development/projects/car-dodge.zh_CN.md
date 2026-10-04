<p align="right">
  <strong>简体中文</strong> · <a href="car-dodge.md">English</a>
</p>

# 赛车躲避游戏 —— 开发笔记

FoloToy AI Passport 上离线赛车躲避游戏的开发检查点。
分支：`feature/car-dodge`。

## 状态

| 检查项 | 结果 |
| --- | --- |
| 构建（ESP-IDF v5.5.3，ESP32-C3） | PASS |
| 宿主机测试（`./tools/validate.sh --static`） | PASS |
| 真机测试 | 部分完成 —— 已刷写、可玩；见「未验证」 |

- 提交：`06bd305 feat(main): add 3-lane pixel-art car dodge game`
- 固件：`build/FoloToy-AI-Passport-full.bin`，SHA-256
  `cd8475337da4c3c9d683f055a2575cd92231868aca58a23bb00b95e10ba5cdb5`，
  从偏移 `0x0` 刷写。

## 已确认需求

- 三车道躲避；左右移动；以里程（米）计分；撞障碍判负。
- 两种像素风车型：跑车 / 越野车。
- 三档难度（速度）：慢 / 中 / 快。

## 按键设计（三键设备）

| 界面 | 上 / 下 | 确定短按 | 确定长按 |
| --- | --- | --- | --- |
| 标题 | 调整当前行数值 | 切换焦点（车型 ↔ 难度） | 开始游戏 |
| 游戏中 | 左 / 右换道 | 暂停 / 继续 | 返回标题 |
| 结算 | - | 再来一局 | 返回标题 |

## 架构

- `main/race_model.{h,c}` —— 纯游戏逻辑模型（不依赖 ESP-IDF/LVGL）：车道、
  障碍、生成、碰撞、里程。由 `tests/test_race_model.c` 覆盖（已注册进
  `tools/validate.sh`）。
- `main/race_ui.{h,c}` —— 全新界面：标题（车型 + 难度选择）、游戏赛道画布
  （I4 索引）、结算页。像素精灵为程序绘制，不占图片 Flash。
- `main/main.c` —— BSP 初始化、输入队列、LVGL 定时器游戏循环、NVS 持久化。
- 仅复用 BSP API（`bsp_display` / `bsp_button` / `bsp_battery` / `bsp_i2c`）；
  基线 demo 菜单 / `ui_pixel` 外壳不参与编译（`main/CMakeLists.txt`）。

## 持久化（NVS 命名空间 `race`）

- `car`（u8）：0 = 跑车，1 = 越野车。
- `speed`（u8）：0 = 慢，1 = 中，2 = 快。
- `best0` / `best1` / `best2`（u32）：分难度最佳里程。
- NVS 不可用时静默降级为仅内存；从不擦除 NVS。

## 速度 → 每步间隔

- 慢 = 170 ms，中 = 125 ms（默认），快 = 90 ms。

## 字体（中文界面）

- `assets/fonts/app_font_16.c` / `app_font_28.c` 由 `lv_font_conv@1.5.3` 从
  Noto Sans SC（OFL 1.1）生成；生成脚本 `assets/fonts/generate_fonts.mjs`。
- `app_font_16`：可打印 ASCII + 界面用到的 47 个汉字。
- `app_font_28`：可打印 ASCII + 9 个汉字（标题 + 「米」单位）。
- `sdkconfig.defaults` 已启用 `CONFIG_LV_TXT_ENC_UTF8=y`。

## 构建与刷写（WSL Ubuntu，ESP-IDF v5.5.3）

```bash
source /root/esp/esp-idf-v5.5.3/export.sh
cd /root/ai-passport-game
./tools/validate.sh --static                 # 宿主机测试
idf.py build
idf.py merge-bin -o build/FoloToy-AI-Passport-full.bin
python3 tools/verify_firmware.py build
```

刷写（设备端口为 `COM5`）：

```bash
python -m esptool --chip esp32c3 -p COM5 -b 460800 write-flash 0x0 build/FoloToy-AI-Passport-full.bin
```

合并镜像会重置 NVS；如需保留已存数据，用分段刷写
（bootloader @ `0x0`，partition-table @ `0x8000`，app @ `0x10000`）。

## 环境备忘

- 五个 `passport-*` 技能已装到 `D:\Claude\claudecode\.agents\skills\`。
- ESP-IDF v5.5.3 在 WSL Ubuntu（`/root/esp/esp-idf-v5.5.3`），Python 3.12 由
  `uv` 提供（`/root/.local/share/uv/python/cpython-3.12-linux-x86_64-gnu/bin`）。
- ESP32-C3 原生 USB 驱动已装（`oem74.inf`）；设备枚举为 COM5。

## 踩坑记录

- LVGL I4 画布缓冲布局为 `[调色板][像素]`，`db->data` 指向的是调色板起点；
  手写填充必须先跳过 `LV_COLOR_INDEXED_PALETTE_SIZE(cf)` 再 memset 像素，
  否则会把调色板清成黑色，整块画布渲染全黑。

## 未验证 / 后续待办

- 三档难度真机手感（慢/中/快版本尚未刷入）。
- NVS 掉电后「车型/难度/分难度最佳」保留。
- 真机电池百分比显示。
- 长时间运行的内存/堆稳定性。
- 可选：音效、难度同时影响障碍密度、不同车型特性。

## 默认假设

- 因三键设备无独立左右键，「左/右」映射为「上/下」。
- 计分单位为「米」（即里程）。
