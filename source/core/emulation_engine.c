/*
 * Soul Android Emulator - Emulation Engine
 * Core emulation functionality using QEMU backend
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <signal.h>
#include <errno.h>
#include "soul_android.h"
#include "instance_store.h"

#ifdef _WIN32
#include <windows.h>
#include <process.h>
#define usleep(x) Sleep((x)/1000)
#define pid_t DWORD
#else
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#endif

// Thread mutex abstraction
#ifdef _WIN32
typedef CRITICAL_SECTION mutex_t;
#define mutex_init(m) InitializeCriticalSection(m)
#define mutex_lock(m) EnterCriticalSection(m)
#define mutex_unlock(m) LeaveCriticalSection(m)
#define mutex_destroy(m) DeleteCriticalSection(m)
#else
#include <pthread.h>
typedef pthread_mutex_t mutex_t;
#define mutex_init(m) pthread_mutex_init(m, NULL)
#define mutex_lock(m) pthread_mutex_lock(m)
#define mutex_unlock(m) pthread_mutex_unlock(m)
#define mutex_destroy(m) pthread_mutex_destroy(m)
#endif

// Global state
static bool g_initialized = false;
static InstanceInfo g_instances[MAX_INSTANCES];
static int g_instance_count = 0;
static int g_next_id = 1;
static mutex_t g_mutex;
static bool g_mutex_created = false;

// Callbacks
static InstanceStateCallback g_state_callback = NULL;
static PerformanceCallback g_perf_callback = NULL;
static LogCallback g_log_callback = NULL;

// Internal logging
static void log_message(int level, const char* format, ...) {
    char buffer[4096];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    
    if (g_log_callback) {
        g_log_callback(level, buffer);
    } else {
        fprintf(level >= 2 ? stderr : stdout, "[Soul] %s\n", buffer);
    }
}

// Find free instance slot
static int find_free_slot(void) {
    for (int i = 0; i < MAX_INSTANCES; i++) {
        if (g_instances[i].state == INSTANCE_STATE_STOPPED && g_instances[i].id == 0) {
            return i;
        }
    }
    return -1;
}

// Find instance by ID
static int find_instance(int id) {
    for (int i = 0; i < MAX_INSTANCES; i++) {
        if (g_instances[i].id == id) {
            return i;
        }
    }
    return -1;
}

// Append a single-quoted, shell-safe token: '...'\''...' for embedded quotes
static void append_shell_quoted(char* cmd, size_t size, const char* s) {
    size_t o = strlen(cmd);
    if (o + 3 >= size) return;
    cmd[o++] = '\''; cmd[o] = '\0';
    for (const char* p = s; *p; p++) {
        if (o + 5 >= size) break;
        if (*p == '\'') {
            // close quote, escaped quote, reopen
            cmd[o++] = '\''; cmd[o++] = '\\'; cmd[o++] = '\''; cmd[o++] = '\'';
        } else {
            cmd[o++] = *p;
        }
        cmd[o] = '\0';
    }
    if (o + 2 < size) {
        cmd[o++] = '\'';
        cmd[o] = '\0';
    }
}

// Pick the QEMU display: explicit override, GTK on a desktop session, else none
static const char* qemu_display_mode(void) {
    const char* disp = getenv("SOUL_QEMU_DISPLAY");
    if (disp && *disp) return disp;
    const char* dpy = getenv("DISPLAY");
    return (dpy && *dpy) ? "gtk" : "none";
}

// Generate QEMU command line
static char* build_qemu_command(const InstanceConfig* config, int instance_id) {
    static char cmd[8192];

    int adb_port = 5555 + (instance_id * 2);
    int vnc_port = 5900 + instance_id;

#ifdef _WIN32
    (void)qemu_display_mode;
    snprintf(cmd, sizeof(cmd),
        "qemu-system-x86_64.exe "
        "-name \"%s\" "
        "-machine q35,accel=whpx:tcg "
        "-cpu max "
        "-smp %d "
        "-m %d "
        "-device virtio-gpu "
        "-device virtio-tablet "
        "-device virtio-keyboard "
        "-device virtio-net,netdev=net0 "
        "-netdev user,id=net0,hostfwd=tcp::%d-:5555 "
        "-vnc :%d",
        config->name,
        config->cpu_cores,
        config->ram_mb,
        adb_port,
        instance_id
    );
#else
    // -cpu host only works with KVM; fall back to a portable CPU without it
    bool kvm = access("/dev/kvm", R_OK | W_OK) == 0;
    const char* machine = kvm ? "q35,accel=kvm:tcg" : "q35,accel=tcg";
    const char* cpu = kvm ? "host" : "max";

    // Compose the command incrementally so paths stay shell-quoted
    cmd[0] = '\0';
    const char* fmt_head =
        "qemu-system-x86_64 "
        "-machine %s "
        "-cpu %s "
        "-smp %d "
        "-m %d "
        "-device virtio-gpu-pci "
        "-device virtio-tablet-pci "
        "-device virtio-keyboard-pci "
        "-device virtio-net-pci,netdev=net0 "
        "-netdev user,id=net0,hostfwd=tcp::%d-:5555 "
        "-display %s "
        "-vnc :%d "
        "-daemonize "
        "-pidfile /tmp/soul_instance_%d.pid";
    snprintf(cmd, sizeof(cmd), fmt_head,
        machine, cpu, config->cpu_cores, config->ram_mb,
        adb_port, qemu_display_mode(), vnc_port, instance_id);

    // Instance name as window title (quoted, not interpolated by the shell)
    size_t o = strlen(cmd);
    snprintf(cmd + o, sizeof(cmd) - o, " -name ");
    append_shell_quoted(cmd, sizeof(cmd), config->name);

    // Bootable ISO (required to actually boot Android)
    if (config->iso_path[0] != '\0') {
        o = strlen(cmd);
        snprintf(cmd + o, sizeof(cmd) - o, " -cdrom ");
        append_shell_quoted(cmd, sizeof(cmd), config->iso_path);
        o = strlen(cmd);
        snprintf(cmd + o, sizeof(cmd) - o, " -boot order=d");
    }
#endif

    return cmd;
}

// Update instance state
static void update_state(int slot, InstanceState state) {
    g_instances[slot].state = state;
    // Persist state transitions so they survive process restarts
    instance_store_save(g_instances, MAX_INSTANCES);
    if (g_state_callback) {
        g_state_callback(g_instances[slot].id, state);
    }
}

// API Implementation

SOUL_API int soul_init(void) {
    if (!g_mutex_created) {
        mutex_init(&g_mutex);
        g_mutex_created = true;
    }
    
    mutex_lock(&g_mutex);
    
    if (g_initialized) {
        mutex_unlock(&g_mutex);
        return 0;
    }
    
    // Initialize instance array
    memset(g_instances, 0, sizeof(g_instances));
    g_instance_count = 0;

    // Restore persisted instances (survives CLI/GUI restarts)
    int loaded = instance_store_load(g_instances, MAX_INSTANCES);
    if (loaded > 0) {
        g_instance_count = loaded;
        for (int i = 0; i < MAX_INSTANCES; i++) {
            if (g_instances[i].id >= g_next_id) {
                g_next_id = g_instances[i].id + 1;
            }
        }
        log_message(0, "Restored %d instance(s) from %s", loaded,
                    getenv("SOUL_DATA_DIR") ? "SOUL_DATA_DIR"
                                            : "~/.soul-android/instances.json");
    }

    log_message(0, "Soul Android v%s initialized", SOUL_VERSION_STRING);
    g_initialized = true;
    
    mutex_unlock(&g_mutex);
    return 0;
}

SOUL_API void soul_shutdown(void) {
    if (!g_mutex_created) return;
    
    mutex_lock(&g_mutex);
    
    if (!g_initialized) {
        mutex_unlock(&g_mutex);
        return;
    }
    
    // Stop all running instances
    for (int i = 0; i < MAX_INSTANCES; i++) {
        if (g_instances[i].state == INSTANCE_STATE_RUNNING) {
            // Direct stop without recursive lock
            g_instances[i].state = INSTANCE_STATE_STOPPED;
        }
    }
    
    g_initialized = false;
    log_message(0, "Soul Android shutdown complete");
    
    mutex_unlock(&g_mutex);
}

SOUL_API const char* soul_get_version(void) {
    return SOUL_VERSION_STRING;
}

SOUL_API int soul_create_instance(const InstanceConfig* config) {
    if (!g_initialized || !config) return -1;
    
    mutex_lock(&g_mutex);
    
    int slot = find_free_slot();
    if (slot < 0) {
        log_message(2, "No free instance slots available");
        mutex_unlock(&g_mutex);
        return -1;
    }
    
    // Generate unique ID
    int id = g_next_id++;
    
    // Initialize instance
    memset(&g_instances[slot], 0, sizeof(InstanceInfo));
    g_instances[slot].id = id;
    g_instances[slot].state = INSTANCE_STATE_STOPPED;
    memcpy(&g_instances[slot].config, config, sizeof(InstanceConfig));
    // Keep in sync with build_qemu_command() and filesystem_bridge.c:
    // the hostfwd and adb tooling use the instance ID, not the slot index
    g_instances[slot].adb_port = 5555 + (id * 2);

    g_instance_count++;

    // Persist the new instance immediately
    instance_store_save(g_instances, MAX_INSTANCES);

    log_message(0, "Created instance '%s' with ID %d", config->name, id);
    
    mutex_unlock(&g_mutex);
    return id;
}

SOUL_API int soul_delete_instance(int instance_id) {
    if (!g_initialized) return -1;
    
    mutex_lock(&g_mutex);
    
    int slot = find_instance(instance_id);
    if (slot < 0) {
        mutex_unlock(&g_mutex);
        return -1;
    }
    
    // Stop if running
    if (g_instances[slot].state == INSTANCE_STATE_RUNNING) {
        g_instances[slot].state = INSTANCE_STATE_STOPPED;
    }
    
    // Clear slot
    memset(&g_instances[slot], 0, sizeof(InstanceInfo));
    g_instance_count--;

    // Persist the removal
    instance_store_save(g_instances, MAX_INSTANCES);

    log_message(0, "Deleted instance ID %d", instance_id);
    
    mutex_unlock(&g_mutex);
    return 0;
}

SOUL_API int soul_start_instance(int instance_id) {
    if (!g_initialized) return -1;
    
    mutex_lock(&g_mutex);
    
    int slot = find_instance(instance_id);
    if (slot < 0) {
        mutex_unlock(&g_mutex);
        return -1;
    }
    
    if (g_instances[slot].state == INSTANCE_STATE_RUNNING) {
        mutex_unlock(&g_mutex);
        return 0; // Already running
    }

    // A bootable ISO is required, otherwise QEMU exits with "No bootable device"
    const char* iso = g_instances[slot].config.iso_path;
    if (iso[0] == '\0') {
        update_state(slot, INSTANCE_STATE_ERROR);
        log_message(2, "Instance %d has no bootable ISO; set one with "
                       "'soul --iso %d <file.iso>' or at creation time "
                       "(--iso <file.iso>)", instance_id, instance_id);
        mutex_unlock(&g_mutex);
        return -1;
    }
    if (access(iso, R_OK) != 0) {
        update_state(slot, INSTANCE_STATE_ERROR);
        log_message(2, "Cannot read ISO '%s': %s", iso, strerror(errno));
        mutex_unlock(&g_mutex);
        return -1;
    }

    update_state(slot, INSTANCE_STATE_STARTING);
    
    // Build and execute QEMU command
    char* cmd = build_qemu_command(&g_instances[slot].config, instance_id);
    log_message(0, "Starting instance: %s", cmd);
    
    int ret = system(cmd);
    if (ret != 0) {
        update_state(slot, INSTANCE_STATE_ERROR);
        log_message(2, "Failed to start instance %d", instance_id);
        mutex_unlock(&g_mutex);
        return -1;
    }
    
#ifndef _WIN32
    // Read PID on Unix
    char pid_path[256];
    snprintf(pid_path, sizeof(pid_path), "/tmp/soul_instance_%d.pid", instance_id);
    FILE* f = fopen(pid_path, "r");
    if (f) {
        unsigned long pid;
        if (fscanf(f, "%lu", &pid) == 1) {
            g_instances[slot].pid = pid;
        }
        fclose(f);
    }
#endif
    
    update_state(slot, INSTANCE_STATE_RUNNING);
    log_message(0, "Instance %d started", instance_id);
    
    mutex_unlock(&g_mutex);
    return 0;
}

SOUL_API int soul_stop_instance(int instance_id) {
    if (!g_initialized) return -1;
    
    mutex_lock(&g_mutex);
    
    int slot = find_instance(instance_id);
    if (slot < 0) {
        mutex_unlock(&g_mutex);
        return -1;
    }
    
    if (g_instances[slot].state != INSTANCE_STATE_RUNNING &&
        g_instances[slot].state != INSTANCE_STATE_PAUSED) {
        mutex_unlock(&g_mutex);
        return 0;
    }
    
    update_state(slot, INSTANCE_STATE_STOPPING);
    
    // Kill the QEMU process
    if (g_instances[slot].pid > 0) {
#ifdef _WIN32
        HANDLE hProc = OpenProcess(PROCESS_TERMINATE, FALSE, (DWORD)g_instances[slot].pid);
        if (hProc) {
            TerminateProcess(hProc, 0);
            CloseHandle(hProc);
        }
#else
        kill((pid_t)g_instances[slot].pid, SIGTERM);
        usleep(100000); // 100ms
        kill((pid_t)g_instances[slot].pid, SIGKILL);
#endif
    }
    
    g_instances[slot].pid = 0;
    update_state(slot, INSTANCE_STATE_STOPPED);
    log_message(0, "Instance %d stopped", instance_id);
    
    mutex_unlock(&g_mutex);
    return 0;
}

SOUL_API int soul_pause_instance(int instance_id) {
    if (!g_initialized) return -1;
    
    mutex_lock(&g_mutex);
    
    int slot = find_instance(instance_id);
    if (slot < 0 || g_instances[slot].state != INSTANCE_STATE_RUNNING) {
        mutex_unlock(&g_mutex);
        return -1;
    }
    
#ifndef _WIN32
    // Send SIGSTOP to pause
    if (g_instances[slot].pid > 0) {
        kill((pid_t)g_instances[slot].pid, SIGSTOP);
    }
#endif
    
    update_state(slot, INSTANCE_STATE_PAUSED);
    log_message(0, "Instance %d paused", instance_id);
    
    mutex_unlock(&g_mutex);
    return 0;
}

SOUL_API int soul_resume_instance(int instance_id) {
    if (!g_initialized) return -1;
    
    mutex_lock(&g_mutex);
    
    int slot = find_instance(instance_id);
    if (slot < 0 || g_instances[slot].state != INSTANCE_STATE_PAUSED) {
        mutex_unlock(&g_mutex);
        return -1;
    }
    
#ifndef _WIN32
    // Send SIGCONT to resume
    if (g_instances[slot].pid > 0) {
        kill((pid_t)g_instances[slot].pid, SIGCONT);
    }
#endif
    
    update_state(slot, INSTANCE_STATE_RUNNING);
    log_message(0, "Instance %d resumed", instance_id);
    
    mutex_unlock(&g_mutex);
    return 0;
}

SOUL_API int soul_restart_instance(int instance_id) {
    int ret = soul_stop_instance(instance_id);
    if (ret == 0) {
        usleep(500000); // 500ms delay
        ret = soul_start_instance(instance_id);
    }
    return ret;
}

SOUL_API int soul_clone_instance(int source_id, const char* new_name) {
    if (!g_initialized) return -1;
    
    mutex_lock(&g_mutex);
    
    int src_slot = find_instance(source_id);
    if (src_slot < 0) {
        mutex_unlock(&g_mutex);
        return -1;
    }
    
    InstanceConfig new_config;
    memcpy(&new_config, &g_instances[src_slot].config, sizeof(InstanceConfig));
    strncpy(new_config.name, new_name, sizeof(new_config.name) - 1);
    
    mutex_unlock(&g_mutex);
    
    return soul_create_instance(&new_config);
}

SOUL_API int soul_get_instance_count(void) {
    return g_instance_count;
}

SOUL_API int soul_get_instance_info(int instance_id, InstanceInfo* info) {
    if (!g_initialized || !info) return -1;
    
    mutex_lock(&g_mutex);
    
    int slot = find_instance(instance_id);
    if (slot < 0) {
        mutex_unlock(&g_mutex);
        return -1;
    }
    
    memcpy(info, &g_instances[slot], sizeof(InstanceInfo));
    
    mutex_unlock(&g_mutex);
    return 0;
}

SOUL_API int soul_list_instances(InstanceInfo* instances, int max_count) {
    if (!g_initialized || !instances) return -1;

    mutex_lock(&g_mutex);

    int count = 0;
    for (int i = 0; i < MAX_INSTANCES && count < max_count; i++) {
        if (g_instances[i].id > 0) {
            memcpy(&instances[count], &g_instances[i], sizeof(InstanceInfo));
            count++;
        }
    }

    mutex_unlock(&g_mutex);
    return count;
}

SOUL_API int soul_set_config(int instance_id, const InstanceConfig* config) {
    if (!g_initialized || !config) return -1;

    mutex_lock(&g_mutex);

    int slot = find_instance(instance_id);
    if (slot < 0) {
        mutex_unlock(&g_mutex);
        return -1;
    }

    memcpy(&g_instances[slot].config, config, sizeof(InstanceConfig));
    instance_store_save(g_instances, MAX_INSTANCES);

    mutex_unlock(&g_mutex);
    return 0;
}

SOUL_API int soul_get_config(int instance_id, InstanceConfig* config) {
    if (!g_initialized || !config) return -1;

    mutex_lock(&g_mutex);

    int slot = find_instance(instance_id);
    if (slot < 0) {
        mutex_unlock(&g_mutex);
        return -1;
    }

    memcpy(config, &g_instances[slot].config, sizeof(InstanceConfig));

    mutex_unlock(&g_mutex);
    return 0;
}

// Callbacks
SOUL_API void soul_set_performance_callback(PerformanceCallback callback) {
    g_perf_callback = callback;
}

SOUL_API void soul_set_state_callback(InstanceStateCallback callback) {
    g_state_callback = callback;
}

SOUL_API void soul_set_log_callback(LogCallback callback) {
    g_log_callback = callback;
}
