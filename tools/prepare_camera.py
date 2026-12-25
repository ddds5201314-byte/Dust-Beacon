#!/usr/bin/env python3
"""Generate the local-only identity required to build a new camera board."""

import os
from pathlib import Path
import secrets
import subprocess
import tempfile

DEST = Path(__file__).resolve().parents[1] / "firmware" / "BeaconLAN" / "LocalIdentity.h"
CONFIG = """[req]
distinguished_name = dn
x509_extensions = v3
[dn]
[v3]
subjectAltName = DNS:dust-beacon.local
basicConstraints = critical,CA:FALSE
keyUsage = critical,digitalSignature
extendedKeyUsage = serverAuth
"""


def prepare():
    if DEST.exists() or DEST.is_symlink():
        raise SystemExit("Camera identity already exists. Nothing changed.")
    with tempfile.TemporaryDirectory() as directory:
        here = Path(directory)
        (here / "config.cnf").write_text(CONFIG, encoding="ascii")
        subprocess.run(["openssl", "ecparam", "-name", "prime256v1", "-genkey",
                        "-noout", "-out", "private.pem"], cwd=here, check=True)
        subprocess.run(["openssl", "req", "-new", "-x509", "-sha256", "-days", "365",
                        "-key", "private.pem", "-subj", "/CN=dust-beacon.local",
                        "-config", "config.cnf", "-out", "cert.pem"], cwd=here, check=True)
        pem = (here / "cert.pem").read_text(encoding="ascii")
        key = (here / "private.pem").read_text(encoding="ascii")
        header = (
            '#pragma once\n// Device-specific identity. Do not share this file or a compiled build.\n'
            f'static const char cert[] = R"BEACON({pem})BEACON";\n'
            f'static const char privateKey[] = R"BEACON({key})BEACON";\n'
            f'static const char sessionKey[] = "{secrets.token_hex(24)}";\n'
        )
        fd = os.open(DEST, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(fd, "w", encoding="ascii") as output:
            output.write(header)
    print("Created a private camera identity in firmware/BeaconLAN. Keep it local.")


if __name__ == "__main__":
    prepare()
