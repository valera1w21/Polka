#include <windows.h>
#include <shellapi.h>
#include <strsafe.h>
#include "winsettings.h"
#include "lang.h"

/* ms-settings: — страницы «Параметров» Windows 10/11, остальное — классика
   (панель управления, оснастки .msc), она есть во всех Windows.
   В каждой записи: название по-русски, по-английски, что открыть; строкой ниже —
   слова, по которым её ещё находят (на обоих языках сразу). */
static const WinSetting kSettings[] = {
    { L"Звук",                     L"Sound",                  L"ms-settings:sound",
      L"громкость динамики наушники микрофон sound volume audio" },
    { L"Звуковые устройства",      L"Sound devices",          L"ms-settings:sound-devices",
      L"динамики наушники микрофон вход выход sound devices" },
    { L"Микшер громкости",         L"Volume mixer",           L"ms-settings:apps-volume",
      L"громкость приложений volume mixer" },
    { L"Дисплей",                  L"Display",                L"ms-settings:display",
      L"экран монитор разрешение масштаб частота герц display screen resolution scale" },
    { L"Ночной свет",              L"Night light",            L"ms-settings:nightlight",
      L"синий свет глаза night light" },
    { L"Графика",                  L"Graphics",               L"ms-settings:display-advancedgraphics",
      L"видеокарта gpu производительность graphics" },
    { L"Bluetooth и устройства",   L"Bluetooth & devices",    L"ms-settings:bluetooth",
      L"блютуз наушники мышь bluetooth devices" },
    { L"Мышь",                     L"Mouse",                  L"ms-settings:mousetouchpad",
      L"курсор скорость кнопки mouse" },
    { L"Клавиатура и ввод",        L"Keyboard and typing",    L"ms-settings:typing",
      L"раскладка набор текста keyboard typing" },
    { L"Принтеры и сканеры",       L"Printers & scanners",    L"ms-settings:printers",
      L"печать printer scanner" },
    { L"Сеть и Интернет",          L"Network & internet",     L"ms-settings:network",
      L"сеть интернет network internet" },
    { L"Wi-Fi",                    L"Wi-Fi",                  L"ms-settings:network-wifi",
      L"вайфай беспроводная сеть wifi wireless" },
    { L"Ethernet",                 L"Ethernet",               L"ms-settings:network-ethernet",
      L"кабель провод сеть lan ethernet" },
    { L"VPN",                      L"VPN",                    L"ms-settings:network-vpn",
      L"впн vpn" },
    { L"Прокси",                   L"Proxy",                  L"ms-settings:network-proxy",
      L"прокси proxy" },
    { L"Мобильный хот-спот",       L"Mobile hotspot",         L"ms-settings:network-mobilehotspot",
      L"раздать интернет точка доступа hotspot" },
    { L"Фон рабочего стола",       L"Desktop background",     L"ms-settings:personalization-background",
      L"обои картинка персонализация wallpaper background" },
    { L"Цвета",                    L"Colors",                 L"ms-settings:personalization-colors",
      L"тёмная тема тёмный режим акцент dark mode colors" },
    { L"Темы",                     L"Themes",                 L"ms-settings:themes",
      L"тема оформление themes" },
    { L"Панель задач",             L"Taskbar",                L"ms-settings:taskbar",
      L"поиск на панели значки трей taskbar" },
    { L"Пуск",                     L"Start",                  L"ms-settings:personalization-start",
      L"меню пуск start menu" },
    { L"Установленные приложения", L"Installed apps",         L"ms-settings:appsfeatures",
      L"программы удалить приложения apps uninstall" },
    { L"Приложения по умолчанию",  L"Default apps",           L"ms-settings:defaultapps",
      L"открывать браузер по умолчанию default apps" },
    { L"Автозагрузка",             L"Startup apps",           L"ms-settings:startupapps",
      L"автозапуск запуск при старте startup" },
    { L"Уведомления",              L"Notifications",          L"ms-settings:notifications",
      L"оповещения не беспокоить notifications" },
    { L"Питание и спящий режим",   L"Power & sleep",          L"ms-settings:powersleep",
      L"сон экран выключение батарея power sleep" },
    { L"Память",                   L"Storage",                L"ms-settings:storagesense",
      L"диск место хранилище очистка storage disk space" },
    { L"О системе",                L"About this PC",          L"ms-settings:about",
      L"характеристики имя компьютера версия windows about system" },
    { L"Многозадачность",          L"Multitasking",           L"ms-settings:multitasking",
      L"окна прикрепление snap multitasking" },
    { L"Игровой режим",            L"Game Mode",              L"ms-settings:gaming-gamemode",
      L"игры game mode gaming" },
    { L"Xbox Game Bar",            L"Xbox Game Bar",          L"ms-settings:gaming-gamebar",
      L"запись игр скриншоты game bar" },
    { L"Учётная запись",           L"Your account",           L"ms-settings:yourinfo",
      L"аккаунт пользователь account" },
    { L"Варианты входа",           L"Sign-in options",        L"ms-settings:signinoptions",
      L"пароль пин-код вход sign-in password pin" },
    { L"Дата и время",             L"Date & time",            L"ms-settings:dateandtime",
      L"часы часовой пояс date time clock" },
    { L"Язык и регион",            L"Language & region",      L"ms-settings:regionlanguage",
      L"язык раскладка регион language region" },
    { L"Специальные возможности",  L"Accessibility",          L"ms-settings:easeofaccess",
      L"доступность лупа accessibility" },
    { L"Конфиденциальность",       L"Privacy",                L"ms-settings:privacy",
      L"приватность разрешения камера микрофон privacy" },
    { L"Безопасность Windows",     L"Windows Security",       L"windowsdefender:",
      L"защитник антивирус defender security" },
    { L"Центр обновления Windows", L"Windows Update",         L"ms-settings:windowsupdate",
      L"обновления апдейт windows update" },
    { L"Восстановление",           L"Recovery",               L"ms-settings:recovery",
      L"сброс переустановка recovery reset" },
    { L"Активация",                L"Activation",             L"ms-settings:activation",
      L"ключ лицензия activation" },
    { L"Устранение неполадок",     L"Troubleshoot",           L"ms-settings:troubleshoot",
      L"исправить проблемы troubleshoot" },
    { L"Панель управления",        L"Control Panel",          L"control",
      L"классическая control panel" },
    { L"Диспетчер устройств",      L"Device Manager",         L"devmgmt.msc",
      L"драйверы оборудование device manager drivers" },
    { L"Управление дисками",       L"Disk Management",        L"diskmgmt.msc",
      L"разделы диски форматировать disk management" },
    { L"Службы",                   L"Services",               L"services.msc",
      L"сервисы services" },
    { L"Просмотр событий",         L"Event Viewer",           L"eventvwr.msc",
      L"журнал ошибки event viewer logs" },
    { L"Сетевые подключения",      L"Network Connections",    L"ncpa.cpl",
      L"адаптеры сеть network connections adapters" },
    { L"Программы и компоненты",   L"Programs and Features",  L"appwiz.cpl",
      L"удалить программу классическое programs features" },
    { L"Свойства системы",         L"System Properties",      L"sysdm.cpl",
      L"переменные среды path виртуальная память system properties environment" },
    { L"Звук (классическое окно)", L"Sound (classic window)", L"mmsys.cpl",
      L"устройства записи воспроизведения mmsys sound classic" },
    { L"Электропитание",           L"Power Options",          L"powercfg.cpl",
      L"схема питания power options" },
    { L"Диспетчер задач",          L"Task Manager",           L"taskmgr",
      L"процессы task manager" },
    { L"Редактор реестра",         L"Registry Editor",        L"regedit",
      L"реестр regedit registry" },
};

#define SETTINGS_COUNT ((int)(sizeof kSettings / sizeof kSettings[0]))

const WinSetting *winsettings_all(int *count)
{
    *count = SETTINGS_COUNT;
    return kSettings;
}

const wchar_t *winsettings_name(const WinSetting *setting)
{
    return lang_get() == LANG_EN ? setting->name_en : setting->name;
}

/* ---------- Что запустить ---------- */

void winsettings_launch(const wchar_t *target, wchar_t *out, size_t cap)
{
    wchar_t dir[MAX_PATH] = L"";
    if (wcschr(target, L':')) {                      /* адрес: ms-settings:…, windowsdefender: */
        StringCchCopyW(out, cap, target);
        return;
    }
    /* Остальное — файлы самой Windows, и запускаем их полным путём. Короткое имя
       («services.msc») Windows искала бы ещё и в текущей папке, и в папках из PATH —
       и открыла бы чужой файл с таким именем, окажись он там (скажем, в Загрузках). */
    if (!lstrcmpiW(target, L"regedit"))              /* он один лежит не в System32, а в самой папке Windows */
        GetWindowsDirectoryW(dir, MAX_PATH);
    else
        GetSystemDirectoryW(dir, MAX_PATH);
    StringCchPrintfW(out, cap, wcschr(target, L'.') ? L"%s\\%s" : L"%s\\%s.exe", dir, target);
}

/* ---------- Значки ---------- */

static int g_icon[sizeof kSettings / sizeof kSettings[0]];
static volatile LONG g_icons_ready;   /* 1 — g_icon заполнен и больше не меняется */

/* Чей значок показать: файл программы, которая откроет эту настройку. */
static void program_for(const wchar_t *target, wchar_t *exe)
{
    wchar_t sys[MAX_PATH], win[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    GetWindowsDirectoryW(win, MAX_PATH);
    if (wcsncmp(target, L"ms-settings:", 12) == 0)
        StringCchPrintfW(exe, MAX_PATH, L"%s\\ImmersiveControlPanel\\SystemSettings.exe", win);
    else if (wcsstr(target, L".msc"))
        StringCchPrintfW(exe, MAX_PATH, L"%s\\mmc.exe", sys);
    else if (wcsncmp(target, L"windowsdefender:", 16) == 0)
        StringCchPrintfW(exe, MAX_PATH, L"%s\\SecurityHealthSystray.exe", sys);
    else if (wcsstr(target, L".cpl") || !lstrcmpiW(target, L"control"))
        StringCchPrintfW(exe, MAX_PATH, L"%s\\control.exe", sys);
    else
        winsettings_launch(target, exe, MAX_PATH);   /* сама программа: taskmgr.exe, regedit.exe */
}

void winsettings_load_icons(void)
{
    static struct { wchar_t exe[MAX_PATH]; int icon; } seen[16];   /* программ мало: у многих настроек она одна */
    int seen_count = 0;
    if (g_icons_ready)
        return;
    for (int i = 0; i < SETTINGS_COUNT; i++) {
        wchar_t exe[MAX_PATH];
        int k = 0;
        program_for(kSettings[i].target, exe);
        while (k < seen_count && lstrcmpiW(seen[k].exe, exe))
            k++;
        if (k == seen_count) {                       /* эту программу ещё не спрашивали */
            SHFILEINFOW info = { 0 };
            int icon = SHGetFileInfoW(exe, 0, &info, sizeof info, SHGFI_SYSICONINDEX) ? info.iIcon : -1;
            if (seen_count == (int)(sizeof seen / sizeof seen[0])) {
                g_icon[i] = icon;                    /* не влезла в памятку — просто берём значок */
                continue;
            }
            StringCchCopyW(seen[k].exe, MAX_PATH, exe);
            seen[k].icon = icon;
            seen_count++;
        }
        g_icon[i] = seen[k].icon;
    }
    InterlockedExchange(&g_icons_ready, 1);
}

int winsettings_icon(int index)
{
    return g_icons_ready && index >= 0 && index < SETTINGS_COUNT ? g_icon[index] : -1;
}
