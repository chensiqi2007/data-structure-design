/**
 * 端到端自检脚本（无第三方依赖）
 * ---------------------------------------------------------
 * 用 Chrome DevTools Protocol 驱动 headless Chrome，真实点击页面：
 *   1. 首屏加载与统计数据
 *   2. 点赞（乐观更新 + 落库）
 *   3. 回复（走 /api/comments/:id/reply）
 *   4. 第 4 层节点"回复"按钮应被禁用
 *   5. 树结构抽屉：节点数与容量
 * 同时把截图写到 ../docs/ 下。
 *
 * 运行：先 node server.js，再 node e2e.js
 */

'use strict';

const path = require('path');
const fs = require('fs');
const os = require('os');
const { spawn } = require('child_process');

const ROOT_DIR = path.resolve(__dirname, '..');
const DOCS_DIR = path.join(ROOT_DIR, 'docs');
const PAGE_URL = 'http://localhost:3000/';
const API = 'http://localhost:3000';
const PORT = 9225;

const CHROME_CANDIDATES = [
  'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
  'C:\\Program Files (x86)\\Google\\Chrome\\Application\\chrome.exe',
  process.env.LOCALAPPDATA ? path.join(process.env.LOCALAPPDATA, 'Google/Chrome/Application/chrome.exe') : '',
  'C:\\Program Files\\Microsoft\\Edge\\Application\\msedge.exe',
];

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

function pickChrome() {
  const found = CHROME_CANDIDATES.find((p) => p && fs.existsSync(p));
  if (!found) throw new Error('未找到 Chrome / Edge，无法执行端到端检查');
  return found;
}

async function waitForTarget(deadline) {
  while (Date.now() < deadline) {
    try {
      const res = await fetch(`http://127.0.0.1:${PORT}/json/list`);
      const list = await res.json();
      const page = list.find((t) => t.type === 'page' && t.webSocketDebuggerUrl);
      if (page) return page;
    } catch (e) { /* 端口还没起来 */ }
    await sleep(150);
  }
  throw new Error('Chrome 调试端口未就绪');
}

function connect(wsUrl) {
  return new Promise((resolve, reject) => {
    const ws = new WebSocket(wsUrl);
    let seq = 0;
    const pending = new Map();

    ws.onmessage = (event) => {
      const msg = JSON.parse(event.data);
      if (msg.id && pending.has(msg.id)) {
        const { resolve: ok, reject: fail } = pending.get(msg.id);
        pending.delete(msg.id);
        if (msg.error) fail(new Error(msg.error.message));
        else ok(msg.result);
      }
    };
    ws.onerror = (e) => reject(new Error('WebSocket 错误：' + (e.message || 'unknown')));
    ws.onopen = () => {
      const send = (method, params) => new Promise((ok, fail) => {
        seq += 1;
        pending.set(seq, { resolve: ok, reject: fail });
        ws.send(JSON.stringify({ id: seq, method, params: params || {} }));
      });
      resolve({ send, close: () => ws.close() });
    };
  });
}

async function main() {
  const chromePath = pickChrome();
  const userDataDir = fs.mkdtempSync(path.join(os.tmpdir(), 'wxy-e2e-'));

  const chrome = spawn(chromePath, [
    '--headless=new',
    '--disable-gpu',
    '--hide-scrollbars',
    '--no-first-run',
    '--no-default-browser-check',
    `--remote-debugging-port=${PORT}`,
    `--user-data-dir=${userDataDir}`,
    '--window-size=480,980',
    '--force-device-scale-factor=2',
    PAGE_URL,
  ], { stdio: 'ignore' });

  const results = [];
  const check = (name, pass, detail) => {
    results.push({ name, pass, detail });
    console.log(`${pass ? 'PASS' : 'FAIL'}  ${name}${detail ? '  → ' + detail : ''}`);
  };

  try {
    const target = await waitForTarget(Date.now() + 12000);
    const { send, close } = await connect(target.webSocketDebuggerUrl);

    await send('Page.enable');
    await send('Runtime.enable');
    await send('Page.navigate', { url: PAGE_URL });

    const evaluate = async (expression) => {
      const r = await send('Runtime.evaluate', {
        expression, awaitPromise: true, returnByValue: true,
      });
      if (r.exceptionDetails) throw new Error(r.exceptionDetails.text + ' ' + (r.exceptionDetails.exception || '').description);
      return r.result.value;
    };

    // 等待首屏数据就绪：C 引擎是独立进程，首次调用有启动开销，不能死等固定时长
    const waitReady = async (timeout = 12000) => {
      const deadline = Date.now() + timeout;
      while (Date.now() < deadline) {
        const ready = await evaluate(`document.getElementById('totalComments').textContent !== '—'`);
        if (ready) return true;
        await sleep(200);
      }
      return false;
    };
    const ready = await waitReady();
    if (!ready) throw new Error('首屏数据 12s 内未就绪');

    // ---------- 1. 首屏 ----------
    const first = await evaluate(`(() => ({
      cmt: document.querySelectorAll('.cmt').length,
      total: document.getElementById('totalComments').textContent,
      depth: document.getElementById('stDepth').textContent,
      roots: document.getElementById('stRoots').textContent,
    }))()`);
    check('首屏渲染评论树', first.cmt > 0, `渲染 ${first.cmt} 个节点，评论数 ${first.total}，最深 ${first.depth} 层`);

    // ---------- 2. 点赞 ----------
    const likeBefore = await evaluate(`document.querySelector('.list > .cmt > .like span').textContent`);
    await evaluate(`document.querySelector('.list > .cmt > .like').click()`);
    await sleep(900);
    const likeAfter = await evaluate(`(() => ({
      text: document.querySelector('.list > .cmt > .like span').textContent,
      on: document.querySelector('.list > .cmt > .like').classList.contains('on'),
    }))()`);
    check('点赞：乐观更新 + 落库', likeAfter.on && likeAfter.text !== likeBefore,
      `${likeBefore} → ${likeAfter.text}`);

    // 与后端核对，确认不是纯前端假动效
    const apiStats = await (await fetch(`${API}/api/comments`)).json();
    check('点赞已写入 comments.json', apiStats.stats.totalLikes > 0, `totalLikes=${apiStats.stats.totalLikes}`);

    // ---------- 3. 深度上限：第 4 层的回复按钮应禁用 ----------
    const depthLimit = await evaluate(`(() => {
      const d3 = Array.from(document.querySelectorAll('.cmt')).find((el) => el.dataset.level === '3');
      if (!d3) return { found: false };
      const btn = d3.querySelector('[data-act="reply"]');
      return { found: true, disabled: btn.disabled, label: btn.textContent.trim() };
    })()`);
    check('第 4 层禁止继续回复', depthLimit.found && depthLimit.disabled,
      depthLimit.found ? `按钮「${depthLimit.label}」disabled=${depthLimit.disabled}` : '未找到 d3 节点');

    // ---------- 4. 回复 ----------
    const beforeReply = (await (await fetch(`${API}/api/comments`)).json()).stats.totalComments;
    const replyTarget = await evaluate(`(() => {
      const btn = document.querySelector('.cmt[data-level="0"] [data-act="reply"]');
      if (!btn) return null;
      const holder = btn.closest('.cmt');
      btn.click();
      const ta = document.getElementById('input');
      const setter = Object.getOwnPropertyDescriptor(HTMLTextAreaElement.prototype, 'value').set;
      setter.call(ta, 'E2E 自检：这条回复由自动化脚本发表');
      ta.dispatchEvent(new Event('input', { bubbles: true }));
      return { id: holder.dataset.id, chip: document.getElementById('replyWho').textContent };
    })()`);
    if (!replyTarget) throw new Error('未找到可回复的主评论');

    await sleep(200);
    await evaluate(`document.getElementById('send').click()`);
    await sleep(1400);

    const afterReply = (await (await fetch(`${API}/api/comments`)).json()).stats.totalComments;
    const toastText = await evaluate(`document.getElementById('toast').textContent`);
    check('回复写入成功', afterReply === beforeReply + 1, `${beforeReply} → ${afterReply}，提示「${toastText}」`);

    // ---------- 5. 树抽屉 ----------
    await evaluate(`document.getElementById('treeBtn').click()`);
    await sleep(700);
    const drawer = await evaluate(`(() => ({
      open: document.getElementById('drawer').classList.contains('show'),
      rows: document.querySelectorAll('.tnode').length,
      total: document.getElementById('dsTotal').textContent,
      cap: document.querySelector('.tnode .tcap').textContent.trim(),
    }))()`);
    check('多叉树面板与节点数一致', drawer.open && Number(drawer.rows) === Number(drawer.total),
      `${drawer.rows} 行 / 共 ${drawer.total} 个节点，首节点「${drawer.cap}」`);

    // ---------- 截图 ----------
    if (!fs.existsSync(DOCS_DIR)) fs.mkdirSync(DOCS_DIR, { recursive: true });
    const shot1 = await send('Page.captureScreenshot', { format: 'png' });
    fs.writeFileSync(path.join(DOCS_DIR, 'e2e-tree.png'), Buffer.from(shot1.data, 'base64'));

    await evaluate(`document.getElementById('drawerClose').click(); document.getElementById('scroll').scrollTop = 0;`);
    await sleep(500);
    const shot2 = await send('Page.captureScreenshot', { format: 'png' });
    fs.writeFileSync(path.join(DOCS_DIR, 'e2e-comments.png'), Buffer.from(shot2.data, 'base64'));

    // ---------- 清理本次自检产生的回复 ----------
    const tree = await (await fetch(`${API}/api/comments`)).json();
    let hit = null;
    const walk = (n) => {
      if (hit) return;
      if (n.content.includes('E2E 自检')) { hit = n; return; }
      (n.children || []).forEach(walk);
    };
    tree.roots.forEach(walk);
    if (hit) {
      const r = await fetch(`${API}/api/comments/${hit.id}`, { method: 'DELETE' });
      const d = await r.json();
      console.log(`清理自检数据：删除 #${hit.id}（${d.removedCount} 个节点）`);
    }

    close();
  } catch (err) {
    console.error('E2E 执行失败：', err.message);
    process.exitCode = 1;
  } finally {
    chrome.kill();
    await sleep(300);
    try { fs.rmSync(userDataDir, { recursive: true, force: true }); } catch (e) { /* ignore */ }
  }

  const failed = results.filter((r) => !r.pass).length;
  console.log(`\n${results.length - failed}/${results.length} 项通过`);
  if (failed) process.exitCode = 1;
}

main();
