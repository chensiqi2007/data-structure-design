import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import createPacmanModule from '../web/assets/pacman_core.js';

function assert(cond, msg) {
  if (!cond) {
    throw new Error(`WASM smoke failed: ${msg}`);
  }
}

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const wasmPath = path.resolve(__dirname, '../web/assets/pacman_core.wasm');
const wasmBinary = fs.readFileSync(wasmPath);

const Module = await createPacmanModule({
  instantiateWasm(imports, receiveInstance) {
    WebAssembly.instantiate(wasmBinary, imports).then((result) => {
      receiveInstance(result.instance);
    });
    return {};
  },
});

Module._pac_init(20261204);

assert(Module._pac_grid_width() === 20, 'gridWidth == 20');
assert(Module._pac_grid_height() === 21, 'gridHeight == 21');
assert(Module._pac_lives() === 3, 'initial lives == 3');
assert(Module._pac_alive() === 1, 'initially alive');

const initialDots = Module._pac_dots_left();
assert(initialDots > 200, `initial dots > 200 (got ${initialDots})`);

assert(Module._pac_skill_tree_count() === 7, 'skill tree count == 7');
assert(Module._pac_skill_tree_depth() === 3, 'skill tree depth == 3');
assert(Module._pac_skill_tree_leaf_count() === 4, 'skill tree leaf count == 4');

Module._pac_input_direction(4);
Module._pac_tick(0.15);
assert(Module._pac_score() === 10, 'score == 10 after eating dot');
assert(Module._pac_dots_left() === initialDots - 1, 'dots decremented');
assert(Module._pac_entity_count() > 0, 'entity count > 0');

Module._pac_lb_init_default();
const name = 'WasmHero';
const bytes = Module.lengthBytesUTF8(name) + 1;
const ptr = Module._malloc(bytes);
Module.stringToUTF8(name, ptr, bytes);
Module._pac_lb_add(ptr, 999);
Module._free(ptr);
assert(Module.UTF8ToString(Module._pac_lb_name(0)) === 'WasmHero', 'leaderboard top name');
assert(Module._pac_lb_score(0) === 999, 'leaderboard top score');

console.log('[PASS] WASM smoke test passed.');
