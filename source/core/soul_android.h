/*
 * Soul Android Emulator - Main Header
 * High-performance Android emulator for Windows
 * Copyright (c) 2026 Soul Android Team
 */

#ifndef SOUL_ANDROID_H
#define SOUL_ANDROID_H

#include <stdint.h>
#include <stdbool.h>

#ifdef _WIN32
    #define SOUL_API __declspec(dllexport)
    #include <windows.h>
#else
    #define SOUL_API
#endif

// Version information
#define SOUL_VERSION_MAJOR 1
#define SOUL_VERSION_MINOR 0
#define SOUL_VERSION_PATCH 0
#define SOUL_VERSION_STRING "1.0.0"
#define SOUL_BUILD_DATE __DATE__

// Configuration limits
#define MAX_INSTANCES 16
#define MAX_CPUS 16
#define MAX_RAM_GB 32
#define DEFAULT_RAM_MB 2048
#define DEFAULT_CPUS 4
#define DEFAULT_RESOLUTION_WIDTH 1920
#define DEFAULT_RESOLUTION_HEIGHT 1080
#define DEFAULT_DPI 240

// Instance states
typedef enum {
    INSTANCE_STATE_STOPPED = 0,
    INSTANCE_STATE_STARTING,
    INSTANCE_STATE_RUNNING,
    INSTANCE_STATE_PAUSED,
    INSTANCE_STATE_STOPPING,
    INSTANCE_STATE_ERROR
} InstanceState;

// Graphics backend
typedef enum {
    GRAPHICS_BACKEND_OPENGL = 0,
    GRAPHICS_BACKEND_VULKAN,
    GRAPHICS_BACKEND_DIRECTX11,
    GRAPHICS_BACKEND_DIRECTX12,
    GRAPHICS_BACKEND_SOFTWARE
} GraphicsBackend;

// Network mode
typedef enum {
    NETWORK_MODE_NAT = 0,
    NETWORK_MODE_BRIDGE,
    NETWORK_MODE_HOST_ONLY,
    NETWORK_MODE_NONE
} NetworkMode;

// Performance profile
typedef enum {
    PERF_PROFILE_ECO = 0,
    PERF_PROFILE_BALANCED,
    PERF_PROFILE_PERFORMANCE,
    PERF_PROFILE_GAMING,
    PERF_PROFILE_CUSTOM
} PerformanceProfile;

// Instance configuration
typedef struct {
    char name[256];
    char android_version[32];
    int cpu_cores;
    int ram_mb;
    int storage_gb;
    int width;
    int height;
    int dpi;
    GraphicsBackend graphics;
    NetworkMode network;
    PerformanceProfile profile;
    bool enable_root;
    bool enable_adb;
    bool enable_keyboard_mapping;
    bool enable_gamepad;
    char iso_path[1024];        // Bootable ISO (e.g. Android-x86) used by QEMU
    char shared_folder[1024];
} InstanceConfig;

// Instance runtime info
typedef struct {
    int id;
    InstanceState state;
    InstanceConfig config;
    uint64_t pid;
    double cpu_usage;
    uint64_t ram_usage_mb;
    double fps;
    uint64_t uptime_seconds;
    char ip_address[32];
    int adb_port;
} InstanceInfo;

// Performance metrics
typedef struct {
    double cpu_usage_percent;
    uint64_t ram_used_mb;
    uint64_t ram_total_mb;
    double gpu_usage_percent;
    uint64_t vram_used_mb;
    double fps_current;
    double fps_average;
    double frame_time_ms;
    uint64_t network_rx_bytes;
    uint64_t network_tx_bytes;
    double disk_read_mbps;
    double disk_write_mbps;
} PerformanceMetrics;

// Sensor data
typedef struct {
    float accelerometer[3];     // x, y, z
    float gyroscope[3];         // x, y, z
    float magnetometer[3];      // x, y, z
    double latitude;
    double longitude;
    double altitude;
    float light_level;
    float proximity;
    float pressure;
    float humidity;
    float temperature;
    int step_count;
} SensorData;

// Battery state
typedef struct {
    int level;                  // 0-100
    bool is_charging;
    int temperature;            // Celsius
    int voltage;                // mV
    char health[32];
} BatteryState;

// Callback types
typedef void (*InstanceStateCallback)(int instance_id, InstanceState state);
typedef void (*PerformanceCallback)(int instance_id, PerformanceMetrics* metrics);
typedef void (*LogCallback)(int level, const char* message);

// Core API functions
SOUL_API int soul_init(void);
SOUL_API void soul_shutdown(void);
SOUL_API const char* soul_get_version(void);

// Instance management
SOUL_API int soul_create_instance(const InstanceConfig* config);
SOUL_API int soul_delete_instance(int instance_id);
SOUL_API int soul_start_instance(int instance_id);
SOUL_API int soul_stop_instance(int instance_id);
SOUL_API int soul_pause_instance(int instance_id);
SOUL_API int soul_resume_instance(int instance_id);
SOUL_API int soul_restart_instance(int instance_id);
SOUL_API int soul_clone_instance(int source_id, const char* new_name);
SOUL_API int soul_get_instance_count(void);
SOUL_API int soul_get_instance_info(int instance_id, InstanceInfo* info);
SOUL_API int soul_list_instances(InstanceInfo* instances, int max_count);

// Configuration
SOUL_API int soul_set_config(int instance_id, const InstanceConfig* config);
SOUL_API int soul_get_config(int instance_id, InstanceConfig* config);
SOUL_API int soul_set_resolution(int instance_id, int width, int height, int dpi);
SOUL_API int soul_set_performance_profile(int instance_id, PerformanceProfile profile);

// Graphics
SOUL_API int soul_set_graphics_backend(int instance_id, GraphicsBackend backend);
SOUL_API int soul_set_fps_limit(int instance_id, int fps);
SOUL_API int soul_take_screenshot(int instance_id, const char* path);
SOUL_API int soul_start_recording(int instance_id, const char* path);
SOUL_API int soul_stop_recording(int instance_id);

// Input handling
SOUL_API int soul_send_touch(int instance_id, int x, int y, int action);
SOUL_API int soul_send_multitouch(int instance_id, int* x, int* y, int* actions, int count);
SOUL_API int soul_send_key(int instance_id, int keycode, int action);
SOUL_API int soul_send_text(int instance_id, const char* text);
SOUL_API int soul_send_gesture(int instance_id, const char* gesture_type);

// Sensors
SOUL_API int soul_set_sensor_data(int instance_id, const SensorData* data);
SOUL_API int soul_set_location(int instance_id, double lat, double lon, double alt);
SOUL_API int soul_set_battery(int instance_id, const BatteryState* state);

// Networking
SOUL_API int soul_set_network_mode(int instance_id, NetworkMode mode);
SOUL_API int soul_set_network_speed(int instance_id, int download_kbps, int upload_kbps);
SOUL_API int soul_set_proxy(int instance_id, const char* host, int port);
SOUL_API int soul_enable_vpn(int instance_id, const char* config_path);

// File system
SOUL_API int soul_install_apk(int instance_id, const char* apk_path);
SOUL_API int soul_uninstall_app(int instance_id, const char* package_name);
SOUL_API int soul_push_file(int instance_id, const char* local_path, const char* remote_path);
SOUL_API int soul_pull_file(int instance_id, const char* remote_path, const char* local_path);
SOUL_API int soul_set_shared_folder(int instance_id, const char* folder_path);

// ADB
SOUL_API int soul_adb_connect(int instance_id);
SOUL_API int soul_adb_command(int instance_id, const char* command, char* output, int max_len);
SOUL_API int soul_get_adb_port(int instance_id);

// Backup/Restore
SOUL_API int soul_backup(int instance_id, const char* backup_path);
SOUL_API int soul_restore(int instance_id, const char* backup_path);
SOUL_API int soul_snapshot_create(int instance_id, const char* name);
SOUL_API int soul_snapshot_restore(int instance_id, const char* name);
SOUL_API int soul_snapshot_delete(int instance_id, const char* name);

// Macros
SOUL_API int soul_macro_record_start(int instance_id);
SOUL_API int soul_macro_record_stop(int instance_id, const char* save_path);
SOUL_API int soul_macro_play(int instance_id, const char* macro_path, int repeat_count);
SOUL_API int soul_macro_stop(int instance_id);

// Performance monitoring
SOUL_API int soul_get_performance(int instance_id, PerformanceMetrics* metrics);
SOUL_API void soul_set_performance_callback(PerformanceCallback callback);
SOUL_API void soul_set_state_callback(InstanceStateCallback callback);
SOUL_API void soul_set_log_callback(LogCallback callback);

// Clipboard
SOUL_API int soul_clipboard_copy(int instance_id, const char* text);
SOUL_API int soul_clipboard_paste(int instance_id, char* buffer, int max_len);
SOUL_API int soul_clipboard_sync_enable(int instance_id, bool enable);

#endif // SOUL_ANDROID_H
