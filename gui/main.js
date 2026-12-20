const { app, BrowserWindow, ipcMain, Menu, Tray, dialog, shell } = require('electron');
const path = require('path');
const fs = require('fs');
const { spawn, exec } = require('child_process');
const Store = require('electron-store');
const engine = require('./engine');

const store = new Store();
let mainWindow;
let tray;

function createWindow() {
    mainWindow = new BrowserWindow({
        width: 1400,
        height: 900,
        minWidth: 1200,
        minHeight: 700,
        title: 'Soul Android',
        icon: path.join(__dirname, 'assets', 'icon.png'),
        webPreferences: {
            nodeIntegration: true,
            contextIsolation: false
        },
        frame: false,
        backgroundColor: '#0a0a0f',
        show: false
    });

    mainWindow.loadFile('index.html');

    mainWindow.once('ready-to-show', () => {
        mainWindow.show();
        console.log('[Soul] GUI ready');
    });

    mainWindow.on('closed', () => {
        mainWindow = null;
    });

    // Create system tray
    createTray();
}

function createTray() {
    tray = new Tray(path.join(__dirname, 'assets', 'tray-icon.png'));
    
    const contextMenu = Menu.buildFromTemplate([
        { label: 'Show Soul Android', click: () => mainWindow.show() },
        { type: 'separator' },
        { label: 'Quick Launch Instance 1', click: () => startInstance(1) },
        { label: 'Quick Launch Instance 2', click: () => startInstance(2) },
        { type: 'separator' },
        { label: 'Stop All Instances', click: () => stopAllInstances() },
        { type: 'separator' },
        { label: 'Exit', click: () => app.quit() }
    ]);

    tray.setToolTip('Soul Android');
    tray.setContextMenu(contextMenu);
    
    tray.on('double-click', () => {
        mainWindow.show();
    });
}

// IPC Handlers for renderer process (backed by the soul engine subprocess)
function engineError(context, err) {
    const message = `[${context}] ${err && err.message ? err.message : err}`;
    console.error(message);
    dialog.showErrorBox('Soul Android', message);
}

ipcMain.handle('get-instances', async () => {
    try {
        return await engine.list();
    } catch (err) {
        engineError('list', err);
        return [];
    }
});

ipcMain.handle('create-instance', async (event, config) => {
    try {
        const instances = await engine.create(config);
        return instances.find(i => i.name === (config && config.name)) ||
               instances[0] || null;
    } catch (err) {
        engineError('create', err);
        return null;
    }
});

ipcMain.handle('delete-instance', async (event, id) => {
    try {
        await engine.delete(id);
        return true;
    } catch (err) {
        engineError('delete', err);
        return false;
    }
});

ipcMain.handle('start-instance', async (event, id) => {
    try {
        const instances = await engine.start(id);
        return instances.find(i => i.id === id) || null;
    } catch (err) {
        engineError('start', err);
        return { error: err && err.message ? err.message : String(err) };
    }
});

ipcMain.handle('stop-instance', async (event, id) => {
    try {
        const instances = await engine.stop(id);
        return instances.find(i => i.id === id) || null;
    } catch (err) {
        engineError('stop', err);
        return { error: err && err.message ? err.message : String(err) };
    }
});

ipcMain.handle('get-settings', async () => {
    return store.get('settings', {
        theme: 'dark',
        language: 'en',
        startMinimized: false,
        closeToTray: true,
        checkUpdates: true,
        defaultResolution: '1920x1080',
        defaultRam: 2048,
        defaultCpu: 4
    });
});

ipcMain.handle('save-settings', async (event, settings) => {
    store.set('settings', settings);
    return settings;
});

ipcMain.handle('get-performance', async () => {
    // Return simulated performance data
    return {
        cpuUsage: Math.random() * 30 + 10,
        ramUsage: Math.random() * 500 + 300,
        gpuUsage: Math.random() * 40 + 5,
        fps: 60 + Math.floor(Math.random() * 60),
        networkRx: Math.random() * 1000,
        networkTx: Math.random() * 500
    };
});

ipcMain.handle('window-minimize', () => mainWindow.minimize());
ipcMain.handle('window-maximize', () => {
    if (mainWindow.isMaximized()) {
        mainWindow.unmaximize();
    } else {
        mainWindow.maximize();
    }
});
ipcMain.handle('window-close', () => {
    const settings = store.get('settings', {});
    if (settings.closeToTray) {
        mainWindow.hide();
    } else {
        app.quit();
    }
});

ipcMain.handle('open-external', async (event, url) => {
    shell.openExternal(url);
});

ipcMain.handle('select-file', async (event, options) => {
    const result = await dialog.showOpenDialog(mainWindow, {
        properties: ['openFile'],
        filters: options.filters || [{ name: 'All Files', extensions: ['*'] }]
    });
    return result.filePaths[0];
});

ipcMain.handle('select-folder', async () => {
    const result = await dialog.showOpenDialog(mainWindow, {
        properties: ['openDirectory']
    });
    return result.filePaths[0];
});

async function startInstance(id) {
    try {
        await engine.start(id);
    } catch (err) {
        engineError('start', err);
    }
}

async function stopAllInstances() {
    try {
        const instances = await engine.list();
        for (const inst of instances) {
            if (inst.state === 'running' || inst.state === 'paused') {
                await engine.stop(inst.id);
            }
        }
    } catch (err) {
        engineError('stop-all', err);
    }
}

app.whenReady().then(createWindow);

app.on('window-all-closed', () => {
    if (process.platform !== 'darwin') {
        app.quit();
    }
});

app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) {
        createWindow();
    }
});
