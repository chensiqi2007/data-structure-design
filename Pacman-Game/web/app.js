import createPacmanModule from './assets/pacman_core.js';

const STORAGE_KEY = 'ds_pacman_leaderboard_v1';
const FLAG_WALL = 1;
const FLAG_DOT = 2;
const FLAG_PACMAN = 3;
const FLAG_GHOST = 4;

const GHOST_COLORS = ['#ef4444', '#3b82f6', '#facc15', '#f8fafc'];

const canvas = document.getElementById('gameCanvas');
const ctx = canvas.getContext('2d');

const els = {
  playerName: document.getElementById('playerName'),
  btnStart: document.getElementById('btnStart'),
  btnPause: document.getElementById('btnPause'),
  btnOverlayRestart: document.getElementById('btnOverlayRestart'),
  btnResetLb: document.getElementById('btnResetLb'),
  overlay: document.getElementById('overlay'),
  overlayTitle: document.getElementById('overlayTitle'),
  overlayDesc: document.getElementById('overlayDesc'),
  statScore: document.getElementById('statScore'),
  statLives: document.getElementById('statLives'),
  statDots: document.getElementById('statDots'),
  statStatus: document.getElementById('statStatus'),
  skillAccel: document.getElementById('skillAccel'),
  skillLife: document.getElementById('skillLife'),
  skillWall: document.getElementById('skillWall'),
  skillUnbeat: document.getElementById('skillUnbeat'),
  treeCount: document.getElementById('treeCount'),
  treeDepth: document.getElementById('treeDepth'),
  treeLeaves: document.getElementById('treeLeaves'),
  lbList: document.getElementById('leaderboardList'),
};

let Module = null;
let paused = false;
let recordedEnd = false;
let lastTime = 0;
let pacDir = 4;

function loadSavedLeaderboard() {
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    if (!raw) return null;
    const arr = JSON.parse(raw);
    return Array.isArray(arr) ? arr : null;
  } catch {
    return null;
  }
}

function saveLeaderboardFromWasm() {
  const count = Module._pac_lb_count();
  const entries = [];
  for (let i = 0; i < count; i++) {
    const namePtr = Module._pac_lb_name(i);
    const name = Module.UTF8ToString(namePtr);
    const score = Module._pac_lb_score(i);
    entries.push({ name, score });
  }
  try {
    localStorage.setItem(STORAGE_KEY, JSON.stringify(entries));
  } catch {
    // ignore storage quota errors
  }
  renderLeaderboard(entries);
}

function addScoreToWasm(name, score) {
  const bytes = Module.lengthBytesUTF8(name) + 1;
  const ptr = Module._malloc(bytes);
  Module.stringToUTF8(name, ptr, bytes);
  Module._pac_lb_add(ptr, score);
  Module._free(ptr);
}

function initLeaderboard() {
  Module._pac_lb_init_default();
  const saved = loadSavedLeaderboard();
  if (saved && saved.length > 0) {
    for (const item of saved) {
      if (item && typeof item.name === 'string' && typeof item.score === 'number') {
        addScoreToWasm(item.name, item.score | 0);
      }
    }
  }
  saveLeaderboardFromWasm();
}

function renderLeaderboard(entries) {
  els.lbList.innerHTML = '';
  entries.forEach((entry, idx) => {
    const li = document.createElement('li');
    li.className = 'lb-item' + (idx === 0 ? ' top' : '');
    const left = document.createElement('span');
    const rank = document.createElement('span');
    rank.className = 'lb-rank';
    rank.textContent = `#${idx + 1}`;
    const nameSpan = document.createElement('span');
    nameSpan.textContent = entry.name;
    left.appendChild(rank);
    left.appendChild(nameSpan);

    const scoreSpan = document.createElement('strong');
    scoreSpan.textContent = String(entry.score);
    li.appendChild(left);
    li.appendChild(scoreSpan);
    els.lbList.appendChild(li);
  });
}

function updateHudAndSkills() {
  const score = Module._pac_score();
  const lives = Module._pac_lives();
  const dots = Module._pac_dots_left();
  const alive = Module._pac_alive() !== 0;
  const won = Module._pac_won() !== 0;

  els.statScore.textContent = String(score);
  els.statLives.textContent = '♥'.repeat(Math.max(0, lives)) + (lives <= 0 ? '0' : '');
  els.statDots.textContent = String(dots);
  els.statStatus.textContent = alive ? (paused ? 'Paused' : 'Running') : (won ? 'You Win!' : 'Game Over');

  const mask = Module._pac_skill_mask();
  const charges = Module._pac_cross_wall_charges();
  const unbeat = Module._pac_unbeatable_remaining();

  els.skillAccel.classList.toggle('unlocked', (mask & 1) !== 0);
  els.skillLife.classList.toggle('unlocked', (mask & 2) !== 0);
  els.skillWall.classList.toggle('unlocked', (mask & 4) !== 0);
  els.skillWall.querySelector('small').textContent = (mask & 4) !== 0 ? `已解锁 · 剩余 ${charges} 次` : '400分 · 穿墙 x1';
  els.skillUnbeat.classList.toggle('unlocked', (mask & 8) !== 0);
  els.skillUnbeat.querySelector('small').textContent = unbeat > 0 ? `生效中 ${unbeat.toFixed(1)}s` : '600分 · 无敌 5s';

  els.treeCount.textContent = String(Module._pac_skill_tree_count());
  els.treeDepth.textContent = String(Module._pac_skill_tree_depth());
  els.treeLeaves.textContent = String(Module._pac_skill_tree_leaf_count());

  if (!alive && !recordedEnd) {
    recordedEnd = true;
    const playerName = (els.playerName.value || 'You').trim() || 'You';
    addScoreToWasm(playerName, score);
    saveLeaderboardFromWasm();

    els.overlayTitle.textContent = won ? 'You Win!' : 'Game Over';
    els.overlayDesc.textContent = `${playerName} 最终得分 ${score}，已通过快速排序写入排行榜。`;
    els.overlay.classList.remove('hidden');
  }
}

function drawBoard(nowMs) {
  const gridW = Module._pac_grid_width();
  const gridH = Module._pac_grid_height();
  const cellW = canvas.width / gridW;
  const cellH = canvas.height / gridH;

  ctx.fillStyle = '#060911';
  ctx.fillRect(0, 0, canvas.width, canvas.height);

  const count = Module._pac_entity_count();
  const posPtr = Module._pac_positions_ptr();
  const colPtr = Module._pac_colors_ptr();
  const flgPtr = Module._pac_flags_ptr();

  const positions = new Float32Array(Module.HEAPF32.buffer, posPtr, count * 2);
  const colors = new Int32Array(Module.HEAP32.buffer, colPtr, count);
  const flags = new Uint8Array(Module.HEAPU8.buffer, flgPtr, count);

  const mouth = 0.15 + 0.2 * Math.abs(Math.sin(nowMs * 0.012));

  for (let i = 0; i < count; i++) {
    const x = positions[i * 2];
    const y = positions[i * 2 + 1];
    const px = x * cellW;
    const py = y * cellH;
    const cx = px + cellW * 0.5;
    const cy = py + cellH * 0.5;
    const flag = flags[i];

    if (flag === FLAG_WALL) {
      ctx.fillStyle = '#173673';
      ctx.strokeStyle = '#3b82f6';
      ctx.lineWidth = 1.4;
      ctx.fillRect(px + 2, py + 2, cellW - 4, cellH - 4);
      ctx.strokeRect(px + 2, py + 2, cellW - 4, cellH - 4);
    } else if (flag === FLAG_DOT) {
      ctx.fillStyle = '#f8fafc';
      ctx.beginPath();
      ctx.arc(cx, cy, 3.1, 0, Math.PI * 2);
      ctx.fill();
    } else if (flag === FLAG_PACMAN) {
      const isUnbeatable = colors[i] === 5;
      if (isUnbeatable) {
        ctx.strokeStyle = '#22d3ee';
        ctx.lineWidth = 2.5;
        ctx.beginPath();
        ctx.arc(cx, cy, cellW * 0.46, 0, Math.PI * 2);
        ctx.stroke();
      }
      ctx.fillStyle = isUnbeatable ? '#67e8f9' : '#ffd43b';
      let baseAngle = 0;
      if (pacDir === 1) baseAngle = -Math.PI / 2;
      else if (pacDir === 2) baseAngle = Math.PI / 2;
      else if (pacDir === 3) baseAngle = Math.PI;
      ctx.beginPath();
      ctx.moveTo(cx, cy);
      ctx.arc(cx, cy, cellW * 0.39, baseAngle + mouth, baseAngle + Math.PI * 2 - mouth);
      ctx.closePath();
      ctx.fill();
    } else if (flag === FLAG_GHOST) {
      const color = GHOST_COLORS[colors[i] % GHOST_COLORS.length];
      const r = cellW * 0.38;
      ctx.fillStyle = color;
      ctx.beginPath();
      ctx.arc(cx, cy - 2, r, Math.PI, 0);
      ctx.lineTo(cx + r, cy + r * 0.75);
      ctx.lineTo(cx - r, cy + r * 0.75);
      ctx.closePath();
      ctx.fill();

      ctx.fillStyle = '#0f172a';
      ctx.beginPath();
      ctx.arc(cx - 4, cy - 3, 2.3, 0, Math.PI * 2);
      ctx.arc(cx + 4, cy - 3, 2.3, 0, Math.PI * 2);
      ctx.fill();
    }
  }
}

function sendDir(dir) {
  if (!Module) return;
  pacDir = dir;
  Module._pac_input_direction(dir);
}

function restartGame() {
  if (!Module) return;
  paused = false;
  recordedEnd = false;
  els.overlay.classList.add('hidden');
  els.btnPause.textContent = '暂停';
  Module._pac_reset((Date.now() & 0x7fffffff) || 20261204);
  updateHudAndSkills();
}

function frame(nowMs) {
  const dt = lastTime === 0 ? 0.016 : Math.min(0.05, (nowMs - lastTime) / 1000);
  lastTime = nowMs;

  if (!paused && Module._pac_alive() !== 0) {
    Module._pac_tick(dt);
  }
  drawBoard(nowMs);
  updateHudAndSkills();
  requestAnimationFrame(frame);
}

async function boot() {
  Module = await createPacmanModule();
  Module._pac_init(20261204);
  initLeaderboard();

  window.addEventListener('keydown', (e) => {
    if (document.activeElement === els.playerName) return;
    if (e.key === 'w' || e.key === 'W' || e.key === 'ArrowUp') {
      e.preventDefault();
      sendDir(1);
    } else if (e.key === 's' || e.key === 'S' || e.key === 'ArrowDown') {
      e.preventDefault();
      sendDir(2);
    } else if (e.key === 'a' || e.key === 'A' || e.key === 'ArrowLeft') {
      e.preventDefault();
      sendDir(3);
    } else if (e.key === 'd' || e.key === 'D' || e.key === 'ArrowRight') {
      e.preventDefault();
      sendDir(4);
    } else if (e.key === ' ') {
      e.preventDefault();
      paused = !paused;
      els.btnPause.textContent = paused ? '继续' : '暂停';
    }
  });

  document.querySelectorAll('.dpad-btn').forEach((btn) => {
    btn.addEventListener('click', () => {
      sendDir(Number(btn.dataset.dir));
    });
  });

  els.btnStart.addEventListener('click', restartGame);
  els.btnOverlayRestart.addEventListener('click', restartGame);
  els.btnPause.addEventListener('click', () => {
    paused = !paused;
    els.btnPause.textContent = paused ? '继续' : '暂停';
  });
  els.btnResetLb.addEventListener('click', () => {
    localStorage.removeItem(STORAGE_KEY);
    Module._pac_lb_init_default();
    saveLeaderboardFromWasm();
  });

  requestAnimationFrame(frame);
}

boot();
