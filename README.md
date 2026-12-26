# AIMP Music Recap

Нативный C++ плагин для **AIMP (x86 / 32-bit и x64 / 64-bit)**, который в фоне записывает историю прослушиваний с точными датами и генерирует самодостаточный интерактивный HTML-отчёт с итогами прослушиваний (аналог годовых итогов в стримингах).

> Локальная статистика прослушиваний и HTML-итоги для AIMP (по духу похоже на годовые итоги в стримингах, но работает полностью локально и к сторонним сервисам отношения не имеет; имя репозитория оставлено как `aimp-wrapped`).

## Возможности

- **Пункт меню и горячая клавиша**: добавляет **«AIMP Music Recap (Итоги)»** в раздел главного меню **«Утилиты»** (`AIMP_MENUID_COMMON_UTILITIES`) и регистрирует действие `aimp.wrapped.action.open` для назначения хоткея в настройках AIMP.
- **Фоновый трекинг прослушиваний**: перехватывает события плеера и записывает каждый прослушанный трек с точной меткой времени (`timestamp`, год, месяц, день, час), длительностью, фактически прослушанными секундами, форматом и оценкой.
- **Чтение текущей фонотеки AIMP**:
  - Поддерживает **AIMP 5.x (`Local.adb`)** напрямую через официальный `IAIMPServiceMusicLibrary` (`TAIMPMLLocalDataStorage`; AIMP 5 сам автоматически конвертирует старую базу `AIMP.db` при запуске).
- **Умное определение исполнителя** для треков с пустым тегом `Artist` или заглушками (`.` / `Unknown Artist` / `Неизвестный исполнитель`):
  - fallback на `AlbumArtist`,
  - извлечение и очистка имени папки сразу после `D:\` (удаляются `[Vinyl]`, `(mp3)`, `(2006-2018)`, `● Дискография`, `- CD-коллекция`, суффиксы форматов `FLAC`, `ALAC`, `lossless`, `AAC`, `mp3`, `CD` и др.),
  - парсинг артиста из имени файла до первого `-` для папок `D:\files1` и `Downloads` (с пропуском номера трека в формате `01 - Artist - Track`).
- **Интерактивный самодостаточный HTML-отчёт**:
  - **4 темы оформления**: `Dark` (тёмная с градиентами), `Light` (светлая пастельная), `Modern` (в стиле AIMP 6) и `Classic` (в стиле AIMP 2–4) — **полностью офлайн**, без внешних CDN и библиотек.
  - **Двуязычный интерфейс (RU / EN)**: меню и отчёт автоматически подстраиваются под выбранный язык AIMP (`IAIMPServiceMUI` + файлы `Langs\english.lng` и `Langs\russian.lng`), плюс кнопка переключения языка `RU / EN` прямо в отчёте.
  - Переключатель **«За всё время» / «Этот год (YYYY)»** (все графики, числа и карточка пересчитываются мгновенно через встроенный JSON).
  - Сводные метрики: общее время прослушивания (и эквивалент в сутках), число запусков, уникальные исполнители, уникальные треки, средняя длина трека.
  - **Топ-10 треков**, **Топ-10 исполнителей**, **Топ-10 альбомов**, **Топ жанров** и **распределение по форматам файлов** (`FLAC`, `MP3`, `WV`, `M4A` и т. д.).
  - **Распределение по оценкам** (`5★` … `1★` + `Без оценки`).
  - **Активность по месяцам** (Янв–Дек) и **суточный ритм по часам** (00:00–23:00) на основе локального лога с точными датами.
  - **Карточка для скриншота**: офлайн-экспорт в PNG (`1080×1350`) через HTML5 `<canvas>` кнопкой **«Сохранить PNG»** (в выбранной теме и языке).
  - **Сезонный микро-снег**: отключаемые снежинки, появляющиеся только в новогодний период (20 декабря — 10 января).
- **Резервный срез фонотеки**: если в `Local.adb` есть треки, но счётчик запусков `PlaybackCount` ещё равен `0`, отчёт «За всё время» не показывает пустые карточки, а строит обзор по оценкам `UserMark` и количеству треков.
- **Чистые сборки x86 и x64 (без зависимостей)**: статическая линковка CRT (`/MT`) и SQLite3 amalgamation. Единственные внешние зависимости — системные `USER32.dll`, `SHELL32.dll`, `ole32.dll`, `KERNEL32.dll`. Поддерживаются обе архитектуры через универсальный пакет `aimp_music_recap.aimppack`.

---

## Структура проекта

```text
aimp_wrapped/
├── src/
│   ├── plugin.cpp            # Точка входа (AIMPPluginGetHeader), IAIMPPlugin, IAIMPMessageHook, меню и фоновый трекер
│   ├── aimp_wrapped.def      # Экспорт символа AIMPPluginGetHeader
│   ├── com_helpers.h         # Лёгкий RAII ComPtr<T>, конвертация UTF-16 <-> UTF-8, хелперы IAIMPString/IAIMPPropertyList
│   ├── wrapped_types.h       # Структуры данных (LibraryTrack, PlayLogEntry, RankedItem, WrappedReportData)
│   ├── artist_utils.h        # Определение и очистка имени исполнителя из пути/имени файла
│   ├── history_store.h/.cpp  # SQLite-лог, JSONL-зеркало, чтение Local.adb через AIMP SDK, агрегация
│   ├── report_generator.h/.cpp # Генерация самодостаточного HTML-отчёта со встроенным JSON, JS и Canvas-экспортом PNG
│   └── test_harness.cpp      # Модульные тесты парсера артистов + smoke-тест загрузки DLL и генерации отчёта
├── build_x64.bat             # Портативная сборка x64 DLL через MSVC (автопоиск Visual Studio через vswhere)
├── build_x86.bat             # Портативная сборка x86 (32-bit) DLL через MSVC
├── build_all.bat             # Полная сборка x64 + x86 + упаковка aimp_music_recap.aimppack и .zip
├── setup_deps.ps1            # Автоматическая загрузка AIMP SDK v5.40 и SQLite3 amalgamation
├── pack_aimppack.ps1         # Упаковка x86/x64 DLL, ReadMe.txt и LICENSE.txt в aimp_music_recap.aimppack и .zip
├── ReadMe.txt                # Двуязычное описание (RU/EN) для пакета плагина
├── install_plugin.ps1        # PowerShell-скрипт установки (определяет PE-архитектуру AIMP.exe)
├── .gitignore
├── LICENSE
└── README.md
```

---

## Как это работает внутри

### 1. Жизненный цикл плагина и интеграция с AIMP
- Экспортируется единственная C-функция `AIMPPluginGetHeader(IAIMPPlugin** Header)` (`aimp_wrapped.def`).
- `AimpWrappedPlugin` реализует `IAIMPPlugin` (`AIMP_PLUGIN_CATEGORY_ADDONS`) и `IAIMPMessageHook`.
- В `Initialize(IAIMPCore*)`:
  1. Определяются системные пути AIMP (`AIMP_CORE_PATH_PROFILE`, `AIMP_CORE_PATH_AUDIOLIBRARY`) и директория самой DLL.
  2. Инициализируется `HistoryStore` (с проверкой прав на запись, см. ниже).
  3. Регистрируется `IAIMPAction` (`aimp.wrapped.action.open`) в `IID_IAIMPServiceActionManager` и связанный с ним `IAIMPMenuItem` (`aimp.wrapped.menu.open`, подпись `AIMP Music Recap (Итоги)`) в `AIMP_MENUID_COMMON_UTILITIES`.
  4. Подключается хук событий `IAIMPServiceMessageDispatcher::Hook`.
  5. Если трек уже играет в момент загрузки плагина, он сразу подхватывается в активную сессию.
- В `Finalize()` незавершённая сессия корректно сбрасывается (если прослушано ≥ 15 сек), дожидается завершения потока генерации отчёта, снимается хук и удаляются расширения меню/действия.

### 2. Перехват событий и правила логирования
Плагин отслеживает следующие сообщения из `apiMessages.h`:
- `AIMP_MSG_EVENT_STREAM_START` / `AIMP_MSG_EVENT_STREAM_START_SUBTRACK` — фиксирует предыдущий трек (если он не был записан и прослушан достаточное время) и начинает новую сессию.
- `AIMP_MSG_EVENT_PLAYING_FILE_INFO` — дозаполняет метаданные, если теги пришли асинхронно (например, на потоках/CUE).
- `AIMP_MSG_EVENT_PLAYER_STATE` — ставит счётчик времени на паузу при `PAUSED`, возобновляет при `PLAYING` и финализирует трек при `STOPPED`.
- `AIMP_MSG_EVENT_STREAM_END` — естественное завершение трека (`event = "end"`, порог ≥ `3.0` сек).
- `AIMP_MSG_EVENT_FILEMARK` — обновляет оценку (`0..5`) для текущего трека, если пользователь поменял её во время воспроизведения.
- `AIMP_MSG_EVENT_TERMINATING` — сохраняет активную сессию при закрытии AIMP (порог ≥ `15.0` сек).

Порог фиксации при переключении/остановке (`event = "switch"`):
- минимум **15 секунд** фактического воспроизведения (время паузы не засчитывается), либо
- для коротких треков (`≤ 30` сек) — не менее **50%** длительности (и ≥ `3` сек).

### 3. Хранение лога (строго в профиле пользователя)
Начиная с версии **1.5.0**, `HistoryStore::Init` **никогда не пишет** в папку плагина (`<AIMP>\Plugins\`), чтобы корректно работать на системах с несколькими пользователями и при установке в `Program Files`:
1. База истории (`aimp_music_recap_history.db`), JSONL-лог (`aimp_music_recap_history.jsonl`) и готовый HTML-отчёт (`aimp_music_recap_report.html`) всегда сохраняются в папке профиля текущего пользователя AIMP: **`<AIMP_CORE_PATH_PROFILE>\aimp_music_recap\`** (обычно `%APPDATA%\AIMP\aimp_music_recap\`).
2. Крайний fallback (если профиль недоступен) — `%TEMP%\aimp_music_recap\`.

При построении отчёта плагин дополнительно **только для чтения** подхватывает старые базы от версий `1.0.x` (`<Profile>\aimp_wrapped\aimp_wrapped_history.db` и устаревшие файлы из папки плагина, если они остались), дедуплицируя события.

#### Формат лога
Ведётся одновременно:
- **SQLite** (`aimp_wrapped_history.db`, `journal_mode=WAL`):
  ```sql
  CREATE TABLE IF NOT EXISTS plays (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    ts INTEGER NOT NULL,
    year INTEGER NOT NULL,
    month INTEGER NOT NULL,
    day INTEGER NOT NULL,
    hour INTEGER NOT NULL,
    event TEXT NOT NULL,
    file_path TEXT NOT NULL,
    title TEXT,
    artist TEXT,
    album TEXT,
    album_artist TEXT,
    genre TEXT,
    year_tag TEXT,
    file_format TEXT,
    duration_sec REAL DEFAULT 0,
    listened_sec REAL DEFAULT 0,
    user_mark INTEGER DEFAULT 0
  );
  CREATE INDEX IF NOT EXISTS idx_plays_ym ON plays(year, month);
  CREATE INDEX IF NOT EXISTS idx_plays_ts ON plays(ts);
  ```
- **JSON Lines** (`aimp_wrapped_history.jsonl`): по одной JSON-записи на строку (удобно для ручного просмотра, резервного копирования и сторонних скриптов):
  ```json
  {"ts":1796416000,"iso":"2026-12-04T21:26:40","year":2026,"month":12,"day":4,"hour":21,"event":"end","title":"...","artist":"...","album":"...","genre":"...","year_tag":"...","format":"FLAC","file":"...","duration":215.00,"listened":215.00,"mark":5}
  ```

### 4. Потокобезопасное чтение базы AIMP (`Local.adb`)
- В AIMP 5.x фонотека хранится в бинарном формате `ADLMEMDB` (`Local.adb`).
- **Важный нюанс AIMP SDK**: методы `IAIMPServiceMusicLibrary` (`GetStorageByID`, `GetActiveStorage`, `GetStorage`) возвращают `E_ACCESSDENIED`, если вызывать их из фонового потока. Поэтому:
  1. `PrepareLibraryQueryOnMainThread()` выполняется **в главном потоке** внутри `OnExecute` (до запуска `std::thread`): получает `IAIMPMLDataStorage2` (`AIMPML_LOCALDATASTORAGE_ID` с резервом на `GetActiveStorage` / `GetStorage(0)`), формирует список из 14 полей (`FileName`, `Title`, `Artist`, `AlbumArtist`, `Album`, `Genre`, `Year`, `FileFormat`, `Duration`, `PlaybackCount`, `LastPlayback`, `Added`, `UserMark`, `Rating`).
  2. Выборка строк выполняется уже **в фоновом потоке** через `IAIMPMLDataProvider::GetData` (с резервом на передачу пустого `IAIMPMLDataFilter` и постраничный `IAIMPMLDataProvider2`), чтобы не блокировать UI плеера.
  3. Если какая-либо операция завершится ошибкой, точный `HRESULT` отображается прямо в строке «Источники» внутри HTML-отчёта.
- Поля `LastPlayback` и `Added` в формате Delphi `TDateTime` (дни с `1899-12-30`) конвертируются в Unix-время по формуле `(dt - 25569.0) * 86400.0`.

### 5. Логика объединения статистики («За всё время» vs «Этот год»)
- **За всё время (`allTime`)**:
  - Для треков из фонотеки берётся `max(PlaybackCount_из_БД, количество_в_логе)` — это защищает от двойного счёта, но учитывает прослушивания, которых ещё нет в БД.
  - Треки, прослушанные вне фонотеки (напрямую из папок/плейлистов), добавляются из локального лога.
  - Если `PlaybackCount == 0` у всей библиотеки, включается режим `fallbackByLibrary`: в отчёт выводятся рейтинги треков по оценкам `UserMark`, а также топы исполнителей/альбомов/жанров по количеству треков.
- **Этот год (`thisYear`)**:
  - Берёт все точные события текущего года из `aimp_wrapped_history.db`.
  - Дополнительно учитывает треки из БД AIMP, добавленные в этом году (`addedYear == currentYear` → все их `PlaybackCount` относятся к текущему году), а для старых треков с `lastPlaybackYear == currentYear` (если в логе их ещё нет) учитывает минимум 1 прослушивание в этом году.
- **Мульти-значения** в полях `Artist` и `Genre` (разделённые `;`) разбираются корректно, поэтому каждый исполнитель/жанр получает свою долю статистики.

### 6. Умное определение исполнителя (`src/artist_utils.h`)
Применяется одинаково при чтении `Local.adb`, **уже записанных** строк в `aimp_wrapped_history.db` и при записи новых событий:
1. Если `Artist` пуст или равен `.`, `..`, `-`, `Unknown`, `Unknown Artist`, `Неизвестный исполнитель` — используется `AlbumArtist`.
2. Если всё равно пусто:
   - Для путей внутри `files1` или `Downloads` (на любом уровне вложенности): артист парсится из имени файла (без расширения) **до первого `-`**. Если перед первым `-` стоит только номер трека (1–3 цифры, например `02 - Linkin Park - Given Up.mp3`), берётся фрагмент между первым и вторым `-`.
   - Для путей вида `D:\<Папка>\...`: берётся имя папки сразу после `D:\` и очищается:
     - удаляется всё в квадратных и круглых скобках: `\[[^\]]*\]`, `\([^)]*\)`;
     - удаляется всё, начиная с символов `●` / `•` (например, `● Дискография`);
     - удаляются суффиксы после тире: `- CD-коллекция`, `- CD-дискография`, `- Дискография`, `- Коллекция`, `- Discography`, `- Collection` (с учётом кириллицы в любом регистре через Win32 `CharLowerBuffW`);
     - удаляются хвостовые маркеры форматов/типов изданий: `lossless`, `FLAC`, `ALAC`, `mp3`, `AAC`, `AAC 320`, `FLAC LOSSLESS`, `CD`, `LPs`.
   - Для прочих путей вне `D:\` выполняется резервная попытка распарсить `Artist - Title` из имени файла или заголовка трека.

Примеры преобразований:
| Исходный путь | Результат |
|---|---|
| `D:\Дельфин [Vinyl]\1999 - Глубина резкости\02 - Я Буду Жить.flac` | `Дельфин` |
| `D:\Black Sabbath (mp3)\1970 - Paranoid\01.mp3` | `Black Sabbath` |
| `D:\Александр Башлачёв ● Дискография\1984\01.flac` | `Александр Башлачёв` |
| `D:\Звуки Му - CD-коллекция\2022\02.flac` | `Звуки Му` |
| `D:\(2006-2018) Cheese People - Дискография\01.mp3` | `Cheese People` |
| `D:\Anacondaz - Коллекция (ALAC)\01.m4a` | `Anacondaz` |
| `D:\Пик - Клаксон - Дискография\01.mp3` | `Пик - Клаксон` |
| `D:\files1\xarakter - no homo.mp3` | `xarakter` |
| `D:\files1\02 - Linkin Park - Given Up.mp3` | `Linkin Park` |
| `C:\Users\User\Downloads\Aphex Twin - Alberto Balsalm.flac` | `Aphex Twin` |

---

## Установка (для пользователей)

> Поддерживаются **оба варианта AIMP** — **32-bit (x86)** и **64-bit (x64)** (тестировалось на **AIMP 5.4.0.2715**).

1. **Через универсальный пакет `aimp_music_recap.aimppack`** (рекомендуется):
   - Если ранее стояла версия `1.0.0`/`1.0.1`, удалите старую папку `<AIMP>\Plugins\aimp_wrapped\` (история в `%APPDATA%\AIMP\aimp_wrapped\` сохранится).
   - Дважды кликните `aimp_music_recap.aimppack` (структура соответствует спецификации *AIMP Add-on Package*: 32-битная DLL в `aimp_music_recap\aimp_music_recap.dll`, 64-битная в `aimp_music_recap\x64\aimp_music_recap.dll`). Установщик AIMP автоматически выберет нужную архитектуру и установит плагин.
2. **Вручную из Releases**:
   - Для **AIMP 32-bit (x86)**: скачайте `aimp_music_recap-x86.dll`, переименуйте в `aimp_music_recap.dll` и положите в `C:\Program Files (x86)\AIMP\Plugins\aimp_music_recap\aimp_music_recap.dll`.
   - Для **AIMP 64-bit (x64)**: скачайте `aimp_music_recap-x64.dll`, переименуйте в `aimp_music_recap.dll` и положите в `C:\Program Files\AIMP\Plugins\aimp_music_recap\aimp_music_recap.dll`.
3. **Через PowerShell** (при сборке из исходников):
   - Закройте AIMP и в PowerShell **от имени администратора** выполните `.\install_plugin.ps1` — скрипт определит разрядность `AIMP.exe` по PE-заголовку (`0x014C` → x86, `0x8664` → x64), скопирует нужную DLL и выдаст группе `Users` права на запись в папку плагина.
4. Запустите (или перезапустите) AIMP и откройте **Утилиты → AIMP Music Recap (Итоги)**.

---

## Сборка из исходников

### Требования
- Windows
- Visual Studio / Build Tools с компонентом **MSVC C++ x86/x64** (C++17; скрипты сами находят последнюю установленную версию через `vswhere.exe`)
- PowerShell 5.1+ (для загрузки зависимостей и упаковки `.aimppack`)

### Шаги
```powershell
# 1. Скачать официальный AIMP SDK v5.40 и SQLite3 amalgamation
powershell -ExecutionPolicy Bypass -File .\setup_deps.ps1

# 2. Собрать обе версии (x64 + x86) и упаковать build\aimp_music_recap.aimppack и .zip
.\build_all.bat

# Либо по отдельности:
.\build_x64.bat   # -> build\x64\aimp_music_recap.dll
.\build_x86.bat   # -> build\x86\aimp_music_recap.dll
powershell -ExecutionPolicy Bypass -File .\pack_aimppack.ps1
```

Примечания:
- Исходники компилируются с `/utf-8` (критично для корректной кириллицы в HTML/JSON), `/MT` (статический CRT), `/O2`, `/W4`.
- Для **x86** файл `src\aimp_wrapped.def` обязателен: без него MSVC декорирует `__stdcall`-экспорт как `_AIMPPluginGetHeader@4`, тогда как AIMP ищет недекорированное имя `AIMPPluginGetHeader`. Скрипты сборки автоматически проверяют экспорт через `dumpbin /exports`.

### Структура универсального `.aimppack`
```text
aimp_music_recap.aimppack / aimp_music_recap.zip (ZIP)
└── aimp_music_recap/
    ├── aimp_music_recap.dll       # 32-bit (x86)
    ├── ReadMe.txt                     # Двуязычное описание (RU/EN)
    ├── LICENSE.txt                    # Лицензия MIT
    └── x64/
        └── aimp_music_recap.dll   # 64-bit (x64)
```

### Запуск тестов
После сборки можно скомпилировать и запустить `src/test_harness.cpp` для нужной архитектуры (x64 через `vcvars64.bat` или x86 через `vcvars32.bat`):
```bat
cl /nologo /std:c++17 /utf-8 /O2 /MT /EHsc /DUNICODE /D_UNICODE /DNOMINMAX ^
   /I sdk\Sources\Cpp /I third_party\sqlite /I src ^
   src\test_harness.cpp src\history_store.cpp src\report_generator.cpp build\x64\sqlite3.obj ^
   /Fe build\x64\test_harness.exe /Fo build\x64\ ^
   /link user32.lib shell32.lib ole32.lib advapi32.lib
build\x64\test_harness.exe
```
Тест проверяет:
- 12 кейсов `artist_utils::ResolveArtist`;
- загрузку `aimp_music_recap.dll`, наличие экспорта `AIMPPluginGetHeader`, имя и категорию плагина;
- генерацию валидного UTF-8 отчёта во временной директории `%TEMP%\aimp_wrapped_test_data\`.

---

## Частые вопросы / Устранение неполадок

- **В отчёте 0 треков и в строке «Источники» ошибка `0x80070005` (`E_ACCESSDENIED`)**:
  - Убедитесь, что используется актуальная сборка, где `PrepareLibraryQueryOnMainThread()` выполняется в главном потоке плеера.
- **Где лежат мои логи и отчёт?**
  - Всегда в папке профиля текущего пользователя AIMP: `%APPDATA%\AIMP\aimp_music_recap\` (или рядом с `Profile` в портативной версии AIMP). Папка `<AIMP>\Plugins\` остаётся чистой; старая история от 1.0.x подхватывается автоматически в режиме чтения.
- **Не удаётся заменить `aimp_music_recap.dll` при обновлении**:
  - Полностью закройте AIMP (проверьте, что он не свёрнут в трей) и выполните копирование/установку от имени администратора.
- **Графики «По месяцам» и «Суточный ритм» пустые сразу после установки**:
  - Встроенная база AIMP хранит только общее число запусков и дату последнего воспроизведения (`LastPlayback`). Помесячная и почасовая статистика автоматически наполняется по мере прослушивания треков с установленным плагином.

---

## Зависимости и лицензии

- Код плагина **AIMP Music Recap** распространяется под лицензией [MIT](LICENSE).
- При сборке используются внешние компоненты (загружаются скриптом `setup_deps.ps1` и не включены в репозиторий):
  - **AIMP SDK v5.40** (заголовки `api*.h`) — © Artem Izmaylov ([aimp.ru](https://www.aimp.ru/)).
  - **SQLite3 Amalgamation** — общественное достояние ([sqlite.org](https://www.sqlite.org/)).

