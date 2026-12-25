"""Exercise the actual render loop in fresh, hidden native windows. Requires psutil."""
from pathlib import Path
import re
import os
import subprocess
import sys
import time

import psutil

root = Path(__file__).resolve().parents[1]

def gpu_bytes(pid):
    """WDDM memory counters for this test process only. GPU accounting is optional."""
    if os.name != "nt":
        return {}
    import ctypes as c
    from ctypes import wintypes as w
    class CounterValue(c.Structure):
        _fields_ = [("status",w.DWORD),("value",c.c_longlong)]
    class Item(c.Structure):
        _fields_ = [("name",w.LPWSTR),("data",CounterValue)]
    pdh = c.WinDLL("pdh")
    query = w.HANDLE()
    if pdh.PdhOpenQueryW(None,0,c.byref(query)):
        return {}
    try:
        counters = {}
        for label in ("Dedicated","Shared"):
            handle = w.HANDLE()
            name = rf"\GPU Process Memory(*)\{label} Usage"
            if not pdh.PdhAddEnglishCounterW(query,name,0,c.byref(handle)):
                counters[label] = handle
        if pdh.PdhCollectQueryData(query):
            return {}
        report = {}
        for label, handle in counters.items():
            size, count = w.DWORD(), w.DWORD()
            args = (handle,0x400,c.byref(size),c.byref(count))
            pdh.PdhGetFormattedCounterArrayW(*args,None)
            if not size.value:
                continue
            data = c.create_string_buffer(size.value)
            if pdh.PdhGetFormattedCounterArrayW(*args,data):
                continue
            rows = c.cast(data, c.POINTER(Item))
            values = [rows[i].data.value for i in range(count.value)
                      if rows[i].name and rows[i].name.startswith(f"pid_{pid}_")
                      and rows[i].data.status in (0,1)]
            if values:
                report[f"gpu_{label.lower()}_bytes"] = sum(values)
        return report
    finally:
        pdh.PdhCloseQuery(query)

def bench(args, mode, amount):
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    command = [exe, *args, mode, root / ".local" / "fixtures" / str(amount)]
    with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, creationflags=flags) as app:
        try:
            if mode == "--bench-idle":
                process = psutil.Process(app.pid)
                time.sleep(1.25)
                before = process.cpu_times()
                start = time.perf_counter()
                gpu = "".join(f", {key} {size/2**20:.1f} MiB" for key,size in gpu_bytes(app.pid).items())
                time.sleep(max(0,4 - (time.perf_counter() - start)))
                after = process.cpu_times()
                elapsed = time.perf_counter() - start
                cpu = (after.user + after.system - before.user - before.system) * 100 / elapsed
                mem = process.memory_info()
                print(f"{amount} entries, CPU % of 1 core {cpu:.2f}%, RSS {mem.rss/2**20:.1f} MiB, private {getattr(mem,'private',0)/2**20:.1f} MiB{gpu}", flush=True)
            out = app.communicate(timeout=40)[0].decode("utf-8","replace")
            if app.returncode != 0:
                raise RuntimeError(out)
            print(out.strip().splitlines()[-1],flush=True)
            if mode == "--bench-scroll":
                assert re.search(r"frames=120 .*top=360 ",out)
            else:
                assert f"entries={amount}" in out
        finally:
            if app.poll() is None:
                app.kill()

if __name__=="__main__":
    exe = Path(sys.argv[1]).resolve()
    for flags in (["--hardware"],["--software"]):
        print(flags,flush=True)
        for size in ([],["--width","1840","--height","1020"]):
            bench(flags+size,"--bench-scroll",1000)
        for count in (1000,100000):
            bench(flags,"--bench-idle",count)
