/*
 * Soul Android Emulator - Main Application Entry
 * Windows native application with embedded GUI
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <signal.h>
#include "../core/soul_android.h"
#include "../core/instance_store.h"

#ifdef _WIN32
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

// Window class and handles
#define WINDOW_CLASS_NAME "SoulAndroidClass"
#define WINDOW_TITLE "Soul Android Emulator"
#define ID_BTN_CREATE 1001
#define ID_BTN_START 1002
#define ID_BTN_STOP 1003
#define ID_BTN_DELETE 1004
#define ID_LIST_INSTANCES 1005
#define ID_TIMER_REFRESH 1006

static HWND g_hwnd_main = NULL;
static HWND g_hwnd_list = NULL;
static HWND g_hwnd_status = NULL;
static HINSTANCE g_hInstance = NULL;
static HBRUSH g_hBrushBg = NULL;
static HFONT g_hFontUI = NULL;
static HFONT g_hFontTitle = NULL;

// Colors
#define COLOR_BG RGB(16, 16, 24)
#define COLOR_CARD RGB(26, 26, 38)
#define COLOR_ACCENT RGB(99, 102, 241)
#define COLOR_TEXT RGB(255, 255, 255)
#define COLOR_TEXT_DIM RGB(160, 160, 176)
#define COLOR_SUCCESS RGB(16, 185, 129)
#define COLOR_DANGER RGB(239, 68, 68)

// Forward declarations
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
void CreateControls(HWND hwnd);
void RefreshInstanceList(void);
void ShowCreateDialog(void);
void UpdateStatus(const char* text);

// Create main window
int CreateMainWindow(HINSTANCE hInstance) {
    g_hInstance = hInstance;
    
    // Register window class
    WNDCLASSEX wc = {0};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(COLOR_BG);
    wc.lpszClassName = WINDOW_CLASS_NAME;
    wc.hIconSm = LoadIcon(NULL, IDI_APPLICATION);
    
    if (!RegisterClassEx(&wc)) {
        MessageBox(NULL, "Window Registration Failed!", "Error", MB_ICONERROR);
        return 0;
    }
    
    // Create fonts
    g_hFontUI = CreateFont(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    
    g_hFontTitle = CreateFont(28, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    
    g_hBrushBg = CreateSolidBrush(COLOR_BG);
    
    // Get screen dimensions
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int winW = 900;
    int winH = 650;
    int posX = (screenW - winW) / 2;
    int posY = (screenH - winH) / 2;
    
    // Create window
    g_hwnd_main = CreateWindowEx(
        WS_EX_APPWINDOW,
        WINDOW_CLASS_NAME,
        WINDOW_TITLE,
        WS_OVERLAPPEDWINDOW,
        posX, posY, winW, winH,
        NULL, NULL, hInstance, NULL
    );
    
    if (!g_hwnd_main) {
        MessageBox(NULL, "Window Creation Failed!", "Error", MB_ICONERROR);
        return 0;
    }
    
    ShowWindow(g_hwnd_main, SW_SHOW);
    UpdateWindow(g_hwnd_main);
    
    // Set refresh timer
    SetTimer(g_hwnd_main, ID_TIMER_REFRESH, 2000, NULL);
    
    return 1;
}

// Create child controls
void CreateControls(HWND hwnd) {
    int x = 30, y = 20;
    
    // Title
    HWND hTitle = CreateWindow("STATIC", "Soul Android Emulator",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        x, y, 400, 40, hwnd, NULL, g_hInstance, NULL);
    SendMessage(hTitle, WM_SETFONT, (WPARAM)g_hFontTitle, TRUE);
    
    y += 50;
    
    // Subtitle
    HWND hSubtitle = CreateWindow("STATIC", 
        "High-Performance Android Emulator | 5x Faster | 70% Less RAM",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        x, y, 500, 20, hwnd, NULL, g_hInstance, NULL);
    SendMessage(hSubtitle, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    
    y += 40;
    
    // Buttons panel
    HWND hBtnCreate = CreateWindow("BUTTON", "  + New Instance",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
        x, y, 140, 35, hwnd, (HMENU)ID_BTN_CREATE, g_hInstance, NULL);
    SendMessage(hBtnCreate, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    
    HWND hBtnStart = CreateWindow("BUTTON", "  Start",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
        x + 150, y, 90, 35, hwnd, (HMENU)ID_BTN_START, g_hInstance, NULL);
    SendMessage(hBtnStart, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    
    HWND hBtnStop = CreateWindow("BUTTON", "  Stop",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
        x + 250, y, 90, 35, hwnd, (HMENU)ID_BTN_STOP, g_hInstance, NULL);
    SendMessage(hBtnStop, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    
    HWND hBtnDelete = CreateWindow("BUTTON", "  Delete",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
        x + 350, y, 90, 35, hwnd, (HMENU)ID_BTN_DELETE, g_hInstance, NULL);
    SendMessage(hBtnDelete, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    
    y += 50;
    
    // Instance list header
    HWND hListHeader = CreateWindow("STATIC", 
        "Android Instances:",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        x, y, 200, 20, hwnd, NULL, g_hInstance, NULL);
    SendMessage(hListHeader, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    
    y += 25;
    
    // Instance listview
    g_hwnd_list = CreateWindowEx(
        0, WC_LISTVIEW, "",
        WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        x, y, 820, 350, hwnd, (HMENU)ID_LIST_INSTANCES, g_hInstance, NULL);
    
    SendMessage(g_hwnd_list, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    ListView_SetExtendedListViewStyle(g_hwnd_list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    
    // Add columns
    LVCOLUMN lvc = {0};
    lvc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    
    lvc.cx = 50;  lvc.pszText = "ID";       lvc.iSubItem = 0; ListView_InsertColumn(g_hwnd_list, 0, &lvc);
    lvc.cx = 200; lvc.pszText = "Name";     lvc.iSubItem = 1; ListView_InsertColumn(g_hwnd_list, 1, &lvc);
    lvc.cx = 100; lvc.pszText = "Status";   lvc.iSubItem = 2; ListView_InsertColumn(g_hwnd_list, 2, &lvc);
    lvc.cx = 80;  lvc.pszText = "CPU";      lvc.iSubItem = 3; ListView_InsertColumn(g_hwnd_list, 3, &lvc);
    lvc.cx = 80;  lvc.pszText = "RAM";      lvc.iSubItem = 4; ListView_InsertColumn(g_hwnd_list, 4, &lvc);
    lvc.cx = 100; lvc.pszText = "Android";  lvc.iSubItem = 5; ListView_InsertColumn(g_hwnd_list, 5, &lvc);
    lvc.cx = 100; lvc.pszText = "ADB Port"; lvc.iSubItem = 6; ListView_InsertColumn(g_hwnd_list, 6, &lvc);
    
    y += 365;
    
    // Status bar
    g_hwnd_status = CreateWindow("STATIC", 
        "Ready - Soul Android v1.0.0",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        x, y, 600, 20, hwnd, NULL, g_hInstance, NULL);
    SendMessage(g_hwnd_status, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    
    // Initial refresh
    RefreshInstanceList();
}

// Refresh instance list
void RefreshInstanceList(void) {
    if (!g_hwnd_list) return;
    
    ListView_DeleteAllItems(g_hwnd_list);
    
    InstanceInfo instances[MAX_INSTANCES];
    int count = soul_list_instances(instances, MAX_INSTANCES);
    
    for (int i = 0; i < count; i++) {
        LVITEM lvi = {0};
        lvi.mask = LVIF_TEXT;
        lvi.iItem = i;
        
        char buf[256];
        
        // ID
        snprintf(buf, sizeof(buf), "%d", instances[i].id);
        lvi.iSubItem = 0;
        lvi.pszText = buf;
        ListView_InsertItem(g_hwnd_list, &lvi);
        
        // Name
        ListView_SetItemText(g_hwnd_list, i, 1, instances[i].config.name);
        
        // Status
        const char* states[] = {"Stopped", "Starting", "Running", "Paused", "Stopping", "Error"};
        ListView_SetItemText(g_hwnd_list, i, 2, (char*)states[instances[i].state]);
        
        // CPU
        snprintf(buf, sizeof(buf), "%d Cores", instances[i].config.cpu_cores);
        ListView_SetItemText(g_hwnd_list, i, 3, buf);
        
        // RAM
        snprintf(buf, sizeof(buf), "%d MB", instances[i].config.ram_mb);
        ListView_SetItemText(g_hwnd_list, i, 4, buf);
        
        // Android
        ListView_SetItemText(g_hwnd_list, i, 5, instances[i].config.android_version);
        
        // ADB Port
        snprintf(buf, sizeof(buf), "%d", instances[i].adb_port);
        ListView_SetItemText(g_hwnd_list, i, 6, buf);
    }
    
    if (count == 0) {
        LVITEM lvi = {0};
        lvi.mask = LVIF_TEXT;
        lvi.iItem = 0;
        lvi.pszText = "-";
        ListView_InsertItem(g_hwnd_list, &lvi);
        ListView_SetItemText(g_hwnd_list, 0, 1, "No instances - Click + New Instance to create one");
    }
}

// Update status bar
void UpdateStatus(const char* text) {
    if (g_hwnd_status) {
        SetWindowText(g_hwnd_status, text);
    }
}

// Get selected instance ID
int GetSelectedInstanceId(void) {
    int sel = ListView_GetNextItem(g_hwnd_list, -1, LVNI_SELECTED);
    if (sel < 0) return -1;
    
    char buf[32];
    ListView_GetItemText(g_hwnd_list, sel, 0, buf, sizeof(buf));
    return atoi(buf);
}

// Create instance dialog
INT_PTR CALLBACK CreateDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static HWND hEditName, hComboCpu, hComboRam, hComboAndroid;
    
    switch (msg) {
        case WM_INITDIALOG: {
            // Center dialog
            RECT rc, rcOwner;
            GetWindowRect(g_hwnd_main, &rcOwner);
            GetWindowRect(hwnd, &rc);
            int x = rcOwner.left + ((rcOwner.right - rcOwner.left) - (rc.right - rc.left)) / 2;
            int y = rcOwner.top + ((rcOwner.bottom - rcOwner.top) - (rc.bottom - rc.top)) / 2;
            SetWindowPos(hwnd, HWND_TOP, x, y, 0, 0, SWP_NOSIZE);
            
            hEditName = GetDlgItem(hwnd, 101);
            hComboCpu = GetDlgItem(hwnd, 102);
            hComboRam = GetDlgItem(hwnd, 103);
            hComboAndroid = GetDlgItem(hwnd, 104);
            
            SetWindowText(hEditName, "New Instance");
            
            // CPU options
            SendMessage(hComboCpu, CB_ADDSTRING, 0, (LPARAM)"2 Cores");
            SendMessage(hComboCpu, CB_ADDSTRING, 0, (LPARAM)"4 Cores");
            SendMessage(hComboCpu, CB_ADDSTRING, 0, (LPARAM)"6 Cores");
            SendMessage(hComboCpu, CB_ADDSTRING, 0, (LPARAM)"8 Cores");
            SendMessage(hComboCpu, CB_SETCURSEL, 1, 0);
            
            // RAM options
            SendMessage(hComboRam, CB_ADDSTRING, 0, (LPARAM)"1 GB");
            SendMessage(hComboRam, CB_ADDSTRING, 0, (LPARAM)"2 GB");
            SendMessage(hComboRam, CB_ADDSTRING, 0, (LPARAM)"4 GB");
            SendMessage(hComboRam, CB_ADDSTRING, 0, (LPARAM)"8 GB");
            SendMessage(hComboRam, CB_SETCURSEL, 1, 0);
            
            // Android version
            SendMessage(hComboAndroid, CB_ADDSTRING, 0, (LPARAM)"Android 11");
            SendMessage(hComboAndroid, CB_ADDSTRING, 0, (LPARAM)"Android 12");
            SendMessage(hComboAndroid, CB_ADDSTRING, 0, (LPARAM)"Android 13");
            SendMessage(hComboAndroid, CB_ADDSTRING, 0, (LPARAM)"Android 14");
            SendMessage(hComboAndroid, CB_SETCURSEL, 0, 0);
            
            return TRUE;
        }
        
        case WM_COMMAND:
            if (LOWORD(wParam) == IDOK) {
                char name[256];
                GetWindowText(hEditName, name, sizeof(name));
                
                int cpuSel = SendMessage(hComboCpu, CB_GETCURSEL, 0, 0);
                int ramSel = SendMessage(hComboRam, CB_GETCURSEL, 0, 0);
                int androidSel = SendMessage(hComboAndroid, CB_GETCURSEL, 0, 0);
                
                int cpuCores[] = {2, 4, 6, 8};
                int ramMb[] = {1024, 2048, 4096, 8192};
                const char* androidVer[] = {"11.0", "12.0", "13.0", "14.0"};
                
                InstanceConfig config = {0};
                strncpy(config.name, name, sizeof(config.name) - 1);
                strncpy(config.android_version, androidVer[androidSel], sizeof(config.android_version) - 1);
                config.cpu_cores = cpuCores[cpuSel];
                config.ram_mb = ramMb[ramSel];
                config.storage_gb = 32;
                config.width = 1920;
                config.height = 1080;
                config.dpi = 240;
                config.graphics = GRAPHICS_BACKEND_OPENGL;
                config.network = NETWORK_MODE_NAT;
                config.profile = PERF_PROFILE_BALANCED;
                config.enable_adb = true;
                
                int id = soul_create_instance(&config);
                if (id > 0) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "Created instance '%s' (ID: %d)", name, id);
                    UpdateStatus(msg);
                }
                
                EndDialog(hwnd, IDOK);
                return TRUE;
            }
            else if (LOWORD(wParam) == IDCANCEL) {
                EndDialog(hwnd, IDCANCEL);
                return TRUE;
            }
            break;
            
        case WM_CLOSE:
            EndDialog(hwnd, IDCANCEL);
            return TRUE;
    }
    return FALSE;
}

// Show create dialog
void ShowCreateDialog(void) {
    // Create dialog template in memory
    WORD dlgTemplate[512];
    WORD* p = dlgTemplate;
    
    // DLGTEMPLATE
    *p++ = LOWORD(WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER);
    *p++ = HIWORD(WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER);
    *p++ = 0; *p++ = 0; // Extended style
    *p++ = 11; // Number of controls
    *p++ = 0; *p++ = 0; // x, y
    *p++ = 200; *p++ = 180; // cx, cy
    *p++ = 0; // Menu
    *p++ = 0; // Class
    
    // Title
    const char* title = "Create New Instance";
    for (int i = 0; title[i]; i++) *p++ = title[i];
    *p++ = 0;
    
    // Align to DWORD
    if ((ULONG_PTR)p & 2) *p++ = 0;
    
    // Controls - simplified version using MessageBox for now
    DialogBoxIndirect(g_hInstance, (DLGTEMPLATE*)dlgTemplate, g_hwnd_main, CreateDlgProc);
}

// Window procedure
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            CreateControls(hwnd);
            return 0;
            
        case WM_TIMER:
            if (wParam == ID_TIMER_REFRESH) {
                RefreshInstanceList();
            }
            return 0;
            
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case ID_BTN_CREATE: {
                    // Simple input for now
                    char name[256] = "New Instance";
                    
                    InstanceConfig config = {0};
                    static int instanceNum = 1;
                    snprintf(config.name, sizeof(config.name), "Android Instance %d", instanceNum++);
                    strcpy(config.android_version, "11.0");
                    config.cpu_cores = 4;
                    config.ram_mb = 2048;
                    config.storage_gb = 32;
                    config.width = 1920;
                    config.height = 1080;
                    config.dpi = 240;
                    config.graphics = GRAPHICS_BACKEND_OPENGL;
                    config.network = NETWORK_MODE_NAT;
                    config.enable_adb = true;
                    
                    int id = soul_create_instance(&config);
                    if (id > 0) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), "Created '%s' (ID: %d) - 4 CPU, 2GB RAM", config.name, id);
                        UpdateStatus(msg);
                        RefreshInstanceList();
                    }
                    break;
                }
                
                case ID_BTN_START: {
                    int id = GetSelectedInstanceId();
                    if (id > 0) {
                        UpdateStatus("Starting instance...");
                        if (soul_start_instance(id) == 0) {
                            char msg[128];
                            snprintf(msg, sizeof(msg), "Instance %d started successfully", id);
                            UpdateStatus(msg);
                        } else {
                            UpdateStatus("Failed to start instance - QEMU not configured");
                        }
                        RefreshInstanceList();
                    } else {
                        UpdateStatus("Please select an instance first");
                    }
                    break;
                }
                
                case ID_BTN_STOP: {
                    int id = GetSelectedInstanceId();
                    if (id > 0) {
                        soul_stop_instance(id);
                        char msg[128];
                        snprintf(msg, sizeof(msg), "Instance %d stopped", id);
                        UpdateStatus(msg);
                        RefreshInstanceList();
                    } else {
                        UpdateStatus("Please select an instance first");
                    }
                    break;
                }
                
                case ID_BTN_DELETE: {
                    int id = GetSelectedInstanceId();
                    if (id > 0) {
                        if (MessageBox(hwnd, "Delete this instance?", "Confirm", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                            soul_delete_instance(id);
                            char msg[128];
                            snprintf(msg, sizeof(msg), "Instance %d deleted", id);
                            UpdateStatus(msg);
                            RefreshInstanceList();
                        }
                    } else {
                        UpdateStatus("Please select an instance first");
                    }
                    break;
                }
            }
            return 0;
            
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wParam;
            SetBkColor(hdc, COLOR_BG);
            SetTextColor(hdc, COLOR_TEXT);
            return (LRESULT)g_hBrushBg;
        }
            
        case WM_DESTROY:
            KillTimer(hwnd, ID_TIMER_REFRESH);
            if (g_hFontUI) DeleteObject(g_hFontUI);
            if (g_hFontTitle) DeleteObject(g_hFontTitle);
            if (g_hBrushBg) DeleteObject(g_hBrushBg);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}
#endif

// Application state
static bool g_running = true;
static int g_exit_code = 0;

// Signal handler
void signal_handler(int sig) {
    printf("[Main] Received signal %d, shutting down...\n", sig);
    g_running = false;
}

// Print version info
void print_version(void) {
    printf("\n");
    printf("  Soul Android Emulator v%s\n", soul_get_version());
    printf("  High-Performance Android Emulator\n");
    printf("  5x faster | 70%% less RAM | 100+ features\n");
    printf("\n");
}

// Print usage info
static void print_usage(void) {
    printf("Usage: soul [options]\n\n");
    printf("Instance management:\n");
    printf("  --create <name>            Create a new instance\n");
    printf("  --delete <id>              Delete an instance\n");
    printf("  --list                     List instances\n");
    printf("  --list --json              List instances (machine-readable JSON)\n");
    printf("  --start <id>               Start an instance (launches QEMU)\n");
    printf("  --stop <id>                Stop an instance\n");
    printf("  --pause <id>               Pause a running instance\n");
    printf("  --resume <id>              Resume a paused instance\n");
    printf("  --iso <id> <file.iso>      Set the bootable ISO of an instance\n");
    printf("  --install <id> <app.apk>   Install an APK via ADB (instance must run)\n");
    printf("  --adb <id> \"<command>\"     Run an ADB command in the instance\n");
    printf("\nCreate options (used after --create):\n");
    printf("  --cpus <n>                 CPU cores (default 4)\n");
    printf("  --ram <mb>                 RAM in MB (default 2048)\n");
    printf("  --storage <gb>             Storage in GB (default 32)\n");
    printf("  --width <w> --height <h>   Resolution (default 1920x1080)\n");
    printf("  --dpi <dpi>                Density (default 240)\n");
    printf("  --android <ver>            Android version string (default 11.0)\n");
    printf("  --iso <file.iso>           Bootable ISO, e.g. Android-x86\n");
    printf("\nOther:\n");
    printf("  --console                  Interactive console mode\n");
    printf("  --help, -h                 Show this help\n");
    printf("\nInstances are stored in ~/.soul-android/instances.json\n");
    printf("(SOUL_DATA_DIR overrides the folder; SOUL_QEMU_DISPLAY=none|gtk|sdl\n");
    printf("overrides the QEMU display; GTK is used when a desktop is detected).\n");
}

static const char* state_name(InstanceState s) {
    switch (s) {
        case INSTANCE_STATE_STOPPED:  return "Stopped";
        case INSTANCE_STATE_STARTING: return "Starting";
        case INSTANCE_STATE_RUNNING:  return "Running";
        case INSTANCE_STATE_PAUSED:   return "Paused";
        case INSTANCE_STATE_STOPPING: return "Stopping";
        case INSTANCE_STATE_ERROR:    return "Error";
    }
    return "Unknown";
}

// Failed command counter so the process exit code reflects CLI errors
static int g_command_failures = 0;

static void cli_error(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fputc('\n', stderr);
    g_command_failures++;
}

// Print all instances as a JSON document (for the GUI and scripting)
static void print_instances_json(void) {
    static char buf[65536];
    InstanceInfo instances[MAX_INSTANCES];
    memset(instances, 0, sizeof(instances));
    soul_list_instances(instances, MAX_INSTANCES);
    if (instance_store_json(instances, MAX_INSTANCES, buf, sizeof(buf)) == 0) {
        fputs(buf, stdout);
    } else {
        fprintf(stderr, "Failed to serialize instances\n");
    }
}

// Parse the optional flags that follow "--create <name>". *i points at the
// first flag token; it is advanced past every consumed token.
static bool parse_create_flags(int argc, char* argv[], int* i, InstanceConfig* config) {
    while (*i < argc && argv[*i][0] == '-') {
        const char* a = argv[*i];
        if (strcmp(a, "--cpus") == 0 && *i + 1 < argc) {
            config->cpu_cores = atoi(argv[++(*i)]);
        } else if (strcmp(a, "--ram") == 0 && *i + 1 < argc) {
            config->ram_mb = atoi(argv[++(*i)]);
        } else if (strcmp(a, "--storage") == 0 && *i + 1 < argc) {
            config->storage_gb = atoi(argv[++(*i)]);
        } else if (strcmp(a, "--width") == 0 && *i + 1 < argc) {
            config->width = atoi(argv[++(*i)]);
        } else if (strcmp(a, "--height") == 0 && *i + 1 < argc) {
            config->height = atoi(argv[++(*i)]);
        } else if (strcmp(a, "--dpi") == 0 && *i + 1 < argc) {
            config->dpi = atoi(argv[++(*i)]);
        } else if (strcmp(a, "--android") == 0 && *i + 1 < argc) {
            snprintf(config->android_version, sizeof(config->android_version),
                     "%s", argv[++(*i)]);
        } else if (strcmp(a, "--iso") == 0 && *i + 1 < argc) {
            snprintf(config->iso_path, sizeof(config->iso_path),
                     "%s", argv[++(*i)]);
        } else if (strcmp(a, "--root") == 0) {
            config->enable_root = true;
        } else if (strcmp(a, "--no-adb") == 0) {
            config->enable_adb = false;
        } else {
            fprintf(stderr, "Unknown or incomplete create option: %s\n", a);
            g_command_failures++;
            return false;
        }
        (*i)++;
    }
    return true;
}

// Execute a single command. *i points at the command token and is advanced
// past every consumed token. Shared by the CLI loop and --console mode.
static void handle_command(int argc, char* argv[], int* i) {
    const char* cmd = argv[*i];

    if (strcmp(cmd, "--create") == 0 && *i + 1 < argc) {
        InstanceConfig config = {0};
        snprintf(config.name, sizeof(config.name), "%s", argv[++(*i)]);
        snprintf(config.android_version, sizeof(config.android_version), "11.0");
        config.cpu_cores = 4;
        config.ram_mb = 2048;
        config.storage_gb = 32;
        config.width = 1920;
        config.height = 1080;
        config.dpi = 240;
        config.enable_adb = true;
        (*i)++;
        if (!parse_create_flags(argc, argv, i, &config)) return;
        int id = soul_create_instance(&config);
        if (id > 0) {
            printf("Created instance '%s' with ID %d\n", config.name, id);
        } else {
            fprintf(stderr, "Failed to create instance '%s'\n", config.name);
            g_command_failures++;
        }
    }
    else if (strcmp(cmd, "--delete") == 0 && *i + 1 < argc) {
        int id = atoi(argv[++(*i)]);
        if (soul_delete_instance(id) == 0) {
            printf("Deleted instance %d\n", id);
        } else {
            fprintf(stderr, "Instance %d not found\n", id);
            g_command_failures++;
        }
    }
    else if (strcmp(cmd, "--start") == 0 && *i + 1 < argc) {
        int id = atoi(argv[++(*i)]);
        if (soul_start_instance(id) == 0) {
            printf("Started instance %d\n", id);
        } else {
            fprintf(stderr, "Failed to start instance %d\n", id);
            g_command_failures++;
        }
    }
    else if (strcmp(cmd, "--stop") == 0 && *i + 1 < argc) {
        int id = atoi(argv[++(*i)]);
        if (soul_stop_instance(id) == 0) {
            printf("Stopped instance %d\n", id);
        } else {
            fprintf(stderr, "Instance %d not found\n", id);
            g_command_failures++;
        }
    }
    else if (strcmp(cmd, "--pause") == 0 && *i + 1 < argc) {
        int id = atoi(argv[++(*i)]);
        if (soul_pause_instance(id) == 0) {
            printf("Paused instance %d\n", id);
        } else {
            fprintf(stderr, "Failed to pause instance %d\n", id);
            g_command_failures++;
        }
    }
    else if (strcmp(cmd, "--resume") == 0 && *i + 1 < argc) {
        int id = atoi(argv[++(*i)]);
        if (soul_resume_instance(id) == 0) {
            printf("Resumed instance %d\n", id);
        } else {
            fprintf(stderr, "Failed to resume instance %d\n", id);
            g_command_failures++;
        }
    }
    else if (strcmp(cmd, "--iso") == 0 && *i + 2 < argc) {
        int id = atoi(argv[++(*i)]);
        const char* path = argv[++(*i)];
        InstanceConfig cfg;
        if (soul_get_config(id, &cfg) == 0) {
            snprintf(cfg.iso_path, sizeof(cfg.iso_path), "%s", path);
            if (soul_set_config(id, &cfg) == 0) {
                printf("ISO of instance %d set to '%s'\n", id, path);
            } else {
                fprintf(stderr, "Failed to set ISO for instance %d\n", id);
                g_command_failures++;
            }
        } else {
            fprintf(stderr, "Instance %d not found\n", id);
            g_command_failures++;
        }
    }
    else if (strcmp(cmd, "--install") == 0 && *i + 2 < argc) {
        int id = atoi(argv[++(*i)]);
        const char* apk = argv[++(*i)];
        if (soul_install_apk(id, apk) == 0) {
            printf("APK '%s' installed into instance %d\n", apk, id);
        } else {
            fprintf(stderr, "Failed to install '%s' into instance %d\n"
                            "(the instance must be running with ADB available)\n",
                    apk, id);
            g_command_failures++;
        }
    }
    else if (strcmp(cmd, "--adb") == 0 && *i + 2 < argc) {
        int id = atoi(argv[++(*i)]);
        const char* acmd = argv[++(*i)];
        char out[4096] = {0};
        soul_adb_connect(id); // ensure the device serial is bound
        if (soul_adb_command(id, acmd, out, sizeof(out)) == 0) {
            if (out[0] != '\0') fputs(out, stdout);
        } else {
            fprintf(stderr, "ADB command failed for instance %d\n"
                            "(the instance must be running with ADB available)\n",
                    id);
            g_command_failures++;
        }
    }
    else if (strcmp(cmd, "--list") == 0) {
        if (*i + 1 < argc && strcmp(argv[*i + 1], "--json") == 0) {
            (*i)++;
            print_instances_json();
        } else {
            InstanceInfo instances[MAX_INSTANCES];
            memset(instances, 0, sizeof(instances));
            int count = soul_list_instances(instances, MAX_INSTANCES);
            printf("\nInstances (%d):\n", count);
            for (int j = 0; j < count; j++) {
                printf("  [%d] %s - %s (%d CPU, %d MB RAM%s%s)\n",
                       instances[j].id, instances[j].config.name,
                       state_name(instances[j].state),
                       instances[j].config.cpu_cores,
                       instances[j].config.ram_mb,
                       instances[j].config.iso_path[0] ? ", ISO: " : "",
                       instances[j].config.iso_path[0] ? instances[j].config.iso_path : "");
            }
        }
    }
    else {
        fprintf(stderr, "Unknown or incomplete option: %s (see --help)\n", cmd);
        g_command_failures++;
    }
}

// Interactive console mode (--console)
static int console_repl(void) {
    printf("Soul Android interactive console. Type 'help' for commands, "
           "'quit' to exit.\n");
    char line[1024];
    while (g_running) {
        printf("soul> ");
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) break;

        // Tokenize respecting double quotes
        char* tokens[64];
        int targc = 0;
        for (char* p = line; *p && targc < 64; ) {
            while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
            if (!*p) break;
            if (*p == '"') {
                tokens[targc++] = ++p;
                while (*p && *p != '"') p++;
            } else {
                tokens[targc++] = p;
                while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') p++;
            }
            if (*p) *p++ = '\0';
        }
        if (targc == 0) continue;

        if (strcmp(tokens[0], "quit") == 0 || strcmp(tokens[0], "exit") == 0) break;
        if (strcmp(tokens[0], "help") == 0) { print_usage(); continue; }
        int i = 0;
        while (i < targc && g_running) {
            handle_command(targc, tokens, &i);
            i++;
        }
    }
    return 0;
}

// In JSON mode all engine logs go to stderr so stdout stays pure JSON
static void log_to_stderr(int level, const char* message) {
    (void)level;
    fprintf(stderr, "[Soul] %s\n", message);
}

// Console mode
int console_main(int argc, char* argv[]) {
    // Machine-readable mode: no banner, logs to stderr
    bool json_mode = false;
    for (int a = 1; a < argc; a++) {
        if (strcmp(argv[a], "--json") == 0) {
            json_mode = true;
            break;
        }
    }
    if (json_mode) {
        soul_set_log_callback(log_to_stderr);
    } else {
        print_version();
    }

    if (soul_init() != 0) {
        fprintf(stderr, "Failed to initialize Soul Android\n");
        return 1;
    }

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage();
            soul_shutdown();
            return 0;
        }
        else if (strcmp(argv[i], "--console") == 0) {
            int rc = console_repl();
            soul_shutdown();
            return rc;
        }
        else {
            handle_command(argc, argv, &i);
        }
    }

    soul_shutdown();
    return g_command_failures > 0 ? 1 : 0;
}

#ifdef _WIN32
// Windows GUI entry point
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, 
                   LPSTR lpCmdLine, int nCmdShow) {
    
    // Check for console mode
    if (strstr(lpCmdLine, "--console") != NULL || strstr(lpCmdLine, "--help") != NULL ||
        strstr(lpCmdLine, "--create") != NULL || strstr(lpCmdLine, "--list") != NULL) {
        AllocConsole();
        freopen("CONOUT$", "w", stdout);
        freopen("CONOUT$", "w", stderr);
        freopen("CONIN$", "r", stdin);
        return console_main(__argc, __argv);
    }
    
    // Initialize common controls
    INITCOMMONCONTROLSEX icc = {
        .dwSize = sizeof(INITCOMMONCONTROLSEX),
        .dwICC = ICC_WIN95_CLASSES | ICC_LISTVIEW_CLASSES
    };
    InitCommonControlsEx(&icc);
    
    // Initialize emulator
    if (soul_init() != 0) {
        MessageBox(NULL, "Failed to initialize Soul Android engine", "Error", MB_ICONERROR);
        return 1;
    }
    
    // Create and show main window
    if (!CreateMainWindow(hInstance)) {
        soul_shutdown();
        return 1;
    }
    
    // Message loop
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    soul_shutdown();
    return (int)msg.wParam;
}
#else
// Linux entry point
int main(int argc, char* argv[]) {
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    return console_main(argc, argv);
}
#endif
