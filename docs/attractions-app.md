# 景点（Attractions）— AI Passport 独立 App

> 一个可直接装进 AI Passport AI 身份卡的功能页：查找附近景点、打卡、生成并全屏展示一张专属纪念卡。
> Logo 为**天坛祈年殿**剪影（自定义字形 `U+E012`，见文末「可移植性」）。

## 它做什么

景点把一个真实世界的位置变成一张可收藏的数字纪念卡：

1. **附近景点**：按 AI 身份卡当前定位（或手机配置页写入的坐标）拉取周边景区列表，也可长按上键用语音说景区名搜索。
2. **打卡生成**：选中景点按确认 → 后台建卡 + 打卡 → 生成一张 900×1200 的纪念卡 PNG（景区照片、名称、地址、打卡时间、收藏序号、坐标、条码）。
3. **打开卡片**：「我的卡牌」里选中任意一张按确认 → 从服务器下载已生成的卡并全屏展示。已打卡景点再次打卡时直接开卡，不重复生成。
4. **本地展示**：卡片以 240×320 RGB565 原始像素下发，写入 Flash 独立分区后 mmap 到 LVGL，**1:1 全屏、零解码、零堆占用**，与身份牌照片走同一套显示路径；任意键退出并释放。

整个过程是**全屏转圈 + 当前状态文案**：打卡生成、打开已有卡都有明确反馈，不会让用户对着黑屏猜系统在做什么。

### 附近景点：搜索范围与数量

「附近景点」不是拉全城所有景区，而是从定位出发做三层裁剪，最终屏幕上最多显示 **8 个**景点，且是离当前位置最近的：

1. **半径 8 公里**：固件在 `native_services.cpp::attractions()` 里把请求 URL 写死为 `/nearby?lat=&lng=&radius=8000`（单位米）。后端 `badge_api.py` 会把 radius 钳制在 500–20000 米（默认 5000，但被固件传值覆盖），再转给高德地图 `/v3/place/around`，类型限定风景名胜（`types=110000`），按距离从近到远排序（`sortrule=distance`），请求 20 条。
2. **后端取前 12 个**：后端按 `typecode` 以 `11` 开头过滤掉非景区，再切片 `pois[:12]`，所以最多返回 12 个。
3. **固件只存 8 个**：`attractions.hpp` 里 `kMaxPois = 8`，固件最多解析并显示 8 个；多余的不会显示。

| 层 | 半径 / 数量 | 位置 |
| --- | --- | --- |
| 高德周边搜索 | 8 km 内，按距离排序，取 20 条 | 后端 `badge_api.py::nearby` |
| 后端返回 | 过滤后取前 12 个 | 同上，`pois[:12]` |
| 设备屏幕 | 最多 8 个（最近的） | 固件 `kMaxPois = 8` |

定位来源：优先用联网按 IP 自动更新的城市经纬度（`prefs`），没有时用固件默认值（上海人民广场 `31.2304, 121.4737`）。半径和数量都是编译期/后端常量，用户界面不提供调整；没有结果时显示「附近暂无景区」。要找列表外的景区，可长按上键用语音按名字搜索（走 `/search`，不受 8 公里半径限制）。

## 按键

| 操作 | 行为 |
| --- | --- |
| 上 / 下 | 在景点或卡牌列表中选择 |
| 确认 | 附近景点页 = 打卡；我的卡牌页 = 打开该卡 |
| 长按上 / 下 | 在「附近景点 / 我的卡牌」间切页 |
| 语音说景区名 | 搜索该景区 |
| 全屏卡任意键 | 关闭卡片返回（确认键同样只关闭，不会误触发打卡） |

## 身份与鉴权

AI 身份卡侧的**身份**和**凭证**是分开的：

- **身份 / 展示**：WiFi MAC。`Device-Id` header 传小写冒号格式，界面和纪念卡上展示去冒号大写格式（如 `98C377F445B8`）。它只用来索引访客，印在卡上给人看。
- **凭证**：固件 NVS 里的 64 位随机 token，通过 `Authorization: Bearer <token>` 发送。没有它任何接口都返回 401。
- **绑定（TOFU）**：某 MAC 首次带合法 token 请求时，后端把 token 的 SHA256 存入 `badge_tokens`；之后该 MAC 必须带同一 token。数据库只存哈希，泄露也拿不到凭证。别人即便看到卡上的 MAC 也无法冒充你的 AI 身份卡。

## 后端依赖

这个 app **需要一个自建后端**（不在固件仓库内，独立仓库 `xiaozhi-aipassport`）。默认入口：

```
https://aipassport.soloworks.online/api/badge/attractions
```

固件侧的地址是编译期宏，可以在 `native_services.cpp::attractions()` 顶部改 `kBase` 指向你自己的服务器。后端为 FastAPI + SQLite + 高德 POI，主要端点：

| 端点 | 用途 |
| --- | --- |
| `GET /me` | 会员号 |
| `GET /nearby?lat=&lng=&radius=` | 附近景区 |
| `GET /search?keywords=` | 按名搜索 |
| `GET /cards` | 我的纪念卡 |
| `POST /cards {"poi_id":...}` | 建卡（返回 `checked_in` 标记） |
| `POST /cards/{id}/checkin` | 打卡并生成 PNG/RGB565 |
| `GET /cards/{id}/image` | 下载纪念卡 PNG |
| `GET /cards/{id}/image/raw` | 下载 240×320 RGB565 全屏图（固件用） |

后端部署、字体、TOFU 绑定与冒烟测试的完整步骤见后端仓库的 `docs/badge-api-deploy.md`。**没有后端时，这个 app 会显示「景点服务不可用」**——它不是一个纯本地 app，这是它与计算器、番茄钟之类最大的区别。

## 编译与烧录

固件是 ESP-IDF 6.1 + LVGL 9 + C++20（ESP32-C3，8MB Flash，240×320 屏，无 PSRAM）。在仓库根目录：

```bash
./scripts/build_passport_suite.sh device     # 编译完整版物理设备固件（默认 full）
PASSPORT_APP_SET=custom PASSPORT_APPS_FILE=config/apps/custom.txt \
  ./scripts/build_passport_suite.sh device   # 按清单定制（custom 清单已含景点）
```

`PASSPORT_BUILD_DIR` 可选，用来把不同 App 组合的产物分开；默认仍是 `build/`。

编译只有两个档位：`full` / `all`（默认，全部 51 个 App）和 `custom`（按配置文件逐 App 开关）。每个 App 由 64 位掩码 `PASSPORT_APP_MASK` 中的一位控制，掩码由 `config/apps/*.txt` 的 `枚举名=on|off` 清单经 `scripts/passport_app_config.py` 算出；完整说明见 [使用说明 §3](../getting-started.md#3-app-选装)。

| 档位 | 菜单里的 App | 语音「打开景点」 |
| --- | --- | --- |
| `full` / `all`（默认） | 全部 51 个 | 可用 |
| `custom` | 配置文件指定（默认清单已开景点） | 视是否开景点 |

`custom` 只裁剪菜单，字体、音频、对讲机这些底层能力都保留；要进一步裁剪源码（精简字体 / no-op 音频 / 去对讲机 / 单页菜单）可用环境变量覆写，见 [使用说明 §3.3](../getting-started.md#33-自定义每个-app-一个开关)。默认 `full` 与只做清单裁剪的 `custom` 实测 `merged_flash.bin` 都在 3,902,000 B 左右；App 的渲染函数仍编进二进制，收拢菜单不省 Flash。

用 esptool 只写应用分区即可，**不要覆盖 NVS**（token 和身份都存在那里）：

```bash
python -m esptool --chip esp32c3 -p <你的串口> -b 460800 \
  --before default-reset --after hard-reset write-flash 0x10000 build/passport_device.bin
```

纪念卡全屏图占用 Flash 数据分区 `0x6D0000`（192KB）。首次部署确认该区间为空，或先整片备份。

## 可移植性：作为一个独立 App

这个 app 的固件侧改动边界是清晰的，方便按需单独取出或移除：

| 位置 | 内容 |
| --- | --- |
| `passport_suite/main/apps.hpp` | `App::Attractions` 枚举项、`kFunctions` 菜单项、`needsInternet/speaksToo` 归类的那一项 |
| `passport_suite/main/ui.cpp` | `ICON_TEMPLE` 字形宏、`appBadge()` 里的天坛 badge、`initAttractions/renderAttractions`、全屏卡与加载遮罩 |
| `passport_suite/main/card_photo.hpp` | Flash 分区 mmap 的全屏图显示模块（仅此 app 用） |
| `passport_connectivity/main/live_services.cpp` | 景点 JSON 解析、`action()` 里的确认键分支 |
| `passport_device/main/native_services.cpp` | `attractions()` 全部网络逻辑与 `kBase` 地址 |
| `scripts/generate_passport_font.py` | `temple()` 字形绘制与 `U+E012` 码点；改动后需重新生成字体 |
| 后端仓库 `xiaozhi-aipassport` | 全部服务端代码，**独立部署** |

**天坛 logo** 不是图片，而是字体里的一个 PUA 字形：`scripts/generate_passport_font.py` 用 PIL 绘制祈年殿剪影（宝顶 + 三层攒尖圆顶 + 台基立柱），RLE 压缩进图标字体，`ui.cpp` 用 `ICON_TEMPLE "\xEE\x80\x92"` 引用。要换 logo，改 `temple()` 后重新运行字体脚本即可。

这个 app 已经是「按需装 app」的第一个样板：`apps.hpp` 的 `appEnabled()` 用 64 位编译期掩码统一收口，`kFunctions` 由 `kAllFunctions` 过滤生成；菜单布局、手机配置页目录、语音识别名、跳页校验都走同一个判断。给下一个 app 加开关，只需在 `App` 枚举登记（枚举即唯一真相源），再到 `config/apps/*.txt` 加一行 `枚举名=on|off` 即可——`passport_app_config.py` 会解析枚举算出掩码，各工程的编译宏由构建脚本统一传入，无需改 `appEnabled()`。

天坛 logo 这次也放大了：字形宽度从 0.8 倍字号改为占满整个 advance，三层檐口和台基同步加宽；菜单里的这个图标改用 24 px 图标字体（其他 app 仍是 20 px），所以在 40 px 图标格里更醒目。

## 状态

- 固件分支：主线 `master`（日常提交在自建 selfhost，按需同步到 GitHub 的 `master`）
- 后端：已部署并验证（建卡 → 打卡 → 拉全屏图全链路 200）
- 编译：ESP-IDF 6.1 设备固件通过；已在真机烧录验证
