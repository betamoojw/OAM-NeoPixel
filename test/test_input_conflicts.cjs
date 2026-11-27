// Behavioral checks of the generated ETS conflict logic for the inputs (port list Input of the board header or manual GPIO);
// run after Build-Release.ps1 -SkipFirmware.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const ctx = vm.createContext({});
vm.runInContext(fs.readFileSync('src/NeoPixel.hw.module.gen.js', 'utf8'), ctx);
const uses = ctx.NEOHW_conflictUses;
const boards = ctx.NEOHW_conflictBoards;
const use = name => uses.findIndex(u => u.n === name);
function flags(boardId, settings) {
    const board = boards[boardId];
    const input = {Sel: boardId, P_BIEnabled: 1, P_Input1Active: 1, P_Input2Active: 1, P_Strips: 0, P_Relays: 0};
    for (let i = 0; i < uses.length; ++i) input[`U${i}B${board.s}`] = 15;
    for (const [name, port] of Object.entries(settings.ports || {})) input[`U${use(name)}B${board.s}`] = port;
    for (const [name, gpio] of Object.entries(settings.manual || {})) input[`M${use(name)}_0`] = gpio;
    Object.assign(input, settings.params || {});
    return Object.fromEntries(Array.from(ctx.NEOHW_conflictFlags(input), (flag, i) => [uses[i].n, flag]));
}
assert.equal(uses[use('Input1')].l, 'Input');
assert.equal(uses[use('Input2')].l, 'Input');
// Input lists of the board headers (HW_INPUT_<n>_GPIO): raw pads, never the output-only LED terminals
assert.deepEqual(Array.from(boards[0x1322].lists.Input), [41, 42, 40, 39], 'S3 V1.5: raw D12/D11 and JTAG pads');
assert.deepEqual(Array.from(boards[0x1322].ports), [2, 3, 4, 5, 6, 7, 8, 9], 'S3 V1.5: LED ports unchanged');
assert.deepEqual(Array.from(boards[0x2000].lists.Input), [33, 12], 'GL-C-309WL: IO33 and IO12');
assert.deepEqual(Array.from(boards[0x2002].lists.Input), [], 'GL-C-620WL: IO13 is the program button');
assert.ok(boards[0x2002].rsv.includes(13));
assert.deepEqual(Array.from(boards[0x2120].lists.Input), [15, 12, 2], 'Quad V3: Q1-Q3, no Q4 (GPIO4 = LED4)');
// C6 Mini: input terminal 1 is the same physical GPIO as output terminal 1
let result = flags(0x1331, {ports: {Input1: 0, Strip1Data: 0}, params: {P_Strips: 1, P_Type1: 0}});
assert.equal(result.Input1, 1);
assert.equal(result.Strip1Data, 1);
// S3 V1.5: input 1 (GPIO41) is no LED port, strip on port 1 (GPIO2) is free of it
result = flags(0x1322, {ports: {Input1: 0, Strip1Data: 0}, params: {P_Strips: 1, P_Type1: 0}});
assert.equal(result.Input1, 0);
assert.equal(result.Strip1Data, 0);
// Two inputs on one entry; different entries are free
result = flags(0x1322, {ports: {Input1: 0, Input2: 0}});
assert.equal(result.Input1, 1);
assert.equal(result.Input2, 1);
result = flags(0x1322, {ports: {Input1: 0, Input2: 1}});
assert.equal(result.Input1, 0);
assert.equal(result.Input2, 0);
// BI module off or channel inactive: no use
result = flags(0x1322, {ports: {Input1: 0, Input2: 0}, params: {P_BIEnabled: 0}});
assert.equal(result.Input1, 0);
assert.equal(result.Input2, 0);
result = flags(0x1322, {ports: {Input1: 0, Input2: 0}, params: {P_Input2Active: 0}});
assert.equal(result.Input1, 0);
assert.equal(result.Input2, 0);
// Quad V3: Q1/GPIO15 is the input entry 1 and the external relay port 5
result = flags(0x2120, {ports: {Input1: 0, Relay1: 4}, params: {P_Relays: 1}});
assert.equal(result.Input1, 1);
assert.equal(result.Relay1, 1);
// GL-C-309WL: IO12 is input entry 2 and the external relay port 3
result = flags(0x2000, {ports: {Input1: 1, Relay1: 2}, params: {P_Relays: 1}});
assert.equal(result.Input1, 1);
assert.equal(result.Relay1, 1);
// Manual GPIO (value 10): two inputs on GPIO41 conflict, GPIO41/42 do not; the program button GPIO13 of the 620WL gets flag 2
result = flags(0x1322, {ports: {Input1: 10, Input2: 10}, manual: {Input1: 41, Input2: 41}});
assert.equal(result.Input1, 1);
assert.equal(result.Input2, 1);
result = flags(0x1322, {ports: {Input1: 10, Input2: 10}, manual: {Input1: 41, Input2: 42}});
assert.equal(result.Input1, 0);
assert.equal(result.Input2, 0);
assert.equal(flags(0x2002, {ports: {Input1: 10}, manual: {Input1: 13}}).Input1, 2);
// Not used (15), values outside the list (4 on a 4-entry list, 64), filler (97) and 255 occupy no GPIO
for (const port of [15, 4, 64, 97, 255]) {
    result = flags(0x1322, {ports: {Input1: port, Input2: 0}});
    assert.equal(result.Input1, 0, `value ${port}`);
    assert.equal(result.Input2, 0, `value ${port}`);
}
console.log('ETS input lists per board, input/output/relay conflicts, manual GPIO, activation and invalid selections passed');
