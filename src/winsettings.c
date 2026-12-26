#include <windows.h>
#include <shellapi.h>
#include <strsafe.h>
#include "winsettings.h"

/* ms-settings: — страницы «Параметров» Windows 10/11, остальное — классика
   (панель управления, оснастки .msc), она есть во всех Windows. */
static const WinSetting kSettings[] = {
    { L"Звук",                         L"громкость динамики наушники микрофон sound volume audio", L"ms-settings:sound" },
    { L"Звуковые устройства",          L"динамики наушники микрофон вход выход sound devices",     L"ms-settings:sound-devices" },
    { L"Микшер громкости",             L"громкость приложений volume mixer",                       L"ms-settings:apps-volume" },
    { L"Дисплей",                      L"экран монитор разрешение масштаб частота герц display screen resolution scale", L"ms-settings:display" },
    { L"Ночной свет",                  L"синий свет глаза night light",                            L"ms-settings:nightlight" },
    { L"Графика",                      L"видеокарта gpu производительность graphics",              L"ms-settings:display-advancedgraphics" },
    { L"Bluetooth и устройства",       L"блютуз наушники мышь bluetooth devices",                  L"ms-settings:bluetooth" },
    { L"Мышь",                         L"курсор скорость кнопки mouse",                            L"ms-settings:mousetouchpad" },
    { L"Клавиатура и ввод",            L"раскладка набор текста keyboard typing",                  L"ms-settings:typing" },
    { L"Принтеры и сканеры",           L"печать printer scanner",                                  L"ms-settings:printers" },
    { L"Сеть и Интернет",              L"сеть интернет network internet",                          L"ms-settings:network" },
    { L"Wi-Fi",                        L"вайфай беспроводная сеть wifi wireless",                  L"ms-settings:network-wifi" },
    { L"Ethernet",                     L"кабель провод сеть lan ethernet",                         L"ms-settings:network-ethernet" },
    { L"VPN",                          L"впн vpn",                                                 L"ms-settings:network-vpn" },
    { L"Прокси",                       L"прокси proxy",                                            L"ms-settings:network-proxy" },
    { L"Мобильный хот-спот",           L"раздать интернет точка доступа hotspot",                  L"ms-settings:network-mobilehotspot" },
    { L"Фон рабочего стола",           L"обои картинка персонализация wallpaper background",       L"ms-settings:personalization-background" },
    { L"Цвета",                        L"тёмная тема тёмный режим акцент dark mode colors",        L"ms-settings:personalization-colors" },
    { L"Темы",                         L"тема оформление themes",                                  L"ms-settings:themes" },
    { L"Панель задач",                 L"поиск на панели значки трей taskbar",                     L"ms-settings:taskbar" },
    { L"Пуск",                         L"меню пуск start menu",                                    L"ms-settings:personalization-start" },
    { L"Установленные приложения",     L"программы удалить приложения apps uninstall",             L"ms-settings:appsfeatures" },
    { L"Приложения по умолчанию",      L"открывать браузер по умолчанию default apps",             L"ms-settings:defaultapps" },
    { L"Автозагрузка",                 L"автозапуск запуск при старте startup",                    L"ms-settings:startupapps" },
    { L"Уведомления",                  L"оповещения не беспокоить notifications",                  L"ms-settings:notifications" },
    { L"Питание и спящий режим",       L"сон экран выключение батарея power sleep",                L"ms-settings:powersleep" },
    { L"Память",                       L"диск место хранилище очистка storage disk space",         L"ms-settings:storagesense" },
    { L"О системе",                    L"характеристики имя компьютера версия windows about system", L"ms-settings:about" },
    { L"Многозадачность",              L"окна прикрепление snap multitasking",                     L"ms-settings:multitasking" },
    { L"Игровой режим",                L"игры game mode gaming",                                   L"ms-settings:gaming-gamemode" },
    { L"Xbox Game Bar",                L"запись игр скриншоты game bar",                           L"ms-settings:gaming-gamebar" },
    { L"Учётная запись",               L"аккаунт пользователь account",                            L"ms-settings:yourinfo" },
    { L"Варианты входа",               L"пароль пин-код вход sign-in password pin",                L"ms-settings:signinoptions" },
    { L"Дата и время",                 L"часы часовой пояс date time clock",                       L"ms-settings:dateandtime" },
    { L"Язык и регион",                L"язык раскладка регион language region",                   L"ms-settings:regionlanguage" },
    { L"Специальные возможности",      L"доступность лупа accessibility",                          L"ms-settings:easeofaccess" },
    { L"Конфиденциальность",           L"приватность разрешения камера микрофон privacy",          L"ms-settings:privacy" },
    { L"Безопасность Windows",         L"защитник антивирус defender security",                    L"windowsdefender:" },
    { L"Центр обновления Windows",     L"обновления апдейт windows update",                        L"ms-settings:windowsupdate" },
    { L"Восстановление",               L"сброс переустановка recovery reset",                      L"ms-settings:recovery" },
    { L"Активация",                    L"ключ лицензия activation",                                L"ms-settings:activation" },
    { L"Устранение неполадок",         L"исправить проблемы troubleshoot",                         L"ms-settings:troubleshoot" },
    { L"Панель управления",            L"классическая control panel",                              L"control" },
    { L"Диспетчер устройств",          L"драйверы оборудование device manager drivers",            L"devmgmt.msc" },
    { L"Управление дисками",           L"разделы диски форматировать disk management",             L"diskmgmt.msc" },
    { L"Службы",                       L"сервисы services",                                        L"services.msc" },
    { L"Просмотр событий",             L"журнал ошибки event viewer logs",                         L"eventvwr.msc" },
    { L"Сетевые подключения",          L"адаптеры сеть network connections adapters",              L"ncpa.cpl" },
    { L"Программы и компоненты",       L"удалить программу классическое programs features",        L"appwiz.cpl" },
    { L"Свойства системы",             L"переменные среды path виртуальная память system properties environment", L"sysdm.cpl" },
    { L"Звук (классическое окно)",     L"устройства записи воспроизведения mmsys sound classic",   L"mmsys.cpl" },
    { L"Электропитание",               L"схема питания power options",                             L"powercfg.cpl" },
    { L"Диспетчер задач",              L"процессы task manager",                                   L"taskmgr" },
    { L"Редактор реестра",             L"реестр regedit registry",                                 L"regedit" },
};

#define SETTINGS_COUNT ((int)(sizeof kSettings / sizeof kSettings[0]))

const WinSetting *winsettings_all(int *count)
{
    *count = SETTINGS_COUNT;
    return kSettings;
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
