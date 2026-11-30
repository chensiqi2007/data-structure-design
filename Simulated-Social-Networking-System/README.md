# 干员协作网络 · 社交网络系统（邻接表 / 无向图）

用 C 语言把「好友关系」做成一张无向图：干员是顶点，协作关系是边，邻接表存储；图算法全部在 C 里跑，
外面套一层零依赖 Node 中间层和一个**明日方舟风格**的单页前端，把数据结构课上那张抽象的邻接表变成能点、能查、能算的可视化终端。

演示数据是一张 18 名干员 / 21 条协作链路的罗德岛网络，故意拆成三个连通分量（主分量 13 人、斯卡蒂＋幽灵鲨 2 人、银灰／初雪／史尔特尔 3 人三角），
所以「朋友圈（连通分量）」「不可达路径」在演示时都看得到。

## 目录结构

```
Simulated-Social-Networking-System/
├── social-network/
│   ├── social_network.c          单一源文件：数据结构 → 图算法 → 持久化 → 菜单 → JSON 引擎模式
│   ├── social_network.exe        编译产物
│   └── tests/
│       ├── run-tests.ps1         回归测试（每个用例独立临时目录，互不污染数据）
│       ├── case_basic.txt        首次运行 + 全部菜单
│       ├── case_invalid.txt      非法输入、越界 ID、自环、重复边
│       ├── case_first_run.txt    建库 + 加好友 + 退出保存
│       └── case_reload.txt       重启加载 + 查询
├── server/server.js              零 npm 依赖的 HTTP 层（http + child_process + readline）
├── public/index.html             单页前端（内联 CSS/JS，无构建步骤）
├── docs/
│   ├── assignment/               题目材料（原始 Markdown 与配图）
│   └── ui-*.png                  界面截图（1600 / 1280 / 1024 / 820 宽 + 弹窗）
├── build.ps1                     一键编译
├── start.ps1                     编译 + 起服务 + 开浏览器
└── README.md
```

## 快速开始

```powershell
.\start.ps1                 # 起服务并自动打开浏览器，默认 http://127.0.0.1:3000
.\start.ps1 -Port 4000      # 换端口
.\start.ps1 -NoBrowser      # 只起服务
```

只想跑控制台版本 / 只跑测试：

```powershell
.\build.ps1                                  # 编译（需要 gcc / MinGW-w64）
.\social-network\social_network.exe          # 控制台菜单 1–13
.\social-network\tests\run-tests.ps1         # 回归测试，3 项全绿
```

想用 Dev C++ 的话，直接打开 `social-network\social_network.c` 按 F11 即可；用 gcc 命令行：

```powershell
gcc -std=c11 -Wall -Wextra -O2 -finput-charset=UTF-8 -fexec-charset=UTF-8 `
    social-network/social_network.c -o social-network/social_network.exe
```

首次运行找不到数据文件时会播种演示网络（18 名干员 / 21 条链路），之后每次改动都落盘到
**与 exe 同目录**的 `social_network_data.txt`。

## 三层架构

```
public/index.html  ──HTTP──▶  server/server.js  ──stdin/stdout（TAB 分隔的 JSON 行）──▶  social_network.exe --serve
   明日方舟风格单页             零依赖静态托管 + REST + 子进程管理                    C 引擎，数据结构的唯一真相源
```

- **C 引擎**持有邻接表，是唯一的数据源；`--serve` 模式下不打印 banner，stdout 只出 JSON，一行一条响应，诊断信息走 stderr。
- **Node 中间层**用 `child_process` 拉起引擎，维护 `pending` 队列按请求配对响应，6 秒超时，引擎崩溃后 1.5 秒自动重启；同时负责静态托管和目录穿越防护。
- **前端**只读接口、只发指令，不复制任何算法——最短路径、共同好友、推荐、连通分量全部由 C 计算，保证「页面上看到的就是 C 算出来的」。

### 引擎协议（`--serve` 模式）

| 请求 | 说明 |
| --- | --- |
| `LIST` | 全图：用户 + 度数 + 边表 |
| `ADDUSER\t<名称>` | 新增干员，自动分配 ID |
| `ADDFRIEND\t<a>\t<b>` | 建立协作（事务性：两个节点都建好才挂链） |
| `DELFRIEND\t<a>\t<b>` | 解除协作 |
| `PATH\t<a>\t<b>` | BFS 最短链路，返回路径、度数、共同同僚 |
| `COMMON\t<a>\t<b>` | 共同好友 |
| `RECOMMEND\t<a>` | 好友的好友，按共同好友数降序 |
| `COMPONENT\t<a>` | 朋友圈（DFS 连通分量） |
| `STATS` | 统计信息 |
| `SAVE` / `RESET` / `QUIT` | 落盘 / 恢复演示数据 / 退出 |

字段用 TAB 分隔（用户名可以含空格），非法参数返回 `{"ok":false,"code":"…","message":"…"}`，用错误码而不是裸文本，前端据此给出中文提示。

### HTTP 接口

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/api/graph` | 用户、边、度数 |
| GET | `/api/stats` | 统计信息 |
| GET | `/api/path?a=&b=` | 最短链路 |
| GET | `/api/common?a=&b=` | 共同好友 |
| GET | `/api/recommend?a=` | 推荐同僚 |
| GET | `/api/component?a=` | 朋友圈 |
| GET | `/api/health` | 引擎存活状态 |
| POST | `/api/users` | 登记干员 |
| POST | `/api/friends` | 建立协作 |
| POST | `/api/friends/remove` | 解除协作 |
| POST | `/api/reset` | 恢复演示数据 |

## 前端

**视觉**：近黑基底（#07080A）+ 纸白 + 信号橙（#FF5A1F）+ 淡青，切角面板（`clip-path`）、危险斜纹、等宽小字技术标签、
DIN 感字体栈、雷达网格与 `RHODES ISLAND` 水印，整体按罗德岛 HR 终端「干员档案」的语气来写。

**交互**：

- 左栏干员名册：`/` 键聚焦检索，按代号过滤。
- 中央拓扑图：节点＝干员，连线＝协作；点节点切换目标，邻域与最短链路高亮，路径用橙色流动虚线标出。
- 右侧档案：直接协作（可解除）、推荐同僚（带共同好友数）、BFS 链路查询、朋友圈高亮。
- 底部统计带：干员数 / 链路数 / 孤立个体 / 平均连接 + 系统条。
- 弹窗：登记干员、重载示例（清空后恢复 18 人演示网络）。

**布局不是随机的力导向**，而是「BFS 同心环」：以分量内度数最高的干员为圆心，**第 k 跳落在第 k 圈**，环半径按同层节点数量自适应，
再整体缩放到占满画布。这样截图和答辩时可以直接指着圈说「这条链路几跳」，和 BFS 的语义完全一致；其余连通分量贴在画布两侧单独成团。

**响应式**：≥1180 三栏；860–1180 收窄两侧仍保三栏；≤860 竖排（名册横向滚动 + 拓扑 + 档案）。`viewBox` 按容器实际像素设置，
窗口缩放会重算布局，节点文字始终保持设计尺寸而不是被整体缩小。

![界面](docs/ui-1600.png)

## 数据结构

| 结构 | 字段 | 说明 |
| --- | --- | --- |
| `User` | `id / name[64] / exists` | 数组下标即 ID，`exists` 标记该槽位是否有效 |
| `AdjListNode` | `userId / next` | 链表节点只存好友 ID，完整信息回 `users[]` 取 |
| `AdjList` | `head` | 每个用户一条链表，头插法维护 |
| `Graph` | `users[1000] / adjLists[1000] / userCount / nextId / edgeCount` | `edgeCount` 是维护出来的不变量，统计边数 O(1) |
| `GraphStats` | 用户数、边数、孤立点数、最大/最小度及其用户列表、平均度 | 先算后打印，计算与输出分离 |

合法 ID 是 **1..999**（索引 0 空置，`nextId` 只增不减，避免 ID 复用留下悬挂边）。

## 功能与复杂度

| 功能 | 函数 | 复杂度 |
| --- | --- | --- |
| 添加用户 | `addUser` | O(1) |
| 添加好友 | `addFriend` | 查重 O(度)，插入 O(1) |
| 删除好友 | `removeFriend` | O(度) |
| 最短路径（几度好友） | `findShortestPath` | BFS，O(V+E) |
| 共同好友 | `findCommonFriends` | O(度₁×度₂) |
| 推荐好友（按共同好友数降序） | `recommendFriends` | O(度 × 平均度) |
| 朋友圈（连通分量） | `findConnectedComponent` | DFS，O(V+E) |
| 统计信息 | `computeStatistics` | O(V+E)，边数 O(1) |
| 保存 / 加载 | `saveToFile` / `loadFromFile` | O(V+E) |

菜单 1–10 与课程文档一一对应，另外补了 11 保存数据、12 加载数据、13 打印图结构（把「数组 + 链表」的存储形态直接画出来，复习邻接表时很直观）。

## 与文档示例代码的差异（也就是文档里那两个"你觉得这段代码写得怎么样"）

### `addFriend` 的问题

1. **越界风险**：只判断 `users[id].exists`，不判断 `1 <= id < MAX_USERS`。菜单里 `scanf("%d")` 读进来的任何整数都会直接当索引用，`users[1000]`、`users[-1]` 都是未定义行为。
2. **返回码语义太窄**：`int` 只返回 0/1，"用户不存在 / 自环 / 已重复 / 内存不足"四种失败挤成一个 0，界面没法给出准确提示。→ 改成 `Status` 枚举。
3. **数据层打印 UI**：函数内部 `printf`，导致批量导入、写文件、单元测试都没法静默调用。→ 数据层只返回状态码，提示统一由交互层输出。
4. **查重只查单向**：只遍历 `userId1` 的链表就断言"已经是好友"，默认无向图永远对称。一旦数据文件里出现单向边，判断就错，还会把错误继续放大。
5. **靠手工补偿来回滚**：`node1` 已经挂进链表后才去建 `node2`，失败时用 `head = node1->next` 回退。这段回退今天是对的（`node1->next` 存的正是旧 head），但它是"事后补偿"：以后改成尾插或调整顺序，回滚就静默失效。→ 先建好两个节点，都成功再一起挂链，失败路径只需要 `free`，天然具有事务性。
6. **不维护边数**：无向边数只能"把所有度加起来除以 2"，遇到单向脏数据就错。→ 维护 `edgeCount`。

### `removeFriend` 的问题

1. **谎报成功**：两边都没找到边时依然打印"删除成功"并返回 1，用户以为删了、其实什么都没发生。→ 区分 `NOT_FRIEND`。
2. 同样缺 ID 范围校验（`users[userId2]` 可能越界）。
3. 允许 `userId1 == userId2`，同一条链表会被操作两次，语义混乱。→ 显式拒绝。
4. **双向删除没有一致性判断**：只有单向边时删掉一侧仍报成功，把数据损坏当正常。→ 返回 `INCONSISTENT` 并顺手修复。
5. **复制粘贴**：两段几乎相同的删除逻辑，改一处忘一处。→ 抽成 `unlinkEdge(graph, from, to)`。
6. 内部 `printf`（同上）。

### 顺带修掉的其他坑

- **容量差一位**：`userCount >= MAX_USERS` 允许第 1000 个用户拿到 ID 1000，而 `users[]` 下标只到 999 —— 越界写。→ 容量按 `MAX_USERS - 1` 算，并再校验一次 `id < MAX_USERS`。
- **`scanf` + `getchar` 的死循环**：输入字母时 `scanf("%d")` 失败但字符留在缓冲区，菜单会疯狂刷"无效选择"。→ 整行读入 + `strtol` 严格解析，超长行丢弃。
- **返回值撞车**：`findShortestPath` 用 `-1` 同时表示"用户不存在"和"不可达"。→ 拆成 `PATH_INVALID` / `PATH_UNREACHABLE`。
- **`minFriends` 初值 `MAX_USERS`**：没有用户时会把 1000 当最少好友数打印；并列第一/倒数第一也只显示一个人。→ 两遍扫描收集并列用户。
- **`getFriends` 不检查容量**：调用方传进来的数组多大没人管。→ 加 `capacity` 参数。

## 测试

`tests\run-tests.ps1` 在运行时会为每个用例新建临时目录，把 exe 拷进去再跑，所以不会污染工程目录里的真实数据。当前结果：

```
[通过] 首次运行与核心功能      # 18 干员 21 边、1 度路径、共同好友、推荐、朋友圈、统计、邻接表打印、新增用户
[通过] 非法输入与边界防护      # abc / 99 / 1000 / 空名字 / 自环 / 重复边 / 重复删除
[通过] 持久化与重载            # 退出自动保存 → 重启载入 19 个用户 22 条关系、好友关系与路径均正确
```

另外做过 500 用户 / 499 条链式好友的压力测试：统计、DFS 朋友圈、BFS 路径均正常，退出时全部 `free`。

接口层也逐条实测过：`graph` / `stats` / `path` / `common` / `recommend` / `component` / `users` / `friends` / `friends/remove` / `reset` 全部返回预期结果，
其中 `path` 查询 1→18 得到「阿米娅 → 玫兰莎 → 杰西卡」2 度链路，`component` 查询 12 得到 2 人朋友圈。

## 已知限制

- 用户只增不删，`nextId` 不回退；要支持删用户得同时清理所有邻接表里的悬挂边。
- DFS 用递归实现，深度最多等于用户数（<1000）；若把 `MAX_USERS` 调大应改为显式栈。
- 共同好友按文档实现为双重循环；用户规模再大可以用标记数组降到 O(度₁+度₂)。
- 数据文件是同目录下的文本文件，不做并发写保护，单进程使用即可（Node 层已把引擎串行化）。
- 前端布局适合几十个节点；上千顶点时需要换成分层/聚类视图，同心环会挤在一起。
