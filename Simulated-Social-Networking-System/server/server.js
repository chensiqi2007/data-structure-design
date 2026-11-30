#!/usr/bin/env node
/*
 * 社交网络系统 · HTTP 中间层
 *
 * 只做三件事：
 *   1. 托管 public/index.html（零依赖，不需要 npm install）
 *   2. 把 REST 请求翻译成 C 引擎的一行命令
 *   3. 维护引擎子进程的生命周期（崩溃自动重启、退出时优雅关闭）
 *
 * 启动：node server/server.js     默认 http://127.0.0.1:3000
 */

'use strict';

const http = require('http');
const fs = require('fs');
const path = require('path');
const readline = require('readline');
const { spawn } = require('child_process');

const ROOT = path.resolve(__dirname, '..');
const PUBLIC_DIR = path.join(ROOT, 'public');
const ENGINE = path.join(ROOT, 'social-network', 'social_network.exe');
const PORT = Number(process.env.PORT || 3000);
const HOST = process.env.HOST || '127.0.0.1';
const REQUEST_TIMEOUT_MS = 6000;
const MAX_NAME_BYTES = 63;          /* 与 C 端 MAX_NAME_LEN - 1 保持一致 */

const MIME = {
    '.html': 'text/html; charset=utf-8',
    '.css': 'text/css; charset=utf-8',
    '.js': 'text/javascript; charset=utf-8',
    '.svg': 'image/svg+xml',
    '.png': 'image/png',
    '.jpg': 'image/jpeg',
    '.ico': 'image/x-icon'
};

if (!fs.existsSync(ENGINE)) {
    console.error('未找到引擎：' + ENGINE);
    console.error('请先运行 .\\build.ps1 编译 social-network/social_network.c');
    process.exit(1);
}

/* =============================== 引擎进程管理 =============================== */

class Engine {
    constructor() {
        this.proc = null;
        this.pending = [];
        this.readyWaiters = [];
        this.booted = false;
        this.closing = false;
        this.restartAt = 0;
        this.restartTimer = null;
    }

    start() {
        if (this.proc || this.restartTimer) return;

        this.proc = spawn(ENGINE, ['--serve'], {
            cwd: path.dirname(ENGINE),
            stdio: ['pipe', 'pipe', 'pipe'],
            windowsHide: true
        });

        this.proc.stdout.setEncoding('utf8');
        readline.createInterface({ input: this.proc.stdout }).on('line', (line) => {
            this.onLine(line);
        });

        this.proc.stderr.setEncoding('utf8');
        this.proc.stderr.on('data', (text) => {
            text.trim().split('\n').forEach((l) => console.log('  [engine] ' + l));
        });

        this.proc.on('error', (err) => {
            console.error('[engine] 启动失败：' + err.message);
            this.onExit();
        });
        this.proc.on('exit', (code) => {
            if (!this.closing) console.error('[engine] 进程退出，code=' + code);
            this.onExit();
        });
    }

    onLine(line) {
        const text = line.trim();
        if (!text) return;

        let message;
        try {
            message = JSON.parse(text);
        } catch (err) {
            console.error('[engine] 无法解析的响应：' + text.slice(0, 200));
            return;
        }

        if (message.event === 'ready') {
            this.booted = true;
            console.log('  [engine] 就绪：' + message.userCount + ' 名干员 / ' + message.edgeCount + ' 条链路');
            const waiters = this.readyWaiters.splice(0);
            waiters.forEach((resolve) => resolve());
            return;
        }

        const waiter = this.pending.shift();
        if (!waiter) {
            console.error('[engine] 收到无人认领的响应：' + text.slice(0, 120));
            return;
        }
        clearTimeout(waiter.timer);
        waiter.resolve(message);
    }

    onExit() {
        this.proc = null;
        this.booted = false;

        const pending = this.pending.splice(0);
        pending.forEach((waiter) => {
            clearTimeout(waiter.timer);
            waiter.reject(new Error('引擎已退出'));
        });
        this.readyWaiters.splice(0).forEach((resolve) => resolve());

        if (this.closing) return;
        /* 崩溃后 1.5 秒重启一次，避免请求把进程打挂后整站不可用 */
        this.restartTimer = setTimeout(() => {
            this.restartTimer = null;
            console.warn('[engine] 正在重启引擎…');
            this.start();
        }, 1500);
    }

    whenReady() {
        this.start();
        if (this.booted) return Promise.resolve();
        return new Promise((resolve) => this.readyWaiters.push(resolve));
    }

    async request(command) {
        if (this.closing) throw new Error('服务正在关闭');

        await this.whenReady();
        if (!this.booted || !this.proc) throw new Error('引擎不可用');

        return new Promise((resolve, reject) => {
            const timer = setTimeout(() => {
                const index = this.pending.indexOf(waiter);
                if (index >= 0) this.pending.splice(index, 1);
                reject(new Error('引擎响应超时'));
            }, REQUEST_TIMEOUT_MS);

            const waiter = { resolve, reject, timer };
            this.pending.push(waiter);

            try {
                this.proc.stdin.write(command + '\n');
            } catch (err) {
                clearTimeout(timer);
                const index = this.pending.indexOf(waiter);
                if (index >= 0) this.pending.splice(index, 1);
                reject(err);
            }
        });
    }

    close() {
        this.closing = true;
        if (this.proc) {
            try {
                this.proc.stdin.write('QUIT\n');
            } catch (err) { /* 进程可能已经不在了 */ }
            setTimeout(() => {
                if (this.proc) this.proc.kill();
            }, 600).unref();
        }
    }
}

const engine = new Engine();

/* ================================ HTTP 工具 ================================ */

function sendJson(res, status, payload) {
    const body = JSON.stringify(payload);
    res.writeHead(status, {
        'Content-Type': 'application/json; charset=utf-8',
        'Cache-Control': 'no-store'
    });
    res.end(body);
}

function readBody(req) {
    return new Promise((resolve, reject) => {
        let size = 0;
        const chunks = [];
        req.on('data', (chunk) => {
            size += chunk.length;
            if (size > 64 * 1024) {
                reject(new Error('请求体过大'));
                req.destroy();
                return;
            }
            chunks.push(chunk);
        });
        req.on('end', () => {
            const raw = Buffer.concat(chunks).toString('utf8');
            if (!raw) return resolve({});
            try {
                resolve(JSON.parse(raw));
            } catch (err) {
                reject(new Error('请求体不是合法 JSON'));
            }
        });
        req.on('error', reject);
    });
}

function parseId(value) {
    const text = String(value == null ? '' : value).trim();
    if (!/^\d+$/.test(text)) return null;
    const id = Number(text);
    return Number.isSafeInteger(id) && id > 0 && id < 1000 ? id : null;
}

function normalizeName(raw) {
    if (typeof raw !== 'string') return { error: '代号必须是字符串' };
    const name = raw.trim();
    if (!name) return { error: '代号不能为空' };
    if (/[\t\r\n]/.test(name)) return { error: '代号不能包含制表符或换行' };
    if (Buffer.byteLength(name, 'utf8') > MAX_NAME_BYTES) {
        return { error: '代号过长（最多 ' + MAX_NAME_BYTES + ' 字节，约 20 个汉字）' };
    }
    return { name };
}

/* ================================ 静态资源 ================================ */

function serveStatic(res, pathname) {
    const relative = pathname === '/' ? 'index.html' : pathname.replace(/^\/+/, '');
    const target = path.resolve(PUBLIC_DIR, relative);

    /* 目录穿越防护：只允许访问 public/ 之下的文件 */
    if (!target.startsWith(PUBLIC_DIR + path.sep)) {
        res.writeHead(403);
        res.end('forbidden');
        return;
    }
    if (!fs.existsSync(target) || !fs.statSync(target).isFile()) {
        res.writeHead(404, { 'Content-Type': 'text/plain; charset=utf-8' });
        res.end('404');
        return;
    }

    res.writeHead(200, {
        'Content-Type': MIME[path.extname(target).toLowerCase()] || 'application/octet-stream',
        'Cache-Control': 'no-cache'
    });
    fs.createReadStream(target).pipe(res);
}

/* ================================= 路由 ================================= */

async function handleApi(req, res, url) {
    const route = url.pathname;

    if (route === '/api/graph' && req.method === 'GET') {
        return sendJson(res, 200, await engine.request('LIST'));
    }

    if (route === '/api/stats' && req.method === 'GET') {
        return sendJson(res, 200, await engine.request('STATS'));
    }

    if (route === '/api/path' && req.method === 'GET') {
        const from = parseId(url.searchParams.get('from'));
        const to = parseId(url.searchParams.get('to'));
        if (!from || !to) return sendJson(res, 400, { ok: false, code: 'BAD_ARGUMENT', message: '需要合法的 from / to 干员编号' });
        return sendJson(res, 200, await engine.request('PATH\t' + from + '\t' + to));
    }

    if (route === '/api/common' && req.method === 'GET') {
        const a = parseId(url.searchParams.get('a'));
        const b = parseId(url.searchParams.get('b'));
        if (!a || !b) return sendJson(res, 400, { ok: false, code: 'BAD_ARGUMENT', message: '需要合法的 a / b 干员编号' });
        return sendJson(res, 200, await engine.request('COMMON\t' + a + '\t' + b));
    }

    if (route === '/api/recommend' && req.method === 'GET') {
        const id = parseId(url.searchParams.get('id'));
        if (!id) return sendJson(res, 400, { ok: false, code: 'BAD_ARGUMENT', message: '需要合法的干员编号' });
        return sendJson(res, 200, await engine.request('RECOMMEND\t' + id));
    }

    if (route === '/api/component' && req.method === 'GET') {
        const id = parseId(url.searchParams.get('id'));
        if (!id) return sendJson(res, 400, { ok: false, code: 'BAD_ARGUMENT', message: '需要合法的干员编号' });
        return sendJson(res, 200, await engine.request('COMPONENT\t' + id));
    }

    if (route === '/api/users' && req.method === 'POST') {
        const body = await readBody(req);
        const checked = normalizeName(body.name);
        if (checked.error) return sendJson(res, 400, { ok: false, code: 'BAD_ARGUMENT', message: checked.error });
        return sendJson(res, 200, await engine.request('ADDUSER\t' + checked.name));
    }

    if (route === '/api/friends' && req.method === 'POST') {
        const body = await readBody(req);
        const a = parseId(body.a);
        const b = parseId(body.b);
        if (!a || !b) return sendJson(res, 400, { ok: false, code: 'BAD_ARGUMENT', message: '需要两名合法干员' });
        return sendJson(res, 200, await engine.request('ADDFRIEND\t' + a + '\t' + b));
    }

    if (route === '/api/friends/remove' && req.method === 'POST') {
        const body = await readBody(req);
        const a = parseId(body.a);
        const b = parseId(body.b);
        if (!a || !b) return sendJson(res, 400, { ok: false, code: 'BAD_ARGUMENT', message: '需要两名合法干员' });
        return sendJson(res, 200, await engine.request('DELFRIEND\t' + a + '\t' + b));
    }

    if (route === '/api/reset' && req.method === 'POST') {
        return sendJson(res, 200, await engine.request('RESET'));
    }

    if (route === '/api/health' && req.method === 'GET') {
        return sendJson(res, 200, { ok: engine.booted });
    }

    return sendJson(res, 404, { ok: false, code: 'NOT_FOUND', message: '接口不存在' });
}

const server = http.createServer(async (req, res) => {
    const url = new URL(req.url, 'http://' + (req.headers.host || 'localhost'));

    try {
        if (url.pathname.startsWith('/api/')) {
            await handleApi(req, res, url);
            return;
        }
        if (req.method !== 'GET' && req.method !== 'HEAD') {
            res.writeHead(405).end('method not allowed');
            return;
        }
        serveStatic(res, url.pathname);
    } catch (err) {
        console.error('[http] ' + err.message);
        if (!res.headersSent) {
            sendJson(res, 503, { ok: false, code: 'ENGINE_UNAVAILABLE', message: '引擎暂时不可用，请稍后重试' });
        } else {
            res.end();
        }
    }
});

engine.start();

server.listen(PORT, HOST, () => {
    console.log('');
    console.log('  社交网络系统 · RHODES ISLAND HR TERMINAL');
    console.log('  ----------------------------------------');
    console.log('  引擎：' + ENGINE);
    console.log('  地址：http://' + HOST + ':' + PORT);
    console.log('');
});

function shutdown() {
    console.log('\n  正在关闭…');
    server.close();
    engine.close();
    setTimeout(() => process.exit(0), 800);
}
process.on('SIGINT', shutdown);
process.on('SIGTERM', shutdown);
