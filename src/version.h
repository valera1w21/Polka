/* Версия Полки. При выпуске через GitHub (тег v1.3.0) сборщик подставляет
   номер из тега сам: -DPOLKA_VERSION_STR=\"1.3.0\". Так версия в программе
   и версия выпуска никогда не расходятся. */
#pragma once

#ifndef POLKA_VERSION_STR
#define POLKA_VERSION_STR "1.3.2"
#endif

#define POLKA_VERSION L"" POLKA_VERSION_STR

/* Откуда брать обновления. */
#define POLKA_GITHUB_OWNER L"valera1w21"
#define POLKA_GITHUB_REPO  L"Polka"
