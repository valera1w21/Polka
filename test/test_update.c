/* Проверки обновления: сравнение версий, разбор ответа GitHub, подпись.
   Запуск: test_update.exe build\Polka.exe build\Polka.exe.sig
   (в test_update.exe вшит тот же res/update-key.txt, что и в Полку). */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/update.h"

static int failed;
#define CHECK(cond, name) do { if (cond) printf("PASS %s\n", name); else { printf("FAIL %s\n", name); failed++; } } while (0)

static BYTE *read_file(const char *path, DWORD *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    BYTE *buf = malloc((size_t)n);
    *size = (DWORD)fread(buf, 1, (size_t)n, f);
    fclose(f);
    return buf;
}

/* Режим «apply»: этот exe лежит в пустой папке под именем Polka.exe и ставит
   вместо себя присланный файл — как настоящая Полка при обновлении. */
static int apply_mode(const char *exe_path, const char *sig_path, int expect_ok)
{
    DWORD exe_size = 0, sig_size = 0;
    BYTE *exe = read_file(exe_path, &exe_size), *sig = read_file(sig_path, &sig_size);
    const wchar_t *error = update_apply(exe, exe_size, L"1.3.0", sig, sig_size);
    if (error)
        wprintf(L"apply said: %ls\n", error);
    CHECK((error == NULL) == expect_ok, expect_ok ? "apply genuine update" : "apply refuses bad file");
    return failed;
}

int main(int argc, char **argv)
{
    if (argc > 4 && !strcmp(argv[1], "apply"))
        return apply_mode(argv[2], argv[3], atoi(argv[4]));
    CHECK(update_compare(L"1.3.0", L"1.2.0") > 0, "1.3.0 newer than 1.2.0");
    CHECK(update_compare(L"1.10.0", L"1.9.9") > 0, "1.10.0 newer than 1.9.9 (numbers, not letters)");
    CHECK(update_compare(L"1.2", L"1.2.0") == 0, "1.2 == 1.2.0");
    CHECK(update_compare(L"1.2.0", L"1.2.1") < 0, "1.2.0 older than 1.2.1");

    const char *json =
        "{\"url\":\"x\",\"tag_name\": \"v1.3.0\",\"name\":\"\\u041f\\u043e\\u043b\\u043a\\u0430\","
        "\"body\":\"\\u0427\\u0442\\u043e \\u043d\\u043e\\u0432\\u043e\\u0433\\u043e:\\r\\n- \\\"\\u043f\\u043e\\u0438\\u0441\\u043a\\\"\","
        "\"assets\":[{\"name\":\"Polka.exe\",\"browser_download_url\":\"https://github.com/valera1w21/Polka/releases/download/v1.3.0/Polka.exe\"},"
        "{\"name\":\"Polka.exe.sig\",\"browser_download_url\":\"https://github.com/valera1w21/Polka/releases/download/v1.3.0/Polka.exe.sig\"},"
        "{\"name\":\"Polka.exe.sig2\",\"browser_download_url\":\"https://github.com/valera1w21/Polka/releases/download/v1.3.0/Polka.exe.sig2\"}]}";
    UpdateInfo info;
    CHECK(update_parse_release(json, &info), "parse release");
    CHECK(!lstrcmpW(info.version, L"1.3.0"), "tag v1.3.0 -> 1.3.0");
    CHECK(!lstrcmpW(info.notes, L"Что нового:\n- \"поиск\""), "notes: Russian, quotes, new line");
    CHECK(wcsstr(info.exe_url, L"/Polka.exe") && !wcsstr(info.exe_url, L".sig"), "exe url");
    CHECK(wcsstr(info.sig_url, L"/Polka.exe.sig2") != NULL, "uses .sig2 (signature with version)");
    CHECK(!update_parse_release("{\"tag_name\":\"v2.0.0\",\"assets\":[]}", &info), "release without files is refused");

    BYTE pub[64];
    CHECK(update_public_key(pub), "public key is built in");
    if (argc > 2) {
        DWORD exe_size = 0, sig_size = 0;
        BYTE *exe = read_file(argv[1], &exe_size), *sig = read_file(argv[2], &sig_size);
        CHECK(exe && sig && sig_size == 64, "read exe and signature");
        if (exe && sig) {
            CHECK(update_verify_version(exe, exe_size, L"1.3.0", sig, pub), "genuine file: signature OK");
            CHECK(!update_verify_version(exe, exe_size, L"9.9.9", sig, pub), "same file as another version: refused");
            CHECK(!update_verify_version(exe, exe_size, L"1.3.0\"x", sig, pub), "strange version text: refused");
            exe[exe_size / 2] ^= 1;
            CHECK(!update_verify_version(exe, exe_size, L"1.3.0", sig, pub), "one changed bit: refused");
            exe[exe_size / 2] ^= 1;
            sig[10] ^= 1;
            CHECK(!update_verify_version(exe, exe_size, L"1.3.0", sig, pub), "broken signature: refused");
            sig[10] ^= 1;
            pub[5] ^= 1;
            CHECK(!update_verify_version(exe, exe_size, L"1.3.0", sig, pub), "other key: refused");
        }
    }
    printf(failed ? "FAILED: %d\n" : "ALL OK\n", failed);
    return failed;
}
