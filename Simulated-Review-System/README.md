# 模拟抖音评论系统

C 语言多叉树引擎 + Node.js 中间层 + 抖音风格单页前端。

评论区仍然是"树"：每条主评论是森林里的一棵多叉树根，回复挂在 `children` 数组上，深度最多 3 层，删除任一节点会级联释放整棵子树。改造只是让这棵树有了数据持久化、HTTP 接口和一个能点的界面。

```
        浏览器 (public/index.html)
                 │  fetch JSON
                 ▼
        Node.js 中间层 (server/server.js)     ← Express + 串行队列互斥锁
                 │  child_process.execFile(参数数组)
                 ▼
        C 多叉树引擎 (core/comment_system.exe) ← 读 JSON → 建树 → 操作 → 写 JSON
                 │
                 ▼
        data/comments.json（UTF-8，原子替换写入）
```

## 目录

```
Simulated-Review-System/
├── core/
│   ├── comment_system.c      C 多叉树核心（CLI + JSON 模式）
│   ├── comment_system.exe    编译产物
│   └── vendor/               cJSON（轻量 JSON 库，随源码一起编译）
├── data/comments.json        森林持久化文件（首次运行自动创建）
├── server/
│   ├── server.js             Express API + 并发队列锁
│   ├── seed.js               演示数据（望仙谷评论区）
│   ├── e2e.js                端到端自检（CDP 驱动真实点击）
│   └── package.json
├── public/
│   ├── index.html            抖音风格前端（单文件，无 CDN 依赖）
│   └── assets/hero.jpg       页面背景图
├── docs/                     截图
├── build.ps1                 一键编译 C 引擎
└── start.ps1                 一键启动（编译 + 种子 + 起服务）
```

根目录下的 `comment_system.c` / `comment_system.exe` 是原来的交互式菜单版本，为了对照保留未动；实际运行的是 `core/` 下改造后的 CLI 版本。

## 快速开始

```powershell
# 1. 编译 C 引擎（需要 gcc / MinGW-w64）
.\build.ps1

# 2. 安装依赖（只需一次）
cd server; npm install; cd ..

# 3. 写入演示数据（可选）
cd server; node seed.js; cd ..

# 4. 启动服务
cd server; node server.js     # 或直接 .\start.ps1
# 浏览器打开 http://localhost:3000
```

## 数据结构

| 结构 | 说明 |
| --- | --- |
| `CommentNode` | `id / author / content / timestamp / likeCount`，加上 `parent`、`children`（二级指针动态数组）、`childCount`、`childCapacity`、`depth` |
| `CommentSystem` | 森林：`rootComments` 动态数组 + `rootCount / rootCapacity / nextId` |
| 扩容策略 | 原子节点数组和森林数组都是 **4 → 8 → 16** 翻倍（`realloc`），前端"树结构"面板里能看到每个节点的 `childCount/childCapacity` |
| 深度限制 | `MAX_DEPTH = 3`，主评论 `depth=0`，回复最多到 `depth=3`；对 `depth>=3` 的节点继续回复会被拒绝（C 端返回 `DEPTH_LIMIT`，接口层映射为 400） |
| 删除 | 后序遍历释放子树，再从父节点数组里前移补位；主评论还要从森林数组移除 |
| 遍历 | 前序：`list` 输出嵌套 JSON；后序：释放内存 |

## CLI 用法

```powershell
.\core\comment_system.exe list                          # 整片森林
.\core\comment_system.exe add_root "作者" "内容"
.\core\comment_system.exe reply 3 "作者" "内容"          # 回复 #3
.\core\comment_system.exe like 3                        # 点赞（可加次数：like 3 10）
.\core\comment_system.exe delete 3                      # 级联删除
.\core\comment_system.exe search author "拾光旅人"
.\core\comment_system.exe search content "机位"
.\core\comment_system.exe stats
.\core\comment_system.exe reset                         # 清空
```

退出码：`0` 成功 / `2` 业务错误（未找到、超深度等）/ `3` 用法错误。所有输出都是**单行 UTF-8 JSON**，诊断信息只在 `COMMENT_DEBUG=1` 时写到 stderr，不会污染 stdout。

## HTTP 接口

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/api/comments` | 整棵评论森林 + 统计（主评论数、总评论数、平均回复数、最大层级） |
| GET | `/api/stats` | 仅统计 |
| GET | `/api/search?mode=author\|content\|id&q=` | 检索 |
| POST | `/api/comments` | 发表主评论 `{author, content}` |
| POST | `/api/comments/:id/reply` | 回复 `{author, content}`，超过 3 层返回 400 |
| POST | `/api/comments/:id/like` | 点赞 |
| DELETE | `/api/comments/:id` | 删除并级联，返回 `removedCount` |
| GET | `/api/health` | 引擎/数据文件/队列状态 |

## 前端

- 上半屏是"视频页"：景区背景、标题、右侧点赞/评论/分享栏，数据都取自接口。
- 下半屏是评论列表：头像按昵称哈希取色，`@被回复人` 蓝色高亮，点赞心形带回弹动效（乐观更新，失败回滚），子回复按层级缩进，超过 2 条折叠为「展开另外 N 条回复」。
- 底部输入栏固定：默认发主评论，点某楼的「回复」后切换成 `回复 @xxx` 状态，可一键取消；昵称存 `localStorage`。
- 「树结构」抽屉：前序遍历列出每个节点 `#id / 父节点 / 深度 / 子节点占用与容量`，可直接删节点，用来直观展示多叉树在内存里的样子。

## 两个 Windows 上的坑

**1. 中文乱码**

原方案是 `-fexec-charset=GBK` 让控制台能显示中文，但 Node.js 子进程拿到的是 GBK 字节流，JSON 里会变成乱码，前端也解析不了。所以改成"全程 UTF-8"：

- 用 `-municode` 编译 + `wmain` 取宽字符命令行，再用 `WideCharToMultiByte` 转 UTF-8 —— 否则 CRT 会按 CP936 转换 `argv`，中文参数**进程序就已经坏了**；
- 启动时 `SetConsoleOutputCP(CP_UTF8)`，双击运行也能正常显示；
- 文件用 `"rb"/"wb"` 二进制模式读写，避开 CRLF 转换。

如果还要在 PowerShell 5.1 里直接看输出，先执行 `chcp 65001` 或 `[Console]::OutputEncoding=[Text.Encoding]::UTF8`。

**2. 并发写坏文件**

C 引擎是"读文件 → 改树 → 写文件"的无状态模型，两个请求同时进来会互相覆盖。接口层用一个 Promise 队列把写操作串起来（点赞、回复、删除都排队），C 端再用"写 `.tmp` → `MoveFileEx` 原子替换"保证不会写出半个文件。

## 自检

```powershell
cd server
node e2e.js        # 需要先启动 server.js
```

用 Chrome DevTools Protocol 驱动无头浏览器真实点击，验证：首屏渲染、点赞落库、第 4 层禁止回复、回复写入、树面板节点数与内存结构一致。

## 截图

![评论区](docs/screenshot-comments.png)
![多叉树结构](docs/screenshot-tree.png)
