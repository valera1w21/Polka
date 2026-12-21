"""Подписать Polka.exe секретным ключом (запускает GitHub при выпуске).

    python3 tools/sign.py build/Polka.exe 1.3.0

Без сторонних пакетов: подписывает программа openssl, разбор подписи — здесь.
Ключ берётся из переменной окружения POLKA_SIGN_KEY (секрет репозитория),
на диске лежит только миг — во временной папке, доступной одному владельцу.

Рядом с exe появляются два файла по 64 байта (r‖s):
  Polka.exe.sig2 — подпись exe ВМЕСТЕ с номером версии: подсунуть старый
                   подписанный exe под видом новой версии не выйдет;
  Polka.exe.sig  — подпись одного exe: для старых Полок (1.2.x), которые
                   умеют проверять только её.
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

VERSION_SUFFIX = b"\nPOLKA-VERSION:"   # то же, что в src/update.c


def openssl(*args: str, data: bytes | None = None) -> bytes:
    return subprocess.run(["openssl", *args], input=data, check=True, capture_output=True).stdout


def der_to_raw(der: bytes) -> bytes:
    """ECDSA-подпись DER: SEQUENCE { INTEGER r, INTEGER s } → r‖s по 32 байта."""
    def read_int(buf: bytes, pos: int) -> tuple[int, int]:
        if buf[pos] != 0x02:
            raise ValueError("ожидалось INTEGER")
        length = buf[pos + 1]
        return int.from_bytes(buf[pos + 2:pos + 2 + length], "big"), pos + 2 + length

    if der[0] != 0x30:
        raise ValueError("ожидалось SEQUENCE")
    pos = 3 if der[1] & 0x80 else 2
    r, pos = read_int(der, pos)
    s, _ = read_int(der, pos)
    return r.to_bytes(32, "big") + s.to_bytes(32, "big")


def main() -> None:
    exe = Path(sys.argv[1])
    version = sys.argv[2]
    if not re.fullmatch(r"\d+(\.\d+){1,3}", version):
        sys.exit(f"Странная версия: {version!r}. Нужно вроде 1.3.0")
    pem = os.environ.get("POLKA_SIGN_KEY", "").strip()
    if not pem:
        sys.exit("Нет секрета POLKA_SIGN_KEY: GitHub → Settings → Secrets and variables → Actions.")

    with tempfile.TemporaryDirectory() as tmp:
        key = Path(tmp) / "key.pem"
        key.touch(mode=0o600)
        key.write_text(pem + "\n")

        # Открытый ключ в программе должен быть парой к секретному — иначе все
        # Полки откажутся от этого обновления. Лучше узнать сразу.
        pub_der = openssl("ec", "-in", str(key), "-pubout", "-outform", "DER")
        in_repo = re.sub(r"[^0-9a-fA-F]", "", Path("res/update-key.txt").read_text()).lower()
        if pub_der[-64:].hex() != in_repo:
            sys.exit("res/update-key.txt не подходит к секретному ключу. Создай ключи заново: tools/make_update_key.bat")

        def sign(message: bytes) -> bytes:
            msg = Path(tmp) / "message.bin"
            msg.write_bytes(message)
            return der_to_raw(openssl("dgst", "-sha256", "-sign", str(key), str(msg)))

        body = exe.read_bytes()
        Path(f"{exe}.sig").write_bytes(sign(body))
        Path(f"{exe}.sig2").write_bytes(sign(body + VERSION_SUFFIX + version.encode("ascii")))
    print(f"Подписан {exe} (версия {version})")


if __name__ == "__main__":
    main()
