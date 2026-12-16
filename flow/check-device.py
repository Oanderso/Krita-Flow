"""Run from a machine with Android platform-tools and one authorized test device."""
import argparse
from pathlib import Path
import re
import subprocess
import time

PACKAGE = "io.github.oanderso.kritaflow.debug"


def adb(*args, check=True):
    return subprocess.run(["adb", *args], capture_output=True, text=True, errors="replace",
                          check=check, timeout=180).stdout.strip()


def installed():
    info = adb("shell", "dumpsys", "package", PACKAGE)
    match = re.search(r"versionCode=(\d+)", info)
    if not match:
        raise SystemExit("Flow preview is not installed. No changes made.")
    print("Installed version", match[1])
    return int(match[1])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("apk", nargs="?", type=Path)
    args = parser.parse_args()
    print(adb("devices", "-l"))
    if adb("get-state") != "device":
        raise SystemExit("Connect one authorized phone.")
    print(adb("shell", "getprop", "ro.product.model"))
    before = installed()
    if args.apk:
        if not args.apk.is_file():
            raise SystemExit("Missing APK")
        result = subprocess.run(["adb", "install", "-r", str(args.apk)], timeout=300)
        if result.returncode or installed() <= before:
            raise SystemExit("Update not verified. No uninstall attempted.")
    start = adb("shell", "date", "+%m-%d_%H:%M:%S.000").replace("_", " ")
    adb("shell", "monkey", "-p", PACKAGE, "-c", "android.intent.category.LAUNCHER", "1")
    input("Create a blank 1024 x 1024 canvas. Press Enter after tapping Create. ")
    evidence = []
    for delay in (1, 4, 10, 15):
        time.sleep(delay)
        pid = adb("shell", "pidof", PACKAGE, check=False)
        summary = f"{time.strftime('%H:%M:%S')} PID {pid or 'not running'}"
        print(summary)
        evidence.append(summary)
        if not pid:
            break
    log = adb("logcat", "-d", "-T", start, "-v", "threadtime")
    evidence.extend(line for line in log.splitlines()
                    if re.search(r"krita|QOpenGL|EGL_BAD|ANR in|Fatal signal|FlowWorkspace|FATAL EXCEPTION", line, re.I))
    output = Path.home() / time.strftime("flow-device-%Y%m%d-%H%M%S.log")
    output.write_text("\n".join(evidence), encoding="utf-8")
    print("Review for private information before sharing", output)


if __name__ == "__main__":
    main()
