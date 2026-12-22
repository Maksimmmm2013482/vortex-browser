#pragma once
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>
#include "storage.hpp"

namespace Vortex {

struct ZapretStatus {
    bool found = false;
    bool running = false;
    bool checking = false;
    std::wstring dir;
    std::wstring activePreset;
    std::wstring summary = L"Не запущен";
    int ytMs = -1;
    int dsMs = -1;
};

inline bool DirExistsW(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return (a != INVALID_FILE_ATTRIBUTES) && ((a & FILE_ATTRIBUTE_DIRECTORY) != 0);
}

inline bool FileExistsW(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return (a != INVALID_FILE_ATTRIBUTES) && ((a & FILE_ATTRIBUTE_DIRECTORY) == 0);
}

inline std::wstring FindZapretDir(const std::wstring& savedPath = L"") {
    std::vector<std::wstring> candidates;
    if (!savedPath.empty()) candidates.push_back(savedPath);

    wchar_t prof[MAX_PATH] = {};
    if (GetEnvironmentVariableW(L"USERPROFILE", prof, MAX_PATH) > 0) {
        std::wstring u(prof);
        candidates.push_back(u + L"\\Desktop\\архив\\архив\\zapret-discord-youtube-2.0.0");
        candidates.push_back(u + L"\\Desktop\\zapret-discord-youtube-2.0.0");
        candidates.push_back(u + L"\\Desktop\\VortexBrowser\\zapret");
        candidates.push_back(u + L"\\Downloads\\zapret-discord-youtube-2.0.0");
        candidates.push_back(u + L"\\Downloads\\zapret");
    }
    candidates.push_back(L"C:\\zapret-discord-youtube-2.0.0");
    candidates.push_back(L"D:\\zapret-discord-youtube-2.0.0");

    for (const auto& c : candidates) {
        if (DirExistsW(c) && (FileExistsW(c + L"\\bin\\winws2.exe") || FileExistsW(c + L"\\bin\\winws.exe"))) {
            return c;
        }
    }
    return L"";
}

inline std::vector<std::wstring> ListZapretPresets(const std::wstring& dir) {
    std::vector<std::wstring> out;
    if (dir.empty()) return out;

    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((dir + L"\\general*.bat").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                out.emplace_back(fd.cFileName);
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }

    // Rank most reliable YouTube + Discord presets first
    auto rank = [](const std::wstring& name) -> int {
        if (name == L"general (ALT11).bat") return 1;
        if (name == L"general (ALT10).bat") return 2;
        if (name == L"general (ALT9).bat")  return 3;
        if (name == L"general (ALT6).bat")  return 4;
        if (name == L"general (ALT).bat")   return 5;
        if (name == L"general (FAKE TLS AUTO).bat")     return 6;
        if (name == L"general (FAKE TLS AUTO ALT).bat") return 7;
        if (name == L"general (SIMPLE FAKE).bat")       return 8;
        if (name == L"general (SIMPLE FAKE ALT).bat")   return 9;
        if (name == L"general.bat")                     return 10;
        if (name == L"general (ALT2).bat")  return 11;
        if (name == L"general (ALT3).bat")  return 12;
        if (name == L"general (ALT4).bat")  return 13;
        if (name == L"general (ALT5).bat")  return 14;
        if (name == L"general (ALT7).bat")  return 15;
        if (name == L"general (ALT8).bat")  return 16;
        if (name == L"general (EXP).bat")   return 17;
        return 50;
    };

    std::sort(out.begin(), out.end(), [&](const std::wstring& a, const std::wstring& b) {
        int ra = rank(a), rb = rank(b);
        if (ra != rb) return ra < rb;
        return a < b;
    });
    return out;
}

inline bool IsWinwsRunning() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            std::wstring n(pe.szExeFile);
            if (_wcsicmp(n.c_str(), L"winws2.exe") == 0 || _wcsicmp(n.c_str(), L"winws.exe") == 0) {
                found = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

inline std::wstring ZapretResultPath(const std::wstring& dataDir) {
    return dataDir + L"\\zapret_result.txt";
}

inline std::wstring ZapretScriptPath(const std::wstring& dataDir) {
    return dataDir + L"\\zapret_autopick.ps1";
}

inline std::wstring ZapretStopScriptPath(const std::wstring& dataDir) {
    return dataDir + L"\\zapret_stop.ps1";
}

inline bool WriteZapretAutoPickScript(const std::wstring& dataDir,
                                      const std::wstring& zapretDir,
                                      const std::wstring& preferredPreset) {
    auto presets = ListZapretPresets(zapretDir);
    if (presets.empty()) return false;

    // Move preferred preset to the front if present
    if (!preferredPreset.empty()) {
        auto it = std::find(presets.begin(), presets.end(), preferredPreset);
        if (it != presets.end()) {
            presets.erase(it);
            presets.insert(presets.begin(), preferredPreset);
        }
    }

    // Build preset list (cap at 12 fastest candidates so auto-pick finishes quickly)
    size_t maxTries = std::min<size_t>(presets.size(), 12);
    std::wostringstream listSs;
    for (size_t i = 0; i < maxTries; ++i) {
        if (i > 0) listSs << L",";
        listSs << L"'" << presets[i] << L"'";
    }

    std::wostringstream ps;
    ps << L"$ErrorActionPreference = 'SilentlyContinue'\r\n"
       << L"$zapDir = '" << zapretDir << L"'\r\n"
       << L"$resFile = '" << ZapretResultPath(dataDir) << L"'\r\n"
       << L"$presets = @(" << listSs.str() << L")\r\n"
       << L"function Test-Url([string]$u) {\r\n"
       << L"  $sw = [System.Diagnostics.Stopwatch]::StartNew()\r\n"
       << L"  try {\r\n"
       << L"    $code = (& curl.exe -s -o NUL -w '%{http_code}' -m 3 --connect-timeout 2 $u)\r\n"
       << L"    $sw.Stop()\r\n"
       << L"    if ($code -match '^(200|204|301|302|403|404)$') { return [int]$sw.ElapsedMilliseconds }\r\n"
       << L"  } catch {}\r\n"
       << L"  return -1\r\n"
       << L"}\r\n"
       << L"function Stop-Winws {\r\n"
       << L"  Get-Process -Name 'winws2','winws' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue\r\n"
       << L"  Start-Sleep -Milliseconds 350\r\n"
       << L"}\r\n"
       << L"function Write-Res([string]$state, [string]$preset, [int]$yt, [int]$ds, [string]$msg) {\r\n"
       << L"  $txt = \"state=$state`r`npreset=$preset`r`nyt=$yt`r`nds=$ds`r`nmsg=$msg`r`n\"\r\n"
       << L"  [System.IO.File]::WriteAllText($resFile, $txt, [System.Text.Encoding]::UTF8)\r\n"
       << L"}\r\n"
       << L"Write-Res 'checking' '' -1 -1 'Проверяем прямой доступ к YouTube и Discord...'\r\n"
       << L"$yt0 = Test-Url 'https://www.youtube.com/generate_204'\r\n"
       << L"$ds0 = Test-Url 'https://discord.com/api/v10/gateway'\r\n"
       << L"if ($yt0 -ge 0 -and $ds0 -ge 0) {\r\n"
       << L"  Write-Res 'direct' 'Прямой доступ' $yt0 $ds0 'YT и Discord уже работают без обхода'\r\n"
       << L"  exit 0\r\n"
       << L"}\r\n"
       << L"foreach ($p in $presets) {\r\n"
       << L"  $full = Join-Path $zapDir $p\r\n"
       << L"  if (-not (Test-Path $full)) { continue }\r\n"
       << L"  Write-Res 'checking' $p -1 -1 (\"Тестируем: \" + $p)\r\n"
       << L"  Stop-Winws\r\n"
       << L"  Start-Process -FilePath $full -WorkingDirectory $zapDir -WindowStyle Minimized\r\n"
       << L"  Start-Sleep -Milliseconds 2500\r\n"
       << L"  $yt = Test-Url 'https://www.youtube.com/generate_204'\r\n"
       << L"  $ds = Test-Url 'https://discord.com/api/v10/gateway'\r\n"
       << L"  if ($yt -ge 0 -and $ds -ge 0) {\r\n"
       << L"    Write-Res 'ok' $p $yt $ds (\"Работает: \" + $p)\r\n"
       << L"    exit 0\r\n"
       << L"  }\r\n"
       << L"}\r\n"
       << L"Write-Res 'fail' '' -1 -1 'Ни один пресет не дал стабильный YT + Discord'\r\n"
       << L"exit 1\r\n";

    // Write with UTF-8 BOM so PowerShell 5.1 reads Cyrillic paths cleanly!
    std::string utf8 = "\xEF\xBB\xBF" + WideToUtf8(ps.str());
    HANDLE h = CreateFileW(ZapretScriptPath(dataDir).c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
    CloseHandle(h);
    return ok && written == utf8.size();
}

inline bool LaunchZapretPreset(const std::wstring& dataDir,
                               const std::wstring& zapretDir,
                               const std::wstring& presetName) {
    if (zapretDir.empty() || presetName.empty()) return false;
    std::wstring fullPath = zapretDir + L"\\" + presetName;
    if (!FileExistsW(fullPath)) return false;

    std::wstring scriptPath = dataDir + L"\\zapret_run_one.ps1";
    std::wostringstream ps;
    ps << L"$ErrorActionPreference = 'SilentlyContinue'\r\n"
       << L"$zapDir = '" << zapretDir << L"'\r\n"
       << L"$full = '" << fullPath << L"'\r\n"
       << L"$resFile = '" << ZapretResultPath(dataDir) << L"'\r\n"
       << L"function Write-Res([string]$st, [int]$yt, [int]$ds, [string]$msg) {\r\n"
       << L"  $txt = \"state=$st`r`npreset=" << presetName << L"`r`nyt=$yt`r`nds=$ds`r`nmsg=$msg`r`n\"\r\n"
       << L"  [System.IO.File]::WriteAllText($resFile, $txt, [System.Text.Encoding]::UTF8)\r\n"
       << L"}\r\n"
       << L"function Test-Url([string]$u) {\r\n"
       << L"  $sw = [System.Diagnostics.Stopwatch]::StartNew()\r\n"
       << L"  try {\r\n"
       << L"    $code = (& curl.exe -s -o NUL -w '%{http_code}' -m 3 --connect-timeout 2 $u)\r\n"
       << L"    $sw.Stop()\r\n"
       << L"    if ($code -match '^(200|204|301|302|403|404)$') { return [int]$sw.ElapsedMilliseconds }\r\n"
       << L"  } catch {}\r\n"
       << L"  return -1\r\n"
       << L"}\r\n"
       << L"Get-Process -Name 'winws2','winws' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue\r\n"
       << L"Start-Sleep -Milliseconds 350\r\n"
       << L"Start-Process -FilePath $full -WorkingDirectory $zapDir -WindowStyle Minimized\r\n"
       << L"$ok = $false\r\n"
       << L"for ($i = 0; $i -lt 10; $i++) {\r\n"
       << L"  Start-Sleep -Milliseconds 500\r\n"
       << L"  if (Get-Process -Name 'winws2','winws' -ErrorAction SilentlyContinue) { $ok = $true; break }\r\n"
       << L"}\r\n"
       << L"if ($ok) {\r\n"
       << L"  Start-Sleep -Milliseconds 600\r\n"
       << L"  $yt = Test-Url 'https://www.youtube.com/generate_204'\r\n"
       << L"  $ds = Test-Url 'https://discord.com/api/v10/gateway'\r\n"
       << L"  Write-Res 'ok' $yt $ds 'Запущен: " << presetName << L"'\r\n"
       << L"} else {\r\n"
       << L"  Write-Res 'fail' -1 -1 'winws2.exe не запустился (проверьте права администратора или антивирус)'\r\n"
       << L"}\r\n";

    std::string utf8 = "\xEF\xBB\xBF" + WideToUtf8(ps.str());
    HANDLE h = CreateFileW(scriptPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
    CloseHandle(h);
    if (!ok || written != utf8.size()) return false;

    WriteUtf8File(ZapretResultPath(dataDir), L"state=checking\r\npreset=" + presetName + L"\r\nyt=-1\r\nds=-1\r\nmsg=Запускаем " + presetName + L"...\r\n");
    std::wstring args = L"-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + scriptPath + L"\"";
    HINSTANCE res = ShellExecuteW(nullptr, L"runas", L"powershell.exe", args.c_str(), zapretDir.c_str(), SW_HIDE);
    return reinterpret_cast<INT_PTR>(res) > 32;
}

inline bool LaunchZapretAutoPick(const std::wstring& dataDir,
                                 const std::wstring& zapretDir,
                                 const std::wstring& preferredPreset) {
    if (!WriteZapretAutoPickScript(dataDir, zapretDir, preferredPreset)) return false;
    // Clear previous result
    WriteUtf8File(ZapretResultPath(dataDir), L"state=checking\r\npreset=\r\nyt=-1\r\nds=-1\r\nmsg=Запуск подбора пресета...\r\n");

    std::wstring script = ZapretScriptPath(dataDir);
    std::wstring args = L"-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + script + L"\"";
    HINSTANCE res = ShellExecuteW(nullptr, L"runas", L"powershell.exe", args.c_str(), zapretDir.c_str(), SW_HIDE);
    return reinterpret_cast<INT_PTR>(res) > 32;
}

inline bool StopZapretElevated(const std::wstring& dataDir) {
    std::wstring stopScript = ZapretStopScriptPath(dataDir);
    std::wstring content = L"Get-Process -Name 'winws2','winws' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue\r\n";
    WriteUtf8File(stopScript, content);
    std::wstring args = L"-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + stopScript + L"\"";
    HINSTANCE res = ShellExecuteW(nullptr, L"runas", L"powershell.exe", args.c_str(), nullptr, SW_HIDE);
    WriteUtf8File(ZapretResultPath(dataDir), L"state=stopped\r\npreset=\r\nyt=-1\r\nds=-1\r\nmsg=Остановлен пользователем\r\n");
    return reinterpret_cast<INT_PTR>(res) > 32;
}

inline void ParseZapretResult(const std::wstring& dataDir, ZapretStatus& st) {
    std::wstring text = ReadUtf8File(ZapretResultPath(dataDir));
    st.running = IsWinwsRunning();
    if (text.empty()) {
        st.checking = false;
        return;
    }
    // Strip optional BOM
    if (!text.empty() && text[0] == 0xFEFF) text.erase(0, 1);

    std::wstring state;
    for (const auto& line : SplitLinesW(text)) {
        size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        std::wstring k = line.substr(0, eq);
        std::wstring v = line.substr(eq + 1);
        if (k == L"state") state = v;
        else if (k == L"preset") st.activePreset = v;
        else if (k == L"yt") st.ytMs = _wtoi(v.c_str());
        else if (k == L"ds") st.dsMs = _wtoi(v.c_str());
        else if (k == L"msg") st.summary = v;
    }
    st.checking = (state == L"checking");
}

} // namespace Vortex
