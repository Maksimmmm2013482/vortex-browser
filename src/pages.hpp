#pragma once
#include <sstream>
#include <string>
#include <vector>
#include "storage.hpp"
#include "zapret.hpp"

namespace Vortex {

inline std::wstring HtmlEscape(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size());
    for (wchar_t c : s) {
        switch (c) {
            case L'&': out += L"&amp;"; break;
            case L'<': out += L"&lt;"; break;
            case L'>': out += L"&gt;"; break;
            case L'"': out += L"&quot;"; break;
            case L'\'': out += L"&#39;"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

inline bool IsVideoBgPath(const std::wstring& path) {
    size_t dot = path.rfind(L'.');
    if (dot == std::wstring::npos) return false;
    std::wstring ext = path.substr(dot);
    for (auto& ch : ext) if (ch >= L'A' && ch <= L'Z') ch = static_cast<wchar_t>(ch - L'A' + L'a');
    return ext == L".mp4" || ext == L".webm" || ext == L".mov" || ext == L".m4v";
}

inline std::wstring FilePathToUrl(const std::wstring& path) {
    std::wstring u = L"file:///";
    for (wchar_t ch : path) u.push_back(ch == L'\\' ? L'/' : ch);
    return u;
}

inline std::wstring BuildVideoBgMarkup(const Settings* s) {
    if (!s || s->bgImagePath.empty() || !IsVideoBgPath(s->bgImagePath)) return L"";
    if (GetFileAttributesW(s->bgImagePath.c_str()) == INVALID_FILE_ATTRIBUTES) return L"";
    return L"<video class='vx-bg-vid' src='" + FilePathToUrl(s->bgImagePath) +
           L"' autoplay loop muted playsinline></video><div class='vx-bg-scrim'></div>";
}

inline std::wstring BasePageCss(const Settings* s = nullptr) {
    std::wstring accent = (s && s->accentHex.size() == 7) ? s->accentHex : L"#8b5cf6";
    std::wstring bgHex = (s && s->bgHex.size() == 7) ? s->bgHex : L"#0f0f14";
    std::wstring bgCss = bgHex;
    if (s && !s->bgImagePath.empty() && !IsVideoBgPath(s->bgImagePath) &&
        GetFileAttributesW(s->bgImagePath.c_str()) != INVALID_FILE_ATTRIBUTES) {
        bgCss = L"linear-gradient(rgba(10,10,16,0.52), rgba(10,10,16,0.64)), url('" +
                FilePathToUrl(s->bgImagePath) + L"') center/cover fixed no-repeat " + bgHex;
    }
    return L"\n* { box-sizing: border-box; margin: 0; padding: 0; }\n"
           L":root {\n"
           L"  --bg: " + bgHex + L";\n"
           L"  --card: rgba(18, 18, 26, 0.72);\n"
           L"  --card-hover: rgba(30, 30, 44, 0.85);\n"
           L"  --border: rgba(255, 255, 255, 0.10);\n"
           L"  --accent: " + accent + L";\n"
           L"  --accent2: " + accent + L";\n"
           L"  --text: #ececf1;\n"
           L"  --muted: #9898aa;\n"
           L"  --good: #34d399;\n"
           L"}\n"
           L"html, body {\n"
           L"  min-height: 100vh;\n"
           L"  background: " + bgCss + L";\n"
           L"  color: var(--text);\n"
           L"  font-family: 'Segoe UI', system-ui, -apple-system, sans-serif;\n"
           L"  padding: 24px 32px;\n"
           L"}\n" +
           LR"(
::-webkit-scrollbar { width: 6px; height: 6px; }
::-webkit-scrollbar-track { background: transparent; }
::-webkit-scrollbar-thumb { background: rgba(255,255,255,0.18); border-radius: 999px; }
::-webkit-scrollbar-thumb:hover { background: rgba(255,255,255,0.32); }
.vx-bg-vid { position: fixed; inset: 0; width: 100vw; height: 100vh; object-fit: cover; z-index: -2; pointer-events: none; }
.vx-bg-scrim { position: fixed; inset: 0; background: linear-gradient(rgba(10,10,16,0.48), rgba(10,10,16,0.62)); z-index: -1; pointer-events: none; }
a { color: inherit; text-decoration: none; }
.wrap { max-width: 960px; margin: 0 auto; }
.badge {
  display: inline-flex; align-items: center; gap: 6px;
  background: rgba(255,255,255,0.06);
  border: 1px solid var(--border);
  border-radius: 999px;
  padding: 6px 14px;
  font-size: 12px;
  color: var(--text);
}
.dot { width: 8px; height: 8px; border-radius: 50%; background: var(--good); box-shadow: 0 0 8px var(--good); }
.search-box {
  display: flex; align-items: center; gap: 10px;
  background: var(--card);
  border: 1px solid var(--border);
  border-radius: 14px;
  padding: 6px 8px 6px 16px;
  backdrop-filter: blur(12px);
}
.search-box:focus-within { border-color: var(--accent); }
.search-box input {
  flex: 1; background: transparent; border: none; outline: none;
  color: var(--text); font-size: 15px; padding: 7px 0;
}
.search-box input::placeholder { color: var(--muted); }
.btn {
  background: var(--accent);
  color: #fff; border: none; border-radius: 10px;
  padding: 8px 18px; font-weight: 600; font-size: 13px; cursor: pointer;
}
.btn:hover { opacity: 0.9; }
.btn-ghost {
  background: rgba(255,255,255,0.05); border: 1px solid var(--border); color: var(--text);
  border-radius: 10px; padding: 7px 14px; font-size: 12.5px; cursor: pointer;
}
.btn-ghost:hover { background: var(--card-hover); border-color: var(--accent); }
.grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(140px, 1fr)); gap: 14px; }
.tile {
  display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 10px;
  background: var(--card); border: 1px solid var(--border);
  border-radius: 16px; padding: 16px 10px; transition: .12s ease;
}
.tile:hover { transform: translateY(-2px); background: var(--card-hover); border-color: var(--accent); }
.icon {
  width: 42px; height: 42px; border-radius: 12px;
  display: flex; align-items: center; justify-content: center;
  font-weight: 700; font-size: 13px; color: #fff;
}
.tile-name { font-size: 12px; color: var(--muted); text-align: center; }
.list-card {
  background: var(--card); border: 1px solid var(--border);
  border-radius: 14px; padding: 13px 16px; margin-bottom: 9px;
  display: flex; justify-content: space-between; align-items: center; gap: 14px;
  backdrop-filter: blur(10px);
}
.list-card:hover { background: var(--card-hover); border-color: rgba(255,255,255,0.18); }
.url { color: var(--muted); font-size: 12px; word-break: break-all; margin-top: 2px; }
)";
}

inline std::wstring BuildHomePageHtml(const Settings& s, size_t blockedCount, size_t tabCount, size_t sleepingCount, size_t ramMb) {
    std::wostringstream o;
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'>"
      << L"<title>Новая вкладка</title><style>" << BasePageCss(&s)
      << LR"(
.center {
  min-height: calc(100vh - 48px);
  display: flex; flex-direction: column; align-items: center; justify-content: center;
  gap: 28px;
}
.clock { font-size: 72px; font-weight: 300; letter-spacing: -3px; line-height: 1; color: #f4f4f7; text-shadow: 0 2px 16px rgba(0,0,0,0.45); }
.date { margin-top: 8px; color: #d4d4df; font-size: 13px; text-align: center; text-shadow: 0 1px 8px rgba(0,0,0,0.45); }
.search-box {
  width: 100%; max-width: 540px;
  display: flex; align-items: center; gap: 10px;
  background: rgba(18,18,26,0.72);
  border: 1px solid rgba(255,255,255,0.12);
  border-radius: 14px;
  padding: 6px 8px 6px 16px;
  backdrop-filter: blur(14px);
}
.search-box:focus-within { border-color: var(--accent); background: rgba(24,24,34,0.86); }
.search-box input { font-size: 14px; padding: 7px 0; }
.btn { background: var(--accent); border-radius: 10px; padding: 8px 16px; font-size: 13px; font-weight: 500; }
.tiles { display: flex; flex-wrap: wrap; justify-content: center; gap: 12px; max-width: 640px; }
.tile {
  width: 84px; padding: 14px 8px; border-radius: 14px; gap: 8px;
  background: transparent; border: 1px solid transparent;
}
.tile:hover { background: var(--card-hover); border-color: var(--border); transform: translateY(-2px); }
.icon { width: 42px; height: 42px; border-radius: 12px; font-size: 13px; font-weight: 700; box-shadow: none; }
.tile-name { font-size: 12px; font-weight: 400; color: var(--muted); }
.tile:hover .tile-name { color: var(--text); }
.meta {
  display: flex; gap: 16px; font-size: 11.5px; color: #6e6e80; margin-top: 6px;
}
.meta a:hover { color: var(--accent2); }
)"
      << L"</style></head><body>" << BuildVideoBgMarkup(&s) << L"<div class='center'>"
      << L"<div><div class='clock' id='clk'>--:--</div><div class='date' id='dt'></div></div>"
      << L"<form class='search-box' onsubmit='return go()'>"
      << L"<input id='q' autofocus placeholder='Поиск в " << (s.useYandexSearch ? L"Яндексе" : L"Google")
      << L" или URL…' />"
      << L"<button class='btn' type='submit'>→</button>"
      << L"</form>"
      << L"<div class='tiles'>"
      << L"<a class='tile' href='https://www.youtube.com'><div class='icon' style='background:#b91c1c'>YT</div><div class='tile-name'>YouTube</div></a>"
      << L"<a class='tile' href='https://vkvideo.ru'><div class='icon' style='background:#1d4ed8'>VK</div><div class='tile-name'>VK Видео</div></a>"
      << L"<a class='tile' href='https://forum.point-rp.ru'><div class='icon' style='background:#6d28d9'>RP</div><div class='tile-name'>Point RP</div></a>"
      << L"<a class='tile' href='https://web.telegram.org'><div class='icon' style='background:#0284c7'>TG</div><div class='tile-name'>Telegram</div></a>"
      << L"<a class='tile' href='https://translate.yandex.ru'><div class='icon' style='background:#b45309'>AЯ</div><div class='tile-name'>Перевод</div></a>"
      << L"<a class='tile' href='https://github.com'><div class='icon' style='background:#27272a'>GH</div><div class='tile-name'>GitHub</div></a>"
      << L"</div>"
      << L"<div class='meta'>"
      << L"<span>VORTEX BROWSER · " << blockedCount << L" забл.</span>"
      << L"<span>вкладок: " << tabCount << L" (спят: " << sleepingCount << L")</span>"
      << L"<span>оболочка: " << ramMb << L" МБ</span>"
      << L"<a href='vortex://zapret'>zapret: " << (s.zapretPreset.empty() ? L"авто" : HtmlEscape(s.zapretPreset)) << L"</a>"
      << L"</div></div>"
      << L"<script>"
      << L"function upd(){const d=new Date();"
      << L"document.getElementById('clk').textContent=d.toLocaleTimeString('ru-RU',{hour:'2-digit',minute:'2-digit'});"
      << L"document.getElementById('dt').textContent=d.toLocaleDateString('ru-RU',{weekday:'long',day:'numeric',month:'long'});}"
      << L"upd();setInterval(upd,1000);"
      << L"function go(){let v=document.getElementById('q').value.trim();if(!v)return false;"
      << L"if(/^https?:\\/\\//i.test(v)){location.href=v;return false;}"
      << L"if(!v.includes(' ')&&v.includes('.')){location.href='https://'+v;return false;}"
      << L"location.href='" << (s.useYandexSearch ? L"https://yandex.ru/search/?text=" : L"https://www.google.com/search?q=")
      << L"'+encodeURIComponent(v);return false;}"
      << L"</script></body></html>";
    return o.str();
}

inline std::wstring BuildBookmarksPageHtml(const std::vector<BookmarkItem>& items) {
    std::wostringstream o;
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'><title>Закладки</title><style>"
      << BasePageCss() << L"</style></head><body><div class='wrap'>"
      << L"<div style='display:flex;justify-content:space-between;align-items:center;margin-bottom:20px'>"
      << L"<h1 style='font-size:26px'>★ Закладки</h1>"
      << L"<span class='badge'>Всего: " << items.size() << L"</span></div>";
    if (items.empty()) {
        o << L"<div class='list-card'>Пока нет закладок. Нажмите <b>Ctrl+D</b> на любой странице.</div>";
    } else {
        for (const auto& it : items) {
            o << L"<a class='list-card' href='" << HtmlEscape(it.url) << L"'><div><div style='font-weight:600'>"
              << HtmlEscape(it.title) << L"</div><div class='url'>" << HtmlEscape(it.url)
              << L"</div></div><span class='btn-ghost'>Открыть</span></a>";
        }
    }
    o << L"</div></body></html>";
    return o.str();
}

inline std::wstring BuildHistoryPageHtml(const std::vector<HistoryItem>& items) {
    std::wostringstream o;
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'><title>История</title><style>"
      << BasePageCss() << L"</style></head><body><div class='wrap'>"
      << L"<div style='display:flex;justify-content:space-between;align-items:center;margin-bottom:20px'>"
      << L"<h1 style='font-size:26px'>⏱ История просмотров</h1>"
      << L"<span class='badge'>Записей: " << items.size() << L"</span></div>";
    if (items.empty()) {
        o << L"<div class='list-card'>История пока пуста.</div>";
    } else {
        size_t limit = std::min<size_t>(items.size(), 150);
        for (size_t i = 0; i < limit; ++i) {
            const auto& it = items[i];
            o << L"<a class='list-card' href='" << HtmlEscape(it.url) << L"'><div><div style='font-weight:600'>"
              << HtmlEscape(it.title) << L"</div><div class='url'>" << HtmlEscape(it.url)
              << L"</div></div><span class='badge'>" << HtmlEscape(it.timeStr) << L"</span></a>";
        }
    }
    o << L"</div></body></html>";
    return o.str();
}

inline std::wstring BuildSettingsPageHtml(const Settings& s, size_t blockedCount, bool gameMode) {
    auto sw = [](const std::wstring& href, bool on) -> std::wstring {
        return L"<a class='tgl" + std::wstring(on ? L" on" : L"") + L"' href='" + href + L"'><span class='knob'></span></a>";
    };
    auto chip = [](const std::wstring& href, const std::wstring& lbl, bool active) -> std::wstring {
        return L"<a class='chip" + std::wstring(active ? L" on" : L"") + L"' href='" + href + L"'>" + lbl + L"</a>";
    };
    auto presetCard = [&](const std::wstring& id, const std::wstring& title, const std::wstring& desc, const wchar_t* dotCol) -> std::wstring {
        bool act = (s.presetName == id);
        return L"<a class='pcard" + std::wstring(act ? L" on" : L"") + L"' href='vortex://set?preset=" + id + L"'>"
               L"<div class='ptitle'><span style='display:flex;align-items:center;gap:8px'>"
               L"<span class='pdot' style='background:" + std::wstring(dotCol) + L"'></span>" + title + L"</span>"
               + (act ? L"<span class='tag'>Активен</span>" : L"") + L"</div>"
               L"<div class='pdesc'>" + desc + L"</div></a>";
    };
    auto swatch = [](const std::wstring& key, const std::wstring& hex, const std::wstring& cur) -> std::wstring {
        std::wstring encoded = hex.substr(1);
        bool act = (hex == cur);
        return L"<a class='sw" + std::wstring(act ? L" on" : L"") +
               L"' style='background:" + hex + L"' href='vortex://set?" + key + L"=" + encoded + L"' title='" + hex + L"'></a>";
    };

    std::wostringstream o;
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'><title>Настройки</title><style>"
      << BasePageCss(&s)
      << LR"(
body { padding: 0; }
.layout { display: grid; grid-template-columns: 206px 1fr; min-height: 100vh; max-width: 1120px; margin: 0 auto; }
.nav {
  padding: 26px 14px; border-right: 1px solid var(--border);
  position: sticky; top: 0; height: 100vh; display: flex; flex-direction: column; gap: 4px;
}
.nav-brand { font-size: 16px; font-weight: 700; padding: 0 12px 14px; letter-spacing: -0.3px; }
.nav a {
  padding: 9px 12px; border-radius: 10px; font-size: 13px; color: var(--muted);
  display: flex; align-items: center; justify-content: space-between;
}
.nav a:hover { background: var(--card-hover); color: var(--text); }
.nav-sep { height: 1px; background: var(--border); margin: 10px 8px; }
.main { padding: 28px 34px 48px; }
h1 { font-size: 22px; font-weight: 600; letter-spacing: -0.3px; margin-bottom: 4px; }
.sub { color: var(--muted); font-size: 13px; margin-bottom: 22px; }
.sec { font-size: 11px; letter-spacing: 1px; text-transform: uppercase; color: var(--muted); margin: 22px 0 9px; font-weight: 600; }
.pgrid { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 10px; }
.pcard {
  display: block; background: var(--card); border: 1px solid var(--border);
  border-radius: 14px; padding: 14px 16px; backdrop-filter: blur(12px);
}
.pcard:hover { background: var(--card-hover); border-color: rgba(255,255,255,0.22); }
.pcard.on { background: rgba(139,92,246,0.16); border-color: var(--accent); }
.ptitle { font-weight: 600; font-size: 13.5px; display: flex; justify-content: space-between; align-items: center; }
.pdot { width: 8px; height: 8px; border-radius: 50%; display: inline-block; }
.pdesc { color: var(--muted); font-size: 12px; margin-top: 6px; line-height: 1.4; }
.tag { font-size: 10px; background: var(--accent); color: #fff; padding: 2px 8px; border-radius: 999px; font-weight: 600; }
.group {
  background: var(--card); border: 1px solid var(--border); border-radius: 16px;
  overflow: hidden; backdrop-filter: blur(12px);
}
.row {
  display: flex; justify-content: space-between; align-items: center; gap: 16px;
  padding: 13px 18px; border-bottom: 1px solid var(--border);
}
.row:last-child { border-bottom: none; }
.row-title { font-size: 13.5px; font-weight: 500; }
.row-desc { font-size: 11.5px; color: var(--muted); margin-top: 2px; }
.tgl {
  width: 42px; height: 24px; border-radius: 999px; background: rgba(255,255,255,0.12);
  border: 1px solid rgba(255,255,255,0.08); position: relative; display: inline-block; flex-shrink: 0;
}
.tgl .knob {
  width: 18px; height: 18px; border-radius: 50%; background: #d4d4dc;
  position: absolute; top: 2px; left: 2px;
}
.tgl.on { background: var(--accent); border-color: var(--accent); }
.tgl.on .knob { left: 20px; background: #fff; }
.chips { display: flex; flex-wrap: wrap; gap: 6px; align-items: center; }
.chip {
  padding: 6px 12px; border-radius: 9px; font-size: 12px;
  background: rgba(255,255,255,0.05); border: 1px solid var(--border); color: var(--muted);
}
.chip:hover { color: var(--text); background: var(--card-hover); }
.chip.on { background: var(--accent); border-color: var(--accent); color: #fff; font-weight: 600; }
.sw { width: 22px; height: 22px; border-radius: 50%; border: 2px solid rgba(255,255,255,0.2); display: inline-block; cursor: pointer; }
.sw.on { border-color: #fff; box-shadow: 0 0 0 2px var(--accent); }
.cpick { width: 28px; height: 24px; border: none; background: transparent; cursor: pointer; padding: 0; }
.range-wrap { display: flex; align-items: center; gap: 10px; min-width: 220px; }
.range-wrap input[type=range] { flex: 1; accent-color: var(--accent); cursor: pointer; }
.rval { min-width: 44px; text-align: right; font-weight: 600; font-size: 12.5px; color: var(--text); }
.link-row { display: flex; justify-content: space-between; align-items: center; padding: 13px 18px; border-bottom: 1px solid var(--border); }
.link-row:last-child { border-bottom: none; }
.link-row:hover { background: var(--card-hover); }
.chev { color: var(--muted); font-size: 15px; }
@media (max-width: 760px) { .layout { grid-template-columns: 1fr; } .nav { position: static; height: auto; flex-direction: row; flex-wrap: wrap; border-right: none; border-bottom: 1px solid var(--border); } .pgrid { grid-template-columns: 1fr; } }
)"
      << L"</style></head><body>" << BuildVideoBgMarkup(&s) << L"<div class='layout'>"
      << L"<aside class='nav'>"
      << L"<div class='nav-brand'>Vortex</div>"
      << L"<a href='#presets'>Пресеты</a>"
      << L"<a href='#appearance'>Внешний вид</a>"
      << L"<a href='#behavior'>Поведение</a>"
      << L"<div class='nav-sep'></div>"
      << L"<a href='vortex://sidebar'>Панель сайтов <span class='chev'>›</span></a>"
      << L"<a href='vortex://hotkeys'>Бинды клавиш <span class='chev'>›</span></a>"
      << L"<a href='vortex://zapret'>Zapret 2.0 <span class='chev'>›</span></a>"
      << L"<a href='vortex://downloads'>Загрузки <span class='chev'>›</span></a>"
      << L"</aside>"

      << L"<main class='main'>"
      << L"<h1>Настройки</h1>"
      << L"<div class='sub'>Все изменения применяются мгновенно и сохраняются локально.</div>"

      << L"<div class='sec' id='presets'>Пресеты работы</div><div class='pgrid'>"
      << presetCard(L"speed", L"Скорость", L"AdBlock, сон вкладок через 2 мин и LOW-память.", L"#38bdf8")
      << presetCard(L"balanced", L"Баланс", L"Комфортная работа на каждый день без лишней нагрузки.", L"#8b5cf6")
      << presetCard(L"quality", L"Точность", L"Без выгрузки вкладок — страницы всегда живые.", L"#34d399")
      << presetCard(L"gaming", L"Игровой", L"Сон через 1 мин, LOW-память и прозрачность 95%.", L"#f59e0b")
      << L"</div>"

      << L"<div class='sec' id='appearance'>Внешний вид и цвета</div><div class='group'>"
      << L"<div class='row'><div><div class='row-title'>Прозрачность окна</div><div class='row-desc'>От 0 до 100% (ниже 15% окно не скрывается ради безопасности)</div></div>"
      << L"<div class='range-wrap'><input type='range' min='0' max='100' value='" << s.alphaPercent
      << L"' oninput=\"document.getElementById('av').textContent=this.value+'%'\""
      << L" onchange=\"location.href='vortex://set?alpha='+this.value\" />"
      << L"<span class='rval' id='av'>" << s.alphaPercent << L"%</span></div></div>"

      << L"<div class='row'><div><div class='row-title'>Цвет темы (акцент)</div><div class='row-desc'>Меняет цвет кнопок, вкладок и элементов (" << HtmlEscape(s.accentHex) << L")</div></div>"
      << L"<div class='chips'>"
      << swatch(L"accent", L"#8b5cf6", s.accentHex)
      << swatch(L"accent", L"#3b82f6", s.accentHex)
      << swatch(L"accent", L"#06b6d4", s.accentHex)
      << swatch(L"accent", L"#10b981", s.accentHex)
      << swatch(L"accent", L"#ec4899", s.accentHex)
      << swatch(L"accent", L"#f59e0b", s.accentHex)
      << L"<input class='cpick' type='color' value='" << HtmlEscape(s.accentHex)
      << L"' onchange=\"location.href='vortex://set?accent='+this.value.substring(1)\" title='Свой цвет' />"
      << L"</div></div>"

      << L"<div class='row'><div><div class='row-title'>Цвет фона</div><div class='row-desc'>Если не выбрано своё изображение (" << HtmlEscape(s.bgHex) << L")</div></div>"
      << L"<div class='chips'>"
      << swatch(L"bg", L"#0f0f14", s.bgHex)
      << swatch(L"bg", L"#18181b", s.bgHex)
      << swatch(L"bg", L"#0b1120", s.bgHex)
      << swatch(L"bg", L"#140b24", s.bgHex)
      << swatch(L"bg", L"#1a0d14", s.bgHex)
      << L"<input class='cpick' type='color' value='" << HtmlEscape(s.bgHex)
      << L"' onchange=\"location.href='vortex://set?bg='+this.value.substring(1)\" title='Свой фон' />"
      << L"</div></div>"

      << L"<div class='row'><div><div class='row-title'>Фон (фото, GIF или видео)</div><div class='row-desc'>"
      << (s.bgImagePath.empty() ? L"PNG, JPG, WEBP, GIF, MP4, WEBM" : HtmlEscape(s.bgImagePath))
      << L"</div></div><div class='chips'>"
      << L"<a class='chip on' href='vortex://pickbg'>Выбрать…</a>"
      << (s.bgImagePath.empty() ? L"" : L"<a class='chip' href='vortex://clearbg'>Убрать</a>")
      << L"</div></div></div>"

      << L"<div class='sec' id='behavior'>Поведение и память</div><div class='group'>"
      << L"<div class='row'><div><div class='row-title'>Блокировка рекламы (AdBlock)</div><div class='row-desc'>Нативные фильтры без тормозов · заблокировано: " << blockedCount << L"</div></div>"
      << sw(std::wstring(L"vortex://set?adblock=") + (s.adBlockEnabled ? L"0" : L"1"), s.adBlockEnabled) << L"</div>"

      << L"<div class='row'><div><div class='row-title'>Поисковик по умолчанию</div><div class='row-desc'>Для адресной строки и новой вкладки</div></div><div class='chips'>"
      << chip(L"vortex://set?search=yandex", L"Яндекс", s.useYandexSearch)
      << chip(L"vortex://set?search=google", L"Google", !s.useYandexSearch)
      << L"</div></div>"

      << L"<div class='row'><div><div class='row-title'>Сон фоновых вкладок</div><div class='row-desc'>Автоматически усыпляет неактивные вкладки для экономии ОЗУ</div></div>"
      << sw(std::wstring(L"vortex://set?memsaver=") + (s.memorySaverEnabled ? L"0" : L"1"), s.memorySaverEnabled) << L"</div>"

      << L"<div class='row'><div><div class='row-title'>Таймер сна вкладок</div><div class='row-desc'>Через сколько минут усыплять фоновую вкладку</div></div>"
      << L"<div class='range-wrap'><input type='range' min='1' max='60' value='" << s.sleepAfterMinutes
      << L"' oninput=\"document.getElementById('sv').textContent=this.value+' мин'\""
      << L" onchange=\"location.href='vortex://set?sleep='+this.value\" />"
      << L"<span class='rval' id='sv'>" << s.sleepAfterMinutes << L" мин</span></div></div>"

      << L"<div class='row'><div><div class='row-title'>Игровой режим (LOW memory)</div><div class='row-desc'>Снижает расход ОЗУ и CPU во время игр</div></div>"
      << sw(std::wstring(L"vortex://set?gamemode=") + (gameMode ? L"0" : L"1"), gameMode) << L"</div>"

      << L"<div class='row'><div><div class='row-title'>Поверх всех окон</div><div class='row-desc'>Закрепляет Vortex поверх других программ и игр</div></div>"
      << sw(std::wstring(L"vortex://set?topmost=") + (s.alwaysOnTop ? L"0" : L"1"), s.alwaysOnTop) << L"</div>"

      << L"<div class='row'><div><div class='row-title'>Восстанавливать вкладки при запуске</div><div class='row-desc'>Открытые вкладки сохраняются и грузятся лениво</div></div>"
      << sw(std::wstring(L"vortex://set?restore=") + (s.restoreSession ? L"0" : L"1"), s.restoreSession) << L"</div></div>"

      << L"<div class='sec'>Инструменты и резервная копия</div><div class='group'>"
      << L"<a class='link-row' href='vortex://sidebar'><div><div class='row-title'>Левая панель сайтов</div><div class='row-desc'>Добавить, удалить или переставить быстрые ссылки слева</div></div><span class='btn-ghost'>Изменить</span></a>"
      << L"<a class='link-row' href='vortex://hotkeys'><div><div class='row-title'>Бинды (горячие клавиши)</div><div class='row-desc'>Назначить свои сочетания клавиш в отдельном окне</div></div><span class='btn-ghost'>Открыть</span></a>"
      << L"<a class='link-row' href='vortex://downloads'><div><div class='row-title'>Менеджер загрузок</div><div class='row-desc'>История скачиваний, прогресс и быстрый доступ к папке</div></div><span class='btn-ghost'>Открыть</span></a>"
      << L"<a class='link-row' href='vortex://zapret'><div><div class='row-title'>Zapret 2.0.0 (YouTube + Discord)</div><div class='row-desc'>Последний пресет: " << HtmlEscape(s.zapretPreset.empty() ? L"не выбран" : s.zapretPreset) << L"</div></div><span class='btn-ghost'>Открыть</span></a>"
      << L"<div class='row'><div><div class='row-title'>Перенос настроек (экспорт / импорт)</div><div class='row-desc'>Сохраняет тему, панель сайтов, закладки, бинды и масштаб в один файл</div></div><div class='chips'>"
      << L"<a class='chip' href='vortex://export'>Экспорт…</a>"
      << L"<a class='chip' href='vortex://import'>Импорт…</a>"
      << L"</div></div>"
      << L"<div class='row'><div><div class='row-title'>Обновления и о программе</div><div class='row-desc'>Vortex Browser v1.6.0 · Открытый исходный код на GitHub</div></div><div class='chips'>"
      << L"<a class='chip on' href='vortex://checkupdate'>Проверить обновления</a>"
      << L"<a class='chip' href='https://github.com/Maksimmmm2013482/vortex-browser' target='_blank'>GitHub</a>"
      << L"</div></div>"
      << L"</div></main></div></body></html>";
    return o.str();
}

inline std::wstring BuildZapretPageHtml(const ZapretStatus& z, const std::vector<std::wstring>& presets, const Settings* s = nullptr) {
    std::wostringstream o;
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'><title>Zapret 2.0</title><style>"
      << BasePageCss(s) << L"</style></head><body>" << BuildVideoBgMarkup(s) << L"<div class='wrap'>"
      << L"<div style='display:flex;justify-content:space-between;align-items:center;margin-bottom:16px;gap:12px;flex-wrap:wrap'>"
      << L"<h1 style='font-size:24px'>Zapret 2.0.0 — YouTube + Discord</h1>"
      << L"<div style='display:flex;gap:8px;align-items:center'>"
      << L"<a class='btn' href='vortex://zapret?action=auto'>Автоподбор</a>"
      << (z.running ? L"<a class='btn-ghost' href='vortex://zapret?action=stop'>Остановить</a>" : L"")
      << L"<span class='badge'>" << (z.checking ? L"Идёт запуск..." : (z.running ? L"Запущен" : L"Остановлен")) << L"</span>"
      << L"</div></div>"
      << L"<div class='list-card'><div><b>Статус</b><div class='url'>" << HtmlEscape(z.summary) << L"</div></div>"
      << L"<span class='badge'>" << (z.ytMs >= 0 ? (L"YT " + std::to_wstring(z.ytMs) + L" мс") : L"YT —")
      << L" · " << (z.dsMs >= 0 ? (L"DS " + std::to_wstring(z.dsMs) + L" мс") : L"DS —") << L"</span></div>"
      << L"<div class='list-card'><div><b>Папка Zapret</b><div class='url'>"
      << HtmlEscape(z.found ? z.dir : L"Не найдена — укажите папку вручную или скачайте Zapret 2.0") << L"</div></div>"
      << L"<div style='display:flex;gap:8px;align-items:center'>"
      << L"<a class='btn-ghost' href='vortex://zapret?action=pickdir'>Указать папку…</a>"
      << (!z.found ? L"<a class='btn-ghost' href='https://github.com/Flowseal/zapret-discord-youtube/releases' target='_blank'>Скачать</a>" : L"")
      << L"<span class='badge'>" << presets.size() << L" пресетов</span></div></div>"
      << L"<div style='margin:18px 0 10px;color:var(--muted);font-size:12px;letter-spacing:1px;text-transform:uppercase'>Выберите любой пресет, чтобы запустить его вручную</div>";
    for (const auto& p : presets) {
        bool act = (p == z.activePreset && (z.running || z.checking));
        o << L"<div class='list-card'><div><b>" << HtmlEscape(p) << L"</b></div>"
          << (act
              ? L"<span class='badge' style='border-color:var(--good);color:var(--good)'>АКТИВЕН</span>"
              : (L"<a class='btn-ghost' href='vortex://zapret?preset=" + UrlEncodeW(p) + L"'>Включить</a>"))
          << L"</div>";
    }
    o << L"</div></body></html>";
    return o.str();
}

inline std::wstring BuildSidebarPageHtml(const std::vector<SidebarItem>& items, const Settings* s = nullptr) {
    std::wostringstream o;
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'><title>Панель сайтов</title><style>"
      << BasePageCss(s)
      << LR"(
.add-form { display: grid; grid-template-columns: 74px 160px 1fr auto; gap: 8px; margin-bottom: 18px; }
.add-form input {
  background: var(--card); border: 1px solid var(--border); color: var(--text);
  border-radius: 10px; padding: 9px 12px; font-size: 13px; outline: none;
}
.add-form input:focus { border-color: var(--accent); }
.acts { display: flex; gap: 6px; }
)"
      << L"</style></head><body><div class='wrap'>"
      << L"<div style='display:flex;justify-content:space-between;align-items:center;margin-bottom:16px'>"
      << L"<h1 style='font-size:22px'>Левая панель быстрого доступа</h1>"
      << L"<a class='btn-ghost' href='vortex://sbreset'>Сбросить по умолчанию</a></div>"
      << L"<form class='add-form' onsubmit='return addSb()'>"
      << L"<input id='lb' maxlength='2' placeholder='Знач.' title='1-2 буквы' />"
      << L"<input id='tt' placeholder='Название' required />"
      << L"<input id='ur' placeholder='https://example.com' required />"
      << L"<button class='btn' type='submit'>+ Добавить</button></form>";
    for (size_t i = 0; i < items.size(); ++i) {
        const auto& it = items[i];
        o << L"<div class='list-card'><div style='display:flex;align-items:center;gap:12px'>"
          << L"<span class='badge' style='min-width:40px;justify-content:center;font-weight:700'>" << HtmlEscape(it.label) << L"</span>"
          << L"<div><b>" << HtmlEscape(it.title) << L"</b><div class='url'>" << HtmlEscape(it.url) << L"</div></div></div>"
          << L"<div class='acts'>"
          << (i > 0 ? (L"<a class='btn-ghost' href='vortex://sbup?i=" + std::to_wstring(i) + L"'>↑</a>") : L"")
          << (i + 1 < items.size() ? (L"<a class='btn-ghost' href='vortex://sbdown?i=" + std::to_wstring(i) + L"'>↓</a>") : L"")
          << L"<a class='btn-ghost' href='vortex://sbdel?i=" << i << L"'>Удалить</a>"
          << L"</div></div>";
    }
    o << L"<script>function addSb(){"
      << L"let lb=document.getElementById('lb').value.trim();"
      << L"let tt=document.getElementById('tt').value.trim();"
      << L"let ur=document.getElementById('ur').value.trim();"
      << L"if(!tt||!ur)return false;"
      << L"if(!lb)lb=tt.slice(0,2).toUpperCase();"
      << L"if(!/^https?:\\/\\//i.test(ur)&&!ur.startsWith('vortex://'))ur='https://'+ur;"
      << L"location.href='vortex://sbadd?label='+encodeURIComponent(lb)+'&title='+encodeURIComponent(tt)+'&url='+encodeURIComponent(ur);"
      << L"return false;}</script></div></body></html>";
    return o.str();
}

inline std::wstring BuildDownloadsPageHtml(const std::vector<DownloadItem>& items, const Settings* s = nullptr) {
    std::wostringstream o;
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'><title>Загрузки</title><style>"
      << BasePageCss(s) << L"</style></head><body><div class='wrap'>"
      << L"<div style='display:flex;justify-content:space-between;align-items:center;margin-bottom:20px'>"
      << L"<h1 style='font-size:24px'>Загрузки</h1>"
      << L"<span class='badge'>Файлов: " << items.size() << L"</span></div>";
    if (items.empty()) {
        o << L"<div class='list-card'>Пока ничего не скачивалось в этой сессии.</div>";
    } else {
        for (size_t i = items.size(); i > 0; --i) {
            const auto& d = items[i - 1];
            double recMb = static_cast<double>(d.received) / (1024.0 * 1024.0);
            double totMb = static_cast<double>(d.total) / (1024.0 * 1024.0);
            wchar_t szBuf[64] = {};
            if (d.total > 0) swprintf_s(szBuf, L"%.1f / %.1f МБ", recMb, totMb);
            else swprintf_s(szBuf, L"%.1f МБ", recMb);
            std::wstring stLbl = (d.state == 2) ? L"Готово" : (d.state == 1 ? L"Прервано" : L"Качается…");
            o << L"<div class='list-card'><div><b>" << HtmlEscape(d.fileName)
              << L"</b><div class='url'>" << szBuf << L" · " << stLbl << L" · " << HtmlEscape(d.timeStr) << L"</div></div>"
              << L"<a class='btn-ghost' href='vortex://dlopen?i=" << (i - 1) << L"'>Открыть папку</a></div>";
        }
    }
    o << L"</div></body></html>";
    return o.str();
}

} // namespace Vortex
