# 黑鸽语音：自建后台（xiaozhi-server overlay）

本目录是可公开提交的部署模板与补丁。**不含密钥**。生产 `config.yaml` / `.env` 只放在你自己的机器上。

## 仓库里有什么

| 路径 | 用途 |
|------|------|
| `overlay/` | 挂进 xiaozhi-esp32-server 的补丁（审批、在线 ASR、Hermes 头） |
| `config.example.yaml` | 后台配置模板（复制后改） |
| `env.example` | 环境变量模板（复制为 `.env`） |

## 自建步骤（其他用户）

### 1. 域名与反代

把 HTTPS 域名反代到本机 xiaozhi-server（常见 `8000`）。胸卡固件默认走：

`https://<你的域名>/xiaozhi/ota/`

### 2. 改固件 OTA URL 并刷机

在 `firmware/passport_device`：

- 改 `sdkconfig.defaults` 里的 `CONFIG_PASSPORT_BLACK_DOVE_OTA_URL`，或
- `idf.py menuconfig` → **AI Passport Black Dove** → **Black Dove OTA URL**

示例：

```
CONFIG_PASSPORT_BLACK_DOVE_OTA_URL="https://passport.example.com/xiaozhi/ota/"
```

重新编译并刷机。验证码提示会自动显示该 URL 的主机名。

### 3. 部署后台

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

### 4. ASR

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

`device_mac` 填胸卡 STA MAC。

## Overlay 行为摘要

- `openai.py`：`device_approval`，会话带 `X-Hermes-Device-Approval: 1`
- `connection.py`：拦截 `DEVICE_APPROVAL`，向胸牌发 `type:approval`
- LLM `model_name` / admin `HERMES_MODEL`：示例为 `black-dove`（可改成你的模型名）

## 不要提交

- 填好的 `config.yaml`、`.env`、证书、API Key
- 仅你个人环境可用的 compose 密钥
