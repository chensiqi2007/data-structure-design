# 数据结构吃豆人 (Data Structure Pac-Man)

基于闭源 **NebulaSparkEngine SDK**（`sdk/nebula/` 仅包含公开接口头文件与加密封存的预编译静态库）实现的吃豆人工程，包含 **Windows 控制台版** 与 **C++14 WASM 前端 Canvas 版**。

## 引擎封装与加密边界

- `sdk/nebula/include/engine/`：仅对外暴露 `IGame.h`、`GameTypes.h` 等最小公开接口头文件，不包含任何引擎 `.cpp` 或内部算法源码。
- `sdk/nebula/vault/*.nse`：引擎静态库经符号剥离（`strip --strip-debug --strip-unneeded`）后，使用随机 Salt + SHA-256 CTR + HMAC-SHA256 加密封存（[sdk_vault.py](sdk/nebula/tools/sdk_vault.py)），磁盘上不保留明文二进制库。
- 构建脚本在链接阶段自动校验 HMAC 并解密到临时目录，链接时启用 `-s -Wl,--gc-sections` 剥离产物符号表，构建结束后立即清理临时明文库。
- 游戏玩法与课程要求的数据结构全部在 `ds/` 与 `game/` 中独立实现。

## 目录结构

```text
pacman/
├─ ds/          # 手写课程数据结构：单链表、循环队列、图BFS、顺序表、排序、二叉树
├─ game/        # PacmanGame (实现 IGame)、Leaderboard（支持 leaderboard.txt 持久化）
├─ ui/          # Windows 控制台无闪烁彩色渲染
├─ bridge/      # WASM C-ABI 导出
├─ sdk/nebula/  # 闭源引擎 SDK（公开头文件 + 加密静态库 .nse）
├─ web/         # 前端 Canvas 页面（index.html / styles.css / app.js / assets/*.wasm）
└─ tests/       # C++ 单元测试与 WASM 烟测
```

## 数据结构与功能映射

| 功能模块 | 使用的数据结构 | 实现文件 |
|---|---|---|
| 豆子管理（存储/插入/删除/计数） | 单链表 `DotLinkedList` | [DotLinkedList.h](ds/DotLinkedList.h) / [DotLinkedList.cpp](ds/DotLinkedList.cpp) |
| 幽灵追踪 Pac-Man | 循环队列 `CircularQueue` + 网格图 `GridGraph` (BFS 最短路径 & 广度优先遍历) | [CircularQueue.hpp](ds/CircularQueue.hpp) / [GridGraph.h](ds/GridGraph.h) |
| 排行榜（记录/排序/持久化） | 顺序表 `SeqList` + 冒泡/选择/快速排序 | [SeqList.hpp](ds/SeqList.hpp) / [Sorts.hpp](ds/Sorts.hpp) / [Leaderboard.cpp](game/Leaderboard.cpp) |
| 技能树（展示/统计/解锁生效） | 二叉树 `SkillTree`（先序遍历/节点数/深度/叶子数） | [SkillTree.h](ds/SkillTree.h) / [SkillTree.cpp](ds/SkillTree.cpp) |

## 技能树解锁规则

- **100 分**：`Accelerate` — 吃豆人移动速度提升
- **250 分**：`More One Life` — 立即增加 1 条生命
- **400 分**：`Cross Wall` — 获得 1 次穿过内部墙体的能力（不可穿出最外层边界）
- **600 分**：`Unbeatable` — 获得 5 秒无敌，碰到幽灵可将其送回出生点并加 50 分

## 构建与运行

### 1. 运行 C++ 单元测试

```powershell
.\build.ps1 -Test
```

### 2. 运行 Windows 控制台版

```powershell
.\build.ps1
.\build\pacman.exe
```

- 操作：`WASD` 或方向键移动，`Q` / `Esc` 退出。
- 排行榜自动保存至当前目录的 `leaderboard.txt`。

### 3. 启动前端 Canvas 页面（WASM 版）

`web/assets/` 下已包含编译好的 `pacman_core.wasm` 与 `pacman_core.js`，直接启动本地 HTTP 服务即可（**请勿直接双击 `index.html` 以 `file://` 协议打开**，浏览器会拦截 ES Module 与 WASM 加载）：

```powershell
.\serve_web.ps1
```

启动后在浏览器访问：

- `http://127.0.0.1:8788/`
- 如需更换端口：`.\serve_web.ps1 -Port 8080`

前端操作说明：
- 键盘 `WASD` / 方向键移动，空格键暂停/继续，或点击页面下方虚拟方向键。
- 右侧面板实时展示 **剩余豆子数（链表）**、**技能树解锁状态与统计（二叉树）**、以及 **排行榜（顺序表 + 快速排序，自动持久化至浏览器 `localStorage`）**。
- 如修改了 C++ 代码，可先执行 `.\build_wasm.ps1` 重新编译 WASM，再刷新页面。
