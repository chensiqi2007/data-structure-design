# data-structure-design

本仓库收录数据结构课程的三套完整落地项目，外加一个独立维护的桌面应用：

| 项目 | 主题 | 技术栈 | 目录 |
| --- | --- | --- | --- |
| Time Music Player | 桌面音乐播放器 | Tauri 2 + Vue 3 + TypeScript + Rust | [独立仓库](https://github.com/chensiqi2007/time-music-player) |
| 模拟抖音评论系统 | 多叉树 · 森林 · 深度限制 | C + Node.js(Express) + 单页前端 | [`Simulated-Review-System/`](./Simulated-Review-System) |
| 干员协作网络（社交网络系统） | 邻接表 · 无向图 · BFS/DFS | C + Node.js（零依赖）+ 单页前端 | [`Simulated-Social-Networking-System/`](./Simulated-Social-Networking-System) |
| 数据结构吃豆人 (Pac-Man) | 单链表 · 循环队列/图BFS · 顺序表/排序 · 二叉树 | C++14（闭源加密 SDK）+ WASM + Canvas 前端 | [`Pacman-Game/`](./Pacman-Game) |

课程项目走的是同一套骨架：**C/C++ 引擎持有数据结构与核心逻辑，前端只负责呈现与输入**。
页面上的每个结果都是底层 C/C++ 算出来的，不是前端二次实现——这样「数据结构」才是真的在跑，而不是摆在那里。

---

## 1. Time Music Player

基于 Tauri 2 + Vue 3 + TypeScript + Rust 打造的跨平台液态玻璃（Liquid Glass）桌面音乐播放器，已发布 v1.0.0 正式版。

### 核心亮点

- **七大平台聚合搜索**：网易云、QQ、酷我、酷狗、汽水、Apple Music、YouTube Music 并行检索，支持全平台聚合或单平台筛选；部分曲目受版权/网络限制时自动跨平台匹配可用音源、无感接续。
- **全平台账号登录与音质解锁**：网易云 / QQ / YouTube Music 支持扫码、授权码与 Cookie 登录并同步歌单与红心；酷我 / 酷狗 / 汽水提供内置网页登录（扫码、手机号、账密）与 Cookie 导入；另集成 Time OS 统一认证（本地环回安全登录）。
- **发现歌单、全部榜单与每日推荐**：歌单按「全部、华语、流行、摇滚、电子、轻音乐、ACG、治愈」分类，支持换一批与导入收藏；榜单可点进歌单详情试听；每日推荐结合在线精选与本地收听偏好。
- **液态玻璃交互**：7 套主题（深空黑、赛博霓虹、极光苍穹、落日暮光、深海幽蓝、樱花迷雾、晨曦纯白）+ 简中/繁中/English；全应用自定义右键菜单（立即播放、下一首播放、加入队列、加入歌单、喜欢、搜索同歌手）；全屏歌词可自定义背景；无边框窗口拖拽、`Ctrl + K` 全局搜索、悬浮播放队列抽屉、原生 rodio 无损曲库。

链接：[Time Music Player](https://github.com/chensiqi2007/time-music-player)

---

## 2. 模拟抖音评论系统

把「C 语言多叉树」做成一条完整链路：C 引擎负责数据结构与持久化，Node.js 负责接口，前端还原抖音评论区。
评论区本质是一片森林——每条主评论是一棵多叉树根，回复挂在 `children` 动态数组上。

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

也可以分步执行：`.\build.ps1` 编译，`cd server; npm install`，`node seed.js` 写演示数据，`node server.js` 启动。
命令行版引擎用法与完整说明见 [`Simulated-Review-System/README.md`](./Simulated-Review-System/README.md)。

### 两个 Windows 上的坑

- **中文乱码**：不能用 `-fexec-charset=GBK` —— 控制台是好看了，但 Node.js 子进程拿到的是 GBK 字节流，JSON 直接废掉。改为全程 UTF-8：`-municode` 编译 + `wmain` 取宽字符命令行再转 UTF-8（否则 CRT 会按 CP936 转换 `argv`，中文参数进程序就坏了），运行时 `SetConsoleOutputCP(CP_UTF8)`，文件用二进制模式读写。
- **并发写坏文件**：C 引擎是「读-改-写」模型，两个点赞同时进来会互相覆盖。接口层用 Promise 队列把写操作串行化，C 端再用原子替换写入。

### 截图

![评论区](./Simulated-Review-System/docs/screenshot-comments.png)
![多叉树内存结构](./Simulated-Review-System/docs/screenshot-tree.png)

---

## 3. 干员协作网络（社交网络系统）

用 C 把「好友关系」做成一张无向图：干员是顶点，协作关系是边，邻接表存储。在课程文档要求的 10 个功能之外，
补齐了持久化、图结构可视化、回归测试，并且把邻接表搬上了网页——一个明日方舟风格的可交互终端。

### 架构

```text
浏览器 (public/index.html)              明日方舟风格单页，零构建（内联 CSS/JS）
        │  fetch JSON
        ▼
Node.js 中间层 (server/server.js)       纯 http + child_process + readline，零 npm 依赖
        │  stdin/stdout（TAB 分隔的 JSON 行，一行一条响应）
        ▼
C 邻接表引擎 (social-network/social_network.exe --serve)
        │
        ▼
social-network_data.txt（与 exe 同目录）
```

引擎在 `--serve` 模式下不打印 banner，stdout 只出 JSON、诊断走 stderr；中间层用 `pending` 队列按请求配对响应，
6 秒超时，引擎崩溃后 1.5 秒自动重启。菜单模式（1–13）仍然保留，直接双击 exe 就能用。

### 数据结构

| 结构 | 字段 | 说明 |
| --- | --- | --- |
| `User` | `id / name[64] / exists` | 数组下标即 ID，`exists` 标记槽位有效 |
| `AdjListNode` | `userId / next` | 链表节点只存好友 ID，完整信息回 `users[]` 取 |
| `AdjList` | `head` | 每人一条链表，头插法维护 |
| `Graph` | `users[1000] / adjLists[1000] / userCount / nextId / edgeCount` | `edgeCount` 是不变量，统计边数 O(1) |
| `GraphStats` | 用户数、边数、孤立点、最大/最小度及并列用户、平均度 | 先算后打印，计算与输出分离 |

合法 ID 是 **1..999**（索引 0 空置，`nextId` 只增不减，避免 ID 复用留下悬挂边）。

### 图算法与复杂度

| 功能 | 实现 | 复杂度 |
| --- | --- | --- |
| 添加好友 | 先建两个节点再一起挂链（失败只 `free`，天然事务性） | 查重 O(度)，插入 O(1) |
| 最短路径（几度好友） | BFS，`-1` 拆成 `INVALID` / `UNREACHABLE` 两个状态码 | O(V+E) |
| 共同好友 | 双重循环 | O(度₁×度₂) |
| 推荐好友 | 好友的好友，按共同好友数降序 | O(度 × 平均度) |
| 朋友圈 | DFS 连通分量 | O(V+E) |
| 统计 / 保存 / 加载 | 边数 O(1)，文件读写 O(V+E) | O(V+E) |

### 接口

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/api/graph` | 用户、边、度数 |
| GET | `/api/stats` | 统计信息 |
| GET | `/api/path?from=&to=` | 最短协作链路（含度数、共同同僚） |
| GET | `/api/common?a=&b=` | 共同好友 |
| GET | `/api/recommend?id=` | 推荐同僚（带共同好友数） |
| GET | `/api/component?id=` | 朋友圈（连通分量） |
| GET | `/api/health` | 引擎存活状态 |
| POST | `/api/users` | 登记干员 |
| POST | `/api/friends` · `/api/friends/remove` | 建立 / 解除协作 |
| POST | `/api/reset` | 恢复演示数据 |

### 前端

深色工业风：近黑基底 + 纸白 + 信号橙 + 淡青，切角面板、危险斜纹、等宽技术标签、雷达网格与 `RHODES ISLAND` 水印，按「罗德岛 HR 终端」的语气写文案。

拓扑图不是随机力导向，而是 **BFS 同心环**：以分量内度数最高的干员为圆心，第 k 跳落在第 k 圈，环半径按同层人数自适应，
答辩时可以直接指着圈说「这条链路几跳」。点节点切目标、邻域高亮、最短链路橙色流动虚线；右侧档案可解除协作、看推荐同僚、
查链路、高亮朋友圈；底部统计带实时反映图的不变量。

演示数据是 18 名干员 / 21 条协作链路的罗德岛网络，故意拆成三个连通分量（主分量 13 人、斯卡蒂＋幽灵鲨、银灰／初雪／史尔特尔三角），
所以「朋友圈」和「不可达」现场都能演示。

### 快速开始

```powershell
cd Simulated-Social-Networking-System
.\start.ps1                 # 编译引擎 + 起服务 + 开浏览器，默认 3000
.\start.ps1 -Port 4000      # 换端口
.\social-network\tests\run-tests.ps1   # 回归测试，3 项全绿
```

命令行版与完整说明见 [`Simulated-Social-Networking-System/README.md`](./Simulated-Social-Networking-System/README.md)。

### 截图

![干员协作网络](./Simulated-Social-Networking-System/docs/ui-1600.png)

---

## 4. 数据结构吃豆人（Pacman-Game）

基于闭源引擎接口（`IGame`）构建的 C++14 吃豆人工程，同时提供 **Windows 控制台版** 与 **WebAssembly 前端 Canvas 版**。

### 架构

```text
浏览器 (web/index.html + app.js)      暗色霓虹街机 Canvas + 技能树/排行榜面板
        │  TypedArray 零拷贝缓冲 + C-ABI
        ▼
C++14 WASM / Win64 核心               ds/ 手写数据结构 + game/PacmanGame
        │  构建期自动校验解包（sdk/nebula/vault/*.nse）
        ▼
闭源引擎 SDK（仅公开头文件 + 加密静态库）
```

### 数据结构与功能

| 功能模块 | 数据结构 / 算法 | 说明 |
| --- | --- | --- |
| 豆子管理 | 单链表 `DotLinkedList` | 迷宫豆子初始化插入、吃豆按坐标删除、遍历同步与计数 |
| 幽灵追踪 | 循环队列 `CircularQueue` + 网格图 `GridGraph` | BFS 最短路径追踪吃豆人，支持前驱回溯与广度优先遍历序列 |
| 排行榜 | 顺序表 `SeqList` + 冒泡 / 选择 / 快速排序 | 固定容量顺序表记录，默认快排降序；控制台持久化 `leaderboard.txt`，前端 `localStorage` |
| 技能树 | 二叉树 `SkillTree` | 先序遍历、总结点数（7）/ 深度（3）/ 叶子数（4）统计；按分数解锁并实际生效（加速、+1 命、穿墙、无敌） |

### 引擎封装与加密

- `sdk/nebula/include/engine/` 仅暴露最小接口头文件，不包含引擎内部源码。
- 静态库经 `strip` 剥离调试符号后，通过 `sdk_vault.py`（Random Salt + SHA-256 CTR + HMAC-SHA256）加密封存为 `.nse` 文件；构建时自动解包到临时目录并开启 `-s -Wl,--gc-sections`，构建结束立即清理。

### 快速开始

```powershell
cd Pacman-Game
.\build.ps1 -Test       # 运行 C++ 数据结构与玩法单元测试
.\build.ps1             # 构建控制台版 build\pacman.exe
.\serve_web.ps1         # 启动前端服务，访问 http://127.0.0.1:8788/
```

完整说明见 [`Pacman-Game/README.md`](./Pacman-Game/README.md)。

---

## 课程项目的共同约定

- **单一数据源**：数据结构和算法只在底层 C/C++ 里实现一份，前端不复制核心逻辑。
- **一键脚本**：提供 `build.ps1`、`start.ps1` / `serve_web.ps1` 一键编译与启动，`README.md` 写清架构、数据结构与测试。
- **数据落在引擎旁边**：数据文件与构建产物均已加入 `.gitignore`。
- **可验证**：均配备回归测试或单元/WASM 烟测。
