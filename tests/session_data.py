"""Format of the supplementary one-process-per-version stress test."""
import csv
import io
import re

FIELDS = ("round", "entries", "keyboard_us", "active_us", "cached_bytes", "slots",
          "uploads", "decoded", "readbacks")
MEMORY = ("rss_bytes", "private_bytes", "gpu_dedicated_bytes", "gpu_shared_bytes")
COLUMNS = ("sha256", *FIELDS, *MEMORY, "handles", "threads")
NAMES = {"sessions/old.csv", "sessions/new.csv"}


def parse_records(content):
    reader = csv.DictReader(io.StringIO(content.decode("ascii")))
    if tuple(reader.fieldnames or ()) != COLUMNS:
        raise ValueError("Unexpected session columns")
    records = []
    digest = None
    for i, row in enumerate(reader, 1):
        binary = row.pop("sha256")
        if not re.fullmatch("[0-9a-f]{64}", binary) or (digest and binary != digest):
            raise ValueError("Inconsistent session executable")
        digest = binary
        for key in row:
            if key in MEMORY[2:] and row[key] == "":
                row[key] = None
            elif key in COLUMNS and re.fullmatch("[0-9]{1,18}", row[key] or ""):
                row[key] = int(row[key])
            else:
                raise ValueError("Unexpected session counter")
        expected = 1000 if i%16 == 0 else 20000 if i%4 == 0 else 50000
        before = records[-1] if records else dict(readbacks=0, uploads=0, decoded=0)
        if not (row["round"] == i <= 1024 and row["entries"] == expected
                and 0 < row["keyboard_us"] < row["active_us"]
                and 0 < row["slots"] <= 512 and 0 < row["cached_bytes"] <= row["slots"]*192*112*4
                and row["uploads"] > before["uploads"] and row["decoded"] > before["decoded"]
                and row["readbacks"] >= before["readbacks"] + 101
                and min(row["rss_bytes"], row["private_bytes"], row["handles"], row["threads"]) > 0):
            raise ValueError(f"Incomplete session round {i}")
        records.append(row)
    if not records:
        raise ValueError("No complete session rounds")
    return digest, records


def collect(directory, bundle, metadata):
    """These runs use different processes and timing boundaries from the paired suites."""
    if not (directory/"sessions").exists():
        if "sessions" in metadata:
            raise ValueError("Missing session records")
        return None
    results, hashes = {}, {}
    for label in ("old", "new"):
        name = f"sessions/{label}.csv"
        bundle[name] = (directory/name).read_bytes()
        hashes[label], results[label] = parse_records(bundle[name])
    n = len(results["old"])
    if n != len(results["new"]) or hashes["old"] == hashes["new"]:
        raise ValueError("Expected distinct builds with matching session lengths")
    description = dict(rounds_per_build=n, executables=hashes)
    if metadata.get("sessions", description) != description:
        raise ValueError("Session metadata differs from raw samples")
    metadata["sessions"] = description
    return results
