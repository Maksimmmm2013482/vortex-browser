#pragma once
#include <algorithm>
#include <cwctype>
#include <string>
#include <vector>

namespace Vortex {

inline std::wstring ToLowerAsciiW(std::wstring s) {
    for (auto& ch : s) {
        if (ch >= L'A' && ch <= L'Z') ch = static_cast<wchar_t>(ch - L'A' + L'a');
    }
    return s;
}

inline std::wstring ExtractHostW(const std::wstring& url) {
    std::wstring u = ToLowerAsciiW(url);
    size_t schemeEnd = u.find(L"://");
    size_t start = (schemeEnd == std::wstring::npos) ? 0 : schemeEnd + 3;
    // Skip userinfo if present
    size_t end = u.find_first_of(L"/?#:", start);
    if (end == std::wstring::npos) end = u.size();
    std::wstring host = u.substr(start, end - start);
    size_t at = host.rfind(L'@');
    if (at != std::wstring::npos) host = host.substr(at + 1);
    return host;
}

inline bool HostMatchesDomain(const std::wstring& host, const std::wstring& domain) {
    if (host == domain) return true;
    if (host.size() > domain.size() + 1) {
        size_t pos = host.size() - domain.size();
        if (host[pos - 1] == L'.' && host.compare(pos, domain.size(), domain) == 0) {
            return true;
        }
    }
    return false;
}

// Curated lightweight domain + path rule list inspired by EasyList / RuAdList / StevenBlack
inline const std::vector<std::wstring>& BlockedDomains() {
    static const std::vector<std::wstring> kDomains = {
        L"doubleclick.net",
        L"googlesyndication.com",
        L"googleadservices.com",
        L"adservice.google.com",
        L"adservice.google.ru",
        L"pagead2.googlesyndication.com",
        L"tpc.googlesyndication.com",
        L"fundingchoicesmessages.google.com",
        L"an.yandex.ru",
        L"mc.yandex.ru",
        L"yabs.yandex.ru",
        L"ads.yandex.ru",
        L"adfox.ru",
        L"ads.vk.com",
        L"r.mail.ru",
        L"top-fwz1.mail.ru",
        L"ad.mail.ru",
        L"trg.mail.ru",
        L"counter.yadro.ru",
        L"mgid.com",
        L"marketgid.com",
        L"directadvert.ru",
        L"relap.io",
        L"smi2.ru",
        L"smi24.net",
        L"trafmag.com",
        L"lentainform.com",
        L"taboola.com",
        L"outbrain.com",
        L"criteo.com",
        L"criteo.net",
        L"adnxs.com",
        L"pubmatic.com",
        L"rubiconproject.com",
        L"openx.net",
        L"casalemedia.com",
        L"scorecardresearch.com",
        L"quantserve.com",
        L"popads.net",
        L"popcash.net",
        L"propellerads.com",
        L"adsterra.com",
        L"highperformanceformat.com",
        L"exoclick.com",
        L"juicyads.com",
        L"trafficjunky.net",
        L"hotjar.com",
        L"clarity.ms",
        L"mc.webvisor.org",
        L"metrika.yandex.ru",
        L"google-analytics.com",
        L"googletagmanager.com",
        L"analytics.tiktok.com",
        L"connect.facebook.net",
        L"bat.bing.com",
        L"ads-twitter.com",
        L"amazon-adsystem.com",
        L"moatads.com",
        L"adsafeprotected.com",
        L"2mdn.net",
        L"imasdk.googleapis.com",
        L"admob.com",
        L"unityads.unity3d.com",
        L"applovin.com",
        L"vungle.com",
        L"bidswitch.net",
        L"smartadserver.com",
        L"yieldmo.com",
        L"medianet.com",
        L"teads.tv",
        L"rambler.ru.ad",
        L"begun.ru",
        L"rotaban.ru",
        L"gnezdo.ru",
        L"tizer.net",
        L"advmaker.net",
        L"actionpay.ru",
        L"admitad.com",
        L"cityads.com",
    };
    return kDomains;
}

    // Fast native WebView2 URL filter patterns (zero IPC overhead on normal traffic!)
inline std::vector<std::wstring> NativeAdBlockPatterns() {
    std::vector<std::wstring> patterns;
    patterns.reserve(BlockedDomains().size() + 6);
    for (const auto& dom : BlockedDomains()) {
        patterns.push_back(L"*://*." + dom + L"/*");
        patterns.push_back(L"*://" + dom + L"/*");
    }
    patterns.push_back(L"*://*.youtube.com/api/stats/ads*");
    patterns.push_back(L"*://*.youtube.com/pagead/*");
    patterns.push_back(L"*://*.vk.com/rtrg*");
    patterns.push_back(L"*://*.vkvideo.ru/rtrg*");
    return patterns;
}

inline bool ShouldBlockUrl(const std::wstring& url) {
    if (url.empty()) return false;
    std::wstring low = ToLowerAsciiW(url);
    if (low.rfind(L"http://", 0) != 0 && low.rfind(L"https://", 0) != 0) {
        return false;
    }
    std::wstring host = ExtractHostW(low);
    if (host.empty()) return false;

    for (const auto& dom : BlockedDomains()) {
        if (HostMatchesDomain(host, dom)) return true;
    }

    // Specific ad/telemetry paths on otherwise useful domains
    if (host == L"vk.com" || host == L"m.vk.com" || host == L"vkvideo.ru") {
        if (low.find(L"/rtrg") != std::wstring::npos ||
            low.find(L"/ads_light.php") != std::wstring::npos) {
            return true;
        }
    }
    if (host.find(L"youtube.com") != std::wstring::npos) {
        if (low.find(L"/api/stats/ads") != std::wstring::npos ||
            low.find(L"/pagead/") != std::wstring::npos ||
            low.find(L"/ptracking") != std::wstring::npos) {
            return true;
        }
    }
    if (low.find(L"/pagead/") != std::wstring::npos ||
        low.find(L"/adserver/") != std::wstring::npos) {
        return true;
    }
    return false;
}

// URL / Omnibox normalization
inline bool LooksLikeUrl(const std::wstring& raw) {
    if (raw.empty()) return false;
    if (raw.find(L' ') != std::wstring::npos) return false;
    std::wstring low = ToLowerAsciiW(raw);
    if (low.rfind(L"http://", 0) == 0 ||
        low.rfind(L"https://", 0) == 0 ||
        low.rfind(L"vortex://", 0) == 0 ||
        low.rfind(L"file://", 0) == 0 ||
        low.rfind(L"about:", 0) == 0) {
        return true;
    }
    if (low.rfind(L"localhost", 0) == 0) return true;
    // Has dot with reasonable TLD / IP
    size_t dot = low.find(L'.');
    if (dot != std::wstring::npos && dot > 0 && dot + 1 < low.size()) {
        return true;
    }
    return false;
}

inline std::wstring UrlEncodeW(const std::wstring& value) {
    // Convert UTF-16 to UTF-8 and percent-encode
    std::wstring out;
    std::string utf8;
    for (wchar_t wc : value) {
        unsigned int c = static_cast<unsigned int>(wc);
        if (c < 0x80) {
            utf8.push_back(static_cast<char>(c));
        } else if (c < 0x800) {
            utf8.push_back(static_cast<char>(0xC0 | (c >> 6)));
            utf8.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else {
            utf8.push_back(static_cast<char>(0xE0 | (c >> 12)));
            utf8.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            utf8.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        }
    }
    static const wchar_t* kHex = L"0123456789ABCDEF";
    for (unsigned char b : utf8) {
        if ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') ||
            (b >= '0' && b <= '9') || b == '-' || b == '_' || b == '.' || b == '~') {
            out.push_back(static_cast<wchar_t>(b));
        } else if (b == ' ') {
            out.push_back(L'+');
        } else {
            out.push_back(L'%');
            out.push_back(kHex[(b >> 4) & 0xF]);
            out.push_back(kHex[b & 0xF]);
        }
    }
    return out;
}

inline std::wstring TrimW(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

inline std::wstring ResolveOmniboxInput(const std::wstring& input, bool useYandex) {
    std::wstring s = TrimW(input);
    if (s.empty()) return L"vortex://home";
    std::wstring low = ToLowerAsciiW(s);
    if (low == L"vortex://home" || low == L"vortex://newtab") return L"vortex://home";
    if (low == L"vortex://bookmarks" || low == L"vortex://history" ||
        low == L"vortex://settings" || low == L"vortex://zapret" ||
        low == L"vortex://sidebar" || low == L"vortex://hotkeys" ||
        low == L"vortex://downloads" || low == L"vortex://incognito") return low;
    if (LooksLikeUrl(s)) {
        if (low.rfind(L"http://", 0) == 0 ||
            low.rfind(L"https://", 0) == 0 ||
            low.rfind(L"vortex://", 0) == 0 ||
            low.rfind(L"file://", 0) == 0 ||
            low.rfind(L"about:", 0) == 0) {
            return s;
        }
        return L"https://" + s;
    }
    std::wstring q = UrlEncodeW(s);
    if (useYandex) return L"https://yandex.ru/search/?text=" + q;
    return L"https://www.google.com/search?q=" + q;
}

} // namespace Vortex
