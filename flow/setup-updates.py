"""One-time private signing setup for Oanderso/Krita-Flow. Run on the owner's PC."""
import base64
import os
from pathlib import Path
import secrets
import subprocess
import shutil

REPO = "Oanderso/Krita-Flow"
NAMES = ("FLOW_KEYSTORE_PASSWORD", "FLOW_KEY_PASSWORD", "FLOW_KEY_ALIAS", "FLOW_KEYSTORE_BASE64")


def gh(*args, data=None):
    return subprocess.run(["gh", *args, "--repo", REPO], input=data, text=True,
                          stdout=subprocess.PIPE, check=True).stdout


def main():
    if not shutil.which("gh") or not shutil.which("keytool"):
        raise SystemExit("Install GitHub CLI and Java (keytool), then run gh auth login.")
    names = set(gh("secret", "list", "--json", "name", "--jq", ".[].name").split())
    if names.intersection(NAMES):
        raise SystemExit("Existing signing secrets detected. No changes made. Reuse the original key.")
    directory = Path.home() / ".krita-flow-signing"
    if any((parent / ".git").exists() for parent in (directory, *directory.parents)):
        raise SystemExit("The key directory must be outside version control.")
    directory.mkdir(mode=0o700, exist_ok=True)
    key = directory / "flow.p12"
    password_file = directory / "password.txt"
    if not key.exists() and not password_file.exists():
        password = secrets.token_urlsafe(32)
        with password_file.open("x") as f:
            f.write(password)
        subprocess.run(["keytool", "-genkeypair", "-keystore", str(key), "-storetype", "PKCS12",
                        "-alias", "flow", "-keyalg", "RSA", "-keysize", "3072", "-validity", "15000",
                        "-dname", "CN=Krita Flow Preview", "-storepass:env", "FLOW_PASS"],
                       env=dict(os.environ, FLOW_PASS=password), check=True)
    password = password_file.read_text().strip()
    subprocess.run(["keytool", "-list", "-keystore", str(key), "-alias", "flow",
                    "-storepass:env", "FLOW_PASS"], env=dict(os.environ, FLOW_PASS=password), check=True)
    print("Keep a private backup of both files in", directory)
    encoded = base64.b64encode(key.read_bytes()).decode("ascii")
    for name, value in zip(NAMES, (password, password, "flow", encoded)):
        gh("secret", "set", name, data=value)
    gh("workflow", "run", "android.yml", "--ref", "main")
    print("Signing configured. Android build requested on main.")


if __name__ == "__main__":
    main()
