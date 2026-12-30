# /// script
# requires-python = ">=3.11"
# dependencies = ["platformio>=6.1,<7"]
# ///
"""Builds an app and flashes it to a board."""

import argparse
import subprocess
import sys
from pathlib import Path

APPS = Path(__file__).resolve().parents[1] / "apps"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", help="its folder in apps/, such as radio_proxies/c6_m5stack")
    parser.add_argument("port", help="such as /dev/ttyACM0 or COM3")
    args = parser.parse_args()

    platformio = [sys.executable, "-m", "platformio"]
    upload = ["run", "-d", str(APPS / args.app), "-t", "upload", "--upload-port", args.port]
    sys.exit(subprocess.run([*platformio, *upload]).returncode)


if __name__ == "__main__":
    main()
