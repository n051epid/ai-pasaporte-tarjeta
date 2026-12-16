# AI Passport · SoloWorks 独立分支：新用户使用说明

这份文档面向第一次拿到本仓库的开发者，重点说明**编译、烧录、配置**，以及两个重点应用——**黑鸽语音**和**景点**。本仓库从 `KevinCJM/ai-passport-all-in-one` 0.5.48 起步，但已独立开发，不再跟踪原仓库；后续所有说明以本仓库为准。

主线分支是 `master`（独立项目的代码主线）。日常开发提交到私有仓库（自建 selfhost），仅在明确同步时才更新线上 GitHub 的 `master`。

## 1. 这是什么

AI Passport 是一块 ESP32-C3 AI 身份卡：8 MB Flash、无 PSRAM、240×320 屏幕、三个按键。固件由 ESP-IDF 6.1、C++20 和 LVGL 9.5 构建，默认包含语音、办公、时间气象、财经资讯、学习影音、工具设置等页面。

本仓库里的功能正在拆成**可按需安装/裁剪的独立 App**，目前重点打磨两个，见[第 6 节](#6-两个重点应用)：

- **黑鸽语音**：把实时语音对话接到你自己的服务器，支持自建后端与「执行电脑命令需确认」的设备审批。
- **景点**：附近景点打卡、生成并全屏展示一张可收藏的纪念卡，是「可插拔 App」的完整样板。

两者都不只是菜单页面，而是各有自己的后端、鉴权和完整链路。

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

### 2.1 构建本地编译开发环境

新用户（或 AI 编程 Agent）拉到代码后，第一步是准备本地编译环境。建议先读官方教程 [用 AI Agent 创造专属玩法](https://ai-passport.folotoy.cn/guides/create-a-play-with-agent/)：它完整演示了「明确需求 → Agent 在完整项目里开发 → 构建 → 刷机到真机验证」的工作流，很适合让 Agent 理解该怎么接手这个项目。

> 那份教程面向 FoloToy 原项目（`gitee.com/FoloToy/ai-passport`）；本仓库是 SoloWorks 独立分支，**工具版本和构建入口以本文为准**。教程里的玩法开发流程和刷机验证方法可以直接参考。

需要安装的东西：

| 依赖 | 版本 / 说明 | 获取方式 |
| --- | --- | --- |
| Git | 任意较新版本 | 系统包管理器或 `git-scm.com` |
| ESP-IDF | **v6.1**（含 Python 3.12 虚拟环境与 RISC-V 工具链 `esp-15.2.0`） | [Espressif 官方安装指南](https://docs.espressif.com/projects/esp-idf/zh_CN/stable/esp32c3/get-started/index.html)，装完记下 `esp-idf/export.sh` 路径 |
| Python 3 + Pillow | 仅修改界面汉字/图标、需要重新生成字体时安装 | `pip install pillow` |
| USB 串口驱动 | 刷机用，按板载芯片安装 CH340 / CP210x 驱动 | 视硬件而定 |
| 浏览器串口权限 | 用网页刷机工具时需要 | [本地玩法安装工具](https://ai-passport.folotoy.cn/tools/web-flasher/) |

LVGL 9.5.0、cJSON、音频编解码等组件由 `scripts/fetch_deps.sh` 在首次构建时按固定 SHA-256 自动下载到 `deps/`，**无需手动安装**。

验证环境是否就绪：

```bash
. <你的 esp-idf 路径>/export.sh            # 加载 IDF 环境
idf.py --version                           # 应显示 ESP-IDF v6.1
python3 -c "import PIL; print('Pillow OK')"  # 可选，改字体时才需要
```

如果让 AI Agent 来准备环境并开发，可把下面这段提示词发给他（已改成指向本独立仓库；原版见上面那份教程第 4 步）：

```text
请基于本仓库（SoloWorks 独立分支，https://github.com/n051epid/ai-pasaporte-tarjeta）开发；本地已有项目则复用。
先读 AGENTS.md 和 docs/getting-started.md，按需查阅相关文档、硬件接口及示例，自行准备环境并安装项目要求的 Skill（工作流参考 https://ai-passport.folotoy.cn/guides/create-a-play-with-agent/）。
保留已有修改，新建分支开发。中文界面检查字体覆盖。关键需求不明确时询问，其余自主完成。
运行构建脚本验证，交付可从 0x0 刷写的合并固件（merged_flash.bin），说明测试结果与未验证项。完成后主动询问是否刷机测试，未经确认不烧录。
```

### 2.2 拉取代码并编译

```bash
git clone https://github.com/n051epid/ai-pasaporte-tarjeta.git
cd ai-pasaporte-tarjeta
git checkout master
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

## 3. App 选装

每个 App 都是**编译期开关**：决定哪些 App 被编进菜单、语音入口和手机配置页目录。身份卡主页、功能列表、语音指令、系统设置是运行时核心页，任何档位都保留。

只有两个打包档位：**默认 `full`（全部 App）** 和 **可定制 `custom`（按清单挑）**。没有单独的精简固件——源码里完整的字体、音频、对讲机能力始终在，定制只决定菜单里出现哪些 App。

### 3.1 两个打包档位

用环境变量 `PASSPORT_APP_SET` 选档位：

```bash
# full（默认）：全部 51 个 App，完整内容
PASSPORT_APP_SET=full bash scripts/build_passport_suite.sh device

# custom：按你自己的配置文件逐 App 开关（默认读 config/apps/custom.txt）
PASSPORT_APPS_FILE=config/apps/custom.txt \
PASSPORT_APP_SET=custom bash scripts/build_passport_suite.sh device
```

`PASSPORT_BUILD_DIR` 让不同档位的产物分开放；不设置时用 `build/`。

| 档位 | 菜单 App | 字体 / 音频 / 对讲机 | 说明 |
| --- | --- | --- | --- |
| `full` / `all` | 全部 51 个 | 完整字体 / 真实音频 / 保留对讲机 | 默认，开箱即用 |
| `custom` | 配置文件指定 | 同上（按需可裁剪，见下） | 菜单更聚焦，底层能力不变 |

> 定制只收拢菜单，**不减能力**：完整字体、真实音频、对讲机代码都在。想进一步裁剪源码（换 GB2312 精简字体、no-op 音频、去对讲机、单页菜单），见 3.3 的可选旋钮；注意精简字库不含背单词的 IPA 音标和部分冷门字。

### 3.2 默认定制清单含哪些 App

`config/apps/custom.txt` 是一份现成的常用清单：身份卡主页（默认应用）及其中的**景点**，外加小智语音、万年历、倒数日、秒表、天气预报、地震速报、汇率、电子书、背单词、收音机、播客、蓝牙声呐、记分牌、手电筒。系统设置作为核心页恒在。直接拿它打包，或按需改 `on|off`。

### 3.3 自定义：每个 App 一个开关

`config/apps/custom.txt` 每行一个 `枚举名=on|off`，`#` 后是注释：

```text
# config/apps/custom.txt（节选）
Chat=on          # 小智语音
BlackDove=off    # 黑鸽语音
Calendar=on      # 万年历
Attractions=on   # 景点
```

- 查看全部可配置名：`python3 scripts/passport_app_config.py list`
- 生成一份全开模板：`python3 scripts/passport_app_config.py template config/apps/custom.txt --preset full`
- 核心页（身份卡/菜单/语音指令/系统设置）不参与开关。

改完清单重新打包即可，无需改 C++ 源码。清单是给人看的，`passport_app_config.py` 解析它并算出 64 位掩码（每个 App 一位），通过编译宏 `PASSPORT_APP_MASK` 传给固件；`apps.hpp` 的 `appEnabled()` 据此生成菜单目录。想加新 App 的开关，只需在 `apps.hpp` 的 `App` 枚举登记，枚举就是唯一真相源。

如需进一步裁剪源码，可用环境变量覆写（默认全关，即不裁剪）：

```bash
PASSPORT_LITE_FONT=1 PASSPORT_STUB_AUDIO=1 PASSPORT_NO_WALKIE=1 PASSPORT_SINGLE_PAGE=1 \
PASSPORT_APP_SET=custom bash scripts/build_passport_suite.sh device
```

- `PASSPORT_LITE_FONT=1`：换 GB2312 一级字库（更小，但无 IPA 音标 / 冷门字）。
- `PASSPORT_STUB_AUDIO=1`：音频换成 no-op（仅当定制版完全不需要发声时）。
- `PASSPORT_NO_WALKIE=1`：裁掉对讲机 Opus 收发代码。
- `PASSPORT_SINGLE_PAGE=1`：菜单收成单页。

### 3.4 体积

默认 `full` 与 `custom`（仅清单裁剪）的 `merged_flash.bin` 都在 3,902,000 B 左右——App 的渲染函数都编进二进制，收拢菜单不省 Flash。上面 3.3 的源码级裁剪旋钮才会真正减小体积（如同时开启四项，约少 661 KB / 17%）；按需选用，代价是字体/音频等能力相应减少。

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

如果用 `PASSPORT_BUILD_DIR` 指定了别的构建目录，把上面的 `build/` 换成对应目录即可。

### 4.3 日常升级

升级只写应用分区，保留分区表、设置、token 和身份数据：

```bash
cd firmware/passport_device/build

python -m esptool --chip esp32c3 -p "$PORT" -b 460800 \
  --before default-reset --after hard-reset \
  write-flash 0x10000 passport_device.bin
```

只有唤醒词模型变化时才需要重写 `0x670000 srmodels.bin`。

> **严禁烧毁工程：真机只认 `passport_device.bin`。**
> 仓库里有两个 ESP-IDF 工程：`firmware/passport_device/`（真机固件）和
> `firmware/passport_suite/`（PC 模拟器/测试工程，无 `PASSPORT_DEVICE` 宏，
> 不含硬件按键与打卡分区路径）。曾因误把 `passport_suite.bin` 烧进真机，导致
> 开机后按键无响应。
> - 编译必须带 `device` 参数：`bash scripts/build_passport_suite.sh device`；
>   不带参数默认构建的是模拟器工程。
> - 烧录前确认三件事：(1) 产物路径是 `firmware/passport_device/build/passport_device.bin`；
>   (2) `strings passport_device.bin | grep -c 'PASSPORT_DEVICE 标记'` 无法直接看到宏，
>   改用二进制里的真机特征串校验（见下）；(3) 应用区从 `0x10000` 起写，不是 `0x20000`。
> - 快速辨伪：`passport_device.bin` 约 3.6 MB、`flash_args` 写 `0x10000`；
>   `passport_suite.bin` 约 2.4 MB、写 `0x20000`。两者体积和偏移都不一样。
> - 一旦烧错，重新编译设备工程并按 4.3 写回 `0x10000` 即可恢复，NVS/身份数据不受影响。
> - **彻底清理（烧错 suite 后建议做一次）**：suite 分区表在 `0xf000` 放了 otadata、
>   应用写在 `0x20000`；而 device 分区表 `0xf000` 是 phy_init、应用从 `0x10000` 起。
>   仅写回 `0x10000` 会留下 otadata 残留。完整清理顺序：
>   (1) 先备份三块身份区 `0x9000/0x6000`（legacy_nvs）、`0x410000/0x4000`（cardid）、
>   `0x620000/0x10000`（nvs）；
>   (2) `esptool ... erase-region 0xf000 0x2000` 擦掉 otadata 残留；
>   (3) 按 4.2 重写 `0x0` bootloader、`0x8000` 分区表、`0x10000` 应用；
>   (4) 回读应用区逐字节校验，并比对三块身份区未变（`0x620000` 的 nvs 在重启后
>   会有运行时条目写入，属正常）。
>   注意 esptool 5.x 要求 `--flash-mode/--flash-size/--flash-freq` 放在 `write-flash`
>   子命令**之后**，写成全局选项会报 `No such option '--flash-mode'`。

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

1. 进入 AI 身份卡「系统设置 › WiFi 配置 › 添加 WiFi」。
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

## 6. 两个重点应用

这是本仓库目前重点打磨的两个独立 App：一个负责「说话」（黑鸽语音），一个负责「打卡留念」（景点）。两者都不是简单菜单页，各自带后端和鉴权；用语音喊应用名即可打开。

| | 黑鸽语音 | 景点 |
| --- | --- | --- |
| 一句话 | 实时语音对话，接你自己的服务器 | 附近景点打卡，生成全屏纪念卡 |
| 联网 | 自建 OTA + WebSocket + LLM | 自建 FastAPI 后端 + 高德 POI |
| 身份 | 设备 MAC + OTA 激活 | MAC + token + TOFU |
| 源码入口 | `App::BlackDove` | `App::Attractions` |
| 详细文档 | [黑鸽语音：功能与自建](../deploy/xiaozhi/README.md) | [景点 App 文档](attractions-app.md) |

### 6.1 黑鸽语音

**它是什么。** 黑鸽语音和「小智语音」一样是实时语音对话：按确认说话、说完自动结束或按确认打断、上下键调音量，协议兼容 xiaozhi WebSocket。区别在于接入和后端由你自己掌控：

| | 小智语音 | 黑鸽语音 |
| --- | --- | --- |
| OTA / 绑定 | 官方 `api.tenclass.net` / xiaozhi.me | 你自己的域名（编译期配置） |
| 对话后端 | 官方小智云 | 自建 xiaozhi-server + Hermes（或其它 OpenAI 兼容 LLM） |
| 设备审批 | 无 | 支持：Hermes 要执行电脑命令时，屏幕显示「要执行：…」，确认允许 / 下键取消 |
| 验证码提示 | xiaozhi.me | 自动显示你配置的 OTA 主机名 |

链路：AI 身份卡「黑鸽语音」→ HTTPS OTA（你的域名 `/xiaozhi/ota/`）取 WebSocket 地址 → 自建 xiaozhi-server → LLM（Hermes / OpenAI 兼容）→ ASR（默认仍用官方小智云，可换）。

**怎么用。** 在菜单打开「黑鸽语音」即可对讲一轮；未绑定时验证码页会显示你配置的 OTA 域名。设置是**编译期配置**，没有运行时设置页：改 `firmware/passport_device/sdkconfig.defaults` 里的 `CONFIG_PASSPORT_BLACK_DOVE_OTA_URL`，或 `idf.py menuconfig` → **AI Passport Black Dove** → **Black Dove OTA URL**，例如：

```text
CONFIG_PASSPORT_BLACK_DOVE_OTA_URL="https://passport.example.com/xiaozhi/ota/"
```

改完重新编译、按第 4 节烧写应用分区即可。ota 入口由 HTTPS 域名反代到本机 xiaozhi-server（常见 8000 端口）；后台部署、overlay 挂载、LLM/ASR 配置与设备审批开关见 [黑鸽语音：功能与自建](../deploy/xiaozhi/README.md)。相关固件常量是 `CONFIG_PASSPORT_BLACK_DOVE_OTA_URL`（`firmware/passport_device`）。

### 6.2 景点

「景点」是第一个完整独立 App，取代了早期的「景点卡牌」叫法。语音仍兼容旧名「景点卡牌」「景区卡牌」。详细设计见 [景点 App 文档](attractions-app.md)；这里只列新用户最关心的内容。

#### 功能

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

#### 后端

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

#### Logo 和纪念卡

Logo 是天坛祈年殿剪影，不是图片：字体生成器用 PIL 画宝顶、三层攒尖圆顶和台基，RLE 压缩进图标字体，代码通过 `ICON_TEMPLE` 引用 `U+E012`。菜单里使用 24 px 图标字体，其他 App 仍是 20 px。

纪念卡包含景区照片、名称、地址、打卡时间、6 位收藏序号、坐标、条码和大写 `SOLOWORKS` 品牌标识。固件已打卡不重复打卡、卡片序号兼容后端字符串/数字两种格式，并修正了序号显示为 0 的问题。

## 7. 本次优化点（可作为推送说明）

- 设备称呼统一为「AI 身份卡」：全部文档由「胸牌 / 胸卡」改为「AI 身份卡」。
- 仓库切换为独立项目：移除原上游 `origin`，README 和仓库描述改为 SoloWorks 独立分支；原仓库 Release 只作为历史基线。
- 明确两个重点应用——黑鸽语音（自建实时语音、设备审批）与景点（附近景点、语音搜索、打卡、我的卡牌、全屏纪念卡与明确的加载反馈）。
- 身份统一为 MAC，后端唯一 ID 与展示格式分离；token + TOFU 防止他人冒充。
- App 选装改为逐 App 编译期开关：清单文件每行 `枚举名=on|off`，`passport_app_config.py` 算出 64 位掩码；`PASSPORT_APP_SET=full|custom` 两档，菜单、手机配置页目录、语音入口和跳页校验统一收口。移除原 `lite` / `attractions` / `no-attractions` 精简档。
- 默认 `custom.txt` 是一份常用清单（身份卡 + 景点 + 小智语音/万年历/倒数日/秒表/天气/地震/汇率/电子书/背单词/收音机/播客/蓝牙声呐/记分牌/手电筒）；只裁剪菜单，完整字体、真实音频、对讲机全部保留。
- 源码级裁剪改为 `custom` 档的可选旋钮（精简字体 / no-op AudioPipe / 裁对讲机 / 单页菜单，环境变量覆写，默认全关）。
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

**精简字体里生僻字 / 音标变豆腐块**：只有开启 `PASSPORT_LITE_FONT=1` 才会切换到 GB2312 一级字库，此时不含背单词的 IPA 音标和部分冷门字。默认 `full` 和 `custom` 都是完整字体，音标和冷门字正常；不需要刻意省 Flash 就别开这个旋钮。

**升级后 token 丢失**：不要擦除或覆盖 NVS（`0x620000`），也不要用别人的整片备份恢复。
