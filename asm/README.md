# ⚡ Stack Overflow Search Pro (FASM x64 + fasm-modern-sdk Edition)

Высокопроизводительный нативный клиент для поиска по **Stack Overflow** и **ru.stackoverflow**, написанный на чистом ассемблере **x86-64** для **Flat Assembler (FASM)** поверх библиотек **`fasm-modern-sdk`**.

---

## 🌟 Архитектура и ключевые возможности

- **Полная интеграция с `fasm-modern-sdk` (без `C:\asm\hdd`)**:
  - `net_https.inc` (`HttpGetEx`, `HttpMaybeGunzip`): HTTP/HTTPS через WinINet с таймаутами, проверкой HTTP-кода ответа (`200`, `429` и др.) и автоматической распаковкой `gzip` (`INTERNET_OPTION_HTTP_DECODING` + резервная распаковка по сигнатуре `1F 8B`).
  - `zlib_fast.inc` (`FasmZlibInflateGzip`): чистая FASM-реализация RFC 1952 (gzip) и RFC 1951 (DEFLATE) без CRT/DLL.
  - `json_fast.inc` (`JsonFindKey`, `JsonArrayFirst`, `JsonArrayNext`, `JsonGetStr`, `JsonGetInt`, `JsonGetBool`, `JsonCopyStrVal`): потокобезопасный depth-aware парсер JSON с декодированием `\uXXXX` и суррогатных пар UTF-16 → UTF-8 (вложенный `owner.link` не перетирает `link` вопроса, а `"score":` внутри `body` игнорируется).
  - `xml_fast.inc` (`FasmXmlDecodeEntity`): декодирование HTML/XML-сущностей (`&amp;`, `&lt;`, `&gt;`, `&quot;`, `&apos;`, `&#DDD;`, `&#xHHH;`, а также `&nbsp;`, `&mdash;`, `&ndash;`, `&laquo;`, `&raquo;`).
  - `ui_fluent.inc` и `syntax_color.inc`: тёмная Fluent-палитра и цвета подсветки кода.

- **Защита дневной квоты API StackExchange**:
  - При запуске загружается локальная офлайн-база (0 HTTP-запросов).
  - Учёт `quota_remaining` / `quota_max` и поля `backoff` (при получении `backoff` повторные запросы блокируются до истечения паузы).
  - Кэширование последнего запроса (`lastQueryBuf`, `lastTab`), чтобы повторный клик не расходовал квоту.
  - Переменная окружения `SO_API_BASE` позволяет направлять клиент на локальный mock-сервер (`http://127.0.0.1:PORT/2.3`) для тестирования без обращений к `api.stackexchange.com`.

- **Сквозной UTF-8 / Unicode**:
  - Запрос читается через `GetWindowTextW` → UTF-8.
  - Карточки вопросов рисуются через `DrawTextW`, детали — в `RichEdit50W` (`CP_UTF8`), буфер обмена — `CF_UNICODETEXT`.
  - Вкладка `Bookmarks` реально разбирает структурированные записи `bookmarks.txt` (`===SO_BM_ENTRY===`) с защитой от дубликатов.

- **Синхронизация и безопасность**:
  - Все строковые операции и запись ответов в `LIVE_QUESTION.szDetails` (32 КБ) выполняются с проверкой границ (`StrCopyBound` / `StrCatLim` / `AppendNumberLim`).
  - Буферы ответа расширены в `.bss` (512 КБ сырой ответ + 1 МБ распакованный JSON, 0 байт на диске).
  - Исправлена утечка `hFontBadge` в `WM_DESTROY` и добавлена проверка `NULL` в `WM_DRAWITEM`.

---

## 🛠️ Сборка

```cmd
cd C:\proekts\StackOverflowAPI\asm
build.bat
```

Скрипт использует `fasm-modern-sdk` (`C:\proekts\fasm-modern-sdk`, либо относительный путь при сборке из `fasm-modern-sdk\examples\StackOverflowSearchPro`).

## 🧪 Офлайн-тестирование (без запросов к `api.stackexchange.com`)

Поддерживаются переменные окружения (активируются только при заданном `SO_DUMP_OUT`):
- `SO_API_BASE` — базовый URL API (например, `http://127.0.0.1:PORT/2.3`);
- `SO_TEST_SITE` — `ru` или `en`;
- `SO_TEST_QUERY` — поисковый запрос (UTF-16/UTF-8);
- `SO_DUMP_OUT` — путь к файлу отчёта, после записи которого клиент завершается с кодом `0`.
