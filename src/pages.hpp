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

inline std::wstring BasePageCss() {
    return LR"(
* { box-sizing: border-box; margin: 0; padding: 0; }
:root {
  --bg: #0f0f14;
  --card: rgba(255, 255, 255, 0.04);
  --card-hover: rgba(255, 255, 255, 0.08);
  --border: rgba(255, 255, 255, 0.08);
  --accent: #8b5cf6;
  --accent2: #a78bfa;
  --text: #ececf1;
  --muted: #8b8b9c;
  --good: #34d399;
}
html, body {
  min-height: 100vh;
  background: #0f0f14;
  color: var(--text);
  font-family: 'Segoe UI', system-ui, -apple-system, sans-serif;
  padding: 24px 32px;
}
::-webkit-scrollbar { width: 6px; height: 6px; }
::-webkit-scrollbar-track { background: #0f0f14; }
::-webkit-scrollbar-thumb { background: rgba(255,255,255,0.16); border-radius: 999px; }
::-webkit-scrollbar-thumb:hover { background: rgba(255,255,255,0.28); }
a { color: inherit; text-decoration: none; }
.wrap { max-width: 960px; margin: 0 auto; }
.badge {
  display: inline-flex; align-items: center; gap: 6px;
  background: rgba(139,92,246,0.16);
  border: 1px solid var(--border);
  border-radius: 999px;
  padding: 6px 14px;
  font-size: 12px;
  color: #ddd6fe;
}
.dot { width: 8px; height: 8px; border-radius: 50%; background: var(--good); box-shadow: 0 0 8px var(--good); }
.search-box {
  display: flex; align-items: center; gap: 10px;
  background: var(--card);
  border: 1px solid var(--border);
  border-radius: 18px;
  padding: 8px 10px 8px 18px;
  box-shadow: 0 12px 36px rgba(0,0,0,0.35);
  backdrop-filter: blur(12px);
}
.search-box:focus-within { border-color: var(--accent2); box-shadow: 0 0 0 3px rgba(139,92,246,0.25); }
.search-box input {
  flex: 1; background: transparent; border: none; outline: none;
  color: var(--text); font-size: 16px; padding: 8px 0;
}
.search-box input::placeholder { color: var(--muted); }
.btn {
  background: linear-gradient(135deg, #7c3aed, #a855f7);
  color: #fff; border: none; border-radius: 12px;
  padding: 10px 20px; font-weight: 600; font-size: 14px; cursor: pointer;
  transition: transform .12s ease, opacity .12s ease;
}
.btn:hover { transform: translateY(-1px); opacity: 0.94; }
.btn-ghost {
  background: var(--card); border: 1px solid var(--border); color: var(--text);
  border-radius: 12px; padding: 8px 14px; font-size: 13px; cursor: pointer;
}
.btn-ghost:hover { background: var(--card-hover); border-color: var(--accent2); }
.grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(140px, 1fr));
  gap: 14px;
}
.tile {
  display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 10px;
  background: var(--card); border: 1px solid var(--border);
  border-radius: 18px; padding: 20px 14px;
  transition: transform .14s ease, border-color .14s ease, background .14s ease;
}
.tile:hover { transform: translateY(-3px); background: var(--card-hover); border-color: var(--accent2); }
.icon {
  width: 46px; height: 46px; border-radius: 14px;
  display: flex; align-items: center; justify-content: center;
  font-weight: 800; font-size: 16px; letter-spacing: 0.5px;
  color: #fff;
  box-shadow: 0 6px 18px rgba(0,0,0,0.3);
}
.tile-name { font-size: 13px; font-weight: 600; color: #ede9fe; text-align: center; }
.list-card {
  background: var(--card); border: 1px solid var(--border);
  border-radius: 16px; padding: 14px 18px; margin-bottom: 10px;
  display: flex; justify-content: space-between; align-items: center; gap: 12px;
}
.list-card:hover { background: var(--card-hover); border-color: var(--accent2); }
.url { color: var(--muted); font-size: 12px; word-break: break-all; margin-top: 3px; }
)";
}

inline std::wstring BuildHomePageHtml(const Settings& s, size_t blockedCount, size_t tabCount, size_t sleepingCount, size_t ramMb) {
    std::wostringstream o;
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'>"
      << L"<title>Новая вкладка</title><style>" << BasePageCss()
      << LR"(
.center {
  min-height: calc(100vh - 48px);
  display: flex; flex-direction: column; align-items: center; justify-content: center;
  gap: 28px;
}
.clock { font-size: 72px; font-weight: 300; letter-spacing: -3px; line-height: 1; color: #f4f4f7; }
.date { margin-top: 8px; color: var(--muted); font-size: 13px; text-align: center; }
.search-box {
  width: 100%; max-width: 540px;
  display: flex; align-items: center; gap: 10px;
  background: rgba(255,255,255,0.05);
  border: 1px solid rgba(255,255,255,0.09);
  border-radius: 14px;
  padding: 6px 8px 6px 16px;
  box-shadow: none;
}
.search-box:focus-within { border-color: rgba(139,92,246,0.65); background: rgba(255,255,255,0.07); box-shadow: none; }
.search-box input { font-size: 14px; padding: 7px 0; }
.btn { background: #7c3aed; border-radius: 10px; padding: 8px 16px; font-size: 13px; font-weight: 500; }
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

inline std::wstring BuildSettingsPageHtml(const Settings& s, size_t blockedCount) {
    std::wostringstream o;
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'><title>Настройки — Vortex</title><style>"
      << BasePageCss() << L"</style></head><body><div class='wrap'>"
      << L"<h1 style='font-size:26px;margin-bottom:20px'>⚙ Настройки Vortex Browser</h1>"
      << L"<div class='list-card'><div><b>Блокировка рекламы и трекеров</b><div class='url'>Лёгкий встроенный фильтр (заблокировано за сессию: " << blockedCount << L")</div></div><span class='badge'>" << (s.adBlockEnabled ? L"ВКЛ" : L"ВЫКЛ") << L"</span></div>"
      << L"<div class='list-card'><div><b>Экономия памяти (Сон вкладок)</b><div class='url'>Переводит неактивные вкладки в режим LOW Memory + TrySuspend</div></div><span class='badge'>" << (s.memorySaverEnabled ? L"ВКЛ" : L"ВЫКЛ") << L"</span></div>"
      << L"<div class='list-card'><div><b>Поисковик по умолчанию</b><div class='url'>Переключается в верхней панели браузера</div></div><span class='badge'>" << (s.useYandexSearch ? L"Яндекс" : L"Google") << L"</span></div>"
      << L"<div class='list-card'><div><b>Режим поверх всех окон (F9)</b><div class='url'>Удобно для гайдов, YouTube и заметок поверх игр</div></div><span class='badge'>" << (s.alwaysOnTop ? L"ВКЛ" : L"ВЫКЛ") << L"</span></div>"
      << L"<a class='list-card' href='vortex://zapret'><div><b>Zapret 2.0.0 (YouTube + Discord)</b><div class='url'>Автоподбор лучшего пресета с проверкой доступности · Последний: " << HtmlEscape(s.zapretPreset.empty() ? L"не выбран" : s.zapretPreset) << L"</div></div><span class='btn-ghost'>Открыть</span></a>"
      << L"<div class='list-card'><div><b>Горячие клавиши</b><div class='url'>Ctrl+T новая вкладка · Ctrl+W закрыть · Ctrl+Tab следующая · Ctrl+L адрес · Ctrl+D в закладки · Ctrl+H история · Ctrl+B закладки · Ctrl+N заметки · Ctrl+Shift+S сплит-экран · F9 поверх окон</div></div></div>"
      << L"</div></body></html>";
    return o.str();
}

inline std::wstring BuildZapretPageHtml(const ZapretStatus& z, const std::vector<std::wstring>& presets) {
    std::wostringstream o;
    o << L"<!doctype html><html lang='ru'><head><meta charset='utf-8'><title>Zapret 2.0 — Vortex</title><style>"
      << BasePageCss() << L"</style></head><body><div class='wrap'>"
      << L"<div style='display:flex;justify-content:space-between;align-items:center;margin-bottom:20px'>"
      << L"<h1 style='font-size:26px'>Zapret 2.0.0 — YouTube + Discord</h1>"
      << L"<span class='badge'>" << (z.checking ? L"Идёт подбор..." : (z.running ? L"Запущен" : L"Остановлен")) << L"</span></div>"
      << L"<div class='list-card'><div><b>Статус</b><div class='url'>" << HtmlEscape(z.summary) << L"</div></div>"
      << L"<span class='badge'>" << (z.ytMs >= 0 ? (L"YT " + std::to_wstring(z.ytMs) + L" мс") : L"YT —")
      << L" · " << (z.dsMs >= 0 ? (L"DS " + std::to_wstring(z.dsMs) + L" мс") : L"DS —") << L"</span></div>"
      << L"<div class='list-card'><div><b>Папка Zapret</b><div class='url'>"
      << HtmlEscape(z.found ? z.dir : L"Не найдена") << L"</div></div>"
      << L"<span class='badge'>" << presets.size() << L" пресетов</span></div>"
      << L"<div style='margin:18px 0 10px;color:var(--muted);font-size:12px;letter-spacing:1px;text-transform:uppercase'>Пресеты в порядке приоритета автоподбора (нажмите кнопку ZP в верхней панели)</div>";
    for (const auto& p : presets) {
        bool act = (p == z.activePreset);
        o << L"<div class='list-card'><div><b>" << HtmlEscape(p) << L"</b></div>"
          << L"<span class='badge'>" << (act ? L"АКТИВЕН" : L"Готов") << L"</span></div>";
    }
    o << L"</div></body></html>";
    return o.str();
}

} // namespace Vortex
