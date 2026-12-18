# Git 提交与分支规范

本仓库（AI Passport · SoloWorks 独立分支）的版本管理与同步约定。新会话开工前先读这份，照此提交。

## 一、仓库与分支

| 名称 | 地址 | 用途 |
| --- | --- | --- |
| 本地 | 工作目录 | 开发主线，`master` |
| `selfhost`（私有服务器） | 私有 Git 服务器（**地址不写入本文档，向项目维护者索取**） | 日常提交主仓，随时推 |
| `n051epid`（GitHub） | `https://github.com/n051epid/ai-pasaporte-tarjeta.git` | 公开镜像，**按需同步** |
| `origin` | 同 selfhost 地址 | 历史遗留别名，实际用 `selfhost` |

> **安全约定**：私有服务器地址、IP、SSH 用户等信息不写入任何可能同步到公开仓库的文档（含本文件）。私有仓地址只保存在本地 `.git/config` 与维护者处。后续新增私有仓库（如后端 `aipassport-backend`）同理，只登记用途、不登记地址。

- **主干是 `master`**，三个仓库（本地 / 私有 / GitHub）都以 `master` 为唯一主线，保持 ref 一致。不要再用旧分支 `local/device-ui`、`feat/attractions`（历史上出现过，现已废弃，内容都已并入 `master`）。
- **日常开发**：在 `master` 上改、本地提交后推 `selfhost master`。不必每次推 GitHub。
- **同步 GitHub**：用户明确要求时才做，把 `master` 推到 `n051epid master`。
- **同步 GitHub 依赖维护者本机的网络通道**：具体代理与通道配置属于内部运维信息，不在本公开文档展开；通道不可用时按维护者私有说明处理。
- **强推对齐**：只有当 GitHub `master` 落后/分叉、且用户明确同意时才 `--force` 覆盖对齐到正确 ref。强推前先向用户说明「会替换掉若干旧提交」，得到确认再做。

## 二、提交信息规范

Conventional Commits 风格，`类型: 简述`，正文用 `-` 列要点。历史分布以 `feat` / `fix` / `docs` 为主。

```
feat: 联网自动 IP 定位（静默刷新城市+经纬度，开关默认开启）
fix: 语音指令不再卡住：确认键结束、麦克风判断说完
docs: 0.5.50 版本更新说明（联网自动定位城市）
refactor: 移除精简固件档位，只保留 full 与 custom
```

- 类型：`feat` 新功能 / `fix` 修复 / `docs` 文档 / `refactor` 重构 / `security` 安全 / `chore` 杂项。
- **功能类提交（feat/fix）主题末尾带版本号**，格式 `(firmware 0.5.50, assistant 0.1.25)`；只改一处就只写一处，如 `(firmware 0.5.37)`。纯 `docs` 提交可不写，但发布版本说明的 docs 提交主题里带版本号。
- 版本号位置：
  - 固件：`firmware/passport_device/CMakeLists.txt` 的 `project(passport_device VERSION x.y.z)`
  - 电脑助手：`scripts/passport_assistant.py` 的 `VERSION='x.y.z-preview'`
- **发版流程**：改版本号 → 在 `.github/README.md` 顶部加 `## x.y.z 更新：标题` 段落（面向用户、简要列要点）→ 提交版本说明 → 按上节推送。版本更新说明写在 README，**不放 `releases/` 目录，也不用 CHANGELOG 文件**（`releases/` 只放编译出的 bin）。

## 三、提交前检查

- `git status` 确认只暂存本次相关文件。**备份 bin（含真实 token / 身份）、`.secrets/`、build 产物一律不入库**——它们长期显示为未跟踪，属正常，保持未跟踪即可。
- 固件改动跑宿主测试与编译（见 `docs/repo_map.json` 的最小回归命令）；全绿再提交。
- 提交后必要时核对三端 ref 一致：`git rev-parse master` 与两端 `git ls-remote <remote> refs/heads/master`。
