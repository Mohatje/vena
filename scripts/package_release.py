"""Create installer packages in a CI job and verify what a user would launch."""
from hashlib import sha256
import os
from pathlib import Path
import plistlib
import posixpath
import re
import shutil
import subprocess
import sys
import tempfile
import uuid
import xml.etree.ElementTree as ET
import zipfile

from archive import ROOT, DIST, VERSION, contents, windows, linux, source


OUTPUT = ROOT / "out" / "release"
ARTIFACTS = {
    "Harepath-windows-x64.msi",
    "Harepath-windows-x64.zip",
    "Harepath-linux-x64.tar.gz",
    "Harepath-linux-x64.deb",
    "Harepath-macos-arm64.zip",
    "Harepath-source.zip",
}


def run(*args, **kwargs):
    subprocess.run(args, check=True, **kwargs)


def check_docs():
    """Check links in both the project and the smaller installed documentation."""
    files = dict(contents())
    for name in ("README.md", "RELEASE.md"):
        files[name] = ROOT/name
    # Images and videos are intentionally only included in the source archive.
    for path in (ROOT/"assets").rglob("*"):
        if path.is_file():
            files[path.relative_to(ROOT).as_posix()] = path

    def links(name, path, index):
        for link in re.findall(r"\]\(([^)\s]+)\)", path.read_text(encoding="utf-8")):
            if "://" in link:
                continue
            target, _, anchor = link.partition("#")
            dest = posixpath.normpath(posixpath.join(posixpath.dirname(name), target)) if target else name
            if dest not in index:
                raise SystemExit(f"{path.name} has a missing link to {link}")
            if anchor and dest.endswith(".md"):
                headings = re.findall(r"^#+ (.+)$", index[dest].read_text(encoding="utf-8"), re.M)
                if anchor not in {re.sub(r"[^\w -]", "", h.lower()).replace(" ", "-") for h in headings}:
                    raise SystemExit(f"{path.name} has a missing heading link to {link}")

    for name in ("README.md", "RELEASE.md"):
        links(name, files[name], files)
    installed = dict(contents())
    for name, path in installed.items():
        if name == "README.md" or name == "notices/README.md" or name.startswith("docs/") and name.endswith(".md"):
            links(name, path, installed)
    readme = files["README.md"].read_text(encoding="utf-8")
    for item in ARTIFACTS - {"Harepath-source.zip"}:
        if "/releases/latest/download/"+item not in readme:
            raise SystemExit(f"README missing latest release link for {item}")
    for asset in re.findall(r"/main/(assets/demo/[^)\s]+)", readme):
        if asset not in files or files[asset].stat().st_size == 0:
            raise SystemExit(f"Missing walkthrough file {asset}")


def check():
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", VERSION):
        raise SystemExit("Expected a numeric major.minor.patch in VERSION")
    if os.environ.get("GITHUB_REF_TYPE") == "tag" and os.environ["GITHUB_REF_NAME"] != "v" + VERSION:
        raise SystemExit("Release tag does not match VERSION")
    with (ROOT/"scripts/Info.plist").open("rb") as file:
        if plistlib.load(file)["CFBundleShortVersionString"] != VERSION:
            raise SystemExit("Update the macOS version to match VERSION")
    if (ROOT/"RELEASE.md").read_text(encoding="utf-8").splitlines()[0] != f"## Harepath {VERSION}":
        raise SystemExit("Update the version and release notes before tagging")
    check_docs()
    print("Harepath", VERSION, flush=True)


def included(folder):
    for name, local in contents():
        dest = folder/name
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(local, dest)


def verify_contents(folder):
    for name, local in contents():
        if (folder/name).read_bytes() != local.read_bytes():
            raise RuntimeError(f"Packaged file differs from source: {name}")


def hosted_runner():
    return os.environ.get("GITHUB_ACTIONS")=="true" and os.environ.get("RUNNER_ENVIRONMENT")=="github-hosted"


def smoke(exe):
    run(sys.executable, ROOT/"tests/smoke.py", exe)


def write_wix(filename, exe, *, prior_id=None):
    """Per-user only. No shell extensions, elevation or file associations."""
    upgrade = "7D206106-6F35-439C-9C51-4E41153251DF"
    def identity(name):
        # Keep the UpgradeCode, but use new component identities for new key paths.
        return str(uuid.uuid5(uuid.UUID(upgrade), "Harepath/" + name)).upper()
    add = ET.SubElement
    top = ET.Element("Wix", xmlns="http://schemas.microsoft.com/wix/2006/wi")
    product = add(top, "Product", Name="Harepath", Id=prior_id or "*", Manufacturer="Mohatje",
                  Version="0.0.1" if prior_id else VERSION, Language="1033", UpgradeCode=upgrade)
    add(product, "Package", InstallerVersion="500", Compressed="yes", InstallScope="perUser",
        InstallPrivileges="limited")
    add(product, "MajorUpgrade", DowngradeErrorMessage="A newer Harepath is already installed.")
    add(product, "MediaTemplate", EmbedCab="yes")
    from windows import icon_file
    icon = filename.with_suffix(".ico")
    icon.write_bytes(icon_file())
    add(product, "Icon", Id="Harepath.ico", SourceFile=str(icon))
    add(product, "Property", Id="ARPPRODUCTICON", Value="Harepath.ico")
    add(product, "Property", Id="ARPURLINFOABOUT", Value="https://github.com/Mohatje/harepath")
    root = add(product, "Directory", Id="TARGETDIR", Name="SourceDir")
    add(root, "Directory", Id="ProgramMenuFolder")
    local = add(root, "Directory", Id="LocalAppDataFolder")
    feature = add(product, "Feature", Id="Main", Title="Harepath", Level="1")
    nodes = {}
    def directory(name):
        if name in nodes:
            return nodes[name]
        if not name:
            folder = add(local, "Directory", Id="APPLICATIONFOLDER", Name="Harepath")
        else:
            parent, _, stub = name.rpartition("/")
            mkdir, _ = directory(parent)
            folder = add(mkdir, "Directory", Id="D"+identity(name).replace("-",""), Name=stub)
        key = "C"+identity(name).replace("-","")
        unit = add(folder, "Component", Id=key, Guid=identity(name), Win64="yes")
        add(unit, "RemoveFolder", Id="R"+key, On="uninstall")
        add(unit, "RegistryValue", Root="HKCU", Key=r"Software\Mohatje\Harepath\Components",
            Name=key, Type="integer", Value="1", KeyPath="yes")
        add(feature, "ComponentRef", Id=key)
        nodes[name] = (folder, unit)
        return folder, unit
    for name, path in [("Harepath.exe", exe), *contents()]:
        parent, _, stub = name.rpartition("/")
        _, unit = directory(parent)
        main = name == "Harepath.exe"
        file = add(unit, "File", Id="HarepathExe" if main else "F"+identity(name).replace("-",""),
                   Name=stub, Source=str(path))
        if main:
            add(file, "Shortcut", Id="HarepathShortcut", Directory="ProgramMenuFolder", Name="Harepath",
                WorkingDirectory="APPLICATIONFOLDER", Advertise="no", Icon="Harepath.ico")
    if prior_id:
        # Only the disposable upgrade fixture has this file. A successful
        # upgrade must remove it and leave the unowned settings file intact.
        retired = filename.with_name("obsolete-test-file.txt")
        retired.write_bytes(b"CI fixture")
        _, unit = directory("")
        add(unit, "File", Id="OldDocumentation", Name=retired.name, Source=str(retired))
    # The per-user listener owns a file handle on Harepath.exe. Stop it
    # before removal. A major upgrade preserves an existing opt-in and
    # only resumes it after the replacement executable is in place.
    seq = add(product,"InstallExecuteSequence")
    for action, arg, step, when in (
        ("HarepathStopShortcut", "--uninstall-win-e", {"Before":"RemoveFiles"},
         'Installed AND REMOVE~="ALL" AND NOT UPGRADINGPRODUCTCODE'),
        ("HarepathSuspendShortcut", "--suspend-win-e", {"Before":"HarepathStopShortcut"},
         'Installed AND UPGRADINGPRODUCTCODE'),
        ("HarepathUpgrade", "--upgrade-from-msi", {"After":"InstallFinalize"},
         'WIX_UPGRADE_DETECTED AND NOT REMOVE~="ALL"'),
    ):
        add(product,"CustomAction", Id=action, FileKey="HarepathExe", ExeCommand=arg,
            Execute="immediate", Impersonate="yes", Return="ignore")
        add(seq,"Custom",Action=action,**step).text=when
    ET.ElementTree(top).write(filename, encoding="utf-8", xml_declaration=True)


def compile_msi(temp, exe, msi, *, prior_id=None):
    definition = temp/(msi.stem+".wxs")
    obj = definition.with_suffix(".wixobj")
    write_wix(definition, exe, prior_id=prior_id)
    wix = Path(os.environ["WIX"])/"bin"
    run(wix/"candle.exe", "-nologo", "-arch", "x64", "-out", obj, definition)
    run(wix/"light.exe", "-nologo", "-spdb", "-out", msi, obj)


def shortcut_lifecycle(installed, temp):
    """Only on a clean GitHub VM, never on a developer's user account."""
    import ctypes
    import winreg
    if not hosted_runner():
        raise RuntimeError("The installer lifecycle check requires a fresh GitHub-hosted desktop")
    path = r"Software\Microsoft\Windows\CurrentVersion\Run"
    name = "HarepathWinE"
    command = f'"{installed}" --win-e-listen'

    def registered():
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER,path) as key:
                return winreg.QueryValueEx(key,name)[0]
        except FileNotFoundError:
            return None

    def status(expected):
        result = subprocess.run([installed,"--win-e-status"],capture_output=True,timeout=10)
        if result.returncode!=expected:
            raise RuntimeError(f"Shortcut state {result.returncode} wanted {expected}: {result.stderr}")

    if registered() is not None:
        raise RuntimeError("Unexpected pre-existing shortcut on the runner")
    status(1)
    have_tray = bool(ctypes.windll.user32.FindWindowW("Shell_TrayWnd",None))
    if have_tray:
        run(installed,"--enable-win-e",timeout=15)
        status(0)
        run(installed,"--enable-win-e",timeout=15)
        run(installed,"--suspend-win-e",timeout=10)
        status(3)
        run(installed,"--resume-win-e",timeout=15)
        status(0)
        probe = temp/"shortcut-desktop.exe"
        run("clang.exe","-std=c23","-Wall","-Wextra","-Werror","-DUNICODE","-D_UNICODE",
            ROOT/"tests/shortcut_desktop_win.c","-luser32","-o",probe)
        try:
            run(probe, installed, timeout=50)
        finally:
            run(installed,"--disable-win-e",timeout=10)
        status(1)
        if registered() is not None:
            raise RuntimeError("Disabling Win+E left a sign-in entry")
        print("Verified enable, idempotent restart, suspend, resume and restore with a real tray.")
    else:
        print("No Explorer tray on this runner. Checking uninstall of a stopped shortcut.")
    # Simulate the user's opt-in while the listener is not running. Verify
    # that an MSI removal clears this registration even without a tray.
    with winreg.CreateKey(winreg.HKEY_CURRENT_USER,path) as key:
        winreg.SetValueEx(key,name,0,winreg.REG_SZ,command)
    status(3)
    def after_upgrade():
        if registered()!=command:
            raise RuntimeError("The upgrade did not keep the shortcut opt-in")
        status(0 if have_tray else 3)
        if have_tray:
            run(installed,"--suspend-win-e",timeout=10)
        status(3)
    return registered, after_upgrade


def exercise_msi(temp, exe, msi):
    # Only called in a fresh hosted Windows VM. Never install on a developer PC.
    import ctypes

    installed = Path(os.environ["LOCALAPPDATA"])/"Harepath/Harepath.exe"
    link = Path(os.environ["APPDATA"])/"Microsoft/Windows/Start Menu/Programs/Harepath.lnk"
    settings = installed.with_name("settings.json")
    workspace = installed.with_name("workspace.json")
    marker = installed.with_name("obsolete-test-file.txt")
    sentinel = b'{"version":1,"trial":"keep through upgrade and uninstall"}'
    layout = br'{"version":1,"active":0,"tabs":[{"folders":["C:\\Users"],"cuts":[],"side":0,"previous":0,"zoomed":false,"preview":false}]}'
    if any(p.exists() for p in (installed, link, settings, workspace, marker)):
        raise SystemExit("Unexpected pre-existing install on the runner")

    previous = temp/"previous.msi"
    prior_id = str(uuid.uuid4()).upper()
    compile_msi(temp, exe, previous, prior_id=prior_id)
    state = ctypes.windll.msi.MsiQueryProductStateW
    state.argtypes = [ctypes.c_wchar_p]
    state.restype = ctypes.c_int
    code = "{"+prior_id+"}"
    run("msiexec.exe", "/i", previous, "/qn", "/norestart")
    try:
        if state(code)!=5 or not marker.is_file() or not link.is_file():
            raise RuntimeError("The previous-version fixture did not install")
        shortcut_entry, check_upgrade = shortcut_lifecycle(installed, temp)
        # A first launch can save the window size on a small VM. Use those
        # exact preferences to verify the upgrade and uninstall in place.
        if settings.is_file():
            sentinel = settings.read_bytes()
            if not sentinel:
                raise RuntimeError("The first launch created empty preferences")
        else:
            with settings.open("xb") as user_data:
                user_data.write(sentinel)
        with workspace.open("xb") as user_data:
            user_data.write(layout)
        run("msiexec.exe", "/i", msi, "/qn", "/norestart")
        try:
            if state(code)!=-1 or marker.exists() or settings.read_bytes()!=sentinel:
                raise RuntimeError("Upgrade did not replace the old product cleanly")
            if workspace.read_bytes()!=layout:
                raise RuntimeError("The upgrade changed the saved workspace")
            if installed.read_bytes()!=exe.read_bytes() or not link.is_file():
                raise RuntimeError("Installer output differs from build")
            run("powershell.exe", "-NonInteractive", "-NoProfile", "-Command",
                "$ErrorActionPreference='Stop'; "
                "$shell=New-Object -ComObject WScript.Shell; "
                "$link=$shell.CreateShortcut($env:HAREPATH_TEST_LINK); "
                "if ($link.TargetPath -ne $env:HAREPATH_TEST_TARGET) {throw 'Wrong target'}",
                env=dict(os.environ,HAREPATH_TEST_LINK=str(link),HAREPATH_TEST_TARGET=str(installed)))
            verify_contents(installed.parent)
            smoke(installed)
            check_upgrade()
        finally:
            run("msiexec.exe", "/x", msi, "/qn", "/norestart")
    finally:
        if state(code)==5:
            run("msiexec.exe", "/x", previous, "/qn", "/norestart")
    if shortcut_entry() is not None:
        raise RuntimeError("Uninstall left a Harepath shortcut at sign-in")
    if installed.exists() or link.exists():
        raise RuntimeError("Uninstall failed to remove app or shortcut")
    if settings.read_bytes()!=sentinel:
        raise RuntimeError("The uninstall changed preferences")
    if workspace.read_bytes()!=layout:
        raise RuntimeError("The uninstall changed the saved workspace")
    print("Installed, upgraded, launched and removed the MSI, keeping preferences and workspace")


def package_windows(temp):
    exe = DIST/"Harepath.exe"
    shutil.copyfile(windows(exe), OUTPUT/"Harepath-windows-x64.zip")
    msi = OUTPUT/"Harepath-windows-x64.msi"
    compile_msi(temp, exe, msi)
    run(sys.executable, ROOT/"tests/icons_win.py", exe, msi)
    print(f"Windows package {msi.stat().st_size:,} bytes for {exe.stat().st_size:,} executable bytes")
    if hosted_runner():
        run(sys.executable, ROOT/"tests/upgrade_win.py", msi)
        exercise_msi(temp, exe, msi)
    with zipfile.ZipFile(OUTPUT/"Harepath-windows-x64.zip") as z:
        z.extractall(temp/"portable")
    verify_contents(temp/"portable")
    smoke(temp/"portable/Harepath.exe")


def package_linux(temp):
    exe, runtime = DIST/"harepath", DIST/"lib/libwgpu_native.so"
    shutil.copyfile(linux(exe, runtime), OUTPUT/"Harepath-linux-x64.tar.gz")
    shutil.copyfile(source(), OUTPUT/"Harepath-source.zip")
    root = temp/"debian"
    app = root/"opt/harepath"
    included(app)
    (app/"lib").mkdir()
    shutil.copy2(exe, app/"harepath")
    shutil.copy2(runtime, app/"lib"/runtime.name)
    (root/"usr/bin").mkdir(parents=True)
    (root/"usr/bin/harepath").symlink_to("../../opt/harepath/harepath")
    for path, src in [("applications/harepath.desktop", "scripts/harepath.desktop"),
                      ("icons/hicolor/scalable/apps/harepath.svg", "assets/brand/app.svg")]:
        dest = root/"usr/share"/path
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT/src, dest)
    run("desktop-file-validate", root/"usr/share/applications/harepath.desktop")
    control = root/"DEBIAN"
    control.mkdir()
    (control/"control").write_text(f"""Package: harepath
Version: {VERSION}
Conflicts: vena (<< 0.7.0)
Replaces: vena (<< 0.7.0)
Architecture: amd64
Section: utils
Priority: optional
Maintainer: Mohatje <57041822+Mohatje@users.noreply.github.com>
Homepage: https://github.com/Mohatje/harepath
Depends: libc6 (>= 2.38), libgcc-s1, libstdc++6, libvulkan1, libfontconfig1, libfreetype6, libharfbuzz0b, libwayland-client0, libxcb1, libxcb-randr0, libxkbcommon0, xkb-data, xdg-utils
Recommends: wl-clipboard, xclip, libavformat60, libswscale7
Description: Keyboard-driven graphical file explorer built with Blood
 Browse directories, manage files across split panes and preview media.
 This build requires x86-64-v3 and Vulkan.
""", encoding="utf-8")
    deb = OUTPUT/"Harepath-linux-x64.deb"
    run("dpkg-deb", "--root-owner-group", "--build", root, deb)
    run("dpkg-deb", "--extract", deb, temp/"installed")
    verify_contents(temp/"installed/opt/harepath")
    smoke(temp/"installed/usr/bin/harepath")
    if hosted_runner():
        command = Path("/usr/bin/harepath")
        if command.exists() or command.is_symlink() or Path("/opt/harepath").exists():
            raise SystemExit("Unexpected pre-existing install on the runner")
        run("sudo", "-n", "dpkg", "--install", deb)
        try:
            if command.resolve()!=Path("/opt/harepath/harepath") or command.read_bytes()!=exe.read_bytes():
                raise RuntimeError("Debian package output differs from build")
            run("desktop-file-validate", "/usr/share/applications/harepath.desktop")
            smoke(command)
        finally:
            run("sudo", "-n", "dpkg", "--remove", "harepath")
        if command.exists() or command.is_symlink() or Path("/opt/harepath/harepath").exists():
            raise RuntimeError("Installed Debian files were left behind")
        print("Installed, launched and removed the Debian package")
    run("tar", "-xzf", OUTPUT/"Harepath-linux-x64.tar.gz", "-C", temp)
    smoke(temp/"Harepath/harepath")


def package_mac(temp):
    stage = temp/"staged"
    included(stage)
    run("ditto", DIST/"Harepath.app", stage/"Harepath.app")
    package = OUTPUT/"Harepath-macos-arm64.zip"
    run("ditto", "-c", "-k", "--sequesterRsrc", stage, package)
    extracted = temp/"unpacked"
    run("ditto", "-x", "-k", package, extracted)
    verify_contents(extracted)
    app = extracted/"Harepath.app"
    run("codesign", "--verify", "--deep", "--strict", app)
    run("iconutil", "-c", "iconset", app/"Contents/Resources/Harepath.icns", "-o", temp/"verify.iconset")
    if not (temp/"verify.iconset/icon_512x512@2x.png").is_file():
        raise RuntimeError("Missing large application icon")
    smoke(app/"Contents/MacOS/Harepath")


def verify():
    expected = ARTIFACTS.copy()
    # Optional version-specific measurements stay outside all app packages.
    data = ROOT / "benchmarks" / f"{VERSION}.zip"
    if data.is_file() and not data.is_symlink():
        with zipfile.ZipFile(data) as z:
            if not {"README.md", "metadata.json", "report.html"} <= set(z.namelist()):
                raise SystemExit("Incomplete performance report")
        shutil.copyfile(data, OUTPUT / "Harepath-benchmarks.zip")
        expected.add("Harepath-benchmarks.zip")
    files = sorted(OUTPUT.iterdir())
    if {p.name for p in files} != expected:
        raise SystemExit(f"Unexpected release files {files}")
    hashes = []
    for path in files:
        if not path.is_file() or path.is_symlink() or path.stat().st_size < 50000:
            raise SystemExit(f"Suspicious artifact {path}")
        if path.suffix == ".zip":
            with zipfile.ZipFile(path) as z:
                if z.testzip() is not None:
                    raise SystemExit(f"Invalid ZIP {path}")
        hashes.append(sha256(path.read_bytes()).hexdigest()+"  "+path.name+"\n")
    (OUTPUT/"SHA256SUMS.txt").write_text("".join(hashes), encoding="ascii")


if __name__ == "__main__":
    check()
    job = sys.argv[1]
    if job == "verify":
        verify()
    elif job != "check":
        OUTPUT.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=ROOT/"out") as t:
            {"windows-x64": package_windows, "linux-x64": package_linux,
             "macos-arm64": package_mac}[job](Path(t))
