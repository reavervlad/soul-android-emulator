'use strict';

// Bridge between the Electron UI and the soul console engine.
// Every operation spawns the engine as a subprocess (no shell) and parses
// its JSON output. Instance state lives in the engine store
// (~/.soul-android/instances.json), so the GUI, the CLI and scripts all
// see the same data.

const { execFile } = require('child_process');
const fs = require('fs');
const path = require('path');

function resolveEnginePath() {
    if (process.env.SOUL_ENGINE_PATH &&
        fs.existsSync(process.env.SOUL_ENGINE_PATH)) {
        return process.env.SOUL_ENGINE_PATH;
    }
    if (fs.existsSync('/usr/bin/soul')) {
        return '/usr/bin/soul';
    }
    // Fallback for running from the upstream repository layout
    return path.join(__dirname, '..', 'build', 'linux', 'soul');
}

const enginePath = resolveEnginePath();

// APK installs can legitimately take a couple of minutes
const DEFAULT_TIMEOUT_MS = 120000;

function runEngine(args, timeoutMs) {
    const timeout = timeoutMs || DEFAULT_TIMEOUT_MS;
    return new Promise((resolve, reject) => {
        execFile(enginePath, args, {
            timeout,
            maxBuffer: 10 * 1024 * 1024,
            windowsHide: true
        }, (err, stdout, stderr) => {
            if (err) {
                const detail = String(stderr || stdout || err.message || '').trim();
                reject(new Error(detail || `soul exited with code ${err.code}`));
                return;
            }
            resolve({ stdout: String(stdout || ''), stderr: String(stderr || '') });
        });
    });
}

const STATE_NAMES = ['stopped', 'starting', 'running', 'paused', 'stopping', 'error'];

function mapInstance(raw) {
    const cfg = raw.config || {};
    return {
        id: raw.id,
        name: cfg.name || `Instance ${raw.id}`,
        state: STATE_NAMES[raw.state] || 'error',
        adbPort: raw.adb_port,
        config: {
            name: cfg.name || '',
            androidVersion: cfg.android_version || '11.0',
            cpuCores: cfg.cpu_cores || 4,
            ramMb: cfg.ram_mb || 2048,
            storageGb: cfg.storage_gb || 32,
            width: cfg.width || 1920,
            height: cfg.height || 1080,
            dpi: cfg.dpi || 240,
            graphics: cfg.graphics || 0,
            isoPath: cfg.iso_path || ''
        }
    };
}

function parseInstances(stdout) {
    // stdout is pure JSON, but tolerate banner text defensively
    const start = stdout.indexOf('{');
    if (start < 0) {
        throw new Error('Engine produced no JSON output');
    }
    const data = JSON.parse(stdout.slice(start));
    return (data.instances || []).map(mapInstance);
}

async function list() {
    const { stdout } = await runEngine(['--list', '--json']);
    return parseInstances(stdout);
}

async function create(config) {
    const args = ['--create', (config && config.name) || 'New Instance'];
    if (config) {
        if (config.cpuCores) args.push('--cpus', String(config.cpuCores));
        if (config.ramMb) args.push('--ram', String(config.ramMb));
        if (config.storageGb) args.push('--storage', String(config.storageGb));
        if (config.width && config.height) {
            args.push('--width', String(config.width),
                      '--height', String(config.height));
        }
        if (config.dpi) args.push('--dpi', String(config.dpi));
        if (config.androidVersion) args.push('--android', String(config.androidVersion));
        if (config.isoPath) args.push('--iso', String(config.isoPath));
    }
    await runEngine(args);
    return list();
}

async function start(id) {
    await runEngine(['--start', String(id)]);
    return list();
}

async function stop(id) {
    await runEngine(['--stop', String(id)]);
    return list();
}

async function pause(id) {
    await runEngine(['--pause', String(id)]);
    return list();
}

async function resume(id) {
    await runEngine(['--resume', String(id)]);
    return list();
}

async function deleteInstance(id) {
    await runEngine(['--delete', String(id)]);
    return list();
}

async function setIso(id, isoPath) {
    await runEngine(['--iso', String(id), String(isoPath)]);
    return list();
}

async function install(id, apkPath) {
    await runEngine(['--install', String(id), String(apkPath)], 600000);
    return list();
}

async function adb(id, command) {
    const { stdout } = await runEngine(['--adb', String(id), String(command)], 120000);
    return stdout;
}

module.exports = {
    list,
    create,
    start,
    stop,
    pause,
    resume,
    delete: deleteInstance,
    setIso,
    install,
    adb,
    enginePath
};
