"""Verify the actual Vena-to-Harepath MSI transition on clean hosted runners."""
import ctypes
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile


# Pinned release inputs. Never execute a download if it changed.
RELEASES = {
    "0.6.1": "cc7f1001ba122c826365e314d4877e22626c2201855a4b51552ad0420ef1b6c9",
    "0.6.2": "f7c99d51679f990c31c2a4e0871b22a90c619cf87e90ab8f1907d0410c256644",
}
RUN = r"Software\Microsoft\Windows\CurrentVersion\Run"


def registration(name):
    import winreg
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, RUN) as key:
            return winreg.QueryValueEx(key, name + "WinE")[0]
    except FileNotFoundError:
        return None


def run(*cmd):
    subprocess.run(cmd, check=True, timeout=100)


def exercise(msi, temp, version, opt_in):
    import winreg
    local = Path(os.environ["LOCALAPPDATA"])
    menu = Path(os.environ["APPDATA"])/"Microsoft/Windows/Start Menu/Programs"
    old = local/"Vena/Vena.exe"
    new = local/"Harepath/Harepath.exe"
    old_link, new_link = menu/"Vena.lnk", menu/"Harepath.lnk"
    tray = bool(ctypes.windll.user32.FindWindowW("Shell_TrayWnd", None))
    files = {
        "settings.json": {"version":1,"theme":"light","zoom":125,"pins":[str(temp)],"save_thumbnails":False},
        "workspace.json": {"version":1,"active":0,"tabs":[{"folders":[str(temp)],"cuts":[],"side":0,
                                                              "previous":0,"zoomed":False,"preview":False}]},
    }
    marker = old.with_name("unrelated.txt")
    paths = [exe.with_name(name) for exe in (old, new) for name in files]
    if any(p.exists() for p in (old, new, old_link, new_link, marker, marker.with_name("workspace.lock"), *paths)):
        raise RuntimeError("Unexpected existing profile or installation on test machine")
    if any(registration(name) is not None for name in ("Vena", "Harepath")):
        raise RuntimeError("Unexpected sign-in entry on test machine")

    prior = temp/f"Vena-{version}.msi"
    url = f"https://github.com/Mohatje/harepath/releases/download/v{version}/Vena-windows-x64.msi"
    run("curl.exe", "--fail", "--silent", "--show-error", "--location", "--retry", "3",
        "--proto", "=https", "--output", prior, url)
    if sha256(prior.read_bytes()).hexdigest()!=RELEASES[version]:
        raise RuntimeError(f"Vena {version} MSI checksum mismatch")
    run("msiexec.exe", "/i", prior, "/qn", "/norestart")
    installed = prior
    try:
        if not old.is_file() or not old_link.is_file():
            raise RuntimeError("Missing previous-version installation")
        for name, data in files.items():
            with old.with_name(name).open("xb") as file:
                file.write(json.dumps(data).encode())
        with marker.open("xb") as file:
            file.write(b"preserve")
        if opt_in:
            if tray:
                run(old, "--enable-win-e")
            else:
                with winreg.CreateKey(winreg.HKEY_CURRENT_USER, RUN) as key:
                    winreg.SetValueEx(key, "VenaWinE", 0, winreg.REG_SZ, f'"{old}" --win-e-listen')
            if registration("Vena")!=f'"{old}" --win-e-listen':
                raise RuntimeError("Previous version did not store the expected sign-in command")
        run("msiexec.exe", "/i", msi, "/qn", "/norestart")
        installed = msi
        if old.exists() or old_link.exists() or not new.is_file() or not new_link.is_file():
            raise RuntimeError("New MSI did not replace the previous executable and Start shortcut")
        if marker.read_bytes()!=b"preserve" or new.with_name(marker.name).exists():
            raise RuntimeError("Unexpected handling of unrelated profile data")
        for name, data in files.items():
            for exe in (old, new):
                if exe.with_name(name).read_bytes()!=json.dumps(data).encode():
                    raise RuntimeError(f"Profile mismatch for {name} on upgrade from Vena {version}")
        expected = f'"{new}" --win-e-listen' if opt_in else None
        if registration("Vena") is not None or registration("Harepath")!=expected:
            raise RuntimeError("Wrong Win+E sign-in state after the rename")
        status = subprocess.run([new, "--win-e-status"], timeout=10).returncode
        if status!=((0 if tray else 3) if opt_in else 1):
            raise RuntimeError(f"Unexpected Win+E status {status}")
    finally:
        run("msiexec.exe", "/x", installed, "/qn", "/norestart")

    if new.exists() or new_link.exists() or registration("Harepath") is not None:
        raise RuntimeError("Uninstall failed to remove the app or the Win+E registration")
    for path in [*paths, marker]:
        path.unlink()  # only files created in this clean runner by this test
    print(f"Verified Vena {version} to Harepath, settings, workspace, Win+E opt-in={opt_in} and uninstall")


if __name__=="__main__":
    if (os.name!="nt" or os.environ.get("GITHUB_ACTIONS")!="true"
            or os.environ.get("RUNNER_ENVIRONMENT")!="github-hosted"):
        raise SystemExit("Install tests require a clean GitHub-hosted Windows runner")
    with tempfile.TemporaryDirectory() as work:
        for version in RELEASES:
            exercise(Path(sys.argv[1]).resolve(), Path(work), version, opt_in=version=="0.6.1")
