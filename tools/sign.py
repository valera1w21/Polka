"""Подписать Polka.exe секретным ключом (запускает GitHub при выпуске).

Ключ берётся из переменной окружения POLKA_SIGN_KEY (секрет репозитория),
в файлах его нет. Рядом с exe появляется Polka.exe.sig — 64 байта (r‖s),
которые Полка проверяет открытым ключом из res/update-key.txt.

    python3 tools/sign.py build/Polka.exe
"""
import os
import sys
from pathlib import Path

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.asymmetric.utils import decode_dss_signature


def main() -> None:
    exe = Path(sys.argv[1])
    pem = os.environ.get("POLKA_SIGN_KEY", "").strip()
    if not pem:
        sys.exit("Нет секрета POLKA_SIGN_KEY: GitHub → Settings → Secrets and variables → Actions.")
    key = serialization.load_pem_private_key(pem.encode(), password=None)
    if not isinstance(key, ec.EllipticCurvePrivateKey) or key.curve.name != "secp256r1":
        sys.exit("Ключ не того вида: нужен EC P-256 (prime256v1).")

    # Открытый ключ в программе должен быть парой к секретному — иначе
    # все Полки откажутся от этого обновления. Лучше узнать сразу.
    pub = key.public_key().public_numbers()
    pub_hex = f"{pub.x:064x}{pub.y:064x}"
    in_repo = "".join(c for c in Path("res/update-key.txt").read_text() if c in "0123456789abcdefABCDEF").lower()
    if in_repo != pub_hex:
        sys.exit("res/update-key.txt не подходит к секретному ключу. Создай ключи заново: tools/make_update_key.bat")

    der = key.sign(exe.read_bytes(), ec.ECDSA(hashes.SHA256()))
    r, s = decode_dss_signature(der)
    Path(str(exe) + ".sig").write_bytes(r.to_bytes(32, "big") + s.to_bytes(32, "big"))
    print(f"Подписан {exe}")


if __name__ == "__main__":
    main()
