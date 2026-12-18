"""Optional USB install with the Android package manager's actual error text."""
from pathlib import Path
import subprocess
import shutil

if not shutil.which("adb"):
    raise SystemExit("Install Android SDK Platform Tools and enable USB debugging.")
apk=Path(__file__).resolve().with_name("Krita-Flow-arm64.apk")
if not apk.is_file():
    raise SystemExit("Generate Krita-Flow-arm64.apk first. Keep it next to this script.")
subprocess.run(["adb","devices","-l"],check=True)
subprocess.run(["adb","get-state"],check=True)
for cmd in [["getprop","ro.product.model"],["getprop","ro.product.cpu.abilist"],["getconf","PAGE_SIZE"],["df","-h","/data"]]:
    subprocess.run(["adb","shell",*cmd])
status=subprocess.run(["adb","install","-r",str(apk)])
if status.returncode:
    raise SystemExit("Installation failed. Keep your existing apps and note the INSTALL_FAILED message above.")
print("Installation succeeded. Preview was left untouched.")
