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

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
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
static constexpr UINT WM_APP_UPDATE_READY = WM_APP + 42;

// Theme colors (calm minimalist obsidian + subtle violet accent)
static const Gdiplus::Color COL_BG(255, 15, 15, 20);
static const Gdiplus::Color COL_BAR(255, 19, 19, 26);
static const Gdiplus::Color COL_BAR2(255, 19, 19, 26);
static const Gdiplus::Color COL_CARD(255, 255, 255, 255); // unused for flat ghost buttons
static const Gdiplus::Color COL_CARD_HOV(32, 255, 255, 255);
static const Gdiplus::Color COL_TAB_ACT(30, 139, 92, 246);
static const Gdiplus::Color COL_TAB_IDLE(0, 0, 0, 0);
static const Gdiplus::Color COL_BORDER(28, 255, 255, 255);
static const Gdiplus::Color COL_ACCENT(255, 139, 92, 246);
static const Gdiplus::Color COL_ACCENT2(255, 167, 139, 250);
static const Gdiplus::Color COL_GOOD(255, 52, 211, 153);
static const Gdiplus::Color COL_WARN(255, 251, 191, 36);
static const Gdiplus::Color COL_DANGER(255, 248, 113, 113);
static const Gdiplus::Color COL_TEXT(255, 236, 236, 241);
static const Gdiplus::Color COL_MUTED(255, 139, 139, 156);

struct UiButton {
    RECT rc{};
    int id = 0;
    std::wstring label;
    std::wstring tooltip;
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
    bool canBack = false;
    bool canFwd = false;
    bool isInternal = true;
    std::chrono::steady_clock::time_point lastActive = std::chrono::steady_clock::now();

    ICoreWebView2Controller* controller = nullptr;
    ICoreWebView2* webview = nullptr;

    ~Tab() {
        if (controller) controller->Close();
        SafeRelease(webview);
        SafeRelease(controller);
    }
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

static std::vector<std::unique_ptr<Tab>> g_tabs;
static int g_nextTabId = 1;
static int g_activeIdx = -1;
static int g_splitIdx = -1;
static bool g_splitMode = false;
static bool g_notesOpen = false;
static bool g_gameMode = false;
static bool g_fullscreen = false;
static WINDOWPLACEMENT g_prevPlacement{};

static size_t g_blockedCount = 0;
static std::wstring g_statusText = L"Готов к работе • Быстрый режим WebView2";
static std::vector<UiButton> g_buttons;
static int g_hoverId = -1;
static bool g_notesDirty = false;
static bool g_internalOmniUpdate = false;

// Forward declarations
static void LayoutControls();
static void UpdateWebViewBounds();
static void RedrawChrome();
static void CreateTab(const std::wstring& url, bool switchTo = true);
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
static void ApplyMemoryTarget(Tab* tab, bool low);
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
    sd.activeIndex = (g_activeIdx >= 0 && g_activeIdx < static_cast<int>(g_tabs.size())) ? g_activeIdx : 0;
    for (const auto& t : g_tabs) {
        std::wstring u = t->url.empty() ? t->pendingUrl : t->url;
        if (u.empty() || u == L"about:blank" || u.rfind(L"data:", 0) == 0) u = L"vortex://home";
        sd.tabs.push_back({t->title.empty() ? u : t->title, u});
    }
    g_storage.SaveSession(sd);
}

static void RestoreSessionOrHome() {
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
        tab->sleeping = (static_cast<int>(i) != sd.activeIndex && !tab->isInternal);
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
    if (!tab || !tab->webview) return;
    if (tab->sleeping) {
        ICoreWebView2_3* wv3 = nullptr;
        if (SUCCEEDED(tab->webview->QueryInterface(__uuidof(ICoreWebView2_3), reinterpret_cast<void**>(&wv3))) && wv3) {
            wv3->Resume();
            wv3->Release();
        }
        tab->sleeping = false;
    }
    ApplyMemoryTarget(tab, g_gameMode);
    tab->lastActive = std::chrono::steady_clock::now();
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
        html = BuildSettingsPageHtml(g_settings, g_blockedCount);
    } else if (vortexUrl == L"vortex://zapret") {
        tab->title = L"Zapret 2.0";
        ParseZapretResult(g_storage.Dir(), g_zapret);
        html = BuildZapretPageHtml(g_zapret, ListZapretPresets(g_zapret.dir));
    } else {
        tab->title = L"Новая вкладка";
        html = BuildHomePageHtml(g_settings, g_blockedCount, g_tabs.size(), CountSleepingTabs(), GetProcessRamMb());
        tab->url = L"vortex://home";
        tab->pendingUrl = L"vortex://home";
    }
    tab->webview->NavigateToString(html.c_str());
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

    // NavigationStarting: intercept vortex:// links
    auto* navStart = new EventHandler2<ICoreWebView2NavigationStartingEventHandler,
                                       ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs*>(
        [tabId](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
            LPWSTR uri = nullptr;
            if (args && SUCCEEDED(args->get_Uri(&uri)) && uri) {
                std::wstring u(uri);
                CoTaskMemFree(uri);
                if (u.rfind(L"vortex://", 0) == 0) {
                    args->put_Cancel(TRUE);
                    for (const auto& t : g_tabs) {
                        if (t->id == tabId) {
                            RenderInternalPage(t.get(), u);
                            break;
                        }
                    }
                }
            }
            return S_OK;
        });
    tab->webview->add_NavigationStarting(navStart, &tok);
    navStart->Release();

    // SourceChanged
    auto* srcChanged = new EventHandler2<ICoreWebView2SourceChangedEventHandler,
                                         ICoreWebView2*, ICoreWebView2SourceChangedEventArgs*>(
        [tabId](ICoreWebView2* sender, ICoreWebView2SourceChangedEventArgs*) -> HRESULT {
            LPWSTR uri = nullptr;
            if (sender && SUCCEEDED(sender->get_Source(&uri)) && uri) {
                std::wstring u(uri);
                CoTaskMemFree(uri);
                if (u.rfind(L"data:", 0) == 0 || u == L"about:blank") return S_OK;
                for (const auto& t : g_tabs) {
                    if (t->id == tabId) {
                        t->isInternal = false;
                        t->url = u;
                        SaveSessionNow();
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
                        if (!t->isInternal) RecordHistory(t->title, t->url);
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

    tab->ready = true;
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
    g_env->CreateCoreWebView2Controller(g_hwnd, handler);
    handler->Release();
}

static void CreateTab(const std::wstring& url, bool switchTo) {
    auto tab = std::make_unique<Tab>();
    tab->id = g_nextTabId++;
    tab->pendingUrl = url.empty() ? L"vortex://home" : url;
    tab->url = tab->pendingUrl;
    tab->title = (tab->pendingUrl == L"vortex://home") ? L"Новая вкладка" : tab->pendingUrl;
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
        BYTE b = static_cast<BYTE>(g_settings.alphaPercent * 255 / 100);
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
            int mid = left + (right - left) / 2 - 2;
            RECT b{left, top, mid, bottom};
            t->controller->put_Bounds(b);
            t->controller->put_IsVisible(TRUE);
            t->controller->NotifyParentWindowPositionChanged();
        } else if (t.get() == spl) {
            int mid = left + (right - left) / 2 + 2;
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

    // Window buttons (top-right, minimalist)
    int wx = w - 8;
    g_buttons.push_back({{wx - 34, 5, wx, 31}, BTN_CLOSE, L"✕", L"Закрыть", false, true, false});
    wx -= 36;
    g_buttons.push_back({{wx - 34, 5, wx, 31}, BTN_MAX, L"□", L"Развернуть", false, false, false});
    wx -= 36;
    g_buttons.push_back({{wx - 34, 5, wx, 31}, BTN_MIN, L"─", L"Свернуть", false, false, false});
    wx -= 8;

    // Tabs area
    int tabStart = W_SIDEBAR + 6;
    int maxTabArea = std::max(120, wx - tabStart - 36);
    int nTabs = std::max(1, static_cast<int>(g_tabs.size()));
    int tabW = std::clamp(maxTabArea / nTabs - 4, 86, 200);
    int tx = tabStart;
    for (int i = 0; i < static_cast<int>(g_tabs.size()); ++i) {
        if (tx + tabW > wx - 34) break;
        std::wstring label = g_tabs[static_cast<size_t>(i)]->title;
        if (g_tabs[static_cast<size_t>(i)]->sleeping) label = L"☾ " + label;
        g_buttons.push_back({{tx, 5, tx + tabW, 31}, BTN_TAB_BASE + i, label, L"", i == g_activeIdx, false, i == g_splitIdx});
        g_buttons.push_back({{tx + tabW - 22, 8, tx + tabW - 4, 28}, BTN_TAB_CLOSE_BASE + i, L"×", L"Закрыть вкладку", false, true, false});
        tx += tabW + 4;
    }
    g_buttons.push_back({{tx + 2, 5, tx + 28, 31}, BTN_NEW_TAB, L"+", L"Новая вкладка (Ctrl+T)", false, false, false});

    // Toolbar buttons (flat, airy, minimal)
    int ty = H_TABBAR + 5;
    int th = 29;
    int x = W_SIDEBAR + 6;
    g_buttons.push_back({{x, ty, x + 28, ty + th}, BTN_BACK, L"←", L"Назад", false, false, false}); x += 30;
    g_buttons.push_back({{x, ty, x + 28, ty + th}, BTN_FWD, L"→", L"Вперёд", false, false, false}); x += 30;
    g_buttons.push_back({{x, ty, x + 28, ty + th}, BTN_RELOAD, L"↻", L"Обновить (F5)", false, false, false}); x += 30;
    g_buttons.push_back({{x, ty, x + 28, ty + th}, BTN_HOME, L"⌂", L"Домой", false, false, false}); x += 34;

    // Right toolbar action pills (compact, clean)
    int rx = w - 8;
    auto addRight = [&](int id, int bw, const std::wstring& lbl, bool active, bool accent = false) {
        g_buttons.push_back({{rx - bw, ty, rx, ty + th}, id, lbl, L"", active, false, accent});
        rx -= (bw + 3);
    };
    addRight(BTN_SETTINGS, 28, L"⚙", false);
    addRight(BTN_TOPMOST, 28, L"⌃", g_settings.alwaysOnTop, true);
    addRight(BTN_GAME_MODE, 28, L"⚡", g_gameMode, true);
    addRight(BTN_SLEEP_INACTIVE, 28, L"☾", false);
    addRight(BTN_SPLIT, 28, L"◫", g_splitMode, true);
    addRight(BTN_ZAPRET, 34, g_zapret.checking ? L"ZP" : L"ZP", g_zapret.running, g_zapret.checking);
    std::wstring abLabel = L"AB";
    addRight(BTN_ADBLOCK, 34, abLabel, g_settings.adBlockEnabled, false);
    addRight(BTN_STAR, 28, IsBookmarked(ActiveTab() ? ActiveTab()->url : L"") ? L"★" : L"☆",
             IsBookmarked(ActiveTab() ? ActiveTab()->url : L""));

    // Omnibox positioned cleanly between left nav and right icons
    int omniW = std::max(140, rx - x - 8);
    if (g_editOmni) {
        ShowWindow(g_editOmni, g_fullscreen ? SW_HIDE : SW_SHOW);
        SetWindowPos(g_editOmni, nullptr, x + 12, ty + 5, omniW - 24, th - 10, SWP_NOZORDER);
    }

    // Sidebar icons (clean ghost icons, no boxy clutter)
    int sy = H_TOP + 8;
    auto addSb = [&](int id, const wchar_t* lbl, bool active = false) {
        g_buttons.push_back({{6, sy, W_SIDEBAR - 6, sy + 32}, id, lbl, L"", active, false, false});
        sy += 36;
    };
    addSb(SB_YT, L"YT");
    addSb(SB_VK, L"VK");
    addSb(SB_RP, L"RP");
    addSb(SB_TG, L"TG");
    addSb(SB_GH, L"GH");
    addSb(SB_TRANS, L"AЯ");

    int botY = h - H_STATUS - 38;
    auto addSbBot = [&](int id, const wchar_t* lbl, bool active = false) {
        g_buttons.push_back({{6, botY, W_SIDEBAR - 6, botY + 32}, id, lbl, L"", active, false, false});
        botY -= 36;
    };
    addSbBot(SB_HISTORY, L"ИС");
    addSbBot(SB_BOOKMARKS, L"★");
    addSbBot(SB_NOTES, L"ЗМ", g_notesOpen);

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
                    Gdiplus::SolidBrush brC(isHover ? COL_TEXT : COL_MUTED);
                    g.DrawString(b.label.c_str(), -1, &fBtn,
                                 Gdiplus::RectF(static_cast<float>(b.rc.left), static_cast<float>(b.rc.top),
                                                static_cast<float>(b.rc.right - b.rc.left), static_cast<float>(b.rc.bottom - b.rc.top)),
                                 &sfCenter, &brC);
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
                Gdiplus::SolidBrush brText(textCol);
                Gdiplus::RectF tr(static_cast<float>(b.rc.left + (isTab ? 10 : 2)),
                                  static_cast<float>(b.rc.top),
                                  static_cast<float>((b.rc.right - b.rc.left) - (isTab ? 32 : 4)),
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
        case BTN_SETTINGS: NavigateTab(ActiveTab(), L"vortex://settings"); break;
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
        wchar_t buf[2048] = {};
        GetWindowTextW(hwnd, buf, 2048);
        NavigateTab(ActiveTab(), buf);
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

            SetTimer(hwnd, TIMER_MEM_CHECK, 30000, nullptr);
            SetTimer(hwnd, TIMER_NOTES_SAVE, 2500, nullptr);
            SetTimer(hwnd, TIMER_ZAPRET_POLL, 2000, nullptr);
            return 0;
        }
        case WM_COMMAND: {
            if (LOWORD(wp) == IDC_NOTES_EDIT && HIWORD(wp) == EN_CHANGE) {
                g_notesDirty = true;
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
            int x = GET_X_LPARAM(lp);
            int y = GET_Y_LPARAM(lp);
            int hid = HitTestButton(x, y);
            if (hid != g_hoverId) {
                g_hoverId = hid;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int x = GET_X_LPARAM(lp);
            int y = GET_Y_LPARAM(lp);
            int hid = HitTestButton(x, y);
            if (hid != -1) {
                HandleButtonClick(hid);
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
                auto now = std::chrono::steady_clock::now();
                for (const auto& t : g_tabs) {
                    if (t.get() == ActiveTab() || t.get() == SplitTab() || t->sleeping || t->isInternal) continue;
                    auto mins = std::chrono::duration_cast<std::chrono::minutes>(now - t->lastActive).count();
                    if (mins >= g_settings.sleepAfterMinutes) {
                        SuspendTab(t.get());
                    }
                }
            } else if (wp == TIMER_NOTES_SAVE && g_notesDirty && g_editNotes) {
                int len = GetWindowTextLengthW(g_editNotes);
                std::wstring buf(static_cast<size_t>(len), L'\0');
                if (len > 0) GetWindowTextW(g_editNotes, &buf[0], len + 1);
                g_storage.SaveNotes(buf);
                g_notesDirty = false;
            } else if (wp == TIMER_STATUS_REFRESH) {
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (wp == TIMER_ZAPRET_POLL) {
                bool prevRun = g_zapret.running;
                bool prevChk = g_zapret.checking;
                std::wstring prevPre = g_zapret.activePreset;
                ParseZapretResult(g_storage.Dir(), g_zapret);
                if (!g_zapret.activePreset.empty() && g_zapret.activePreset != g_settings.zapretPreset &&
                    g_zapret.activePreset != L"Прямой доступ") {
                    g_settings.zapretPreset = g_zapret.activePreset;
                    g_storage.SaveSettings(g_settings);
                }
                if (prevRun != g_zapret.running || prevChk != g_zapret.checking || prevPre != g_zapret.activePreset) {
                    if (!g_zapret.checking && !g_zapret.summary.empty() && prevChk) {
                        ShowStatus(L"Zapret: " + g_zapret.summary);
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
        case WM_CLOSE: {
            SaveSessionNow();
            if (g_notesDirty && g_editNotes) {
                int len = GetWindowTextLengthW(g_editNotes);
                std::wstring buf(static_cast<size_t>(len), L'\0');
                if (len > 0) GetWindowTextW(g_editNotes, &buf[0], len + 1);
                g_storage.SaveNotes(buf);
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
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    WPARAM k = msg.wParam;

    if (k == VK_F9) { ToggleAlwaysOnTop(); return true; }
    if (k == VK_F11) { ToggleFullscreen(); return true; }
    if (k == VK_F5 || (ctrl && k == 'R')) { HandleButtonClick(BTN_RELOAD); return true; }
    if (alt && k == VK_LEFT) { HandleButtonClick(BTN_BACK); return true; }
    if (alt && k == VK_RIGHT) { HandleButtonClick(BTN_FWD); return true; }
    if (ctrl && k == 'T') { CreateTab(L"vortex://home", true); return true; }
    if (ctrl && k == 'W') { CloseTab(g_activeIdx); return true; }
    if (ctrl && k == VK_TAB) {
        if (!g_tabs.empty()) ActivateTab((g_activeIdx + 1) % static_cast<int>(g_tabs.size()));
        return true;
    }
    if (ctrl && k == 'L') {
        SetFocus(g_editOmni);
        SendMessageW(g_editOmni, EM_SETSEL, 0, -1);
        return true;
    }
    if (ctrl && k == 'D') { BookmarkCurrentTab(); return true; }
    if (ctrl && k == 'H') { NavigateTab(ActiveTab(), L"vortex://history"); return true; }
    if (ctrl && k == 'B') { NavigateTab(ActiveTab(), L"vortex://bookmarks"); return true; }
    if (ctrl && k == 'N') { ToggleNotesPanel(); return true; }
    if (ctrl && shift && k == 'S') { ToggleSplitMode(); return true; }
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
    std::wstring tmpDir = g_storage.Dir() + L"\\_selftest_tmp";
    Storage st(tmpDir);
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
    check(IsVersionNewer(L"v1.4.0", L"1.3.0"), "updater_newer_minor");
    check(!IsVersionNewer(L"v1.3.0", L"1.3.0"), "updater_same_version");
    check(!IsVersionNewer(L"v1.2.9", L"1.3.0"), "updater_older_version");
    std::string mockJson = R"({"tag_name":"v1.4.0","assets":[{"browser_download_url":"https://github.com/Maksimmmm2013482/vortex-browser/releases/download/v1.4.0/Vortex.exe"}]})";
    auto ui = ParseLatestReleaseJson(mockJson, L"1.3.0");
    check(ui.available && ui.tag == L"v1.4.0" && ui.downloadUrl.find(L"Vortex.exe") != std::wstring::npos, "updater_parse_release");

    // Cleanup temp test files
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
    g_bookmarks = g_storage.LoadBookmarks();
    g_history = g_storage.LoadHistory();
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
