# xiaozhi-server overlay（黑鸽本地）

Mini 上 `~/docker-apps/xiaozhi/overlay/` 的归档副本。不含密钥；`config.yaml` / compose 里的密钥仍只放在 Mini。

## 挂载

```yaml
volumes:
  - ../overlay/connection.py:/opt/xiaozhi-esp32-server/core/connection.py:ro
  - ../overlay/openai.py:/opt/xiaozhi-esp32-server/core/providers/llm/openai/openai.py:ro
  - ../overlay/xiaozhi_fallback.py:/opt/xiaozhi-esp32-server/core/providers/asr/xiaozhi_fallback.py:ro
```

## ASR

优先在线小智（`api.tenclass.net`），失败再懒加载 FunASR / SenseVoiceSmall：

```yaml
selected_module:
  ASR: XiaozhiASR

ASR:
  XiaozhiASR:
    type: xiaozhi_fallback
    device_mac: "98:c3:77:f4:45:b8"
    model_dir: models/SenseVoiceSmall
    output_dir: tmp/
    language: auto
```

## 其它本批改动

- `openai.py`：`device_approval`，会话带 `X-Hermes-Device-Approval: 1`
- `connection.py`：拦截 `DEVICE_APPROVAL`，向胸牌发 `type:approval`
- LLM `model_name` / admin `HERMES_MODEL`：`black-dove`
