# /// script
# requires-python = ">=3.11"
# dependencies = ["cryptography>=43", "esptool>=5,<6", "esp-idf-nvs-partition-gen>=0.2"]
# ///
"""Writes an app's config to a board. Reads the values from stdin, as a JSON object.

The fields are in partitions. Give all the fields of a partition, or none to keep what it holds.
"""

import argparse
import csv
import json
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from cryptography import x509
from cryptography.hazmat.primitives.serialization import load_pem_private_key
from cryptography.x509.oid import NameOID

APPS = Path(__file__).resolve().parents[1] / "apps"
PARTITION_TABLE_OFFSET = 0x8000
PARTITION_TABLE_SIZE = 0xC00
PARTITION_ENTRY = struct.Struct("<HBBII16sI")
PARTITION_MAGIC = 0x50AA
PROXY_NAME = re.compile(r"([0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}):([1-9][0-9]{0,4})")


def fail(reason):
    sys.exit(f"Error: {reason}")


def load_fields(app_id):
    index = json.loads((APPS / "index.json").read_text())
    for app in index["apps"]:
        if app["id"] == app_id:
            return app["config"]
    fail(f"apps/index.json has no app {app_id}.")


def group_fields(fields, values):
    """Returns the fields to write, by partition."""
    groups = {}
    for field in fields:
        groups.setdefault(field["partition"], []).append(field)
    given = {
        partition: group
        for partition, group in groups.items()
        if any(values.get(field["key"]) for field in group)
    }
    missing = [
        field["label"]
        for group in (given or groups).values()
        for field in group
        if not values.get(field["key"])
    ]
    if missing:
        fail(f"Missing: {', '.join(missing)}.")
    return given


def read_ids(values):
    """Returns the hub ID and proxy ID, which the broker reads from the same certificate."""
    try:
        certificate = x509.load_pem_x509_certificate(values["client_cert"].encode())
        key = load_pem_private_key(values["client_key"].encode(), password=None)
        x509.load_pem_x509_certificate(values["ca_cert"].encode())
    except (ValueError, TypeError):
        fail("A certificate or the private key can't be read. Check that each file is in its own place.")
    if key.public_key() != certificate.public_key():
        fail("The private key doesn't belong to the certificate.")

    name = certificate.subject.get_attributes_for_oid(NameOID.COMMON_NAME)
    name = name[0].value if name else "nobody"
    match = PROXY_NAME.fullmatch(name)
    if not match:
        fail(f"This certificate is for {name}, not for a radio proxy.")
    return match[1], match[2]


def write_csv(path, partition, fields, values):
    with path.open("w", newline="", encoding="utf-8") as file:
        writer = csv.writer(file)
        writer.writerow(["key", "type", "encoding", "value"])
        writer.writerow([partition, "namespace", "", ""])
        for field in fields:
            writer.writerow([field["key"], "data", "string", values[field["key"]]])
        if any(field["key"] == "client_cert" for field in fields):
            hub_id, proxy_id = read_ids(values)
            writer.writerow(["hub_id", "data", "string", hub_id])
            writer.writerow(["proxy_id", "data", "u16", proxy_id])


def find_partition(table, partition):
    for magic, _, _, offset, size, name, _ in PARTITION_ENTRY.iter_unpack(table):
        if magic == PARTITION_MAGIC and name.rstrip(b"\0") == partition.encode():
            return offset, size
    fail(f"This board has no {partition} partition. Flash the app first.")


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
    groups = group_fields(fields, values)

    # Only this user can read the folder, and it is deleted at the end: the files hold secrets
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        table = folder / "table.bin"
        esptool = ["esptool", "--port", args.port]

        for partition, group in groups.items():
            write_csv(folder / f"{partition}.csv", partition, group, values)
        run_module(*esptool, "read-flash", PARTITION_TABLE_OFFSET, PARTITION_TABLE_SIZE, table)

        images = []
        for partition in groups:
            offset, size = find_partition(table.read_bytes(), partition)
            source, image = folder / f"{partition}.csv", folder / f"{partition}.bin"
            run_module("esp_idf_nvs_partition_gen", "generate", source, image, size)
            images += [offset, image]
        run_module(*esptool, "write-flash", *images)


if __name__ == "__main__":
    main()
