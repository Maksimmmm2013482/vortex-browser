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

inline std::wstring BasePageCss(const Settings* s = nullptr) {
    std::wstring accent = (s && s->accentHex.size() == 7) ? s->accentHex : L"#8b5cf6";
    std::wstring bgHex = (s && s->bgHex.size() == 7) ? s->bgHex : L"#0f0f14";
    std::wstring bgCss = bgHex;
    if (s && !s->bgImagePath.empty()) {
        std::wstring dataUri = EncodeFileAsDataUri(s->bgImagePath);
        if (!dataUri.empty()) {
            bgCss = L"linear-gradient(rgba(10,10,16,0.58), rgba(10,10,16,0.68)), url('" + dataUri + L"') center/cover fixed no-repeat " + bgHex;
        }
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
           L"}\n"
           LR"(
::-webkit-scrollbar { width: 6px; height: 6px; }
::-webkit-scrollbar-track { background: transparent; }
::-webkit-scrollbar-thumb { background: rgba(255,255,255,0.18); border-radius: 999px; }
::-webkit-scrollbar-thumb:hover { background: rgba(255,255,255,0.32); }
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
      << L"</style></head><body><div class='center'>"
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
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'><title>Закладки — Vortex</title><style>"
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
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'><title>История — Vortex</title><style>"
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
    auto chip = [](const std::wstring& href, const std::wstring& lbl, bool active) -> std::wstring {
        return L"<a class='chip" + std::wstring(active ? L" on" : L"") + L"' href='" + href + L"'>" + lbl + L"</a>";
    };
    auto presetCard = [&](const std::wstring& id, const std::wstring& title, const std::wstring& desc) -> std::wstring {
        bool act = (s.presetName == id);
        return L"<a class='pcard" + std::wstring(act ? L" on" : L"") + L"' href='vortex://set?preset=" + id + L"'>"
               L"<div class='ptitle'>" + title + (act ? L" <span class='tag'>АКТИВЕН</span>" : L"") + L"</div>"
               L"<div class='url'>" + desc + L"</div></a>";
    };

    auto swatch = [](const std::wstring& key, const std::wstring& hex, const std::wstring& cur) -> std::wstring {
        std::wstring encoded = hex.substr(1); // strip '#'
        bool act = (hex == cur);
        return L"<a class='sw" + std::wstring(act ? L" on" : L"") +
               L"' style='background:" + hex + L"' href='vortex://set?" + key + L"=" + encoded + L"' title='" + hex + L"'></a>";
    };

    std::wostringstream o;
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'><title>Настройки — Vortex</title><style>"
      << BasePageCss(&s)
      << LR"(
.pgrid { display: grid; grid-template-columns: repeat(auto-fit, minmax(200px, 1fr)); gap: 10px; margin-bottom: 20px; }
.pcard {
  display: block; background: var(--card); border: 1px solid var(--border);
  border-radius: 14px; padding: 14px 16px; transition: .12s ease; backdrop-filter: blur(10px);
}
.pcard:hover { background: var(--card-hover); border-color: var(--accent); transform: translateY(-1px); }
.pcard.on { background: rgba(139,92,246,0.16); border-color: var(--accent); }
.ptitle { font-weight: 600; font-size: 14px; display: flex; justify-content: space-between; align-items: center; gap: 6px; }
.tag { font-size: 10px; background: var(--accent); color: #fff; padding: 2px 7px; border-radius: 999px; font-weight: 700; }
.sec { font-size: 11.5px; letter-spacing: 1px; text-transform: uppercase; color: var(--muted); margin: 18px 0 8px; }
.chips { display: flex; flex-wrap: wrap; gap: 6px; align-items: center; }
.chip {
  padding: 6px 12px; border-radius: 9px; font-size: 12.5px;
  background: rgba(255,255,255,0.05); border: 1px solid var(--border); color: var(--muted);
  transition: .1s ease; cursor: pointer;
}
.chip:hover { color: var(--text); background: var(--card-hover); }
.chip.on { background: var(--accent); border-color: var(--accent); color: #fff; font-weight: 600; }
.sw { width: 22px; height: 22px; border-radius: 7px; border: 2px solid rgba(255,255,255,0.18); display: inline-block; cursor: pointer; }
.sw.on { border-color: #fff; transform: scale(1.12); }
.cpick { width: 32px; height: 26px; border: none; background: transparent; cursor: pointer; padding: 0; }
.range-wrap { display: flex; align-items: center; gap: 10px; min-width: 240px; }
.range-wrap input[type=range] { flex: 1; accent-color: var(--accent); cursor: pointer; }
.rval { min-width: 48px; text-align: right; font-weight: 600; font-size: 13px; color: #fff; }
)"
      << L"</style></head><body><div class='wrap'>"
      << L"<h1 style='font-size:22px;margin-bottom:4px'>Настройки Vortex Browser</h1>"
      << L"<div class='url' style='margin-bottom:14px'>Ползунки, цвета и фото применяются сразу и сохраняются навсегда.</div>"

      << L"<div class='sec'>Пресеты работы</div><div class='pgrid'>"
      << presetCard(L"speed", L"Скорость", L"AdBlock, сон через 2 мин, LOW-память — максимум отзывчивости.")
      << presetCard(L"balanced", L"Баланс", L"AdBlock, сон через 5 мин, обычная память — на каждый день.")
      << presetCard(L"quality", L"Точность", L"Без выгрузки вкладок — сайты всегда живые без перезагрузок.")
      << presetCard(L"gaming", L"Игровой", L"Сон через 1 мин, LOW-память, прозрачность 95% под оверлей.")
      << L"</div>"

      << L"<div class='sec'>Внешний вид, цвета и фон</div>"
      << L"<div class='list-card'><div><b>Прозрачность окна (0–100%)</b><div class='url'>Защита от невидимости: фактически не опускается ниже 15%</div></div>"
      << L"<div class='range-wrap'><input type='range' min='0' max='100' value='" << s.alphaPercent
      << L"' oninput=\"document.getElementById('av').textContent=this.value+'%'\""
      << L" onchange=\"location.href='vortex://set?alpha='+this.value\" />"
      << L"<span class='rval' id='av'>" << s.alphaPercent << L"%</span></div></div>"

      << L"<div class='list-card'><div><b>Цвет темы (акцент)</b><div class='url'>Влияет на кнопки, вкладки, подсказки и страницы (" << HtmlEscape(s.accentHex) << L")</div></div>"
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

      << L"<div class='list-card'><div><b>Цвет фона</b><div class='url'>Используется, если не выбрано своё фото (" << HtmlEscape(s.bgHex) << L")</div></div>"
      << L"<div class='chips'>"
      << swatch(L"bg", L"#0f0f14", s.bgHex)
      << swatch(L"bg", L"#18181b", s.bgHex)
      << swatch(L"bg", L"#0b1120", s.bgHex)
      << swatch(L"bg", L"#140b24", s.bgHex)
      << swatch(L"bg", L"#1a0d14", s.bgHex)
      << L"<input class='cpick' type='color' value='" << HtmlEscape(s.bgHex)
      << L"' onchange=\"location.href='vortex://set?bg='+this.value.substring(1)\" title='Свой цвет фона' />"
      << L"</div></div>"

      << L"<div class='list-card'><div><b>Своё фото на фон</b><div class='url'>"
      << (s.bgImagePath.empty() ? L"Поддерживаются PNG, JPG, WEBP, GIF (до 8 МБ)" : (L"Активно: " + HtmlEscape(s.bgImagePath)))
      << L"</div></div><div class='chips'>"
      << L"<a class='chip on' href='vortex://pickbg'>Выбрать фото…</a>"
      << (s.bgImagePath.empty() ? L"" : L"<a class='chip' href='vortex://clearbg'>Убрать</a>")
      << L"</div></div>"

      << L"<div class='sec'>Тонкие настройки</div>"
      << L"<div class='list-card'><div><b>Блокировка рекламы (AdBlock)</b><div class='url'>Нативные фильтры без тормозов (заблокировано: " << blockedCount << L")</div></div><div class='chips'>"
      << chip(L"vortex://set?adblock=1", L"ВКЛ", s.adBlockEnabled)
      << chip(L"vortex://set?adblock=0", L"ВЫКЛ", !s.adBlockEnabled)
      << L"</div></div>"

      << L"<div class='list-card'><div><b>Поисковик по умолчанию</b><div class='url'>Для адресной строки и новой вкладки</div></div><div class='chips'>"
      << chip(L"vortex://set?search=yandex", L"Яндекс", s.useYandexSearch)
      << chip(L"vortex://set?search=google", L"Google", !s.useYandexSearch)
      << L"</div></div>"

      << L"<div class='list-card'><div><b>Сон фоновых вкладок</b><div class='url'>Усыпляет неактивные вкладки, экономя ОЗУ</div></div><div class='chips'>"
      << chip(L"vortex://set?memsaver=1", L"ВКЛ", s.memorySaverEnabled)
      << chip(L"vortex://set?memsaver=0", L"ВЫКЛ", !s.memorySaverEnabled)
      << L"</div></div>"

      << L"<div class='list-card'><div><b>Таймер сна вкладок (1–60 мин)</b><div class='url'>Через сколько минут усыплять фоновую вкладку</div></div>"
      << L"<div class='range-wrap'><input type='range' min='1' max='60' value='" << s.sleepAfterMinutes
      << L"' oninput=\"document.getElementById('sv').textContent=this.value+' м'\""
      << L" onchange=\"location.href='vortex://set?sleep='+this.value\" />"
      << L"<span class='rval' id='sv'>" << s.sleepAfterMinutes << L" м</span></div></div>"

      << L"<div class='list-card'><div><b>Игровой режим (LOW memory)</b><div class='url'>Ограничивает память WebView2 во время игр</div></div><div class='chips'>"
      << chip(L"vortex://set?gamemode=1", L"ВКЛ", gameMode)
      << chip(L"vortex://set?gamemode=0", L"ВЫКЛ", !gameMode)
      << L"</div></div>"

      << L"<div class='list-card'><div><b>Поверх всех окон (F9)</b><div class='url'>Закрепляет Vortex поверх игр и программ</div></div><div class='chips'>"
      << chip(L"vortex://set?topmost=1", L"ВКЛ", s.alwaysOnTop)
      << chip(L"vortex://set?topmost=0", L"ВЫКЛ", !s.alwaysOnTop)
      << L"</div></div>"

      << L"<div class='list-card'><div><b>Восстанавливать вкладки при запуске</b><div class='url'>Неактивные вкладки загружаются лениво по клику</div></div><div class='chips'>"
      << chip(L"vortex://set?restore=1", L"ВКЛ", s.restoreSession)
      << chip(L"vortex://set?restore=0", L"ВЫКЛ", !s.restoreSession)
      << L"</div></div>"

      << L"<a class='list-card' href='vortex://zapret'><div><b>Zapret 2.0.0 (YouTube + Discord)</b><div class='url'>Автоподбор рабочего пресета · Последний: "
      << HtmlEscape(s.zapretPreset.empty() ? L"не выбран" : s.zapretPreset) << L"</div></div><span class='btn-ghost'>Открыть</span></a>"
      << L"<div class='list-card'><div><b>Горячие клавиши</b><div class='url'>Ctrl+T новая · Ctrl+W закрыть · Ctrl+Tab переключить · Ctrl+L адрес · Ctrl+D закладка · Ctrl+B закладки · Ctrl+H история · Ctrl+N заметки · Ctrl+Shift+S сплит · F9 поверх окон · F11 полный экран</div></div></div>"
      << L"</div></body></html>";
    return o.str();
}

inline std::wstring BuildZapretPageHtml(const ZapretStatus& z, const std::vector<std::wstring>& presets, const Settings* s = nullptr) {
    std::wostringstream o;
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'><title>Zapret 2.0 — Vortex</title><style>"
      << BasePageCss(s) << L"</style></head><body><div class='wrap'>"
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
      << HtmlEscape(z.found ? z.dir : L"Не найдена") << L"</div></div>"
      << L"<span class='badge'>" << presets.size() << L" пресетов</span></div>"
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

} // namespace Vortex
