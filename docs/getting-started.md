# AI Passport · SoloWorks 独立分支：新用户使用说明

这份文档面向第一次拿到本仓库的开发者，重点说明**编译、烧录、配置**和第一个独立 App「景点」。本仓库从 `KevinCJM/ai-passport-all-in-one` 0.5.48 起步，但已独立开发，不再跟踪原仓库；后续所有说明以本仓库为准。

默认分支是 `local/device-ui`。

## 1. 这是什么

AI Passport 是一块 ESP32-C3 胸牌：8 MB Flash、无 PSRAM、240×320 屏幕、三个按键。固件由 ESP-IDF 6.1、C++20 和 LVGL 9.5 构建，默认包含语音、办公、时间气象、财经资讯、学习影音、工具设置等页面。

本仓库里的功能正在拆成**可按需安装/裁剪的独立 App**。第一个样板是「景点」，它不只是一个菜单页面：有自己的后端、鉴权、纪念卡生成和全屏展示链路，也可以单独编译成更小的固件。

仓库主要目录：

| 路径 | 内容 |
| --- | --- |
| `firmware/passport_suite/` | 菜单、App 协议、UI 渲染、字体 |
| `firmware/passport_connectivity/` | WiFi、手机配置页、网络服务 |
| `firmware/passport_device/` | 最终设备工程，包含音频、BLE、分区和助手通道 |
| `scripts/build_passport_suite.sh` | 固件构建入口，支持 App 选装 |
| `scripts/` | 电脑助手、字体/国际化生成、冒烟测试 |
| `docs/` | 各功能和设计说明 |
| `deps/` | 固定版本的 LVGL、cJSON、音频等组件 |

## 2. 快速开始

```bash
git clone https://github.com/n051epid/ai-pasaporte-tarjeta.git
cd ai-pasaporte-tarjeta
git checkout local/device-ui
```

需要 ESP-IDF v6.1，目标芯片为 `esp32c3`。先加载 IDF 环境：

```bash
. "$HOME/esp/esp-idf/export.sh"    # 换成你的 ESP-IDF 6.1 路径
```

然后编译完整版设备固件：

```bash
bash scripts/build_passport_suite.sh device
```

第一次构建会自动运行 `scripts/fetch_deps.sh`，按固定 SHA-256 下载 LVGL 9.5.0、cJSON 1.7.19~2、esp_audio_codec 2.5.0、esp_codec_dev 1.6.2、esp-dsp 1.8.0 到 `deps/`。之后不再访问组件注册表。

编译产物默认在 `firmware/passport_device/build/`：

- `bootloader/bootloader.bin`
- `partition_table/partition-table.bin`
- `passport_device.bin`
- `srmodels.bin`（唤醒词模型）
- `merged_flash.bin`（合并镜像）

脚本最后会打印 `SUITE_BUILD_OK`，并校验目标芯片、8 MB Flash、无 PSRAM、WiFi 开启、C++ 异常/RTTI 关闭以及应用分区不越界。

字体已经提交在仓库里。只有修改界面汉字或图标时才需要重新安装 Pillow 并运行 `scripts/generate_passport_font.py`；构建脚本检测到 Pillow 会自动生成字体。

修改菜单或国际化文件后，可以先跑主机端测试，不必烧机：

```bash
python3 -m unittest tests.test_passport_menu -v
python3 scripts/gen_i18n.py
```

## 3. App 选装与独立精简固件

构建脚本通过环境变量 `PASSPORT_APP_SET` 控制编译期 App 目录：

```bash
# 完整版：全部 51 个 App，默认
PASSPORT_APP_SET=all bash scripts/build_passport_suite.sh device

# 独立版：只保留景点 + 系统设置，并做源码级裁剪
PASSPORT_BUILD_DIR=build-attractions \
PASSPORT_APP_SET=attractions bash scripts/build_passport_suite.sh device

# 完整版但移除景点
PASSPORT_APP_SET=no-attractions bash scripts/build_passport_suite.sh device
```

`PASSPORT_BUILD_DIR` 用来把不同 App 组合的产物分开放；不设置时使用 `build/`。

| 模式 | 菜单内容 | 语音「打开景点」 | 说明 |
| --- | --- | --- | --- |
| `all` | 全部 51 个 | 可用 | 默认完整版 |
| `attractions` | 景点、系统设置 | 可用 | 首屏只有一页「景点」；Home / 菜单 / 语音指令 / 系统设置这些运行时页面仍在 |
| `no-attractions` | 除景点外的 50 个 | 不识别，视为未知页面 | 完整版但移除入口 |

`attractions` 不只是隐藏入口，还做了源码级裁剪：

- 换成 GB2312 一级字库的精简 UI 字体；
- `AudioPipe` 换成 no-op 实现，去掉 Opus/音频编解码链；
- 对讲机收发实现用 `#if` 排除，只保留状态接口。

实测完整固件约 3,836,608 B，独立精简固件约 3,175,200 B，减少约 661 KB（17%），应用分区空闲从 9% 提升到 24%。其他 App 的渲染函数仍在二进制里；逐个 App 做 `#if` 裁剪是下一步。

## 4. 烧录

先找到串口：macOS 通常是 `/dev/cu.usbmodem*`，Linux 是 `/dev/ttyUSB*`，Windows 是 `COMx`。下文用 `$PORT` 表示。

需要 `esptool`：

```bash
python -m pip install esptool
```

### 4.1 先备份整片 Flash

刷机前务必完整备份，这是恢复原厂数据的唯一办法：

```bash
python -m esptool --chip esp32c3 -p "$PORT" -b 460800 \
  --before default-reset --after hard-reset \
  read-flash 0 0x800000 backup-8mb.bin
```

### 4.2 首次安装

首次安装要写 bootloader、分区表、应用和唤醒词模型，并清空固件自己的 NVS：

```bash
cd firmware/passport_device/build

python -m esptool --chip esp32c3 -p "$PORT" -b 921600 \
  --flash-mode dio --flash-freq 80m --flash-size 8MB \
  write-flash \
    0x0 bootloader/bootloader.bin \
    0x8000 partition_table/partition-table.bin \
    0x10000 passport_device.bin \
    0x670000 srmodels.bin

python -m esptool --chip esp32c3 -p "$PORT" -b 921600 \
  erase-region 0x620000 0x10000
```

独立精简固件把 `build/` 换成 `build-attractions/` 即可。

### 4.3 日常升级

升级只写应用分区，保留分区表、设置、token 和身份数据：

```bash
cd firmware/passport_device/build

python -m esptool --chip esp32c3 -p "$PORT" -b 460800 \
  --before default-reset --after hard-reset \
  write-flash 0x10000 passport_device.bin
```

只有唤醒词模型变化时才需要重写 `0x670000 srmodels.bin`。

建议回读校验，确认写入内容与本地固件逐字节一致：

```bash
SZ=$(stat -f %z passport_device.bin)   # Linux 用 stat -c %s
python -m esptool --chip esp32c3 -p "$PORT" -b 460800 \
  read-flash 0x10000 "$SZ" /tmp/passport-verify.bin
shasum -a 256 passport_device.bin /tmp/passport-verify.bin
cmp passport_device.bin /tmp/passport-verify.bin && echo BYTE_IDENTICAL
```

## 5. 首次配置

### WiFi

1. 进入胸牌「系统设置 › WiFi 配置 › 添加 WiFi」。
2. 手机连接屏幕显示的热点，名称形如 `AI-Passport-XXXX`。
3. 浏览器打开 `http://192.168.8.1`。
4. 选择 2.4 GHz WiFi，输入密码并提交。
5. 页面显示成功后，手机切回原网络。

WiFi 设置保存在 NVS，升级应用分区不会丢失。

### 菜单和常用设置

菜单顺序、显隐、分页方式可以在手机配置页或电脑助手设置页调整；电脑助手网页地址是 `http://127.0.0.1:8768/`。注意这是**运行时菜单配置**，和第 3 节的 `PASSPORT_APP_SET` 不同：后者决定哪些 App 被编进固件。

### 身份与 token

所有联网 App 共用一套身份：

- **身份**：WiFi MAC。后端唯一 ID 使用小写冒号格式；界面和纪念卡展示去冒号大写格式，例如 `98C377F445B8`。
- **凭证**：首次启动时在 NVS 随机生成的 64 位 token，通过 `Authorization: Bearer <token>` 发送。
- **TOFU 绑定**：某 MAC 第一次带合法 token 请求时，后端记录 token 的 SHA256；之后该 MAC 必须使用同一 token。数据库不保存明文 token。

因此升级固件时不要擦除 NVS，也不要用别人的备份覆盖自己的 token。

### 电脑助手

语音输入、AI 控制器、电脑监控、离座锁屏、飞书提醒、打开电脑程序和 USB 借网需要电脑助手。Mac / Windows 的安装、配对和日常使用见 [README 的电脑助手章节](../.github/README.md#电脑助手mac--windows)。

## 6. 新增独立 App：景点

「景点」是第一个完整独立 App，取代了早期的「景点卡牌」叫法。语音仍兼容旧名「景点卡牌」「景区卡牌」。

详细设计见 [景点 App 文档](attractions-app.md)；这里只列新用户最关心的内容。

### 6.1 功能

1. **附近景点**：按定位拉取周边景区；也可以长按上键用语音搜索景区名。
2. **打卡生成**：在「附近景点」选中景区按确认，后端建卡、打卡，并生成 900×1200 纪念卡 PNG。
3. **我的卡牌**：打开已生成的卡；已经打过卡的景区再次按确认会直接开卡，不重复生成。
4. **全屏展示**：后端把 PNG 转成 240×320 RGB565 原始像素，固件写入 Flash 数据分区后 mmap 到 LVGL，1:1 全屏、零解码、零堆占用。
5. **明确反馈**：生成和打开都显示全屏转圈与状态文案；任意键退出，确认键也只关闭卡片，不会误触发打卡。

按键：

| 操作 | 行为 |
| --- | --- |
| 上 / 下 | 在景点或卡牌列表中选择 |
| 确认 | 附近景点页 = 打卡；我的卡牌页 = 打开卡片 |
| 长按上 / 下 | 切换「附近景点 / 我的卡牌」 |
| 语音说景区名 | 搜索景区 |
| 全屏卡任意键 | 关闭卡片 |

### 6.2 后端

「景点」不是纯本地 App，需要自建后端。默认入口：

```text
https://aipassport.soloworks.online/api/badge/attractions
```

固件侧地址是 `firmware/passport_device/main/native_services.cpp::attractions()` 里的 `kBase`，可以改成自己的服务器。后端仓库是 `xiaozhi-aipassport`，使用 FastAPI + SQLite + 高德 POI。

主要端点：

| 端点 | 用途 |
| --- | --- |
| `GET /me` | 当前身份 |
| `GET /nearby?lat=&lng=&radius=` | 附近景区 |
| `GET /search?keywords=` | 按名搜索 |
| `GET /cards` | 我的纪念卡 |
| `POST /cards` | 建卡，返回 `checked_in` |
| `POST /cards/{id}/checkin` | 打卡并生成 PNG/RGB565 |
| `GET /cards/{id}/image` | 下载 PNG |
| `GET /cards/{id}/image/raw` | 下载固件使用的 RGB565 全屏图 |

没有后端时页面会提示「景点服务不可用」。

### 6.3 Logo 和纪念卡

Logo 是天坛祈年殿剪影，不是图片：字体生成器用 PIL 画宝顶、三层攒尖圆顶和台基，RLE 压缩进图标字体，代码通过 `ICON_TEMPLE` 引用 `U+E012`。菜单里使用 24 px 图标字体，其他 App 仍是 20 px。

纪念卡包含景区照片、名称、地址、打卡时间、6 位收藏序号、坐标、条码和大写 `SOLOWORKS` 品牌标识。固件已打卡不重复打卡、卡片序号兼容后端字符串/数字两种格式，并修正了序号显示为 0 的问题。

## 7. 本次优化点（可作为推送说明）

- 仓库切换为独立项目：移除原上游 `origin`，README 和仓库描述改为 SoloWorks 独立分支；原仓库 Release 只作为历史基线。
- 新增独立 App「景点」：附近景点、语音搜索、打卡、我的卡牌、全屏纪念卡与明确的加载反馈。
- 身份统一为 MAC，后端唯一 ID 与展示格式分离；token + TOFU 防止他人冒充。
- 支持编译期 App 选装：`PASSPORT_APP_SET=all|attractions|no-attractions`，菜单、手机配置页目录、语音入口和跳页校验统一收口。
- 独立模式实现源码级裁剪：精简字体、no-op AudioPipe、排除对讲机 Opus 代码；固件减少约 661 KB（17%）。
- 「景点卡牌」更名为「景点」，语音保留旧别名。
- 天坛 logo 放大并做视觉居中/微调，修复显示偏下的问题。
- 全屏卡交互修正：任意键关闭、确认键不误打卡、退出清理图片；修复 LVGL 全屏指针悬空导致的黑屏/WiFi offline。
- 纪念卡增加 `SOLOWORKS`、6 位序号，兼容字符串序号，修复 `No.000000`。
- 后端补齐 Dockerfile `COPY`、Pillow 依赖、字体挂载与数据持久化，并提供冒烟测试。
- 菜单主机端测试与国际化生成保持通过；所有烧录均先整片备份、只写应用分区并回读逐字节校验。

## 8. 常见问题

**编译失败提示找不到 ESP-IDF**：先执行 IDF 6.1 的 `export.sh`；脚本只在本机固定路径存在时自动设置环境。

**Pillow 重新生成后出现大量字体 diff**：本机 Pillow 版本可能与生成时不同。生成的字体已提交，不修改文案时无需重新生成；若出现无关 diff，可还原 `ui_font.cpp` 和 manifest，只保留确实修改过的字体文件。

**景点提示服务不可用**：检查 WiFi、后端地址、`Device-Id` 和 token；首次合法请求会触发 TOFU 绑定。

**独立精简字体里生僻字变豆腐块**：独立模式使用 GB2312 一级字库，完整版字体覆盖更全。需要展示冷门景点名时请用完整版。

**升级后 token 丢失**：不要擦除或覆盖 NVS（`0x620000`），也不要用别人的整片备份恢复。
