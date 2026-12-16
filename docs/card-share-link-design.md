# 景点卡牌分享链接设计（不记名 capability URL）

状态：**已实施（2026-12-16）**。后端代码在自建服务器 `docker-apps/xiaozhi`（Mac mini 上的 `admin/`），本仓库只存方案与固件侧约定。

- 最终卡面样图：`docs/design/card-final.png`（线上真实生成的 900×1200 卡图）。
- 实施落点（自建服务器 `admin/`）：
  - `card_image.py`：卡图为「景点照片满版主视觉 + 文字/码透明浮层」，二维码在信息区右侧第三列（淡白底、深绿码点、无外框），白色条码横排最下方（无底框），底部单行标语 + 品牌行，删除打卡人数行；含 `display_id` 兜底，避免空值导致条码退化。
  - `app.py`：`_migrate_share_token()` 加列 + 幂等回填；`_attraction_card_payload()` 带出 `share_token`/`share_url` 并对新卡自愈补发 token；新增只读端点 `GET /c/{token}` 与 `/c/{token}/image.png`（noindex + 缓存头）。
  - `badge_api.py`：固件取图路径传打卡设备 MAC（卡面标签「打卡设备」）。
  - `requirements.txt`：`qrcode==8.2`；容器重建，存量卡一次性重生成主图/缩略图/RGB565。
  - 冒烟通过：分享页/图 200、错误 token 404、固件鉴权 422、二维码与真实 token 0 差异可扫。

## 目标

让每张纪念卡在**生成时**就自带一个唯一的分享网址；别人拿到这个网址（典型方式是扫卡上的二维码）就能看到这张卡并保存到手机。全程不需要用户注册、登录、后台管理，也不需要把卡牌"归属"到某个账号。

设计原则：**读写分离**。写入（打卡建卡）继续走固件鉴权接口；分享（读取单张卡）是公开的、只读的、靠不可猜测的 token 保护。

## 背景：网页打卡已关闭，只保留固件打卡（2026-12-16）

后端历史上同时存在两套打卡接口，网页那套无鉴权、不区分用户（靠签名 token 认访客，每个浏览器一个会员号），存在串卡风险。现已决定**网页打卡不做、不暴露给用户**，全部走硬件（固件）打卡。

| 入口 | 路径前缀 | 状态 | 鉴权 |
| --- | --- | --- | --- |
| 胸牌固件 | `/api/badge/attractions/*` | ✅ 保留，唯一打卡入口 | `Device-Id` + Bearer token + TOFU，每设备独立 |
| 网页 `/attractions` + `/api/attractions/*` | — | ⛔ 已关闭（对外 404） | — |

关闭方式：`admin/app.py` 中间件 `web_attractions_gate` 按环境变量 `WEB_ATTRACTIONS_ENABLED` 拦截（默认 `0`，关闭），页面 `/attractions` 与全部 `/api/attractions/*` 返回 404；首页「景点卡牌」入口链接已移除。固件与分享路径不在拦截范围内。将来若要恢复，设 `WEB_ATTRACTIONS_ENABLED=1` 重启即可。

冒烟验证（内外网一致）：网页入口 404、首页 200、固件接口匿名 422、分享 `/c/{token}` 与 `/image.png` 200。

## 方案（已实施）

### 1. 分享 token

- 建卡由后端生成 `share_token = secrets.token_urlsafe(16)`（约 128 bit 熵），写入卡记录。
- **URL 里只放 token**，不放自增 `id`——自增 id 可枚举，放进免鉴权 URL 等于把全部卡暴露给爬虫。
- token 一旦生成不再变化、不过期（纪念卡是长期收藏品）。如需"作废"能力，留 `revoked` 字段，分享端点检查即可（当前未启用）。

分享 URL 结构：

```text
https://aipassport.soloworks.online/c/<share_token>
```

设备 MAC 卡片上有展示（见下），但**不进分享 URL**——URL 只靠随机 token 保护，可安全缓存、不泄露身份。

### 2. 只读分享端点

公开端点（无需任何鉴权头）：

```text
GET /c/{share_token}
  → 200  HTML：这张卡的展示页（大图 + 长按保存提示 + 景区名/打卡时间/卡号）
  → 404  未知 token

GET /c/{share_token}/image.png
  → 200  image/png：900×1200 纪念卡原图，可直接保存
  → 404
```

约束：

- 只按 token 精确查卡，**不提供列表、不提供搜索、不返回其他卡的任何信息**。
- 两种响应都带 `Cache-Control: public, max-age=86400`（URL 不可猜测，可安全缓存）。
- HTML 加 `<meta name="robots" content="noindex, nofollow">`，避免搜索引擎收录别人的卡。
- 展示页 HTML 本身只放景区名、城市、收藏序号和图片；不在 HTML 里单独列 MAC 或坐标。卡面上本就展示打卡设备 MAC 和景点坐标（见下），那属于卡图内容，按"公开硬件身份"处理。

### 3. 卡面布局（最终版，以 `docs/design/card-final.png` 为准）

900×1200 竖版，自上而下（景点照片满版做主视觉，文字与码都是透明浮层，不压暗照片）：

| 区域 | 内容 | 说明 |
| --- | --- | --- |
| 页眉 | 左 `AI PASSPORT`，右「景点纪念卡」 | 白色小字 |
| 主视觉 | 景点照片满版 | 主体居中裁切，保持原亮度不压暗 |
| 景区信息 | 城市、景区名（大白字）、地址 | 白字 + 柔和阴影浮在照片上 |
| 信息区左两列 | 打卡时间 / 打卡设备（MAC）/ 收藏序号 / 景点坐标 | 标签金色小字、值白色；**MAC 去冒号大写公开显示，标签为「打卡设备」** |
| 信息区第三列 | **二维码** | 淡白底、深绿码点、无外框；上下沿与左两列齐平；无提示文字 |
| 底部 | 白色 CODE128 条码（编码打卡设备 MAC / 会员号）+ 单行标语 `COLLECT THE MOMENT · KEEP THE JOURNEY` | 条码无底框，横排 widest |
| 页脚 | 居中大写 `AIPASSPORT · SOLOWORKS · ONLINE` | 半透明白小字，与页眉呼应 |

实现要点：

- 二维码内容是 `https://aipassport.soloworks.online/c/<share_token>`，用 `qrcode` 库生成、纠错级别 M，按整数模块逐格绘制；生成顺序为**先有 token → 再画码 → 卡图落盘**，保证码里的 URL 与入库 token 一致。
- 淡白底（约七成不透）是扫码率与美观的折中：完全透明时浅色模块落在深色照片上会扫不出来。
- 条码用 CODE128 编码身份标识（MAC 或会员号）；`display_id` 为空时渲染层兜底从卡记录还原身份，杜绝退化成单字符 `0` 的那类 bug。
- 胸牌端无需改显示逻辑：全屏展示仍是拉取卡对应的成品 PNG / RGB565。

> 真机注意：胸牌屏幕只有 240×320，二维码缩到那么小基本扫不出来。链路是：胸牌打卡 → 存高清卡到手机 → 扫卡上的二维码分享给别人。不要指望扫胸牌屏幕。

### 4. 手机端"保存到相册"

- 分享页首屏直接显示大图和"长按图片保存到相册"提示。
- iOS Safari 对 `<a download>` 支持有限，以长按保存为主；Android Chrome 的 `download` 属性正常。

### 5. 数据库改动

`attraction_cards` 表增列：

```sql
ALTER TABLE attraction_cards ADD COLUMN share_token TEXT UNIQUE;
```

- 启动时 `_migrate_share_token()` 幂等加列并回填存量卡；`_attraction_card_payload()` 对新卡/老卡在首次取用时自愈补发 token。
- 当前未加 `revoked` 字段（需要撤回时再补）。

### 6. 与网页打卡的关系

- 网页打卡已整体关闭（见「背景」），本方案不依赖它。
- 唯一打卡入口是固件 `/api/badge/attractions/*`；分享 `/c/{token}` 只读，不产生打卡。

## 安全小结

| 风险 | 措施 |
| --- | --- |
| 猜 URL 遍历别人的卡 | token 128 bit 随机、不可枚举；URL 不放 MAC / 自增 id |
| 搜索引擎收录 | `noindex` + `nofollow` |
| 他人调接口刷卡耗配额 | 写入端点仍走固件 token 鉴权，分享端点只读 |
| 链接泄露后想撤回 | 预留 `revoked` 字段，置 1 后端点返回 404（未启用） |
| 身份字段外泄 | 分享 URL 不含身份；卡面公开的 MAC 是**硬件身份标识、非凭证**，凭证是固件 NVS 里的 Bearer token，二者分离 |

说明：设备 MAC 在卡面以「打卡设备」公开显示是产品设计——它用于辨识是哪台设备打卡，不作鉴权凭证；后端按 MAC 记住 token 的 SHA256（TOFU），只有 MAC 没有 token 无法调用任何接口。

## 回滚

改前文件备份在服务器 `admin/_sharework/`（`*.before-relabel`、`*.before-brandfix`、`*.before-barcodefix`、`*.orig`、`*.before-share`），按时间点选择回退。
