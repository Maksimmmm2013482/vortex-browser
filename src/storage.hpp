#pragma once
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace Vortex {

struct BookmarkItem {
    std::wstring title;
    std::wstring url;
};

struct HistoryItem {
    std::wstring title;
    std::wstring url;
    std::wstring timeStr;
};

struct SessionTab {
    std::wstring title;
    std::wstring url;
};

struct SidebarItem {
    std::wstring label; // 1-2 chars shown on left bar
    std::wstring title;
    std::wstring url;
};

struct DownloadItem {
    int id = 0;
    std::wstring fileName;
    std::wstring filePath;
    std::wstring url;
    long long received = 0;
    long long total = 0;
    int state = 0; // 0=downloading, 1=interrupted, 2=completed
    std::wstring timeStr;
};

inline std::vector<SidebarItem> DefaultSidebarItems() {
    return {
        {L"YT", L"YouTube", L"https://www.youtube.com"},
        {L"VK", L"VK Видео", L"https://vkvideo.ru"},
        {L"RP", L"Point RP", L"https://forum.point-rp.ru"},
        {L"TG", L"Telegram", L"https://web.telegram.org"},
        {L"GH", L"GitHub", L"https://github.com"},
        {L"AЯ", L"Перевод", L"https://translate.yandex.ru"},
    };
}

struct SessionData {
    int activeIndex = 0;
    std::vector<SessionTab> tabs;
};

struct Settings {
    bool adBlockEnabled = true;
    bool memorySaverEnabled = true;
    bool useYandexSearch = true;
    bool alwaysOnTop = false;
    bool restoreSession = true;
    int alphaPercent = 100; // slider 0..100 (window clamped >= 15% for safety)
    int sleepAfterMinutes = 5;
    std::wstring presetName = L"balanced"; // speed | balanced | quality | gaming
    std::wstring accentHex = L"#8b5cf6";
    std::wstring bgHex = L"#0f0f14";
    std::wstring bgImagePath;
    std::wstring zapretPath;
    std::wstring zapretPreset;
};

inline std::wstring GetDataDir() {
    wchar_t appData[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appData))) {
        std::wstring dir = std::wstring(appData) + L"\\VortexBrowser";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir;
    }
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    std::wstring p(exePath);
    size_t pos = p.find_last_of(L"\\/");
    std::wstring dir = (pos == std::wstring::npos ? L"." : p.substr(0, pos)) + L"\\data";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

inline std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), &out[0], len, nullptr, nullptr);
    return out;
}

inline std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &out[0], len);
    return out;
}

inline std::wstring SanitizeField(std::wstring s) {
    for (auto& ch : s) {
        if (ch == L'\t' || ch == L'\r' || ch == L'\n') ch = L' ';
    }
    return s;
}

inline std::wstring NowTimeStr() {
    std::time_t t = std::time(nullptr);
    std::tm tmBuf{};
    localtime_s(&tmBuf, &t);
    wchar_t buf[32] = {};
    wcsftime(buf, 32, L"%d.%m %H:%M", &tmBuf);
    return buf;
}

inline bool WriteUtf8File(const std::wstring& path, const std::wstring& content) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    std::string utf8 = WideToUtf8(content);
    DWORD written = 0;
    BOOL ok = TRUE;
    if (!utf8.empty()) {
        ok = WriteFile(h, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
    }
    CloseHandle(h);
    return ok && written == utf8.size();
}

inline std::wstring ReadUtf8File(const std::wstring& path, LONGLONG maxBytes = 8 * 1024 * 1024) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return L"";
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0 || sz.QuadPart > maxBytes) {
        CloseHandle(h);
        return L"";
    }
    std::string buf(static_cast<size_t>(sz.QuadPart), '\0');
    DWORD read = 0;
    BOOL ok = ReadFile(h, &buf[0], static_cast<DWORD>(sz.QuadPart), &read, nullptr);
    CloseHandle(h);
    if (!ok) return L"";
    buf.resize(read);
    return Utf8ToWide(buf);
}

inline std::vector<std::wstring> SplitLinesW(const std::wstring& text) {
    std::vector<std::wstring> lines;
    std::wistringstream iss(text);
    std::wstring line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

inline std::wstring EncodeFileAsDataUri(const std::wstring& path) {
    if (path.empty()) return L"";
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return L"";
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0 || sz.QuadPart > 8 * 1024 * 1024) {
        CloseHandle(h);
        return L"";
    }
    std::vector<unsigned char> buf(static_cast<size_t>(sz.QuadPart));
    DWORD read = 0;
    BOOL ok = ReadFile(h, buf.data(), static_cast<DWORD>(sz.QuadPart), &read, nullptr);
    CloseHandle(h);
    if (!ok || read == 0) return L"";
    buf.resize(read);

    // Detect MIME from extension
    std::wstring ext;
    size_t dot = path.rfind(L'.');
    if (dot != std::wstring::npos) {
        ext = path.substr(dot);
        for (auto& ch : ext) if (ch >= L'A' && ch <= L'Z') ch = static_cast<wchar_t>(ch - L'A' + L'a');
    }
    std::wstring mime = L"image/jpeg";
    if (ext == L".png") mime = L"image/png";
    else if (ext == L".webp") mime = L"image/webp";
    else if (ext == L".gif") mime = L"image/gif";
    else if (ext == L".bmp") mime = L"image/bmp";

    static const wchar_t* kB64 = L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::wstring out;
    out.reserve(mime.size() + 20 + ((buf.size() + 2) / 3) * 4);
    out += L"data:" + mime + L";base64,";
    for (size_t i = 0; i < buf.size(); i += 3) {
        unsigned int n = static_cast<unsigned int>(buf[i]) << 16;
        if (i + 1 < buf.size()) n |= static_cast<unsigned int>(buf[i + 1]) << 8;
        if (i + 2 < buf.size()) n |= static_cast<unsigned int>(buf[i + 2]);
        out.push_back(kB64[(n >> 18) & 63]);
        out.push_back(kB64[(n >> 12) & 63]);
        out.push_back((i + 1 < buf.size()) ? kB64[(n >> 6) & 63] : L'=');
        out.push_back((i + 2 < buf.size()) ? kB64[n & 63] : L'=');
    }
    return out;
}

class Storage {
public:
    explicit Storage(std::wstring baseDir = GetDataDir()) : m_dir(std::move(baseDir)) {
        CreateDirectoryW(m_dir.c_str(), nullptr);
    }

    const std::wstring& Dir() const { return m_dir; }

    Settings LoadSettings() const {
        Settings s;
        std::wstring text = ReadUtf8File(m_dir + L"\\settings.ini");
        for (const auto& line : SplitLinesW(text)) {
            size_t eq = line.find(L'=');
            if (eq == std::wstring::npos) continue;
            std::wstring k = line.substr(0, eq);
            std::wstring v = line.substr(eq + 1);
            if (k == L"adBlock") s.adBlockEnabled = (v != L"0");
            else if (k == L"memorySaver") s.memorySaverEnabled = (v != L"0");
            else if (k == L"useYandex") s.useYandexSearch = (v != L"0");
            else if (k == L"alwaysOnTop") s.alwaysOnTop = (v == L"1");
            else if (k == L"restoreSession") s.restoreSession = (v != L"0");
            else if (k == L"preset") s.presetName = v;
            else if (k == L"accentHex" && v.size() == 7 && v[0] == L'#') s.accentHex = v;
            else if (k == L"bgHex" && v.size() == 7 && v[0] == L'#') s.bgHex = v;
            else if (k == L"bgImage") s.bgImagePath = v;
            else if (k == L"alpha") {
                int a = _wtoi(v.c_str());
                if (a >= 0 && a <= 100) s.alphaPercent = a;
            } else if (k == L"sleepMin") {
                int m = _wtoi(v.c_str());
                if (m >= 1 && m <= 60) s.sleepAfterMinutes = m;
            } else if (k == L"zapretPath") {
                s.zapretPath = v;
            } else if (k == L"zapretPreset") {
                s.zapretPreset = v;
            }
        }
        return s;
    }

    bool SaveSettings(const Settings& s) const {
        std::wostringstream oss;
        oss << L"adBlock=" << (s.adBlockEnabled ? 1 : 0) << L"\r\n"
            << L"memorySaver=" << (s.memorySaverEnabled ? 1 : 0) << L"\r\n"
            << L"useYandex=" << (s.useYandexSearch ? 1 : 0) << L"\r\n"
            << L"alwaysOnTop=" << (s.alwaysOnTop ? 1 : 0) << L"\r\n"
            << L"restoreSession=" << (s.restoreSession ? 1 : 0) << L"\r\n"
            << L"preset=" << SanitizeField(s.presetName) << L"\r\n"
            << L"accentHex=" << SanitizeField(s.accentHex) << L"\r\n"
            << L"bgHex=" << SanitizeField(s.bgHex) << L"\r\n"
            << L"bgImage=" << SanitizeField(s.bgImagePath) << L"\r\n"
            << L"alpha=" << s.alphaPercent << L"\r\n"
            << L"sleepMin=" << s.sleepAfterMinutes << L"\r\n"
            << L"zapretPath=" << SanitizeField(s.zapretPath) << L"\r\n"
            << L"zapretPreset=" << SanitizeField(s.zapretPreset) << L"\r\n";
        return WriteUtf8File(m_dir + L"\\settings.ini", oss.str());
    }

    std::vector<BookmarkItem> LoadBookmarks() const {
        std::vector<BookmarkItem> items;
        std::wstring path = m_dir + L"\\bookmarks.tsv";
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
            // Seed with handy defaults ONLY on very first run
            items = {
                {L"YouTube", L"https://www.youtube.com"},
                {L"VK Видео", L"https://vkvideo.ru"},
                {L"Point RP Форум", L"https://forum.point-rp.ru"},
                {L"GitHub", L"https://github.com"},
                {L"Яндекс Переводчик", L"https://translate.yandex.ru"},
            };
            return items;
        }
        std::wstring text = ReadUtf8File(path);
        for (const auto& line : SplitLinesW(text)) {
            size_t t = line.find(L'\t');
            if (t == std::wstring::npos) continue;
            items.push_back({line.substr(0, t), line.substr(t + 1)});
        }
        return items;
    }

    bool SaveBookmarks(const std::vector<BookmarkItem>& items) const {
        std::wostringstream oss;
        for (const auto& it : items) {
            oss << SanitizeField(it.title) << L'\t' << SanitizeField(it.url) << L"\r\n";
        }
        return WriteUtf8File(m_dir + L"\\bookmarks.tsv", oss.str());
    }

    std::vector<HistoryItem> LoadHistory() const {
        std::vector<HistoryItem> items;
        std::wstring text = ReadUtf8File(m_dir + L"\\history.tsv");
        for (const auto& line : SplitLinesW(text)) {
            size_t t1 = line.find(L'\t');
            if (t1 == std::wstring::npos) continue;
            size_t t2 = line.find(L'\t', t1 + 1);
            if (t2 == std::wstring::npos) continue;
            items.push_back({line.substr(0, t1), line.substr(t1 + 1, t2 - t1 - 1), line.substr(t2 + 1)});
        }
        return items;
    }

    bool SaveHistory(const std::vector<HistoryItem>& items) const {
        std::wostringstream oss;
        size_t limit = std::min<size_t>(items.size(), 500);
        for (size_t i = 0; i < limit; ++i) {
            oss << SanitizeField(items[i].title) << L'\t'
                << SanitizeField(items[i].url) << L'\t'
                << SanitizeField(items[i].timeStr) << L"\r\n";
        }
        return WriteUtf8File(m_dir + L"\\history.tsv", oss.str());
    }

    static constexpr size_t MaxNoteChars = 16 * 1024 * 1024;
    std::wstring LoadNotes() const {
        // A UTF-16 code unit needs at most three bytes in UTF-8.
        return ReadUtf8File(m_dir + L"\\notes.txt", 3 * MaxNoteChars);
    }

    bool SaveNotes(const std::wstring& notes) const {
        return notes.size() <= MaxNoteChars && WriteUtf8File(m_dir + L"\\notes.txt", notes);
    }

    SessionData LoadSession() const {
        SessionData sd;
        std::wstring text = ReadUtf8File(m_dir + L"\\session.tsv");
        for (const auto& line : SplitLinesW(text)) {
            if (line.rfind(L"ACTIVE=", 0) == 0 && line.find(L'\t') == std::wstring::npos) {
                sd.activeIndex = _wtoi(line.substr(7).c_str());
                continue;
            }
            size_t t = line.find(L'\t');
            if (t == std::wstring::npos) continue;
            std::wstring title = line.substr(0, t);
            std::wstring url = line.substr(t + 1);
            if (!url.empty()) {
                sd.tabs.push_back({title.empty() ? url : title, url});
            }
        }
        if (sd.activeIndex < 0 || sd.activeIndex >= static_cast<int>(sd.tabs.size())) {
            sd.activeIndex = 0;
        }
        return sd;
    }

    bool SaveSession(const SessionData& sd) const {
        std::wostringstream oss;
        oss << L"ACTIVE=" << sd.activeIndex << L"\r\n";
        for (const auto& t : sd.tabs) {
            if (t.url.empty()) continue;
            oss << SanitizeField(t.title.empty() ? t.url : t.title) << L'\t' << SanitizeField(t.url) << L"\r\n";
        }
        return WriteUtf8File(m_dir + L"\\session.tsv", oss.str());
    }

    std::vector<SidebarItem> LoadSidebar() const {
        std::vector<SidebarItem> items;
        std::wstring path = m_dir + L"\\sidebar.tsv";
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
            return DefaultSidebarItems();
        }
        std::wstring text = ReadUtf8File(path);
        for (const auto& line : SplitLinesW(text)) {
            size_t t1 = line.find(L'\t');
            if (t1 == std::wstring::npos) continue;
            size_t t2 = line.find(L'\t', t1 + 1);
            if (t2 == std::wstring::npos) continue;
            items.push_back({line.substr(0, t1), line.substr(t1 + 1, t2 - t1 - 1), line.substr(t2 + 1)});
        }
        return items;
    }

    static std::wstring SerializeSidebar(const std::vector<SidebarItem>& items) {
        std::wostringstream oss;
        for (const auto& it : items) {
            if (it.url.empty()) continue;
            oss << SanitizeField(it.label) << L'\t'
                << SanitizeField(it.title) << L'\t'
                << SanitizeField(it.url) << L"\r\n";
        }
        return oss.str();
    }

    bool SaveSidebar(const std::vector<SidebarItem>& items) const {
        return WriteUtf8File(m_dir + L"\\sidebar.tsv", SerializeSidebar(items));
    }

    std::map<std::wstring, double> LoadZoomMap() const {
        std::map<std::wstring, double> m;
        std::wstring text = ReadUtf8File(m_dir + L"\\zoom.tsv");
        for (const auto& line : SplitLinesW(text)) {
            size_t t = line.find(L'\t');
            if (t == std::wstring::npos) continue;
            std::wstring host = line.substr(0, t);
            double z = _wtof(line.substr(t + 1).c_str());
            if (!host.empty() && z >= 0.25 && z <= 3.0) m[host] = z;
        }
        return m;
    }

    bool SaveZoomMap(const std::map<std::wstring, double>& m) const {
        std::wostringstream oss;
        for (const auto& kv : m) {
            oss << SanitizeField(kv.first) << L'\t' << kv.second << L"\r\n";
        }
        return WriteUtf8File(m_dir + L"\\zoom.tsv", oss.str());
    }

    // Portable single-file config export/import (no history/cookies/secrets)
    bool ExportBundle(const std::wstring& outPath) const {
        std::wostringstream oss;
        oss << L"VORTEX_BUNDLE_V1\r\n";
        const wchar_t* files[] = {L"settings.ini", L"sidebar.tsv", L"bookmarks.tsv", L"hotkeys.tsv", L"zoom.tsv"};
        for (const wchar_t* fn : files) {
            oss << L"===FILE:" << fn << L"===\r\n";
            oss << (std::wstring(fn) == L"sidebar.tsv" ? SerializeSidebar(LoadSidebar())
                                                       : ReadUtf8File(m_dir + L"\\" + fn)) << L"\r\n";
            oss << L"===END===\r\n";
        }
        return WriteUtf8File(outPath, oss.str());
    }

    bool ImportBundle(const std::wstring& inPath) const {
        std::wstring text = ReadUtf8File(inPath, 41 * 1024 * 1024);
        if (text.rfind(L"VORTEX_BUNDLE_V1", 0) != 0) return false;
        size_t pos = 0;
        int restored = 0;
        while ((pos = text.find(L"===FILE:", pos)) != std::wstring::npos) {
            size_t nameStart = pos + 8;
            size_t hdrEnd = text.find(L"===", nameStart);
            if (hdrEnd == std::wstring::npos) break;
            std::wstring fn = text.substr(nameStart, hdrEnd - nameStart);
            size_t dataStart = text.find(L'\n', hdrEnd);
            if (dataStart == std::wstring::npos) break;
            ++dataStart;
            // Only a complete delimiter line ends a section. Preserve embedded text in TSV fields.
            size_t endMark = dataStart;
            while (endMark < text.size()) {
                size_t nl = text.find(L'\n', endMark);
                size_t stop = nl == std::wstring::npos ? text.size() : nl;
                if (stop > endMark && text[stop - 1] == L'\r') --stop;
                if (text.compare(endMark, stop - endMark, L"===END===") == 0) break;
                if (nl == std::wstring::npos) return false;
                endMark = nl + 1;
            }
            if (endMark >= text.size()) return false;
            std::wstring data = text.substr(dataStart, endMark - dataStart);
            if (!data.empty() && data.back() == L'\n') data.pop_back();
            if (!data.empty() && data.back() == L'\r') data.pop_back();
            if (fn == L"settings.ini" || fn == L"sidebar.tsv" || fn == L"bookmarks.tsv" ||
                fn == L"hotkeys.tsv" || fn == L"zoom.tsv") {
                if (WriteUtf8File(m_dir + L"\\" + fn, data)) ++restored;
            }
            pos = endMark + 9;
        }
        return restored > 0;
    }

private:
    std::wstring m_dir;
};

} // namespace Vortex
