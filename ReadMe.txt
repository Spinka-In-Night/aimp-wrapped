AIMP Music Recap v1.0.2 (x86 & x64)
=====================================

[RU]
Плагин для AIMP (32-bit и 64-bit), который локально считает вашу статистику
прослушиваний и по нажатию «Утилиты -> AIMP Music Recap (Итоги)» открывает в
браузере офлайн HTML-страницу с итогами: за всё время и за текущий год.

Плагин работает полностью локально с вашими файлами и фонотекой AIMP —
к сторонним стриминговым сервисам он отношения не имеет.

Поддерживаемые версии:
- AIMP v5.40+ / v6.00+ (SDK v5.40), x86 (32-bit) и x64 (64-bit).
- Зависимости: только системные DLL Windows (USER32, SHELL32, ole32, KERNEL32).

Что показывает отчёт:
- Переключатель «За всё время / Этот год».
- Общее время прослушивания, число запусков, уникальные треки и исполнители.
- Топ-10 треков, исполнителей и альбомов.
- Жанры, форматы файлов и распределение по оценкам (1-5 звёзд).
- Активность по месяцам и по часам суток (на основе локального лога плагина).
- Компактная карточка для скриншота с сохранением в PNG.

Установка:
1. Если ранее стояла старая папка <AIMP>\Plugins\aimp_wrapped\ или
   aimp_spotify_wrapped\, удалите её (история в %APPDATA%\AIMP\aimp_wrapped\ сохранится).
2. Откройте aimp_music_recap.aimppack — установщик AIMP сам выберет x86 или x64,
   ЛИБО распакуйте папку aimp_music_recap в <AIMP>\Plugins\ (x64 DLL лежит в x64\).
3. Перезапустите AIMP и откройте «Утилиты -> AIMP Music Recap (Итоги)».

История изменений:
- 1.0.2 (2026-12-24):
  * Плагин переименован в AIMP Music Recap (aimp_music_recap.dll, пакет и метаданные),
    чтобы не путать ни с wrapper-плагинами, ни с сервисом Spotify.
  * История прослушиваний по-прежнему читается из %APPDATA%\AIMP\aimp_wrapped\.
- 1.0.1 (2026-12-24):
  * Удалён лишний fallback на legacy AIMP.db (AIMP 5+ сам конвертирует базу при старте).
  * Добавлен двуязычный ReadMe.txt и LICENSE.txt внутри пакета.
- 1.0.0 (2026-12-24):
  * Первый публичный релиз (x86 и x64).

--------------------------------------------------------------------

[EN]
A native C++ plugin for AIMP (32-bit and 64-bit) that tracks your local playback
history with timestamps and opens an offline HTML recap report from
"Utilities -> AIMP Music Recap".

Works entirely offline with your local AIMP library — not connected to any
external streaming service.

Compatibility:
- AIMP v5.40+ / v6.00+ (SDK v5.40), x86 (32-bit) and x64 (64-bit).
- Dependencies: Windows system DLLs only (USER32, SHELL32, ole32, KERNEL32).

Features:
- "All Time / This Year" toggle.
- Total listening time, play count, unique tracks & artists.
- Top 10 tracks, artists and albums.
- Genres, audio formats and ratings distribution (1-5 stars).
- Monthly and hourly activity charts based on the local playback log.
- Compact share card with offline PNG export.

Installation:
1. If upgrading from older aimp_wrapped / aimp_spotify_wrapped folder, delete it
   from <AIMP>\Plugins\ (your history in %APPDATA%\AIMP\aimp_wrapped\ is kept).
2. Open aimp_music_recap.aimppack (AIMP picks x86 or x64 automatically),
   OR extract aimp_music_recap folder into <AIMP>\Plugins\ (x64 DLL is in x64\).
3. Restart AIMP and open "Utilities -> AIMP Music Recap".

Source code & releases / Исходный код и релизы:
https://github.com/Spinka-In-Night/aimp-wrapped

License / Лицензия: MIT (see LICENSE.txt / см. LICENSE.txt)
