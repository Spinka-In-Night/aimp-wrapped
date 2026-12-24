AIMP Spotify Wrapped v1.0.1 (x86 & x64)
=========================================

[RU]
Нативный C++ плагин для AIMP (32-bit и 64-bit), который в фоне записывает
историю прослушиваний с точными датами и генерирует интерактивный офлайн
HTML-отчёт в стиле Spotify Wrapped.

Отказ от ответственности: плагин не аффилирован со Spotify AB и не связан
с официальным сервисом Spotify. Проект вдохновлён форматом «Spotify Wrapped».

Поддерживаемые версии:
- AIMP v5.40+ (SDK v5.40), x86 (32-bit) и x64 (64-bit).
- Зависимости: только системные DLL Windows (USER32, SHELL32, ole32, KERNEL32).

Возможности:
- Пункт меню «Утилиты -> AIMP Spotify Wrapped (Итоги)» и действие для горячей клавиши.
- Фоновый перехват событий плеера и запись истории в SQLite (aimp_wrapped_history.db)
  и JSON Lines (aimp_wrapped_history.jsonl) в папке плагина или %APPDATA%\AIMP\aimp_wrapped\.
- Потокобезопасное чтение базы фонотеки AIMP 5 (Local.adb) через официальный
  интерфейс IAIMPServiceMusicLibrary.
- Умное определение исполнителя для пустых тегов и «.» по имени папки/файла.
- Самодостаточный HTML-отчёт (тёмная тема, переключатель «За всё время / Этот год»,
  топы треков/исполнителей/альбомов/жанров/форматов, распределение по оценкам,
  графики по месяцам и часам, режим скриншота и сохранение карточки в PNG).

Установка:
1. Откройте aimp_wrapped.aimppack (установщик AIMP автоматически выберет x86 или x64),
   ЛИБО распакуйте папку aimp_wrapped в <AIMP>\Plugins\ (для x64 используйте DLL из x64\).
2. Перезапустите AIMP и откройте «Утилиты -> AIMP Spotify Wrapped (Итоги)».

История изменений:
- 1.0.1 (2026-12-24):
  * Плагин переименован в AIMP Spotify Wrapped (в InfoGet, меню, HTML-отчёте и метаданных).
  * Удалён избыточный fallback на legacy AIMP.db (AIMP 5 сам конвертирует базу при старте).
  * Добавлен двуязычный ReadMe.txt и LICENSE.txt внутри пакета.
- 1.0.0 (2026-12-24):
  * Первый публичный релиз (x86 и x64).

--------------------------------------------------------------------

[EN]
A native C++ plugin for AIMP (32-bit and 64-bit) that logs your playback
history with exact timestamps in the background and generates a self-contained
offline Spotify Wrapped-style HTML report.

Disclaimer: Not affiliated with Spotify AB. Inspired by the Spotify Wrapped format.

Compatibility:
- AIMP v5.40+ (SDK v5.40), x86 (32-bit) and x64 (64-bit).
- Dependencies: Windows system DLLs only (USER32, SHELL32, ole32, KERNEL32).

Features:
- Menu item "Utilities -> AIMP Spotify Wrapped" and a hotkey-bindable action.
- Background playback event tracking stored in SQLite (aimp_wrapped_history.db)
  and JSON Lines (aimp_wrapped_history.jsonl) in the plugin folder or %APPDATA%\AIMP\aimp_wrapped\.
- Thread-safe reading of AIMP 5 Music Library (Local.adb) via IAIMPServiceMusicLibrary.
- Smart artist inference for empty / "." Artist tags from folder or filename.
- Offline dark-theme HTML report (All Time / This Year toggle, Top 10 tracks/artists/albums,
  genres, formats, ratings distribution, monthly & hourly charts, share card PNG export).

Installation:
1. Open aimp_wrapped.aimppack (AIMP installer automatically picks x86 or x64),
   OR extract the aimp_wrapped folder into <AIMP>\Plugins\ (x64 DLL is in aimp_wrapped\x64\).
2. Restart AIMP and open "Utilities -> AIMP Spotify Wrapped".

Source code & releases / Исходный код и релизы:
https://github.com/Spinka-In-Night/aimp-wrapped

License / Лицензия: MIT (see LICENSE.txt / см. LICENSE.txt)
