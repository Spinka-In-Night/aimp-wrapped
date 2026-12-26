AIMP Music Recap v1.5.0 (x86 & x64)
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

Возможности:
- 4 темы оформления в отчёте: Dark, Light, Modern (в стиле AIMP 6) и Classic (AIMP 2–4).
- Полная русская и английская локализация (автовыбор по языку интерфейса AIMP через
  IAIMPServiceMUI + AIMP_MSG_EVENT_LANGUAGE и штатные файлы Langs\english.lng / russian.lng,
  плюс переключатель RU/EN прямо в отчёте).
- Переключатель «За всё время / Этот год».
- Общее время прослушивания, число запусков, уникальные треки и исполнители.
- Топ-10 треков, исполнителей и альбомов, жанры, форматы и распределение по оценкам.
- Активность по месяцам и по часам суток (на основе локального лога плагина).
- Карточка итогов для скриншота с офлайн-экспортом в PNG в стиле выбранной темы.
- Отключаемые сезонные микроснежинки (только с 20 декабря по 10 января).
- Все данные (БД, лог и HTML-отчёт) хранятся строго в папке профиля AIMP
  (AIMP_CORE_PATH_PROFILE\aimp_music_recap\), не затрагивая папку Plugins.

Установка:
1. Если ранее стояла старая папка <AIMP>\Plugins\aimp_wrapped\, удалите её
   (накопленная история в %APPDATA%\AIMP\aimp_wrapped\ подхватывается автоматически).
2. Откройте aimp_music_recap.aimppack — установщик AIMP сам выберет x86 или x64,
   ЛИБО распакуйте папку aimp_music_recap в <AIMP>\Plugins\ (x64 DLL лежит в x64\).
3. Перезапустите AIMP и откройте «Утилиты -> AIMP Music Recap (Итоги)».

История изменений:
- 1.5.0 (2026-12-25):
  * Исправлено хранение данных: БД, лог и HTML-отчёт теперь всегда сохраняются строго
    в папке профиля пользователя (AIMP_CORE_PATH_PROFILE\aimp_music_recap\), а не в папке плагина.
    Старая история из %APPDATA%\AIMP\aimp_wrapped\ подхватывается автоматически без потерь.
  * Добавлена полная английская локализация (автовыбор по языку AIMP через IAIMPServiceMUI
    и AIMP_MSG_EVENT_LANGUAGE + штатные файлы Langs\english.lng и Langs\russian.lng +
    переключатель RU/EN в отчёте).
  * Добавлены 4 темы интерфейса: Dark, Light, Modern (AIMP 6) и Classic (AIMP 2–4),
    синхронизированные с экспортом карточки PNG.
  * Добавлены отключаемые сезонные новогодние микроснежинки (20 дек – 10 янв).
- 1.0.2 (2026-12-24):
  * Переименован в AIMP Music Recap (aimp_music_recap.*).
- 1.0.1 (2026-12-24):
  * Удалён лишний fallback на legacy AIMP.db, добавлены ReadMe.txt и LICENSE.txt.
- 1.0.0 (2026-12-24):
  * Первый публичный релиз (x86 и x64).

--------------------------------------------------------------------

[EN]
A native C++ plugin for AIMP (32-bit and 64-bit) that tracks your local playback
history with timestamps and opens an offline HTML recap report from
"Utilities -> AIMP Music Recap (Summary)".

Works entirely offline with your local AIMP library — not connected to any
external streaming service.

Compatibility:
- AIMP v5.40+ / v6.00+ (SDK v5.40), x86 (32-bit) and x64 (64-bit).
- Dependencies: Windows system DLLs only (USER32, SHELL32, ole32, KERNEL32).

Features:
- 4 built-in report themes: Dark, Light, Modern (AIMP 6 style), and Classic (AIMP 2–4).
- Full English & Russian localization (auto-follows AIMP's UI language via IAIMPServiceMUI
  and AIMP_MSG_EVENT_LANGUAGE, bundled Langs\english.lng & russian.lng, plus RU/EN toggle).
- "All Time / This Year" toggle.
- Total listening time, play count, unique tracks & artists.
- Top 10 tracks, artists & albums, genres, formats, and ratings distribution (1–5 stars).
- Monthly & hourly activity charts based on the local playback log.
- Compact share card with offline PNG export matching the active theme.
- Toggleable holiday micro-snowflakes (active Dec 20 – Jan 10 only).
- All plugin data (DB, log, HTML report) is stored strictly in AIMP's user profile folder
  (AIMP_CORE_PATH_PROFILE\aimp_music_recap\), never writing into the Plugins directory.

Installation:
1. If upgrading from older aimp_wrapped folder, delete <AIMP>\Plugins\aimp_wrapped\
   (existing history in %APPDATA%\AIMP\aimp_wrapped\ is loaded automatically).
2. Open aimp_music_recap.aimppack (AIMP picks x86 or x64 automatically),
   OR extract aimp_music_recap folder into <AIMP>\Plugins\ (x64 DLL is in x64\).
3. Restart AIMP and open "Utilities -> AIMP Music Recap (Summary)".

Source code & releases / Исходный код и релизы:
https://github.com/Spinka-In-Night/aimp-wrapped

License / Лицензия: MIT (see LICENSE.txt / см. LICENSE.txt)
