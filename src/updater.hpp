#pragma once
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include "storage.hpp"

namespace Vortex {

static constexpr const wchar_t* VORTEX_VERSION = L"1.5.0";
static constexpr const wchar_t* VORTEX_UPDATE_HOST = L"api.github.com";
static constexpr const wchar_t* VORTEX_UPDATE_PATH = L"/repos/Maksimmmm2013482/vortex-browser/releases/latest";

struct UpdateInfo {
    bool available = false;
    std::wstring tag;
    std::wstring downloadUrl;
};

inline std::vector<int> ParseVersionParts(const std::wstring& v) {
    std::vector<int> parts;
    size_t i = 0;
    while (i < v.size() && (v[i] == L'v' || v[i] == L'V' || v[i] == L' ')) ++i;
    int cur = 0;
    bool inNum = false;
    for (; i < v.size(); ++i) {
        wchar_t c = v[i];
        if (c >= L'0' && c <= L'9') {
            cur = cur * 10 + (c - L'0');
            inNum = true;
        } else if (c == L'.') {
            parts.push_back(inNum ? cur : 0);
            cur = 0;
            inNum = false;
        } else {
            break;
        }
    }
    if (inNum) parts.push_back(cur);
    while (parts.size() < 3) parts.push_back(0);
    return parts;
}

inline bool IsVersionNewer(const std::wstring& remoteTag, const std::wstring& localVer) {
    auto r = ParseVersionParts(remoteTag);
    auto l = ParseVersionParts(localVer);
    size_t n = std::max(r.size(), l.size());
    for (size_t i = 0; i < n; ++i) {
        int rv = (i < r.size()) ? r[i] : 0;
        int lv = (i < l.size()) ? l[i] : 0;
        if (rv != lv) return rv > lv;
    }
    return false;
}

inline std::string ExtractJsonString(const std::string& json, const std::string& key, size_t startPos = 0) {
    std::string needle = "\"" + key + "\"";
    size_t k = json.find(needle, startPos);
    if (k == std::string::npos) return {};
    size_t colon = json.find(':', k + needle.size());
    if (colon == std::string::npos) return {};
    size_t q1 = json.find('"', colon + 1);
    if (q1 == std::string::npos) return {};
    std::string out;
    for (size_t i = q1 + 1; i < json.size(); ++i) {
        if (json[i] == '\\' && i + 1 < json.size()) {
            out.push_back(json[i + 1]);
            ++i;
        } else if (json[i] == '"') {
            return out;
        } else {
            out.push_back(json[i]);
        }
    }
    return {};
}

inline UpdateInfo ParseLatestReleaseJson(const std::string& json, const std::wstring& currentVersion) {
    UpdateInfo info;
    std::string tag = ExtractJsonString(json, "tag_name");
    if (tag.empty()) return info;
    info.tag = Utf8ToWide(tag);
    if (!IsVersionNewer(info.tag, currentVersion)) return info;

    // Look for browser_download_url ending with Vortex.exe
    size_t pos = 0;
    while ((pos = json.find("\"browser_download_url\"", pos)) != std::string::npos) {
        std::string url = ExtractJsonString(json, "browser_download_url", pos);
        if (url.size() >= 10 && url.find("Vortex.exe") != std::string::npos) {
            info.downloadUrl = Utf8ToWide(url);
            info.available = true;
            return info;
        }
        pos += 22;
    }
    return info;
}

inline std::string HttpGetUtf8(const std::wstring& host, const std::wstring& path, DWORD timeoutMs = 5000) {
    std::string result;
    HINTERNET hSession = WinHttpOpen(L"VortexBrowser-Updater/1.3",
                                     WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return result;
    WinHttpSetTimeouts(hSession, timeoutMs, timeoutMs, timeoutMs, timeoutMs);

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (hConnect) {
        HINTERNET hReq = WinHttpOpenRequest(hConnect, L"GET", path.c_str(), nullptr,
                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (hReq) {
            WinHttpAddRequestHeaders(hReq, L"Accept: application/vnd.github+json\r\n", static_cast<DWORD>(-1), WINHTTP_ADDREQ_FLAG_ADD);
            if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hReq, nullptr)) {
                DWORD status = 0, sz = sizeof(status);
                WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
                if (status == 200) {
                    DWORD avail = 0;
                    while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0 && result.size() < 2 * 1024 * 1024) {
                        std::string chunk(avail, '\0');
                        DWORD read = 0;
                        if (WinHttpReadData(hReq, &chunk[0], avail, &read) && read > 0) {
                            chunk.resize(read);
                            result += chunk;
                        } else {
                            break;
                        }
                    }
                }
            }
            WinHttpCloseHandle(hReq);
        }
        WinHttpCloseHandle(hConnect);
    }
    WinHttpCloseHandle(hSession);
    return result;
}

inline UpdateInfo CheckForUpdate() {
    std::string body = HttpGetUtf8(VORTEX_UPDATE_HOST, VORTEX_UPDATE_PATH, 5000);
    if (body.empty()) return {};
    return ParseLatestReleaseJson(body, VORTEX_VERSION);
}

inline bool LaunchSelfUpdateScript(const std::wstring& downloadUrl) {
    wchar_t exePath[MAX_PATH] = {};
    if (!GetModuleFileNameW(nullptr, exePath, MAX_PATH)) return false;

    wchar_t tempDir[MAX_PATH] = {};
    if (!GetTempPathW(MAX_PATH, tempDir)) return false;

    std::wstring scriptPath = std::wstring(tempDir) + L"vortex_update.ps1";
    std::wstring newExe = std::wstring(tempDir) + L"Vortex_new.exe";
    DWORD pid = GetCurrentProcessId();

    std::wostringstream ps;
    ps << L"$ErrorActionPreference = 'SilentlyContinue'\r\n"
       << L"$url = '" << downloadUrl << L"'\r\n"
       << L"$newExe = '" << newExe << L"'\r\n"
       << L"$target = '" << exePath << L"'\r\n"
       << L"try {\r\n"
       << L"  Invoke-WebRequest -Uri $url -OutFile $newExe -UseBasicParsing -TimeoutSec 60\r\n"
       << L"} catch { exit 1 }\r\n"
       << L"if (-not (Test-Path $newExe)) { exit 1 }\r\n"
       << L"$len = (Get-Item $newExe).Length\r\n"
       << L"if ($len -lt 1000000) { Remove-Item $newExe -Force; exit 1 }\r\n"
       << L"$hdr = [System.IO.File]::ReadAllBytes($newExe)[0..1]\r\n"
       << L"if ($hdr[0] -ne 0x4D -or $hdr[1] -ne 0x5A) { Remove-Item $newExe -Force; exit 1 }\r\n"
       << L"try { Wait-Process -Id " << pid << L" -Timeout 10 } catch {}\r\n"
       << L"Start-Sleep -Milliseconds 400\r\n"
       << L"for ($i = 0; $i -lt 10; $i++) {\r\n"
       << L"  try { Copy-Item -Path $newExe -Destination $target -Force -ErrorAction Stop; break } catch { Start-Sleep -Milliseconds 400 }\r\n"
       << L"}\r\n"
       << L"Remove-Item $newExe -Force -ErrorAction SilentlyContinue\r\n"
       << L"Start-Process -FilePath $target\r\n";

    std::string utf8 = "\xEF\xBB\xBF" + WideToUtf8(ps.str());
    HANDLE h = CreateFileW(scriptPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
    CloseHandle(h);
    if (!ok || written != utf8.size()) return false;

    std::wstring args = L"-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + scriptPath + L"\"";
    HINSTANCE res = ShellExecuteW(nullptr, L"open", L"powershell.exe", args.c_str(), nullptr, SW_HIDE);
    return reinterpret_cast<INT_PTR>(res) > 32;
}

} // namespace Vortex
