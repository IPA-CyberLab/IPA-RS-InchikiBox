// Keep RDP and the local socket tests tied to the same complete PPM frames.
'use strict';
const fs = require('node:fs');
const assert = require('node:assert/strict');

module.exports = function meterFrames(app) {
    assert.ok(app === 'x86_64' || app === 'aarch64');
    const frames = {};
    for (const file of ['frames', 'steps', 'resume']) {
        const list = fs.readFileSync('tests/devmeter/' + file + '.sha256', 'ascii');
        const pattern = file === 'frames' ?
            /^([a-f0-9]{64})  devmeter-(x86_64|aarch64)-([a-z]+)\.ppm$/ :
            /^([a-f0-9]{64})  meter-(x86_64|aarch64)-(18|19|20|21)-(changed|saved|lower|restored|resumed)\.ppm$/;
        for (const line of list.trim().split('\n')) {
            const [, hash, cpu, name, state] = line.match(pattern);
            if (cpu !== app) continue;
            if (state) {
                assert.equal(file === 'resume', state === 'resumed');
                if (name === '18') assert.equal(frames[state], hash);
            }
            const key = state ? state + name : name;
            assert.ok(!Object.hasOwn(frames, key));
            frames[key] = hash;
        }
    }
    assert.equal(Object.keys(frames).length, 28);
    return frames;
};
