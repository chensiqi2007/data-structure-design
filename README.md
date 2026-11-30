# data-structure-design

本仓库收录两个独立项目，一个偏工程实践，一个偏数据结构落地：

| 项目 | 技术栈 | 目录 |
| --- | --- | --- |
| Time Music Player（音乐播放器） | Tauri 2 + Vue 3 + TypeScript + Rust | 见下方说明 |
| 模拟抖音评论系统（评论多叉树） | C + Node.js(Express) + 单页前端 | [`Simulated-Review-System/`](./Simulated-Review-System) |

---

## 音乐播放器
### Time Music Player 

Time Music 是一款基于 Tauri 2 + Vue 3 + TypeScript + Rust 打造的跨平台液態玻璃（Liquid Glass）桌面音乐播放器。经过多个预览版本的打磨与功能完善，现正式推出 v1.0.0 正式版。
### 核心亮点
1. 七大平台全网聚合搜索与智能播放
多音源并行检索：支持同时搜索 网易云音乐、QQ 音乐、酷我音乐、酷狗音乐、汽水音乐、Apple Music、YouTube Music，支持全平台聚合或单平台精准筛选。
智能音源回退与断流自癒：当部分曲目受限于版权或网络环境无法直接获取音频流时，自动跨平台匹配可用音源无感接续播放。
2. 全平台账号登录与 VIP 音质解锁
网易云音乐 / QQ 音乐 / YouTube Music：支持二维码扫码、授权码及 Cookie 登录，同步个人歌单与红心收藏。
酷我音乐 / 酷狗音乐 / 汽水音乐：新增内置网页登录（支持扫码、手机号、账号密码）及 Cookie 导入，解锁对应平台会员与完整音质。
URL Time Passport SSO：集成 Time OS 统一认证中心，支持桌面端本地环回安全登录。
3. 发现歌单、全部榜单与每日推荐
发现歌单：支持按「全部、华语、流行、摇滚、电子、轻音乐、ACG、治愈」等分类浏览全网热门歌单，支持一键「换一批」与导入/收藏至本地歌单。
全部榜单：支持查看完整官方榜单并直接进入歌单详情试听。
每日推荐：结合在线精选与本地收听偏好生成每日推荐曲目，支持随时刷新。
4. Liquid Glass 液态玻璃交互体验
7 套内置主题 + 多语言：提供 Apple 深空黑、赛博霓虹、极光苍穹、落日暮光、深海幽蓝、樱花迷雾与晨曦纯白（浅色模式），支持简体中文 / 繁体中文 / English。
全应用自定义右键菜单：全面接管系统右键，歌曲列表支持一键「立即播放、下一首播放、添加到播放队列、添加到歌单、喜欢 / 取消喜欢、搜索同歌手作品」；输入框与全局区域均配备液态玻璃快捷菜单。
全屏歌词自定义背景：支持自定义歌词页背景风格与背景图片。
无边框窗口与快捷操作：完善无边框窗口顶部标题栏拖拽体验，支持 Ctrl + K 全局搜索快捷键、悬浮播放队列抽屉与原生 rodio 本地无损曲库引擎。

链接：[Time Music Player](https://github.com/chensiqi2007/time-music-player)

---

## 模拟抖音评论系统

把「C 语言多叉树」做成一条完整链路：C 引擎负责数据结构与持久化，Node.js 负责接口，前端还原抖音评论区。评论区本质是一片森林——每条主评论是一棵多叉树根，回复挂在 `children` 动态数组上。

### 架构

```text
浏览器 (public/index.html)
        │  fetch JSON
        ▼
Node.js 中间层 (server/server.js)      Express + 串行队列互斥锁 + 原子写盘
        │  child_process.execFile（参数数组，免转义）
        ▼
C 多叉树引擎 (core/comment_system.exe)  读 JSON → 建树 → 一次操作 → 写 JSON
        │
        ▼
data/comments.json（UTF-8）
```

### 数据结构

- `CommentNode`：`id / author / content / timestamp / likeCount`，加上 `parent`、`children`（二级指针动态数组）、`childCount`、`childCapacity`、`depth`。
- `CommentSystem`：森林结构，`rootComments` 动态数组 + `nextId`。
- 扩容：节点子数组与森林数组均为 **4 → 8 → 16** 翻倍（`realloc`），前端「树结构」面板实时显示每个节点的 `childCount / childCapacity`。
- 深度限制：`MAX_DEPTH = 3`，主评论 `depth = 0`，第 4 层继续回复会被拒绝。
- 删除：后序遍历释放整棵子树，父节点数组前移补位；主评论还要从森林数组移除。
- 持久化：CLI 无状态，每次「读文件 → 建树 → 操作 → 写回」，写盘走 `.tmp` + 原子替换。

### 接口

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/api/comments` | 整片森林 + 统计（主评论数、总评论数、平均回复数、最大层级） |
| GET | `/api/search?mode=author\|content\|id&q=` | 检索 |
| POST | `/api/comments` | 发表主评论 |
| POST | `/api/comments/:id/reply` | 回复，超过 3 层返回 400 |
| POST | `/api/comments/:id/like` | 点赞 |
| DELETE | `/api/comments/:id` | 级联删除，返回影响节点数 |

### 前端

上半屏是「视频页」，下半屏是白色评论半屏：头像按昵称哈希取色、`@被回复人` 高亮、点赞乐观更新（失败回滚）、子回复逐层缩进并自动折叠、底部固定输入栏支持「回复 @xxx」态。右侧抽屉按前序遍历展示多叉树内存结构，可直接删节点。

### 快速开始

```powershell
cd Simulated-Review-System
.\start.ps1          # 编译引擎 + 装依赖 + 写种子数据 + 起服务
# 打开 http://localhost:3000
```

也可以分步执行：`.\build.ps1` 编译，`cd server; npm install`，`node seed.js` 写演示数据，`node server.js` 启动。命令行版引擎用法与完整说明见 [`Simulated-Review-System/README.md`](./Simulated-Review-System/README.md)。

### 两个 Windows 上的坑

**中文乱码**：不能用 `-fexec-charset=GBK` —— 控制台是好看了，但 Node.js 子进程拿到的是 GBK 字节流，JSON 直接废掉。改为全程 UTF-8：`-municode` 编译 + `wmain` 取宽字符命令行再转 UTF-8（否则 CRT 会按 CP936 转换 `argv`，中文参数进程序就坏了），运行时 `SetConsoleOutputCP(CP_UTF8)`，文件用二进制模式读写。

**并发写坏文件**：C 引擎是「读-改-写」模型，两个点赞同时进来会互相覆盖。接口层用 Promise 队列把写操作串行化，C 端再用原子替换写入。

### 截图

![评论区](./Simulated-Review-System/docs/screenshot-comments.png)
![多叉树内存结构](./Simulated-Review-System/docs/screenshot-tree.png)
