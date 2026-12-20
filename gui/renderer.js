const { ipcRenderer } = require('electron');

// API bridge for window controls
window.api = {
    minimize: () => ipcRenderer.invoke('window-minimize'),
    maximize: () => ipcRenderer.invoke('window-maximize'),
    close: () => ipcRenderer.invoke('window-close')
};

// App state
let instances = [];
let currentView = 'instances';

// Navigation
document.querySelectorAll('.nav-item').forEach(item => {
    item.addEventListener('click', () => {
        const view = item.dataset.view;
        if (view) {
            switchView(view);
            document.querySelectorAll('.nav-item').forEach(i => i.classList.remove('active'));
            item.classList.add('active');
        }
    });
});

function switchView(viewName) {
    document.querySelectorAll('.view').forEach(v => v.classList.remove('active'));
    document.getElementById(`${viewName}-view`).classList.add('active');
    currentView = viewName;
    
    if (viewName === 'performance') {
        startPerformanceMonitor();
    }
}

// Instances Management
async function loadInstances() {
    instances = await ipcRenderer.invoke('get-instances');
    renderInstances();
}

function renderInstances() {
    const grid = document.getElementById('instances-grid');
    const emptyState = document.getElementById('empty-state');
    
    if (instances.length === 0) {
        grid.style.display = 'none';
        emptyState.style.display = 'block';
        return;
    }
    
    grid.style.display = 'grid';
    emptyState.style.display = 'none';
    
    grid.innerHTML = instances.map(instance => `
        <div class="instance-card" data-id="${instance.id}">
            <div class="instance-header">
                <div class="instance-info">
                    <h3>${instance.name}</h3>
                    <span class="version">Android ${instance.config.androidVersion}</span>
                </div>
                <div class="instance-status ${instance.state}">
                    <span class="dot"></span>
                    ${instance.state === 'running' ? 'Running' : 'Stopped'}
                </div>
            </div>
            <div class="instance-specs">
                <div class="spec-item">
                    <div class="value">${instance.config.cpuCores}</div>
                    <div class="label">CPU Cores</div>
                </div>
                <div class="spec-item">
                    <div class="value">${instance.config.ramMb / 1024}GB</div>
                    <div class="label">RAM</div>
                </div>
                <div class="spec-item">
                    <div class="value">${instance.config.storageGb}GB</div>
                    <div class="label">Storage</div>
                </div>
            </div>
            <div class="instance-actions">
                ${instance.state === 'running' ? `
                    <button class="btn btn-danger btn-sm" onclick="stopInstance(${instance.id})">
                        <i class="fas fa-stop"></i> Stop
                    </button>
                ` : `
                    <button class="btn btn-success btn-sm" onclick="startInstance(${instance.id})">
                        <i class="fas fa-play"></i> Start
                    </button>
                `}
                <button class="btn btn-secondary btn-sm btn-icon" onclick="showInstanceMenu(${instance.id})">
                    <i class="fas fa-ellipsis-v"></i>
                </button>
            </div>
        </div>
    `).join('');
}

// Modal functions
function showCreateModal() {
    document.getElementById('create-modal').classList.add('active');
    document.getElementById('instance-name').focus();
}

function hideCreateModal() {
    document.getElementById('create-modal').classList.remove('active');
}

async function createInstance() {
    const name = document.getElementById('instance-name').value || 'New Instance';
    const androidVersion = document.getElementById('android-version').value;
    const graphics = document.getElementById('graphics-mode').value;
    const cpuCores = parseInt(document.getElementById('create-cpu').value);
    const ramMb = parseInt(document.getElementById('create-ram').value);
    const resolution = document.getElementById('create-resolution').value.split('x');
    
    const config = {
        name,
        androidVersion,
        graphics,
        cpuCores,
        ramMb,
        storageGb: 32,
        width: parseInt(resolution[0]),
        height: parseInt(resolution[1]),
        dpi: 240
    };
    
    await ipcRenderer.invoke('create-instance', config);
    await loadInstances();
    hideCreateModal();
    
    // Clear form
    document.getElementById('instance-name').value = '';
}

async function startInstance(id) {
    await ipcRenderer.invoke('start-instance', id);
    await loadInstances();
}

async function stopInstance(id) {
    await ipcRenderer.invoke('stop-instance', id);
    await loadInstances();
}

async function deleteInstance(id) {
    if (confirm('Are you sure you want to delete this instance?')) {
        await ipcRenderer.invoke('delete-instance', id);
        await loadInstances();
    }
}

function showInstanceMenu(id) {
    // Would show context menu with options like Edit, Clone, Delete, etc.
    if (confirm('Delete this instance?')) {
        deleteInstance(id);
    }
}

// Performance Monitor
let perfInterval;

function startPerformanceMonitor() {
    if (perfInterval) clearInterval(perfInterval);
    
    updatePerformance();
    perfInterval = setInterval(updatePerformance, 1000);
}

async function updatePerformance() {
    const perf = await ipcRenderer.invoke('get-performance');
    
    document.getElementById('cpu-usage').textContent = `${perf.cpuUsage.toFixed(1)}%`;
    document.getElementById('cpu-bar').style.width = `${perf.cpuUsage}%`;
    
    document.getElementById('ram-usage').textContent = `${perf.ramUsage.toFixed(0)} MB`;
    document.getElementById('ram-bar').style.width = `${(perf.ramUsage / 4096) * 100}%`;
    
    document.getElementById('gpu-usage').textContent = `${perf.gpuUsage.toFixed(1)}%`;
    document.getElementById('gpu-bar').style.width = `${perf.gpuUsage}%`;
    
    document.getElementById('fps-value').textContent = perf.fps;
}

// External links
function openExternal(url) {
    ipcRenderer.invoke('open-external', url);
}

// Keyboard shortcuts
document.addEventListener('keydown', (e) => {
    // Escape to close modals
    if (e.key === 'Escape') {
        hideCreateModal();
    }
    
    // Ctrl+N to create new instance
    if (e.ctrlKey && e.key === 'n') {
        e.preventDefault();
        showCreateModal();
    }
});

// Click outside modal to close
document.getElementById('create-modal').addEventListener('click', (e) => {
    if (e.target.classList.contains('modal')) {
        hideCreateModal();
    }
});

// Initialize
loadInstances();
