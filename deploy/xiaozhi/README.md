# 黑鸽语音：功能与自建

本目录是可公开提交的部署模板与补丁。**不含密钥**。生产 `config.yaml` / `.env` 只放在你自己的机器上。

## 功能是什么

AI 身份卡菜单里的 **黑鸽语音**，和 **小智语音** 一样是实时语音对话（按确认说话、打断、音量上下键），协议也兼容 xiaozhi WebSocket。差别在接入与能力：

| | 小智语音 | 黑鸽语音 |
|--|----------|----------|
| OTA / 绑定 | 官方 `api.tenclass.net` / xiaozhi.me | 你自己的域名（Kconfig） |
| 对话后端 | 官方小智云 | 自建 xiaozhi-server + Hermes（或其它 OpenAI 兼容 LLM） |
| 设备审批 | 无（本栈） | 支持：Hermes 要执行电脑命令时，AI 身份卡显示「要执行：…」，确认允许 / 下键取消 |
| 验证码提示 | xiaozhi.me | 自动显示你配置的 OTA 主机名 |

链路概览：

```text
AI 身份卡「黑鸽语音」
  → HTTPS OTA（你的域名 /xiaozhi/ota/）拿 WebSocket 地址
  → 自建 xiaozhi-server（本目录 overlay）
  → LLM：Hermes / OpenAI 兼容
  → ASR：默认再转官方小智云 api.tenclass.net（可换）
```

相关固件代码：`App::BlackDove`，OTA 常量 `CONFIG_PASSPORT_BLACK_DOVE_OTA_URL`（`firmware/passport_device`）。

## 仓库里有什么

| 路径 | 用途 |
|------|------|
| `overlay/` | 挂进 xiaozhi-esp32-server 的补丁（审批、在线 ASR、Hermes 头） |
| `config.example.yaml` | 后台配置模板（复制后改） |
| `env.example` | 环境变量模板（复制为 `.env`） |

## 自建步骤（其他开发者）

### 1. 域名与反代

把 HTTPS 域名反代到本机 xiaozhi-server（常见 `8000`）。AI 身份卡固件走：

`https://<你的域名>/xiaozhi/ota/`

### 2. 改固件 OTA URL

在 `firmware/passport_device`：

- 改 `sdkconfig.defaults` 里的 `CONFIG_PASSPORT_BLACK_DOVE_OTA_URL`，或
- `idf.py menuconfig` → **AI Passport Black Dove** → **Black Dove OTA URL**

示例：

```
CONFIG_PASSPORT_BLACK_DOVE_OTA_URL="https://passport.example.com/xiaozhi/ota/"
```

验证码提示会从该 URL 解析主机名（无需再改文案）。**没有设置页可改**；这是编译期配置，适合开发者自建。

若本机已有 `sdkconfig`，改 defaults 后可能要同步进去，或删掉该项让构建从 defaults 合并。

### 3. 编译固件

仓库根目录（需本机 ESP-IDF 6.1；本仓库脚本会走 `~/.local/share/esp32-agent` 若已安装）：

```bash
bash scripts/build_passport_suite.sh device
```

成功标志含 `SUITE_BUILD_OK`。产物：

- `firmware/passport_device/build/passport_device.bin`（应用）
- `firmware/passport_device/build/merged_flash.bin`（整片，从 `0x0`）

可选自检：

```bash
python3 -m unittest tests.test_black_dove_ota -v
```

### 4. 刷机

日常迭代（保留 Wi‑Fi / NVS 等，只写应用分区）：

```bash
# PORT 例：macOS /dev/cu.usbmodem101
python -m esptool --chip esp32c3 -p PORT -b 921600 write-flash \
  --flash-mode keep --flash-freq keep --flash-size keep \
  0x10000 firmware/passport_device/build/passport_device.bin
```

整片刷新（会动 bootloader / 分区表；可能影响已有数据，慎用）：

```bash
python -m esptool --chip esp32c3 -p PORT -b 921600 write-flash \
  --flash-mode dio --flash-freq 80m --flash-size 8MB \
  0x0 firmware/passport_device/build/merged_flash.bin
```

更完整的备份 / 擦除说明见仓库 `.github/README.md` 刷机章节。

### 5. 部署后台

1. 部署 [xiaozhi-esp32-server](https://github.com/xinnan-tech/xiaozhi-esp32-server)（Docker 或本机）。
2. 挂载本目录 `overlay/`：

```yaml
volumes:
  - ../overlay/connection.py:/opt/xiaozhi-esp32-server/core/connection.py:ro
  - ../overlay/openai.py:/opt/xiaozhi-esp32-server/core/providers/llm/openai/openai.py:ro
  - ../overlay/xiaozhi_fallback.py:/opt/xiaozhi-esp32-server/core/providers/asr/xiaozhi_fallback.py:ro
```

3. 复制并填写模板（勿提交）：

```bash
cp config.example.yaml /path/to/data/config.yaml
cp env.example /path/to/.env
```

4. 把 `LLM.HermesLLM` 指到你的 Hermes（或其它 OpenAI 兼容端）：`base_url` / `model_name` / `api_key`。`HERMES_MODEL` 与 `model_name` 保持一致即可。

### 6. ASR

默认只走在线小智（`api.tenclass.net`）。失败返回空文本，不加载 FunASR / SenseVoice，方便把 Docker 内存压到约 2G。

```yaml
selected_module:
  ASR: XiaozhiASR

ASR:
  XiaozhiASR:
    type: xiaozhi_fallback
    device_mac: "aa:bb:cc:dd:ee:ff"
    output_dir: tmp/
```

`device_mac` 填 AI 身份卡 STA MAC。

### 7. 设备上怎么验收

1. 打开 **黑鸽语音**，能连上你的后台（未绑定时验证码页主机名应是你的域名）。
2. 对讲一轮：听得到回复。
3. （可选）触发需审批的电脑命令：屏上「要执行：…」，确认允许 / 下键取消。

## Overlay 行为摘要

- `openai.py`：`device_approval`，会话带 `X-Hermes-Device-Approval: 1`
- `connection.py`：拦截 `DEVICE_APPROVAL`，向 AI 身份卡发 `type:approval`
- LLM `model_name` / admin `HERMES_MODEL`：示例为 `black-dove`（可改成你的模型名）

## 不要提交

- 填好的 `config.yaml`、`.env`、证书、API Key
- 仅你个人环境可用的 compose 密钥
