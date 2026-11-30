/**
 * 模拟抖音评论系统 —— Node.js 中间层（Express）
 * ---------------------------------------------------------
 * 职责：
 *   1. 对外提供 RESTful API（前端只认 HTTP，不认 C 程序）
 *   2. 用 child_process 调用 C 多叉树引擎 comment_system.exe
 *   3. 串行化所有写操作：C 引擎是"读文件-改树-写文件"模型，
 *      并发调用会互相覆盖，所以这里用一个 Promise 队列当互斥锁
 *
 * 启动：node server.js    → http://localhost:3000
 */

'use strict';

const path = require('path');
const fs = require('fs');
const express = require('express');
const { execFile } = require('child_process');

// ---------------- 路径与常量 ----------------
const ROOT_DIR = path.resolve(__dirname, '..');
const CORE_EXE = path.join(ROOT_DIR, 'core', 'comment_system.exe');
const DATA_FILE = path.join(ROOT_DIR, 'data', 'comments.json');
const PORT = Number(process.env.PORT) || 3000;

const LIMITS = {
  author: 30,
  content: 200,
  maxDepth: 3,
};

// ---------------- 调用 C 引擎 ----------------
/**
 * 执行一条引擎命令，返回解析后的 JSON
 * @param {string[]} args 例如 ['add_root', '作者', '内容']
 */
function callCore(args) {
  return new Promise((resolve, reject) => {
    execFile(
      CORE_EXE,
      args,
      {
        cwd: ROOT_DIR,
        env: { ...process.env, COMMENT_DATA: DATA_FILE },
        encoding: 'utf8',
        maxBuffer: 16 * 1024 * 1024,
        windowsHide: true,
      },
      (err, stdout, stderr) => {
        // 引擎用非 0 退出码表达业务错误，JSON 依然会输出到 stdout，
        // 所以这里不能直接 reject，要先尝试解析 stdout。
        if (stderr && stderr.trim()) console.warn('[core stderr]', stderr.trim());

        const text = (stdout || '').trim();
        if (!text) {
          return reject(new Error(err ? err.message : '引擎无输出'));
        }
        try {
          resolve(JSON.parse(text));
        } catch (parseErr) {
          reject(new Error(`引擎输出非 JSON：${text.slice(0, 200)}`));
        }
      }
    );
  });
}

// ---------------- 串行队列（互斥锁） ----------------
// 所有会修改 comments.json 的操作排成一条链，避免并发读写互相覆盖
let queueTail = Promise.resolve();
let pendingTasks = 0;

function withLock(fn) {
  pendingTasks += 1;
  const run = queueTail.then(fn, fn);
  // 无论成败都让队列继续流动
  queueTail = run.then(
    () => { pendingTasks -= 1; },
    () => { pendingTasks -= 1; }
  );
  return run;
}

// ---------------- 参数校验 ----------------
class ApiError extends Error {
  constructor(status, code, message, extra = {}) {
    super(message);
    this.status = status;
    this.code = code;
    this.extra = extra;
  }
}

// 清洗文本：去掉控制字符、压缩连续空白、首尾去空格
function sanitizeText(raw, field, max) {
  if (typeof raw !== 'string') {
    throw new ApiError(400, 'BAD_ARGS', `${field} 必须是字符串`);
  }
  const cleaned = raw
    .replace(/[\u0000-\u001F\u007F]/g, ' ')
    .replace(/\s+/g, ' ')
    .trim();

  if (!cleaned) throw new ApiError(400, 'EMPTY_FIELD', '内容和昵称都不能为空');
  if ([...cleaned].length > max) {
    throw new ApiError(400, `${field.toUpperCase()}_TOO_LONG`, `${field} 最多 ${max} 个字符`);
  }
  return cleaned;
}

function parseCommentId(raw) {
  if (!/^\d+$/.test(String(raw))) throw new ApiError(400, 'BAD_ARGS', '评论 ID 必须是正整数');
  const id = Number(raw);
  if (!Number.isSafeInteger(id) || id <= 0) throw new ApiError(400, 'BAD_ARGS', '评论 ID 必须是正整数');
  return id;
}

// 引擎错误码 → HTTP 状态码
const STATUS_BY_CODE = {
  NOT_FOUND: 404,
  DEPTH_LIMIT: 400,
  BAD_ARGS: 400,
  EMPTY_FIELD: 400,
  AUTHOR_TOO_LONG: 400,
  CONTENT_TOO_LONG: 400,
  DATA_CORRUPTED: 500,
  SAVE_FAILED: 500,
  INTERNAL: 500,
};

function assertCoreOk(result) {
  if (result && result.ok) return result;
  const code = (result && result.code) || 'INTERNAL';
  throw new ApiError(
    STATUS_BY_CODE[code] || 500,
    code,
    (result && result.message) || '引擎处理失败',
    result
  );
}

// ---------------- 应用 ----------------
const app = express();
app.disable('x-powered-by');
app.use(express.json({ limit: '256kb' }));

// ---- 健康检查 ----
app.get('/api/health', (req, res) => {
  const engineExists = fs.existsSync(CORE_EXE);
  const dataExists = fs.existsSync(DATA_FILE);
  res.json({
    ok: engineExists,
    engine: { path: path.relative(ROOT_DIR, CORE_EXE), exists: engineExists },
    data: { path: path.relative(ROOT_DIR, DATA_FILE), exists: dataExists },
    queue: { pending: pendingTasks },
    limits: LIMITS,
  });
});

// ---- 读取整片森林 ----
app.get('/api/comments', async (req, res, next) => {
  try {
    const result = await callCore(['list']);
    const data = assertCoreOk(result);
    res.json({
      ok: true,
      stats: data.stats,
      roots: data.roots,
      limits: LIMITS,
    });
  } catch (err) {
    next(err);
  }
});

// ---- 统计信息 ----
app.get('/api/stats', async (req, res, next) => {
  try {
    const result = await callCore(['stats']);
    const data = assertCoreOk(result);
    res.json({ ok: true, stats: data.stats, limits: LIMITS });
  } catch (err) {
    next(err);
  }
});

// ---- 检索：/api/search?mode=author|content|id&q=xxx ----
app.get('/api/search', async (req, res, next) => {
  try {
    const mode = String(req.query.mode || 'content');
    if (!['author', 'content', 'id'].includes(mode)) {
      throw new ApiError(400, 'BAD_ARGS', 'mode 只能是 author / content / id');
    }
    const q = String(req.query.q || '').trim();
    if (!q) throw new ApiError(400, 'BAD_ARGS', '检索关键词不能为空');
    if (mode === 'id' && !/^\d+$/.test(q)) {
      throw new ApiError(400, 'BAD_ARGS', '按 ID 检索需要正整数');
    }
    const result = await callCore(['search', mode, q]);
    const data = assertCoreOk(result);
    res.json({ ok: true, mode: data.mode, keyword: data.keyword, count: data.count, results: data.results });
  } catch (err) {
    next(err);
  }
});

// ---- 发表主评论 ----
app.post('/api/comments', async (req, res, next) => {
  try {
    const author = sanitizeText(req.body && req.body.author, 'author', LIMITS.author);
    const content = sanitizeText(req.body && req.body.content, 'content', LIMITS.content);

    const result = await withLock(() => callCore(['add_root', author, content]));
    const data = assertCoreOk(result);
    res.status(201).json({ ok: true, node: data.node, stats: data.stats });
  } catch (err) {
    next(err);
  }
});

// ---- 回复某条评论 ----
app.post('/api/comments/:id/reply', async (req, res, next) => {
  try {
    const parentId = parseCommentId(req.params.id);
    const author = sanitizeText(req.body && req.body.author, 'author', LIMITS.author);
    const content = sanitizeText(req.body && req.body.content, 'content', LIMITS.content);

    const result = await withLock(() => callCore(['reply', String(parentId), author, content]));

    if (result && result.code === 'DEPTH_LIMIT') {
      throw new ApiError(400, 'DEPTH_LIMIT', `最多嵌套 ${LIMITS.maxDepth} 层回复，这一楼不能再往下接`, {
        parentId: result.parentId,
        parentDepth: result.parentDepth,
        maxDepth: result.maxDepth,
      });
    }
    if (result && result.code === 'NOT_FOUND') {
      throw new ApiError(404, 'NOT_FOUND', '被回复的评论不存在或已被删除');
    }
    const data = assertCoreOk(result);
    res.status(201).json({ ok: true, node: data.node, stats: data.stats });
  } catch (err) {
    next(err);
  }
});

// ---- 点赞 ----
app.post('/api/comments/:id/like', async (req, res, next) => {
  try {
    const id = parseCommentId(req.params.id);
    const result = await withLock(() => callCore(['like', String(id)]));
    const data = assertCoreOk(result);
    res.json({ ok: true, id: data.id, likeCount: data.likeCount, stats: data.stats });
  } catch (err) {
    next(err);
  }
});

// ---- 删除（级联删除整棵子树） ----
app.delete('/api/comments/:id', async (req, res, next) => {
  try {
    const id = parseCommentId(req.params.id);
    const result = await withLock(() => callCore(['delete', String(id)]));
    const data = assertCoreOk(result);
    res.json({ ok: true, id: data.id, removedCount: data.removedCount, stats: data.stats });
  } catch (err) {
    next(err);
  }
});

// ---------------- 静态资源 ----------------
app.use(express.static(path.join(ROOT_DIR, 'public'), { extensions: ['html'] }));

app.get('/', (req, res) => {
  res.sendFile(path.join(ROOT_DIR, 'public', 'index.html'));
});

// ---------------- 统一错误出口 ----------------
app.use((req, res) => {
  res.status(404).json({ ok: false, code: 'ROUTE_NOT_FOUND', message: '接口不存在' });
});

app.use((err, req, res, next) => { // eslint-disable-line no-unused-vars
  if (err instanceof ApiError) {
    return res.status(err.status).json({
      ok: false,
      code: err.code,
      message: err.message,
      ...err.extra,
    });
  }
  console.error('[server error]', err);
  res.status(500).json({ ok: false, code: 'INTERNAL', message: err.message || '服务器内部错误' });
});

// ---------------- 启动 ----------------
if (!fs.existsSync(CORE_EXE)) {
  console.error(`\n[C 引擎缺失] 未找到 ${CORE_EXE}`);
  console.error('请先编译：gcc -Wall -Wextra -O2 -municode core/comment_system.c core/vendor/cJSON.c -o core/comment_system.exe\n');
  process.exit(1);
}

app.listen(PORT, () => {
  console.log(`\n  模拟抖音评论系统服务已启动`);
  console.log(`  前端页面  http://localhost:${PORT}`);
  console.log(`  C 引擎    ${path.relative(ROOT_DIR, CORE_EXE)}`);
  console.log(`  数据文件  ${path.relative(ROOT_DIR, DATA_FILE)}\n`);
});
