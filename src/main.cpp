#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <windowsx.h>
#include <objbase.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <psapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "WebView2.h"
#include "resource.h"
#include "adblock.hpp"
#include "storage.hpp"
#include "pages.hpp"
#include "zapret.hpp"
#include "updater.hpp"
#include "hotkeys.hpp"
#include "icons.hpp"
#include "webview_com.hpp"

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

using namespace Vortex;

// Dynamic WebView2Loader.dll entrypoint
using CreateEnvFn = HRESULT(STDAPICALLTYPE*)(
    PCWSTR browserExecutableFolder,
    PCWSTR userDataFolder,
    ICoreWebView2EnvironmentOptions* environmentOptions,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* environmentCreatedHandler);

// Layout constants (ultra-slim minimalist chrome)
static constexpr int H_TABBAR = 36;
static constexpr int H_TOOLBAR = 40;
static constexpr int H_TOP = H_TABBAR + H_TOOLBAR;
static constexpr int W_SIDEBAR = 44;
static constexpr int W_NOTES = 280;
static constexpr int H_STATUS = 0;
static constexpr int WIN_W_DEF = 1280;
static constexpr int WIN_H_DEF = 760;

// Control IDs
static constexpr int IDC_OMNIBOX = 1001;
static constexpr int IDC_NOTES_EDIT = 1002;
static constexpr int TIMER_MEM_CHECK = 2001;
static constexpr int TIMER_NOTES_SAVE = 2002;
static constexpr int TIMER_STATUS_REFRESH = 2003;
static constexpr int TIMER_ZAPRET_POLL = 2004;
static constexpr int TIMER_TOOLTIP = 2005;
static constexpr UINT WM_APP_UPDATE_READY = WM_APP + 42;
static constexpr UINT WM_APP_NO_UPDATE = WM_APP + 43;
static constexpr UINT WM_APP_FAVICON_READY = WM_APP + 55;

// Theme colors (calm minimalist obsidian + subtle violet accent)
static const Gdiplus::Color COL_BG(255, 15, 15, 20);
static const Gdiplus::Color COL_BAR(255, 19, 19, 26);
static const Gdiplus::Color COL_BAR2(255, 19, 19, 26);
static const Gdiplus::Color COL_CARD(255, 255, 255, 255); // unused for flat ghost buttons
static const Gdiplus::Color COL_CARD_HOV(32, 255, 255, 255);
static const Gdiplus::Color COL_TAB_ACT(30, 139, 92, 246);
static const Gdiplus::Color COL_TAB_IDLE(0, 0, 0, 0);
static const Gdiplus::Color COL_BORDER(28, 255, 255, 255);
static Gdiplus::Color COL_ACCENT(255, 139, 92, 246);
static Gdiplus::Color COL_ACCENT2(255, 167, 139, 250);
static const Gdiplus::Color COL_GOOD(255, 52, 211, 153);
static const Gdiplus::Color COL_WARN(255, 251, 191, 36);
static const Gdiplus::Color COL_DANGER(255, 248, 113, 113);
static const Gdiplus::Color COL_TEXT(255, 236, 236, 241);
static const Gdiplus::Color COL_MUTED(255, 139, 139, 156);

struct UiButton {
    RECT rc{};
    int id = 0;
    int iconKind = 0;
    std::wstring label;
    std::wstring tipTitle;
    std::wstring tipDesc;
    bool active = false;
    bool danger = false;
    bool accent = false;
};

enum BtnId {
    BTN_MIN = 1,
    BTN_MAX,
    BTN_CLOSE,
    BTN_NEW_TAB,
    BTN_BACK,
    BTN_FWD,
    BTN_RELOAD,
    BTN_HOME,
    BTN_STAR,
    BTN_ADBLOCK,
    BTN_ZAPRET,
    BTN_SPLIT,
    BTN_SLEEP_INACTIVE,
    BTN_GAME_MODE,
    BTN_TOPMOST,
    BTN_SEARCH_ENGINE,
    BTN_SETTINGS,
    // Sidebar
    SB_YT,
    SB_VK,
    SB_RP,
    SB_TG,
    SB_GH,
    SB_TRANS,
    SB_NOTES,
    SB_BOOKMARKS,
    SB_HISTORY,
    // Sidebar dynamic shortcuts base
    BTN_SB_BASE = 500,
    // Tab dynamic base
    BTN_TAB_BASE = 1000,
    BTN_TAB_CLOSE_BASE = 2000,
};

struct Tab {
    int id = 0;
    std::wstring title = L"Новая вкладка";
    std::wstring url = L"vortex://home";
    std::wstring pendingUrl = L"vortex://home";
    bool ready = false;
    bool creating = false;
    bool sleeping = false;
    bool pinned = false;
    bool muted = false;
    bool incognito = false;
    bool canBack = false;
    bool canFwd = false;
    bool isInternal = true;
    bool navigating = false;
    UINT64 navigationId = 0;
    std::chrono::steady_clock::time_point lastActive = std::chrono::steady_clock::now();

    ICoreWebView2Controller* controller = nullptr;
    ICoreWebView2* webview = nullptr;

    void ReleaseWebView() {
        if (controller) controller->Close();
        SafeRelease(webview);
        SafeRelease(controller);
        ready = false;
        navigating = false;
        canBack = false;
        canFwd = false;
    }

    ~Tab() { ReleaseWebView(); }
};

// Global app state
static HINSTANCE g_hInst = nullptr;
static HWND g_hwnd = nullptr;
static HWND g_editOmni = nullptr;
static HWND g_editNotes = nullptr;
static HBRUSH g_brOmni = nullptr;
static HBRUSH g_brNotes = nullptr;
static HFONT g_fontOmni = nullptr;
static HFONT g_fontNotes = nullptr;
static ULONG_PTR g_gdiToken = 0;
static WNDPROC g_origOmniProc = nullptr;

static HMODULE g_wv2Dll = nullptr;
static CreateEnvFn g_createEnv = nullptr;
static ICoreWebView2Environment* g_env = nullptr;

static Storage g_storage;
static Settings g_settings;
static ZapretStatus g_zapret;
static std::vector<BookmarkItem> g_bookmarks;
static std::vector<HistoryItem> g_history;
static std::vector<SidebarItem> g_sidebar;
static std::vector<HotkeyBinding> g_hotkeys;
static std::vector<SessionTab> g_closedTabs;
static std::vector<DownloadItem> g_downloads;
static std::map<std::wstring, double> g_zoomMap;
static HWND g_hwndHotkeys = nullptr;
static HWND g_hwndSettings = nullptr;
static HWND g_hwndFind = nullptr;
static HWND g_editFind = nullptr;
static HWND g_hwndSuggest = nullptr;
static std::vector<std::wstring> g_suggestUrls;
static std::vector<std::wstring> g_suggestTitles;
static ICoreWebView2Controller* g_setCtrl = nullptr;
static ICoreWebView2* g_setWv = nullptr;
static bool g_setCreating = false;
static int g_hkCaptureIdx = -1;

static std::vector<std::unique_ptr<Tab>> g_tabs;
static int g_nextTabId = 1;
static int g_activeIdx = -1;
static int g_splitIdx = -1;
static bool g_splitMode = false;
static float g_splitRatio = 0.50f;
static bool g_dragSplit = false;
static int g_dragTabIdx = -1;
static int g_dragStartX = 0;
static bool g_dragMoved = false;
static bool g_notesOpen = false;
static bool g_gameMode = false;
static bool g_fullscreen = false;
static WINDOWPLACEMENT g_prevPlacement{};

static size_t g_blockedCount = 0;
static std::wstring g_statusText = L"Готов к работе • Быстрый режим WebView2";
static std::vector<UiButton> g_buttons;
static int g_hoverId = -1;
static int g_tipTargetId = -1;
static HWND g_hwndTip = nullptr;
static std::wstring g_tipTitle;
static std::wstring g_tipDesc;
static bool g_trackingMouse = false;
static bool g_notesDirty = false;
static bool g_internalOmniUpdate = false;

// Forward declarations
static void LayoutControls();
static void UpdateWebViewBounds();
static void RedrawChrome();
static void CreateTab(const std::wstring& url, bool switchTo = true, bool incognito = false);
static void CloseTab(int idx);
static void ActivateTab(int idx);
static void NavigateTab(Tab* tab, const std::wstring& rawUrl);
static void ToggleSplitMode();
static void ToggleNotesPanel();
static void ToggleAlwaysOnTop();
static void ToggleGameMode();
static void ToggleAdBlock();
static void ToggleZapretAuto();
static void SleepInactiveTabs();
static void BookmarkCurrentTab();
static void SaveSessionNow();
static void RestoreSessionOrHome();
static void ApplyAlpha();
static void ApplyMemoryTarget(Tab* tab, bool low);
static void RenderInternalPage(Tab* tab, const std::wstring& vortexUrl);
static void OpenSettingsWindow();
static void DrawPill(Gdiplus::Graphics& g, const RECT& rc, const Gdiplus::Color& fill, const Gdiplus::Color& border, float radius);

static bool ParseHexRgb(const std::wstring& hex, BYTE& r, BYTE& g, BYTE& b) {
    std::wstring h = hex;
    if (!h.empty() && h[0] == L'#') h.erase(0, 1);
    if (h.size() != 6) return false;
    unsigned int rv = 0, gv = 0, bv = 0;
    if (swscanf_s(h.c_str(), L"%02x%02x%02x", &rv, &gv, &bv) != 3) return false;
    r = static_cast<BYTE>(rv);
    g = static_cast<BYTE>(gv);
    b = static_cast<BYTE>(bv);
    return true;
}

static void ApplyThemeColors() {
    BYTE r = 139, g = 92, b = 246;
    if (ParseHexRgb(g_settings.accentHex, r, g, b)) {
        COL_ACCENT = Gdiplus::Color(255, r, g, b);
        COL_ACCENT2 = Gdiplus::Color(255,
            static_cast<BYTE>(std::min(255, r + 28)),
            static_cast<BYTE>(std::min(255, g + 28)),
            static_cast<BYTE>(std::min(255, b + 28)));
    }
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void PickBackgroundPhoto() {
    wchar_t fileBuf[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"Фото, GIF и видео (*.png;*.jpg;*.jpeg;*.webp;*.gif;*.bmp;*.mp4;*.webm;*.mov;*.m4v)\0*.png;*.jpg;*.jpeg;*.webp;*.gif;*.bmp;*.mp4;*.webm;*.mov;*.m4v\0Все файлы (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = L"Выберите фото, GIF или видео для фона Vortex Browser";
    if (!GetOpenFileNameW(&ofn)) return;

    std::wstring src(fileBuf);
    std::wstring ext = L".jpg";
    size_t dot = src.rfind(L'.');
    if (dot != std::wstring::npos) ext = src.substr(dot);
    std::wstring dst = g_storage.Dir() + L"\\custom_bg" + ext;
    if (CopyFileW(src.c_str(), dst.c_str(), FALSE)) {
        g_settings.bgImagePath = dst;
        g_storage.SaveSettings(g_settings);
    }
}

static void ApplySettingsPreset(const std::wstring& presetId) {
    g_settings.presetName = presetId;
    if (presetId == L"speed") {
        g_settings.adBlockEnabled = true;
        g_settings.memorySaverEnabled = true;
        g_settings.sleepAfterMinutes = 2;
        g_settings.alphaPercent = 100;
        g_gameMode = true;
    } else if (presetId == L"quality") {
        g_settings.adBlockEnabled = true;
        g_settings.memorySaverEnabled = false;
        g_settings.sleepAfterMinutes = 30;
        g_settings.alphaPercent = 100;
        g_gameMode = false;
    } else if (presetId == L"gaming") {
        g_settings.adBlockEnabled = true;
        g_settings.memorySaverEnabled = true;
        g_settings.sleepAfterMinutes = 1;
        g_settings.alphaPercent = 95;
        g_gameMode = true;
    } else {
        g_settings.presetName = L"balanced";
        g_settings.adBlockEnabled = true;
        g_settings.memorySaverEnabled = true;
        g_settings.sleepAfterMinutes = 5;
        g_settings.alphaPercent = 100;
        g_gameMode = false;
    }
    for (const auto& t : g_tabs) ApplyMemoryTarget(t.get(), g_gameMode);
    if (g_gameMode) SleepInactiveTabs();
    ApplyAlpha();
    g_storage.SaveSettings(g_settings);
    RedrawChrome();
}

static void ApplySettingCommand(const std::wstring& url) {
    size_t q = url.find(L'?');
    if (q == std::wstring::npos) return;
    std::wstring query = url.substr(q + 1);
    size_t eq = query.find(L'=');
    if (eq == std::wstring::npos) return;
    std::wstring k = query.substr(0, eq);
    std::wstring v = query.substr(eq + 1);

    if (k == L"preset") {
        ApplySettingsPreset(v);
        return;
    } else if (k == L"adblock") {
        g_settings.adBlockEnabled = (v == L"1");
    } else if (k == L"search") {
        g_settings.useYandexSearch = (v == L"yandex");
    } else if (k == L"memsaver") {
        g_settings.memorySaverEnabled = (v == L"1");
    } else if (k == L"sleep") {
        int m = _wtoi(v.c_str());
        if (m >= 1 && m <= 60) g_settings.sleepAfterMinutes = m;
    } else if (k == L"gamemode") {
        g_gameMode = (v == L"1");
        for (const auto& t : g_tabs) ApplyMemoryTarget(t.get(), g_gameMode);
        if (g_gameMode) SleepInactiveTabs();
    } else if (k == L"alpha") {
        int a = _wtoi(v.c_str());
        if (a >= 0 && a <= 100) {
            g_settings.alphaPercent = a;
            ApplyAlpha();
        }
    } else if (k == L"accent" && v.size() == 6) {
        g_settings.accentHex = L"#" + v;
        ApplyThemeColors();
    } else if (k == L"bg" && v.size() == 6) {
        g_settings.bgHex = L"#" + v;
    } else if (k == L"topmost") {
        g_settings.alwaysOnTop = (v == L"1");
        SetWindowPos(g_hwnd, g_settings.alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                     0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    } else if (k == L"restore") {
        g_settings.restoreSession = (v == L"1");
    }
    g_storage.SaveSettings(g_settings);
    RedrawChrome();
}
static void RecordHistory(const std::wstring& title, const std::wstring& url);
static void RefreshOmniFromActive();
static void ShowStatus(const std::wstring& text);
static size_t GetProcessRamMb();
static void RunSelfTestAndExit(int& outCode);

static Tab* ActiveTab() {
    if (g_activeIdx < 0 || g_activeIdx >= static_cast<int>(g_tabs.size())) return nullptr;
    return g_tabs[static_cast<size_t>(g_activeIdx)].get();
}

static Tab* SplitTab() {
    if (!g_splitMode || g_splitIdx < 0 || g_splitIdx >= static_cast<int>(g_tabs.size()) || g_splitIdx == g_activeIdx) {
        return nullptr;
    }
    return g_tabs[static_cast<size_t>(g_splitIdx)].get();
}

static size_t CountSleepingTabs() {
    size_t n = 0;
    for (const auto& t : g_tabs) if (t->sleeping) ++n;
    return n;
}

static size_t GetProcessRamMb() {
    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return pmc.WorkingSetSize / (1024 * 1024);
    }
    return 0;
}

static void ShowStatus(const std::wstring& text) {
    g_statusText = text;
    RedrawChrome();
}

static bool IsBookmarked(const std::wstring& url) {
    if (url.empty() || url.rfind(L"vortex://", 0) == 0) return false;
    for (const auto& b : g_bookmarks) {
        if (b.url == url) return true;
    }
    return false;
}

static void UpdateWindowTitle() {
    Tab* t = ActiveTab();
    std::wstring wt = t ? (t->title + L" — Vortex Browser") : L"Vortex Browser";
    SetWindowTextW(g_hwnd, wt.c_str());
}

static void RefreshOmniFromActive() {
    Tab* t = ActiveTab();
    if (!t || !g_editOmni) return;
    g_internalOmniUpdate = true;
    SetWindowTextW(g_editOmni, t->url.c_str());
    g_internalOmniUpdate = false;
    UpdateWindowTitle();
    RedrawChrome();
}

static void RecordHistory(const std::wstring& title, const std::wstring& url) {
    if (url.empty() || url.rfind(L"vortex://", 0) == 0 || url.rfind(L"about:", 0) == 0) return;
    if (!g_history.empty() && g_history.front().url == url) {
        if (!title.empty()) g_history.front().title = title;
        g_storage.SaveHistory(g_history);
        return;
    }
    HistoryItem item{title.empty() ? url : title, url, NowTimeStr()};
    g_history.insert(g_history.begin(), std::move(item));
    if (g_history.size() > 500) g_history.resize(500);
    g_storage.SaveHistory(g_history);
}

static void SaveSessionNow() {
    if (g_tabs.empty()) return;
    SessionData sd;
    sd.activeIndex = 0;
    for (const auto& t : g_tabs) {
        if (t->incognito) continue;
        if (t.get() == ActiveTab()) sd.activeIndex = static_cast<int>(sd.tabs.size());
        std::wstring u = t->url.empty() ? t->pendingUrl : t->url;
        if (u.empty() || u == L"about:blank" || u.rfind(L"data:", 0) == 0) u = L"vortex://home";
        sd.tabs.push_back({t->title.empty() ? u : t->title, u});
    }
    g_storage.SaveSession(sd);
}

static void RestoreSessionOrHome() {
    if (!g_settings.restoreSession) {
        CreateTab(L"vortex://home", true);
        return;
    }
    SessionData sd = g_storage.LoadSession();
    if (sd.tabs.empty()) {
        CreateTab(L"vortex://home", true);
        return;
    }
    // Restore tabs lazily: only active tab loads WebView2 right away!
    for (size_t i = 0; i < sd.tabs.size(); ++i) {
        auto tab = std::make_unique<Tab>();
        tab->id = g_nextTabId++;
        tab->title = sd.tabs[i].title;
        tab->url = sd.tabs[i].url;
        tab->pendingUrl = sd.tabs[i].url;
        tab->isInternal = (tab->url.rfind(L"vortex://", 0) == 0);
        tab->sleeping = static_cast<int>(i) != sd.activeIndex;
        g_tabs.push_back(std::move(tab));
    }
    ActivateTab(sd.activeIndex);
}

static void ApplyMemoryTarget(Tab* tab, bool low) {
    if (!tab || !tab->webview) return;
    ICoreWebView2_19* wv19 = nullptr;
    if (SUCCEEDED(tab->webview->QueryInterface(__uuidof(ICoreWebView2_19), reinterpret_cast<void**>(&wv19))) && wv19) {
        wv19->put_MemoryUsageTargetLevel(low ? COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_LOW
                                             : COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_NORMAL);
        wv19->Release();
    }
}

static void SuspendTab(Tab* tab) {
    if (!tab || !tab->webview || tab->sleeping || tab->isInternal) return;
    if (tab == ActiveTab() || tab == SplitTab()) return;
    ApplyMemoryTarget(tab, true);
    if (tab->controller) tab->controller->put_IsVisible(FALSE);
    ICoreWebView2_3* wv3 = nullptr;
    if (SUCCEEDED(tab->webview->QueryInterface(__uuidof(ICoreWebView2_3), reinterpret_cast<void**>(&wv3))) && wv3) {
        Tab* raw = tab;
        int targetId = tab->id;
        auto* handler = new CompletedHandler<ICoreWebView2TrySuspendCompletedHandler, BOOL>(
            [raw, targetId](HRESULT hr, BOOL ok) -> HRESULT {
                if (SUCCEEDED(hr) && ok) {
                    for (const auto& t : g_tabs) {
                        if (t->id == targetId && t.get() == raw) {
                            t->sleeping = true;
                            break;
                        }
                    }
                    RedrawChrome();
                }
                return S_OK;
            });
        wv3->TrySuspend(handler);
        handler->Release();
        wv3->Release();
    }
}

static void ResumeTab(Tab* tab) {
    if (!tab) return;
    tab->lastActive = std::chrono::steady_clock::now();
    if (!tab->webview) return;
    if (tab->sleeping) {
        ICoreWebView2_3* wv3 = nullptr;
        if (SUCCEEDED(tab->webview->QueryInterface(__uuidof(ICoreWebView2_3), reinterpret_cast<void**>(&wv3))) && wv3) {
            wv3->Resume();
            wv3->Release();
        }
        tab->sleeping = false;
    }
    ApplyMemoryTarget(tab, g_gameMode);
}

static bool CanUnloadBackgroundTab(const Tab& tab) {
    if (!tab.ready || !tab.webview || tab.navigating ||
        &tab == ActiveTab() || &tab == SplitTab() || tab.pinned || tab.incognito) return false;
    if (!tab.isInternal && tab.url.rfind(L"https://", 0) != 0 &&
        tab.url.rfind(L"http://", 0) != 0) return false;

    ICoreWebView2_8* audio = nullptr;
    if (FAILED(tab.webview->QueryInterface(__uuidof(ICoreWebView2_8), reinterpret_cast<void**>(&audio))))
        return false;
    BOOL playing = FALSE;
    HRESULT hr = audio->get_IsDocumentPlayingAudio(&playing);
    audio->Release();
    return SUCCEEDED(hr) && !playing;
}

static void ReclaimBackgroundMemory() {
    // Keep download operations attached to their original WebViews.
    if (std::any_of(g_downloads.begin(), g_downloads.end(),
                    [](const DownloadItem& item) { return item.state == 0; })) return;

    Tab* newest = nullptr;
    std::vector<Tab*> candidates;
    for (const auto& tab : g_tabs) {
        if (!CanUnloadBackgroundTab(*tab)) continue;
        candidates.push_back(tab.get());
        if (!newest || tab->lastActive > newest->lastActive) newest = tab.get();
    }

    auto now = std::chrono::steady_clock::now();
    auto timeout = std::chrono::minutes(g_settings.sleepAfterMinutes);
    bool released = false;
    for (auto* tab : candidates) {
        // Keep one recently used background tab for fast back-and-forth switching.
        if (tab == newest && now - tab->lastActive < timeout) {
            ApplyMemoryTarget(tab, true);
            continue;
        }
        tab->pendingUrl = tab->url;
        tab->ReleaseWebView();
        tab->sleeping = true;
        released = true;
    }
    if (released) RedrawChrome();
}

static void SleepInactiveTabs() {
    size_t count = 0;
    for (const auto& t : g_tabs) {
        if (t.get() == ActiveTab() || t.get() == SplitTab()) continue;
        if (!t->sleeping && !t->isInternal) {
            SuspendTab(t.get());
            ++count;
        }
    }
    ShowStatus(count > 0 ? (L"Переводим в сон неактивных вкладок: " + std::to_wstring(count))
                         : L"Нет фоновых вкладок для усыпления");
}

static std::wstring UrlDecodeStr(const std::wstring& enc) {
    std::string utf8;
    for (size_t i = 0; i < enc.size(); ++i) {
        if (enc[i] == L'+') utf8.push_back(' ');
        else if (enc[i] == L'%' && i + 2 < enc.size()) {
            unsigned int val = 0;
            swscanf_s(enc.substr(i + 1, 2).c_str(), L"%02x", &val);
            utf8.push_back(static_cast<char>(val));
            i += 2;
        } else {
            utf8.push_back(static_cast<char>(enc[i]));
        }
    }
    return Utf8ToWide(utf8);
}

static std::wstring GetQueryParam(const std::wstring& query, const std::wstring& key) {
    std::wstring needle = key + L"=";
    size_t pos = 0;
    while (pos < query.size()) {
        size_t amp = query.find(L'&', pos);
        std::wstring pair = (amp == std::wstring::npos) ? query.substr(pos) : query.substr(pos, amp - pos);
        if (pair.rfind(needle, 0) == 0) {
            return UrlDecodeStr(pair.substr(needle.size()));
        }
        if (amp == std::wstring::npos) break;
        pos = amp + 1;
    }
    return L"";
}

static void RestoreClosedTab() {
    if (g_closedTabs.empty()) return;
    SessionTab st = std::move(g_closedTabs.back());
    g_closedTabs.pop_back();
    CreateTab(st.url, true);
}

static void ApplyTabMute(Tab* tab, bool muted) {
    if (!tab) return;
    tab->muted = muted;
    if (!tab->webview) return;
    ICoreWebView2_8* wv8 = nullptr;
    if (SUCCEEDED(tab->webview->QueryInterface(__uuidof(ICoreWebView2_8), reinterpret_cast<void**>(&wv8))) && wv8) {
        wv8->put_IsMuted(muted ? TRUE : FALSE);
        wv8->Release();
    }
}

static void ShowTabContextMenu(int tabIdx, POINT screenPt) {
    if (tabIdx < 0 || tabIdx >= static_cast<int>(g_tabs.size())) return;
    Tab* tab = g_tabs[static_cast<size_t>(tabIdx)].get();
    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;

    enum MenuCmd {
        M_NEW = 1, M_INCOGNITO, M_RELOAD, M_RELOAD_ALL, M_DUP, M_PIN, M_MUTE,
        M_CLOSE, M_CLOSE_OTHERS, M_CLOSE_LEFT, M_CLOSE_RIGHT, M_RESTORE, M_SETTINGS
    };

    bool hasLeft = false, hasRight = false, hasOthers = false;
    for (int i = 0; i < static_cast<int>(g_tabs.size()); ++i) {
        if (i == tabIdx || g_tabs[static_cast<size_t>(i)]->pinned) continue;
        hasOthers = true;
        if (i < tabIdx) hasLeft = true;
        if (i > tabIdx) hasRight = true;
    }

    AppendMenuW(hMenu, MF_STRING, M_NEW, L"Новая вкладка\tCtrl+T");
    AppendMenuW(hMenu, MF_STRING, M_INCOGNITO, L"Приватная вкладка (Инкогнито)\tCtrl+Shift+N");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, M_RELOAD, L"Обновить\tCtrl+R");
    AppendMenuW(hMenu, MF_STRING, M_RELOAD_ALL, L"Обновить все открытые вкладки");
    AppendMenuW(hMenu, MF_STRING, M_DUP, L"Дублировать");
    AppendMenuW(hMenu, MF_STRING, M_PIN, tab->pinned ? L"Открепить вкладку" : L"Закрепить вкладку");
    AppendMenuW(hMenu, MF_STRING, M_MUTE, tab->muted ? L"Включить звук на вкладке" : L"Отключить звук на вкладке");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, M_CLOSE, L"Закрыть вкладку\tCtrl+W");
    AppendMenuW(hMenu, MF_STRING | (hasOthers ? 0 : MF_GRAYED), M_CLOSE_OTHERS, L"Закрыть другие вкладки");
    AppendMenuW(hMenu, MF_STRING | (hasLeft ? 0 : MF_GRAYED), M_CLOSE_LEFT, L"Закрыть вкладки слева");
    AppendMenuW(hMenu, MF_STRING | (hasRight ? 0 : MF_GRAYED), M_CLOSE_RIGHT, L"Закрыть вкладки справа");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING | (g_closedTabs.empty() ? MF_GRAYED : 0), M_RESTORE, L"Восстановить вкладку\tCtrl+Shift+T");
    AppendMenuW(hMenu, MF_STRING, M_SETTINGS, L"Настройки");

    int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screenPt.x, screenPt.y, 0, g_hwnd, nullptr);
    DestroyMenu(hMenu);

    switch (cmd) {
        case M_NEW: CreateTab(L"vortex://home", true, false); break;
        case M_INCOGNITO: CreateTab(L"vortex://home", true, true); break;
        case M_RELOAD:
            if (tab->isInternal) RenderInternalPage(tab, tab->url);
            else if (tab->webview) tab->webview->Reload();
            break;
        case M_RELOAD_ALL:
            for (const auto& t : g_tabs) {
                if (t->ready && t->webview) {
                    if (t->isInternal) RenderInternalPage(t.get(), t->url);
                    else t->webview->Reload();
                }
            }
            break;
        case M_DUP: CreateTab(tab->url, true); break;
        case M_PIN: {
            tab->pinned = !tab->pinned;
            if (tab->pinned) {
                Tab* active = ActiveTab();
                Tab* split = SplitTab();
                auto ptr = std::move(g_tabs[static_cast<size_t>(tabIdx)]);
                g_tabs.erase(g_tabs.begin() + tabIdx);
                size_t ins = 0;
                while (ins < g_tabs.size() && g_tabs[ins]->pinned) ++ins;
                g_tabs.insert(g_tabs.begin() + static_cast<ptrdiff_t>(ins), std::move(ptr));
                for (size_t i = 0; i < g_tabs.size(); ++i) {
                    if (g_tabs[i].get() == active) g_activeIdx = static_cast<int>(i);
                    if (g_tabs[i].get() == split) g_splitIdx = static_cast<int>(i);
                }
            }
            SaveSessionNow();
            RedrawChrome();
            break;
        }
        case M_MUTE: ApplyTabMute(tab, !tab->muted); RedrawChrome(); break;
        case M_CLOSE: CloseTab(tabIdx); break;
        case M_CLOSE_OTHERS: {
            int keepId = tab->id;
            for (int i = static_cast<int>(g_tabs.size()) - 1; i >= 0; --i) {
                if (g_tabs[static_cast<size_t>(i)]->id != keepId && !g_tabs[static_cast<size_t>(i)]->pinned) {
                    CloseTab(i);
                }
            }
            break;
        }
        case M_CLOSE_LEFT: {
            for (int i = tabIdx - 1; i >= 0; --i) {
                if (!g_tabs[static_cast<size_t>(i)]->pinned) CloseTab(i);
            }
            break;
        }
        case M_CLOSE_RIGHT: {
            for (int i = static_cast<int>(g_tabs.size()) - 1; i > tabIdx; --i) {
                if (!g_tabs[static_cast<size_t>(i)]->pinned) CloseTab(i);
            }
            break;
        }
        case M_RESTORE: RestoreClosedTab(); break;
        case M_SETTINGS: OpenSettingsWindow(); break;
        default: break;
    }
}

static void EnableDarkMenus() {
    if (HMODULE uxt = LoadLibraryW(L"uxtheme.dll")) {
        using SetPreferredAppModeFn = int(WINAPI*)(int);
        using FlushMenuThemesFn = void(WINAPI*)();
        auto pSetMode = reinterpret_cast<SetPreferredAppModeFn>(reinterpret_cast<void*>(GetProcAddress(uxt, MAKEINTRESOURCEA(135))));
        auto pFlush = reinterpret_cast<FlushMenuThemesFn>(reinterpret_cast<void*>(GetProcAddress(uxt, MAKEINTRESOURCEA(136))));
        if (pSetMode) pSetMode(2); // ForceDark
        if (pFlush) pFlush();
    }
}

static void ApplyTabZoom(Tab* tab) {
    if (!tab || !tab->controller || tab->isInternal) return;
    std::wstring host = SanitizeHostFile(ExtractHostW(ToLowerAsciiW(tab->url)));
    if (host.empty()) return;
    auto it = g_zoomMap.find(host);
    double z = (it != g_zoomMap.end()) ? it->second : 1.0;
    tab->controller->put_ZoomFactor(z);
}

static void ChangeActiveZoom(double delta, bool reset) {
    Tab* t = ActiveTab();
    if (!t || !t->controller || t->isInternal) return;
    std::wstring host = SanitizeHostFile(ExtractHostW(ToLowerAsciiW(t->url)));
    if (host.empty()) return;
    double cur = 1.0;
    auto it = g_zoomMap.find(host);
    if (it != g_zoomMap.end()) cur = it->second;
    double next = reset ? 1.0 : std::clamp(cur + delta, 0.25, 3.0);
    if (std::abs(next - 1.0) < 0.01) g_zoomMap.erase(host);
    else g_zoomMap[host] = next;
    g_storage.SaveZoomMap(g_zoomMap);
    t->controller->put_ZoomFactor(next);
}

static void PickZapretFolder() {
    BROWSEINFOW bi{};
    bi.hwndOwner = g_hwnd;
    bi.lpszTitle = L"Укажите папку с zapret-discord-youtube (где находятся файлы .bat)";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return;
    wchar_t path[MAX_PATH] = {};
    if (SHGetPathFromIDListW(pidl, path) && path[0]) {
        g_settings.zapretPath = path;
        g_zapret.dir = path;
        g_zapret.found = true;
        g_storage.SaveSettings(g_settings);
        RedrawChrome();
    }
    CoTaskMemFree(pidl);
}

static void ExportSettingsBundleDialog() {
    wchar_t fileBuf[MAX_PATH] = L"vortex_config.vtx";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"Профиль Vortex (*.vtx)\0*.vtx\0Все файлы (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"vtx";
    ofn.Flags = OFN_OVERWRITEPROMPT;
    ofn.lpstrTitle = L"Экспорт настроек Vortex Browser";
    if (!GetSaveFileNameW(&ofn)) return;
    if (g_storage.ExportBundle(fileBuf)) {
        MessageBoxW(g_hwnd, L"Профиль успешно сохранён!\n(настройки, панель сайтов, закладки, бинды и масштаб)", L"Vortex Browser", MB_ICONINFORMATION);
    } else {
        MessageBoxW(g_hwnd, L"Не удалось сохранить файл профиля.", L"Vortex Browser", MB_ICONERROR);
    }
}

static void ImportSettingsBundleDialog() {
    wchar_t fileBuf[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"Профиль Vortex (*.vtx)\0*.vtx\0Все файлы (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = L"Импорт настроек Vortex Browser";
    if (!GetOpenFileNameW(&ofn)) return;
    if (g_storage.ImportBundle(fileBuf)) {
        g_settings = g_storage.LoadSettings();
        g_sidebar = g_storage.LoadSidebar();
        g_bookmarks = g_storage.LoadBookmarks();
        g_hotkeys = LoadHotkeys(g_storage.Dir());
        g_zoomMap = g_storage.LoadZoomMap();
        ApplyThemeColors();
        ApplyAlpha();
        RedrawChrome();
        MessageBoxW(g_hwnd, L"Профиль успешно восстановлен!", L"Vortex Browser", MB_ICONINFORMATION);
    } else {
        MessageBoxW(g_hwnd, L"Файл повреждён или не является профилем Vortex (.vtx).", L"Vortex Browser", MB_ICONERROR);
    }
}

static void TriggerManualUpdateCheck() {
    HWND hMain = g_hwnd;
    std::thread([hMain]() {
        UpdateInfo info = CheckForUpdate();
        if (!IsWindow(hMain)) return;
        if (info.available) {
            PostMessageW(hMain, WM_APP_UPDATE_READY, 0, reinterpret_cast<LPARAM>(new UpdateInfo(std::move(info))));
        } else {
            PostMessageW(hMain, WM_APP_NO_UPDATE, 0, 0);
        }
    }).detach();
}

static void RunFindInPage(const std::wstring& query, bool backward) {
    Tab* t = ActiveTab();
    if (!t || !t->webview || query.empty()) return;
    std::wstring esc;
    for (wchar_t c : query) {
        if (c == L'\\' || c == L'\'') esc.push_back(L'\\');
        if (c != L'\r' && c != L'\n') esc.push_back(c);
    }
    std::wstring js = L"window.find('" + esc + L"',false," + (backward ? L"true" : L"false") + L",true,false,false,false);";
    t->webview->ExecuteScript(js.c_str(), nullptr);
}

static WNDPROC g_origFindProc = nullptr;
static LRESULT CALLBACK FindEditSubProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_KEYDOWN && wp == VK_RETURN) {
        wchar_t buf[256] = {};
        GetWindowTextW(hwnd, buf, 256);
        bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        RunFindInPage(buf, shift);
        return 0;
    }
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
        if (g_hwndFind) ShowWindow(g_hwndFind, SW_HIDE);
        return 0;
    }
    if (msg == WM_CHAR && (wp == VK_RETURN || wp == VK_ESCAPE)) return 0;
    return CallWindowProcW(g_origFindProc, hwnd, msg, wp, lp);
}

static LRESULT CALLBACK FindWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        Gdiplus::Graphics g(hdc);
        Gdiplus::SolidBrush bg(Gdiplus::Color(255, 24, 24, 34));
        g.FillRectangle(&bg, 0, 0, rc.right, rc.bottom);
        Gdiplus::Pen border(Gdiplus::Color(110, 139, 92, 246), 1.0f);
        g.DrawRectangle(&border, 0, 0, rc.right - 1, rc.bottom - 1);
        Gdiplus::Font f(L"Segoe UI", 9.0f, Gdiplus::FontStyleBold);
        Gdiplus::SolidBrush br(COL_TEXT);
        Gdiplus::StringFormat sf;
        sf.SetAlignment(Gdiplus::StringAlignmentCenter);
        sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        g.DrawString(L"↑", -1, &f, Gdiplus::RectF(214, 4, 26, 28), &sf, &br);
        g.DrawString(L"↓", -1, &f, Gdiplus::RectF(242, 4, 26, 28), &sf, &br);
        g.DrawString(L"×", -1, &f, Gdiplus::RectF(270, 4, 26, 28), &sf, &br);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_CTLCOLOREDIT) {
        HDC hdc = reinterpret_cast<HDC>(wp);
        SetTextColor(hdc, RGB(236, 236, 241));
        SetBkColor(hdc, RGB(34, 34, 46));
        return reinterpret_cast<LRESULT>(g_brOmni);
    }
    if (msg == WM_LBUTTONDOWN) {
        int x = GET_X_LPARAM(lp);
        wchar_t buf[256] = {};
        if (g_editFind) GetWindowTextW(g_editFind, buf, 256);
        if (x >= 214 && x < 242) RunFindInPage(buf, true);
        else if (x >= 242 && x < 270) RunFindInPage(buf, false);
        else if (x >= 270) ShowWindow(hwnd, SW_HIDE);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void ToggleFindBar() {
    if (!g_hwndFind) {
        static bool reg = false;
        if (!reg) {
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = FindWndProc;
            wc.hInstance = g_hInst;
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            wc.lpszClassName = L"VortexFindWndClass";
            RegisterClassExW(&wc);
            reg = true;
        }
        g_hwndFind = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"VortexFindWndClass", L"",
                                     WS_POPUP, 0, 0, 304, 36, g_hwnd, nullptr, g_hInst, nullptr);
        if (g_hwndFind) {
            DWORD c = DWMWCP_ROUND;
            DwmSetWindowAttribute(g_hwndFind, DWMWA_WINDOW_CORNER_PREFERENCE, &c, sizeof(c));
            g_editFind = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                         10, 7, 198, 22, g_hwndFind, nullptr, g_hInst, nullptr);
            SendMessageW(g_editFind, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontOmni), TRUE);
            g_origFindProc = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(g_editFind, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(FindEditSubProc)));
        }
    }
    if (!g_hwndFind) return;
    if (IsWindowVisible(g_hwndFind)) {
        ShowWindow(g_hwndFind, SW_HIDE);
    } else {
        RECT wr{};
        GetWindowRect(g_hwnd, &wr);
        int fx = wr.right - 324;
        int fy = wr.top + H_TOP + 10;
        SetWindowPos(g_hwndFind, HWND_TOPMOST, fx, fy, 304, 36, SWP_SHOWWINDOW);
        if (g_editFind) {
            SetFocus(g_editFind);
            SendMessageW(g_editFind, EM_SETSEL, 0, -1);
        }
    }
}

static void HideSuggestions() {
    if (g_hwndSuggest && IsWindowVisible(g_hwndSuggest)) ShowWindow(g_hwndSuggest, SW_HIDE);
}

static LRESULT CALLBACK SuggestWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        Gdiplus::Graphics g(hdc);
        Gdiplus::SolidBrush bg(Gdiplus::Color(255, 22, 22, 32));
        g.FillRectangle(&bg, 0, 0, rc.right, rc.bottom);
        Gdiplus::Pen border(Gdiplus::Color(90, 139, 92, 246), 1.0f);
        g.DrawRectangle(&border, 0, 0, rc.right - 1, rc.bottom - 1);
        Gdiplus::Font fT(L"Segoe UI", 9.0f, Gdiplus::FontStyleBold);
        Gdiplus::Font fU(L"Segoe UI", 8.0f, Gdiplus::FontStyleRegular);
        Gdiplus::SolidBrush brT(COL_TEXT);
        Gdiplus::SolidBrush brM(COL_MUTED);
        Gdiplus::StringFormat sf;
        sf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        sf.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        for (size_t i = 0; i < g_suggestUrls.size(); ++i) {
            float y = static_cast<float>(i * 34 + 4);
            g.DrawString(g_suggestTitles[i].c_str(), -1, &fT, Gdiplus::RectF(12, y, static_cast<float>(rc.right - 24), 16), &sf, &brT);
            g.DrawString(g_suggestUrls[i].c_str(), -1, &fU, Gdiplus::RectF(12, y + 15, static_cast<float>(rc.right - 24), 14), &sf, &brM);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_LBUTTONDOWN) {
        int idx = GET_Y_LPARAM(lp) / 34;
        if (idx >= 0 && idx < static_cast<int>(g_suggestUrls.size())) {
            std::wstring url = g_suggestUrls[static_cast<size_t>(idx)];
            HideSuggestions();
            NavigateTab(ActiveTab(), url);
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void UpdateSuggestions() {
    if (!g_editOmni || g_internalOmniUpdate) return;
    wchar_t buf[512] = {};
    GetWindowTextW(g_editOmni, buf, 512);
    std::wstring q = ToLowerAsciiW(buf);
    if (q.size() < 2 || q.rfind(L"vortex://", 0) == 0) {
        HideSuggestions();
        return;
    }
    g_suggestUrls.clear();
    g_suggestTitles.clear();
    auto pushUnique = [&](const std::wstring& title, const std::wstring& url) {
        if (g_suggestUrls.size() >= 6) return;
        for (const auto& u : g_suggestUrls) if (u == url) return;
        g_suggestTitles.push_back(title.empty() ? url : title);
        g_suggestUrls.push_back(url);
    };
    for (const auto& b : g_bookmarks) {
        if (ToLowerAsciiW(b.title).find(q) != std::wstring::npos || ToLowerAsciiW(b.url).find(q) != std::wstring::npos)
            pushUnique(L"★ " + b.title, b.url);
    }
    for (const auto& h : g_history) {
        if (ToLowerAsciiW(h.title).find(q) != std::wstring::npos || ToLowerAsciiW(h.url).find(q) != std::wstring::npos)
            pushUnique(h.title, h.url);
    }
    if (g_suggestUrls.empty()) {
        HideSuggestions();
        return;
    }
    if (!g_hwndSuggest) {
        static bool reg = false;
        if (!reg) {
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = SuggestWndProc;
            wc.hInstance = g_hInst;
            wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
            wc.lpszClassName = L"VortexSuggestWndClass";
            RegisterClassExW(&wc);
            reg = true;
        }
        g_hwndSuggest = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
                                        L"VortexSuggestWndClass", L"", WS_POPUP, 0, 0, 400, 100,
                                        g_hwnd, nullptr, g_hInst, nullptr);
    }
    if (g_hwndSuggest) {
        RECT oe{};
        GetWindowRect(g_editOmni, &oe);
        int sh = static_cast<int>(g_suggestUrls.size()) * 34 + 6;
        SetWindowPos(g_hwndSuggest, HWND_TOPMOST, oe.left - 12, oe.bottom + 8, (oe.right - oe.left) + 24, sh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(g_hwndSuggest, nullptr, FALSE);
    }
}

static void OpenHotkeysWindow();
static void OpenSettingsWindow();
static void RenderSettingsWindowPage(const std::wstring& vortexUrl);

static void HandleInternalNavigation(Tab* tab, const std::wstring& u, bool isSettingsWin) {
    auto refresh = [&]() {
        if (isSettingsWin) RenderSettingsWindowPage(L"vortex://settings");
        else if (tab) RenderInternalPage(tab, L"vortex://settings");
    };
    if (u.rfind(L"vortex://set?", 0) == 0) {
        ApplySettingCommand(u);
        refresh();
    } else if (u == L"vortex://pickbg") {
        PickBackgroundPhoto();
        refresh();
    } else if (u == L"vortex://hotkeys") {
        OpenHotkeysWindow();
    } else if (u == L"vortex://export") {
        ExportSettingsBundleDialog();
    } else if (u == L"vortex://import") {
        ImportSettingsBundleDialog();
        refresh();
    } else if (u == L"vortex://checkupdate") {
        TriggerManualUpdateCheck();
    } else if (u == L"vortex://incognito") {
        CreateTab(L"vortex://home", true, true);
    } else if (u == L"vortex://clearbg") {
        g_settings.bgImagePath.clear();
        g_storage.SaveSettings(g_settings);
        refresh();
    } else if (u == L"vortex://sidebar" || u == L"vortex://zapret" || u == L"vortex://downloads") {
        if (isSettingsWin) RenderSettingsWindowPage(u);
        else if (tab) RenderInternalPage(tab, u);
    } else if (u.rfind(L"vortex://dlopen?", 0) == 0) {
        int idx = _wtoi(GetQueryParam(u.substr(16), L"i").c_str());
        if (idx >= 0 && idx < static_cast<int>(g_downloads.size())) {
            std::wstring p = g_downloads[static_cast<size_t>(idx)].filePath;
            size_t sl = p.find_last_of(L"\\/");
            std::wstring dir = (sl != std::wstring::npos) ? p.substr(0, sl) : p;
            ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOW);
        }
    } else if (u.rfind(L"vortex://sb", 0) == 0) {
        if (u.rfind(L"vortex://sbadd?", 0) == 0) {
            std::wstring q = u.substr(15);
            std::wstring lb = GetQueryParam(q, L"label");
            std::wstring tt = GetQueryParam(q, L"title");
            std::wstring ur = GetQueryParam(q, L"url");
            if (!tt.empty() && !ur.empty()) {
                if (lb.empty()) lb = tt.substr(0, std::min<size_t>(2, tt.size()));
                g_sidebar.push_back({lb, tt, ResolveOmniboxInput(ur, g_settings.useYandexSearch)});
                g_storage.SaveSidebar(g_sidebar);
                RedrawChrome();
            }
        } else if (u.rfind(L"vortex://sbdel?", 0) == 0) {
            int idx = _wtoi(GetQueryParam(u.substr(15), L"i").c_str());
            if (idx >= 0 && idx < static_cast<int>(g_sidebar.size())) {
                g_sidebar.erase(g_sidebar.begin() + idx);
                g_storage.SaveSidebar(g_sidebar);
                RedrawChrome();
            }
        } else if (u.rfind(L"vortex://sbup?", 0) == 0) {
            int idx = _wtoi(GetQueryParam(u.substr(14), L"i").c_str());
            if (idx > 0 && idx < static_cast<int>(g_sidebar.size())) {
                std::swap(g_sidebar[static_cast<size_t>(idx)], g_sidebar[static_cast<size_t>(idx - 1)]);
                g_storage.SaveSidebar(g_sidebar);
                RedrawChrome();
            }
        } else if (u.rfind(L"vortex://sbdown?", 0) == 0) {
            int idx = _wtoi(GetQueryParam(u.substr(16), L"i").c_str());
            if (idx >= 0 && idx + 1 < static_cast<int>(g_sidebar.size())) {
                std::swap(g_sidebar[static_cast<size_t>(idx)], g_sidebar[static_cast<size_t>(idx + 1)]);
                g_storage.SaveSidebar(g_sidebar);
                RedrawChrome();
            }
        } else if (u == L"vortex://sbreset") {
            g_sidebar = DefaultSidebarItems();
            g_storage.SaveSidebar(g_sidebar);
            RedrawChrome();
        }
        if (isSettingsWin) RenderSettingsWindowPage(L"vortex://sidebar");
        else if (tab) RenderInternalPage(tab, L"vortex://sidebar");
    } else if (u.rfind(L"vortex://zapret?", 0) == 0) {
        std::wstring q = u.substr(16);
        if (q == L"action=pickdir") {
            PickZapretFolder();
        } else if (q == L"action=auto") {
            if (!g_zapret.found) { g_zapret.dir = FindZapretDir(g_settings.zapretPath); g_zapret.found = !g_zapret.dir.empty(); }
            if (g_zapret.found && LaunchZapretAutoPick(g_storage.Dir(), g_zapret.dir, g_settings.zapretPreset)) {
                g_zapret.checking = true;
                g_zapret.summary = L"Подбор лучшего пресета (YT + Discord)...";
            }
        } else if (q == L"action=stop") {
            StopZapretElevated(g_storage.Dir());
            g_zapret.running = false;
            g_zapret.checking = false;
            g_zapret.summary = L"Остановлен";
        } else if (q.rfind(L"preset=", 0) == 0) {
            std::wstring pname = UrlDecodeStr(q.substr(7));
            if (!g_zapret.found) { g_zapret.dir = FindZapretDir(g_settings.zapretPath); g_zapret.found = !g_zapret.dir.empty(); }
            if (g_zapret.found && LaunchZapretPreset(g_storage.Dir(), g_zapret.dir, pname)) {
                g_settings.zapretPreset = pname;
                g_storage.SaveSettings(g_settings);
                g_zapret.activePreset = pname;
                g_zapret.checking = true;
                g_zapret.summary = L"Запускаем " + pname + L"...";
            }
        }
        RedrawChrome();
        if (isSettingsWin) RenderSettingsWindowPage(L"vortex://zapret");
        else if (tab) RenderInternalPage(tab, L"vortex://zapret");
    } else {
        if (isSettingsWin) RenderSettingsWindowPage(u);
        else if (tab) RenderInternalPage(tab, u);
    }
}

static void RenderSettingsWindowPage(const std::wstring& vortexUrl) {
    if (!g_setWv) return;
    std::wstring html;
    std::wstring slug = L"settings";
    if (vortexUrl == L"vortex://sidebar") {
        slug = L"sidebar";
        html = BuildSidebarPageHtml(g_sidebar, &g_settings);
    } else if (vortexUrl == L"vortex://zapret") {
        slug = L"zapret";
        ParseZapretResult(g_storage.Dir(), g_zapret);
        html = BuildZapretPageHtml(g_zapret, ListZapretPresets(g_zapret.dir), &g_settings);
    } else if (vortexUrl == L"vortex://downloads") {
        slug = L"downloads";
        html = BuildDownloadsPageHtml(g_downloads, &g_settings);
    } else {
        html = BuildSettingsPageHtml(g_settings, g_blockedCount, g_gameMode);
    }
    std::wstring rtDir = g_storage.Dir() + L"\\runtime";
    CreateDirectoryW(rtDir.c_str(), nullptr);
    std::wstring htmlPath = rtDir + L"\\win_" + slug + L".html";
    if (WriteUtf8File(htmlPath, html)) {
        g_setWv->Navigate(FilePathToUrl(htmlPath).c_str());
    } else {
        g_setWv->NavigateToString(html.c_str());
    }
}

static LRESULT CALLBACK SettingsWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_SIZE && g_setCtrl) {
        RECT rc{};
        GetClientRect(hwnd, &rc);
        g_setCtrl->put_Bounds(rc);
        return 0;
    }
    if (msg == WM_CLOSE) {
        DestroyWindow(hwnd);
        return 0;
    }
    if (msg == WM_DESTROY) {
        if (g_setCtrl) g_setCtrl->Close();
        SafeRelease(g_setWv);
        SafeRelease(g_setCtrl);
        g_setCreating = false;
        g_hwndSettings = nullptr;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void OpenSettingsWindow() {
    if (g_hwndSettings && IsWindow(g_hwndSettings)) {
        ShowWindow(g_hwndSettings, SW_SHOW);
        SetForegroundWindow(g_hwndSettings);
        RenderSettingsWindowPage(L"vortex://settings");
        return;
    }
    if (!g_env || g_setCreating) return;
    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = SettingsWndProc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
        wc.lpszClassName = L"VortexSettingsWndClass";
        RegisterClassExW(&wc);
        reg = true;
    }
    RECT pr{};
    GetWindowRect(g_hwnd, &pr);
    int w = 980, h = 680;
    int x = pr.left + ((pr.right - pr.left) - w) / 2;
    int y = pr.top + ((pr.bottom - pr.top) - h) / 2;
    g_hwndSettings = CreateWindowExW(
        0, L"VortexSettingsWndClass", L"Настройки — Vortex Browser",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        x, y, w, h, g_hwnd, nullptr, g_hInst, nullptr);
    if (!g_hwndSettings) return;
    BOOL dark = TRUE;
    DwmSetWindowAttribute(g_hwndSettings, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    DWORD corner = DWMWCP_ROUND;
    DwmSetWindowAttribute(g_hwndSettings, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    ShowWindow(g_hwndSettings, SW_SHOW);
    UpdateWindow(g_hwndSettings);

    g_setCreating = true;
    auto* handler = new CompletedHandler<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
                                         ICoreWebView2Controller*>(
        [](HRESULT hr, ICoreWebView2Controller* ctrl) -> HRESULT {
            g_setCreating = false;
            if (FAILED(hr) || !ctrl || !g_hwndSettings) {
                if (ctrl) ctrl->Close();
                return S_OK;
            }
            ctrl->AddRef();
            g_setCtrl = ctrl;
            ctrl->get_CoreWebView2(&g_setWv);
            ICoreWebView2Controller2* c2 = nullptr;
            if (SUCCEEDED(ctrl->QueryInterface(__uuidof(ICoreWebView2Controller2), reinterpret_cast<void**>(&c2))) && c2) {
                COREWEBVIEW2_COLOR bg{255, 15, 15, 20};
                c2->put_DefaultBackgroundColor(bg);
                c2->Release();
            }
            RECT rc{};
            GetClientRect(g_hwndSettings, &rc);
            g_setCtrl->put_Bounds(rc);
            g_setCtrl->put_IsVisible(TRUE);
            EventRegistrationToken tok{};
            auto* ns = new EventHandler2<ICoreWebView2NavigationStartingEventHandler,
                                         ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs*>(
                [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                    LPWSTR uri = nullptr;
                    if (args && SUCCEEDED(args->get_Uri(&uri)) && uri) {
                        std::wstring u(uri);
                        CoTaskMemFree(uri);
                        if (u.rfind(L"vortex://", 0) == 0) {
                            args->put_Cancel(TRUE);
                            HandleInternalNavigation(nullptr, u, true);
                        }
                    }
                    return S_OK;
                });
            g_setWv->add_NavigationStarting(ns, &tok);
            ns->Release();
            RenderSettingsWindowPage(L"vortex://settings");
            return S_OK;
        });
    g_env->CreateCoreWebView2Controller(g_hwndSettings, handler);
    handler->Release();
}

static LRESULT CALLBACK HotkeysWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    constexpr int ROW_Y0 = 52;
    constexpr int ROW_H = 32;
    constexpr int WIN_W = 520;
    constexpr int WIN_H = 52 + 13 * 32 + 54;

    if (msg == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        int w = rc.right - rc.left, h = rc.bottom - rc.top;
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
        HBITMAP old = static_cast<HBITMAP>(SelectObject(mem, bmp));
        {
            Gdiplus::Graphics g(mem);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
            Gdiplus::SolidBrush bg(COL_BG);
            g.FillRectangle(&bg, 0, 0, w, h);

            Gdiplus::Font fTitle(L"Segoe UI", 12.0f, Gdiplus::FontStyleBold);
            Gdiplus::Font fRow(L"Segoe UI", 9.2f, Gdiplus::FontStyleRegular);
            Gdiplus::Font fBold(L"Segoe UI", 8.6f, Gdiplus::FontStyleBold);
            Gdiplus::SolidBrush brT(COL_TEXT);
            Gdiplus::SolidBrush brM(COL_MUTED);
            Gdiplus::StringFormat sfC;
            sfC.SetAlignment(Gdiplus::StringAlignmentCenter);
            sfC.SetLineAlignment(Gdiplus::StringAlignmentCenter);

            g.DrawString(L"Бинды (горячие клавиши)", -1, &fTitle, Gdiplus::PointF(16.0f, 14.0f), &brT);
            g.DrawString(L"Нажмите «Назначить», затем любую комбинацию (Esc — отмена)", -1,
                         &fRow, Gdiplus::PointF(16.0f, 34.0f), &brM);

            for (int i = 0; i < static_cast<int>(g_hotkeys.size()); ++i) {
                int y = ROW_Y0 + i * ROW_H + 6;
                const auto& hb = g_hotkeys[static_cast<size_t>(i)];
                bool cap = (i == g_hkCaptureIdx);

                RECT rowRc{14, y, w - 14, y + ROW_H - 4};
                DrawPill(g, rowRc, cap ? Gdiplus::Color(48, COL_ACCENT.GetR(), COL_ACCENT.GetG(), COL_ACCENT.GetB()) : Gdiplus::Color(16, 255, 255, 255),
                         cap ? COL_ACCENT : Gdiplus::Color(18, 255, 255, 255), 7.0f);

                g.DrawString(hb.label.c_str(), -1, &fRow, Gdiplus::PointF(24.0f, static_cast<float>(y + 5)), &brT);

                std::wstring keyTxt = cap ? L"Нажмите клавиши…" : FormatHotkey(hb);
                RECT keyRc{226, y + 3, 384, y + ROW_H - 7};
                DrawPill(g, keyRc, cap ? Gdiplus::Color(90, COL_ACCENT.GetR(), COL_ACCENT.GetG(), COL_ACCENT.GetB()) : Gdiplus::Color(30, 255, 255, 255),
                         cap ? COL_ACCENT2 : Gdiplus::Color(28, 255, 255, 255), 5.0f);
                g.DrawString(keyTxt.c_str(), -1, &fBold,
                             Gdiplus::RectF(static_cast<float>(keyRc.left), static_cast<float>(keyRc.top),
                                            static_cast<float>(keyRc.right - keyRc.left), static_cast<float>(keyRc.bottom - keyRc.top)),
                             &sfC, &brT);

                RECT bindRc{392, y + 3, 472, y + ROW_H - 7};
                DrawPill(g, bindRc, Gdiplus::Color(40, COL_ACCENT.GetR(), COL_ACCENT.GetG(), COL_ACCENT.GetB()), COL_ACCENT, 5.0f);
                g.DrawString(L"Назначить", -1, &fBold,
                             Gdiplus::RectF(static_cast<float>(bindRc.left), static_cast<float>(bindRc.top),
                                            static_cast<float>(bindRc.right - bindRc.left), static_cast<float>(bindRc.bottom - bindRc.top)),
                             &sfC, &brT);

                RECT clrRc{478, y + 3, w - 20, y + ROW_H - 7};
                DrawPill(g, clrRc, Gdiplus::Color(24, 255, 255, 255), Gdiplus::Color(28, 255, 255, 255), 5.0f);
                DrawVectorIcon(g, 3, clrRc, COL_MUTED, false);
            }

            int by = h - 42;
            RECT resetRc{14, by, 150, by + 30};
            DrawPill(g, resetRc, Gdiplus::Color(22, 255, 255, 255), Gdiplus::Color(35, 255, 255, 255), 7.0f);
            g.DrawString(L"По умолчанию", -1, &fBold,
                         Gdiplus::RectF(static_cast<float>(resetRc.left), static_cast<float>(resetRc.top),
                                        static_cast<float>(resetRc.right - resetRc.left), static_cast<float>(resetRc.bottom - resetRc.top)),
                         &sfC, &brT);

            RECT closeRc{w - 110, by, w - 14, by + 30};
            DrawPill(g, closeRc, COL_ACCENT, COL_ACCENT2, 7.0f);
            g.DrawString(L"Закрыть", -1, &fBold,
                         Gdiplus::RectF(static_cast<float>(closeRc.left), static_cast<float>(closeRc.top),
                                        static_cast<float>(closeRc.right - closeRc.left), static_cast<float>(closeRc.bottom - closeRc.top)),
                         &sfC, &brT);
        }
        BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_LBUTTONDOWN) {
        int x = GET_X_LPARAM(lp);
        int y = GET_Y_LPARAM(lp);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        int w = rc.right - rc.left, h = rc.bottom - rc.top;
        int by = h - 42;
        if (y >= by && y <= by + 30) {
            if (x >= 14 && x <= 150) {
                g_hotkeys = DefaultHotkeys();
                SaveHotkeys(g_storage.Dir(), g_hotkeys);
                g_hkCaptureIdx = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (x >= w - 110 && x <= w - 14) {
                g_hkCaptureIdx = -1;
                DestroyWindow(hwnd);
                return 0;
            }
        }
        for (int i = 0; i < static_cast<int>(g_hotkeys.size()); ++i) {
            int ry = ROW_Y0 + i * ROW_H + 6;
            if (y >= ry + 3 && y <= ry + ROW_H - 7) {
                if (x >= 392 && x <= 472) {
                    g_hkCaptureIdx = (g_hkCaptureIdx == i) ? -1 : i;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (x >= 478 && x <= w - 20) {
                    g_hotkeys[static_cast<size_t>(i)].vk = 0;
                    g_hotkeys[static_cast<size_t>(i)].ctrl = false;
                    g_hotkeys[static_cast<size_t>(i)].shift = false;
                    g_hotkeys[static_cast<size_t>(i)].alt = false;
                    SaveHotkeys(g_storage.Dir(), g_hotkeys);
                    g_hkCaptureIdx = -1;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
            }
        }
        return 0;
    }
    if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && g_hkCaptureIdx >= 0 && g_hkCaptureIdx < static_cast<int>(g_hotkeys.size())) {
        UINT vk = static_cast<UINT>(wp);
        if (vk == VK_CONTROL || vk == VK_SHIFT || vk == VK_MENU || vk == VK_LCONTROL || vk == VK_RCONTROL ||
            vk == VK_LSHIFT || vk == VK_RSHIFT || vk == VK_LMENU || vk == VK_RMENU || vk == VK_LWIN || vk == VK_RWIN) {
            return 0; // wait for main key
        }
        if (vk == VK_ESCAPE) {
            g_hkCaptureIdx = -1;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        auto& hb = g_hotkeys[static_cast<size_t>(g_hkCaptureIdx)];
        hb.ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        hb.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        hb.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
        hb.vk = vk;
        SaveHotkeys(g_storage.Dir(), g_hotkeys);
        g_hkCaptureIdx = -1;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    if (msg == WM_CLOSE) {
        g_hkCaptureIdx = -1;
        DestroyWindow(hwnd);
        return 0;
    }
    if (msg == WM_DESTROY) {
        g_hwndHotkeys = nullptr;
        g_hkCaptureIdx = -1;
        return 0;
    }
    (void)WIN_W;
    (void)WIN_H;
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void OpenHotkeysWindow() {
    if (g_hwndHotkeys && IsWindow(g_hwndHotkeys)) {
        SetForegroundWindow(g_hwndHotkeys);
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = HotkeysWndProc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"VortexHotkeysWndClass";
        RegisterClassExW(&wc);
        registered = true;
    }
    RECT pr{};
    GetWindowRect(g_hwnd, &pr);
    int w = 532, h = 560;
    int x = pr.left + ((pr.right - pr.left) - w) / 2;
    int y = pr.top + ((pr.bottom - pr.top) - h) / 2;
    g_hwndHotkeys = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        L"VortexHotkeysWndClass", L"Бинды — Vortex Browser",
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, w, h, g_hwnd, nullptr, g_hInst, nullptr);
    if (g_hwndHotkeys) {
        BOOL dark = TRUE;
        DwmSetWindowAttribute(g_hwndHotkeys, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        DWORD corner = DWMWCP_ROUND;
        DwmSetWindowAttribute(g_hwndHotkeys, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
        ShowWindow(g_hwndHotkeys, SW_SHOW);
        SetForegroundWindow(g_hwndHotkeys);
    }
}

static void ShowSidebarContextMenu(POINT screenPt) {
    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;
    AppendMenuW(hMenu, MF_STRING, 1, L"Настроить панель сайтов...");
    int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screenPt.x, screenPt.y, 0, g_hwnd, nullptr);
    DestroyMenu(hMenu);
    if (cmd == 1) {
        CreateTab(L"vortex://sidebar", true);
    }
}

static void RenderInternalPage(Tab* tab, const std::wstring& vortexUrl) {
    if (!tab || !tab->webview) return;
    tab->isInternal = true;
    tab->url = vortexUrl;
    tab->pendingUrl = vortexUrl;
    std::wstring html;
    if (vortexUrl == L"vortex://bookmarks") {
        tab->title = L"Закладки";
        html = BuildBookmarksPageHtml(g_bookmarks);
    } else if (vortexUrl == L"vortex://history") {
        tab->title = L"История";
        html = BuildHistoryPageHtml(g_history);
    } else if (vortexUrl == L"vortex://settings") {
        tab->title = L"Настройки";
        html = BuildSettingsPageHtml(g_settings, g_blockedCount, g_gameMode);
    } else if (vortexUrl == L"vortex://zapret") {
        tab->title = L"Zapret 2.0";
        ParseZapretResult(g_storage.Dir(), g_zapret);
        html = BuildZapretPageHtml(g_zapret, ListZapretPresets(g_zapret.dir), &g_settings);
    } else if (vortexUrl == L"vortex://sidebar") {
        tab->title = L"Панель сайтов";
        html = BuildSidebarPageHtml(g_sidebar, &g_settings);
    } else if (vortexUrl == L"vortex://downloads") {
        tab->title = L"Загрузки";
        html = BuildDownloadsPageHtml(g_downloads, &g_settings);
    } else {
        tab->title = L"Новая вкладка";
        html = BuildHomePageHtml(g_settings, g_blockedCount, g_tabs.size(), CountSleepingTabs(), GetProcessRamMb());
        tab->url = L"vortex://home";
        tab->pendingUrl = L"vortex://home";
    }
    // Write internal page to local HTML file (bypasses WebView2 2MB NavigateToString limit for 4K backgrounds!)
    std::wstring rtDir = g_storage.Dir() + L"\\runtime";
    CreateDirectoryW(rtDir.c_str(), nullptr);
    std::wstring slug = L"home";
    if (vortexUrl == L"vortex://bookmarks") slug = L"bookmarks";
    else if (vortexUrl == L"vortex://history") slug = L"history";
    else if (vortexUrl == L"vortex://settings") slug = L"settings";
    else if (vortexUrl == L"vortex://zapret") slug = L"zapret";
    else if (vortexUrl == L"vortex://sidebar") slug = L"sidebar";
    else if (vortexUrl == L"vortex://downloads") slug = L"downloads";
    std::wstring htmlPath = rtDir + L"\\page_" + slug + L".html";
    if (WriteUtf8File(htmlPath, html)) {
        std::wstring fUrl = L"file:///";
        for (wchar_t ch : htmlPath) fUrl.push_back(ch == L'\\' ? L'/' : ch);
        tab->webview->Navigate(fUrl.c_str());
    } else {
        tab->webview->NavigateToString(html.c_str());
    }
    if (tab == ActiveTab()) RefreshOmniFromActive();
    RedrawChrome();
}

static void NavigateTab(Tab* tab, const std::wstring& rawUrl) {
    if (!tab) return;
    std::wstring resolved = ResolveOmniboxInput(rawUrl, g_settings.useYandexSearch);
    ResumeTab(tab);
    tab->pendingUrl = resolved;
    tab->url = resolved;
    if (!tab->ready || !tab->webview) return;
    if (resolved.rfind(L"vortex://", 0) == 0) {
        RenderInternalPage(tab, resolved);
    } else {
        tab->isInternal = false;
        tab->webview->Navigate(resolved.c_str());
        if (tab == ActiveTab()) RefreshOmniFromActive();
    }
}

static void ConfigureTabWebView(Tab* tab) {
    if (!tab || !tab->webview || !tab->controller) return;

    // Match WebView2 default background to obsidian (zero flash)
    ICoreWebView2Controller2* ctrl2 = nullptr;
    if (SUCCEEDED(tab->controller->QueryInterface(__uuidof(ICoreWebView2Controller2), reinterpret_cast<void**>(&ctrl2))) && ctrl2) {
        COREWEBVIEW2_COLOR bg{255, 15, 15, 20};
        ctrl2->put_DefaultBackgroundColor(bg);
        ctrl2->Release();
    }

    // Minimalist crisp settings
    ICoreWebView2Settings* settings = nullptr;
    if (SUCCEEDED(tab->webview->get_Settings(&settings)) && settings) {
        settings->put_AreDefaultContextMenusEnabled(TRUE);
        settings->put_IsStatusBarEnabled(FALSE);
        settings->put_IsZoomControlEnabled(TRUE);
        settings->put_AreDevToolsEnabled(TRUE);
        settings->put_IsScriptEnabled(TRUE);
        settings->Release();
    }

    // Fast native per-domain AdBlock filters (zero IPC overhead on normal pages!)
    for (const auto& pat : NativeAdBlockPatterns()) {
        tab->webview->AddWebResourceRequestedFilter(pat.c_str(), COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
    }

    EventRegistrationToken tok{};
    int tabId = tab->id;

    auto* reqHandler = new EventHandler2<ICoreWebView2WebResourceRequestedEventHandler,
                                         ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs*>(
        [](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
            if (!g_settings.adBlockEnabled || !args || !g_env) return S_OK;
            ICoreWebView2WebResourceRequest* req = nullptr;
            if (SUCCEEDED(args->get_Request(&req)) && req) {
                LPWSTR uri = nullptr;
                if (SUCCEEDED(req->get_Uri(&uri)) && uri) {
                    if (ShouldBlockUrl(uri)) {
                        ++g_blockedCount;
                        ICoreWebView2WebResourceResponse* resp = nullptr;
                        if (SUCCEEDED(g_env->CreateWebResourceResponse(
                                nullptr, 403, L"Blocked",
                                L"Content-Type: text/plain\r\nAccess-Control-Allow-Origin: *\r\n", &resp)) && resp) {
                            args->put_Response(resp);
                            resp->Release();
                        }
                    }
                    CoTaskMemFree(uri);
                }
                req->Release();
            }
            return S_OK;
        });
    tab->webview->add_WebResourceRequested(reqHandler, &tok);
    reqHandler->Release();

    // NavigationStarting: intercept vortex:// links via shared handler
    auto* navStart = new EventHandler2<ICoreWebView2NavigationStartingEventHandler,
                                       ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs*>(
        [tabId](ICoreWebView2* sender, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
            Tab* found = nullptr;
            for (const auto& t : g_tabs) {
                if (t->id == tabId && t->webview == sender) { found = t.get(); break; }
            }
            if (!found || !args) return S_OK;
            LPWSTR uri = nullptr;
            if (SUCCEEDED(args->get_Uri(&uri)) && uri) {
                std::wstring u(uri);
                CoTaskMemFree(uri);
                if (u.rfind(L"vortex://", 0) == 0) {
                    args->put_Cancel(TRUE);
                    HandleInternalNavigation(found, u, false);
                    return S_OK;
                }
            }
            found->navigating = SUCCEEDED(args->get_NavigationId(&found->navigationId));
            return S_OK;
        });
    tab->webview->add_NavigationStarting(navStart, &tok);
    navStart->Release();

    auto* navComplete = new EventHandler2<ICoreWebView2NavigationCompletedEventHandler,
                                          ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs*>(
        [tabId](ICoreWebView2* sender, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT {
            UINT64 id = 0;
            if (!args || FAILED(args->get_NavigationId(&id))) return S_OK;
            for (const auto& t : g_tabs) {
                if (t->id == tabId && t->webview == sender && t->navigationId == id) {
                    t->navigating = false;
                    break;
                }
            }
            return S_OK;
        });
    tab->webview->add_NavigationCompleted(navComplete, &tok);
    navComplete->Release();

    // SourceChanged
    auto* srcChanged = new EventHandler2<ICoreWebView2SourceChangedEventHandler,
                                         ICoreWebView2*, ICoreWebView2SourceChangedEventArgs*>(
        [tabId](ICoreWebView2* sender, ICoreWebView2SourceChangedEventArgs*) -> HRESULT {
            LPWSTR uri = nullptr;
            if (sender && SUCCEEDED(sender->get_Source(&uri)) && uri) {
                std::wstring u(uri);
                CoTaskMemFree(uri);
                if (u.rfind(L"data:", 0) == 0 || u == L"about:blank" ||
                    u.find(L"/VortexBrowser/runtime/page_") != std::wstring::npos) return S_OK;
                for (const auto& t : g_tabs) {
                    if (t->id == tabId) {
                        t->isInternal = false;
                        t->url = u;
                        ApplyTabZoom(t.get());
                        if (!t->incognito) SaveSessionNow();
                        if (t.get() == ActiveTab()) RefreshOmniFromActive();
                        break;
                    }
                }
            }
            return S_OK;
        });
    tab->webview->add_SourceChanged(srcChanged, &tok);
    srcChanged->Release();

    // DocumentTitleChanged
    auto* titleChanged = new EventHandler2<ICoreWebView2DocumentTitleChangedEventHandler,
                                           ICoreWebView2*, IUnknown*>(
        [tabId](ICoreWebView2* sender, IUnknown*) -> HRESULT {
            LPWSTR title = nullptr;
            if (sender && SUCCEEDED(sender->get_DocumentTitle(&title)) && title) {
                std::wstring tt(title);
                CoTaskMemFree(title);
                for (const auto& t : g_tabs) {
                    if (t->id == tabId) {
                        if (!tt.empty()) t->title = tt;
                        if (t.get() == ActiveTab()) UpdateWindowTitle();
                        if (!t->isInternal && !t->incognito) RecordHistory(t->title, t->url);
                        RedrawChrome();
                        break;
                    }
                }
            }
            return S_OK;
        });
    tab->webview->add_DocumentTitleChanged(titleChanged, &tok);
    titleChanged->Release();

    // HistoryChanged
    auto* histChanged = new EventHandler2<ICoreWebView2HistoryChangedEventHandler,
                                          ICoreWebView2*, IUnknown*>(
        [tabId](ICoreWebView2* sender, IUnknown*) -> HRESULT {
            BOOL cb = FALSE, cf = FALSE;
            sender->get_CanGoBack(&cb);
            sender->get_CanGoForward(&cf);
            for (const auto& t : g_tabs) {
                if (t->id == tabId) {
                    t->canBack = (cb == TRUE);
                    t->canFwd = (cf == TRUE);
                    RedrawChrome();
                    break;
                }
            }
            return S_OK;
        });
    tab->webview->add_HistoryChanged(histChanged, &tok);
    histChanged->Release();

    // NewWindowRequested: open in new tab instead of popup window
    auto* newWin = new EventHandler2<ICoreWebView2NewWindowRequestedEventHandler,
                                     ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs*>(
        [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
            LPWSTR uri = nullptr;
            if (args && SUCCEEDED(args->get_Uri(&uri)) && uri) {
                std::wstring u(uri);
                CoTaskMemFree(uri);
                args->put_Handled(TRUE);
                CreateTab(u, true);
            }
            return S_OK;
        });
    tab->webview->add_NewWindowRequested(newWin, &tok);
    newWin->Release();

    // Downloads Manager tracking (ICoreWebView2_4)
    ICoreWebView2_4* wv4 = nullptr;
    if (SUCCEEDED(tab->webview->QueryInterface(__uuidof(ICoreWebView2_4), reinterpret_cast<void**>(&wv4))) && wv4) {
        auto* dlHandler = new EventHandler2<ICoreWebView2DownloadStartingEventHandler,
                                            ICoreWebView2*, ICoreWebView2DownloadStartingEventArgs*>(
            [](ICoreWebView2*, ICoreWebView2DownloadStartingEventArgs* args) -> HRESULT {
                if (!args) return S_OK;
                ICoreWebView2DownloadOperation* op = nullptr;
                if (SUCCEEDED(args->get_DownloadOperation(&op)) && op) {
                    LPWSTR pathW = nullptr;
                    std::wstring fullPath;
                    if (SUCCEEDED(args->get_ResultFilePath(&pathW)) && pathW) {
                        fullPath = pathW;
                        CoTaskMemFree(pathW);
                    }
                    std::wstring fname = fullPath;
                    size_t sl = fullPath.find_last_of(L"\\/");
                    if (sl != std::wstring::npos) fname = fullPath.substr(sl + 1);
                    INT64 total = 0;
                    op->get_TotalBytesToReceive(&total);
                    size_t idx = g_downloads.size();
                    DownloadItem di;
                    di.id = static_cast<int>(idx + 1);
                    di.fileName = fname.empty() ? L"file" : fname;
                    di.filePath = fullPath;
                    di.total = total;
                    di.state = 0;
                    di.timeStr = NowTimeStr();
                    g_downloads.push_back(std::move(di));

                    EventRegistrationToken tk{};
                    auto* brHandler = new EventHandler2<ICoreWebView2BytesReceivedChangedEventHandler,
                                                        ICoreWebView2DownloadOperation*, IUnknown*>(
                        [idx](ICoreWebView2DownloadOperation* dop, IUnknown*) -> HRESULT {
                            if (idx < g_downloads.size() && dop) {
                                INT64 rec = 0, tot = 0;
                                dop->get_BytesReceived(&rec);
                                dop->get_TotalBytesToReceive(&tot);
                                g_downloads[idx].received = rec;
                                if (tot > 0) g_downloads[idx].total = tot;
                            }
                            return S_OK;
                        });
                    op->add_BytesReceivedChanged(brHandler, &tk);
                    brHandler->Release();

                    auto* stHandler = new EventHandler2<ICoreWebView2StateChangedEventHandler,
                                                        ICoreWebView2DownloadOperation*, IUnknown*>(
                        [idx](ICoreWebView2DownloadOperation* dop, IUnknown*) -> HRESULT {
                            if (idx < g_downloads.size() && dop) {
                                COREWEBVIEW2_DOWNLOAD_STATE st = COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS;
                                dop->get_State(&st);
                                if (st == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED) g_downloads[idx].state = 2;
                                else if (st == COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED) g_downloads[idx].state = 1;
                                Tab* act = ActiveTab();
                                if (act && act->url == L"vortex://downloads") RenderInternalPage(act, L"vortex://downloads");
                            }
                            return S_OK;
                        });
                    op->add_StateChanged(stHandler, &tk);
                    stHandler->Release();
                    op->Release();
                }
                return S_OK;
            });
        wv4->add_DownloadStarting(dlHandler, &tok);
        dlHandler->Release();
        wv4->Release();
    }

    tab->ready = true;
    ApplyTabMute(tab, tab->muted);
    ApplyMemoryTarget(tab, g_gameMode);
    UpdateWebViewBounds();
    NavigateTab(tab, tab->pendingUrl);
}

static void EnsureControllerForTab(Tab* tab) {
    if (!g_env || !tab || tab->controller || tab->creating) return;
    tab->creating = true;
    int tabId = tab->id;
    auto* handler = new CompletedHandler<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
                                         ICoreWebView2Controller*>(
        [tabId](HRESULT hr, ICoreWebView2Controller* ctrl) -> HRESULT {
            Tab* found = nullptr;
            for (const auto& t : g_tabs) {
                if (t->id == tabId) { found = t.get(); break; }
            }
            if (found) found->creating = false;
            if (FAILED(hr) || !ctrl) {
                ShowStatus(L"Ошибка создания WebView2 контроллера");
                return S_OK;
            }
            if (!found || found->controller) {
                ctrl->Close();
                return S_OK;
            }
            ctrl->AddRef();
            found->controller = ctrl;
            ctrl->get_CoreWebView2(&found->webview);
            ConfigureTabWebView(found);
            return S_OK;
        });

    if (tab->incognito) {
        ICoreWebView2Environment10* env10 = nullptr;
        if (SUCCEEDED(g_env->QueryInterface(__uuidof(ICoreWebView2Environment10), reinterpret_cast<void**>(&env10))) && env10) {
            ICoreWebView2ControllerOptions* opts = nullptr;
            if (SUCCEEDED(env10->CreateCoreWebView2ControllerOptions(&opts)) && opts) {
                opts->put_IsInPrivateModeEnabled(TRUE);
                env10->CreateCoreWebView2ControllerWithOptions(g_hwnd, opts, handler);
                opts->Release();
                env10->Release();
                handler->Release();
                return;
            }
            env10->Release();
        }
    }
    g_env->CreateCoreWebView2Controller(g_hwnd, handler);
    handler->Release();
}

static void CreateTab(const std::wstring& url, bool switchTo, bool incognito) {
    auto tab = std::make_unique<Tab>();
    tab->id = g_nextTabId++;
    tab->incognito = incognito;
    tab->pendingUrl = url.empty() ? L"vortex://home" : url;
    tab->url = tab->pendingUrl;
    tab->title = incognito ? L"Инкогнито" : ((tab->pendingUrl == L"vortex://home") ? L"Новая вкладка" : tab->pendingUrl);
    tab->isInternal = (tab->pendingUrl.rfind(L"vortex://", 0) == 0);
    g_tabs.push_back(std::move(tab));
    int newIdx = static_cast<int>(g_tabs.size()) - 1;
    EnsureControllerForTab(g_tabs[static_cast<size_t>(newIdx)].get());
    if (switchTo || g_activeIdx < 0) {
        ActivateTab(newIdx);
    } else if (g_splitMode && g_splitIdx < 0) {
        g_splitIdx = newIdx;
        UpdateWebViewBounds();
    }
    RedrawChrome();
}

static void ActivateTab(int idx) {
    if (idx < 0 || idx >= static_cast<int>(g_tabs.size())) return;
    if (Tab* previous = ActiveTab()) previous->lastActive = std::chrono::steady_clock::now();
    if (g_splitMode && idx == g_splitIdx) {
        if (g_tabs.size() < 2) {
            g_splitMode = false;
            g_splitIdx = -1;
        } else {
            // Selecting the secondary pane swaps the two visible tabs.
            g_splitIdx = g_activeIdx != idx && ActiveTab() ? g_activeIdx : (idx == 0 ? 1 : 0);
            Tab* other = g_tabs[static_cast<size_t>(g_splitIdx)].get();
            if (!other->controller) { other->sleeping = false; EnsureControllerForTab(other); }
            ResumeTab(other);
        }
    }
    g_activeIdx = idx;
    Tab* t = g_tabs[static_cast<size_t>(idx)].get();
    if (!t->controller) {
        t->sleeping = false;
        EnsureControllerForTab(t);
    }
    ResumeTab(t);
    SaveSessionNow();
    UpdateWebViewBounds();
    RefreshOmniFromActive();
    RedrawChrome();
}

static void CloseTab(int idx) {
    if (idx < 0 || idx >= static_cast<int>(g_tabs.size())) return;
    if (g_tabs.size() == 1) {
        NavigateTab(g_tabs[0].get(), L"vortex://home");
        return;
    }
    // Save to closed-tabs stack for Ctrl+Shift+T restore
    if (!g_tabs[static_cast<size_t>(idx)]->incognito) {
        g_closedTabs.push_back({g_tabs[static_cast<size_t>(idx)]->title, g_tabs[static_cast<size_t>(idx)]->url});
        if (g_closedTabs.size() > 25) g_closedTabs.erase(g_closedTabs.begin());
    }
    g_tabs.erase(g_tabs.begin() + idx);
    if (g_splitIdx == idx) {
        g_splitIdx = -1;
        g_splitMode = false;
    } else if (g_splitIdx > idx) {
        --g_splitIdx;
    }
    if (g_activeIdx >= static_cast<int>(g_tabs.size())) {
        g_activeIdx = static_cast<int>(g_tabs.size()) - 1;
    } else if (g_activeIdx > idx) {
        --g_activeIdx;
    }
    SaveSessionNow();
    ActivateTab(g_activeIdx);
}

static void ToggleSplitMode() {
    g_splitMode = !g_splitMode;
    if (g_splitMode) {
        if (g_tabs.size() < 2) {
            CreateTab(L"vortex://home", false);
        }
        g_splitIdx = (g_activeIdx == 0) ? 1 : 0;
        Tab* st = g_tabs[static_cast<size_t>(g_splitIdx)].get();
        if (!st->controller) { st->sleeping = false; EnsureControllerForTab(st); }
        ResumeTab(st);
        SaveSessionNow();
        ShowStatus(L"Split View включён (2 вкладки рядом)");
    } else {
        g_splitIdx = -1;
        ShowStatus(L"Split View выключен");
    }
    UpdateWebViewBounds();
    RedrawChrome();
}

static void ToggleNotesPanel() {
    g_notesOpen = !g_notesOpen;
    if (g_editNotes) {
        ShowWindow(g_editNotes, g_notesOpen ? SW_SHOW : SW_HIDE);
        if (g_notesOpen) SetFocus(g_editNotes);
    }
    UpdateWebViewBounds();
    RedrawChrome();
}

static void ToggleAlwaysOnTop() {
    g_settings.alwaysOnTop = !g_settings.alwaysOnTop;
    SetWindowPos(g_hwnd, g_settings.alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    g_storage.SaveSettings(g_settings);
    ShowStatus(g_settings.alwaysOnTop ? L"Режим поверх всех окон: ВКЛ (F9)" : L"Режим поверх всех окон: ВЫКЛ");
}

static void ToggleGameMode() {
    g_gameMode = !g_gameMode;
    for (const auto& t : g_tabs) {
        ApplyMemoryTarget(t.get(), g_gameMode);
    }
    if (g_gameMode) {
        SleepInactiveTabs();
        ShowStatus(L"Игровой режим: ВКЛ (снижено потребление ОЗУ и CPU)");
    } else {
        ShowStatus(L"Игровой режим: ВЫКЛ");
    }
}

static void ToggleAdBlock() {
    g_settings.adBlockEnabled = !g_settings.adBlockEnabled;
    g_storage.SaveSettings(g_settings);
    ShowStatus(g_settings.adBlockEnabled ? L"Адблок: ВКЛ" : L"Адблок: ВЫКЛ");
}

static void ToggleZapretAuto() {
    if (!g_zapret.found) {
        g_zapret.dir = FindZapretDir(g_settings.zapretPath);
        g_zapret.found = !g_zapret.dir.empty();
    }
    if (!g_zapret.found) {
        ShowStatus(L"Zapret 2.0.0 не найден на ПК");
        return;
    }
    g_zapret.running = IsWinwsRunning();
    if (g_zapret.running && !g_zapret.checking) {
        StopZapretElevated(g_storage.Dir());
        g_zapret.running = false;
        g_zapret.checking = false;
        g_zapret.summary = L"Остановлен";
        ShowStatus(L"Zapret остановлен");
        return;
    }
    if (LaunchZapretAutoPick(g_storage.Dir(), g_zapret.dir, g_settings.zapretPreset)) {
        g_zapret.checking = true;
        g_zapret.summary = L"Подбор лучшего пресета (YT + Discord)...";
        ShowStatus(L"Zapret: подбираем лучший пресет для YouTube и Discord...");
    } else {
        ShowStatus(L"Запуск Zapret отменён (нужны права администратора)");
    }
}

static void BookmarkCurrentTab() {
    Tab* t = ActiveTab();
    if (!t || t->url.rfind(L"vortex://", 0) == 0) {
        ShowStatus(L"Откройте сайт, чтобы добавить его в закладки");
        return;
    }
    auto it = std::find_if(g_bookmarks.begin(), g_bookmarks.end(),
                           [&](const BookmarkItem& b) { return b.url == t->url; });
    if (it != g_bookmarks.end()) {
        g_bookmarks.erase(it);
        g_storage.SaveBookmarks(g_bookmarks);
        ShowStatus(L"Удалено из закладок");
    } else {
        g_bookmarks.insert(g_bookmarks.begin(), {t->title.empty() ? t->url : t->title, t->url});
        g_storage.SaveBookmarks(g_bookmarks);
        ShowStatus(L"Добавлено в закладки: " + t->title);
    }
}

static void ToggleFullscreen() {
    g_fullscreen = !g_fullscreen;
    if (g_fullscreen) {
        g_prevPlacement.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(g_hwnd, &g_prevPlacement);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        GetMonitorInfoW(MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY), &mi);
        SetWindowPos(g_hwnd, HWND_TOP,
                     mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top,
                     SWP_FRAMECHANGED);
    } else {
        SetWindowPlacement(g_hwnd, &g_prevPlacement);
    }
    UpdateWebViewBounds();
}

static void ApplyAlpha() {
    LONG ex = GetWindowLongW(g_hwnd, GWL_EXSTYLE);
    if (g_settings.alphaPercent < 100) {
        SetWindowLongW(g_hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED);
        int eff = std::max(15, g_settings.alphaPercent); // safety floor so window never vanishes
        BYTE b = static_cast<BYTE>(eff * 255 / 100);
        SetLayeredWindowAttributes(g_hwnd, 0, b, LWA_ALPHA);
    } else {
        SetWindowLongW(g_hwnd, GWL_EXSTYLE, ex & ~WS_EX_LAYERED);
    }
}

static void UpdateWebViewBounds() {
    if (!g_hwnd) return;
    RECT rc{};
    GetClientRect(g_hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int left = g_fullscreen ? 0 : W_SIDEBAR;
    int top = g_fullscreen ? 0 : H_TOP;
    int right = w - ((g_notesOpen && !g_fullscreen) ? W_NOTES : 0);
    int bottom = h - (g_fullscreen ? 0 : H_STATUS);
    if (right < left + 100) right = left + 100;
    if (bottom < top + 100) bottom = top + 100;

    if (g_editNotes) {
        SetWindowPos(g_editNotes, nullptr, right + 10, top + 38, W_NOTES - 20, bottom - top - 48, SWP_NOZORDER);
    }

    Tab* act = ActiveTab();
    Tab* spl = SplitTab();

    for (const auto& t : g_tabs) {
        if (!t->controller) continue;
        if (t.get() == act && !spl) {
            RECT b{left, top, right, bottom};
            t->controller->put_Bounds(b);
            t->controller->put_IsVisible(TRUE);
            t->controller->NotifyParentWindowPositionChanged();
        } else if (t.get() == act && spl) {
            int mid = left + static_cast<int>((right - left) * g_splitRatio) - 3;
            RECT b{left, top, mid, bottom};
            t->controller->put_Bounds(b);
            t->controller->put_IsVisible(TRUE);
            t->controller->NotifyParentWindowPositionChanged();
        } else if (t.get() == spl) {
            int mid = left + static_cast<int>((right - left) * g_splitRatio) + 3;
            RECT b{mid, top, right, bottom};
            t->controller->put_Bounds(b);
            t->controller->put_IsVisible(TRUE);
            t->controller->NotifyParentWindowPositionChanged();
        } else {
            t->controller->put_IsVisible(FALSE);
        }
    }
}

static void LayoutControls() {
    RECT rc{};
    GetClientRect(g_hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    g_buttons.clear();

    // Window buttons (top-right, crisp vector icons)
    int wx = w - 8;
    g_buttons.push_back({{wx - 34, 5, wx, 31}, BTN_CLOSE, 3, L"", L"Закрыть", L"Закрыть браузер (вкладки сохранятся)", false, true, false});
    wx -= 36;
    g_buttons.push_back({{wx - 34, 5, wx, 31}, BTN_MAX, 2, L"", L"Развернуть", L"Развернуть или восстановить окно", false, false, false});
    wx -= 36;
    g_buttons.push_back({{wx - 34, 5, wx, 31}, BTN_MIN, 1, L"", L"Свернуть", L"Свернуть окно в панель задач", false, false, false});
    int winCtrlLeft = wx - 34;

    // Tabs area (always reserve crisp gap for + button before window controls)
    int tabStart = W_SIDEBAR + 6;
    int maxRightTabs = winCtrlLeft - 42;
    int maxTabArea = std::max(100, maxRightTabs - tabStart);
    int nTabs = std::max(1, static_cast<int>(g_tabs.size()));
    int tabW = std::clamp(maxTabArea / nTabs - 4, 72, 200);
    int tx = tabStart;
    for (int i = 0; i < static_cast<int>(g_tabs.size()); ++i) {
        if (tx + tabW > maxRightTabs) break;
        std::wstring label = g_tabs[static_cast<size_t>(i)]->title;
        if (g_tabs[static_cast<size_t>(i)]->sleeping) label = L"☾ " + label;
        g_buttons.push_back({{tx, 5, tx + tabW, 31}, BTN_TAB_BASE + i, 0, label, L"", L"", i == g_activeIdx, false, i == g_splitIdx});
        g_buttons.push_back({{tx + tabW - 22, 8, tx + tabW - 4, 28}, BTN_TAB_CLOSE_BASE + i, 3, L"", L"Закрыть вкладку", L"Ctrl+W", false, true, false});
        tx += tabW + 4;
    }
    int plusX = std::min(tx + 4, winCtrlLeft - 36);
    g_buttons.push_back({{plusX, 5, plusX + 26, 31}, BTN_NEW_TAB, 4, L"", L"Новая вкладка", L"Открыть чистую вкладку (Ctrl+T)", false, false, false});

    // Toolbar buttons (flat vector icons)
    int ty = H_TABBAR + 5;
    int th = 29;
    int x = W_SIDEBAR + 6;
    g_buttons.push_back({{x, ty, x + 28, ty + th}, BTN_BACK, 5, L"", L"Назад", L"Предыдущая страница (Alt+←)", false, false, false}); x += 30;
    g_buttons.push_back({{x, ty, x + 28, ty + th}, BTN_FWD, 6, L"", L"Вперёд", L"Следующая страница (Alt+→)", false, false, false}); x += 30;
    g_buttons.push_back({{x, ty, x + 28, ty + th}, BTN_RELOAD, 7, L"", L"Обновить", L"Перезагрузить страницу (F5)", false, false, false}); x += 30;
    g_buttons.push_back({{x, ty, x + 28, ty + th}, BTN_HOME, 8, L"", L"Домой", L"Открыть стартовую страницу", false, false, false}); x += 34;

    // Right toolbar action icons with clear tooltips
    int rx = w - 8;
    auto addRight = [&](int id, int bw, int iconKind, const std::wstring& tt, const std::wstring& td, bool active, bool accent = false) {
        g_buttons.push_back({{rx - bw, ty, rx, ty + th}, id, iconKind, L"", tt, td, active, false, accent});
        rx -= (bw + 3);
    };
    addRight(BTN_SETTINGS, 30, 15, L"Настройки", L"Параметры, Zapret и горячие клавиши", false);
    addRight(BTN_TOPMOST, 30, 14, L"Поверх всех окон", L"Закрепить окно поверх игр и программ (F9)", g_settings.alwaysOnTop, true);
    addRight(BTN_GAME_MODE, 30, 13, L"Игровой режим", L"Снижает расход ОЗУ и CPU во время игр", g_gameMode, true);
    addRight(BTN_SLEEP_INACTIVE, 30, 12, L"Сон вкладок", L"Усыпляет фоновые вкладки, чтобы экономить ОЗУ", false);
    addRight(BTN_SPLIT, 30, 11, L"Сплит-экран", L"Открыть две вкладки рядом в одном окне (Ctrl+Shift+S)", g_splitMode, true);
    addRight(BTN_ZAPRET, 30, 18, L"Zapret 2.0 (YT + Discord)",
             g_zapret.running ? L"Работает · Нажмите, чтобы остановить" : L"Автоподбор лучшего пресета для YouTube и Discord",
             g_zapret.running, g_zapret.checking);
    addRight(BTN_ADBLOCK, 30, 10, L"AdBlock",
             g_settings.adBlockEnabled ? L"Блокировка рекламы включена (быстрые фильтры)" : L"Блокировка рекламы выключена",
             g_settings.adBlockEnabled, false);
    addRight(BTN_STAR, 30, 9, L"Закладка", L"Добавить или убрать текущий сайт из закладок (Ctrl+D)",
             IsBookmarked(ActiveTab() ? ActiveTab()->url : L""));

    // Omnibox positioned cleanly between left nav and right icons
    int omniW = std::max(140, rx - x - 8);
    if (g_editOmni) {
        ShowWindow(g_editOmni, g_fullscreen ? SW_HIDE : SW_SHOW);
        SetWindowPos(g_editOmni, nullptr, x + 12, ty + 5, omniW - 24, th - 10, SWP_NOZORDER);
    }

    // Sidebar icons (fully editable via vortex://sidebar or right-click!)
    int sy = H_TOP + 8;
    for (size_t i = 0; i < g_sidebar.size(); ++i) {
        if (sy + 32 > h - H_STATUS - 120) break;
        const auto& si = g_sidebar[i];
        g_buttons.push_back({{6, sy, W_SIDEBAR - 6, sy + 32}, BTN_SB_BASE + static_cast<int>(i), 0, si.label, si.title, si.url, false, false, false});
        sy += 36;
    }

    int botY = h - H_STATUS - 38;
    auto addSbBot = [&](int id, int iconKind, const wchar_t* tt, const wchar_t* td, bool active = false) {
        g_buttons.push_back({{6, botY, W_SIDEBAR - 6, botY + 32}, id, iconKind, L"", tt, td, active, false, false});
        botY -= 36;
    };
    addSbBot(SB_HISTORY, 17, L"История", L"Недавно открытые сайты (Ctrl+H)");
    addSbBot(SB_BOOKMARKS, 9, L"Закладки", L"Сохранённые сайты (Ctrl+B)");
    addSbBot(SB_NOTES, 16, L"Быстрые заметки", L"Выдвижной блокнот с автосохранением (Ctrl+N)", g_notesOpen);

    UpdateWebViewBounds();
}

static void AddRoundedRect(Gdiplus::GraphicsPath& path, float x, float y, float w, float h, float r) {
    float d = r * 2.0f;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
}

static void DrawPill(Gdiplus::Graphics& g, const RECT& rc, const Gdiplus::Color& fill,
                     const Gdiplus::Color& border, float radius = 8.0f) {
    Gdiplus::GraphicsPath p;
    AddRoundedRect(p, static_cast<float>(rc.left), static_cast<float>(rc.top),
                   static_cast<float>(rc.right - rc.left), static_cast<float>(rc.bottom - rc.top), radius);
    Gdiplus::SolidBrush br(fill);
    Gdiplus::Pen pen(border, 1.0f);
    g.FillPath(&br, &p);
    g.DrawPath(&pen, &p);
}

static void RedrawChrome() {
    if (!g_hwnd) return;
    LayoutControls();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void PaintWindow(HDC hdc) {
    RECT rc{};
    GetClientRect(g_hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    // Double buffer to prevent flicker
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HBITMAP oldBmp = static_cast<HBITMAP>(SelectObject(mem, bmp));

    {
        Gdiplus::Graphics g(mem);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

        // Backgrounds
        Gdiplus::SolidBrush brBg(COL_BG);
        Gdiplus::SolidBrush brBar(COL_BAR);
        Gdiplus::SolidBrush brBar2(COL_BAR2);
        g.FillRectangle(&brBg, 0, 0, w, h);
        if (!g_fullscreen) {
            g.FillRectangle(&brBar, 0, 0, w, H_TABBAR);
            g.FillRectangle(&brBar2, 0, H_TABBAR, w, H_TOOLBAR);
            g.FillRectangle(&brBar2, 0, H_TOP, W_SIDEBAR, h - H_TOP);
            g.FillRectangle(&brBar, 0, h - H_STATUS, w, H_STATUS);

            // Subtle hairline dividers (minimalist)
            Gdiplus::Pen divPen(Gdiplus::Color(24, 255, 255, 255), 1.0f);
            g.DrawLine(&divPen, 0, H_TOP - 1, w, H_TOP - 1);
            g.DrawLine(&divPen, W_SIDEBAR - 1, H_TOP, W_SIDEBAR - 1, h);

            // Clean flat omnibox container
            if (g_editOmni) {
                RECT oe{};
                GetWindowRect(g_editOmni, &oe);
                MapWindowPoints(HWND_DESKTOP, g_hwnd, reinterpret_cast<LPPOINT>(&oe), 2);
                RECT box{oe.left - 12, H_TABBAR + 5, oe.right + 12, H_TABBAR + 34};
                DrawPill(g, box, Gdiplus::Color(255, 29, 29, 39), Gdiplus::Color(28, 255, 255, 255), 9.0f);
            }

            // Brand dot on top-left corner
            Gdiplus::Font fontLogo(L"Segoe UI", 12.0f, Gdiplus::FontStyleBold);
            Gdiplus::SolidBrush brLogo(COL_ACCENT2);
            Gdiplus::StringFormat sfCenter;
            sfCenter.SetAlignment(Gdiplus::StringAlignmentCenter);
            sfCenter.SetLineAlignment(Gdiplus::StringAlignmentCenter);
            sfCenter.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
            sfCenter.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            g.DrawString(L"V", -1, &fontLogo, Gdiplus::RectF(0, 0, static_cast<float>(W_SIDEBAR), static_cast<float>(H_TABBAR)), &sfCenter, &brLogo);

            // Notes header if open
            if (g_notesOpen) {
                int nx = w - W_NOTES;
                Gdiplus::SolidBrush brNotesBg(Gdiplus::Color(255, 19, 11, 41));
                g.FillRectangle(&brNotesBg, nx, H_TOP, W_NOTES, h - H_TOP - H_STATUS);
                g.DrawLine(&divPen, nx, H_TOP, nx, h - H_STATUS);
                Gdiplus::Font fHdr(L"Segoe UI", 10.0f, Gdiplus::FontStyleBold);
                Gdiplus::SolidBrush brText(COL_TEXT);
                g.DrawString(L"Быстрые заметки (автосохранение)", -1, &fHdr,
                             Gdiplus::PointF(static_cast<float>(nx + 12), static_cast<float>(H_TOP + 10)), &brText);
            }

            // Draw all buttons / tabs
            Gdiplus::Font fBtn(L"Segoe UI", 9.0f, Gdiplus::FontStyleRegular);
            Gdiplus::Font fBtnBold(L"Segoe UI", 9.0f, Gdiplus::FontStyleBold);
            for (const auto& b : g_buttons) {
                bool isHover = (b.id == g_hoverId);
                bool isTab = (b.id >= BTN_TAB_BASE && b.id < BTN_TAB_CLOSE_BASE);
                bool isTabClose = (b.id >= BTN_TAB_CLOSE_BASE);

                if (isTabClose) {
                    if (isHover) DrawPill(g, b.rc, Gdiplus::Color(200, 239, 68, 68), Gdiplus::Color(220, 248, 113, 113), 5.0f);
                    DrawVectorIcon(g, 3, b.rc, isHover ? COL_TEXT : COL_MUTED, false);
                    continue;
                }

                // Flat minimalist ghost buttons: background only on hover/active/active-tab!
                bool drawBg = false;
                Gdiplus::Color fill(0, 0, 0, 0);
                Gdiplus::Color border(0, 0, 0, 0);
                if (isTab) {
                    if (b.active) { drawBg = true; fill = Gdiplus::Color(38, 139, 92, 246); border = Gdiplus::Color(120, 139, 92, 246); }
                    else if (isHover) { drawBg = true; fill = COL_CARD_HOV; border = Gdiplus::Color(20, 255, 255, 255); }
                } else if (b.danger && isHover) {
                    drawBg = true; fill = Gdiplus::Color(220, 220, 38, 38); border = Gdiplus::Color(220, 248, 113, 113);
                } else if (b.active) {
                    drawBg = true;
                    fill = b.accent ? Gdiplus::Color(55, 139, 92, 246) : Gdiplus::Color(48, 16, 185, 129);
                    border = b.accent ? Gdiplus::Color(150, 167, 139, 250) : Gdiplus::Color(150, 52, 211, 153);
                } else if (isHover) {
                    drawBg = true; fill = COL_CARD_HOV; border = Gdiplus::Color(24, 255, 255, 255);
                }

                if (drawBg) DrawPill(g, b.rc, fill, border, 7.0f);

                Gdiplus::Color textCol = (b.active || isHover || isTab) ? COL_TEXT : COL_MUTED;
                if (b.active && !b.accent && !isTab) textCol = COL_GOOD;
                if (b.active && b.accent && !isTab) textCol = COL_ACCENT2;

                if (b.iconKind > 0) {
                    bool fillIcon = (b.active || (b.id == BTN_STAR && b.active));
                    DrawVectorIcon(g, b.iconKind, b.rc, textCol, fillIcon);
                    continue;
                }

                Gdiplus::SolidBrush brText(textCol);
                if (isTab) {
                    size_t ti = static_cast<size_t>(b.id - BTN_TAB_BASE);
                    if (ti < g_tabs.size()) {
                        DrawFaviconOrBadge(g, b.rc, g_tabs[ti]->url, g_storage.Dir(), g_hwnd, g_tabs[ti]->incognito);
                        if (g_tabs[ti]->pinned) {
                            Gdiplus::SolidBrush pinBr(COL_ACCENT2);
                            g.FillEllipse(&pinBr, static_cast<float>(b.rc.left + 3), static_cast<float>(b.rc.top + 3), 5.0f, 5.0f);
                        }
                        if (g_tabs[ti]->muted) {
                            Gdiplus::SolidBrush muteBr(COL_DANGER);
                            g.FillEllipse(&muteBr, static_cast<float>(b.rc.right - 29), static_cast<float>(b.rc.top + 4), 5.0f, 5.0f);
                        }
                    }
                } else if (b.id >= BTN_SB_BASE && b.id < BTN_TAB_BASE) {
                    size_t si = static_cast<size_t>(b.id - BTN_SB_BASE);
                    if (si < g_sidebar.size()) {
                        RECT iconRc{b.rc.left + 1, b.rc.top, b.rc.right, b.rc.bottom};
                        DrawFaviconOrBadge(g, iconRc, g_sidebar[si].url, g_storage.Dir(), g_hwnd, false);
                        continue;
                    }
                }
                Gdiplus::RectF tr(static_cast<float>(b.rc.left + (isTab ? 27 : 2)),
                                  static_cast<float>(b.rc.top),
                                  static_cast<float>((b.rc.right - b.rc.left) - (isTab ? 50 : 4)),
                                  static_cast<float>(b.rc.bottom - b.rc.top));
                Gdiplus::StringFormat sf;
                sf.SetAlignment(isTab ? Gdiplus::StringAlignmentNear : Gdiplus::StringAlignmentCenter);
                sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
                sf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
                sf.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
                g.DrawString(b.label.c_str(), -1, (b.active || (b.id >= SB_YT && b.id <= SB_TRANS)) ? &fBtnBold : &fBtn, tr, &sf, &brText);
            }

            // No noisy bottom status bar (maximum content area!)
        }
    }

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

static void HideTooltipCard() {
    KillTimer(g_hwnd, TIMER_TOOLTIP);
    g_tipTargetId = -1;
    if (g_hwndTip && IsWindowVisible(g_hwndTip)) {
        ShowWindow(g_hwndTip, SW_HIDE);
    }
}

static LRESULT CALLBACK TipWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
        HBITMAP old = static_cast<HBITMAP>(SelectObject(mem, bmp));
        {
            Gdiplus::Graphics g(mem);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
            Gdiplus::SolidBrush bg(Gdiplus::Color(255, 24, 24, 34));
            g.FillRectangle(&bg, 0, 0, w, h);
            Gdiplus::Pen border(Gdiplus::Color(110, 139, 92, 246), 1.0f);
            g.DrawRectangle(&border, 0, 0, w - 1, h - 1);
            Gdiplus::Font fT(L"Segoe UI", 9.0f, Gdiplus::FontStyleBold);
            Gdiplus::Font fD(L"Segoe UI", 8.2f, Gdiplus::FontStyleRegular);
            Gdiplus::SolidBrush brT(COL_TEXT);
            Gdiplus::SolidBrush brD(COL_MUTED);
            g.DrawString(g_tipTitle.c_str(), -1, &fT, Gdiplus::PointF(10.0f, 7.0f), &brT);
            g.DrawString(g_tipDesc.c_str(), -1, &fD,
                         Gdiplus::RectF(10.0f, 25.0f, static_cast<float>(w - 20), static_cast<float>(h - 30)),
                         nullptr, &brD);
        }
        BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_ERASEBKGND) return 1;
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void ShowTooltipForButton(int btnId) {
    if (!g_hwndTip) return;
    const UiButton* found = nullptr;
    for (const auto& b : g_buttons) {
        if (b.id == btnId) { found = &b; break; }
    }
    if (!found || found->tipTitle.empty()) {
        HideTooltipCard();
        return;
    }
    g_tipTitle = found->tipTitle;
    g_tipDesc = found->tipDesc;

    int tw = std::clamp(static_cast<int>(std::max(g_tipTitle.size(), g_tipDesc.size()) * 7 + 26), 170, 320);
    int th = g_tipDesc.empty() ? 32 : 50;

    POINT pt{found->rc.left, found->rc.bottom + 6};
    if (found->rc.right <= W_SIDEBAR) {
        pt.x = found->rc.right + 8;
        pt.y = found->rc.top;
    }
    ClientToScreen(g_hwnd, &pt);

    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY), &mi);
    if (pt.x + tw > mi.rcWork.right - 8) pt.x = mi.rcWork.right - tw - 8;
    if (pt.y + th > mi.rcWork.bottom - 8) pt.y = mi.rcWork.bottom - th - 8;

    SetWindowPos(g_hwndTip, HWND_TOPMOST, pt.x, pt.y, tw, th, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(g_hwndTip, nullptr, FALSE);
}

static int HitTestButton(int x, int y) {
    // Check tab close buttons first (they overlap tab pills)
    for (int pass = 0; pass < 2; ++pass) {
        for (const auto& b : g_buttons) {
            bool isClose = (b.id >= BTN_TAB_CLOSE_BASE);
            if ((pass == 0 && !isClose) || (pass == 1 && isClose)) continue;
            if (x >= b.rc.left && x <= b.rc.right && y >= b.rc.top && y <= b.rc.bottom) {
                return b.id;
            }
        }
    }
    return -1;
}

static void HandleButtonClick(int id) {
    if (id >= BTN_TAB_CLOSE_BASE) {
        CloseTab(id - BTN_TAB_CLOSE_BASE);
        return;
    }
    if (id >= BTN_TAB_BASE && id < BTN_TAB_CLOSE_BASE) {
        ActivateTab(id - BTN_TAB_BASE);
        return;
    }
    if (id >= BTN_SB_BASE && id < BTN_TAB_BASE) {
        size_t si = static_cast<size_t>(id - BTN_SB_BASE);
        if (si < g_sidebar.size()) CreateTab(g_sidebar[si].url, true);
        return;
    }
    switch (id) {
        case BTN_MIN: ShowWindow(g_hwnd, SW_MINIMIZE); break;
        case BTN_MAX: ShowWindow(g_hwnd, IsZoomed(g_hwnd) ? SW_RESTORE : SW_MAXIMIZE); break;
        case BTN_CLOSE: PostMessageW(g_hwnd, WM_CLOSE, 0, 0); break;
        case BTN_NEW_TAB: CreateTab(L"vortex://home", true); break;
        case BTN_BACK: if (ActiveTab() && ActiveTab()->webview) ActiveTab()->webview->GoBack(); break;
        case BTN_FWD: if (ActiveTab() && ActiveTab()->webview) ActiveTab()->webview->GoForward(); break;
        case BTN_RELOAD:
            if (ActiveTab()) {
                if (ActiveTab()->isInternal) RenderInternalPage(ActiveTab(), ActiveTab()->url);
                else if (ActiveTab()->webview) ActiveTab()->webview->Reload();
            }
            break;
        case BTN_HOME: NavigateTab(ActiveTab(), L"vortex://home"); break;
        case BTN_STAR: BookmarkCurrentTab(); break;
        case BTN_ADBLOCK: ToggleAdBlock(); break;
        case BTN_ZAPRET: ToggleZapretAuto(); break;
        case BTN_SPLIT: ToggleSplitMode(); break;
        case BTN_SLEEP_INACTIVE: SleepInactiveTabs(); break;
        case BTN_GAME_MODE: ToggleGameMode(); break;
        case BTN_TOPMOST: ToggleAlwaysOnTop(); break;
        case BTN_SEARCH_ENGINE:
            g_settings.useYandexSearch = !g_settings.useYandexSearch;
            g_storage.SaveSettings(g_settings);
            ShowStatus(g_settings.useYandexSearch ? L"Поиск по умолчанию: Яндекс" : L"Поиск по умолчанию: Google");
            break;
        case BTN_SETTINGS: OpenSettingsWindow(); break;
        case SB_YT: CreateTab(L"https://www.youtube.com", true); break;
        case SB_VK: CreateTab(L"https://vkvideo.ru", true); break;
        case SB_RP: CreateTab(L"https://forum.point-rp.ru", true); break;
        case SB_TG: CreateTab(L"https://web.telegram.org", true); break;
        case SB_GH: CreateTab(L"https://github.com", true); break;
        case SB_TRANS: CreateTab(L"https://translate.yandex.ru", true); break;
        case SB_NOTES: ToggleNotesPanel(); break;
        case SB_BOOKMARKS: NavigateTab(ActiveTab(), L"vortex://bookmarks"); break;
        case SB_HISTORY: NavigateTab(ActiveTab(), L"vortex://history"); break;
        default: break;
    }
}

static LRESULT CALLBACK OmniSubProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_KEYDOWN && wp == VK_RETURN) {
        HideSuggestions();
        wchar_t buf[2048] = {};
        GetWindowTextW(hwnd, buf, 2048);
        NavigateTab(ActiveTab(), buf);
        return 0;
    }
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
        HideSuggestions();
        return 0;
    }
    if (msg == WM_CHAR && wp == VK_RETURN) return 0;
    return CallWindowProcW(g_origOmniProc, hwnd, msg, wp, lp);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            g_fontOmni = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            g_fontNotes = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                      CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            g_brOmni = CreateSolidBrush(RGB(29, 29, 39));
            g_brNotes = CreateSolidBrush(RGB(21, 21, 28));

            g_editOmni = CreateWindowExW(0, L"EDIT", L"vortex://home",
                                         WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                         0, 0, 100, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_OMNIBOX)), g_hInst, nullptr);
            SendMessageW(g_editOmni, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontOmni), TRUE);
            g_origOmniProc = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(g_editOmni, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(OmniSubProc)));

            g_editNotes = CreateWindowExW(0, L"EDIT", g_storage.LoadNotes().c_str(),
                                          WS_CHILD | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | ES_WANTRETURN,
                                          0, 0, 100, 100, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_NOTES_EDIT)), g_hInst, nullptr);
            SendMessageW(g_editNotes, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontNotes), TRUE);
            SendMessageW(g_editNotes, EM_SETLIMITTEXT, Storage::MaxNoteChars, 0);

            SetTimer(hwnd, TIMER_MEM_CHECK, 1000, nullptr);
            SetTimer(hwnd, TIMER_NOTES_SAVE, 2500, nullptr);
            SetTimer(hwnd, TIMER_ZAPRET_POLL, 2000, nullptr);
            return 0;
        }
        case WM_COMMAND: {
            if (LOWORD(wp) == IDC_NOTES_EDIT && HIWORD(wp) == EN_CHANGE) {
                g_notesDirty = true;
            } else if (LOWORD(wp) == IDC_OMNIBOX) {
                if (HIWORD(wp) == EN_CHANGE) UpdateSuggestions();
                else if (HIWORD(wp) == EN_KILLFOCUS) HideSuggestions();
            }
            return 0;
        }
        case WM_CTLCOLOREDIT: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            HWND ctrl = reinterpret_cast<HWND>(lp);
            SetTextColor(hdc, RGB(236, 236, 241));
            if (ctrl == g_editOmni) {
                SetBkColor(hdc, RGB(29, 29, 39));
                return reinterpret_cast<LRESULT>(g_brOmni);
            }
            SetBkColor(hdc, RGB(21, 21, 28));
            return reinterpret_cast<LRESULT>(g_brNotes);
        }
        case WM_SIZE: {
            RedrawChrome();
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintWindow(hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEMOVE: {
            if (!g_trackingMouse) {
                TRACKMOUSEEVENT tme{};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd;
                TrackMouseEvent(&tme);
                g_trackingMouse = true;
            }
            int x = GET_X_LPARAM(lp);
            int y = GET_Y_LPARAM(lp);
            if (g_dragSplit && g_splitMode) {
                RECT cr{};
                GetClientRect(hwnd, &cr);
                int left = g_fullscreen ? 0 : W_SIDEBAR;
                int right = cr.right - ((g_notesOpen && !g_fullscreen) ? W_NOTES : 0);
                if (right - left > 120) {
                    g_splitRatio = std::clamp(static_cast<float>(x - left) / static_cast<float>(right - left), 0.20f, 0.80f);
                    UpdateWebViewBounds();
                }
                return 0;
            }
            if (g_dragTabIdx >= 0 && g_dragTabIdx < static_cast<int>(g_tabs.size())) {
                if (std::abs(x - g_dragStartX) > 6) g_dragMoved = true;
                if (g_dragMoved) {
                    for (const auto& b : g_buttons) {
                        if (b.id >= BTN_TAB_BASE && b.id < BTN_TAB_CLOSE_BASE) {
                            int ti = b.id - BTN_TAB_BASE;
                            if (ti != g_dragTabIdx && x >= b.rc.left && x <= b.rc.right) {
                                std::swap(g_tabs[static_cast<size_t>(g_dragTabIdx)], g_tabs[static_cast<size_t>(ti)]);
                                if (g_activeIdx == g_dragTabIdx) g_activeIdx = ti;
                                else if (g_activeIdx == ti) g_activeIdx = g_dragTabIdx;
                                if (g_splitIdx == g_dragTabIdx) g_splitIdx = ti;
                                else if (g_splitIdx == ti) g_splitIdx = g_dragTabIdx;
                                g_dragTabIdx = ti;
                                g_dragStartX = x;
                                SaveSessionNow();
                                RedrawChrome();
                                break;
                            }
                        }
                    }
                }
                return 0;
            }
            int hid = HitTestButton(x, y);
            if (hid != g_hoverId) {
                g_hoverId = hid;
                InvalidateRect(hwnd, nullptr, FALSE);
                HideTooltipCard();
                if (hid != -1) {
                    g_tipTargetId = hid;
                    SetTimer(hwnd, TIMER_TOOLTIP, 220, nullptr);
                }
            }
            return 0;
        }
        case WM_MOUSELEAVE: {
            g_trackingMouse = false;
            if (g_hoverId != -1) {
                g_hoverId = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            HideTooltipCard();
            return 0;
        }
        case WM_LBUTTONDOWN: {
            HideTooltipCard();
            HideSuggestions();
            int x = GET_X_LPARAM(lp);
            int y = GET_Y_LPARAM(lp);
            // Draggable split divider hit test
            if (g_splitMode && SplitTab() && y >= H_TOP) {
                RECT cr{};
                GetClientRect(hwnd, &cr);
                int left = g_fullscreen ? 0 : W_SIDEBAR;
                int right = cr.right - ((g_notesOpen && !g_fullscreen) ? W_NOTES : 0);
                int mid = left + static_cast<int>((right - left) * g_splitRatio);
                if (std::abs(x - mid) <= 8) {
                    g_dragSplit = true;
                    SetCapture(hwnd);
                    return 0;
                }
            }
            int hid = HitTestButton(x, y);
            if (hid >= BTN_TAB_BASE && hid < BTN_TAB_CLOSE_BASE) {
                g_dragTabIdx = hid - BTN_TAB_BASE;
                g_dragStartX = x;
                g_dragMoved = false;
                SetCapture(hwnd);
                ActivateTab(g_dragTabIdx);
                return 0;
            }
            if (hid != -1) {
                HandleButtonClick(hid);
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            if (g_dragSplit || g_dragTabIdx >= 0) {
                g_dragSplit = false;
                g_dragTabIdx = -1;
                g_dragMoved = false;
                ReleaseCapture();
            }
            return 0;
        }
        case WM_MBUTTONUP: {
            int x = GET_X_LPARAM(lp);
            int y = GET_Y_LPARAM(lp);
            int hid = HitTestButton(x, y);
            if (hid >= BTN_TAB_BASE && hid < BTN_TAB_CLOSE_BASE) {
                CloseTab(hid - BTN_TAB_BASE);
            }
            return 0;
        }
        case WM_RBUTTONUP: {
            HideTooltipCard();
            int x = GET_X_LPARAM(lp);
            int y = GET_Y_LPARAM(lp);
            POINT pt{x, y};
            ClientToScreen(hwnd, &pt);
            int hid = HitTestButton(x, y);
            if (hid >= BTN_TAB_BASE && hid < BTN_TAB_CLOSE_BASE) {
                ShowTabContextMenu(hid - BTN_TAB_BASE, pt);
            } else if (x < W_SIDEBAR && y >= H_TOP) {
                ShowSidebarContextMenu(pt);
            }
            return 0;
        }
        case WM_NCHITTEST: {
            if (g_fullscreen) return HTCLIENT;
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &pt);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            int border = 6;
            if (!IsZoomed(hwnd)) {
                bool l = pt.x < border, r = pt.x >= rc.right - border;
                bool t = pt.y < border, b = pt.y >= rc.bottom - border;
                if (t && l) return HTTOPLEFT;
                if (t && r) return HTTOPRIGHT;
                if (b && l) return HTBOTTOMLEFT;
                if (b && r) return HTBOTTOMRIGHT;
                if (l) return HTLEFT;
                if (r) return HTRIGHT;
                if (t) return HTTOP;
                if (b) return HTBOTTOM;
            }
            if (pt.y < H_TABBAR && HitTestButton(pt.x, pt.y) == -1) {
                return HTCAPTION;
            }
            return HTCLIENT;
        }
        case WM_TIMER: {
            if (wp == TIMER_MEM_CHECK && g_settings.memorySaverEnabled) {
                ReclaimBackgroundMemory();
            } else if (wp == TIMER_NOTES_SAVE && g_notesDirty && g_editNotes) {
                int len = GetWindowTextLengthW(g_editNotes);
                std::wstring buf(static_cast<size_t>(len), L'\0');
                if (len > 0) GetWindowTextW(g_editNotes, &buf[0], len + 1);
                g_notesDirty = !g_storage.SaveNotes(buf);
                if (g_notesDirty) ShowStatus(L"Не удалось сохранить заметки");
            } else if (wp == TIMER_STATUS_REFRESH) {
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (wp == TIMER_TOOLTIP) {
                KillTimer(hwnd, TIMER_TOOLTIP);
                if (g_tipTargetId != -1 && g_tipTargetId == g_hoverId) {
                    ShowTooltipForButton(g_tipTargetId);
                }
            } else if (wp == TIMER_ZAPRET_POLL) {
                bool prevRun = g_zapret.running;
                bool prevChk = g_zapret.checking;
                std::wstring prevPre = g_zapret.activePreset;
                std::wstring prevSum = g_zapret.summary;
                ParseZapretResult(g_storage.Dir(), g_zapret);
                if (!g_zapret.activePreset.empty() && g_zapret.activePreset != g_settings.zapretPreset &&
                    g_zapret.activePreset != L"Прямой доступ") {
                    g_settings.zapretPreset = g_zapret.activePreset;
                    g_storage.SaveSettings(g_settings);
                }
                if (prevRun != g_zapret.running || prevChk != g_zapret.checking ||
                    prevPre != g_zapret.activePreset || prevSum != g_zapret.summary) {
                    if (!g_zapret.checking && !g_zapret.summary.empty() && prevChk) {
                        ShowStatus(L"Zapret: " + g_zapret.summary);
                    }
                    Tab* act = ActiveTab();
                    if (act && act->url == L"vortex://zapret") {
                        RenderInternalPage(act, L"vortex://zapret");
                    }
                    RedrawChrome();
                }
            }
            return 0;
        }
        case WM_APP_UPDATE_READY: {
            auto* info = reinterpret_cast<UpdateInfo*>(lp);
            if (info && info->available && !info->downloadUrl.empty()) {
                std::wstring msg = L"Доступна новая версия Vortex Browser " + info->tag +
                                   L" (установлена " + VORTEX_VERSION + L").\n\n"
                                   L"Обновить сейчас? Вкладки, закладки и настройки сохранятся.";
                if (MessageBoxW(hwnd, msg.c_str(), L"Vortex Browser — Обновление", MB_YESNO | MB_ICONINFORMATION) == IDYES) {
                    SaveSessionNow();
                    if (LaunchSelfUpdateScript(info->downloadUrl)) {
                        DestroyWindow(hwnd);
                    }
                }
            }
            delete info;
            return 0;
        }
        case WM_APP_NO_UPDATE: {
            MessageBoxW(hwnd, (L"У вас установлена последняя версия Vortex Browser (" + std::wstring(VORTEX_VERSION) + L").").c_str(),
                        L"Vortex Browser — Обновление", MB_OK | MB_ICONINFORMATION);
            return 0;
        }
        case WM_APP_FAVICON_READY: {
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_CLOSE: {
            SaveSessionNow();
            if (g_notesDirty && g_editNotes) {
                int len = GetWindowTextLengthW(g_editNotes);
                std::wstring buf(static_cast<size_t>(len), L'\0');
                if (len > 0) GetWindowTextW(g_editNotes, &buf[0], len + 1);
                if (!g_storage.SaveNotes(buf) && MessageBoxW(hwnd,
                    L"Не удалось сохранить заметки. Закрыть браузер без сохранения?",
                    L"Vortex", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return 0;
            }
            DestroyWindow(hwnd);
            return 0;
        }
        case WM_DESTROY: {
            g_tabs.clear();
            SafeRelease(g_env);
            if (g_brOmni) DeleteObject(g_brOmni);
            if (g_brNotes) DeleteObject(g_brNotes);
            if (g_fontOmni) DeleteObject(g_fontOmni);
            if (g_fontNotes) DeleteObject(g_fontNotes);
            PostQuitMessage(0);
            return 0;
        }
        default:
            return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

static bool HandleShortcut(const MSG& msg) {
    if (msg.message != WM_KEYDOWN && msg.message != WM_SYSKEYDOWN) return false;
    // Never hijack keys while user is capturing a new binding in the Hotkeys GUI!
    if (g_hwndHotkeys && (msg.hwnd == g_hwndHotkeys || IsChild(g_hwndHotkeys, msg.hwnd)) && g_hkCaptureIdx >= 0) {
        return false;
    }
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    WPARAM k = msg.wParam;

    if (alt && k == VK_LEFT) { HandleButtonClick(BTN_BACK); return true; }
    if (alt && k == VK_RIGHT) { HandleButtonClick(BTN_FWD); return true; }
    if (ctrl && !shift && !alt && k == 'F') { ToggleFindBar(); return true; }
    if (ctrl && shift && !alt && k == 'N') { CreateTab(L"vortex://home", true, true); return true; }
    if (ctrl && !alt && (k == VK_OEM_PLUS || k == VK_ADD)) { ChangeActiveZoom(0.10, false); return true; }
    if (ctrl && !alt && (k == VK_OEM_MINUS || k == VK_SUBTRACT)) { ChangeActiveZoom(-0.10, false); return true; }
    if (ctrl && !alt && (k == '0' || k == VK_NUMPAD0)) { ChangeActiveZoom(0.0, true); return true; }

    for (const auto& hb : g_hotkeys) {
        if (!MatchesHotkey(hb, ctrl, shift, alt, k)) continue;
        if (hb.id == L"new_tab") { CreateTab(L"vortex://home", true); return true; }
        if (hb.id == L"close_tab") { CloseTab(g_activeIdx); return true; }
        if (hb.id == L"next_tab") { if (!g_tabs.empty()) ActivateTab((g_activeIdx + 1) % static_cast<int>(g_tabs.size())); return true; }
        if (hb.id == L"restore_tab") { RestoreClosedTab(); return true; }
        if (hb.id == L"focus_omni") { SetFocus(g_editOmni); SendMessageW(g_editOmni, EM_SETSEL, 0, -1); return true; }
        if (hb.id == L"reload") { HandleButtonClick(BTN_RELOAD); return true; }
        if (hb.id == L"bookmark") { BookmarkCurrentTab(); return true; }
        if (hb.id == L"bookmarks_page") { NavigateTab(ActiveTab(), L"vortex://bookmarks"); return true; }
        if (hb.id == L"history_page") { NavigateTab(ActiveTab(), L"vortex://history"); return true; }
        if (hb.id == L"notes") { ToggleNotesPanel(); return true; }
        if (hb.id == L"split") { ToggleSplitMode(); return true; }
        if (hb.id == L"topmost") { ToggleAlwaysOnTop(); return true; }
        if (hb.id == L"fullscreen") { ToggleFullscreen(); return true; }
    }
    return false;
}

static std::wstring ExtractEmbeddedWebView2Loader() {
    HRSRC hRes = FindResourceW(g_hInst, MAKEINTRESOURCEW(IDR_WV2_LOADER), RT_RCDATA);
    if (!hRes) return L"";
    DWORD sz = SizeofResource(g_hInst, hRes);
    HGLOBAL hData = LoadResource(g_hInst, hRes);
    if (!hData || sz == 0) return L"";
    const void* ptr = LockResource(hData);
    if (!ptr) return L"";

    std::wstring rtDir = g_storage.Dir() + L"\\runtime";
    CreateDirectoryW(rtDir.c_str(), nullptr);
    std::wstring outPath = rtDir + L"\\WebView2Loader.dll";

    // Skip rewrite if already extracted with exact size
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (GetFileAttributesExW(outPath.c_str(), GetFileExInfoStandard, &fad)) {
        if (fad.nFileSizeHigh == 0 && fad.nFileSizeLow == sz) {
            return outPath;
        }
    }

    HANDLE hFile = CreateFileW(outPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return L"";
    DWORD written = 0;
    BOOL ok = WriteFile(hFile, ptr, sz, &written, nullptr);
    CloseHandle(hFile);
    return (ok && written == sz) ? outPath : L"";
}

static void InitWebView2() {
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    std::wstring dir(exePath);
    size_t pos = dir.find_last_of(L"\\/");
    dir = (pos == std::wstring::npos) ? L"." : dir.substr(0, pos);
    std::wstring dllPath = dir + L"\\WebView2Loader.dll";

    // Standalone mode: prefer embedded WebView2Loader.dll extracted to %APPDATA%
    g_wv2Dll = LoadLibraryW(dllPath.c_str());
    if (!g_wv2Dll) {
        std::wstring extracted = ExtractEmbeddedWebView2Loader();
        if (!extracted.empty()) g_wv2Dll = LoadLibraryW(extracted.c_str());
    }
    if (!g_wv2Dll) g_wv2Dll = LoadLibraryW(L"WebView2Loader.dll");
    if (!g_wv2Dll) {
        ShowStatus(L"Не удалось загрузить WebView2Loader.dll!");
        MessageBoxW(g_hwnd, L"Не удалось загрузить WebView2Loader.dll.\nУбедитесь, что на ПК установлен Edge WebView2 Runtime (есть в Windows 10/11).", L"Vortex Browser", MB_ICONERROR);
        return;
    }
    g_createEnv = reinterpret_cast<CreateEnvFn>(reinterpret_cast<void*>(GetProcAddress(g_wv2Dll, "CreateCoreWebView2EnvironmentWithOptions")));
    if (!g_createEnv) {
        ShowStatus(L"Ошибка загрузки CreateCoreWebView2EnvironmentWithOptions");
        return;
    }

    std::wstring userData = g_storage.Dir() + L"\\WebView2Data";
    CreateDirectoryW(userData.c_str(), nullptr);

    auto* envHandler = new CompletedHandler<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,
                                            ICoreWebView2Environment*>(
        [](HRESULT hr, ICoreWebView2Environment* env) -> HRESULT {
            if (FAILED(hr) || !env) {
                ShowStatus(L"Ошибка запуска WebView2 Runtime");
                return S_OK;
            }
            env->AddRef();
            g_env = env;
            RestoreSessionOrHome();
            return S_OK;
        });

    auto* opts = new SimpleEnvOptions(
        L"--enable-gpu-rasterization "
        L"--enable-zero-copy "
        L"--ignore-gpu-blocklist "
        L"--enable-parallel-downloading "
        L"--disable-background-networking "
        L"--disable-component-update "
        L"--disable-default-apps "
        L"--disable-domain-reliability "
        L"--disable-sync "
        L"--enable-quic");
    HRESULT hr = g_createEnv(nullptr, userData.c_str(), opts, envHandler);
    opts->Release();
    envHandler->Release();
    if (FAILED(hr)) {
        ShowStatus(L"Не удалось инициализировать WebView2 Runtime");
    }
}

static void RunSelfTestAndExit(int& outCode) {
    int fails = 0;
    auto check = [&](bool cond, const char* name) {
        if (!cond) {
            std::printf("[FAIL] %s\n", name);
            ++fails;
        } else {
            std::printf("[PASS] %s\n", name);
        }
    };

    // AdBlock tests
    check(ShouldBlockUrl(L"https://doubleclick.net/ad.js"), "adblock_doubleclick");
    check(ShouldBlockUrl(L"https://an.yandex.ru/system/context.js"), "adblock_yandex_ads");
    check(ShouldBlockUrl(L"https://mc.yandex.ru/metrika/tag.js"), "adblock_yandex_metrika");
    check(ShouldBlockUrl(L"https://pagead2.googlesyndication.com/pagead/js/adsbygoogle.js"), "adblock_googlesyndication");
    check(ShouldBlockUrl(L"https://www.youtube.com/api/stats/ads?foo=1"), "adblock_yt_ads");
    check(ShouldBlockUrl(L"https://vkvideo.ru/rtrg?p=123"), "adblock_vk_rtrg");
    check(!ShouldBlockUrl(L"https://www.youtube.com/watch?v=HM9luLsPODw"), "adblock_allow_yt_watch");
    check(!ShouldBlockUrl(L"https://vkvideo.ru/video-210154377_456240382"), "adblock_allow_vk_video");
    check(!ShouldBlockUrl(L"https://github.com/"), "adblock_allow_github");
    check(!ShouldBlockUrl(L"vortex://home"), "adblock_allow_internal");

    // Omnibox normalization tests
    check(ResolveOmniboxInput(L"", true) == L"vortex://home", "omni_empty");
    check(ResolveOmniboxInput(L"youtube.com", true) == L"https://youtube.com", "omni_domain");
    check(ResolveOmniboxInput(L"http://example.com", true) == L"http://example.com", "omni_http");
    check(ResolveOmniboxInput(L"vortex://bookmarks", true) == L"vortex://bookmarks", "omni_internal");
    check(ResolveOmniboxInput(L"котики тест", true).rfind(L"https://yandex.ru/search/?text=", 0) == 0, "omni_search_yandex");
    check(ResolveOmniboxInput(L"котики тест", false).rfind(L"https://www.google.com/search?q=", 0) == 0, "omni_search_google");

    // Storage round-trip in temp dir
    std::wstring tmpDir = g_storage.Dir() + L"\\_selftest_" + std::to_wstring(GetCurrentProcessId())
                        + L"_" + std::to_wstring(GetTickCount64());
    if (!CreateDirectoryW(tmpDir.c_str(), nullptr)) {
        std::printf("[FAIL] create_test_directory\n");
        outCode = 1;
        return;
    }
    Storage st(tmpDir);
    g_storage = st; // Tab operations in this process must never write the user's session.
    Settings s;
    s.adBlockEnabled = false;
    s.useYandexSearch = false;
    s.alphaPercent = 88;
    check(st.SaveSettings(s), "storage_save_settings");
    Settings s2 = st.LoadSettings();
    check(!s2.adBlockEnabled && !s2.useYandexSearch && s2.alphaPercent == 88, "storage_load_settings");

    std::vector<BookmarkItem> bms = {{L"Тест & <Site>", L"https://example.com/a?b=1"}};
    check(st.SaveBookmarks(bms), "storage_save_bookmarks");
    auto bms2 = st.LoadBookmarks();
    check(bms2.size() == 1 && bms2[0].title == L"Тест & <Site>", "storage_load_bookmarks");

    check(st.SaveNotes(L"Привет, мир!\r\nСтрока 2"), "storage_save_notes");
    check(st.LoadNotes().find(L"Строка 2") != std::wstring::npos, "storage_load_notes");

    SessionData sd;
    sd.activeIndex = 1;
    sd.tabs = {{L"YouTube", L"https://www.youtube.com"}, {L"VK Видео", L"https://vkvideo.ru"}};
    check(st.SaveSession(sd), "storage_save_session");
    SessionData sd2 = st.LoadSession();
    check(sd2.activeIndex == 1 && sd2.tabs.size() == 2 && sd2.tabs[1].url == L"https://vkvideo.ru", "storage_load_session");
    DeleteFileW((tmpDir + L"\\session.tsv").c_str());

    // Embedded HTML pages
    std::wstring home = BuildHomePageHtml(s, 42, 3, 1, 24);
    check(home.find(L"VORTEX BROWSER") != std::wstring::npos && home.find(L"42 забл.") != std::wstring::npos, "page_home_html");
    std::wstring bmHtml = BuildBookmarksPageHtml(bms2);
    check(bmHtml.find(L"&lt;Site&gt;") != std::wstring::npos, "page_bookmarks_escape");

    // Zapret 2.0.0 discovery & preset tests
    std::wstring zDir = FindZapretDir(L"");
    check(!zDir.empty(), "zapret_found_dir");
    auto zPresets = ListZapretPresets(zDir);
    check(zPresets.size() >= 10, "zapret_list_presets");
    check(WriteZapretAutoPickScript(tmpDir, zDir, L"general (ALT11).bat"), "zapret_gen_autopick_script");
    DeleteFileW((tmpDir + L"\\zapret_autopick.ps1").c_str());

    // Embedded resource verification (standalone single-exe mode)
    HRSRC hWv2 = FindResourceW(g_hInst, MAKEINTRESOURCEW(IDR_WV2_LOADER), RT_RCDATA);
    check(hWv2 != nullptr && SizeofResource(g_hInst, hWv2) > 100000, "embedded_webview2_loader");
    HRSRC hIco = FindResourceW(g_hInst, MAKEINTRESOURCEW(IDI_APP_ICON), RT_GROUP_ICON);
    check(hIco != nullptr, "embedded_app_icon");

    // Auto-updater parser & version compare tests
    check(IsVersionNewer(L"v1.6.0", L"1.5.0"), "updater_newer_minor");
    check(!IsVersionNewer(L"v1.5.0", L"1.5.0"), "updater_same_version");
    check(!IsVersionNewer(L"v1.4.9", L"1.5.0"), "updater_older_version");
    std::string mockJson = R"({"tag_name":"v1.6.0","assets":[{"browser_download_url":"https://github.com/Maksimmmm2013482/vortex-browser/releases/download/v1.6.0/Vortex.exe"}]})";
    auto ui = ParseLatestReleaseJson(mockJson, L"1.5.0");
    check(ui.available && ui.tag == L"v1.6.0" && ui.downloadUrl.find(L"Vortex.exe") != std::wstring::npos, "updater_parse_release");

    // Settings presets, sliders & custom background HTML checks
    std::wstring sp = BuildSettingsPageHtml(s, 7, false);
    check(sp.find(L"vortex://set?preset=speed") != std::wstring::npos &&
          sp.find(L"vortex://set?preset=quality") != std::wstring::npos &&
          sp.find(L"vortex://pickbg") != std::wstring::npos &&
          sp.find(L"type='range' min='0' max='100'") != std::wstring::npos &&
          sp.find(L"type='color'") != std::wstring::npos, "page_settings_presets");
    check(IsVideoBgPath(L"C:\\test\\wallpaper.mp4") && IsVideoBgPath(L"wall.WEBM") && !IsVideoBgPath(L"wall.gif"), "video_bg_detect");
    BYTE pr = 0, pg = 0, pb = 0;
    check(ParseHexRgb(L"#3b82f6", pr, pg, pb) && pr == 0x3b && pg == 0x82 && pb == 0xf6, "parse_hex_rgb");

    // Tab context menu & editable sidebar checks
    std::wstring sbHtml = BuildSidebarPageHtml(DefaultSidebarItems(), &s);
    check(sbHtml.find(L"vortex://sbadd?") != std::wstring::npos &&
          sbHtml.find(L"vortex://sbdel?") != std::wstring::npos, "page_sidebar_editor");
    auto sbItems = DefaultSidebarItems();
    check(st.SaveSidebar(sbItems) && st.LoadSidebar().size() == sbItems.size(), "storage_sidebar_roundtrip");
    check(st.SaveSidebar({}) && st.LoadSidebar().empty(), "storage_sidebar_empty_persists");
    DeleteFileW((tmpDir + L"\\sidebar.tsv").c_str());

    // Hotkeys roundtrip & formatting tests
    auto hk = DefaultHotkeys();
    hk[0].ctrl = true; hk[0].shift = true; hk[0].vk = 'K';
    check(SaveHotkeys(tmpDir, hk), "hotkeys_save");
    auto hk2 = LoadHotkeys(tmpDir);
    check(hk2[0].ctrl && hk2[0].shift && hk2[0].vk == 'K' && FormatHotkey(hk2[0]) == L"Ctrl+Shift+K", "hotkeys_roundtrip_format");
    DeleteFileW((tmpDir + L"\\hotkeys.tsv").c_str());

    // Per-site zoom roundtrip
    std::map<std::wstring, double> zm = {{L"youtube.com", 1.25}, {L"github.com", 0.9}};
    check(st.SaveZoomMap(zm) && st.LoadZoomMap().size() == 2 && std::abs(st.LoadZoomMap()[L"youtube.com"] - 1.25) < 0.01, "storage_zoom_roundtrip");

    // Portable export / import bundle roundtrip
    std::wstring bundlePath = tmpDir + L"\\test_bundle.vtx";
    check(st.ExportBundle(bundlePath), "storage_export_bundle");
    DeleteFileW((tmpDir + L"\\zoom.tsv").c_str());
    check(st.ImportBundle(bundlePath) && st.LoadZoomMap().size() == 2, "storage_export_import_bundle");
    DeleteFileW(bundlePath.c_str());
    DeleteFileW((tmpDir + L"\\zoom.tsv").c_str());

    sd.tabs[0].title = L"ACTIVE=Topic";
    st.SaveSession(sd);
    auto titled = st.LoadSession();
    check(titled.tabs.size() == 2 && titled.tabs[0].title == sd.tabs[0].title &&
          titled.activeIndex == 1, "title_ACTIVE");
    for (int i = 0; i < 3; ++i) {
        auto t = std::make_unique<Tab>();
        t->url = L"https://example.org/" + std::to_wstring(i);
        t->incognito = i == 1;
        g_tabs.push_back(std::move(t));
    }
    g_activeIdx = 2;
    SaveSessionNow();
    auto restored = st.LoadSession();
    check(restored.tabs.size() == 2 && restored.tabs[1].url == g_tabs[2]->url, "omit_private");
    check(restored.activeIndex == 1, "active_after_private");
    g_splitMode = true;
    g_splitIdx = 0;
    ActivateTab(0);
    check(g_splitMode && ActiveTab() == g_tabs[0].get() && SplitTab() == g_tabs[2].get(), "split_switch");
    ActivateTab(2);
    check(SplitTab() == g_tabs[0].get(), "split_switch_back");
    CloseTab(1);
    CloseTab(1);
    check(!g_splitMode && g_tabs.size() == 1, "split_close_to_one");
    g_tabs.clear();
    std::wstring large(8388609, L'x');
    check(st.SaveNotes(large) && st.LoadNotes() == large, "large_notes");
    check(!st.SaveNotes(std::wstring(Storage::MaxNoteChars + 1, L'x')) &&
          st.LoadNotes() == large, "notes_limit_preserves_previous");
    bms[0].title = L"News ===END=== test";
    st.SaveBookmarks(bms);
    st.ExportBundle(bundlePath);
    st.SaveBookmarks({});
    bool imported = st.ImportBundle(bundlePath);
    auto marked = st.LoadBookmarks();
    check(imported && marked.size() == 1 && marked[0].title == bms[0].title, "bundle_marker");
    check(st.LoadSidebar().size() == DefaultSidebarItems().size(), "default_sidebar_bundle");
    st.SaveSidebar({});
    st.ExportBundle(bundlePath);
    st.SaveSidebar(DefaultSidebarItems());
    check(st.ImportBundle(bundlePath) && st.LoadSidebar().empty(), "empty_sidebar_bundle");

    // Cleanup temp test files
    for (auto file : {L"session.tsv", L"sidebar.tsv", L"zoom.tsv", L"hotkeys.tsv", L"test_bundle.vtx"})
        DeleteFileW((tmpDir + L"\\" + file).c_str());
    DeleteFileW((tmpDir + L"\\settings.ini").c_str());
    DeleteFileW((tmpDir + L"\\bookmarks.tsv").c_str());
    DeleteFileW((tmpDir + L"\\notes.txt").c_str());
    RemoveDirectoryW(tmpDir.c_str());

    std::printf("SELFTEST_FAILS=%d\n", fails);
    outCode = (fails == 0) ? 0 : 1;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR cmdLine, int) {
    g_hInst = hInst;
    if (cmdLine && wcsstr(cmdLine, L"--selftest") != nullptr) {
        int code = 0;
        RunSelfTestAndExit(code);
        return code;
    }

    // Enable Per-Monitor DPI v2 dynamically if available
    if (HMODULE u32 = GetModuleHandleW(L"user32.dll")) {
        using SetDpiCtxFn = BOOL(WINAPI*)(HANDLE);
        auto fn = reinterpret_cast<SetDpiCtxFn>(reinterpret_cast<void*>(GetProcAddress(u32, "SetProcessDpiAwarenessContext")));
        if (fn) fn(reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-4)));
        else SetProcessDPIAware();
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    Gdiplus::GdiplusStartupInput gdiIn;
    if (Gdiplus::GdiplusStartup(&g_gdiToken, &gdiIn, nullptr) != Gdiplus::Ok) {
        return 1;
    }

    g_settings = g_storage.LoadSettings();
    ApplyThemeColors();
    EnableDarkMenus();
    g_bookmarks = g_storage.LoadBookmarks();
    g_history = g_storage.LoadHistory();
    g_sidebar = g_storage.LoadSidebar();
    g_hotkeys = LoadHotkeys(g_storage.Dir());
    g_zoomMap = g_storage.LoadZoomMap();
    g_zapret.dir = FindZapretDir(g_settings.zapretPath);
    g_zapret.found = !g_zapret.dir.empty();
    if (g_zapret.found && g_settings.zapretPath != g_zapret.dir) {
        g_settings.zapretPath = g_zapret.dir;
        g_storage.SaveSettings(g_settings);
    }
    ParseZapretResult(g_storage.Dir(), g_zapret);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hIconSm = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.lpszClassName = L"VortexBrowserWndClass";
    RegisterClassExW(&wc);

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int ww = std::min(WIN_W_DEF, sw - 40);
    int wh = std::min(WIN_H_DEF, sh - 60);
    int wx = (sw - ww) / 2;
    int wy = (sh - wh) / 2;

    g_hwnd = CreateWindowExW(
        g_settings.alwaysOnTop ? WS_EX_TOPMOST : 0,
        wc.lpszClassName, L"Vortex Browser",
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_CLIPCHILDREN,
        wx, wy, ww, wh, nullptr, nullptr, hInst, nullptr);

    if (!g_hwnd) {
        Gdiplus::GdiplusShutdown(g_gdiToken);
        CoUninitialize();
        return 1;
    }

    BOOL dark = TRUE;
    DwmSetWindowAttribute(g_hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    DWORD corner = DWMWCP_ROUND;
    DwmSetWindowAttribute(g_hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    ApplyAlpha();

    WNDCLASSEXW tipWc{};
    tipWc.cbSize = sizeof(tipWc);
    tipWc.lpfnWndProc = TipWndProc;
    tipWc.hInstance = hInst;
    tipWc.lpszClassName = L"VortexTooltipClass";
    RegisterClassExW(&tipWc);
    g_hwndTip = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
        tipWc.lpszClassName, L"", WS_POPUP,
        0, 0, 220, 48, g_hwnd, nullptr, hInst, nullptr);
    if (g_hwndTip) {
        DWORD tipCorner = DWMWCP_ROUND;
        DwmSetWindowAttribute(g_hwndTip, DWMWA_WINDOW_CORNER_PREFERENCE, &tipCorner, sizeof(tipCorner));
    }

    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    InitWebView2();

    // Non-blocking background update check from GitHub Releases
    HWND hMain = g_hwnd;
    std::thread([hMain]() {
        UpdateInfo info = CheckForUpdate();
        if (info.available && IsWindow(hMain)) {
            PostMessageW(hMain, WM_APP_UPDATE_READY, 0, reinterpret_cast<LPARAM>(new UpdateInfo(std::move(info))));
        }
    }).detach();

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (HandleShortcut(msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_wv2Dll) FreeLibrary(g_wv2Dll);
    Gdiplus::GdiplusShutdown(g_gdiToken);
    CoUninitialize();
    return static_cast<int>(msg.wParam);
}
