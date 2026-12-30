# /// script
# requires-python = ">=3.11"
# dependencies = ["esptool>=5,<6", "esp-idf-nvs-partition-gen>=0.2"]
# ///
"""Writes an app's config to a board. Reads the values from stdin, as a JSON object."""

import argparse
import csv
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

APPS = Path(__file__).resolve().parents[1] / "apps"
PARTITION = "config"  # also the NVS namespace
PARTITION_TABLE_OFFSET = 0x8000
PARTITION_TABLE_SIZE = 0xC00
PARTITION_ENTRY = struct.Struct("<HBBII16sI")
PARTITION_MAGIC = 0x50AA


def load_fields(app_id):
    index = json.loads((APPS / "index.json").read_text())
    for app in index["apps"]:
        if app["id"] == app_id:
            return app["config"]
    sys.exit(f"apps/index.json has no app {app_id}.")


def check_values(fields, values):
    missing = [field["label"] for field in fields if not values.get(field["key"])]
    if missing:
        sys.exit(f"Missing: {', '.join(missing)}.")


def write_csv(path, fields, values):
    with path.open("w", newline="", encoding="utf-8") as file:
        writer = csv.writer(file)
        writer.writerow(["key", "type", "encoding", "value"])
        writer.writerow([PARTITION, "namespace", "", ""])
        for field in fields:
            encoding = "u16" if field["type"] == "number" else "string"
            writer.writerow([field["key"], "data", encoding, values[field["key"]]])


def find_partition(table):
    for magic, _, _, offset, size, name, _ in PARTITION_ENTRY.iter_unpack(table):
        if magic == PARTITION_MAGIC and name.rstrip(b"\0") == PARTITION.encode():
            return offset, size
    sys.exit("This board has no place for the config. Flash the app first.")


def run_module(*args):
    result = subprocess.run([sys.executable, "-m", *map(str, args)])
    if result.returncode:
        sys.exit(result.returncode)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", help="its folder in apps/, such as radio_proxies/c6_m5stack")
    parser.add_argument("port", help="such as /dev/ttyACM0 or COM3")
    args = parser.parse_args()

    fields = load_fields(args.app)
    values = json.load(sys.stdin)
    check_values(fields, values)

    # Only this user can read the folder, and it is deleted at the end: the files hold secrets
    with tempfile.TemporaryDirectory() as folder:
        table, source, image = (Path(folder) / name for name in ("table.bin", "config.csv", "config.bin"))
        esptool = ["esptool", "--port", args.port]

        run_module(*esptool, "read-flash", PARTITION_TABLE_OFFSET, PARTITION_TABLE_SIZE, table)
        offset, size = find_partition(table.read_bytes())
        write_csv(source, fields, values)
        run_module("esp_idf_nvs_partition_gen", "generate", source, image, size)
        run_module(*esptool, "write-flash", offset, image)


if __name__ == "__main__":
    main()
