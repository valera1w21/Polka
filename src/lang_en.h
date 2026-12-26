/* Английские надписи Полки. В каждой паре слева — русская надпись ровно так, как
   она написана в коде (в TR или TR_LATER), справа — она же по-английски.

   Этот файл вставляется внутрь таблицы в lang.c, отдельно его не собрать.

   Правила (их проверяет tools/check_lang.py, а значит и GitHub при каждом изменении):
     — у каждой надписи из кода здесь есть пара, лишних пар нет;
     — вставки (%s, %d) в переводе те же и в том же порядке;
     — табуляции, нулевые символы и пробелы по краям — как в русской;
     — все символы есть в шрифте вида DOS.
   Кавычки в английском — “такие”, апостроф — ’. Надписи вида DOS и подписи кнопок
   должны помещаться в своё место: после правки — посмотреть на экране.

   Названий настроек Windows здесь нет: они в winsettings.c, рядом с русскими. */

/* ---------- Название, группы, вкладки ---------- */
{ L"Полка", L"Polka" },
{ L"Игры", L"Games" },
{ L"Код", L"Code" },
{ L"Остальное", L"Other" },
{ L"Новое", L"New" },
{ L"Недавние", L"Recent" },
{ L"Найдено", L"Found" },
{ L"Все", L"All" },
{ L"НОВОЕ", L"NEW" },
{ L"Игра", L"Game" },

/* ---------- Виды и общие слова ---------- */
{ L"Основной", L"Main" },
{ L"Классика", L"Classic" },
{ L"Настройки", L"Settings" },
{ L"Поиск", L"Search" },
{ L"Закрыть", L"Close" },
{ L"Имя", L"Name" },
{ L"Ничего не найдено", L"Nothing found" },
{ L"Пусто", L"Empty" },
{ L"Открыть: %s", L"Open: %s" },
{ L"ЦП", L"CPU" },
{ L"Память", L"RAM" },
{ L"Видео", L"GPU" },

/* ---------- Основной вид (theme_main.c) ---------- */
{ L"Компьютер", L"Computer" },
{ L"Посмотреть всё  ›", L"See all  ›" },
{ L"%s — занято", L"%s — taken" },
{ L"Горячая клавиша выключена", L"Hotkey is off" },
{ L"Вид  F2", L"View  F2" },
{ L"Начни печатать, чтобы найти…", L"Start typing to search…" },
{ L"Ничего не найдено. Backspace — стереть, Esc — очистить поиск.",
  L"Nothing found. Backspace — delete, Esc — clear the search." },
{ L"Здесь появится то, что ты запускал через полку.",
  L"Things you launch from the shelf will show up here." },
{ L"Здесь появится то, что ты скачаешь, — сразу, как только докачается.",
  L"Things you download will show up here — as soon as the download finishes." },
{ L"Пусто. Перетащи сюда файл или папку мышью — или правая кнопка → «Добавить файл».",
  L"Empty. Drag a file or folder here — or right-click → “Add a file”." },
{ L"↑↓ выбор  ·  Enter открыть  ·  Tab следующий раздел  ·  правая кнопка — на полку  ·  Esc стереть поиск",
  L"↑↓ select  ·  Enter open  ·  Tab next section  ·  right-click — to the shelf  ·  Esc clear the search" },
{ L"↑↓←→ выбор  ·  Enter запуск  ·  Tab группа  ·  печатай — поиск  ·  Del убрать  ·  Esc закрыть",
  L"↑↓←→ select  ·  Enter launch  ·  Tab group  ·  type — search  ·  Del remove  ·  Esc close" },

/* ---------- Классика (theme_classic.c) ---------- */
{ L"В папке / что это", L"Folder / what it is" },
{ L"Вид (F2)", L"View (F2)" },
{ L"Поиск:", L"Search:" },
{ L"%s — занято другой программой", L"%s — taken by another program" },
{ L"Стрелки — выбор    Enter — открыть    Tab — следующий раздел    Правая кнопка — на полку    Esc — стереть поиск",
  L"Arrows — select    Enter — open    Tab — next section    Right-click — to the shelf    Esc — clear the search" },
{ L"Стрелки — выбор    Enter — запуск    Tab — группа    Буквы — поиск    Del — убрать    Esc — закрыть",
  L"Arrows — select    Enter — launch    Tab — group    Letters — search    Del — remove    Esc — close" },

/* ---------- DOS (theme_dos.c): всё стоит по клеткам ---------- */
{ L"C:\\ПОЛКА\\ИГРЫ", L"C:\\POLKA\\GAMES" },
{ L"C:\\ПОЛКА\\КОД", L"C:\\POLKA\\CODE" },
{ L"C:\\ПОЛКА\\ПРОЧЕЕ", L"C:\\POLKA\\OTHER" },
{ L"  Полка    Вид    Группа    Поиск    Настройки", L"  Polka    View    Group    Search    Settings" },
/* подписи клавиш F1…F10: не длиннее шести букв (у F10 — пяти) */
{ L"Помощь", L"Help" },
{ L"Вид", L"View" },
{ L"Группа", L"Group" },
{ L"Пуск", L"Run" },
{ L"Папка", L"Folder" },
{ L"Добав", L"Add" },
{ L"Убрать", L"Remove" },
{ L"Настр", L"Setup" },
{ L"Выход", L"Quit" },
{ L"Тип", L"Type" },
{ L"%d шт.", L"%d total" },
{ L" Поиск: %s ", L" Search: %s " },
{ L"Где / что это", L"Where / what it is" },
{ L" занято", L" in use" },
{ L"C:\\ПОЛКА>%s", L"C:\\POLKA>%s" },
{ L"ЦП %s  ОЗУ %s  ГП %s ", L"CPU %s  RAM %s  GPU %s " },

/* ---------- Строка состояния: что сейчас произошло (actions.c, input.c) ---------- */
{ L"Ответ %s скопирован — можно вставить Ctrl+V.", L"Answer %s copied — paste it with Ctrl+V." },
{ L"«%s» теперь в группе «%s».", L"“%s” is now in the “%s” group." },
{ L"Это нельзя положить на полку: у него нет файла на диске.", L"This can’t go on the shelf: it has no file on disk." },
{ L"«%s» теперь на полке, в группе «%s».", L"“%s” is now on the shelf, in the “%s” group." },
{ L"«%s» теперь на полке.", L"“%s” is now on the shelf." },
{ L"«%s» убрано с полки.", L"“%s” removed from the shelf." },
{ L"«%s» убрано с полки (файл на месте). Вернуть: F9 → «Вернуть значки».",
  L"“%s” removed from the shelf (the file is still there). To undo: F9 → “Bring back removed icons”." },
{ L"Добавлено в «%s»: %s", L"Added to “%s”: %s" },
{ L"На полку положено: %d. Сами файлы остались где лежали.", L"Put on the shelf: %d. The files themselves stay where they were." },
{ L"Свежее из Загрузок стоит по времени. Оставить его на полке — Ctrl+1, 2 или 3.",
  L"New downloads are ordered by time. To keep one on the shelf — Ctrl+1, 2 or 3." },
{ L"Своё место у значка — внутри группы: открой «Игры», «Код» или «Остальное».",
  L"An icon has its own place inside a group: open “Games”, “Code” or “Other”." },
{ L"Теперь ищу и в %s", L"Now also searching in %s" },
{ L"Больше не ищу в %s", L"No longer searching in %s" },
{ L"Поиск: просто начни печатать — программы, файлы, настройки, калькулятор.",
  L"Search: just start typing — programs, files, settings, calculator." },

/* ---------- Перетаскивание (drag.c) ---------- */
{ L"Отпусти — «%s» встанет сюда.  Esc — отмена", L"Release — “%s” will go here.  Esc — cancel" },
{ L"Отпусти — «%s» переедет в «%s», на это место.  Esc — отмена",
  L"Release — “%s” will move to “%s”, to this spot.  Esc — cancel" },
{ L"Отпусти — «%s» переедет в «%s».  Esc — отмена", L"Release — “%s” will move to “%s”.  Esc — cancel" },
{ L"Сюда нельзя: своё место у значка — внутри группы («Игры», «Код», «Остальное»).  Esc — отмена",
  L"Not here: an icon has its own place inside a group (“Games”, “Code”, “Other”).  Esc — cancel" },
{ L"Тащи к значкам своей группы или на другую группу.  Esc — отмена",
  L"Drag it to the icons of its own group or onto another group.  Esc — cancel" },
{ L"Отпусти — положу на полку, в «%s». Сам файл останется где лежит.",
  L"Release — I’ll put it on the shelf, in “%s”. The file itself stays where it is." },
{ L"Отпусти — положу на полку, группу подберу сама. Сам файл останется где лежит.",
  L"Release — I’ll put it on the shelf and pick the group myself. The file itself stays where it is." },

/* ---------- Вопросы и окна выбора файла (actions.c, glazok.c, pick.c) ---------- */
{ L"Убрать «%s» с полки?\nСам файл или папка останутся на месте.",
  L"Remove “%s” from the shelf?\nThe file or folder itself stays where it is." },
{ L"Папка в группу «%s»", L"Folder for the “%s” group" },
{ L"Файл в группу «%s»", L"File for the “%s” group" },
{ L"Программы, ярлыки и файлы\0*.*\0", L"Programs, shortcuts and files\0*.*\0" },
{ L"Все файлы\0*.*\0", L"All files\0*.*\0" },
{ L"Забыть свой порядок значков?\nВ каждой группе они снова встанут по алфавиту.",
  L"Forget your own icon order?\nIn every group the icons will go back to alphabetical order." },
{ L"Забыть все переносы между группами?\nЗначки разложатся заново, как в первый раз.",
  L"Forget all moves between groups?\nThe icons will be sorted again, like the first time." },
{ L"Файл со значками для вида «Классика» (например, shell32.dll от Windows 98)",
  L"Icon file for the “Classic” view (for example, shell32.dll from Windows 98)" },
{ L"Файлы со значками (*.dll, *.mun, *.exe, *.icl)\0*.dll;*.mun;*.exe;*.icl\0Все файлы\0*.*\0",
  L"Icon files (*.dll, *.mun, *.exe, *.icl)\0*.dll;*.mun;*.exe;*.icl\0All files\0*.*\0" },
{ L"В этом файле нет нужных значков.\n\n"
  L"В Windows 10 и 11 значки shell32 лежат не в самом shell32.dll, а в\n"
  L"C:\\Windows\\SystemResources\\shell32.dll.mun (но они уже современные).\n"
  L"Значки Windows 95 — в shell32.dll от самой Windows 95 или 98.",
  L"This file doesn’t have the icons that are needed.\n\n"
  L"In Windows 10 and 11 the shell32 icons are not in shell32.dll itself but in\n"
  L"C:\\Windows\\SystemResources\\shell32.dll.mun (and those are the modern ones).\n"
  L"Windows 95 icons are in shell32.dll from Windows 95 or 98 itself." },
{ L"Где ещё искать файлы", L"Where else to search for files" },
{ L"Где лежит «Глазок»", L"Where “Glazok” is" },
{ L"Программы (*.exe)\0*.exe\0Все файлы\0*.*\0", L"Programs (*.exe)\0*.exe\0All files\0*.*\0" },

/* ---------- Справка по клавишам, F1 (actions.c) ---------- */
{ L"Полка — клавиши", L"Polka — keys" },
{ L"Стрелки — выбор значка, Tab — следующая группа\n"
  L"Enter — запустить, Esc — стереть поиск / закрыть полку\n"
  L"Просто печатай — это поиск, Backspace — стереть букву\n\n"
  L"F1 — эта справка          F2 — сменить вид\n"
  L"F3 — очистить поиск       F4 — перенести в следующую группу\n"
  L"F5 — запустить            F6 — показать в папке\n"
  L"F7 — добавить файл        F8 или Del — убрать с полки\n"
  L"F9 — настройки            F10 — спрятать полку\n"
  L"Ctrl+1 / 2 / 3 — перенести в Игры / Код / Остальное\n"
  L"Ctrl+стрелки — переставить значок среди соседей\n\n"
  L"Мышью: значок можно перетащить на другое место или в другую группу,\n"
  L"а файл или папку из Проводника — прямо на полку.",
  L"Arrows — pick an icon, Tab — next group\n"
  L"Enter — launch, Esc — clear the search / close the shelf\n"
  L"Just type — that’s the search, Backspace — delete a letter\n\n"
  L"F1 — this help            F2 — change the view\n"
  L"F3 — clear the search     F4 — move to the next group\n"
  L"F5 — launch               F6 — show in folder\n"
  L"F7 — add a file           F8 or Del — remove from the shelf\n"
  L"F9 — settings             F10 — hide the shelf\n"
  L"Ctrl+1 / 2 / 3 — move to Games / Code / Other\n"
  L"Ctrl+arrows — move the icon among its neighbors\n\n"
  L"With the mouse: drag an icon to another place or another group,\n"
  L"and drag a file or folder from File Explorer straight onto the shelf." },

/* ---------- Горячая клавиша (hotkey.c, actions.c, main.c) ---------- */
{ L"Ctrl+Alt+Пробел", L"Ctrl+Alt+Space" },
{ L"Ctrl+Win+Alt+Пробел", L"Ctrl+Win+Alt+Space" },
{ L"Без горячей клавиши", L"No hotkey" },
{ L"Горячая клавиша занята", L"The hotkey is taken" },
{ L"%s уже занято другой программой. Выбери другое сочетание.",
  L"%s is already taken by another program. Pick a different shortcut." },
{ L"%s занято другой программой. Выбери другое: правая кнопка по значку → «Настройки…».",
  L"%s is taken by another program. Pick another one: right-click the icon → “Settings…”." },

/* ---------- Значок у часов и запуск (main.c) ---------- */
{ L"Полка %s — %s", L"Polka %s — %s" },
{ L"Полка %s", L"Polka %s" },
{ L"Открыть: %s или задержи мышь в левом верхнем углу. Настройки — правой кнопкой по этому значку.",
  L"To open: %s or hold the mouse in the top-left corner. Settings — right-click this icon." },
{ L"значок у часов", L"the icon by the clock" },
{ L"Полка работает", L"Polka is running" },
{ L"Теперь у тебя Полка %s.", L"You now have Polka %s." },
{ L"Полка обновилась", L"Polka has been updated" },
{ L"Не удалось создать окно полки.", L"Couldn’t create the shelf window." },

/* ---------- Меню (menus.c) ---------- */
{ L"Есть обновление: Полка %s…", L"Update available: Polka %s…" },
{ L"Открыть полку\t%s", L"Open the shelf\t%s" },
{ L"Открыть полку", L"Open the shelf" },
{ L"Настройки…\tF9", L"Settings…\tF9" },
{ L"Закрыть полку (значки вернутся на стол)", L"Quit Polka (icons return to the desktop)" },
{ L"Добавить файл в «%s»…\tF7", L"Add a file to “%s”…\tF7" },
{ L"Добавить папку в «%s»…", L"Add a folder to “%s”…" },
{ L"Открыть\tEnter", L"Open\tEnter" },
{ L"В «%s»\tCtrl+%d", L"Move to “%s”\tCtrl+%d" },
{ L"На полку, в «%s»\tCtrl+%d", L"Put on the shelf, in “%s”\tCtrl+%d" },
{ L"Показать в папке\tF6", L"Show in folder\tF6" },
{ L"Показать в папке", L"Show in folder" },
{ L"Свойства", L"Properties" },
{ L"Убрать с полки\tDel", L"Remove from the shelf\tDel" },
{ L"Скопировать ответ\tEnter", L"Copy the answer\tEnter" },

/* ---------- Поиск (search.c) ---------- */
{ L"Калькулятор", L"Calculator" },
{ L"На полке", L"On the shelf" },
{ L"Программы", L"Programs" },
{ L"Файлы и папки", L"Files and folders" },
{ L"Настройки Windows", L"Windows settings" },
{ L"Enter — скопировать ответ", L"Enter — copy the answer" },
{ L"Приложение", L"App" },
{ L"ищу…", L"searching…" },
{ L"без индекса Windows — только Загрузки и свои папки", L"no Windows index — only Downloads and your own folders" },
{ L"поиск Windows недоступен", L"Windows Search is unavailable" },
{ L"Искать «%s» везде — в Проводнике", L"Search for “%s” everywhere — in File Explorer" },
{ L"Откроется поиск Windows по твоей папке пользователя", L"Opens a Windows search of your user folder" },
{ L"Настройка Windows", L"Windows setting" },

/* ---------- Окно настроек: рамка (settings_window.c) ---------- */
{ L"↑↓ выбор  ·  ←→ изменить  ·  Enter — нажать  ·  Esc — закрыть",
  L"↑↓ select  ·  ←→ change  ·  Enter — press  ·  Esc — close" },
{ L"Настройки Полки", L"Polka Settings" },
{ L"Стрелки — выбор и смена, Enter — нажать", L"Arrows — select and change, Enter — press" },
{ L" Настройки Полки ", L" Polka Settings " },
{ L"Версия %s", L"Version %s" },
{ L"↑↓ выбор   ←→ менять   Enter нажать   Esc выход", L"↑↓ select   ←→ change   Enter press   Esc exit" },
{ L"Полка — настройки", L"Polka — settings" },

/* ---------- Окно настроек: строки (settings_page.c).
   В виде DOS подпись кнопки вместе с пояснением справа — не длиннее 52 клеток. ---------- */
{ L"Как в Windows", L"Same as Windows" },
{ L"Внешний вид", L"Appearance" },
{ L"Вид полки", L"Shelf view" },
{ L"Размер значков", L"Icon size" },
{ L"Маленькие", L"Small" },
{ L"Обычные", L"Normal" },
{ L"Крупные", L"Large" },
{ L"Картинки игр", L"Game pictures" },
{ L"Значки Steam", L"Steam icons" },
{ L"Чёткие обложки", L"Sharp covers" },
{ L"Игры из Epic, GOG, Ubisoft и Riot", L"Games from Epic, GOG, Ubisoft and Riot" },
{ L"Значки Классики", L"Classic view icons" },
{ L"Из файла", L"From a file" },
{ L"Свои, в стиле 95", L"Built-in, 95 style" },
{ L"Показывать загрузку компьютера", L"Show computer load" },
{ L"«Посмотреть всё» открывает", L"“See all” opens" },
{ L"Диспетчер задач", L"Task Manager" },

{ L"Открытие", L"Opening the shelf" },
{ L"Горячая клавиша", L"Hotkey" },
{ L"%s (занята!)", L"%s (taken!)" },
{ L"Угол экрана", L"Screen corner" },
{ L"Выключен", L"Off" },
{ L"Левый верхний", L"Top left" },
{ L"Правый верхний", L"Top right" },
{ L"Левый нижний", L"Bottom left" },
{ L"Правый нижний", L"Bottom right" },
{ L"Сколько держать мышь в углу", L"Corner hold time" },
{ L"0,2 сек — быстро", L"0.2 s — fast" },
{ L"0,3 сек — обычно", L"0.3 s — normal" },
{ L"0,6 сек — медленно", L"0.6 s — slow" },

{ L"Во время игры", L"While gaming" },
{ L"Полка молчит, пока игра на весь экран", L"Stay quiet while a game is full screen" },
{ L"«Не беспокоить» от самой Windows", L"Windows’ own “Do not disturb”" },
{ L"откроет Параметры", L"opens Settings" },

{ L"Рабочий стол", L"Desktop" },
{ L"Прятать значки на столе", L"Hide desktop icons" },
{ L"Вернуть значки, убранные с полки", L"Bring back removed icons" },
{ L"вернула: %d", L"brought back: %d" },
{ L"убрано: %d", L"removed: %d" },
{ L"ничего не убрано", L"nothing removed" },
{ L"Открыть папку рабочего стола", L"Open the Desktop folder" },

{ L"Настройки Windows в поиске", L"Windows settings in search" },
{ L"Не искать в папке", L"Stop searching in" },
{ L"Искать ещё в папке…", L"Also search in…" },
{ L"Загрузки, стол, Документы — всегда", L"Downloads, Desktop, Documents — always" },

{ L"Обновления", L"Updates" },
{ L"Проверять самой (раз в 6 часов)", L"Check automatically (every 6 hours)" },
{ L"Обновить…", L"Update…" },
{ L"Проверить сейчас", L"Check now" },
{ L"есть %s", L"%s is out" },
{ L"у тебя %s", L"you have %s" },

{ L"Копия полки", L"Shelf backup" },
{ L"Сохранить полку в файл…", L"Save the shelf to a file…" },
{ L"группы, порядок, настройки", L"groups, order, settings" },
{ L"Загрузить полку из файла…", L"Load the shelf from a file…" },
{ L"заменит нынешнюю", L"replaces the current one" },

{ L"Система", L"System" },
{ L"Запускать вместе с Windows", L"Start with Windows" },
{ L"Разложить по группам заново", L"Sort into groups again" },
{ L"забыть переносы", L"forget the moves" },
{ L"Расставить по алфавиту заново", L"Sort alphabetically again" },
{ L"забыть свой порядок", L"forget your order" },
{ L"Закрыть Полку", L"Quit Polka" },
{ L"значки вернутся на стол", L"icons return to the desktop" },

/* ---------- Копия полки: сохранить и загрузить (actions.c, backup.c) ---------- */
{ L"Сохранённая полка (*.polka)\0*.polka\0Все файлы\0*.*\0", L"Saved shelf (*.polka)\0*.polka\0All files\0*.*\0" },
{ L"Сохранить полку в файл", L"Save the shelf to a file" },
{ L"Моя полка", L"My shelf" },
{ L"Полка сохранена в файл:\n%s\n\n"
  L"В нём группы, свой порядок, свои значки и настройки. Положи его туда, где он "
  L"переживёт переустановку Windows: на другой диск, флешку или в облако.",
  L"The shelf is saved to the file:\n%s\n\n"
  L"It holds your groups, your order, the icons you added and the settings. Keep it somewhere that "
  L"survives reinstalling Windows: another drive, a USB stick or the cloud." },
{ L"Не получилось записать файл:\n%s\n\nВыбери другую папку.", L"Couldn’t write the file:\n%s\n\nPick another folder." },
{ L"Загрузить полку из файла", L"Load the shelf from a file" },
{ L"Загрузить полку из этого файла?\n\n"
  L"Нынешние группы, свой порядок, свои значки и настройки заменятся теми, что в файле. "
  L"Сами программы и файлы на компьютере не трогаются.\n\n"
  L"Хочешь сначала сохранить нынешнюю полку — нажми «Нет» и выбери «Сохранить полку в файл».",
  L"Load the shelf from this file?\n\n"
  L"The current groups, order, added icons and settings will be replaced with the ones in the file. "
  L"The programs and files on the computer are not touched.\n\n"
  L"To save the current shelf first, press “No” and choose “Save the shelf to a file”." },
{ L"\n\nПропущено строк: %d (сетевые пути и то, что не удалось понять).",
  L"\n\nLines skipped: %d (network paths and anything that couldn’t be understood)." },
{ L"Полка загружена из файла.\n\n"
  L"Своих значков: %d\nПереносов между группами: %d\nЗначков со своим местом: %d\n"
  L"Убранных значков: %d\nПапок для поиска: %d\nНастроек: %d%s",
  L"The shelf is loaded from the file.\n\n"
  L"Icons you added: %d\nMoves between groups: %d\nIcons with their own place: %d\n"
  L"Removed icons: %d\nSearch folders: %d\nSettings: %d%s" },
{ L"Этот файл сохранён более новой Полкой.\nСначала обнови Полку, потом загрузи его.",
  L"This file was saved by a newer Polka.\nUpdate Polka first, then load it." },
{ L"Это не сохранённая полка.\nНужен файл, который сделала кнопка «Сохранить полку в файл».",
  L"This is not a saved shelf.\nYou need a file made by the “Save the shelf to a file” button." },
{ L"Не получилось прочитать файл.", L"Couldn’t read the file." },
{ L"# Полка: сохранённая полка. Это обычный текст — можно открыть Блокнотом.",
  L"# Polka: a saved shelf. This is plain text — you can open it in Notepad." },
{ L"# Вернуть: Полка → Настройки (F9) → «Загрузить полку из файла…»",
  L"# To restore: Polka → Settings (F9) → “Load the shelf from a file…”" },

/* ---------- Обновление: сообщения (app_update.c, update.c) ---------- */
{ L"Уже проверяю или качаю обновление — секунду.", L"Already checking or downloading an update — one second." },
{ L"У тебя последняя версия — %s.", L"You have the latest version — %s." },
{ L"Не получилось спросить GitHub.", L"Couldn’t reach GitHub." },
{ L"Новая Полка на месте, но не запустилась. Запусти Polka.exe сам.",
  L"The new Polka is in place but didn’t start. Start Polka.exe yourself." },
{ L"Уже что-то качаю — попробуй через минуту.", L"Already downloading something — try again in a minute." },
{ L"Нет связи с GitHub. Проверь интернет.", L"No connection to GitHub. Check your internet." },
{ L"В Windows не нашлась winhttp.dll — обновляться нечем.", L"winhttp.dll wasn’t found in Windows — nothing to update with." },
{ L"Странный адрес обновления — не https.", L"Strange update address — not https." },
{ L"На GitHub ещё нет ни одного выпуска (или репозиторий закрыт).",
  L"There are no releases on GitHub yet (or the repository is private)." },
{ L"GitHub просит подождать (слишком много запросов). Попробую позже.",
  L"GitHub asks to wait (too many requests). I’ll try again later." },
{ L"GitHub ответил ошибкой.", L"GitHub answered with an error." },
{ L"Файл обновления подозрительно большой — не качаю.", L"The update file is suspiciously large — not downloading it." },
{ L"В последнем выпуске на GitHub нет Polka.exe с подписью (Polka.exe.sig2).",
  L"The latest release on GitHub has no signed Polka.exe (Polka.exe.sig2)." },
{ L"В этой Полке нет ключа подписи — обновлять вслепую не буду.",
  L"This Polka has no signing key — I won’t update blindly." },
{ L"Подпись не сошлась! Файл с GitHub не твой или испорчен — ничего не менял.",
  L"The signature doesn’t match! The file from GitHub isn’t genuine or is damaged — nothing was changed." },
{ L"Не могу записать файл рядом с Polka.exe. Может, она лежит в Program Files? Перенеси папку, например, в Документы.",
  L"Can’t write a file next to Polka.exe. Maybe it’s in Program Files? Move the folder, for example, to Documents." },
{ L"Не получилось отодвинуть старую Полку. Ничего не поменял.", L"Couldn’t move the old Polka aside. Nothing was changed." },
{ L"Не получилось поставить новую Полку. Вернул старую.", L"Couldn’t put the new Polka in place. The old one is back." },

/* ---------- Окно обновления (update_window.c) ---------- */
{ L"Пропустить эту версию", L"Skip this version" },
{ L"Пропустить", L"Skip" },
{ L"Обновить", L"Update" },
{ L"Позже", L"Later" },
{ L"Перезапустить", L"Restart" },
{ L"Потом", L"Not now" },
{ L"Обновление готово", L"Update is ready" },
{ L"Не получилось обновить", L"Update failed" },
{ L"Обновляю Полку…", L"Updating Polka…" },
{ L"Есть обновление", L"Update available" },
{ L"Полка %s  →  %s", L"Polka %s  →  %s" },
{ L"Проверяю подпись…", L"Checking the signature…" },
{ L"Качаю с GitHub…  %d%%", L"Downloading from GitHub…  %d%%" },
{ L"Описания нет — просто новая версия.", L"No description — just a new version." },
{ L"Подпись сошлась, новая Полка на месте. «Перезапустить» — займёт секунду. "
  L"Или «Потом»: обновится при следующем запуске.",
  L"The signature matches and the new Polka is in place. “Restart” takes a second. "
  L"Or “Not now”: it will update the next time it starts." },
{ L"Что нового", L"What’s new" },
{ L"Что нового:", L"What’s new:" },
{ L"Обновление Полки", L"Polka Update" },
{ L"Сейчас у тебя %s, новая — %s", L"You have %s, the new one is %s" },
{ L" Enter — да · Esc — позже ", L" Enter — yes · Esc — later " },
{ L"Полка — обновление", L"Polka — update" },
{ L"Что-то пошло не так.", L"Something went wrong." },
