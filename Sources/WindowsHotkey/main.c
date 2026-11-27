#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <lowlevelmonitorconfigurationapi.h>
#include <physicalmonitorenumerationapi.h>
#include <shellapi.h>
#include <strsafe.h>
#include <stdlib.h>
#include <wchar.h>

#define HOTKEY_LABEL L"Ctrl+Alt+;"

enum {
    hotkey_id = 1,
    tray_id = 1,
    tray_message = WM_APP + 1,
    menu_quit = 1,
    menu_disable_startup = 2,
    input_select = 0x60,
    hdmi_input = 5
};

static const WCHAR app_title[] = L"RV100mini 热键";
static const WCHAR run_key[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const WCHAR run_value[] = L"RV100miniHotkey";
static UINT taskbar_created;

typedef struct {
    HANDLE handle;
    DWORD error;
    BOOL ambiguous;
} DisplaySearch;

static BOOL is_rv100mini(HMONITOR monitor) {
    MONITORINFOEXW info = {.cbSize = sizeof(info)};
    if (!GetMonitorInfoW(monitor, (MONITORINFO *)&info)) {
        return FALSE;
    }

    const WCHAR interface_prefix[] = L"\\\\?\\DISPLAY#RVM2441#";
    const WCHAR device_prefix[] = L"MONITOR\\RVM2441\\";
    for (DWORD index = 0; ; ++index) {
        DISPLAY_DEVICEW device = {.cb = sizeof(device)};
        if (!EnumDisplayDevicesW(info.szDevice, index, &device, EDD_GET_DEVICE_INTERFACE_NAME)) {
            return FALSE;
        }
        if ((device.StateFlags & DISPLAY_DEVICE_ACTIVE) &&
            (_wcsnicmp(device.DeviceID, interface_prefix, ARRAYSIZE(interface_prefix) - 1) == 0 ||
             _wcsnicmp(device.DeviceID, device_prefix, ARRAYSIZE(device_prefix) - 1) == 0 ||
             _wcsicmp(device.DeviceString, L"RV100mini") == 0)) {
            return TRUE;
        }
    }
}

static BOOL CALLBACK find_display(HMONITOR monitor, HDC dc, LPRECT bounds, LPARAM context) {
    (void)dc;
    (void)bounds;
    DisplaySearch *search = (DisplaySearch *)context;
    BOOL device_matches = is_rv100mini(monitor);
    DWORD count = 0;
    if (!GetNumberOfPhysicalMonitorsFromHMONITOR(monitor, &count)) {
        if (device_matches) {
            search->error = GetLastError();
        }
        return TRUE;
    }
    if (count == 0) {
        return TRUE;
    }

    PHYSICAL_MONITOR *monitors = calloc(count, sizeof(*monitors));
    if (monitors == NULL) {
        search->error = ERROR_NOT_ENOUGH_MEMORY;
        return FALSE;
    }
    if (!GetPhysicalMonitorsFromHMONITOR(monitor, count, monitors)) {
        if (device_matches) {
            search->error = GetLastError();
        }
        free(monitors);
        return TRUE;
    }

    BOOL matched_in_group = FALSE;
    for (DWORD index = 0; index < count; ++index) {
        PHYSICAL_MONITOR *physical = &monitors[index];
        if ((count == 1 && device_matches) ||
            _wcsicmp(physical->szPhysicalMonitorDescription, L"RV100mini") == 0) {
            matched_in_group = TRUE;
            if (search->handle == NULL) {
                search->handle = physical->hPhysicalMonitor;
                continue;
            }
            search->ambiguous = TRUE;
        }
        DestroyPhysicalMonitor(physical->hPhysicalMonitor);
    }
    if (device_matches && count > 1 && !matched_in_group) {
        search->ambiguous = TRUE;
    }
    free(monitors);
    return TRUE;
}

static void show_error(HWND window, const WCHAR *message, DWORD error) {
    if (error == ERROR_SUCCESS) {
        MessageBoxW(window, message, app_title, MB_OK | MB_ICONERROR);
        return;
    }
    WCHAR detail[384];
    StringCchPrintfW(detail, ARRAYSIZE(detail), L"%ls\n\nWindows 错误 0x%08lX", message, error);
    MessageBoxW(window, detail, app_title, MB_OK | MB_ICONERROR);
}

static void switch_to_hdmi(HWND window) {
    DisplaySearch search = {0};
    BOOL enumerated = EnumDisplayMonitors(NULL, NULL, find_display, (LPARAM)&search);
    DWORD error = search.error;
    if (!enumerated && error == ERROR_SUCCESS) {
        error = GetLastError();
    }

    BOOL switched = FALSE;
    BOOL attempted = enumerated && !search.ambiguous && search.handle != NULL;
    if (attempted) {
        switched = SetVCPFeature(search.handle, input_select, hdmi_input);
        if (!switched) {
            error = GetLastError();
        }
    }
    if (search.handle != NULL) {
        DestroyPhysicalMonitor(search.handle);
    }
    if (switched) {
        return;
    }
    if (search.ambiguous) {
        show_error(window, L"无法唯一识别 RV100mini。若正在复制屏幕，请切到扩展模式后重试。", 0);
    } else if (attempted || error != ERROR_SUCCESS) {
        show_error(window, L"Windows 未能通过 USB-C 向 RV100mini 写入 HDMI 输入值。", error);
    } else {
        show_error(window, L"未找到 RV100mini。请让显示器显示 Windows 的 USB-C 画面后重试。", 0);
    }
}

static DWORD enable_startup(void) {
    WCHAR directory[MAX_PATH];
    DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", directory, ARRAYSIZE(directory));
    if (length == 0) {
        return GetLastError();
    }
    if (length >= ARRAYSIZE(directory) ||
        FAILED(StringCchCatW(directory, ARRAYSIZE(directory), L"\\RV100miniHotkey"))) {
        return ERROR_FILENAME_EXCED_RANGE;
    }
    if (!CreateDirectoryW(directory, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
        return GetLastError();
    }

    WCHAR current[MAX_PATH];
    WCHAR installed[MAX_PATH];
    WCHAR command[MAX_PATH];
    length = GetModuleFileNameW(NULL, current, ARRAYSIZE(current));
    if (length == 0) {
        return GetLastError();
    }
    if (length >= ARRAYSIZE(current) ||
        FAILED(StringCchPrintfW(installed, ARRAYSIZE(installed), L"%ls\\RV100miniHotkey.exe", directory)) ||
        FAILED(StringCchPrintfW(command, ARRAYSIZE(command), L"\"%ls\" --background", installed))) {
        return ERROR_FILENAME_EXCED_RANGE;
    }
    if (_wcsicmp(current, installed) != 0 && !CopyFileW(current, installed, FALSE)) {
        return GetLastError();
    }
    return RegSetKeyValueW(HKEY_CURRENT_USER, run_key, run_value, REG_SZ,
                           command, (DWORD)((wcslen(command) + 1) * sizeof(WCHAR)));
}

static NOTIFYICONDATAW tray_icon(HWND window) {
    NOTIFYICONDATAW icon = {.cbSize = sizeof(icon), .hWnd = window, .uID = tray_id};
    return icon;
}

static void add_tray_icon(HWND window, BOOL announce) {
    NOTIFYICONDATAW icon = tray_icon(window);
    icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    icon.uCallbackMessage = tray_message;
    icon.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    StringCchCopyW(icon.szTip, ARRAYSIZE(icon.szTip), L"RV100mini | " HOTKEY_LABEL L" 切回 Mac");
    if (announce) {
        icon.uFlags |= NIF_INFO;
        icon.dwInfoFlags = NIIF_INFO;
        StringCchCopyW(icon.szInfoTitle, ARRAYSIZE(icon.szInfoTitle), app_title);
        StringCchCopyW(icon.szInfo, ARRAYSIZE(icon.szInfo), HOTKEY_LABEL L" 已启用，下次登录时自动运行。");
    }
    Shell_NotifyIconW(NIM_ADD, &icon);
}

static void show_tray_menu(HWND window) {
    HMENU menu = CreatePopupMenu();
    if (menu == NULL) {
        return;
    }
    AppendMenuW(menu, MF_STRING, menu_quit, L"退出");
    AppendMenuW(menu, MF_STRING, menu_disable_startup, L"关闭登录自启并退出");
    POINT position = {0};
    GetCursorPos(&position);
    SetForegroundWindow(window);
    UINT selection = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                    position.x, position.y, 0, window, NULL);
    PostMessageW(window, WM_NULL, 0, 0);
    DestroyMenu(menu);
    if (selection == menu_disable_startup) {
        LSTATUS error = RegDeleteKeyValueW(HKEY_CURRENT_USER, run_key, run_value);
        if (error != ERROR_SUCCESS && error != ERROR_FILE_NOT_FOUND) {
            show_error(window, L"无法关闭登录自启。", error);
            return;
        }
    }
    if (selection == menu_quit || selection == menu_disable_startup) {
        DestroyWindow(window);
    }
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (taskbar_created != 0 && message == taskbar_created) {
        add_tray_icon(window, FALSE);
        return 0;
    }
    switch (message) {
        case WM_HOTKEY:
            if (wparam == hotkey_id) {
                switch_to_hdmi(window);
            }
            return 0;
        case tray_message:
            if (lparam == WM_RBUTTONUP) {
                show_tray_menu(window);
            }
            return 0;
        case WM_DESTROY: {
            NOTIFYICONDATAW icon = tray_icon(window);
            Shell_NotifyIconW(NIM_DELETE, &icon);
            UnregisterHotKey(window, hotkey_id);
            PostQuitMessage(0);
            return 0;
        }
        default:
            return DefWindowProcW(window, message, wparam, lparam);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR arguments, int show) {
    (void)previous;
    (void)show;
    BOOL background = wcscmp(arguments, L"--background") == 0;
    HANDLE mutex = CreateMutexW(NULL, FALSE, L"Local\\RV100miniHotkey");
    DWORD mutex_error = GetLastError();
    if (mutex == NULL) {
        show_error(NULL, L"无法启动 RV100mini 热键。", mutex_error);
        return 1;
    }
    if (mutex_error == ERROR_ALREADY_EXISTS) {
        CloseHandle(mutex);
        if (!background) {
            MessageBoxW(NULL, HOTKEY_LABEL L" 已启用。", app_title, MB_OK | MB_ICONINFORMATION);
        }
        return 0;
    }

    WNDCLASSW window_class = {
        .lpfnWndProc = window_proc,
        .hInstance = instance,
        .lpszClassName = L"RV100miniHotkeyWindow"
    };
    taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    HWND window = NULL;
    if (RegisterClassW(&window_class)) {
        window = CreateWindowExW(0, window_class.lpszClassName, app_title, WS_OVERLAPPED,
                                 0, 0, 0, 0, NULL, NULL, instance, NULL);
    }
    if (window == NULL) {
        show_error(NULL, L"无法启动 RV100mini 热键窗口。", GetLastError());
        CloseHandle(mutex);
        return 1;
    }
    if (!RegisterHotKey(window, hotkey_id, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_OEM_1)) {
        show_error(window, L"无法注册 " HOTKEY_LABEL L"。请检查其他应用是否占用了这个快捷键。", GetLastError());
        DestroyWindow(window);
        CloseHandle(mutex);
        return 1;
    }

    DWORD startup_error = background ? ERROR_SUCCESS : enable_startup();
    add_tray_icon(window, !background && startup_error == ERROR_SUCCESS);
    if (startup_error != ERROR_SUCCESS) {
        show_error(window, HOTKEY_LABEL L" 已启用，设置登录自启时出错。", startup_error);
    }

    MSG message;
    BOOL received;
    while ((received = GetMessageW(&message, NULL, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (received == -1) {
        show_error(window, L"RV100mini 热键的消息循环出错。", GetLastError());
        DestroyWindow(window);
    }
    CloseHandle(mutex);
    return received == -1 ? 1 : 0;
}
