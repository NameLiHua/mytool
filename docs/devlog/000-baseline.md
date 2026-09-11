# 000 - 基线：自研启动器 v1.0 上线

- 日期：2026-09-11
- 状态：已上线（发布于 `publish/`，自启已切换）

## 内容

首个可运行版本，替代 Flow Launcher（实测稳态 416MB）与 uTools（364MB）。功能只有两个：

1. Alt+Q 唤起，模糊搜应用回车启动（开始菜单 .lnk/.appref-ms + 注册表 App Paths + UWP shell:AppsFolder，按名去重）
2. Everything 文件秒搜（捆绑 voidtools SDK，IPC 依赖本机常驻的 Everything 1.4.1.1026）

支持拼音全拼/首拼（TinyPinyin.Net 反射加载，缺失自动降级）、Ctrl+Enter 定位文件所在目录、Esc/失焦隐藏。

## 实测（基线数据，作为提速对照）

| 指标 | 数值 |
|---|---|
| 闲置（隐藏后）工作集 | 17~25 MB（每次隐藏强制 GC+SetProcessWorkingSetSize） |
| 使用中工作集 | ~114 MB |
| 私有内存 | ~66 MB |
| 搜索感知延迟 | **200~400ms**（120ms 防抖 + 图标串行提取 + 全部就绪才上屏） |
| 冷启动感 | 每次唤起后首次输入有缺页回填钝感 |

## 已知问题（001 待解决）

搜索"不丝滑"，四个延迟叠加：120ms 防抖、应用行/文件行图标串行提取（SHGetFileInfo 冷缓存 5~30ms/个）、Everything 查询排在中间、全部完成才一次性上屏；外加隐藏即回收导致的唤起冷启动。

详见 [001 - 提速改造](001-speed.md)。
