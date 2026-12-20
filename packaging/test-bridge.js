'use strict';
// Functional test of gui/engine.js against the built soul binary.
// Run after packaging/build-engine.sh:  node packaging/test-bridge.js
// (uses a fake qemu-system-x86_64 via PATH and an isolated SOUL_DATA_DIR)

const fs = require('fs');
const path = require('path');

const REPO_ROOT = path.join(__dirname, '..');
const T = fs.mkdtempSync('/tmp/soul-bridge-');

process.env.SOUL_ENGINE_PATH = path.join(REPO_ROOT, 'build', 'debian', 'soul');
process.env.SOUL_DATA_DIR = path.join(T, 'data');

fs.mkdirSync(process.env.SOUL_DATA_DIR, { recursive: true });
fs.mkdirSync(path.join(T, 'fakebin'), { recursive: true });
fs.writeFileSync(path.join(T, 'fake.iso'), '');
fs.writeFileSync(path.join(T, 'fakebin', 'qemu-system-x86_64'), `#!/bin/bash
prev=""; pidfile=""
for a in "$@"; do
  if [ "$prev" = "-pidfile" ]; then pidfile="$a"; fi
  prev="$a"
done
echo "ARGS: $*" >> ${T}/qemu.log
if [ -n "$pidfile" ]; then
  nohup bash -c 'sleep 120' >/dev/null 2>&1 &
  echo "$!" > "$pidfile"
fi
exit 0
`);
fs.chmodSync(path.join(T, 'fakebin', 'qemu-system-x86_64'), 0o755);
process.env.PATH = `${path.join(T, 'fakebin')}:${process.env.PATH}`;

const engine = require(path.join(REPO_ROOT, 'gui', 'engine.js'));

let pass = 0, fail = 0;
function ok(cond, label, extra) {
    if (cond) { pass++; console.log('PASS:', label); }
    else { fail++; console.log('FAIL:', label, extra !== undefined ? JSON.stringify(extra) : ''); }
}

(async () => {
    let instances = await engine.create({
        name: 'BridgeTest', cpuCores: 3, ramMb: 1536, storageGb: 8,
        androidVersion: '9.0', isoPath: path.join(T, 'fake.iso')
    });
    ok(instances.length === 1, 'create + list via bridge');
    const inst = instances[0];
    ok(inst.id === 1 && inst.name === 'BridgeTest', 'mapped fields');
    ok(inst.state === 'stopped', 'state stopped');
    ok(inst.config.cpuCores === 3 && inst.config.ramMb === 1536 &&
       inst.config.androidVersion === '9.0', 'config mapping');

    await engine.create({ name: 'NoIso' });
    let rejected = null;
    try { await engine.start(2); } catch (e) { rejected = e; }
    ok(rejected && /no bootable ISO|Failed to start/.test(rejected.message),
       'start without iso rejects');
    await engine.delete(2);

    instances = await engine.start(inst.id);
    ok(instances[0].state === 'running', 'state running after start');
    ok(instances[0].adbPort === 5557, 'adb port mapped');
    const qemuLog = fs.readFileSync(path.join(T, 'qemu.log'), 'utf8');
    ok(qemuLog.includes('accel=tcg') && qemuLog.includes('-cdrom') &&
       qemuLog.includes('-daemonize'), 'qemu args correct');

    instances = await engine.stop(inst.id);
    ok(instances[0].state === 'stopped', 'state stopped after stop');

    let pauseRejected = null;
    try { await engine.pause(inst.id); } catch (e) { pauseRejected = e; }
    ok(!!pauseRejected, 'pause on stopped instance rejects');

    instances = await engine.delete(inst.id);
    ok(instances.length === 0, 'delete via bridge');
    ok(engine.enginePath.endsWith('soul'), 'enginePath resolved');

    console.log(`\n=== BRIDGE SUMMARY: ${pass} passed, ${fail} failed ===`);
    fs.rmSync(T, { recursive: true, force: true });
    process.exit(fail === 0 ? 0 : 1);
})().catch(err => {
    console.error('BRIDGE TEST CRASH:', err);
    process.exit(2);
});
